// bringup/ams_test/src/ble_hid.h
// 让 iPhone 的“设置 → 蓝牙”里直接看到这块屏：屏自称一个“媒体遥控器”（蓝牙 HID，只有播放/音量三个键，
// 从来不发按键）。iPhone 的蓝牙设置只列 HID 这类设备；选遥控器不选键盘，是因为 iPhone 连上蓝牙键盘会藏起屏幕键盘。
// 这些特征都要加密才能读，所以 iPhone 一点它就会弹“配对”，走完配对后照常读 AMS（歌名）。
// 只在配对窗口开着时广播“我是遥控器”（见 main.cpp 的 startAdvertising）。
#pragma once
namespace blehid {
void registerServices();   // 在 ble_svc_gatt_init() 之后、nimble_port_freertos_init() 之前调用
}
