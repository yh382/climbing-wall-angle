// 攀岩墙角度牌。只读角度、只管显示，不控制墙。
#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_system.h>

#include "scenes.h"
#include "web_page.h"

using namespace wall;

// 屏幕用库的默认脚位：R1 25 G1 26 B1 27 R2 14 G2 12 B2 13 A 23 B 19 C 5 D 17 LAT 4 OE 15 CLK 16
constexpr int kPinRx = 35, kPinTx = 32, kPinButton = 33;
constexpr uint32_t kPollMs = 100, kFrameMs = 40, kHoldMs = 3000, kSetupMs = 10 * 60 * 1000;

struct PanelCanvas : Canvas {
  MatrixPanel_I2S_DMA* p = nullptr;
  void set(int x, int y, Color c) override {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    p->drawPixelRGB888(x, y, c.r, c.g, c.b);
  }
};

PanelCanvas canvas;
AngleTracker tracker;
RollParser parser;
Director director;
Banner banner;
Preferences prefs;
WebServer server(80);
uint8_t brightness = 60;
bool setupOn = false, calibrated = false;
uint32_t setupAt = 0;
char password[9] = "";

void handleCalibrate() {
  const String k = server.arg("known");
  char* end = nullptr;
  const float known = strtof(k.c_str(), &end);
  if (end == k.c_str() || !(known >= -30 && known <= 90)) return server.send(400, "text/plain; charset=utf-8", "角度要在 -30 到 90 之间");
  if (!tracker.calibrate(known, server.arg("rev") == "1", millis()))
    return server.send(409, "text/plain; charset=utf-8", "没有校准：墙在动或传感器没信号");
  prefs.putFloat("offset", tracker.offset);
  prefs.putBool("rev", tracker.reversed);
  calibrated = true;
  server.send(200, "text/plain; charset=utf-8", "校准完成");
}

void handleBanner() {
  const String h = server.arg("h");
  const size_t n = h.length() / 4;
  if (h.length() % 4 || n > (size_t)kBannerMax) return server.send(400, "text/plain; charset=utf-8", "文字太长");
  for (size_t i = 0; i < n; i++) {
    char b[5];
    memcpy(b, h.c_str() + i * 4, 4);
    b[4] = 0;
    banner.col[i] = (uint16_t)strtoul(b, nullptr, 16);
  }
  banner.width = (int)n;
  if (n) prefs.putBytes("banner", banner.col, n * 2);
  else prefs.remove("banner");
  server.send(200, "text/plain; charset=utf-8", n ? "已更新" : "已清空");
}

void handleBrightness() {
  brightness = (uint8_t)constrain(server.arg("v").toInt(), 5, 160);
  canvas.p->setBrightness8(brightness);
  prefs.putUChar("bright", brightness);
  server.send(200, "text/plain; charset=utf-8", "亮度已保存");
}

void handleStatus() {
  char s[64];
  snprintf(s, sizeof s, "{\"ok\":%s,\"t\":%d,\"b\":%d,\"r\":%s}",
           tracker.state(millis()) != State::NoSignal ? "true" : "false", tracker.tenths(), brightness,
           tracker.reversed ? "true" : "false");
  server.send(200, "application/json", s);
}

void startSetup() {
  // 每次随机一个新密码，只显示在屏幕上
  snprintf(password, sizeof password, "%08lu", (unsigned long)(esp_random() % 100000000UL));
  WiFi.mode(WIFI_AP);
  WiFi.softAP("WALL-ANGLE", password);
  server.begin();
  setupOn = true;
  setupAt = millis();
}

void stopSetup() {
  server.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  setupOn = false;
}

void pollButton(uint32_t now) {
  static uint32_t downAt = 0;
  static bool down = false, fired = false;
  if (digitalRead(kPinButton) == LOW) {
    if (!down) { down = true; fired = false; downAt = now; }
    if (!fired && now - downAt >= kHoldMs) {
      fired = true;
      if (setupOn) stopSetup();
      else startSetup();
    }
  } else {
    down = false;
  }
}

void pollSensor(uint32_t now) {
  static uint32_t askedAt = 0;
  float raw;
  while (Serial1.available())
    if (parser.feed((uint8_t)Serial1.read(), raw)) tracker.addSample(raw, now);
  if (now - askedAt >= kPollMs) {
    askedAt = now;
    uint8_t q[8];
    buildRead(q, kSensorAddr, kRegRoll, 2);
    Serial1.write(q, sizeof q);
  }
}

void drawFrame(uint32_t now) {
  canvas.p->clearScreen();
  if (setupOn && (!calibrated || tracker.state(now) != State::Moving)) sceneSetup(canvas, tracker, password, now);
  else if (!calibrated) sceneUncalibrated(canvas);
  else director.draw(canvas, tracker, banner, now);
  canvas.p->flipDMABuffer();
}

void setup() {
  Serial.begin(115200);
  pinMode(kPinButton, INPUT_PULLUP);
  Serial1.begin(9600, SERIAL_8N1, kPinRx, kPinTx);
  WiFi.mode(WIFI_OFF);

  prefs.begin("wall", false);
  calibrated = prefs.isKey("offset");
  tracker.offset = prefs.getFloat("offset", 0);
  tracker.reversed = prefs.getBool("rev", false);
  brightness = prefs.getUChar("bright", 60);
  const size_t len = prefs.getBytesLength("banner");
  if (len > 0 && len <= sizeof banner.col) banner.width = (int)(prefs.getBytes("banner", banner.col, len) / 2);

  HUB75_I2S_CFG cfg(W, H, 1);
  cfg.double_buff = true;
  // 屏幕若花屏或缺色，多半是驱动芯片不同，换成 HUB75_I2S_CFG::FM6126A / FM6124 试
  cfg.driver = HUB75_I2S_CFG::SHIFTREG;
  canvas.p = new MatrixPanel_I2S_DMA(cfg);
  if (!canvas.p->begin()) {
    Serial.println("panel init failed");
    delay(2000);
    ESP.restart();
  }
  canvas.p->setBrightness8(brightness);

  server.on("/", HTTP_GET, [] { server.send(200, "text/html; charset=utf-8", kPage); });
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/calibrate", HTTP_POST, handleCalibrate);
  server.on("/banner", HTTP_POST, handleBanner);
  server.on("/brightness", HTTP_POST, handleBrightness);

  enableLoopWDT();  // 程序卡死会自动重启，避免屏幕停在旧角度上
}

void loop() {
  static uint32_t frameAt = 0;
  const uint32_t now = millis();
  pollSensor(now);
  pollButton(now);
  if (setupOn) {
    server.handleClient();
    if (millis() - setupAt >= kSetupMs) stopSetup();
  }
  if (now - frameAt >= kFrameMs) {
    frameAt = now;
    drawFrame(millis());
  }
  delay(1);
}
