// bringup/ams_test/src/touch.h
// 触摸：GT911（I2C 0x5D）。复位时序和寄存器来自微雪例程
// waveshare_demo/Arduino/examples/LVGL_Arduino/Touch_GT911.*；这里改成轮询，不用中断脚。
#pragma once
#include <stdint.h>

namespace touch {
bool begin();                                   // 复位并读产品号，成功返回 true
// 读一次：有新数据返回 true，pressed/x/y 填当前状态。没有新数据返回 false（状态不变）。
bool poll(bool& pressed, int& x, int& y);
}
