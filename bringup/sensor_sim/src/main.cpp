// bringup/sensor_sim/src/main.cpp
// 墙后传感器（ESP32-C3 SuperMini + GY-521），按 link.h 的格式用 ESP-NOW 广播角度，每秒 10 包。
// - 接了 GY-521：50 Hz 读 MPU6050 → TiltFilter（tilt.h）→ 每 5 个样本发一包；没输出就发 valid=0，不重发旧值。
// - 没接 / 读不到：发模拟的墙（平时停着，每 20–40 秒以 3°/秒动一次；按一下 BOOT 键马上动），方便只测无线。
// - 信道：屏的信道跟着它连的路由器走。屏每 200 ms 广播“我在这个信道”（link.h 的 hello），
//   这里挨个信道听，听到就停在那个信道，然后点名发给屏（屏会回“收到”）；5 秒屏都没回应才重新找。
// 接线：GY-521 VCC→3V3，GND→GND，SDA→GPIO4，SCL→GPIO5；XDA、XCL、AD0、INT 不接。
// 不输出任何控制墙的信号。
#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_now.h>
#include <esp_wifi.h>

#include "link.h"
#include "tilt.h"

static const int BOOT_KEY = 9, LED = 8;   // SuperMini：BOOT 键 GPIO9，板载蓝灯 GPIO8（低电平亮）
static const int SDA_PIN = 4, SCL_PIN = 5;
static const uint8_t BROADCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static uint32_t seq = 0, sentOk = 0, sentFail = 0;

// ---------- 找屏的信道 ----------
// 找：挨个信道听屏的“我在这个信道，我要这几个传感器”（hello）。名单里有我，才停在那个信道、记下屏的 MAC；
//     名单里没有我的屏（比如 S 传感器听到屏 1）一律不理。谁归谁只在屏的 board.h 里定，三个传感器烧同一份程序。
// 找到以后点名发给屏（不是广播）：屏每收到一包，无线芯片会自动回一个“收到”，收不到还会自动重发几次。
// 5 秒既没收到“收到”、也没听到 hello，才算屏走了，重新找。（hello 在屏忙的时候常常发不出去，不能只靠它。）
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static volatile uint32_t helloMs = 0, ackMs = 0;
static volatile uint8_t helloCh = 0;
static volatile bool helloNew = false;
static uint8_t helloMac[6], screenMac[6], myMac[6];
static volatile uint32_t notMineMs = 0;   // 最近一次听到“名单里没有我”的屏
static volatile uint32_t screenHeardMeMs = 0;   // 屏最近一次说“收到你了”
static uint8_t notMineMac[6];
static bool haveScreen = false;
static uint8_t curCh = 1;
static bool locked = false;
static uint32_t dwellMs = 0;

static void setCh(uint8_t c) {
  curCh = c;
  esp_err_t e = esp_wifi_set_channel(c, WIFI_SECOND_CHAN_NONE);
  if (e != ESP_OK) Serial.printf("[ch] 换到信道 %d 失败 %d\n", c, e);
}
static int radioCh() { uint8_t c = 0; wifi_second_chan_t s; esp_wifi_get_channel(&c, &s); return c; }

static void onRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  uint8_t ch, list[wlink::HELLO_MAX][6], heard = 0;
  int n = 0;
  if (!wlink::decodeHello(data, len, ch, list, n, heard)) return;
  int me = wlink::helloIndex(list, n, myMac);
  if (me < 0) {   // 别的屏，不是我的
    portENTER_CRITICAL(&mux);
    notMineMs = millis();
    memcpy(notMineMac, info->src_addr, 6);
    portEXIT_CRITICAL(&mux);
    return;
  }
  portENTER_CRITICAL(&mux);
  if (heard & (1 << me)) screenHeardMeMs = millis();
  helloCh = ch;
  helloMs = millis();
  memcpy(helloMac, info->src_addr, 6);
  helloNew = true;
  portEXIT_CRITICAL(&mux);
}

static void updateChannel(uint32_t now) {
  uint8_t mac[6], ch = 0;
  bool fresh = false;
  portENTER_CRITICAL(&mux);
  if (helloNew) { helloNew = false; fresh = true; ch = helloCh; memcpy(mac, helloMac, 6); }
  portEXIT_CRITICAL(&mux);
  if (fresh) {
    if (!haveScreen || memcmp(mac, screenMac, 6) != 0) {
      if (haveScreen) esp_now_del_peer(screenMac);
      memcpy(screenMac, mac, 6);
      esp_now_peer_info_t peer = {};
      memcpy(peer.peer_addr, screenMac, 6);
      peer.channel = 0;   // 跟着当前信道
      peer.encrypt = false;
      esp_now_add_peer(&peer);
      haveScreen = true;
      Serial.printf("[ch] 屏的 MAC %02X:%02X:%02X:%02X:%02X:%02X\n", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    }
    if (!locked || ch != curCh) { setCh(ch); Serial.printf("[ch] 找到屏，停在信道 %d\n", ch); }
    if (!locked) { locked = true; ackMs = now; screenHeardMeMs = now; }
  }
  // 屏连续 5 秒说“没收到你”（可我这边发出去都有回执）：屏重启后偶尔会这样，自己重启一次就好
  if (locked && (int32_t)(now - helloMs) < 1000 && (int32_t)(now - screenHeardMeMs) > 5000) {
    Serial.println("[ch] 屏一直说没收到我，重启一次");
    Serial.flush();
    ESP.restart();
  }
  if (locked) {
    if ((int32_t)(now - ackMs) < 5000 || (int32_t)(now - helloMs) < 5000) return;
    locked = false;
    Serial.println("[ch] 5 秒屏都没回应，重新挨个信道找");
    dwellMs = now;
  }
  if ((int32_t)(now - dwellMs) >= 450) {   // 每个信道听 450 ms（屏 200 ms 喊一次，够听到两次）
    dwellMs = now;
    setCh(curCh >= 13 ? 1 : curCh + 1);
  }
}

// ---------- GY-521（MPU6050，寄存器见 bringup/datasheets/ RM-MPU-6000A-00） ----------
static uint8_t mpuAddr = 0;      // 0 = 没找到
static int readFails = 0;
static uint32_t lastInitMs = 0, sameSinceMs = 0;
static uint8_t lastRaw[6];
static float gx = 0, gy = 0, gz = 0;
static TiltFilter tilt;

static bool wr(uint8_t a, uint8_t reg, uint8_t v) {
  Wire.beginTransmission(a);
  Wire.write(reg);
  Wire.write(v);
  return Wire.endTransmission() == 0;
}
static bool mpuInit() {
  lastInitMs = millis();
  for (uint8_t a : {0x68, 0x69}) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() != 0) continue;
    bool ok = wr(a, 0x6B, 0x01)      // 唤醒，时钟用陀螺仪 X 轴
              && wr(a, 0x1C, 0x00)   // ±2 g
              && wr(a, 0x1A, 0x04);  // 低通：加速度带宽 21 Hz
    if (!ok) continue;
    Wire.beginTransmission(a);
    Wire.write(0x75);
    Wire.endTransmission(false);
    int who = Wire.requestFrom((int)a, 1) == 1 ? Wire.read() : -1;
    Serial.printf("[mpu] 找到 GY-521，地址 0x%02X，WHO_AM_I=0x%02X\n", a, who);
    mpuAddr = a;
    readFails = 0;
    sameSinceMs = millis();
    return true;
  }
  mpuAddr = 0;
  return false;
}
static bool mpuRead(uint32_t now) {   // 从 0x3B 连读 6 字节，三轴同一时刻
  Wire.beginTransmission(mpuAddr);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom((int)mpuAddr, 6) != 6) return false;
  uint8_t b[6];
  for (auto& v : b) v = Wire.read();
  if (memcmp(b, lastRaw, 6) == 0) {   // 6 字节 1 秒完全不变：芯片卡住了
    if ((int32_t)(now - sameSinceMs) > 1000) return false;
  } else {
    memcpy(lastRaw, b, 6);
    sameSinceMs = now;
  }
  gx = (int16_t)(b[0] << 8 | b[1]) / 16384.0f;
  gy = (int16_t)(b[2] << 8 | b[3]) / 16384.0f;
  gz = (int16_t)(b[4] << 8 | b[5]) / 16384.0f;
  return true;
}

// ---------- 模拟的墙（没接 GY-521 时用） ----------
static float cur = 20, from = 20, to = 20;
static uint32_t moveT0 = 0, moveMs = 0, nextMoveMs = 0;
static bool moving = false;
static void startMove(uint32_t now) {
  from = cur;
  float step = 10 + (esp_random() % 20);
  to = from + ((from > 35 || (from > 5 && (esp_random() & 1))) ? -step : step);
  to = to < 0 ? 0 : to > 55 ? 55 : to;
  moveMs = (uint32_t)(fabsf(to - from) / 3.0f * 1000);
  moveT0 = now;
  moving = true;
  Serial.printf("[sim] 墙开始动：%.1f → %.1f°\n", from, to);
}
static float simAngle(uint32_t now) {
  if (moving) {
    float k = moveMs ? std::min(1.0f, (now - moveT0) / (float)moveMs) : 1;
    cur = from + (to - from) * k * k * (3 - 2 * k);
    if (k >= 1) { moving = false; nextMoveMs = now + 20000 + esp_random() % 20000; Serial.printf("[sim] 停在 %.1f°\n", cur); }
  } else if ((int32_t)(now - nextMoveMs) > 0) {
    startMove(now);
  }
  return cur + ((esp_random() % 1000) / 1000.0f - 0.5f) * 0.06f;
}

static void onSent(const wifi_tx_info_t*, esp_now_send_status_t st) {   // 点名发：成功 = 屏回了“收到”
  if (st == ESP_NOW_SEND_SUCCESS) { ++sentOk; ackMs = millis(); } else ++sentFail;
}

static void send(float raw, bool valid) {
  if (!locked || !haveScreen) return;   // 还没找到屏就不发
  wlink::Packet p;
  p.seq = seq++;
  p.raw = raw;
  p.valid = valid;
  uint8_t buf[wlink::PACKET_LEN];
  wlink::encode(p, buf);
  esp_now_send(screenMac, buf, sizeof buf);
}

void setup() {
  pinMode(LED, OUTPUT);
  digitalWrite(LED, HIGH);
  pinMode(BOOT_KEY, INPUT_PULLUP);
  Serial.begin(115200);
  Wire.begin(SDA_PIN, SCL_PIN, 400000);
  Wire.setTimeOut(20);
  mpuInit();
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_get_mac(WIFI_IF_STA, myMac);   // ESP-NOW 发出去带的就是这个号
  setCh(1);
  if (esp_now_init() != ESP_OK) Serial.println("ESP-NOW 初始化失败");
  esp_now_register_send_cb(onSent);
  esp_now_register_recv_cb(onRecv);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, BROADCAST, 6);
  peer.channel = 0;   // 跟着当前信道
  peer.encrypt = false;
  esp_now_add_peer(&peer);
  nextMoveMs = millis() + 5000;
}

void loop() {
  static uint32_t lastSample = 0, lastPrint = 0;
  static float lastRawDeg = 0;
  static bool lastValid = false;
  static bool keyWas = false;
  uint32_t now = millis();
  updateChannel(now);

  if ((int32_t)(now - lastSample) >= 20) {   // 50 Hz
    lastSample = now;
    if (mpuAddr) {
      if (mpuRead(now)) {
        readFails = 0;
        float r;
        static int k = 0;
        bool out = tilt.add(gx, gy, gz, r);
        if (++k >= 5) {   // 每 5 个样本发一包
          k = 0;
          lastValid = out;
          if (out) lastRawDeg = r;
          send(r, out);   // 没输出就是 valid=0，不重发旧值
        }
      } else if (++readFails >= 10 && (int32_t)(now - lastInitMs) >= 1000) {
        Serial.println("[mpu] 连续读不到，重新初始化");
        tilt = TiltFilter();
        if (!mpuInit()) Serial.println("[mpu] 没找到 GY-521，改发模拟角度");
      }
    } else {
      static int k = 0;
      if (++k >= 5) {
        k = 0;
        bool key = digitalRead(BOOT_KEY) == LOW;
        if (key && !keyWas && !moving) startMove(now);   // 按一下马上动
        keyWas = key;
        lastRawDeg = simAngle(now);
        lastValid = true;
        send(lastRawDeg, true);
      }
      if ((int32_t)(now - lastInitMs) >= 2000) mpuInit();   // 插上了就自动用真的
    }
  }

  // 灯：没找到屏 = 快闪；找到了 = 灭（每秒短亮一下）
  digitalWrite(LED, locked ? ((now % 1000) < 40 ? LOW : HIGH) : ((now / 100) & 1 ? LOW : HIGH));

  if ((int32_t)(now - lastPrint) >= 2000) {   // 每 2 秒打一次（开机那几行常常读不到）
    lastPrint = now;
    Serial.printf("sensor MAC %s｜%s 信道 %d（无线实际 %d）｜%s｜已发 %u 包（屏回“收到” %u，没回 %u）\n", WiFi.macAddress().c_str(),
                  locked ? "找到屏，" : "在找屏，", curCh, radioCh(),
                  mpuAddr ? "GY-521" : "没接 GY-521（模拟）", (unsigned)seq, (unsigned)sentOk, (unsigned)sentFail);
    if (!locked && notMineMs && (int32_t)(now - notMineMs) < 5000)
      Serial.printf("  听到屏 %02X:%02X:%02X:%02X:%02X:%02X，但它的名单里没有我：要用这块传感器，把上面的 sensor MAC 填进屏的 board.h\n",
                    notMineMac[0], notMineMac[1], notMineMac[2], notMineMac[3], notMineMac[4], notMineMac[5]);
    if (mpuAddr)
      Serial.printf("  加速度 x=%.3f y=%.3f z=%.3f g（|g|=%.3f）→ 角度 %s%.2f°\n", gx, gy, gz, sqrtf(gx * gx + gy * gy + gz * gz),
                    lastValid ? "" : "（无效）", lastRawDeg);
    else
      Serial.printf("  模拟角度 %.1f°%s\n", cur, moving ? "（在动）" : "");
  }
  delay(2);
}
