// 电脑上测 link.h：clang++ -std=c++17 host/test_link.cpp -o /tmp/test_link && /tmp/test_link
#include <stdio.h>
#include "../src/link.h"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("失败：%s（第 %d 行）\n", #c, __LINE__); ++fails; } } while (0)
int main() {
  wlink::Packet a; a.seq = 0xFFFFFFFE; a.raw = -12.75f; a.valid = true;
  uint8_t b[wlink::PACKET_LEN];
  wlink::encode(a, b);
  wlink::Packet o;
  CHECK(wlink::decode(b, wlink::PACKET_LEN, o) && o.seq == a.seq && o.raw == a.raw && o.valid);
  CHECK(!wlink::decode(b, wlink::PACKET_LEN - 1, o));                 // 长度不对
  for (int i = 0; i < wlink::PACKET_LEN; ++i) {                       // 任何一个字节坏了都丢
    uint8_t c[wlink::PACKET_LEN]; memcpy(c, b, sizeof c); c[i] ^= 0x10;
    CHECK(!wlink::decode(c, wlink::PACKET_LEN, o));
  }
  a.raw = 200; wlink::encode(a, b); CHECK(!wlink::decode(b, wlink::PACKET_LEN, o));   // 超出 ±180
  a.raw = NAN; wlink::encode(a, b); CHECK(!wlink::decode(b, wlink::PACKET_LEN, o));   // 不是数
  a.raw = 38; a.valid = false; wlink::encode(a, b); CHECK(wlink::decode(b, wlink::PACKET_LEN, o) && !o.valid);
  {   // “我在这个信道，我要这几个传感器”
    const uint8_t want[2][6] = {{1, 2, 3, 4, 5, 6}, {0x90, 0xDA, 0x72, 0x8F, 0xEC, 0x30}};
    const uint8_t other[6] = {1, 2, 3, 4, 5, 7};
    uint8_t h[64], ch = 0, got[wlink::HELLO_MAX][6];
    uint8_t heard = 0;
    int n = 0, L = wlink::encodeHello(9, want, 2, 0x2, h);
    CHECK(L == wlink::helloLen(2));
    CHECK(wlink::decodeHello(h, L, ch, got, n, heard) && ch == 9 && n == 2 && heard == 0x2 && memcmp(got, want, 12) == 0);
    CHECK(wlink::helloIndex(got, n, want[1]) == 1 && wlink::helloIndex(got, n, other) == -1);
    CHECK(wlink::isHello(h, L) && !wlink::isHello(b, wlink::PACKET_LEN));
    CHECK(!wlink::decode(h, L, o));                                    // 不会被当成角度包
    CHECK(!wlink::decodeHello(b, wlink::PACKET_LEN, ch, got, n, heard));      // 角度包也不会被当成它
    for (int i = 0; i < L; ++i) { uint8_t c[64]; memcpy(c, h, L); c[i] ^= 0x04; CHECK(!wlink::decodeHello(c, L, ch, got, n, heard)); }
    CHECK(!wlink::decodeHello(h, L - 1, ch, got, n, heard));
    L = wlink::encodeHello(0, want, 1, 0, h); CHECK(!wlink::decodeHello(h, L, ch, got, n, heard));   // 信道 0 不对
  }
  printf(fails ? "有 %d 项失败\n" : "全部通过\n", fails);
  return fails != 0;
}
