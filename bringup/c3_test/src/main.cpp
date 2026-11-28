// bringup/c3_test/src/main.cpp
// 只为了触发平台下载 ESP32-C3 用的 RISC-V 编译器（BRINGUP_PLAN.md 第 1 节第 6 项）。
// 不是正式固件，正式固件见 PLAN.md 第 5 步的 sensor 环境。
#include <Arduino.h>

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.printf("c3_test ok: %s rev %d, flash %lu bytes\n",
                ESP.getChipModel(), ESP.getChipRevision(),
                (unsigned long)ESP.getFlashChipSize());
}

void loop() {}
