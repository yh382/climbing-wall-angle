// bringup/ams_test/src/board.h
// 谁归谁：三个传感器的 MAC，两块屏各要哪几个。只在屏这边定；三个传感器烧同一份程序，不用分别设置
// （传感器听屏的“我在这”，名单里有自己才发给那块屏）。
// 传感器的 MAC：烧好后串口每 2 秒打印一次“sensor MAC …”。盒子外面写上 K / T / S 和这个号，对上了再装。
// 还没有的写全 0（屏就不等它）。
#pragma once
#include <stdint.h>

namespace board {

static constexpr uint8_t SENSOR_K[6] = {0x90, 0xDA, 0x72, 0x8F, 0xE9, 0x84};   // K 板：2026-11-28 第二块 C3
static constexpr uint8_t SENSOR_T[6] = {0x90, 0xDA, 0x72, 0x90, 0xCA, 0x0C};   // T 板：2026-11-28 第三块 C3
static constexpr uint8_t SENSOR_S[6] = {0x90, 0xDA, 0x72, 0x8F, 0xEC, 0x30};   // spray wall：2026-11-27 到的那块 C3

constexpr bool unset(const uint8_t* a) { for (int i = 0; i < 6; ++i) if (a[i]) return false; return true; }
constexpr bool same(const uint8_t* a, const uint8_t* b) { for (int i = 0; i < 6; ++i) if (a[i] != b[i]) return false; return true; }
constexpr bool clash(const uint8_t* a, const uint8_t* b) { return !unset(a) && !unset(b) && same(a, b); }
static_assert(!clash(SENSOR_K, SENSOR_T) && !clash(SENSOR_K, SENSOR_S) && !clash(SENSOR_T, SENSOR_S),
              "board.h：三个传感器里有两个 MAC 一样，抄错了");

// ---- 这块屏是哪块：编译时 -DSCREEN_ID=1（屏 1：K、T）或 2（屏 2：S，默认）。两块屏同一份程序 ----
#ifndef SCREEN_ID
#define SCREEN_ID 2
#endif
struct Channel {
  const uint8_t* mac;
  char letter;        // 设置存 NVS 用：zeroK / zeroT / zeroS
  const char* name;   // 屏上写的墙名
};
#if SCREEN_ID == 1
static constexpr int CH_N = 2;
inline const Channel CHANNELS[CH_N] = {{SENSOR_K, 'K', "K BOARD"}, {SENSOR_T, 'T', "T BOARD"}};
static constexpr const char* SCREEN_NAME = "WALL-ANGLE-KT";   // 蓝牙名、换 Wi‑Fi 的热点名
#else
static constexpr int CH_N = 1;
inline const Channel CHANNELS[CH_N] = {{SENSOR_S, 'S', "SPRAY WALL"}};
static constexpr const char* SCREEN_NAME = "WALL-ANGLE-S";
#endif

}  // namespace board
