// bringup/ams_test/src/touch.cpp
// GT911 的读写、复位照抄微雪例程 Touch_GT911.cpp（地址 0x5D、坐标寄存器 0x814E、
// 复位：INT 脚 GPIO16 先拉低，经 TCA9554 的 EXIO2 拉低 10 ms 再拉高、等 200 ms，再放开 INT）。
// 改动：不用中断，loop 里每 20 ms 轮询一次；读不到不打印。
#include "touch.h"

#include <Arduino.h>
#include <Wire.h>
#include "TCA9554PWR.h"
#include "logtee.h"   // 日志同时从 USB 口和 UART 口出（要放在所有 include 后面）

namespace touch {

static const uint8_t ADDR = 0x5D;
static const int INT_PIN = 16;
static const uint16_t REG_XY = 0x814E;
static const uint16_t REG_PID = 0x8140;

static bool rd(uint16_t reg, uint8_t* buf, size_t n) {
  Wire.beginTransmission(ADDR);
  Wire.write((uint8_t)(reg >> 8));
  Wire.write((uint8_t)reg);
  if (Wire.endTransmission(true)) return false;
  if (Wire.requestFrom(ADDR, (uint8_t)n) != n) return false;
  for (size_t i = 0; i < n; ++i) buf[i] = Wire.read();
  return true;
}

static bool wr(uint16_t reg, uint8_t v) {
  Wire.beginTransmission(ADDR);
  Wire.write((uint8_t)(reg >> 8));
  Wire.write((uint8_t)reg);
  Wire.write(v);
  return Wire.endTransmission(true) == 0;
}

bool begin() {
  pinMode(INT_PIN, OUTPUT);
  digitalWrite(INT_PIN, LOW);
  Set_EXIO(EXIO_PIN2, Low);
  delay(10);
  Set_EXIO(EXIO_PIN2, High);
  delay(200);
  digitalWrite(INT_PIN, HIGH);
  pinMode(INT_PIN, INPUT);
  uint8_t id[4] = {0};
  bool ok = rd(REG_PID, id, 3);
  Serial.printf("[touch] GT911 %s，产品号 %c%c%c\n", ok ? "在" : "没应答", id[0], id[1], id[2]);
  return ok;
}

bool poll(bool& pressed, int& x, int& y) {
  uint8_t st;
  if (!rd(REG_XY, &st, 1)) return false;
  if (!(st & 0x80)) return false;  // 没有新数据
  int n = st & 0x0F;
  bool ok = true;
  if (n > 0 && n <= 5) {
    uint8_t b[8];
    ok = rd(REG_XY + 1, b, 8);  // 只要第一个点
    if (ok) {
      x = b[1] | (b[2] << 8);
      y = b[3] | (b[4] << 8);
    }
  }
  wr(REG_XY, 0);
  if (!ok) return false;
  pressed = n > 0 && n <= 5;
  return true;
}

}  // namespace touch
