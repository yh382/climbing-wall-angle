// 电脑上跑的测试：make test
#include <stdio.h>
#include <stdlib.h>
#include <vector>

#include "../include/scenes.h"
using namespace wall;

static int failed = 0, total = 0;
#define CHECK(x) do { total++; if (!(x)) { failed++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); } } while (0)

static std::vector<uint8_t> reply(float deg) {
  const int16_t r = (int16_t)lroundf(deg / 180 * 32768);
  std::vector<uint8_t> f{0x50, 3, 4, (uint8_t)((uint16_t)r >> 8), (uint8_t)r, 0x12, 0x34};
  const uint16_t c = crc16(f.data(), f.size());
  f.push_back(c & 0xFF);
  f.push_back(c >> 8);
  return f;
}

static int feed(RollParser& p, const std::vector<uint8_t>& v, float& out) {
  int n = 0;
  for (auto b : v) n += p.feed(b, out);
  return n;
}

static uint32_t run(AngleTracker& t, uint32_t now, int ms, float from, float to, float noise = 0) {
  for (int i = 0; i < ms; i += 100) {
    const float n = noise * ((rand() % 2001) / 1000.0f - 1);
    t.addSample(from + (to - from) * i / ms + n, now);
    now += 100;
  }
  return now - 100;  // 最后一次采样的时刻
}

struct Count : Canvas {
  int out = 0, lit = 0;
  bool px[H][W] = {};
  void set(int x, int y, Color) override {
    if (x < 0 || y < 0 || x >= W || y >= H) { out++; return; }
    if (!px[y][x]) lit++;
    px[y][x] = true;
  }
};

int main() {
  // 厂商文档里的两条示例命令，逐字节对上
  uint8_t q[8];
  buildRead(q, 0x50, 0x3D, 3);
  const uint8_t doc1[8] = {0x50, 0x03, 0x00, 0x3D, 0x00, 0x03, 0x99, 0x86};
  CHECK(!memcmp(q, doc1, 8));
  buildRead(q, 0x50, 0x34, 3);
  const uint8_t doc2[8] = {0x50, 0x03, 0x00, 0x34, 0x00, 0x03, 0x49, 0x84};
  CHECK(!memcmp(q, doc2, 8));

  // 解析：正常、负角、回显+杂波、坏校验、断在半截
  { RollParser p; float a = 0; CHECK(feed(p, reply(40), a) == 1 && fabsf(a - 40) < 0.01f); }
  { RollParser p; float a = 0; CHECK(feed(p, reply(-12.5f), a) == 1 && fabsf(a + 12.5f) < 0.01f); }
  { RollParser p; float a = 0;
    std::vector<uint8_t> v(q, q + 8); v.push_back(0xFF); v.push_back(0x50);
    auto r = reply(33); v.insert(v.end(), r.begin(), r.end());
    CHECK(feed(p, v, a) == 1 && fabsf(a - 33) < 0.01f); }
  { RollParser p; float a = 7; auto r = reply(33); r[4] ^= 1; CHECK(feed(p, r, a) == 0 && a == 7); }
  { RollParser p; float a = 0; auto r = reply(20); r.resize(5); feed(p, r, a);
    CHECK(feed(p, reply(25), a) == 1 && fabsf(a - 25) < 0.01f); }

  // 没收到过数据 / 断线 1 秒以上：不显示旧角度；恢复后直接用新值
  { AngleTracker t; CHECK(t.state(0) == State::NoSignal);
    uint32_t n = run(t, 100, 3000, 40, 40);
    CHECK(t.state(n) == State::Still && t.tenths() == 400);
    CHECK(t.state(n + 1001) == State::NoSignal);
    t.addSample(20, n + 5000);
    CHECK(t.state(n + 5000) == State::Still && t.tenths() == 200); }

  // 移动：方向、停下、停下后的到位提示
  { AngleTracker t; uint32_t n = run(t, 0, 3000, 30, 30);
    n = run(t, n + 100, 5000, 30, 35);
    CHECK(t.state(n) == State::Moving && t.direction() == 1);
    n = run(t, n + 100, 5000, 35, 35);
    CHECK(t.state(n) == State::Still && t.tenths() == 350 && t.justStopped(n, 4000));
    n = run(t, n + 100, 5000, 35, 30);
    CHECK(t.state(n) == State::Moving && t.direction() == -1); }

  // 慢速墙（0.4°/s）也要能识别
  { AngleTracker t; uint32_t n = run(t, 0, 2000, 30, 30); n = run(t, n + 100, 6000, 30, 32.4f);
    CHECK(t.state(n) == State::Moving); }

  // 有人在墙上爬：±0.6° 抖动一小时不应误报“移动”
  { AngleTracker t; srand(1); uint32_t n = 0; int moving = 0;
    for (int i = 0; i < 36000; i++) {
      t.addSample(40 + 0.6f * ((rand() % 2001) / 1000.0f - 1), n);
      moving += t.state(n) == State::Moving; n += 100;
    }
    CHECK(moving == 0);
    CHECK(abs(t.tenths() - 400) <= 3); }

  // 校准：正装、反装、跨 ±180、移动中拒绝、断线拒绝
  { AngleTracker t; uint32_t n = run(t, 0, 2000, 87, 87);
    CHECK(t.calibrate(0, false, n)); n = run(t, n + 100, 3000, 127, 127); CHECK(abs(t.tenths() - 400) <= 1); }
  { AngleTracker t; uint32_t n = run(t, 0, 2000, 87, 87);
    CHECK(t.calibrate(20, true, n)); n = run(t, n + 100, 3000, 67, 67); CHECK(abs(t.tenths() - 400) <= 1); }
  { AngleTracker t; uint32_t n = run(t, 0, 2000, 170, 170);
    CHECK(t.calibrate(0, false, n)); n = run(t, n + 100, 3000, -150, -150); CHECK(abs(t.tenths() - 400) <= 1); }
  { AngleTracker t; uint32_t n = run(t, 0, 4000, 10, 14); CHECK(t.state(n) == State::Moving && !t.calibrate(0, false, n)); }
  { AngleTracker t; uint32_t n = run(t, 0, 2000, 10, 10); CHECK(!t.calibrate(0, false, n + 2000)); }

  // 毫秒计数约 49.7 天回绕一次，不能误判断线
  { AngleTracker t; uint32_t n = 0xFFFFFFFFu - 1500; n = run(t, n, 4000, 45, 45);
    CHECK(t.state(n) == State::Still && t.tenths() == 450); }

  // 所有常用角度的画面都在屏内
  for (int a = -15; a <= 70; a++) {
    AngleTracker t; uint32_t n = run(t, 0, 2000, a, a);
    Count c; sceneStill(c, t, n + 300);
    if (c.out) printf("  angle %d: %d px outside\n", a, c.out);
    CHECK(c.out == 0 && c.lit > 60);
  }
  { Count c; sceneNoSignal(c, 700); CHECK(c.out == 0 && c.lit > 20); }

  { AngleTracker t; run(t, 0, 2000, 40, 40); Count c; sceneSetup(c, t, "88888888", 2000); CHECK(c.out == 0); }

  // 滚字时一旦移动，立刻切回大数字
  { AngleTracker t; Banner b; b.width = 200; Director d; uint32_t n = 0;
    for (; n < 14000; n += 100) t.addSample(40, n);
    Count c1; d.draw(c1, t, b, n - 100);
    for (int i = 0; i < 30; i++, n += 100) t.addSample(40 + i * 0.1f, n);
    Count c2, m; d.draw(c2, t, b, n - 100); sceneMoving(m, t, n - 100);
    CHECK(t.state(n - 100) == State::Moving && !memcmp(c2.px, m.px, sizeof m.px)); }

  printf("%d checks, %d failed\n", total, failed);
  return failed != 0;
}
