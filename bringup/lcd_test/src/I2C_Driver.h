// 来自 waveshare_demo/Arduino/examples/LVGL_Arduino/I2C_Driver.h，未改初始化序列和时序
// 改动：只在文件头加了注释，代码未改。
#pragma once
#include <Arduino.h>   // bringup 2026-11-26 加：PlatformIO 不会像 Arduino IDE 那样自动给 .cpp 注入 Arduino.h，本工程的 .cpp 里要用 Serial/delay
#include <Wire.h> 

#define I2C_SCL_PIN       7
#define I2C_SDA_PIN       15


void I2C_Init(void);
bool I2C_Read(uint8_t Driver_addr, uint8_t Reg_addr, uint8_t *Reg_data, uint32_t Length);
bool I2C_Write(uint8_t Driver_addr, uint8_t Reg_addr, const uint8_t *Reg_data, uint32_t Length);