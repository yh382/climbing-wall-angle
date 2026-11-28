// bringup/ams_test/src/wifi_setup.cpp  说明见 wifi_setup.h
#include "wifi_setup.h"

#include <DNSServer.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_random.h>

#include <algorithm>
#include <vector>

#include "board.h"
#include "qrcode.h"   // ESP-IDF 自带的 espressif/qrcode 组件

void wifiSavedHook();   // main.cpp 里：写过闪存后让屏幕重新对齐

namespace wifisetup {

static const char* NS = "yanu";
static const char* AP_NAME = board::SCREEN_NAME;   // 屏 1 是 WALL-ANGLE-KT，屏 2 是 WALL-ANGLE-S
static const uint32_t AP_IDLE_MS = 10 * 60 * 1000;   // 10 分钟没人访问就关
static const uint32_t CONNECT_MS = 20000;

static State st = Off;
static char apPass[9];
static String savedSsid, savedPass, newSsid, newPass;
static std::vector<std::pair<String, int>> nets;   // 扫到的网络名、信号
static WebServer* web = nullptr;
static DNSServer* dns = nullptr;
static uint32_t activityMs = 0, connectAtMs = 0, doneMs = 0;

State state() { return st; }
const char* apName() { return AP_NAME; }
const char* apPassword() { return apPass; }
String target() { return newSsid; }
String current() { return WiFi.SSID(); }
uint32_t lastActivity() { return activityMs; }

void begin(const char* fallbackSsid, const char* fallbackPass) {
  Preferences p;
  p.begin(NS, true);
  savedSsid = p.isKey("wSsid") ? p.getString("wSsid", "") : "";
  savedPass = p.isKey("wPass") ? p.getString("wPass", "") : "";
  p.end();
  if (savedSsid.length()) {
    Serial.printf("[wifi] 用设置页里存的网络：%s\n", savedSsid.c_str());
    WiFi.begin(savedSsid.c_str(), savedPass.c_str());
  } else if (fallbackSsid && fallbackSsid[0]) {
    savedSsid = fallbackSsid;
    savedPass = fallbackPass ? fallbackPass : "";
    WiFi.begin(fallbackSsid, fallbackPass);
  } else {
    Serial.println("[wifi] 还没设置 Wi‑Fi");
  }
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
  h += "<h1>屏 2 连哪个 Wi‑Fi</h1><p>选一个，输密码，屏幕会自己连上。</p><form method=post action=/save>";
  bool first = true;
  for (auto& n : nets) {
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
  h += "<h1>收到</h1><p>屏幕正在连 “" + esc(newSsid) + "”，看屏幕上的结果。<br>这个页面可以关掉了。</p>";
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

static void startAp() {
  for (int i = 0; i < 8; ++i) apPass[i] = '0' + esp_random() % 10;
  apPass[8] = 0;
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
  WiFi.setAutoReconnect(true);
  if (WiFi.status() != WL_CONNECTED && savedSsid.length()) WiFi.begin(savedSsid.c_str(), savedPass.c_str());
  st = Off;
  Serial.println("[wifi] 热点关了");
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
        for (auto& e : nets) if (e.first == s) { dup = true; e.second = std::max(e.second, (int)WiFi.RSSI(i)); }
        if (!dup) nets.push_back({s, WiFi.RSSI(i)});
      }
      std::sort(nets.begin(), nets.end(), [](auto& a, auto& b) { return a.second > b.second; });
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
        WiFi.disconnect(false, false);
        WiFi.begin(newSsid.c_str(), newPass.c_str());
        doneMs = now;
        Serial.printf("[wifi] 正在连 %s\n", newSsid.c_str());
      } else if (!connectAtMs) {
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
          Serial.printf("[wifi] 没连上 %s，热点还开着，可以再试\n", newSsid.c_str());
          WiFi.disconnect(false, false);   // 别接着找：热点停在原信道，手机上能再试；关热点时再连回原来的网络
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
