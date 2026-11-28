// bringup/ams_test/src/link.h
// 墙后传感器（C3）→ 屏 的 ESP-NOW 数据包（PLAN.md 第 5 步“数据包”）。屏和传感器两边共用这一份，纯 C++。
// 小端，逐字节编解码，不直接拷结构体：
//   [0..1] magic 'Y','W'  [2] 版本 1  [3..6] seq（u32）  [7..10] raw 角度（float，度）  [11] valid  [12..13] CRC16（前 12 字节）
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

namespace wlink {

static const int PACKET_LEN = 14;
static const uint8_t MAGIC0 = 'Y', MAGIC1 = 'W', VERSION = 1;

struct Packet {
  uint32_t seq = 0;
  float raw = 0;     // 度，正 = 往外倒（仰角墙）
  bool valid = false;
};

// CRC-16/CCITT-FALSE
inline uint16_t crc16(const uint8_t* d, int n) {
  uint16_t c = 0xFFFF;
  for (int i = 0; i < n; ++i) {
    c ^= (uint16_t)d[i] << 8;
    for (int k = 0; k < 8; ++k) c = (c & 0x8000) ? (uint16_t)((c << 1) ^ 0x1021) : (uint16_t)(c << 1);
  }
  return c;
}

inline void encode(const Packet& p, uint8_t* out) {
  out[0] = MAGIC0; out[1] = MAGIC1; out[2] = VERSION;
  for (int k = 0; k < 4; ++k) out[3 + k] = (uint8_t)(p.seq >> (8 * k));
  uint32_t r;
  memcpy(&r, &p.raw, 4);
  for (int k = 0; k < 4; ++k) out[7 + k] = (uint8_t)(r >> (8 * k));
  out[11] = p.valid ? 1 : 0;
  uint16_t c = crc16(out, 12);
  out[12] = (uint8_t)c; out[13] = (uint8_t)(c >> 8);
}

// 长度、magic、版本、CRC 任何一个不对都返回 false；raw 不是有限数或 |raw| > 180 也丢
inline bool decode(const uint8_t* d, int n, Packet& p) {
  if (n != PACKET_LEN || d[0] != MAGIC0 || d[1] != MAGIC1 || d[2] != VERSION) return false;
  if ((uint16_t)(d[12] | (d[13] << 8)) != crc16(d, 12)) return false;
  uint32_t s = 0, r = 0;
  for (int k = 0; k < 4; ++k) { s |= (uint32_t)d[3 + k] << (8 * k); r |= (uint32_t)d[7 + k] << (8 * k); }
  float raw;
  memcpy(&raw, &r, 4);
  if (!isfinite(raw) || fabsf(raw) > 180) return false;
  p.seq = s;
  p.raw = raw;
  p.valid = d[11] == 1;
  return true;
}

// ---- 屏 → 传感器的“我在这个信道，我要这几个传感器”----
// 屏连着路由器时信道跟着路由器走（不一定是 1），传感器不知道。屏每 200 ms 广播一次这个包，
// 传感器挨个信道听，听到“名单里有我”的屏就停在那个信道、点名发给它；名单里没有自己的屏一律不理。
// 两块屏、三个传感器（屏 1：K、T；屏 2：S）都在一个信道上也不会串：每个包都带发送方 MAC。
//   [0..1] 'Y','H'  [2] 版本 2  [3] 信道  [4] 名单里几个（1–4）  [5..] 每个 6 字节 MAC
//   [..] 1 字节：最近 3 秒收到了名单里的谁（位 i = 第 i 个）  [最后 2] CRC16（前面所有字节）
// 传感器靠这一位知道“屏到底收没收到我”：屏重启后，偶尔会出现屏的无线芯片回了“收到”、程序却拿不到包的情况，
// 原因没查清，传感器重启一次就好；所以传感器看到屏连续 5 秒说“没收到你”，就自己重启。
static const int HELLO_MAX = 4;
static const uint8_t HELLO1 = 'H', HELLO_VERSION = 2;
inline int helloLen(int n) { return 8 + 6 * n; }

// 返回长度
inline int encodeHello(uint8_t channel, const uint8_t (*macs)[6], int n, uint8_t heard, uint8_t* out) {
  out[0] = MAGIC0; out[1] = HELLO1; out[2] = HELLO_VERSION; out[3] = channel; out[4] = (uint8_t)n;
  for (int i = 0; i < n; ++i) memcpy(out + 5 + 6 * i, macs[i], 6);
  out[5 + 6 * n] = heard;
  int L = 6 + 6 * n;
  uint16_t c = crc16(out, L);
  out[L] = (uint8_t)c; out[L + 1] = (uint8_t)(c >> 8);
  return L + 2;
}
inline bool decodeHello(const uint8_t* d, int len, uint8_t& channel, uint8_t (*macs)[6], int& n, uint8_t& heard) {
  if (len < helloLen(1) || d[0] != MAGIC0 || d[1] != HELLO1 || d[2] != HELLO_VERSION) return false;
  n = d[4];
  if (n < 1 || n > HELLO_MAX || len != helloLen(n)) return false;
  int L = 6 + 6 * n;
  if ((uint16_t)(d[L] | (d[L + 1] << 8)) != crc16(d, L)) return false;
  if (d[3] < 1 || d[3] > 14) return false;
  channel = d[3];
  for (int i = 0; i < n; ++i) memcpy(macs[i], d + 5 + 6 * i, 6);
  heard = d[5 + 6 * n];
  return true;
}
inline bool isHello(const uint8_t* d, int len) { return len >= 2 && d[0] == MAGIC0 && d[1] == HELLO1; }
// 名单里第几个是我（不在返回 -1）
inline int helloIndex(const uint8_t (*macs)[6], int n, const uint8_t* me) {
  for (int i = 0; i < n; ++i) if (memcmp(macs[i], me, 6) == 0) return i;
  return -1;
}

}  // namespace wlink
