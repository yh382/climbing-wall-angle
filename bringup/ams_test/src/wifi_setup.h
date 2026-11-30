// bringup/ams_test/src/wifi_setup.h
// 在屏上换 Wi‑Fi：屏开一个临时热点（随机 8 位密码）→ 屏上显示二维码 → iPhone 相机扫码连上热点 →
// 自动弹出网页，在手机上选 Wi‑Fi、输密码 → 屏连上新网络，存进 NVS（断电不丢）。热点 10 分钟没人用自动关。
// 平时开机：NVS 里有存过的就用存的，没有就用编译进去的（wifi_secrets.h，用户自己写的）。
#pragma once
#include <Arduino.h>

namespace wifisetup {

enum State { Off, Scanning, Ap, Connecting, Done, Failed };

void begin(const char* fallbackSsid, const char* fallbackPass);   // 开机连 Wi‑Fi
bool start();                 // 开始换 Wi‑Fi（先扫描附近网络，再开热点）
void loop(uint32_t now);      // 换 Wi‑Fi 期间每圈调用
void stop();                  // 关热点、回到平时
State state();
const char* apName();         // 热点名字
const char* apPassword();     // 这次的随机密码
String target();              // 正在连 / 刚连上的网络名
String current();             // 平时连的网络名
bool qr(uint8_t* bits, int& n);   // 二维码（扫了直接连热点）：n×n 个模块，bits[y*n+x] = 1 为黑；最大 57×57
uint32_t lastActivity();      // 最近一次有人访问网页（毫秒）
void keep(uint32_t now);      // 平时每圈调用：找不到网络 45 秒就停在一个信道，1/2/5 分钟后再试（不让信道乱跳，传感器跟得上）
bool parked();                // 现在是不是“找不到网络、停着”
String saved();               // 存着的网络名（没连上时也有）
void forget();                // 清掉存着的 Wi‑Fi（串口 W）
bool trying();                // 正在连存着的网络
int retryInSec();             // 停着时还有几秒再试（不在停着返回 -1）
const char* failHint();       // 换 Wi‑Fi 没连上时，屏上写的原因（密码不对 / 找不到 / 别的）

}  // namespace wifisetup
