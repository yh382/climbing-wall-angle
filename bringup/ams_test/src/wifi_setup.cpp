// bringup/ams_test/src/wifi_setup.cpp  说明见 wifi_setup.h
#include "wifi_setup.h"

#include <DNSServer.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_random.h>
#include <esp_wifi.h>

#include <algorithm>
#include <vector>

#include "board.h"
#include "qrcode.h"   // ESP-IDF 自带的 espressif/qrcode 组件
#include "logtee.h"   // 日志同时从 USB 口和 UART 口出（要放在所有 include 后面）

void wifiSavedHook();   // main.cpp 里：写过闪存后让屏幕重新对齐

namespace wifisetup {

static const char* NS = "yanu";
static const char* AP_NAME = board::SCREEN_NAME;   // 屏 1 是 WALL-ANGLE-KT，屏 2 是 WALL-ANGLE-S
static const uint32_t AP_IDLE_MS = 10 * 60 * 1000;   // 10 分钟没人访问就关
static const uint32_t CONNECT_MS = 30000, RETRY_EVERY_MS = 6000;

static State st = Off;
static char apPass[9];
static String savedSsid, savedPass, newSsid, newPass;
struct Net { String ssid; int rssi; int ch; uint8_t bssid[6]; };
static std::vector<Net> nets;   // 扫到的网络（同名的留信号最强的那个路由器）
static volatile int lastReason = 0;   // 最近一次连不上的原因（ESP-IDF 的 wifi_err_reason_t）
static int tries = 0;
static uint32_t lastTryMs = 0;
static WebServer* web = nullptr;
static DNSServer* dns = nullptr;
static uint32_t activityMs = 0, connectAtMs = 0, doneMs = 0;

State state() { return st; }
const char* apName() { return AP_NAME; }
const char* apPassword() { return apPass; }
String target() { return newSsid; }
String current() { return WiFi.SSID(); }
uint32_t lastActivity() { return activityMs; }

// ---------- 平时：找不到网络时别一直满信道跳 ----------
// 屏只有一个天线。存的网络找不到（搬了地方、路由器关了）时，驱动会不停地挨个信道找，屏的信道跟着乱跳，
// 传感器就跟不上（实测 2 秒只收到 0–15 包，应收 40）。所以：找 45 秒找不到就停下，停在上次连上时的信道
// （传感器会找过来），过 1、2、5 分钟再试，之后每 5 分钟试一次（来电时路由器常常比屏启动得慢）。
enum Keep { KNone, KTry, KOk, KPark };
static Keep kst = KNone;
static uint32_t kMs = 0;
static uint8_t parkCh = 1;
static const uint32_t TRY_MS = 45000;
static const uint32_t RETRY_MS[] = {60000, 120000, 300000};   // 第几次停下以后隔多久再试（最后一个一直用）
static int parks = 0;
static uint32_t retryWait() { int n = sizeof RETRY_MS / sizeof RETRY_MS[0]; return RETRY_MS[parks - 1 < n ? parks - 1 : n - 1]; }

static void park(uint32_t now) {
  WiFi.setAutoReconnect(false);
  WiFi.disconnect(false, false);
  esp_wifi_set_channel(parkCh, WIFI_SECOND_CHAN_NONE);
  kst = KPark;
  kMs = now;
  ++parks;
  if (savedSsid.length()) Serial.printf("[wifi] 找不到 %s，先停在信道 %d（传感器照常连），%u 秒后再试\n", savedSsid.c_str(), parkCh, (unsigned)(retryWait() / 1000));
  else Serial.printf("[wifi] 没设置 Wi‑Fi，停在信道 %d\n", parkCh);
}
static void tryConnect(uint32_t now) {
  if (!savedSsid.length()) { park(now); return; }
  WiFi.setAutoReconnect(true);
  WiFi.begin(savedSsid.c_str(), savedPass.c_str());
  kst = KTry;
  kMs = now;
}
static void rememberChannel() {   // 连上了：记下信道，下次找不到网络时停在这里
  uint8_t ch = WiFi.channel();
  if (ch < 1 || ch > 14 || ch == parkCh) return;
  parkCh = ch;
  Preferences p;
  p.begin(NS, false);
  p.putUChar("wCh", ch);
  p.end();
  ::wifiSavedHook();   // 写过闪存：让屏幕对齐
}
void forget() {   // 清掉存着的 Wi‑Fi（只删名字、密码、信道，别的设置不动）
  Preferences p;
  p.begin(NS, false);
  p.remove("wSsid");
  p.remove("wPass");
  p.remove("wCh");
  p.end();
  savedSsid = "";
  savedPass = "";
  Serial.println("[wifi] 存着的 Wi‑Fi 清掉了");
}
bool parked() { return kst == KPark; }
String saved() { return savedSsid; }
bool trying() { return kst == KTry; }
int retryInSec() {
  if (kst != KPark || !savedSsid.length()) return -1;
  int32_t left = (int32_t)retryWait() - (int32_t)(millis() - kMs);
  return left > 0 ? left / 1000 : 0;
}

void keep(uint32_t now) {
  if (st != Off) return;   // 正在换 Wi‑Fi：由那边管
  bool ok = WiFi.status() == WL_CONNECTED;
  switch (kst) {
    case KTry:
      if (ok) { kst = KOk; parks = 0; rememberChannel(); }
      else if ((int32_t)(now - kMs) > (int32_t)TRY_MS) park(now);
      break;
    case KOk:
      if (!ok) { kst = KTry; kMs = now; }   // 断了：自动重连找 45 秒
      break;
    case KPark:
      if (ok) { kst = KOk; parks = 0; break; }
      if (savedSsid.length() && (int32_t)(now - kMs) > (int32_t)retryWait()) {
        Serial.printf("[wifi] 再试一次 %s\n", savedSsid.c_str());
        tryConnect(now);
      }
      break;
    default:
      break;
  }
}

void begin(const char* fallbackSsid, const char* fallbackPass) {
  static bool hooked = false;
  if (!hooked) {
    hooked = true;
    WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t info) { lastReason = info.wifi_sta_disconnected.reason; },
                 ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  }
  Preferences p;
  p.begin(NS, true);
  savedSsid = p.isKey("wSsid") ? p.getString("wSsid", "") : "";
  savedPass = p.isKey("wPass") ? p.getString("wPass", "") : "";
  parkCh = p.getUChar("wCh", 1);
  bool noFallback = p.getBool("wNoFb", false);   // 串口 W 清过：不退回编译进去的网络
  p.end();
  if (noFallback) fallbackSsid = nullptr;
  if (savedSsid.length()) {
    Serial.printf("[wifi] 用设置页里存的网络：%s\n", savedSsid.c_str());
  } else if (fallbackSsid && fallbackSsid[0]) {
    savedSsid = fallbackSsid;
    savedPass = fallbackPass ? fallbackPass : "";
  } else {
    Serial.println("[wifi] 还没设置 Wi‑Fi");
  }
  tryConnect(millis());
}

// ---------- 手机上的网页 ----------
static String esc(const String& s) {
  String o;
  for (size_t i = 0; i < s.length(); ++i) {
    char c = s[i];
    if (c == '&') o += "&amp;"; else if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;"; else o += c;
  }
  return o;
}
static const char* CSS =
    "<meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
    "<style>body{background:#0c0b0a;color:#efece4;font:17px -apple-system,sans-serif;margin:0;padding:28px 22px}"
    "h1{font-weight:300;font-size:24px;letter-spacing:.06em;margin:0 0 4px}p{color:#8f8a80;margin:0 0 22px}"
    "label.n{display:flex;justify-content:space-between;padding:14px 4px;border-bottom:1px solid #222}"
    "label.n span{color:#8f8a80;font-size:14px}input[type=radio]{margin-right:10px;accent-color:#eea25a}"
    "input[type=text],input[type=password]{width:100%;box-sizing:border-box;background:#1a1816;color:#efece4;border:1px solid #333;"
    "border-radius:10px;padding:13px;font-size:17px;margin:8px 0 16px}"
    "button{width:100%;background:#eea25a;color:#111;border:0;border-radius:24px;padding:15px;font-size:18px;margin-top:8px}"
    ".s{font-size:13px;color:#6f6a62;margin-top:26px;letter-spacing:.2em}</style>";

static void pageMain() {
  activityMs = millis();
  String h = CSS;
  h += String("<h1>") + (SCREEN_ID == 1 ? "屏 1" : "屏 2") + " 连哪个 Wi‑Fi</h1><p>选一个，输密码，屏幕会自己连上。<br>只能连 2.4G 的网络（5G 的不会出现在这里）。</p><form method=post action=/save>";
  bool first = true;
  for (auto& n_ : nets) {
    std::pair<String, int> n{n_.ssid, n_.rssi};
    int bars = n.second > -55 ? 4 : n.second > -65 ? 3 : n.second > -75 ? 2 : 1;
    h += "<label class=n><span style='color:#efece4'><input type=radio name=ssid value=\"" + esc(n.first) + "\"" +
         (first ? " checked" : "") + ">" + esc(n.first) + "</span><span>" + String(bars) + " 格</span></label>";
    first = false;
  }
  h += "<label class=n><span style='color:#efece4'><input type=radio name=ssid value=\"\"" + String(nets.empty() ? " checked" : "") +
       ">别的（自己输名字）</span></label><input type=text name=other placeholder='Wi‑Fi 名字（上面选“别的”时填）'>";
  h += "密码<input type=password name=pass id=p autocomplete=off>"
       "<label style='color:#8f8a80;font-size:14px'><input type=checkbox onclick=\"p.type=this.checked?'text':'password'\"> 显示密码</label>"
       "<button>连接</button></form><div class=s>TENSIO LAB</div>";
  web->send(200, "text/html", h);
}
static void pageSave() {
  activityMs = millis();
  String s = web->arg("ssid");
  if (!s.length()) s = web->arg("other");
  s.trim();
  if (!s.length()) { web->send(400, "text/html", String(CSS) + "<h1>没选网络</h1><p><a href=/ style='color:#eea25a'>返回</a></p>"); return; }
  newSsid = s;
  newPass = web->arg("pass");
  String h = CSS;
  h += "<h1>收到</h1><p>屏幕正在连 “" + esc(newSsid) + "”，看屏幕上的结果。<br>这个页面可以关掉了。连的时候屏的热点会先关一下；没连上的话热点会重新打开，屏上二维码不变，再扫一次就行。</p>";
  web->send(200, "text/html", h);
  st = Connecting;
  connectAtMs = millis() + 1500;   // 等网页先发完再切网络
  Serial.printf("[wifi] 手机上选了：%s\n", newSsid.c_str());
}
static void toRoot() {
  activityMs = millis();
  web->sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/");
  web->send(302, "text/plain", "");
}

static void startAp(bool newPass = true) {
  if (newPass || !apPass[0]) {   // 连失败重开热点时用原来的密码：屏上二维码不变，手机直接再试
    for (int i = 0; i < 8; ++i) apPass[i] = '0' + esp_random() % 10;
    apPass[8] = 0;
  }
  WiFi.mode(WIFI_AP_STA);
  int ch = WiFi.status() == WL_CONNECTED ? WiFi.channel() : 1;   // 和平时的网络同信道，ESP-NOW 不受影响
  WiFi.softAP(AP_NAME, apPass, ch, 0, 1);
  dns = new DNSServer();
  dns->start(53, "*", WiFi.softAPIP());   // 所有域名都指到屏：iPhone 连上就自动弹出网页
  web = new WebServer(80);
  web->on("/", pageMain);
  web->on("/save", HTTP_POST, pageSave);
  web->onNotFound(toRoot);
  web->begin();
  activityMs = millis();
  st = Ap;
  Serial.printf("[wifi] 热点 %s 开了（信道 %d）\n", AP_NAME, ch);
}

// 屏只有一个天线：平时的网络没连上时，它会不停地满信道找，热点也只能跟着跳信道，手机就连不上热点。
// 所以换 Wi‑Fi 期间先让它别找了，热点停在一个信道上；换完（stop）再接着找。
static void holdSta() {
  WiFi.setAutoReconnect(false);
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.disconnect(false, false);
    Serial.println("[wifi] 平时的网络没连上，先停下不找，热点才稳");
  }
}

bool start() {
  if (st != Off) return true;
  nets.clear();
  newSsid = "";
  holdSta();
  WiFi.scanNetworks(true);   // 异步扫描，扫完再开热点
  st = Scanning;
  activityMs = millis();
  Serial.println("[wifi] 扫描附近网络…");
  return true;
}

void stop() {
  if (st == Off) return;
  if (web) { web->stop(); delete web; web = nullptr; }
  if (dns) { dns->stop(); delete dns; dns = nullptr; }
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.scanDelete();
  st = Off;
  if (WiFi.status() == WL_CONNECTED) { kst = KOk; rememberChannel(); }
  else tryConnect(millis());
  Serial.println("[wifi] 热点关了");
}

// 连一次：扫描时见过这个网络，就直接按它的信道和路由器地址连（不用再满信道找一遍；
// 热点开着、手机连着的时候满信道找，每个信道停得很短，信号弱的路由器常常漏掉 → “找不到这个网络”）。
// 第 2、4…次用普通方式连，万一路由器换了信道也能找到。
// 连路由器前先关掉热点：热点开着、手机连着的时候，屏的天线要在热点的信道和路由器的信道之间来回跳，
// 路由器的回应一漏就报“找不到这个网络”（实测信号 -73 dBm 时 4 次全失败）。连不上再用原来的密码把热点打开。
static void apDown() {
  if (web) { web->stop(); delete web; web = nullptr; }
  if (dns) { dns->stop(); delete dns; dns = nullptr; }
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  Serial.println("[wifi] 先关热点，专心连路由器");
}
static void connectOnce(uint32_t now) {
  const Net* hit = nullptr;
  for (auto& n : nets) if (n.ssid == newSsid) hit = &n;
  WiFi.disconnect(false, false);
  ++tries;
  lastTryMs = now;
  if (hit && tries % 2 == 1) {
    WiFi.begin(newSsid.c_str(), newPass.c_str(), hit->ch, hit->bssid);
    Serial.printf("[wifi] 正在连 %s（第 %d 次，信道 %d，信号 %d dBm）\n", newSsid.c_str(), tries, hit->ch, hit->rssi);
  } else {
    WiFi.begin(newSsid.c_str(), newPass.c_str());
    Serial.printf("[wifi] 正在连 %s（第 %d 次，满信道找）\n", newSsid.c_str(), tries);
  }
}
const char* failHint() {
  int r = lastReason;
  if (r == WIFI_REASON_AUTH_FAIL || r == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || r == WIFI_REASON_HANDSHAKE_TIMEOUT || r == 204 || r == 15)
    return "密码可能不对，在手机上再试一次";
  if (r == WIFI_REASON_NO_AP_FOUND || r >= 205)
    return "信号太弱或找不到它，把屏挪近路由器再试";
  return "没连上，在手机上再试一次";
}

void loop(uint32_t now) {
  switch (st) {
    case Scanning: {
      int n = WiFi.scanComplete();
      if (n == WIFI_SCAN_RUNNING) return;
      for (int i = 0; i < n; ++i) {
        String s = WiFi.SSID(i);
        if (!s.length() || s == AP_NAME) continue;
        bool dup = false;
        Net cur{s, WiFi.RSSI(i), WiFi.channel(i), {}};
        memcpy(cur.bssid, WiFi.BSSID(i), 6);
        for (auto& e : nets) if (e.ssid == s) { dup = true; if (cur.rssi > e.rssi) e = cur; }
        if (!dup) nets.push_back(cur);
      }
      std::sort(nets.begin(), nets.end(), [](auto& a, auto& b) { return a.rssi > b.rssi; });
      if (nets.size() > 15) nets.resize(15);
      WiFi.scanDelete();
      Serial.printf("[wifi] 扫到 %d 个网络\n", (int)nets.size());
      startAp();
      break;
    }
    case Ap:
      dns->processNextRequest();
      web->handleClient();
      if ((int32_t)(now - activityMs) > (int32_t)AP_IDLE_MS) stop();   // 有符号比：activityMs 可能比 now 晚几毫秒
      break;
    case Connecting:
      if (dns) dns->processNextRequest();
      if (web) web->handleClient();
      if (connectAtMs && (int32_t)(now - connectAtMs) >= 0) {
        connectAtMs = 0;
        doneMs = now;
        tries = 0;
        lastReason = 0;
        apDown();
        connectOnce(now);
      } else if (!connectAtMs) {
        // 一次没连上（找不到 / 超时）就隔几秒再试，30 秒内一直试；密码不对再试也没用，但也只是多等一会儿
        if (WiFi.status() != WL_CONNECTED && (int32_t)(now - lastTryMs) > (int32_t)RETRY_EVERY_MS &&
            (int32_t)(now - doneMs) < (int32_t)(CONNECT_MS - RETRY_EVERY_MS))
          connectOnce(now);
        if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == newSsid) {
          Preferences p;
          p.begin(NS, false);
          p.putString("wSsid", newSsid);
          p.putString("wPass", newPass);
          p.end();
          ::wifiSavedHook();   // 写过闪存：让屏幕对齐
          savedSsid = newSsid;
          savedPass = newPass;
          st = Done;
          doneMs = now;
          Serial.printf("[wifi] 连上 %s，已保存\n", newSsid.c_str());
        } else if ((int32_t)(now - doneMs) > (int32_t)CONNECT_MS) {
          st = Failed;
          doneMs = now;
          Serial.printf("[wifi] 没连上 %s（试了 %d 次，最后原因 %d），热点重新打开，可以再试\n", newSsid.c_str(), tries, (int)lastReason);
          WiFi.disconnect(false, false);   // 别接着找：热点停在一个信道，手机上能再试；关热点时再连回原来的网络
          startAp(false);                  // 原来的密码，二维码不变
          st = Failed;
          activityMs = now;
        }
      }
      break;
    case Done:
      if ((int32_t)(now - doneMs) > 4000) stop();   // 给屏上“已连上”留几秒
      break;
    case Failed:   // 热点还开着，手机上可以再试一次
      if (dns) dns->processNextRequest();
      if (web) web->handleClient();
      if ((int32_t)(now - activityMs) > (int32_t)AP_IDLE_MS) stop();
      break;
    default:
      break;
  }
}

// ---------- 二维码：WIFI:S:<名字>;T:WPA;P:<密码>;;（iPhone 相机扫了直接连） ----------
static uint8_t* qrOut = nullptr;
static int qrN = 0;
static void grab(esp_qrcode_handle_t q) {
  qrN = esp_qrcode_get_size(q);
  if (qrN > 57) { qrN = 0; return; }
  for (int y = 0; y < qrN; ++y)
    for (int x = 0; x < qrN; ++x) qrOut[y * qrN + x] = esp_qrcode_get_module(q, x, y) ? 1 : 0;
}
bool qr(uint8_t* bits, int& n) {
  char text[96];
  snprintf(text, sizeof text, "WIFI:S:%s;T:WPA;P:%s;;", AP_NAME, apPass);
  esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();
  cfg.display_func = grab;
  cfg.max_qrcode_version = 10;
  cfg.qrcode_ecc_level = ESP_QRCODE_ECC_MED;
  qrOut = bits;
  qrN = 0;
  if (esp_qrcode_generate(&cfg, text) != ESP_OK || !qrN) return false;
  n = qrN;
  return true;
}

}  // namespace wifisetup
