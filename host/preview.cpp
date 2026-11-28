// 用真机同一份绘图代码输出原始帧（64*32*3 字节），由 preview.py 拼成图。
#include <stdio.h>
#include <initializer_list>
#include <string.h>

#include "../include/scenes.h"
using namespace wall;

struct Buf : Canvas {
  uint8_t p[H][W][3] = {};
  void set(int x, int y, Color c) override {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    p[y][x][0] = c.r; p[y][x][1] = c.g; p[y][x][2] = c.b;
  }
};
static void emit(const Buf& b) { fwrite(b.p, 1, sizeof b.p, stdout); }

static Banner loadBanner(const char* path) {
  Banner b;
  if (FILE* f = fopen(path, "rb")) {
    b.width = (int)fread(b.col, 2, kBannerMax, f);
    fclose(f);
  }
  return b;
}

// 用法：preview <banner.bin> still|anim
int main(int argc, char** argv) {
  if (argc < 3) return 1;
  const Banner banner = loadBanner(argv[1]);
  if (!strcmp(argv[2], "still")) {
    auto settle = [](float a) { AngleTracker t; for (uint32_t n = 0; n < 2000; n += 100) t.addSample(a, n); return t; };
    for (float a : {0.f, 25.f, 40.f, 60.f, -5.f}) { Buf b; auto t = settle(a); sceneStill(b, t, 3300); emit(b); }
    { AngleTracker t; uint32_t n = 0; for (; n < 4000; n += 100) t.addSample(30 + n / 1000.f, n); Buf b; sceneMoving(b, t, 600); emit(b); }
    { Buf b; auto t = settle(40); sceneBanner(b, t, banner, (64 + 4) * kPxMs); emit(b); }
    { Buf b; sceneNoSignal(b, 700); emit(b); }
    return 0;
  }
  // 动画：40° 静止 → 调到 55° → 到位 → 滚字 → 断线
  AngleTracker t; Director d;
  for (uint32_t n = 0; n < 34000; n += 100) {
    const float s = n / 1000.f;
    const float a = s < 2.5f ? 40 : s < 10 ? 40 + (s - 2.5f) * 2 : 55;
    if (s < 31) t.addSample(a, n);
    Buf b; d.draw(b, t, banner, n); emit(b);
  }
}
