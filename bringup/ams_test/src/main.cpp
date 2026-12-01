// bringup/ams_test/src/main.cpp
// PLAN.md 第 10 步：可行性测试。屏 2 当蓝牙外设，让 iPhone 连进来，
// 再在同一条连接上读 iPhone 的 AMS（正在放的歌）。这一版只往串口打，不点屏。
// 同时开 ESP-NOW（信道 1）统计收包数，用来测和蓝牙一起开时丢多少包。
//
// 蓝牙用 ESP-IDF 自带的 NimBLE（ble_gattc_* / ble_gap_*），不用第三方库。
// Arduino 的 BLEClient::connect() 遇到已有连接会直接失败，所以不用 Arduino 的 BLE 封装。
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_heap_caps.h>
#include <mutex>
#include <string>

#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include "ams_parse.h"
#include "music_view.h"
#include "text.h"
#include "bg.h"
#include "dial.h"
#include "angle_style.h"
#include "idle_view.h"
#include "settings_view.h"
#include "link.h"
#include "move_detect.h"
#include "lag_comp.h"
#include "calib.h"
#include "board.h"
#include "wifi_setup.h"
#include "ble_hid.h"
#include <Preferences.h>
#include <time.h>
#include "gesture.h"
#include "touch.h"
#include "cover.h"
#include "esp_lcd_panel_rgb.h"
#if __has_include("wifi_secrets.h")
#include "wifi_secrets.h"   // 用户自己写的 Wi‑Fi 名字和密码，不进版本库
#define HAVE_WIFI 1
#endif
#include "esp_partition.h"
#include "esp_timer.h"
#include "esp_lcd_panel_ops.h"
#include "Display_ST7701.h"   // 屏幕驱动拷自 bringup/lcd_test/src（原件出自微雪例程）
#include "TCA9554PWR.h"
#include "I2C_Driver.h"
#include "logtee.h"   // 日志同时从 USB 口和 UART 口出（要放在所有 include 后面）

extern "C" void ble_store_config_init(void);

// Arduino 启动时会把没用到的蓝牙内存释放掉；告诉它我们要用 BLE。
extern "C" bool bleInUse(void) { return true; }

static const char* DEVICE_NAME = board::SCREEN_NAME;   // 屏 1 WALL-ANGLE-KT，屏 2 WALL-ANGLE-S
static const char* PREF_NS = "yanu";   // 设置、手机名字存在 NVS 的这个命名空间
static const int BACKLIGHT_PIN = 6;
static const int BOOT_KEY_PIN = 0;
static const int MAX_PHONES = 3;                 // NimBLE 配置：最多 3 个绑定、3 条连接
static const uint32_t PAIR_WINDOW_MS = 3 * 60 * 1000;
static const uint32_t UNKNOWN_KICK_MS = 10 * 1000;  // 连上后这么久还没加密就踢掉

// ---------- UUID ----------
static ble_uuid128_t makeUuid(const char* s) {
  // "89D3502B-0F36-433A-8EF4-C502AD55F8DC" -> NimBLE 的小端字节序
  uint8_t be[16];
  int n = 0;
  for (const char* p = s; *p && n < 32; ++p) {
    if (*p == '-') continue;
    char c = *p;
    int v = (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : c - 'A' + 10;
    if (n % 2 == 0) be[n / 2] = v << 4; else be[n / 2] |= v;
    ++n;
  }
  ble_uuid128_t u;
  u.u.type = BLE_UUID_TYPE_128;
  for (int i = 0; i < 16; ++i) u.value[i] = be[15 - i];
  return u;
}
static ble_uuid128_t UUID_AMS, UUID_ENTITY_UPDATE, UUID_ENTITY_ATTR, UUID_REMOTE_CMD;
// 苹果通知服务 ANCS。只用它的 UUID 做广播里的“服务请求”：iPhone 的蓝牙设置只列出请求了 ANCS 的配件。
// 我们不订阅通知内容。
static ble_uuid128_t UUID_ANCS;
static const ble_uuid16_t UUID_CCCD = BLE_UUID16_INIT(0x2902);
static const ble_uuid16_t UUID_DEVICE_NAME = BLE_UUID16_INIT(0x2A00);

// ---------- 每部手机一份状态 ----------
enum class Stage { Free, Connected, Encrypted, Discovering, Subscribing, Ready, Failed };
static const char* stageName(Stage s) {
  switch (s) {
    case Stage::Free: return "free";
    case Stage::Connected: return "connected";
    case Stage::Encrypted: return "encrypted";
    case Stage::Discovering: return "discovering";
    case Stage::Subscribing: return "subscribing";
    case Stage::Ready: return "ready";
    case Stage::Failed: return "failed";
  }
  return "?";
}

struct Phone {
  Stage stage = Stage::Free;
  uint16_t conn = BLE_HS_CONN_HANDLE_NONE;
  uint32_t connectedMs = 0;
  bool newlyPaired = false;
  int discoverTries = 0;
  uint32_t retryAtMs = 0;
  // 句柄
  uint16_t svcStart = 0, svcEnd = 0;
  uint16_t euVal = 0, euEnd = 0, euCccd = 0;
  uint16_t eaVal = 0;
  uint16_t rcVal = 0, rcEnd = 0, rcCccd = 0;   // Remote Command：暂停、切歌
  uint32_t rcSupported = 0;                  // 手机说现在能用哪些命令（位图）
  uint16_t nextChrDef = 0;  // 发现特征时用来算上一个特征的结束句柄
  // 数据
  std::string name, app, artist, title, album;
  float duration = -1;
  ams::Playback pb;
  uint32_t pbAtMs = 0;
  uint32_t playStartedMs = 0;  // 最近一次进入“播放”的时间，用来选显示谁
  int truncatedSeen = 0;
  uint32_t titleChangedMs = 0;   // 歌名最近一次变化（等稳定 1 秒再显示）
  uint32_t durationMs = 0;       // 最近一次收到时长
  bool durationRequested = false;
  uint32_t pausedAtMs = 0;
  bool lyricMode = false;        // 网易云“锁屏歌词”：歌名字段被歌词占了
  uint32_t notifies = 0;
  // 被截断时要补读的属性（一次只补一个）
  int pendingEntity = -1, pendingAttr = -1;
  std::string longRead;
  // 补读排队：切歌快的时候，上一首的补读还没回来，新歌的截断歌名又到了。
  // want：还要补读哪些（位 0 歌名、位 1 歌手）；truncX：触发补读的那一截；pendingTrunc：正在补读的那一截。
  uint8_t want = 0;
  std::string truncTitle, truncArtist, pendingTrunc;
};

static Phone phones[MAX_PHONES];
static uint32_t frames = 0, frameMsSum = 0;   // 画面帧数统计（打印用）
static std::recursive_mutex mtx;  // 保护 phones[]：蓝牙任务写，loop() 读

static ble_addr_t bondedAtConnect[MAX_PHONES][8];
static int bondedCountAtConnect[MAX_PHONES];

static uint8_t ownAddrType;
static volatile bool pairingOpen = false;
static volatile bool bleSynced = false;
// 写闪存时外接 PSRAM 会被整个暂停，屏幕取不到数据、画面错开几行。可能写闪存的地方（存设置、蓝牙配对 / 连接、
// Wi‑Fi 连上）都记一下，主循环过一会儿让屏幕重新对齐（见 realignPanel）。哪个任务里都能调。
static volatile uint32_t realignAtMs = 0;
static void printLiveAngle();   // 定义在 updateLive 后面
static uint32_t zeroSetMs = 0;
static int zeroCh = 0;   // 校准页现在校的是哪面墙（屏 1 点墙名换）
static int calTarget = 0;                // 校准页上“墙上是”选的角度
static const char* calMsg = nullptr;     // 校准页最下面一行的提示（显示 3 秒）
static bool calWarn = false;
static uint32_t calMsgMs = 0, clearArmMs = 0, stepHoldMs = 0, stepRepeatMs = 0;
static int stepDir = 0;   // 刚点过“设为 0°”的时间（按钮闪 2 秒“已设好”，这 2 秒里再点不算）
static void requestRealign() { realignAtMs = millis() + 150; if (!realignAtMs) realignAtMs = 1; }
void wifiSavedHook() { requestRealign(); }   // wifi_setup.cpp 存完新密码时调
static uint32_t pairingUntilMs = 0;

// ---------- ESP-NOW 统计 ----------
static volatile uint32_t espnowPackets = 0;
static volatile uint32_t espnowLastSeq = 0, espnowSeqGaps = 0;
static volatile uint32_t espnowLastMs = 0, espnowMaxGapMs = 0;

// 墙后传感器的包（link.h）。回调在 Wi‑Fi 任务里，只校验、存下每个通道最新一包，处理放主循环。
// 只收 board.h 里这块屏名单上的传感器（屏 1：K、T；屏 2：S），按 MAC 分通道，seq 分开记；别的设备一律不理。
static portMUX_TYPE rxMux = portMUX_INITIALIZER_UNLOCKED;
static wlink::Packet rxPkt[board::CH_N];
static volatile bool rxNew[board::CH_N];
static volatile uint32_t chLastMs[board::CH_N], chLastSeq[board::CH_N];
static volatile int chRssiSum[board::CH_N], chRssiN[board::CH_N], chRssiMin[board::CH_N];   // 收到的信号强度（dBm），每 2 秒清零
static int chConfigured() { int n = 0; for (auto& c : board::CHANNELS) if (!board::unset(c.mac)) ++n; return n; }
static int chOf(const uint8_t* mac) {
  for (int i = 0; i < board::CH_N; ++i)
    if (!board::unset(board::CHANNELS[i].mac) && memcmp(board::CHANNELS[i].mac, mac, 6) == 0) return i;
  return -1;
}
static volatile uint32_t espnowBad = 0, espnowOther = 0, espnowAll = 0;
static uint8_t espnowLastSrc[6];
static volatile int espnowLastLen = 0;
static void onEspNow(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  uint32_t now = millis();
  wlink::Packet p;
  ++espnowAll;
  memcpy(espnowLastSrc, info->src_addr, 6);
  espnowLastLen = len;
  if (wlink::isHello(data, len)) return;   // 别的屏的“我在这”，不是角度
  int c = chOf(info->src_addr);
  if (c < 0) { ++espnowOther; return; }    // 不是我的传感器
  if (!wlink::decode(data, len, p)) { ++espnowBad; return; }
  if (chLastMs[c]) {
    uint32_t gap = now - chLastMs[c];
    if (gap > espnowMaxGapMs) espnowMaxGapMs = gap;
    if (p.seq > chLastSeq[c] + 1) espnowSeqGaps += p.seq - chLastSeq[c] - 1;
    if (p.seq == chLastSeq[c]) return;     // 重复包不更新
  }
  chLastMs[c] = now;
  chLastSeq[c] = p.seq;
  if (info->rx_ctrl) {
    int r = info->rx_ctrl->rssi;
    chRssiSum[c] += r; ++chRssiN[c];
    if (!chRssiMin[c] || r < chRssiMin[c]) chRssiMin[c] = r;
  }
  espnowLastMs = now;
  ++espnowPackets;
  portENTER_CRITICAL_ISR(&rxMux);
  rxPkt[c] = p;
  rxNew[c] = true;
  portEXIT_CRITICAL_ISR(&rxMux);
}

static bool startEspNow() {
  if (esp_now_init() != ESP_OK) { Serial.println("ESP-NOW 初始化失败"); return false; }
  esp_now_register_recv_cb(onEspNow);
  esp_now_peer_info_t peer = {};   // 广播“我在这个信道”用
  memset(peer.peer_addr, 0xFF, 6);
  peer.channel = 0;                // 跟着当前信道
  peer.ifidx = WIFI_IF_STA;
  esp_now_add_peer(&peer);
  return true;
}

// ---------- 工具 ----------
static Phone* findPhone(uint16_t conn) {
  for (auto& p : phones)
    if (p.stage != Stage::Free && p.conn == conn) return &p;
  return nullptr;
}
static int phoneIndex(const Phone* p) { return (int)(p - phones); }
static int connectedCount() {
  int n = 0;
  for (auto& p : phones) if (p.stage != Stage::Free) ++n;
  return n;
}

static void startAdvertising();
static int gapEvent(struct ble_gap_event* event, void* arg);
static void startDiscovery(Phone& p);
static void subscribeNext(Phone& p);

static void openPairing(uint32_t ms) {
  pairingOpen = true;
  pairingUntilMs = millis() + ms;
  ble_hs_cfg.sm_bonding = 1;
  Serial.printf("[pair] 配对窗口打开 %lu 秒\n", (unsigned long)(ms / 1000));
  if (bleSynced) { ble_gap_adv_stop(); startAdvertising(); }   // 换成带“遥控器”的广播
}
static void closePairing() {
  pairingOpen = false;
  // 窗口关着时，新设备即使走完配对也不存绑定；已绑定的手机用旧密钥加密，不受影响。
  ble_hs_cfg.sm_bonding = 0;
  Serial.println("[pair] 配对窗口关闭");
  if (bleSynced) { ble_gap_adv_stop(); startAdvertising(); }
}

// ---------- 补读被截断的值：写 Entity Attribute，再长读 ----------
static void requestFullValue(Phone& p, uint8_t entity, uint8_t attr);
// 排队里还有要补读的就发下一个（一次只能补一个）
static void requestNext(Phone& p) {
  if (p.pendingEntity >= 0 || !p.want) return;
  if (p.want & 1) { p.want &= ~1; p.pendingTrunc = p.truncTitle; requestFullValue(p, ams::ENTITY_TRACK, ams::TRACK_TITLE); }
  else if (p.want & 2) { p.want &= ~2; p.pendingTrunc = p.truncArtist; requestFullValue(p, ams::ENTITY_TRACK, ams::TRACK_ARTIST); }
}
// 补读回来的全文要和当时那一截对得上（开头一样；截断处可能切在汉字中间，比较时去掉最后 3 个字节），
// 并且这期间屏上存的还是那一截（没换歌）——不然就是上一首的，扔掉
static bool fullMatches(const std::string& full, const std::string& trunc, const std::string& now) {
  if (trunc.empty() || now != trunc) return false;
  size_t k = trunc.size() > 3 ? trunc.size() - 3 : trunc.size();
  return full.size() >= k && full.compare(0, k, trunc, 0, k) == 0;
}
static int onLongRead(uint16_t conn, const struct ble_gatt_error* err, struct ble_gatt_attr* attr, void*) {
  std::lock_guard<std::recursive_mutex> lk(mtx);
  Phone* p = findPhone(conn);
  if (!p) return 0;
  if (err->status == 0 && attr) {
    uint16_t len = OS_MBUF_PKTLEN(attr->om);
    std::string chunk(len, '\0');
    ble_hs_mbuf_to_flat(attr->om, &chunk[0], len, nullptr);
    p->longRead += chunk;
    return 0;
  }
  if (err->status == BLE_HS_EDONE) {
    if (p->pendingEntity == ams::ENTITY_TRACK) {
      bool stale = false;
      if (p->pendingAttr == ams::TRACK_TITLE) {
        if (fullMatches(p->longRead, p->pendingTrunc, p->title)) p->title = p->longRead;
        else stale = true;
      }
      if (p->pendingAttr == ams::TRACK_ARTIST) {
        if (fullMatches(p->longRead, p->pendingTrunc, p->artist)) p->artist = p->longRead;
        else stale = true;
      }
      if (stale) Serial.printf("[ams%d] 补读回来的是上一首的（%s），扔掉\n", phoneIndex(p), p->longRead.c_str());
      if (p->pendingAttr == ams::TRACK_DURATION) {
        float v;
        p->duration = (ams::parseFloat(p->longRead, v) && v > 0) ? v : -1;
        p->durationMs = millis();
      }
    }
    Serial.printf("[ams%d] 补读全文 %d/%d: %s\n", phoneIndex(p), p->pendingEntity, p->pendingAttr, p->longRead.c_str());
  } else {
    Serial.printf("[ams%d] 补读失败 status=%d\n", phoneIndex(p), err->status);
  }
  p->pendingEntity = p->pendingAttr = -1;
  p->longRead.clear();
  p->pendingTrunc.clear();
  requestNext(*p);   // 补读期间又来了截断的新歌名：接着补
  return 0;
}

static int onEaWritten(uint16_t conn, const struct ble_gatt_error* err, struct ble_gatt_attr*, void*) {
  std::lock_guard<std::recursive_mutex> lk(mtx);
  Phone* p = findPhone(conn);
  if (!p) return 0;
  if (err->status != 0) {
    Serial.printf("[ams%d] 写 Entity Attribute 失败 status=%d\n", phoneIndex(p), err->status);
    p->pendingEntity = p->pendingAttr = -1;
    requestNext(*p);
    return 0;
  }
  p->longRead.clear();
  int rc = ble_gattc_read_long(conn, p->eaVal, 0, onLongRead, nullptr);
  if (rc != 0) {
    Serial.printf("[ams%d] 长读启动失败 rc=%d\n", phoneIndex(p), rc);
    p->pendingEntity = p->pendingAttr = -1;
  }
  return 0;
}

static void requestFullValue(Phone& p, uint8_t entity, uint8_t attr) {
  if (!p.eaVal || p.pendingEntity >= 0) return;
  p.pendingEntity = entity;
  p.pendingAttr = attr;
  uint8_t cmd[2] = {entity, attr};
  int rc = ble_gattc_write_flat(p.conn, p.eaVal, cmd, 2, onEaWritten, nullptr);
  if (rc != 0) {
    Serial.printf("[ams%d] 写 Entity Attribute 启动失败 rc=%d\n", phoneIndex(&p), rc);
    p.pendingEntity = p.pendingAttr = -1;
  }
}

// ---------- 收到 AMS 通知 ----------
static void setTitle(Phone& p, const std::string& t) {
  if (t == p.title) return;
  p.title = t;
  p.titleChangedMs = millis();
  p.durationRequested = false;
  // 时长和歌名在同一批里先后到（Apple Music 先发时长）；歌名变了而时长不是刚到的，就当时长作废，稍后主动读
  if (millis() - p.durationMs > 500) p.duration = -1;
}

static bool endsWith(const std::string& s, const std::string& tail) {
  return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

static void handleNotify(Phone& p, const uint8_t* d, size_t n) {
  ams::Update u;
  if (!ams::parseUpdate(d, n, u)) return;
  ++p.notifies;
  if (u.truncated()) ++p.truncatedSeen;
  if (u.entity == ams::ENTITY_TRACK) {
    if (u.attr == ams::TRACK_TITLE) {
      if (!p.lyricMode) setTitle(p, u.value);
    } else if (u.attr == ams::TRACK_ARTIST) {
      // 网易云锁屏歌词：歌手字段变成“歌手/歌名”，歌名字段放歌词。认出来以后按最后一个“/”拆。
      if (!p.lyricMode && p.app == "网易云音乐" && !p.title.empty() && endsWith(u.value, "/" + p.title)) {
        p.lyricMode = true;
        Serial.printf("[ams%d] 认出网易云锁屏歌词，改从歌手字段拆歌名\n", phoneIndex(&p));
      }
      if (p.lyricMode) {
        size_t k = u.value.rfind('/');
        if (k != std::string::npos) {
          p.artist = u.value.substr(0, k);
          setTitle(p, u.value.substr(k + 1));
        } else {
          p.artist = u.value;
        }
      } else {
        p.artist = u.value;
      }
    } else if (u.attr == ams::TRACK_ALBUM) {
      p.album = u.value;
    } else if (u.attr == ams::TRACK_DURATION) {
      float v;
      p.duration = (ams::parseFloat(u.value, v) && v > 0) ? v : -1;
      p.durationMs = millis();
    }
    if ((u.attr == ams::TRACK_TITLE || u.attr == ams::TRACK_ARTIST) && !p.lyricMode) {
      uint8_t bit = u.attr == ams::TRACK_TITLE ? 1 : 2;
      std::string& tr = u.attr == ams::TRACK_TITLE ? p.truncTitle : p.truncArtist;
      if (u.truncated()) { tr = u.value; p.want |= bit; }
      else { tr.clear(); p.want &= ~bit; }   // 这次是全的，不用补了
      requestNext(p);
    }
  } else if (u.entity == ams::ENTITY_PLAYER) {
    if (u.attr == ams::PLAYER_NAME) {
      if (u.value != p.app) p.lyricMode = false;
      p.app = u.value;
    } else if (u.attr == ams::PLAYER_PLAYBACK_INFO) {
      ams::Playback pb;
      if (ams::parsePlayback(u.value, pb)) {
        if (pb.state == ams::STATE_PLAYING && p.pb.state != ams::STATE_PLAYING) p.playStartedMs = millis();
        if (pb.state != ams::STATE_PLAYING && p.pb.state == ams::STATE_PLAYING) p.pausedAtMs = millis();
        p.pb = pb;
        p.pbAtMs = millis();
      }
    }
  }
  Serial.printf("[ams%d] 通知 e=%u a=%u f=%u: %s\n", phoneIndex(&p), u.entity, u.attr, u.flags, u.value.c_str());
}

// ---------- 订阅流程：CCCD → Track → Player ----------
static int onRcDsc(uint16_t conn, const struct ble_gatt_error* err, uint16_t, const struct ble_gatt_dsc* dsc, void*);

static int onSubscribeStep(uint16_t conn, const struct ble_gatt_error* err, struct ble_gatt_attr*, void* arg) {
  std::lock_guard<std::recursive_mutex> lk(mtx);
  Phone* p = findPhone(conn);
  if (!p) return 0;
  int step = (int)(intptr_t)arg;
  if (err->status != 0) {
    Serial.printf("[ams%d] 订阅第 %d 步失败 status=0x%x\n", phoneIndex(p), step, err->status);
    p->stage = Stage::Failed;
    return 0;
  }
  if (step == 0) {  // CCCD 已打开 → 写 Track 要的属性
    static const uint8_t track[] = {ams::ENTITY_TRACK, ams::TRACK_ARTIST, ams::TRACK_ALBUM, ams::TRACK_TITLE, ams::TRACK_DURATION};
    ble_gattc_write_flat(conn, p->euVal, track, sizeof(track), onSubscribeStep, (void*)1);
  } else if (step == 1) {  // → 写 Player 要的属性
    static const uint8_t player[] = {ams::ENTITY_PLAYER, ams::PLAYER_NAME, ams::PLAYER_PLAYBACK_INFO};
    ble_gattc_write_flat(conn, p->euVal, player, sizeof(player), onSubscribeStep, (void*)2);
  } else if (step == 2 && p->rcVal) {  // → 找 Remote Command 的 CCCD，订阅它（才能发暂停、切歌）
    ble_gattc_disc_all_dscs(conn, p->rcVal, p->rcEnd, onRcDsc, nullptr);
  } else {
    p->stage = Stage::Ready;
    Serial.printf("[ams%d] 订阅完成，MTU=%u，遥控%s\n", phoneIndex(p), ble_att_mtu(conn), p->rcCccd ? "可用" : "不可用");
    requestRealign();
  }
  return 0;
}

static int onRcDsc(uint16_t conn, const struct ble_gatt_error* err, uint16_t, const struct ble_gatt_dsc* dsc, void*) {
  std::lock_guard<std::recursive_mutex> lk(mtx);
  Phone* p = findPhone(conn);
  if (!p) return 0;
  if (err->status == 0) {
    if (ble_uuid_cmp(&dsc->uuid.u, &UUID_CCCD.u) == 0) p->rcCccd = dsc->handle;
    return 0;
  }
  if (!p->rcCccd) {  // 没有就算了，只是不能遥控
    p->stage = Stage::Ready;
    Serial.printf("[ams%d] 订阅完成（没找到遥控的 CCCD）\n", phoneIndex(p));
    return 0;
  }
  static const uint8_t on[2] = {0x01, 0x00};
  ble_gattc_write_flat(conn, p->rcCccd, on, 2, onSubscribeStep, (void*)3);
  return 0;
}

static int onDsc(uint16_t conn, const struct ble_gatt_error* err, uint16_t chrVal, const struct ble_gatt_dsc* dsc, void*) {
  std::lock_guard<std::recursive_mutex> lk(mtx);
  Phone* p = findPhone(conn);
  if (!p) return 0;
  if (err->status == 0) {
    if (ble_uuid_cmp(&dsc->uuid.u, &UUID_CCCD.u) == 0) p->euCccd = dsc->handle;
    return 0;
  }
  if (err->status != BLE_HS_EDONE || !p->euCccd) {
    Serial.printf("[ams%d] 没找到 Entity Update 的 CCCD（status=%d）\n", phoneIndex(p), err->status);
    p->stage = Stage::Failed;
    return 0;
  }
  p->stage = Stage::Subscribing;
  static const uint8_t on[2] = {0x01, 0x00};  // 打开通知
  ble_gattc_write_flat(conn, p->euCccd, on, 2, onSubscribeStep, (void*)0);
  return 0;
}

static int onChr(uint16_t conn, const struct ble_gatt_error* err, const struct ble_gatt_chr* chr, void*) {
  std::lock_guard<std::recursive_mutex> lk(mtx);
  Phone* p = findPhone(conn);
  if (!p) return 0;
  if (err->status == 0) {
    // 上一个特征的结束句柄 = 这个特征的声明之前
    if (p->euVal && !p->euEnd) p->euEnd = chr->def_handle - 1;
    if (p->rcVal && !p->rcEnd) p->rcEnd = chr->def_handle - 1;
    if (ble_uuid_cmp(&chr->uuid.u, &UUID_ENTITY_UPDATE.u) == 0) p->euVal = chr->val_handle;
    if (ble_uuid_cmp(&chr->uuid.u, &UUID_REMOTE_CMD.u) == 0) p->rcVal = chr->val_handle;
    if (ble_uuid_cmp(&chr->uuid.u, &UUID_ENTITY_ATTR.u) == 0) p->eaVal = chr->val_handle;
    return 0;
  }
  if (err->status != BLE_HS_EDONE || !p->euVal) {
    Serial.printf("[ams%d] 没找到 Entity Update 特征（status=%d）\n", phoneIndex(p), err->status);
    p->stage = Stage::Failed;
    return 0;
  }
  if (!p->euEnd) p->euEnd = p->svcEnd;
  if (p->rcVal && !p->rcEnd) p->rcEnd = p->svcEnd;
  Serial.printf("[ams%d] 特征：EU=%u..%u EA=%u\n", phoneIndex(p), p->euVal, p->euEnd, p->eaVal);
  ble_gattc_disc_all_dscs(conn, p->euVal, p->euEnd, onDsc, nullptr);
  return 0;
}

static int onSvc(uint16_t conn, const struct ble_gatt_error* err, const struct ble_gatt_svc* svc, void*) {
  std::lock_guard<std::recursive_mutex> lk(mtx);
  Phone* p = findPhone(conn);
  if (!p) return 0;
  if (err->status == 0) {
    p->svcStart = svc->start_handle;
    p->svcEnd = svc->end_handle;
    return 0;
  }
  if (!p->svcStart) {
    // AMS 不保证一直在（规范原话），过几秒再找
    p->stage = Stage::Encrypted;
    p->retryAtMs = millis() + 3000;
    Serial.printf("[ams%d] 这次没找到 AMS 服务（第 %d 次），3 秒后再找\n", phoneIndex(p), p->discoverTries);
    return 0;
  }
  Serial.printf("[ams%d] 找到 AMS 服务 %u..%u\n", phoneIndex(p), p->svcStart, p->svcEnd);
  ble_gattc_disc_all_chrs(conn, p->svcStart, p->svcEnd, onChr, nullptr);
  return 0;
}

static std::string phoneKey(const ble_addr_t& a) {
  char b[16];
  snprintf(b, sizeof b, "n%02x%02x%02x%02x%02x%02x", a.val[5], a.val[4], a.val[3], a.val[2], a.val[1], a.val[0]);
  return b;
}
static int onName(uint16_t conn, const struct ble_gatt_error* err, struct ble_gatt_attr* attr, void*) {
  std::lock_guard<std::recursive_mutex> lk(mtx);
  Phone* p = findPhone(conn);
  if (!p) return 0;
  if (err->status == 0 && attr) {
    uint16_t len = OS_MBUF_PKTLEN(attr->om);
    std::string s(len, '\0');
    ble_hs_mbuf_to_flat(attr->om, &s[0], len, nullptr);
    p->name = s;
    struct ble_gap_conn_desc d;
    if (ble_gap_conn_find(conn, &d) == 0) {   // 记下名字，设置页里不在附近的手机也能显示名字
      Preferences pr;
      pr.begin(PREF_NS, false);
      pr.putString(phoneKey(d.peer_id_addr).c_str(), s.c_str());
      pr.end();
      requestRealign();
    }
    return 0;
  }
  // 读完名字（成功或失败）都接着找 AMS
  startDiscovery(*p);
  return 0;
}

static void startDiscovery(Phone& p) {
  p.stage = Stage::Discovering;
  ++p.discoverTries;
  p.svcStart = p.svcEnd = p.euVal = p.euEnd = p.euCccd = p.eaVal = 0;
  int rc = ble_gattc_disc_svc_by_uuid(p.conn, &UUID_AMS.u, onSvc, nullptr);
  if (rc != 0) {
    Serial.printf("[ams%d] 服务发现启动失败 rc=%d\n", phoneIndex(&p), rc);
    p.stage = Stage::Encrypted;
    p.retryAtMs = millis() + 3000;
  }
}

// ---------- GAP 事件 ----------
static int gapEvent(struct ble_gap_event* event, void*) {
  struct ble_gap_conn_desc desc;
  switch (event->type) {
    case BLE_GAP_EVENT_CONNECT: {
      if (event->connect.status != 0) {
        Serial.printf("[gap] 连接失败 status=%d\n", event->connect.status);
        startAdvertising();
        return 0;
      }
      std::lock_guard<std::recursive_mutex> lk(mtx);
      Phone* slot = nullptr;
      for (auto& p : phones) if (p.stage == Stage::Free) { slot = &p; break; }
      if (!slot) {
        ble_gap_terminate(event->connect.conn_handle, BLE_ERR_REM_USER_CONN_TERM);
        return 0;
      }
      *slot = Phone();
      slot->stage = Stage::Connected;
      slot->conn = event->connect.conn_handle;
      slot->connectedMs = millis();
      int i = phoneIndex(slot);
      bondedCountAtConnect[i] = 0;
      ble_store_util_bonded_peers(bondedAtConnect[i], &bondedCountAtConnect[i], 8);
      Serial.printf("[gap] 手机连上 slot=%d conn=%u（已绑定 %d 部）\n", i, slot->conn, bondedCountAtConnect[i]);
      // 外设主动请求加密：已绑定的直接用旧密钥，新的会在 iPhone 上弹配对确认
      ble_gap_security_initiate(slot->conn);
      if (connectedCount() < MAX_PHONES) startAdvertising();
      return 0;
    }
    case BLE_GAP_EVENT_DISCONNECT: {
      requestRealign();
      std::lock_guard<std::recursive_mutex> lk(mtx);
      Phone* p = findPhone(event->disconnect.conn.conn_handle);
      if (p) {
        Serial.printf("[gap] 手机断开 slot=%d reason=0x%x\n", phoneIndex(p), event->disconnect.reason);
        *p = Phone();
      }
      startAdvertising();
      return 0;
    }
    case BLE_GAP_EVENT_ENC_CHANGE: {
      std::lock_guard<std::recursive_mutex> lk(mtx);
      Phone* p = findPhone(event->enc_change.conn_handle);
      if (!p) return 0;
      if (event->enc_change.status != 0) {
        Serial.printf("[gap] slot=%d 加密失败 status=%d\n", phoneIndex(p), event->enc_change.status);
        ble_gap_terminate(p->conn, BLE_ERR_REM_USER_CONN_TERM);
        return 0;
      }
      if (ble_gap_conn_find(p->conn, &desc) != 0) return 0;
      int i = phoneIndex(p);
      bool known = false;
      for (int k = 0; k < bondedCountAtConnect[i]; ++k)
        if (ble_addr_cmp(&bondedAtConnect[i][k], &desc.peer_id_addr) == 0) known = true;
      p->newlyPaired = !known;
      Serial.printf("[gap] slot=%d 加密成功，%s，bonded=%d\n", i, known ? "老手机" : "新配对", desc.sec_state.bonded);
      if (!known && !pairingOpen) {
        Serial.printf("[gap] slot=%d 配对窗口没开，踢掉这部新手机\n", i);
        ble_store_util_delete_peer(&desc.peer_id_addr);
        ble_gap_terminate(p->conn, BLE_ERR_REM_USER_CONN_TERM);
        return 0;
      }
      p->stage = Stage::Encrypted;
      requestRealign();   // 新配对会写闪存（存绑定）
      // 先读手机名字（GAP Device Name），读完再找 AMS
      if (ble_gattc_read_by_uuid(p->conn, 1, 0xFFFF, &UUID_DEVICE_NAME.u, onName, nullptr) != 0) startDiscovery(*p);
      return 0;
    }
    case BLE_GAP_EVENT_REPEAT_PAIRING: {
      // 手机删过这个配件、想重新配对：窗口开着才允许，删掉旧绑定重来
      if (!pairingOpen) return BLE_GAP_REPEAT_PAIRING_IGNORE;
      if (ble_gap_conn_find(event->repeat_pairing.conn_handle, &desc) == 0) ble_store_util_delete_peer(&desc.peer_id_addr);
      Serial.println("[gap] 手机要求重新配对，已删旧绑定");
      return BLE_GAP_REPEAT_PAIRING_RETRY;
    }
    case BLE_GAP_EVENT_NOTIFY_RX: {
      std::lock_guard<std::recursive_mutex> lk(mtx);
      Phone* p = findPhone(event->notify_rx.conn_handle);
      if (!p) return 0;
      uint8_t buf[600];
      uint16_t len = 0;
      ble_hs_mbuf_to_flat(event->notify_rx.om, buf, sizeof(buf), &len);
      if (event->notify_rx.attr_handle == p->euVal) handleNotify(*p, buf, len);
      else if (event->notify_rx.attr_handle == p->rcVal) {  // 手机说现在支持哪些遥控命令
        p->rcSupported = 0;
        for (int i = 0; i < len; ++i) if (buf[i] < 32) p->rcSupported |= 1u << buf[i];
        Serial.printf("[ams%d] 可用遥控命令位图 0x%x\n", phoneIndex(p), (unsigned)p->rcSupported);
      }
      return 0;
    }
    case BLE_GAP_EVENT_MTU:
      Serial.printf("[gap] conn=%u MTU=%u\n", event->mtu.conn_handle, event->mtu.value);
      return 0;
    case BLE_GAP_EVENT_ADV_COMPLETE:
      startAdvertising();
      return 0;
    default:
      return 0;
  }
}

// ---------- 广播：flags + 请求 AMS 服务（solicitation）；名字放扫描回应 ----------
static void startAdvertising() {
  if (ble_gap_adv_active()) return;
  if (connectedCount() >= MAX_PHONES) return;
  uint8_t adv[31];
  int n = 0;
  adv[n++] = 2; adv[n++] = 0x01; adv[n++] = 0x06;          // Flags: LE General Discoverable, BR/EDR 不支持
  if (pairingOpen) {
    // 配对窗口开着：说自己是 HID 输入设备（外观 0x03C0 + HID 服务 0x1812），名字也放进主广播包。
    // iPhone 的“设置 → 蓝牙”只列这类设备。（外观标成“遥控器”0x0180 时 iPhone 不列，2026-11-27 实测）
    adv[n++] = 3; adv[n++] = 0x19; adv[n++] = 0xC0; adv[n++] = 0x03;   // Appearance：通用 HID
    adv[n++] = 3; adv[n++] = 0x03; adv[n++] = 0x12; adv[n++] = 0x18;   // 16 位服务列表：HID
    size_t nl = strlen(DEVICE_NAME);
    adv[n++] = (uint8_t)(nl + 1); adv[n++] = 0x09;                    // Complete Local Name
    memcpy(adv + n, DEVICE_NAME, nl); n += nl;
  } else {
    adv[n++] = 17; adv[n++] = 0x15;                        // 128 位服务请求（Service Solicitation）：ANCS
    memcpy(adv + n, UUID_ANCS.value, 16); n += 16;
  }
  ble_gap_adv_set_data(adv, n);
  uint8_t rsp[2 + 16];
  size_t nl = strlen(DEVICE_NAME);
  rsp[0] = (uint8_t)(nl + 1); rsp[1] = 0x09;               // Complete Local Name
  memcpy(rsp + 2, DEVICE_NAME, nl);
  ble_gap_adv_rsp_set_data(rsp, (int)(nl + 2));

  struct ble_gap_adv_params params = {};
  params.conn_mode = BLE_GAP_CONN_MODE_UND;
  params.disc_mode = BLE_GAP_DISC_MODE_GEN;
  params.itvl_min = 160;  // 100 ms（单位 0.625 ms）
  params.itvl_max = 240;  // 150 ms
  int rc = ble_gap_adv_start(ownAddrType, nullptr, BLE_HS_FOREVER, &params, gapEvent, nullptr);
  if (rc != 0 && rc != BLE_HS_EALREADY) Serial.printf("[gap] 广播启动失败 rc=%d\n", rc);
}

static void onSync() {
  bleSynced = true;
  ble_hs_util_ensure_addr(0);
  ble_hs_id_infer_auto(0, &ownAddrType);
  uint8_t a[6] = {0};
  ble_hs_id_copy_addr(ownAddrType, a, nullptr);
  Serial.printf("[ble] 就绪，地址 %02x:%02x:%02x:%02x:%02x:%02x\n", a[5], a[4], a[3], a[2], a[1], a[0]);
  startAdvertising();
}
static void onReset(int reason) { Serial.printf("[ble] 协议栈重置 reason=%d\n", reason); }
static void hostTask(void*) {
  nimble_port_run();
  nimble_port_freertos_deinit();
}

// ---------- 串口状态（每 2 秒打一次；开机最早的输出常常读不到，所以重复打） ----------
static void printStatus() {
  uint32_t now = millis();
  Serial.println("----");
  {
    uint8_t ch = 0; wifi_second_chan_t sc;
    esp_wifi_get_channel(&ch, &sc);
    Serial.printf("Wi‑Fi：%s，信道 %u；封面：%s；画面 %u 帧/2 秒，每帧 %u ms\n",
                  WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString().c_str() : "没连上", ch,
                  cover::lastStatus().c_str(), (unsigned)frames, frames ? (unsigned)(frameMsSum / frames) : 0);
    frames = 0; frameMsSum = 0;
  }
  Serial.printf("ram 内部剩余 %u B，PSRAM 剩余 %u B；ESP-NOW 这 2 秒收 %u 包（应收 %d），丢 %u，坏包 %u，别的设备 %u，最长空档 %u ms\n",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                (unsigned)espnowPackets, 20 * chConfigured(), (unsigned)espnowSeqGaps, (unsigned)espnowBad, (unsigned)espnowOther, (unsigned)espnowMaxGapMs);
  printLiveAngle();
  Serial.printf("ESP-NOW 收到的所有包 %u，最后一个来自 %02X:%02X:%02X:%02X:%02X:%02X，%d 字节\n", (unsigned)espnowAll, espnowLastSrc[0], espnowLastSrc[1],
                espnowLastSrc[2], espnowLastSrc[3], espnowLastSrc[4], espnowLastSrc[5], espnowLastLen);
  espnowAll = 0;
  for (int i = 0; i < board::CH_N; ++i) {
    if (chRssiN[i]) Serial.printf("信号 %c：这 2 秒 %d 包，平均 %d dBm，最弱 %d dBm（-80 以下就危险了）\n", board::CHANNELS[i].letter, chRssiN[i],
                                  chRssiSum[i] / chRssiN[i], chRssiMin[i]);
    chRssiSum[i] = chRssiN[i] = chRssiMin[i] = 0;
  }
  for (auto& c : board::CHANNELS)
    if (!board::unset(c.mac)) Serial.printf("只收传感器 %c %02X:%02X:%02X:%02X:%02X:%02X\n", c.letter, c.mac[0], c.mac[1], c.mac[2], c.mac[3], c.mac[4], c.mac[5]);
  espnowPackets = 0; espnowSeqGaps = 0; espnowMaxGapMs = 0; espnowBad = 0; espnowOther = 0;
  int bonds = 0;
  ble_addr_t tmp[8];
  ble_store_util_bonded_peers(tmp, &bonds, 8);
  Serial.printf("蓝牙：%s，广播%s，已绑定 %d 部，连着 %d 部，配对窗口%s\n", bleSynced ? "已就绪" : "未就绪",
                ble_gap_adv_active() ? "中" : "停了", bonds, connectedCount(),
                pairingOpen ? "开着" : "关着（按住 BOOT 3 秒打开；10 秒清空绑定）");
  std::lock_guard<std::recursive_mutex> lk(mtx);
  int show = -1;
  uint32_t best = 0;
  for (int i = 0; i < MAX_PHONES; ++i) {
    Phone& p = phones[i];
    if (p.stage == Stage::Free) continue;
    float el = ams::currentElapsed(p.pb, p.pbAtMs, now);
    Serial.printf("[%d] %s 名字=%s App=%s 状态=%d 歌手=%s 歌名=%s 时长=%.0f 进度=%.0f 通知=%u 截断=%d\n", i,
                  stageName(p.stage), p.name.c_str(), p.app.c_str(), p.pb.state, p.artist.c_str(), p.title.c_str(),
                  p.duration, p.pb.state == ams::STATE_PLAYING ? el : p.pb.elapsed, (unsigned)p.notifies, p.truncatedSeen);
    if (p.stage == Stage::Ready && p.pb.state == ams::STATE_PLAYING && !p.title.empty() && p.playStartedMs >= best) {
      best = p.playStartedMs;
      show = i;
    }
  }
  if (show >= 0) Serial.printf("屏上该显示：[%d] %s — %s\n", show, phones[show].title.c_str(), phones[show].artist.c_str());
  else Serial.println("屏上该显示：（没有在放的歌，屏幕全黑）");
}


// ================= 屏幕：显示正在放的歌 =================
// 画面 = 模糊封面慢慢流动的背景（bg.h）+ 歌名歌手（text.h）+ 进度弧。
// 封面在 cover.cpp 里联网查；没查到之前（或没网）用按歌名算的颜色。
// 设置（存在 NVS 里，断电不丢；设置页里改）
struct Cfg {
  float blMusic = 0.70f;   // 歌名画面亮度（感知亮度；占空比 = 0.70^2.2 ≈ 0.46）
  float blAngle = 1.0f;    // 调角度画面亮度（亮底风格再乘 LIGHT_LEVEL）
  float blIdle = 0.60f;    // 闲时树影亮度
  bool idleOn = true;
  int idleFrom = 7, idleTo = 24;   // 闲时时钟显示时段（整点）
  uint32_t styleMask = 0xF;        // 哪几种角度风格参与轮换（位 0–3 = 仪器、logo 长条、纸印、洞石）
  cal::Table cal[board::CH_N];     // 每面墙的校准点（calib.h；NVS：calK / calT / calS）
  int pauseSec = 30;               // 暂停放歌后还亮多久（秒；0 = 一直亮）
  int angleSec = 15;               // 墙停下后调角度画面还亮多久（秒；0 = 一直亮，直到有歌在放）
};
static float wrap180(float d) { while (d > 180) d -= 360; while (d < -180) d += 360; return d; }
static Cfg cfg;
#define MUSIC_LEVEL (cfg.blMusic)
static const int BG_DIM = 125;                 // 背景压暗到 125/256，字才看得清
static int rowDim[480];
static int16_t spanL[480], spanR[480];         // 每行文字层非 0 的范围                        // 文字那一条再压暗一点（bg::textBand）
static const uint32_t STABLE_MS = 1000;        // 歌名稳定这么久才显示
static const uint32_t LOST_KEEP_MS = 3000;     // 手机断开后还亮多久
static const uint32_t FADE_IN_MS = 400, FADE_SWAP_MS = 300, FADE_OUT_MS = 1200;
static const uint32_t ANGLE_OUT_MS = 150, ANGLE_IN_MS = 150;   // 切到角度画面：原来的画面淡出 0.15 秒，角度淡入 0.15 秒（实际用时，不管亮度多少）
static const uint32_t COVER_FADE_MS = 1500;    // 封面到了以后从“算的颜色”过渡到封面

static text::Font fontTitle, fontArtist, fontDigits, fontD170, fontD96, fontL24, fontBig;
static ast::Fonts angleFonts{};
static uint16_t* bgLight[2] = {nullptr, nullptr};   // 纸、洞石两种亮底，开机算一次（各 450 KB，放 PSRAM）
static uint16_t* bgDim = nullptr;                    // 放歌时调角度：压暗的封面背景
static uint16_t* angleBase = nullptr;                // 这次调整的底图：背景 + 刻度、logo、小标注（不动的部分）
static bool haveDim = false;
static const float LIGHT_LEVEL = 0.6f;               // 亮底风格的背光再乘这个，不然比黑底亮太多
// 闲时树影时钟
static uint8_t* shadowMask = nullptr;                // 480×480 影子浓度
static uint8_t* shadowGrain = nullptr;               // 480×480 墙面颗粒
static uint16_t idlePal[64 * idle::GRAIN_LEVELS];
static const int idleLook = 0;                       // idle::LOOKS 里的“暖阳”（2026-11-27 用户在真屏上挑的）
static bool idleReady = false;
static const uint32_t IDLE_FADE_MS = 1500;
static const bool IDLE_CLOCK = false;   // 闲时时钟（树影 + 时间）：2026-12-01 起闲时改显示角度（见 idleAngle），时钟不再用
static const music::Geometry geo;
static uint8_t* textAlpha = nullptr;   // 只有文字，换歌时画一次
static uint8_t* alpha = nullptr;       // 文字 + 进度弧，每秒更新
static uint8_t* lowRes = nullptr;      // 背景低分辨率帧
static uint16_t* fbs[2] = {nullptr, nullptr};
static int backFb = 1;
static SemaphoreHandle_t frameDone = nullptr;
static bool screenOk = false;

static bg::Tex *texCur = nullptr, *texNext = nullptr;   // 各 12 KB，放 PSRAM
static bg::RingPx* ring = nullptr;     // 进度环上的像素（约 7000 个）
static int ringN = 0;
static float arcCol[3] = {241, 239, 232}, arcTarget[3] = {241, 239, 232};   // 进度弧颜色（封面主色）
static int iconKind = 0;               // 触摸反馈图标：0 无、1 暂停、2 播放、3 下一首、4 上一首
static uint32_t iconUntil = 0;
static int iconY = 380;
enum class Mode { Music, Angle, Idle, Settings };   // Idle：没放歌、没调墙时的树影时钟；Settings：设置页
static Mode mode = Mode::Music;
// 长按演示“调角度”：没有墙上的传感器时，用它看角度画面
struct Demo {
  bool active = false;
  uint32_t t0 = 0;
  float a0 = 20, a1 = 40, speed = 3;   // K（单墙时就是这面墙）：度、度/秒
  float b0 = 30, b1 = 30;              // T（两行版才用）
  int style = 0;                       // ast::Style，每次随机，不连着两次一样
  bool dual = false;                   // K、T 一起动的两行版
};
static Demo demo;
static float demoAngle = 20, demoAngleT = 35;
static dial::Whole demoWhole, demoWholeT;
static int lastStyle = -1;
static bool demoReturn = false;   // 演示完回设置页
static uint32_t demoCount = 0;
static gesture::Recognizer gest;
static bool touchOk = false;
static float texMix = 0;               // 0 = 只用 texCur；>0 正在过渡到 texNext
static uint32_t coverReqId = 0;

struct Shown {
  bool has = false;
  int phone = -1;
  std::string title, artist, album;
  float duration = -1;
  bool operator==(const Shown& o) const { return has == o.has && (!has || (title == o.title && artist == o.artist)); }
};
static Shown shown, target;
// 背光：由一个 5 ms 的定时器单独推进，淡入淡出不受画面帧率影响。数值是“感知亮度”，写 PWM 前做 2.2 次方。
static volatile float level = 0;           // 当前 0–1
static volatile float levelGoal = 0;
static volatile float levelPerMs = 0.001f; // 每毫秒变化量
static esp_timer_handle_t blTimer = nullptr;
static uint32_t lostAtMs = 0;
static uint32_t lastArcMs = 0;

static bool validTitle(const std::string& t) {
  return !t.empty() && t != "正在载入…" && t != "Loading…" && t != "Loading...";
}

static void setBacklight(float v) {
  if (v < 0) v = 0;
  if (v > 1) v = 1;
  ledcWrite(LCD_Backlight_PIN, (uint32_t)(powf(v, 2.2f) * 1023 + 0.5f));
}

static void blTick(void*) {
  float l = level, g = levelGoal, step = levelPerMs * 5;
  if (l == g) return;
  l = l < g ? std::min(g, l + step) : std::max(g, l - step);
  level = l;
  setBacklight(l);
}

// 往 goal 淡，fullMs = 从 0 到 1 要多久
static void fadeTo(float goal, uint32_t fullMs) {
  levelPerMs = fullMs ? 1.0f / fullMs : 1.0f;
  levelGoal = goal;
}

static IRAM_ATTR bool onFrameDone(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t*, void*) {
  BaseType_t woke = pdFALSE;
  xSemaphoreGiveFromISR(frameDone, &woke);
  return woke == pdTRUE;
}

static bool fontsOk = false;
static bool mountFont() {
  const esp_partition_t* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, "font");
  if (!part) { Serial.println("[font] 没有 font 分区"); return false; }
  uint8_t head[4];
  if (esp_partition_read(part, 0, head, 4) != ESP_OK || memcmp(head, "YFPK", 4) != 0) {
    Serial.println("[font] font 分区里没有字库包（要先用 esptool 写进去）");
    return false;
  }
  const void* ptr = nullptr;
  esp_partition_mmap_handle_t h;
  if (esp_partition_mmap(part, 0, part->size, ESP_PARTITION_MMAP_DATA, &ptr, &h) != ESP_OK) {
    Serial.println("[font] mmap 失败");
    return false;
  }
  if (!text::loadFromPack(fontTitle, (const uint8_t*)ptr, part->size, 0) ||
      !text::loadFromPack(fontArtist, (const uint8_t*)ptr, part->size, 1) ||
      !text::loadFromPack(fontDigits, (const uint8_t*)ptr, part->size, 2)) {
    Serial.println("[font] 字库格式不对");
    return false;
  }
  Serial.printf("[font] 字库 %u 字，字号 %d / %d\n", (unsigned)fontTitle.count(), fontTitle.size(), fontArtist.size());
  // 角度画面的几种字号（新字库包才有；旧包就借现有的凑合）
  bool d170 = text::loadFromPack(fontD170, (const uint8_t*)ptr, part->size, 3);
  bool d96 = text::loadFromPack(fontD96, (const uint8_t*)ptr, part->size, 4);
  bool l24 = text::loadFromPack(fontL24, (const uint8_t*)ptr, part->size, 5);
  if (!d170 || !d96 || !l24) Serial.println("[font] 字库包是旧的：缺 170/96 号数字或 24 号英文，角度画面先借别的字号");
  bool big = text::loadFromPack(fontBig, (const uint8_t*)ptr, part->size, 6);   // 160 号大粗数字（K、T 两行）
  if (!big) Serial.println("[font] 字库包里没有大粗数字：K、T 两行先用原来的样子");
  angleFonts = {&fontDigits, d170 ? &fontD170 : &fontDigits, d96 ? &fontD96 : &fontDigits, &fontTitle, &fontArtist,
                l24 ? &fontL24 : &fontArtist, big ? &fontBig : nullptr};
  return true;
}

// 把后台缓冲交给屏幕，等旧的那张不再被读，再让它当下一张后台缓冲
static void present() {
  while (xSemaphoreTake(frameDone, 0) == pdTRUE) {}
  esp_lcd_panel_draw_bitmap(panel_handle, 0, 0, geo.N, geo.N, fbs[backFb]);
  backFb ^= 1;
}
static void waitBackFree() {
  // 交出去之后等正在扫的那一帧扫完：下一帧开头才换到新缓冲，旧的从那以后不再被读
  xSemaphoreTake(frameDone, pdMS_TO_TICKS(40));
}

// 角度画面直接画进 RGB565 帧缓冲的画布（angle_style.h 用）
struct Fb565 {
  uint16_t* p;
  static uint16_t pack(float r, float g, float b) {
    int ri = (int)(r * (31 / 255.f) + 0.5f), gi = (int)(g * (63 / 255.f) + 0.5f), bi = (int)(b * (31 / 255.f) + 0.5f);
    ri = ri < 0 ? 0 : ri > 31 ? 31 : ri; gi = gi < 0 ? 0 : gi > 63 ? 63 : gi; bi = bi < 0 ? 0 : bi > 31 ? 31 : bi;
    return (uint16_t)((ri << 11) | (gi << 5) | bi);
  }
  static ast::Col warm(ast::Col c) { return {c.r * wb::R / 256.f, c.g * wb::G / 256.f, c.b * wb::B / 256.f}; }   // 白平衡
  void blend(int x, int y, ast::Col c, float a) {
    if ((unsigned)x >= 480u || (unsigned)y >= 480u || a <= 0) return;
    if (a > 1) a = 1;
    c = warm(c);
    uint16_t& v = p[y * 480 + x];
    float r = ((v >> 11) & 31) * (255 / 31.f), g = ((v >> 5) & 63) * (255 / 63.f), b = (v & 31) * (255 / 31.f);
    v = pack(r + (c.r - r) * a, g + (c.g - g) * a, b + (c.b - b) * a);
  }
  void set(int x, int y, ast::Col c) {   // 背景用：带 4×4 有序抖动，纸和石头的细纹在 565 下不出色带
    static const uint8_t B[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    if ((unsigned)x >= 480u || (unsigned)y >= 480u) return;
    float d = (B[y & 3][x & 3] + 0.5f) / 16.f - 0.5f;
    c = warm(c);
    p[y * 480 + x] = pack(c.r + d * 8.2f, c.g + d * 4.0f, c.b + d * 8.2f);
  }
};

static void buildAngleBackgrounds() {
  const size_t bytes = geo.N * geo.N * 2;
  uint32_t t0 = millis();
  for (int k = 0; k < 2; ++k) {
    bgLight[k] = (uint16_t*)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
    if (!bgLight[k]) { Serial.println("[angle] 亮底背景内存不够"); continue; }
    Fb565 cv{bgLight[k]};
    ast::background(cv, k == 0 ? ast::Paper : ast::Stone);
  }
  // 树影：半分辨率画好、糊开、放大，存成浓度图；临时空间用完就还
  shadowMask = (uint8_t*)heap_caps_malloc(geo.N * geo.N, MALLOC_CAP_SPIRAM);
  shadowGrain = (uint8_t*)heap_caps_malloc(geo.N * geo.N, MALLOC_CAP_SPIRAM);
  float* ta = (float*)heap_caps_malloc(sizeof(float) * idle::S * idle::S, MALLOC_CAP_SPIRAM);
  float* tb = (float*)heap_caps_malloc(sizeof(float) * idle::S * idle::S, MALLOC_CAP_SPIRAM);
  if (shadowMask && shadowGrain && ta && tb) {
    idle::buildShadow(shadowMask, shadowGrain, ta, tb);
    idle::buildPalette(idlePal, idleLook);
    idleReady = true;
  } else Serial.println("[idle] 树影内存不够，闲时不显示时钟");
  heap_caps_free(ta);
  heap_caps_free(tb);
  bgDim = (uint16_t*)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
  angleBase = (uint16_t*)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
  Serial.printf("[angle] 纸、洞石背景和树影算好了，用了 %u ms\n", (unsigned)(millis() - t0));
}

// 屏幕重新对齐：PSRAM 一忙，屏幕取数据跟不上，整幅画面会错开几行（看起来像圆被往上顶），之后一直错着。
// 每次从黑变亮之前（这时背光是 0）叫一次，让它从下一帧开头重新开始扫。
static void realignPanel(const char* why) {
  esp_err_t e = esp_lcd_rgb_panel_restart(panel_handle);
  Serial.printf("[lcd] 重新对齐（%s）%s\n", why, e == ESP_OK ? "" : " 失败");
}

// 屏幕亮着时的大块读写要“让路”：分成 4 KB 一块，块之间停一下，让屏幕的取数（同一块 PSRAM）插得进来。
// 一口气 memset / memcpy 几百 KB 会把 PSRAM 占满，屏幕取数跟不上，整幅画面错开几行（圆被顶起来）。
static void pacedCopy(void* dst, const void* src, size_t n) {
  uint8_t* d = (uint8_t*)dst;
  const uint8_t* s = (const uint8_t*)src;
  for (size_t off = 0; off < n; off += 4096) {
    size_t k = n - off < 4096 ? n - off : 4096;
    if (s) memcpy(d + off, s + off, k);
    else memset(d + off, 0, k);
    esp_rom_delay_us(40);
  }
}
static void pacedClear(void* dst, size_t n) { pacedCopy(dst, nullptr, n); }

static void initScreen() {
  I2C_Init();
  delay(120);
  TCA9554PWR_Init(0x00);      // 照微雪例程
  Set_EXIO(EXIO_PIN8, Low);
  LCD_Init();                 // 复位 + ST7701S 初始化 + 背光 0
  frameDone = xSemaphoreCreateCounting(16, 0);
  esp_lcd_rgb_panel_event_callbacks_t cbs = {};
  cbs.on_frame_buf_complete = onFrameDone;
  esp_lcd_rgb_panel_register_event_callbacks(panel_handle, &cbs, nullptr);
  void *a = nullptr, *b = nullptr;
  esp_lcd_rgb_panel_get_frame_buffer(panel_handle, 2, &a, &b);
  fbs[0] = (uint16_t*)a;
  fbs[1] = (uint16_t*)b;
  textAlpha = (uint8_t*)heap_caps_calloc(geo.N * geo.N, 1, MALLOC_CAP_SPIRAM);
  alpha = (uint8_t*)heap_caps_calloc(geo.N * geo.N, 1, MALLOC_CAP_SPIRAM);
  lowRes = (uint8_t*)heap_caps_malloc(bg::L * bg::L * 3, MALLOC_CAP_SPIRAM);
  texCur = (bg::Tex*)heap_caps_calloc(1, sizeof(bg::Tex), MALLOC_CAP_SPIRAM);
  texNext = (bg::Tex*)heap_caps_calloc(1, sizeof(bg::Tex), MALLOC_CAP_SPIRAM);   // 43 KB，放 PSRAM，给联网留内部内存
  if (!fbs[0] || !fbs[1] || !textAlpha || !alpha || !lowRes || !texCur || !texNext) { Serial.println("[lcd] 内存分配失败"); return; }
  memset(fbs[0], 0, geo.N * geo.N * 2);
  memset(fbs[1], 0, geo.N * geo.N * 2);
  screenOk = fontsOk;   // 字库在 setup 里屏幕启动之前就挂好了
  cover::begin();
  ring = (bg::RingPx*)heap_caps_malloc(sizeof(bg::RingPx) * 12000, MALLOC_CAP_SPIRAM);
  if (ring) ringN = bg::buildRing(ring, 12000, geo.N, geo.arcR, geo.arcW + 0.5f);
  touchOk = touch::begin();
  esp_timer_create_args_t ta = {};
  ta.callback = blTick;
  ta.name = "backlight";
  esp_timer_create(&ta, &blTimer);
  esp_timer_start_periodic(blTimer, 5000);
}

static float progressOf(const Shown& s, uint32_t now) {
  if (s.duration <= 0 || s.phone < 0) return -1;
  std::lock_guard<std::recursive_mutex> lk(mtx);
  Phone& p = phones[s.phone];
  if (p.stage == Stage::Free) return -1;
  float f = ams::currentElapsed(p.pb, p.pbAtMs, now) / s.duration;
  return f > 1 ? 1 : f;
}

// 画进 8 位字层（0–199 = 暖白的不透明度）的画布：给放歌页面底部的小 logo 用
struct Alpha8 {
  uint8_t* p;
  float k;   // 整体淡一点
  void blend(int x, int y, ast::Col, float a) {
    if ((unsigned)x >= 480u || (unsigned)y >= 480u || a <= 0) return;
    uint8_t v = (uint8_t)(fminf(a, 1) * k * 199);
    if (v > p[y * 480 + x]) p[y * 480 + x] = v;
  }
  void set(int, int, ast::Col) {}
};

static void rebuildAlpha(uint32_t now) {
  memcpy(alpha, textAlpha, geo.N * geo.N);
  if (iconKind && (int32_t)(iconUntil - now) > 0) music::drawIcon(alpha, geo.N, iconKind, geo.N / 2, iconY);
  else {
    iconKind = 0;
    // 底部很淡的馆 logo，离进度环留出空；触摸图标出现时先让开（两者位置会重叠）
    Alpha8 cv{alpha, 0.45f};
    ast::logo(cv, 240, 404, 40, ast::WARM, 1, ast::BLACK, false);
  }
  for (int y = 0; y < geo.N; ++y) {
    const uint8_t* r = alpha + y * geo.N;
    int l = 0, rr = geo.N;
    while (l < rr && !r[l]) ++l;
    while (rr > l && !r[rr - 1]) --rr;
    spanL[y] = (int16_t)l;
    spanR[y] = (int16_t)rr;
  }
  lastArcMs = now;
}

static const uint32_t FRAME_MIN_MS = 66;       // 动画最多约 15 帧/秒，给别的任务留时间

static void renderFrame(uint32_t now) {
  static uint32_t lastFrame = 0;
  if (now - lastFrame < FRAME_MIN_MS) return;
  lastFrame = now;
  uint32_t t0 = millis();
  if (iconKind && (int32_t)(now - iconUntil) >= 0) rebuildAlpha(now);   // 图标到时间了，去掉
  bg::renderLow(lowRes, *texCur, *texNext, texMix, now / 1000.0f);
  waitBackFree();
  bg::compose(fbs[backFb], geo.N, lowRes, alpha, BG_DIM, (int)frames, rowDim, spanL, spanR);
  uint8_t c[3] = {(uint8_t)arcCol[0], (uint8_t)arcCol[1], (uint8_t)arcCol[2]};
  bg::drawRing(fbs[backFb], ring, ringN, geo.arcR, progressOf(shown, now), c, 26, 235);   // 每帧画，走得顺
  present();
  ++frames;
  frameMsSum += millis() - t0;
}

// 选这一刻该显示什么：正在放的手机里最近开始放的那部；暂停 30 秒内、断开 3 秒内保持原样
static Shown pickTarget(uint32_t now) {
  Shown t;
  std::lock_guard<std::recursive_mutex> lk(mtx);
  int best = -1;
  uint32_t bestStart = 0;
  for (int i = 0; i < MAX_PHONES; ++i) {
    Phone& p = phones[i];
    if (p.stage != Stage::Ready || p.pb.state != ams::STATE_PLAYING) continue;
    if (!validTitle(p.title) || now - p.titleChangedMs < STABLE_MS) continue;
    if (best < 0 || (int32_t)(p.playStartedMs - bestStart) > 0) { best = i; bestStart = p.playStartedMs; }
  }
  if (best >= 0) {
    Phone& p = phones[best];
    // 时长可能是上一首的（Spotify 实测），歌名稳定后主动读一次
    if (p.duration < 0 && !p.durationRequested && p.eaVal) {
      p.durationRequested = true;
      requestFullValue(p, ams::ENTITY_TRACK, ams::TRACK_DURATION);
    }
    t.has = true; t.phone = best; t.title = p.title; t.artist = p.artist; t.album = p.album; t.duration = p.duration;
    lostAtMs = 0;
    return t;
  }
  if (!shown.has) return t;
  Phone& p = phones[shown.phone];
  bool alive = p.stage == Stage::Ready;
  if (alive && p.title == shown.title && (cfg.pauseSec <= 0 || now - p.pausedAtMs < (uint32_t)cfg.pauseSec * 1000)) { t = shown; t.duration = p.duration; return t; }
  if (!alive) {
    if (!lostAtMs) lostAtMs = now;
    if (now - lostAtMs < LOST_KEEP_MS) return shown;
  }
  // 要撤掉歌名了：打一行为什么（“放着歌却回到时间”时看这一行）
  static uint32_t whyMs = 0;
  if (now - whyMs > 5000) {
    whyMs = now;
    if (!alive) Serial.printf("[screen] 撤歌名：手机 %d 蓝牙断了 %u 秒\n", shown.phone, (unsigned)((now - lostAtMs) / 1000));
    else if (p.title != shown.title)
      Serial.printf("[screen] 撤歌名：歌名变了（%s → %s，%s，变了 %u ms）\n", shown.title.c_str(), p.title.c_str(),
                    validTitle(p.title) ? "有效" : "无效/载入中", (unsigned)(now - p.titleChangedMs));
    else Serial.printf("[screen] 撤歌名：手机说没在放（状态 %d），已经 %u 秒（设置里是 %d 秒）\n", (int)p.pb.state,
                       (unsigned)((now - p.pausedAtMs) / 1000), cfg.pauseSec);
  }
  return t;
}



static void startSong(uint32_t now) {
  realignPanel("换歌");   // 换歌时屏是黑的
  memset(textAlpha, 0, geo.N * geo.N);
  auto L = text::layoutMusic(fontTitle, fontArtist, shown.title, shown.artist, geo.N / 2, geo.N / 2, geo.r, geo.margin, geo.gap);
  music::drawText(textAlpha, geo, fontTitle, fontArtist, L);
  bg::textBand(rowDim, geo.N, L.top - 10, L.bottom + 6, 70, 200);
  iconY = std::min(L.bottom + 52, 404);
  iconKind = 0;
  rebuildAlpha(now);
  bg::fromSeed(*texCur, shown.title + "\n" + shown.artist);   // 先用算的颜色，封面到了再过渡
  texMix = 0;
  uint8_t dc[3];
  bg::dominant(*texCur, dc);
  for (int k = 0; k < 3; ++k) arcCol[k] = arcTarget[k] = dc[k];
  cover::request(++coverReqId, shown.title, shown.artist, shown.album);
  Serial.printf("[screen] 显示：%s — %s\n", shown.title.c_str(), shown.artist.c_str());
}

// ---------- 触摸：轻点暂停/继续，左滑下一首，右滑上一首，长按演示调角度 ----------
static void sendRemote(uint8_t cmd) {
  std::lock_guard<std::recursive_mutex> lk(mtx);
  if (shown.phone < 0) return;
  Phone& p = phones[shown.phone];
  if (p.stage != Stage::Ready || !p.rcVal) { Serial.println("[touch] 这部手机不能遥控"); return; }
  int rc = ble_gattc_write_flat(p.conn, p.rcVal, &cmd, 1, nullptr, nullptr);
  Serial.printf("[touch] 发遥控命令 %u：%s\n", cmd, rc == 0 ? "已发" : "失败");
}

// 每次调整随机一种风格（只从设置页里选进轮换的里挑），不连着两次一样
static int pickStyle() {
  int en[ast::STYLE_COUNT], ne = 0;
  for (int k = 0; k < ast::STYLE_COUNT; ++k) if (cfg.styleMask & (1u << k)) en[ne++] = k;
  if (!ne) for (int k = 0; k < ast::STYLE_COUNT; ++k) en[ne++] = k;
  int st;
  do { st = en[esp_random() % ne]; } while (ne > 1 && st == lastStyle);
  return lastStyle = st;
}

static void startDemo(uint32_t now) {
  demo = Demo();
  demo.active = true;
  demo.t0 = now;
  auto next = [](float a0) {
    float step = 12 + (esp_random() % 14);                    // 动 12–25 度
    float a1 = a0 + ((a0 > 35 || (a0 > 5 && (esp_random() & 1))) ? -step : step);
    return a1 < 0 ? 0.f : a1 > 60 ? 60.f : a1;
  };
  demo.a0 = demoAngle;
  demo.a1 = next(demo.a0);
  demo.b0 = demoAngleT;
  demo.b1 = next(demo.b0);
  int st = pickStyle();
  demo.style = st;
  demo.dual = (demoCount++ % 2) == 1;   // 单墙、两行轮流演示
  if (demo.dual) Serial.printf("[demo] 风格：%s，两行：K %.0f → %.0f，T %.0f → %.0f\n", ast::styleName(st), demo.a0, demo.a1, demo.b0, demo.b1);
  else Serial.printf("[demo] 风格：%s，单墙 %.0f → %.0f\n", ast::styleName(st), demo.a0, demo.a1);
}

static bool wantSettings = false;
static void settingsRaw(bool pressed, int x, int y, uint32_t now);
static void settingsGesture(gesture::G g, uint32_t now);
static void loadCfg();

static void pollTouch(uint32_t now) {
  static uint32_t lastPoll = 0;
  if (!touchOk || now - lastPoll < 40) return;   // 25 次/秒够了
  lastPoll = now;
  bool pressed; int x, y;
  gesture::G g = gesture::G::None;
  if (touch::poll(pressed, x, y)) {
    if (pressed && !gest.down) Serial.printf("[touch] 按下 (%d,%d)\n", x, y);
    if (mode == Mode::Settings) settingsRaw(pressed, x, y, now);
    g = gest.feed(pressed, x, y, now);
  }
  if (g == gesture::G::None) g = gest.tick(now);
  if (g == gesture::G::None) return;
  const char* names[] = {"", "轻点", "左滑", "右滑", "长按"};
  Serial.printf("[touch] %s\n", names[(int)g]);
  if (g == gesture::G::LongPress) {   // 长按 3 秒：进设置（从哪个画面都行）
    if (mode != Mode::Settings) { wantSettings = true; demo.active = false; }
    return;
  }
  if (mode == Mode::Settings) { settingsGesture(g, now); return; }
  if (mode != Mode::Music || !shown.has || level < 0.05f) return;   // 屏幕没亮着歌名时不响应
  int kind = 0;
  if (g == gesture::G::Tap) {
    bool playing;
    { std::lock_guard<std::recursive_mutex> lk(mtx); playing = phones[shown.phone].pb.state == ams::STATE_PLAYING; }
    sendRemote(2);                     // TogglePlayPause
    kind = playing ? 1 : 2;
  } else if (g == gesture::G::SwipeLeft) { sendRemote(3); kind = 3; }   // NextTrack
  else if (g == gesture::G::SwipeRight) { sendRemote(4); kind = 4; }    // PreviousTrack
  if (kind) { iconKind = kind; iconUntil = now + 900; rebuildAlpha(now); }
}

// ---------- 角度画面（演示）：四种 Tensio 风格，见 angle_style.h ----------
struct AngleShown { float ka = -999, ta = -999; int kw = 0, tw = 0, style = -1; bool dual = false, kOk = true, tOk = true; };
static AngleShown lastAng;
static int angSame = 0;   // 两张缓冲都已经是这张图了就不再画

static void renderAngle(uint32_t now, float ka, int kw, float ta, int tw, bool kOk = true, bool tOk = true) {
  static uint32_t lastFrame = 0;
  if (now - lastFrame < FRAME_MIN_MS) return;
  // 画面没变（角度变化 < 0.05°、整数没变）就不重画：省掉 PSRAM 读写
  bool same = fabsf(ka - lastAng.ka) < 0.05f && kw == lastAng.kw && lastAng.style == demo.style && lastAng.dual == demo.dual &&
              kOk == lastAng.kOk && tOk == lastAng.tOk && (!demo.dual || (fabsf(ta - lastAng.ta) < 0.05f && tw == lastAng.tw));
  if (same && angSame >= 2) return;
  angSame = same ? angSame + 1 : 1;
  lastAng = {ka, ta, kw, tw, demo.style, demo.dual, kOk, tOk};
  lastFrame = now;
  uint32_t t0 = millis();
  waitBackFree();
  uint16_t* fb = fbs[backFb];
  const size_t bytes = geo.N * geo.N * 2;
  if (angleBase) pacedCopy(fb, angleBase, bytes);
  else pacedClear(fb, bytes);
  Fb565 cv{fb};
  if (demo.dual && angleFonts.big) ast::dualBig(cv, !ast::lightBg(demo.style), ka, kw, ta, tw, *angleFonts.big, angleFonts, kOk, tOk);
  else if (demo.dual) ast::dualDynamic(cv, demo.style, ka, kw, ta, tw, angleFonts, kOk, tOk);
  else if (angleFonts.big) ast::singleBig(cv, !ast::lightBg(demo.style), kw, *angleFonts.big, kOk);
  else ast::singleDynamic(cv, demo.style, ka, kw, angleFonts);
  present();
  ++frames;
  frameMsSum += millis() - t0;
}

// 演示时间线：两面墙一起以 3°/秒 动到目标（起停柔和）→ 停 3.5 秒 → 淡出
static bool demoAngles(uint32_t now, float& ka, float& ta) {
  float t = (now - demo.t0) / 1000.0f;
  float dist = std::max(fabsf(demo.a1 - demo.a0), demo.dual ? fabsf(demo.b1 - demo.b0) : 0.f), moveT = dist / demo.speed;
  float k = moveT > 0 ? std::min(1.0f, t / moveT) : 1.0f;
  k = k * k * (3 - 2 * k);
  ka = demo.a0 + (demo.a1 - demo.a0) * k;
  ta = demo.b0 + (demo.b1 - demo.b0) * k;
  demoAngle = ka;
  if (demo.dual) demoAngleT = ta;
  return t > moveT + 3.5f;
}

// ---------- 闲时：树影 + 时间 ----------
// 网上对过时、并且在显示时段内，才给出 "HH:MM"
static bool idleClockText(char* out) {
  time_t t = time(nullptr);
  if (t < 1700000000) return false;   // 还没对时
  struct tm tm;
  localtime_r(&t, &tm);
  if (!cfg.idleOn || tm.tm_hour < cfg.idleFrom || tm.tm_hour >= cfg.idleTo) return false;
  snprintf(out, 8, "%02d:%02d", tm.tm_hour, tm.tm_min);
  return true;
}

static void renderIdle(uint32_t now) {
  static uint32_t lastFrame = 0;
  if (now - lastFrame < 250) return;   // 树影晃得很慢，4 帧/秒够了，少占 PSRAM
  lastFrame = now;
  char hm[8];
  if (!idleClockText(hm)) strcpy(hm, "");
  uint32_t t0 = millis();
  waitBackFree();
  uint16_t* fb = fbs[backFb];
  idle::renderShadow(fb, shadowMask, shadowGrain, idlePal, now / 1000.0f, [] { vTaskDelay(1); });   // 每 16 行歇 1 ms
  Fb565 cv{fb};
  if (hm[0]) idle::clock(cv, angleFonts, hm, idleLook);
  present();
  ++frames;
  frameMsSum += millis() - t0;
}

// ---------- 墙上的真角度（ESP-NOW） ----------
// 动：用 move_detect.h 判断（离停下的位置 > 1.5°，并且朝一个方向匀速变了 2 秒多；有人发力晃、压弯不算），停下后再亮 4 秒，然后淡出。
// 3 秒收不到包算没信号，不显示旧角度（换歌上网查封面时无线会被占 2–4 秒）。
struct Live {
  bool has = false;            // 有信号（1 秒内收到过合法包）
  float raw = 0, angle = 0;    // 原始读数、减去归零偏差后的角度
  uint32_t rxMs = 0, movedMs = 0, stoppedMs = 0;
  bool moving = false, everMoved = false;
  bool maybe = false;          // 先亮了（动了一点，还没确认是在调）
  MoveDetect det;
  LagComp lag;                 // 在调时补传感器 1 秒平均的滞后（见 lag_comp.h）
};
static Live live[board::CH_N];
static const uint32_t GAP_KEEP_MS = 8000;   // 在调的时候信号断了：角度画面最多再撑这么久（屏 1 实测会整段 2–5 秒收不到）
static int lastMovedCh = 0;   // 最近动过的是哪面墙（串口校准、单墙画面用）
static void updateLive(uint32_t now) {
  for (int c = 0; c < board::CH_N; ++c) {
    Live& L = live[c];
    const char* nm = board::CHANNELS[c].name;
    wlink::Packet p;
    bool got = false;
    portENTER_CRITICAL(&rxMux);
    if (rxNew[c]) { p = rxPkt[c]; rxNew[c] = false; got = true; }
    portEXIT_CRITICAL(&rxMux);
    if (got && p.valid) {
      if (!L.has && now - L.rxMs > GAP_KEEP_MS) { L.det.reset(); L.lag.reset(); L.moving = false; L.maybe = false; }   // 断了很久才清空；换歌查封面断几秒不算
      L.has = true;
      L.rxMs = now;
      L.raw = p.raw;
      L.lag.add(p.raw, now);
      int e = L.det.add(p.raw, now);
      L.angle = cfg.cal[c].apply(L.lag.apply(p.raw, now, L.det.moving || L.det.maybe));   // 在调：补上滞后；停着：原样
      if (e == 2) { L.maybe = L.everMoved = true; lastMovedCh = c; Serial.printf("[live] %s 好像在动，先亮（%.1f°）\n", nm, L.angle); }
      if (e == 1) { L.maybe = false; L.moving = L.everMoved = true; lastMovedCh = c; Serial.printf("[live] %s 在调（%.1f°）\n", nm, L.angle); }
      if (e == -1) { L.moving = false; L.maybe = false; L.stoppedMs = now; Serial.printf("[live] %s 停在 %.1f°\n", nm, L.angle); }
      if (e == -2) { L.maybe = false; Serial.printf("[live] %s 没在调（多半是有人压了墙），淡出\n", nm); }
    }
    if (L.has && now - L.rxMs > 3000) { L.has = false; Serial.printf("[live] %s 没信号\n", nm); }   // 换歌查封面时无线会被占 2–4 秒
  }
}
static void printLiveAngle() {
  for (int c = 0; c < board::CH_N; ++c)
    if (live[c].has)
      Serial.printf("角度 %s：读数 %.2f°，显示 %.2f°（校准点 %d 个）\n", board::CHANNELS[c].name, live[c].raw, live[c].angle, cfg.cal[c].n);
}
static bool anyPlaying() {   // 有手机在放歌
  for (auto& p : phones) if (p.stage == Stage::Ready && p.pb.state == ams::STATE_PLAYING) return true;
  return false;
}
static bool chShow(int c, uint32_t now) {
  const Live& L = live[c];
  if (!L.everMoved) return false;
  if (L.moving || L.maybe) return L.has || now - L.rxMs < GAP_KEEP_MS;   // 在调时信号断一会儿不收画面（数字停在最后收到的）
  if (!L.has) return false;
  if (cfg.angleSec <= 0) return !anyPlaying();   // 一直亮：直到有歌在放
  return now - L.stoppedMs < (uint32_t)cfg.angleSec * 1000;
}
static bool activeShow(uint32_t now) {   // 墙在调 / 刚调完：角度画面亮（调角度亮度）
  for (int c = 0; c < board::CH_N; ++c) if (chShow(c, now)) return true;
  return false;
}
// 歌名画面该亮着：有歌在放，或者暂停了还没过“暂停放歌后”那个时间
static bool songWanted(uint32_t now) {
  if (anyPlaying()) return true;
  if (!shown.has) return false;
  if (cfg.pauseSec <= 0) return true;
  std::lock_guard<std::recursive_mutex> lk(mtx);
  const Phone& p = phones[shown.phone];
  return p.stage == Stage::Ready && now - p.pausedAtMs < (uint32_t)cfg.pauseSec * 1000;
}
// 闲时（没放歌）一直显示角度（屏 1：K、T 两行），代替原来的时钟。设置里“没放歌时”关掉就黑屏；
// 对过时就只在设置的时段里亮，还没对时（没 Wi‑Fi）先一直亮。哪面墙都没信号也黑屏。
static const uint32_t IDLE_NOSIG_MS = 120000;
static bool idleAngle(uint32_t now) {
  if (!cfg.idleOn || songWanted(now)) return false;
  time_t t = time(nullptr);
  if (t >= 1700000000) {
    struct tm tm;
    localtime_r(&t, &tm);
    if (tm.tm_hour < cfg.idleFrom || tm.tm_hour >= cfg.idleTo) return false;
  }
  // 信号：要进角度画面得有一面墙有信号；已经在显示了，断信号 IDLE_NOSIG_MS 内接着显示（数字写“--”），
  // 免得 Wi‑Fi 在各信道找路由器、传感器的包时有时无的时候，画面亮一下黑一下、还每次换风格
  for (int c = 0; c < board::CH_N; ++c) {
    if (live[c].has) return true;
    if (mode == Mode::Angle && live[c].rxMs && now - live[c].rxMs < IDLE_NOSIG_MS) return true;
  }
  return false;
}
static bool liveShow(uint32_t now) { return activeShow(now) || idleAngle(now); }
static int angleCh = 0;   // 单墙画面显示的是哪面墙
static uint32_t angleExitMs = 0;   // 上次退出角度画面的时间

static void updateAngle(uint32_t now) {
  if (mode != Mode::Angle) {          // 先把歌名 / 闲时画面淡到黑（快：约 0.2 秒），再淡入角度（0.4 秒）
    if (level > 0) {
      float from = mode == Mode::Idle ? cfg.blIdle : MUSIC_LEVEL;   // fadeTo 的时间是“满亮度”要多久，按起点亮度折算成实际 0.15 秒
      fadeTo(0, (uint32_t)(ANGLE_OUT_MS / std::max(0.05f, from)));
      if (mode == Mode::Idle) renderIdle(now);
      else if (shown.has) renderFrame(now);
      return;
    }
    mode = Mode::Angle;
    if (!demo.active) {   // 墙真的在动（不是演示）：这次调整挑一种风格
      if (!angleExitMs || now - angleExitMs > 60000) demo.style = pickStyle();   // 刚退出一会儿又进来（放歌间隙、信号时有时无）：风格不换
      // 屏 1 一直上下两行（K、T），没信号的那面写“--”
      demo.dual = board::CH_N == 2;
      angleCh = lastMovedCh;
      Serial.printf("[live] 风格：%s%s\n", ast::styleName(demo.style), demo.dual ? "，两行" : "");
    }
    bool bigDual = demo.dual && angleFonts.big, bigSingle = !demo.dual && angleFonts.big;
    if (bigDual || bigSingle) demo.style = ast::lightBg(demo.style) ? ast::Paper : ast::Instrument;   // 大字只有两种：黑底、纸色底
    demoWhole = dial::Whole();
    demoWholeT = dial::Whole();
    // 刚才在放歌：用最后那一帧的封面背景（不带字），压得更暗，黑底的两种风格叠在上面
    haveDim = false;
    if (shown.has && bgDim) {
      memset(alpha, 0, geo.N * geo.N);   // 回到放歌时 startSong 会重新画字
      bg::compose(bgDim, geo.N, lowRes, alpha, 60, 0);
      haveDim = true;
    }
    memset(fbs[0], 0, geo.N * geo.N * 2);   // 屏这时是黑的（背光 0），两张都清掉
    memset(fbs[1], 0, geo.N * geo.N * 2);
    // 底图：背景（亮底 / 压暗封面 / 黑）+ 这个风格不动的部分，这次调整只画一次
    bool overCover = haveDim && !ast::lightBg(demo.style) && !bigDual && !bigSingle;   // 大字要看得清：不叠封面，纯黑底
    if (angleBase) {
      uint32_t t0 = millis();
      uint16_t* src = demo.style == ast::Paper ? bgLight[0] : demo.style == ast::Stone ? bgLight[1] : (overCover ? bgDim : nullptr);
      if (src) memcpy(angleBase, src, geo.N * geo.N * 2);
      else memset(angleBase, 0, geo.N * geo.N * 2);
      Fb565 cv{angleBase};
      if (bigDual) ast::dualBigStatic(cv, !ast::lightBg(demo.style));   // 大字两行：不动的只有下面的 Tensio logo
      else if (bigSingle) ast::singleBigStatic(cv, !ast::lightBg(demo.style));   // 单墙大字：同上（不写墙名）
      else if (demo.dual) ast::dualStatic(cv, demo.style, angleFonts);
      else ast::singleStatic(cv, demo.style, angleFonts, demo.active ? board::CHANNELS[0].name : board::CHANNELS[angleCh].name);
      Serial.printf("[angle] 底图 %u ms\n", (unsigned)(millis() - t0));
    }
    angSame = 0;
    realignPanel("进角度画面");
    Serial.printf("[screen] 角度画面（%s%s%s）\n", ast::styleName(demo.style), demo.dual ? "，两行" : "", overCover ? "，叠在封面上" : "");
  }
  float ka, ta = 0;
  int kdir = 0, tdir = 0;   // 在调的方向：数字“到了才跳”（dial::Whole）
  bool kOk = true, tOk = true;   // 有没有信号（在调时断一会儿也算有，数字停在最后收到的）
  bool done, active = true;
  if (demo.active) done = demoAngles(now, ka, ta);
  else {
    auto ok = [&](int c) { return live[c].has || ((live[c].moving || live[c].maybe) && now - live[c].rxMs < GAP_KEEP_MS); };
    if (demo.dual) { ka = live[0].angle; ta = live[1].angle; kdir = live[0].det.dir(); tdir = live[1].det.dir(); kOk = ok(0); tOk = ok(1); }
    else { ka = live[angleCh].angle; kdir = live[angleCh].det.dir(); kOk = ok(angleCh); }
    active = activeShow(now);
    done = !active && !idleAngle(now);
  }
  int kw = demoWhole.update(ka, kdir), tw = demoWholeT.update(ta, tdir);
  renderAngle(now, ka, kw, ta, tw, kOk, tOk);
  if (!done) {
    float bl = active ? cfg.blAngle : cfg.blIdle;   // 在调：调角度亮度；闲着：闲时亮度
    float goal = ast::lightBg(demo.style) ? bl * LIGHT_LEVEL : bl;
    if (goal >= level) fadeTo(goal, (uint32_t)(ANGLE_IN_MS / std::max(0.05f, goal)));   // 变亮：实际 0.15 秒
    else fadeTo(goal, IDLE_FADE_MS);                                                     // 调完变暗：慢一点
    return;
  }
  fadeTo(0, FADE_OUT_MS);
  if (level > 0) return;
  angleExitMs = now;
  // 淡完了：回到歌名。还是同一首就接着放（封面、字都不重来，免得又从“算的颜色”过渡一遍）；换了歌走正常换歌流程
  demo.active = false;
  mode = Mode::Music;
  haveDim = false;
  if (shown.has) rebuildAlpha(now);   // 进角度画面时借字层算过压暗背景，这里恢复
  realignPanel("回到歌名");
  if (demoReturn) { demoReturn = false; wantSettings = true; }   // 设置页里点“试一下”来的：演示完回到风格页
  Serial.println("[screen] 角度画面结束");
}

// ---------- 设置页（长按 3 秒进；S2 一圈图标，见 settings_view.h） ----------
static void printCal(int c) {
  const cal::Table& t = cfg.cal[c];
  Serial.printf("[cal] %s：%d 个校准点", board::CHANNELS[c].name, t.n);
  for (int i = 0; i < t.n; ++i) Serial.printf("%s读数 %.2f° = %.1f°", i ? "，" : "：", t.p[i].raw, t.p[i].deg);
  Serial.println();
}
static void loadCfg() {
  Preferences p;
  p.begin(PREF_NS, true);
  cfg.blMusic = p.getFloat("blMusic", cfg.blMusic);
  cfg.blAngle = p.getFloat("blAngle", cfg.blAngle);
  cfg.blIdle = p.getFloat("blIdle", cfg.blIdle);
  cfg.idleOn = p.getBool("idleOn", cfg.idleOn);
  cfg.idleFrom = p.getInt("idleFrom", cfg.idleFrom);
  cfg.idleTo = p.getInt("idleTo", cfg.idleTo);
  cfg.styleMask = p.getUInt("styles", cfg.styleMask);
  for (int i = 0; i < board::CH_N; ++i) {
    char kc[8], kz[8], kg[8];
    snprintf(kc, sizeof kc, "cal%c", board::CHANNELS[i].letter);
    snprintf(kz, sizeof kz, "zero%c", board::CHANNELS[i].letter);
    snprintf(kg, sizeof kg, "gain%c", board::CHANNELS[i].letter);
    cal::Table t;
    if (p.getBytesLength(kc) == sizeof t && p.getBytes(kc, &t, sizeof t) == sizeof t && t.version == 1 && t.n <= cal::Table::MAX) cfg.cal[i] = t;
    else if (p.isKey(kz)) cfg.cal[i].fromZeroGain(p.getFloat(kz, 0), p.getFloat(kg, 1));   // 旧格式：零点 + 倍数
  }
  cfg.pauseSec = p.getInt("pauseS", cfg.pauseSec);
  cfg.angleSec = p.getInt("angleS", cfg.angleSec);
  p.end();
  for (int i = 0; i < board::CH_N; ++i) printCal(i);
  Serial.printf("[cfg] 亮度 歌 %.2f / 角度 %.2f / 闲时 %.2f，时钟 %s %d–%d 点，风格 %X\n", cfg.blMusic, cfg.blAngle, cfg.blIdle,
                cfg.idleOn ? "开" : "关", cfg.idleFrom, cfg.idleTo, (unsigned)cfg.styleMask);
}
static void saveCfg() {
  Preferences p;
  p.begin(PREF_NS, false);
  p.putFloat("blMusic", cfg.blMusic);
  p.putFloat("blAngle", cfg.blAngle);
  p.putFloat("blIdle", cfg.blIdle);
  p.putBool("idleOn", cfg.idleOn);
  p.putInt("idleFrom", cfg.idleFrom);
  p.putInt("idleTo", cfg.idleTo);
  p.putUInt("styles", cfg.styleMask);
  for (int i = 0; i < board::CH_N; ++i) {
    char kc[8];
    snprintf(kc, sizeof kc, "cal%c", board::CHANNELS[i].letter);
    p.putBytes(kc, &cfg.cal[i], sizeof cfg.cal[i]);
  }
  p.putInt("pauseS", cfg.pauseSec);
  p.putInt("angleS", cfg.angleSec);
  p.end();
  requestRealign();
  Serial.println("[cfg] 已保存");
}

static uint16_t* thumbs[ast::STYLE_COUNT] = {};
// 风格页的四张小图：开机时（屏幕还没扫）各画一张整屏再缩小
static void buildThumbs() {
  uint16_t* tmp = bgDim;   // 开机时还没用，借来当草稿
  if (!tmp) return;
  for (int st = 0; st < ast::STYLE_COUNT; ++st) {
    thumbs[st] = (uint16_t*)heap_caps_malloc(sv::THUMB_D * sv::THUMB_D * 2, MALLOC_CAP_SPIRAM);
    if (!thumbs[st]) return;
    if (st == ast::Paper && bgLight[0]) memcpy(tmp, bgLight[0], geo.N * geo.N * 2);
    else if (st == ast::Stone && bgLight[1]) memcpy(tmp, bgLight[1], geo.N * geo.N * 2);
    else memset(tmp, 0, geo.N * geo.N * 2);
    Fb565 cv{tmp};
    ast::single(cv, st, 38, 38, angleFonts, board::CHANNELS[0].name);
    sv::makeThumb(tmp, thumbs[st]);
  }
}

static sv::Page page = sv::Ring, returnPage = sv::Ring;
static int brWhich = 0;              // 亮度页：0 放歌、1 调角度、2 闲时
static int setPending = 0;           // 还要画几帧（两张缓冲都要画到）
static uint32_t settingsTouchMs = 0;
static bool setExiting = false, dragUsed = false;
static ble_addr_t listAddr[MAX_PHONES];
static sv::PhoneRow listRows[MAX_PHONES];
static int listN = 0, forgetIdx = -1;

static uint8_t qrBits[57 * 57];
static int qrN = 0;
static int wsShown = -1;   // 换 Wi‑Fi 页上次画的状态

static float& brValue(int w) { return w == 0 ? cfg.blMusic : w == 1 ? cfg.blAngle : cfg.blIdle; }
// 换页时顺手让屏幕重新对齐：无线忙的时候（扫描、开热点、配对）偶尔会让画面错开几行，换页这一下看不出来
static void goPage(sv::Page p) { page = p; setPending = 2; realignPanel("换页"); Serial.printf("[settings] 第 %d 页\n", (int)p); }

static void refreshPhones() {   // 已绑定的手机 + 连着没、在不在放歌
  int n = 0;
  ble_store_util_bonded_peers(listAddr, &n, MAX_PHONES);
  Preferences pr;
  pr.begin(PREF_NS, true);
  std::lock_guard<std::recursive_mutex> lk(mtx);
  for (int i = 0; i < n; ++i) {
    std::string key = phoneKey(listAddr[i]);
    String nm = pr.isKey(key.c_str()) ? pr.getString(key.c_str(), "") : "";
    listRows[i].name = nm.length() ? nm.c_str() : "iPhone";
    listRows[i].on = false;
    listRows[i].status = "已配对 · 不在附近";
    for (auto& p : phones) {
      struct ble_gap_conn_desc d;
      if (p.stage == Stage::Free || ble_gap_conn_find(p.conn, &d) != 0) continue;
      if (ble_addr_cmp(&d.peer_id_addr, &listAddr[i]) != 0) continue;
      listRows[i].on = true;
      listRows[i].status = p.pb.state == ams::STATE_PLAYING ? "已连接 · 在放歌" : "已连接";
    }
  }
  pr.end();
  listN = n;
}

static void renderSettings(uint32_t now) {
  static uint32_t lastFrame = 0;
  bool tick = page == sv::Pairing && now - lastFrame >= 500;   // 配对页倒数要走
  if ((setPending <= 0 && !tick) || now - lastFrame < FRAME_MIN_MS) return;
  lastFrame = now;
  if (setPending > 0) --setPending;
  waitBackFree();
  uint16_t* fb = fbs[backFb];
  pacedClear(fb, geo.N * geo.N * 2);
  Fb565 cv{fb};
  const ast::Fonts& F = angleFonts;
  switch (page) {
    case sv::Ring: sv::ring(cv, F); break;
    case sv::Brightness: sv::brightness(cv, F, brWhich, brValue(brWhich)); break;
    case sv::Wifi: {
      bool ok = WiFi.status() == WL_CONNECTED;
      int r = WiFi.RSSI(), bars = r > -55 ? 4 : r > -65 ? 3 : r > -75 ? 2 : 1;
      std::string st = "没连上";
      int left = wifisetup::retryInSec();
      if (wifisetup::trying()) st = "正在连…";
      else if (left >= 0) {
        char b[48];
        snprintf(b, sizeof b, "没找到这个网络，%d 分钟后再试", (left + 59) / 60);
        st = b;
      }
      // 没连上时显示存着的网络名（原来用 WiFi.SSID()，没连上是空的，屏上就写“没有设置”，看着像忘了）
      sv::wifi(cv, F, ok ? WiFi.SSID().c_str() : wifisetup::saved().c_str(), ok, bars, WiFi.localIP().toString().c_str(), st);
      break;
    }
    case sv::Phones: sv::phones(cv, F, listRows, listN, listN < MAX_PHONES); break;
    case sv::WifiSetup: sv::wifiSetup(cv, F, (int)wifisetup::state(), qrBits, qrN, wifisetup::target().c_str(), wifisetup::failHint()); break;
    case sv::Pairing: {
      int left = pairingOpen ? (int)((int32_t)(pairingUntilMs - now) / 1000) : 0;
      sv::pairing(cv, F, left < 0 ? 0 : left, PAIR_WINDOW_MS / 1000, DEVICE_NAME);
      break;
    }
    case sv::Forget: sv::forget(cv, F, forgetIdx >= 0 && forgetIdx < listN ? listRows[forgetIdx].name : ""); break;
    case sv::Zero: {   // 角度校准页（原来的归零页）
      const cal::Table& t = cfg.cal[zeroCh];
      float pts[cal::Table::MAX];
      for (int i = 0; i < t.n; ++i) pts[i] = t.p[i].deg;
      std::sort(pts, pts + t.n);
      uint32_t ms = millis();
      bool showMsg = calMsg && ms - calMsgMs < 3000;
      sv::calib(cv, F, board::CHANNELS[zeroCh].name, board::CH_N > 1 ? board::CHANNELS[(zeroCh + 1) % board::CH_N].name : nullptr,
                live[zeroCh].has, live[zeroCh].moving, live[zeroCh].angle, calTarget, pts, t.n, showMsg ? calMsg : nullptr, calWarn,
                zeroSetMs && ms - zeroSetMs < 2000, clearArmMs && ms - clearArmMs < 3000);
      break;
    }
    case sv::Clock: sv::clock(cv, F, cfg.idleOn, cfg.idleFrom, cfg.idleTo); break;
    case sv::ScreenRules: sv::screenRules(cv, F, cfg.pauseSec, cfg.angleSec, cfg.idleOn, cfg.idleFrom, cfg.idleTo, time(nullptr) >= 1700000000); break;
    case sv::Styles:
      for (int st = 0; st < ast::STYLE_COUNT; ++st) {
        if (!thumbs[st]) continue;
        float x, y;
        sv::stylePos(st, x, y);
        sv::blitThumb(fb, thumbs[st], (int)x, (int)y, !(cfg.styleMask & (1u << st)));
      }
      sv::styles(cv, F, cfg.styleMask);
      break;
    default: break;
  }
  present();
}

// 按着拖：亮度页沿边拖
static void settingsRaw(bool pressed, int x, int y, uint32_t now) {
  settingsTouchMs = now;
  if (pressed && !gest.down) dragUsed = false;   // 新的一次按下
  if (page == sv::Zero) {   // 校准页的 ±：按下就加一，按住 0.5 秒以后每 0.12 秒再加一
    if (!pressed) { stepDir = 0; return; }
    int d = sv::calibStepHit(x, y);
    if (!gest.down) {
      stepDir = d;
      if (d) { calTarget = std::max(-30, std::min(90, calTarget + d)); stepHoldMs = stepRepeatMs = now; dragUsed = true; clearArmMs = 0; setPending = 2; }
    } else if (stepDir && d == stepDir && now - stepHoldMs > 500 && now - stepRepeatMs > 120) {
      calTarget = std::max(-30, std::min(90, calTarget + d)); stepRepeatMs = now; setPending = 2;
    }
    return;
  }
  if (!pressed || page != sv::Brightness) return;
  float v;
  if (!sv::brightnessHit(x, y, v)) return;
  dragUsed = true;
  float nv = std::max(0.05f, v);
  if (fabsf(nv - brValue(brWhich)) > 0.004f) { brValue(brWhich) = nv; setPending = 2; }
}

static void settingsGesture(gesture::G g, uint32_t now) {
  settingsTouchMs = now;
  if (dragUsed) return;   // 刚才在拖亮度，不算轻点或滑动
  if (g == gesture::G::SwipeRight) {   // 右滑返回
    if (page == sv::Ring) setExiting = true;
    else if (page == sv::Forget) goPage(sv::Phones);
    else if (page == sv::Pairing) { closePairing(); refreshPhones(); goPage(sv::Phones); }
    else if (page == sv::WifiSetup) { wifisetup::stop(); goPage(sv::Wifi); }
    else if (page == sv::Clock) goPage(sv::ScreenRules);   // 时钟时段是“亮屏”里点进来的
    else goPage(sv::Ring);
    return;
  }
  if (g != gesture::G::Tap) return;
  int x = gest.x0, y = gest.y0;
  bool hasBack = page != sv::Ring && page != sv::Pairing && page != sv::Forget;
  if ((hasBack && sv::backHit(x, y)) || (page == sv::Ring && sv::ringCenterHit(x, y))) {   // 返回按钮 / 菜单中间 = 退出
    settingsGesture(gesture::G::SwipeRight, now);
    return;
  }
  switch (page) {
    case sv::Ring: {
      int k = sv::ringHit(x, y);
      if (k < 0) break;
      if (sv::RING_PAGES[k] == sv::Phones) refreshPhones();
      if (sv::RING_PAGES[k] == sv::Zero) { calTarget = 0; calMsg = nullptr; clearArmMs = 0; zeroSetMs = 0; }
      goPage(sv::RING_PAGES[k]);
      break;
    }
    case sv::Wifi:
      if (sv::wifiChangeHit(x, y)) { wifisetup::start(); qrN = 0; wsShown = -1; goPage(sv::WifiSetup); }
      break;
    case sv::Brightness: {
      int k = sv::brightnessSegHit(x, y);
      if (k >= 0 && k != brWhich) { brWhich = k; setPending = 2; }
      break;
    }
    case sv::Phones: {
      if (sv::phonesPairHit(x, y) && listN < MAX_PHONES) { openPairing(PAIR_WINDOW_MS); goPage(sv::Pairing); break; }
      int r = sv::phonesRowHit(x, y, std::min(listN, 2));
      if (r >= 0) { forgetIdx = r; goPage(sv::Forget); }
      break;
    }
    case sv::Pairing: closePairing(); refreshPhones(); goPage(sv::Phones); break;
    case sv::Forget: {
      int k = sv::forgetHit(x, y);
      if (k == 0 && forgetIdx >= 0 && forgetIdx < listN) {
        Serial.printf("[settings] 忘记 %s\n", listRows[forgetIdx].name.c_str());
        {   // 连着的先断开，再删绑定（ble_gap_unpair 在配对窗口开着时会回“忙”，2026-11-27 实测）
          std::lock_guard<std::recursive_mutex> lk(mtx);
          for (auto& ph : phones) {
            struct ble_gap_conn_desc d;
            if (ph.stage != Stage::Free && ble_gap_conn_find(ph.conn, &d) == 0 && ble_addr_cmp(&d.peer_id_addr, &listAddr[forgetIdx]) == 0)
              ble_gap_terminate(ph.conn, BLE_ERR_REM_USER_CONN_TERM);
          }
        }
        int rc = ble_store_util_delete_peer(&listAddr[forgetIdx]);
        Serial.printf("[settings] 删绑定 rc=%d\n", rc);
        if (rc == 0) {
          Preferences pr;
          pr.begin(PREF_NS, false);
          if (pr.isKey(phoneKey(listAddr[forgetIdx]).c_str())) pr.remove(phoneKey(listAddr[forgetIdx]).c_str());
          pr.end();
        }
      }
      if (k >= 0) { refreshPhones(); goPage(sv::Phones); }
      break;
    }
    case sv::Zero: {   // 角度校准
      uint32_t ms = millis();
      auto say = [&](const char* m, bool warn) { calMsg = m; calWarn = warn; calMsgMs = ms; };
      if (board::CH_N > 1 && sv::calibNameHit(x, y)) {   // 换一面墙
        zeroCh = (zeroCh + 1) % board::CH_N; zeroSetMs = 0; clearArmMs = 0; calMsg = nullptr; setPending = 2; break;
      }
      if (sv::calibStepHit(x, y)) break;   // ± 在按下时就处理了（settingsRaw，按住连续加减）
      if (sv::calibClearHit(x, y)) {
        if (clearArmMs && ms - clearArmMs < 3000) {   // 第二下：真的清空
          cfg.cal[zeroCh] = cal::Table();
          live[zeroCh].angle = cfg.cal[zeroCh].apply(live[zeroCh].raw);
          clearArmMs = 0;
          say("清空了，先在 0° 记一个点", false);
          Serial.printf("[settings] %s 校准清空\n", board::CHANNELS[zeroCh].name);
        } else {
          clearArmMs = ms;
          say("再点一下“确定”就清空", true);
        }
        setPending = 2;
        break;
      }
      clearArmMs = 0;
      if (sv::calibRecordHit(x, y)) {
        Live& L = live[zeroCh];
        if (!L.has) { say("没有传感器信号", true); }
        else if (L.moving) { say("墙在动，停稳再记", true); }
        else if (zeroSetMs && ms - zeroSetMs < 2000) break;
        else {
          cal::Result r = cfg.cal[zeroCh].add(L.raw, (float)calTarget);
          if (r == cal::Added || r == cal::Replaced) {
            L.angle = cfg.cal[zeroCh].apply(L.raw);
            zeroSetMs = ms;
            if (r == cal::Replaced) say("离旧的点太近，换掉了旧的", false); else calMsg = nullptr;
          } else if (r == cal::Inconsistent) say("对不上：角度选错了？", true);
          else say("点满了，先清空", true);
          Serial.printf("[settings] %s 记点 读数 %.2f° = %d°：结果 %d\n", board::CHANNELS[zeroCh].name, L.raw, calTarget, (int)r);
          printCal(zeroCh);
        }
        setPending = 2;
      }
      break;
    }
    case sv::ScreenRules: {
      int k = sv::screenRulesHit(x, y);
      if (k == 0) cfg.pauseSec = sv::nextStep(sv::PAUSE_STEPS, cfg.pauseSec);
      else if (k == 1) cfg.angleSec = sv::nextStep(sv::ANGLE_STEPS, cfg.angleSec);
      else if (k == 2) { goPage(sv::Clock); break; }
      if (k >= 0) { setPending = 2; Serial.printf("[settings] 亮屏：暂停后 %d 秒，墙停下后 %d 秒（0 = 一直亮）\n", cfg.pauseSec, cfg.angleSec); }
      break;
    }
    case sv::Clock: {
      int k = sv::clockHit(x, y);
      if (k == 0) cfg.idleOn = !cfg.idleOn;
      else if (k == 1 && cfg.idleFrom > 0) --cfg.idleFrom;
      else if (k == 2 && cfg.idleFrom + 1 < cfg.idleTo) ++cfg.idleFrom;
      else if (k == 3 && cfg.idleTo - 1 > cfg.idleFrom) --cfg.idleTo;
      else if (k == 4 && cfg.idleTo < 24) ++cfg.idleTo;
      if (k >= 0) setPending = 2;
      break;
    }
    case sv::Styles: {
      int k = sv::styleHit(x, y);
      if (k >= 0 && k < ast::STYLE_COUNT) {
        uint32_t m = cfg.styleMask ^ (1u << k);
        if (m) { cfg.styleMask = m; setPending = 2; }   // 至少留一种
      } else if (k == 4 && !demo.active) {            // 试一下：演示完回到这页
        saveCfg();
        returnPage = sv::Styles;
        demoReturn = true;
        startDemo(now);
      }
      break;
    }
    default: break;
  }
}

static void updateSettings(uint32_t now) {
  if (mode != Mode::Settings) {   // 进设置：先把当前画面淡到黑
    if (level > 0) {
      fadeTo(0, FADE_SWAP_MS);
      if (mode == Mode::Idle) renderIdle(now);
      else if (mode == Mode::Music && shown.has) renderFrame(now);
      return;
    }
    mode = Mode::Settings;
    wantSettings = false;
    setExiting = false;
    haveDim = false;
    goPage(returnPage);
    returnPage = sv::Ring;
    settingsTouchMs = now;
    realignPanel("设置");
    Serial.println("[settings] 进入设置");
  }
  if (setExiting) {               // 出设置：淡到黑，存好，回到平时的画面
    fadeTo(0, FADE_SWAP_MS);
    if (level > 0) return;
    if (page == sv::Pairing) closePairing();
    wifisetup::stop();
    saveCfg();
    mode = Mode::Music;
    setExiting = false;
    if (shown.has) rebuildAlpha(now);
    realignPanel("出设置");
    Serial.println("[settings] 退出设置");
    return;
  }
  if (page == sv::WifiSetup) {   // 换 Wi‑Fi：热点和网页在这里跑；状态变了就重画
    wifisetup::loop(now);
    int st = (int)wifisetup::state();
    if (st == wifisetup::Off) goPage(sv::Wifi);   // 到时间关了 / 连上后自己关了
    else if (st != wsShown) {
      if (st == wifisetup::Ap && !qrN && !wifisetup::qr(qrBits, qrN)) Serial.println("[wifi] 二维码生成失败");
      wsShown = st;
      setPending = 2;
      realignPanel("Wi‑Fi 状态变了");
    }
    settingsTouchMs = now;   // 这页不自动退出（热点自己 10 分钟关）
  }
  if (page != sv::Pairing && now - settingsTouchMs > 30000) { setExiting = true; return; }   // 30 秒没人碰
  if (page == sv::Pairing && !pairingOpen) { refreshPhones(); goPage(sv::Phones); }        // 配对窗口到时间了
  if (page == sv::Wifi && now % 2000 < 30) setPending = std::max(setPending, 1);           // 信号格慢慢刷新
  { static uint32_t lastZ = 0; if (page == sv::Zero && now - lastZ > 300) { lastZ = now; setPending = std::max(setPending, 1); } }   // 读数跟着变
  renderSettings(now);
  fadeTo(page == sv::Brightness ? brValue(brWhich) : 0.8f, 300);   // 亮度页：拖的时候直接看到效果
}

static void updateScreen(uint32_t now) {
  static uint32_t last = 0;
  uint32_t dt = last ? now - last : 0;
  last = now;
  if (!screenOk) return;

  // 封面到了：从当前背景过渡过去
  uint32_t id;
  if (cover::take(id, *texNext) && id == coverReqId && shown.has) {
    texMix = 0.001f;
    uint8_t dc[3];
    bg::dominant(*texNext, dc);
    for (int k = 0; k < 3; ++k) arcTarget[k] = dc[k];
  }
  for (int k = 0; k < 3; ++k) {   // 弧的颜色跟着封面一起渐变
    float d = arcTarget[k] - arcCol[k], step = 255.0f * dt / COVER_FADE_MS;
    arcCol[k] += d > step ? step : (d < -step ? -step : d);
  }

  pollTouch(now);
  if (wantSettings) { updateSettings(now); return; }
  updateLive(now);
  if (demo.active || mode == Mode::Angle || (mode != Mode::Settings && liveShow(now))) { updateAngle(now); return; }
  if (mode == Mode::Settings) { updateSettings(now); return; }
  if (texMix > 0) {
    texMix += (float)dt / COVER_FADE_MS;
    if (texMix >= 1) { std::swap(texCur, texNext); texMix = 0; }
  }

  target = pickTarget(now);
  char hm[8];
  if (mode == Mode::Idle) {
    if (!target.has && idleClockText(hm)) { fadeTo(cfg.blIdle, IDLE_FADE_MS); renderIdle(now); return; }
    if (level > 0) { fadeTo(0, FADE_SWAP_MS); renderIdle(now); return; }   // 来歌了（或到点熄屏）：先淡到黑
    mode = Mode::Music;
    Serial.println("[screen] 闲时画面结束");
  }
  if (target == shown) {
    if (shown.has) {
      shown.duration = target.duration;
      fadeTo(MUSIC_LEVEL, (uint32_t)(FADE_IN_MS / MUSIC_LEVEL));
      renderFrame(now);
    } else if (IDLE_CLOCK && level <= 0 && idleReady && idleClockText(hm)) {
      mode = Mode::Idle;               // 黑着、没歌：换成闲时树影
      realignPanel("闲时");
      Serial.println("[screen] 闲时画面");
    } else {
      fadeTo(0, (uint32_t)(FADE_OUT_MS / MUSIC_LEVEL));
    }
    return;
  }
  // 内容要变：先淡到黑（换歌快一点，熄屏慢一点），黑了再换内容、再淡入。亮着时不直接换字。
  if (level > 0) {
    fadeTo(0, (uint32_t)((target.has ? FADE_SWAP_MS : FADE_OUT_MS) / MUSIC_LEVEL));
    if (shown.has) renderFrame(now);
    return;
  }
  shown = target;
  if (shown.has) {
    startSong(now);
    renderFrame(now);
  } else {
    Serial.println("[screen] 熄屏");
  }
}

// 校色卡（定白平衡用；串口发 k 调出来）：四列 A–D 各一档白平衡，每列五块颜色，和电脑上
// design/out/Tensio调性.png 右上角的色块（纸、灯箱橙、洞石、铝）以及暖白对着看。点一下屏幕退出。
static const float WB_PRESETS[4][3] = {{1, 1, 1}, {1, 0.95f, 0.86f}, {1, 0.91f, 0.76f}, {1, 0.87f, 0.66f}};
static void showCalibration() {
  const ast::Col sw[5] = {ast::PAPER, ast::WARM, ast::STONE, ast::AMBER, {150, 155, 160}};
  uint16_t* fb = fbs[backFb];
  memset(fb, 0, geo.N * geo.N * 2);
  for (int c = 0; c < 4; ++c)
    for (int r = 0; r < 5; ++r) {
      const float* g = WB_PRESETS[c];
      uint16_t v = Fb565::pack(sw[r].r * g[0], sw[r].g * g[1], sw[r].b * g[2]);
      for (int y = 126 + r * 46; y < 126 + r * 46 + 40; ++y)
        for (int x = 62 + c * 90; x < 62 + c * 90 + 82; ++x) fb[y * geo.N + x] = v;
    }
  Fb565 cv{fb};
  const char* L[] = {"A", "B", "C", "D"};
  for (int c = 0; c < 4; ++c) ast::label(cv, *angleFonts.l24, angleFonts, L[c], 62 + c * 90 + 41, 112, ast::gray(0.85f));
  ast::label(cv, *angleFonts.l24, angleFonts, "TAP TO EXIT", 240, 392, ast::gray(0.5f), 1, 4);
  present();
  fadeTo(1.0f, 400);
  Serial.println("[calib] 校色卡：A 现在 / B 暖一点 / C 更暖 / D 最暖；点一下屏幕退出");
  bool wasDown = false;
  for (uint32_t t0 = millis(); millis() - t0 < 180000;) {
    bool pressed; int x, y;
    if (touchOk && touch::poll(pressed, x, y)) {
      if (pressed) wasDown = true;
      else if (wasDown) break;
    }
    delay(40);
  }
  fadeTo(0, 400);
  delay(500);
  Serial.println("[calib] 退出");
}

void setup() {
  pinMode(BACKLIGHT_PIN, OUTPUT);
  digitalWrite(BACKLIGHT_PIN, LOW);  // 开机第一件事：关背光，第一帧画好前不亮
  pinMode(BOOT_KEY_PIN, INPUT_PULLUP);

  Serial.setTxTimeoutMs(0);   // 电脑没在读时不等，免得打印卡住程序
  Serial.begin(115200);
  for (int i = 0; i < 300 && !Serial; ++i) delay(10);
  Serial.println("\n=== yanu bringup: ams_test ===");
  loadCfg();
  wb::set(WB_PRESETS[2][0], WB_PRESETS[2][1], WB_PRESETS[2][2]);   // 白平衡用 C 档（2026-11-27 用户对着电脑色块挑的）；要在算背景之前设
  fontsOk = mountFont();
  buildAngleBackgrounds();   // 在屏幕开始扫描之前算：算的时候大量写 PSRAM，屏幕已经在扫的话会和它抢带宽、画面错位
  if (fontsOk) buildThumbs();
  initScreen();
  if (screenOk) {             // 开机画面：黑底印 logo，淡入、停一下、淡出
    Fb565 cv{fbs[backFb]};
    idle::boot(cv, angleFonts);
    present();
    Serial.printf("[boot] 开机画面亮起，开机后 %u ms\n", (unsigned)millis());
    fadeTo(1.0f, 600);
    delay(600 + 2400);
    fadeTo(0, 700);
    delay(800);
    memset(fbs[0], 0, geo.N * geo.N * 2);   // 背光已经是 0
    memset(fbs[1], 0, geo.N * geo.N * 2);
  }

  UUID_AMS = makeUuid("89D3502B-0F36-433A-8EF4-C502AD55F8DC");
  UUID_ANCS = makeUuid("7905F431-B5CE-4E99-A40F-4B1E122D00D0");
  UUID_ENTITY_UPDATE = makeUuid("2F7CABCE-808D-411F-9A0C-BB92BA96C102");
  UUID_ENTITY_ATTR = makeUuid("C6B2F38C-23AB-46D8-A6AB-A3A870BBD5D7");
  UUID_REMOTE_CMD = makeUuid("9B3C81D8-57B1-4A8A-B8DF-0E56F7CA51C2");

  // ESP-NOW，固定信道 1（先开 Wi‑Fi，再开蓝牙）
  WiFi.persistent(false);   // Wi‑Fi 驱动默认每次连网都把网络名、密码再写一遍闪存；我们自己存，不用它存
  WiFi.onEvent([](arduino_event_id_t e, arduino_event_info_t info) {
    if (e == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {   // 没连上的原因（同一个原因只打一次）
      static int lastReason = -1;
      int r = info.wifi_sta_disconnected.reason;
      if (r != lastReason) Serial.printf("[wifi] 平时的网络断开/没连上，原因 %d（201=找不到这个网络，15/204=密码不对）\n", r);
      lastReason = r;
    }
    if (e == ARDUINO_EVENT_WIFI_STA_GOT_IP) Serial.printf("[wifi] 连上 %s，信道 %d\n", WiFi.SSID().c_str(), WiFi.channel());
    if (e == ARDUINO_EVENT_WIFI_STA_GOT_IP || e == ARDUINO_EVENT_WIFI_STA_DISCONNECTED || e == ARDUINO_EVENT_WIFI_AP_START ||
        e == ARDUINO_EVENT_WIFI_AP_STOP || e == ARDUINO_EVENT_WIFI_SCAN_DONE)
      requestRealign();   // 无线状态大变的时候顺手对齐
  });
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
  startEspNow();
  Serial.printf("Wi‑Fi MAC %s\n", WiFi.macAddress().c_str());
  WiFi.setAutoReconnect(true);
#ifdef HAVE_WIFI
  wifisetup::begin(WIFI_SSID, WIFI_PASS);   // 设置页里换过就用换过的；连上以后 ESP-NOW 跟着路由器的信道走
#else
  wifisetup::begin(nullptr, nullptr);
#endif
  configTzTime("CST-8", "ntp.aliyun.com", "ntp.tencent.com", "pool.ntp.org");   // 网上对时（北京时间），闲时时钟用

  // 蓝牙
  esp_err_t err = nimble_port_init();
  if (err != ESP_OK) {
    Serial.printf("nimble_port_init 失败 %d\n", err);
    return;
  }
  ble_hs_cfg.sync_cb = onSync;
  ble_hs_cfg.reset_cb = onReset;
  ble_hs_cfg.store_status_cb = ble_store_util_status_rr;  // 绑定满了删最老的
  ble_hs_cfg.sm_io_cap = BLE_SM_IO_CAP_NO_IO;             // Just Works：iPhone 上点“配对”即可
  ble_hs_cfg.sm_bonding = 0;
  ble_hs_cfg.sm_mitm = 0;
  ble_hs_cfg.sm_sc = 1;
  ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
  ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
  ble_svc_gap_init();
  ble_svc_gatt_init();
  blehid::registerServices();                 // 让 iPhone 蓝牙设置里看得到（见 ble_hid.h）
  ble_svc_gap_device_appearance_set(0x03C0);  // 外观：通用 HID
  ble_svc_gap_device_name_set(DEVICE_NAME);
  ble_att_set_preferred_mtu(517);
  ble_store_config_init();
  nimble_port_freertos_init(hostTask);

  gest.longMs = 3000;   // 长按 3 秒进设置，免得攀岩的人随手碰进去
}

void loop() {
  static uint32_t lastPrint = 0, bootDownMs = 0;
  static bool cleared = false, opened = false;
  uint32_t now = millis();

  // BOOT：按住 3 秒开配对窗口，按住 10 秒清空所有绑定
  if (digitalRead(BOOT_KEY_PIN) == LOW) {
    if (!bootDownMs) bootDownMs = now;
    if (!opened && now - bootDownMs > 3000) { openPairing(PAIR_WINDOW_MS); opened = true; }
    if (!cleared && now - bootDownMs > 10000) {
      ble_store_clear();
      Serial.println("[pair] 已清空所有绑定");
      cleared = true;
    }
  } else {
    bootDownMs = 0; cleared = false; opened = false;
  }
  if (pairingOpen && (int32_t)(now - pairingUntilMs) > 0) closePairing();

  // 测试用：电脑从串口发 'p' 打开配对窗口，发 'c' 清空绑定，发 'k' 显示校色卡，发 'd' 演示调角度
  while (Serial.available()) {
    int ch = Serial.read();
    if (ch == 'p') openPairing(PAIR_WINDOW_MS);
    if (ch == 'c') { ble_store_clear(); Serial.println("[pair] 已清空所有绑定"); }
    if (ch == 'k' && screenOk) showCalibration();   // 换了屏要重新挑白平衡时用
    if (ch == 'd' && !demo.active) startDemo(now);  // 演示一次调角度（长按现在用来进设置）
    if (ch == 'z') {   // 归零：有信号的墙都从头来，现在是 0°（屏上“角度归零”一样）
      bool any = false;
      for (int c = 0; c < board::CH_N; ++c)
        if (live[c].has) { cfg.cal[c].reset(live[c].raw, 0); any = true; printCal(c); }
      if (any) saveCfg(); else Serial.println("[cal] 没有传感器信号，不能归零");
    }
    if (ch == 'a') {   // 加校准点：a20 = 最近动过的那面墙现在是 20°；aK20 / aT35 / aS12.5 指定哪面墙
      String rest = Serial.readStringUntil('\n');
      rest.trim();
      int c = lastMovedCh;
      if (rest.length() && isalpha((unsigned char)rest[0])) {
        char L = toupper(rest[0]);
        c = -1;
        for (int i = 0; i < board::CH_N; ++i) if (board::CHANNELS[i].letter == L) c = i;
        rest = rest.substring(1);
      }
      float known = rest.toFloat();
      if (c < 0) Serial.println("[cal] 这块屏没有这面墙");
      else if (!live[c].has) Serial.printf("[cal] %s 没有传感器信号\n", board::CHANNELS[c].name);
      else if (live[c].moving) Serial.printf("[cal] %s 还在动，停稳再记\n", board::CHANNELS[c].name);
      else {
        static const char* why[] = {"加上了", "离已有的点太近，换掉了旧的", "", "和别的点对不上（角度输错了？），没记", "点满了（最多 6 个），没记"};
        cal::Result r = cfg.cal[c].add(live[c].raw, known);
        Serial.printf("[cal] %s 读数 %.2f° = %.1f°：%s\n", board::CHANNELS[c].name, live[c].raw, known, why[r]);
        if (r == cal::Added || r == cal::Replaced) { saveCfg(); live[c].angle = cfg.cal[c].apply(live[c].raw); }
        printCal(c);
      }
    }
    if (ch == 'l') for (int c = 0; c < board::CH_N; ++c) printCal(c);   // 列出校准点
    if (ch == 'r') { for (int c = 0; c < board::CH_N; ++c) cfg.cal[c] = cal::Table(); saveCfg(); Serial.println("[cal] 校准清掉了"); }
    if (ch == 'W') {   // 清掉存着的 Wi‑Fi，然后重启（编译进去的 wifi_secrets.h 也不用，干干净净重新扫码连）
      wifisetup::forget();
      Preferences p;
      p.begin(PREF_NS, false);
      p.putBool("wNoFb", true);   // 不再退回编译进去的那个网络
      p.end();
      Serial.println("[wifi] 2 秒后重启");
      Serial.flush();
      delay(2000);
      ESP.restart();
    }
    if (ch == 'P') {   // 查收包用：无线省电（连着路由器时芯片会间歇“打瞌睡”）开 / 关
      static bool psOff = false;
      psOff = !psOff;
      esp_err_t e = esp_wifi_set_ps(psOff ? WIFI_PS_NONE : WIFI_PS_MIN_MODEM);
      Serial.printf("[wifi] 省电%s：%s\n", psOff ? "关" : "开", esp_err_to_name(e));
    }
    if (ch == 'w') {   // 查画面不稳用：临时关 / 开 Wi‑Fi 连接（ESP-NOW 照常）
      if (WiFi.status() == WL_CONNECTED) { WiFi.setAutoReconnect(false); WiFi.disconnect(false, false); Serial.println("[wifi] 临时断开（再按 w 连回）"); }
      else { WiFi.setAutoReconnect(true); wifisetup::begin(nullptr, nullptr); Serial.println("[wifi] 连回"); }
    }
  }

  // 没找到 AMS 的重试；连上太久没加密的踢掉
  {
    std::lock_guard<std::recursive_mutex> lk(mtx);
    for (auto& p : phones) {
      if (p.stage == Stage::Connected && now - p.connectedMs > UNKNOWN_KICK_MS) {
        Serial.printf("[gap] slot=%d 连上 10 秒没加密，踢掉\n", phoneIndex(&p));
        ble_gap_terminate(p.conn, BLE_ERR_REM_USER_CONN_TERM);
        p.connectedMs = now;  // 防止重复踢
      }
      if (p.stage == Stage::Encrypted && p.retryAtMs && (int32_t)(now - p.retryAtMs) > 0) {
        p.retryAtMs = 0;
        if (p.discoverTries < 20) startDiscovery(p);
        else p.stage = Stage::Failed;
      }
    }
  }

  if (realignAtMs && (int32_t)(now - realignAtMs) >= 0) { realignAtMs = 0; realignPanel("写过闪存 / 无线状态变了"); }
  wifisetup::keep(now);   // 找不到网络时别让信道乱跳
  {   // 每 200 ms 广播一次“我在这个信道，我要这几个传感器”：传感器靠它找到屏（屏的信道跟着路由器走），名单里没有的传感器不会来
    static uint32_t lastHello = 0;
    if ((int32_t)(now - lastHello) >= 200) {
      lastHello = now;
      uint8_t ch = 1; wifi_second_chan_t sc;
      esp_wifi_get_channel(&ch, &sc);
      uint8_t macs[wlink::HELLO_MAX][6], heard = 0;
      int n = 0;
      for (int c = 0; c < board::CH_N && n < wlink::HELLO_MAX; ++c) {
        if (board::unset(board::CHANNELS[c].mac)) continue;
        memcpy(macs[n], board::CHANNELS[c].mac, 6);
        if (chLastMs[c] && (int32_t)(now - chLastMs[c]) < 3000) heard |= 1 << n;   // 告诉传感器：最近收到你没有
        ++n;
      }
      if (n) {
        uint8_t buf[64];
        int L = wlink::encodeHello(ch, macs, n, heard, buf);
        static const uint8_t BC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
        esp_now_send(BC, buf, L);
      }
    }
  }
  {   // 每秒悄悄对齐一次：没错位时什么都不变；万一被别的读写挤错位了（圆被顶起来），最多 1 秒自己恢复
    static uint32_t lastAlign = 0;
    if ((int32_t)(now - lastAlign) >= 1000) { lastAlign = now; esp_lcd_rgb_panel_restart(panel_handle); }
  }
  updateScreen(now);
  {
    static uint32_t worst = 0, lastLoop = 0;
    if (lastLoop && now - lastLoop > worst) worst = now - lastLoop;
    lastLoop = now;
    if (now - lastPrint >= 2000) { Serial.printf("loop 最慢一圈 %u ms\n", (unsigned)worst); worst = 0; }
  }

  if (now - lastPrint >= 2000) {
    lastPrint = now;
    printStatus();
    char hm[8];
    Serial.printf("时间：%s；画面模式 %d\n", idleClockText(hm) ? hm : "未对时或不在显示时段", (int)mode);
  }
  delay(20);
}
