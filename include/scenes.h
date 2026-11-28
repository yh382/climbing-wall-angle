// 64x32 画面。只通过 Canvas::set 画点，真机和电脑预览共用同一份代码。
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "angle_core.h"

namespace wall {

constexpr int W = 64, H = 32;

struct Color { uint8_t r, g, b; };

struct Canvas {
  virtual void set(int x, int y, Color c) = 0;  // 实现方负责越界裁剪
  virtual ~Canvas() {}
};

// 滚动横幅：16 像素高的单色位图，每列一个 uint16（bit0 = 最上面一行）。
// 由手机浏览器把文字画好再传过来，所以中文和表情都能显示，板子上不用装字库。
constexpr int kBannerMax = 512;
struct Banner {
  uint16_t col[kBannerMax] = {};
  int width = 0;
};

inline void fill(Canvas& c, int x, int y, int w, int h, Color k) {
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) c.set(x + i, y + j, k);
}

// 3x5 小字：每个字符 15 bit，从左上开始逐行
inline uint16_t glyph(char ch) {
  static const uint16_t digits[10] = {0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9,
                                      0x79CF, 0x79EF, 0x7292, 0x7BEF, 0x7BCF};
  if (ch >= '0' && ch <= '9') return digits[ch - '0'];
  switch (ch) {
    case 'A': return 0x2BED;
    case 'C': return 0x3923;
    case 'E': return 0x79E7;
    case 'G': return 0x396B;
    case 'I': return 0x7497;
    case 'L': return 0x4927;
    case 'M': return 0x5FED;
    case 'N': return 0x6B6D;
    case 'O': return 0x2B6A;
    case 'S': return 0x388E;
    case 'T': return 0x7492;
    case 'V': return 0x5B6A;
    case '-': return 0x01C0;
    case '.': return 0x0002;
  }
  return 0;
}

inline void text(Canvas& c, int x, int y, const char* s, Color k, int scale = 1) {
  for (; *s; s++, x += 4 * scale) {
    const uint16_t g = glyph(*s);
    for (int i = 0; i < 15; i++)
      if (g >> (14 - i) & 1) fill(c, x + i % 3 * scale, y + i / 3 * scale, scale, scale, k);
  }
}

inline int textWidth(const char* s, int scale = 1) { return (int)strlen(s) * 4 * scale - scale; }

// 12x22 大号数字（七段，3 像素粗）
inline void bigDigit(Canvas& c, int x, int y, int d, Color k) {
  static const uint8_t seg[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  const uint8_t s = seg[d];
  if (s & 0x01) fill(c, x, y, 12, 3, k);
  if (s & 0x02) fill(c, x + 9, y, 3, 12, k);
  if (s & 0x04) fill(c, x + 9, y + 10, 3, 12, k);
  if (s & 0x08) fill(c, x, y + 19, 12, 3, k);
  if (s & 0x10) fill(c, x, y + 10, 3, 12, k);
  if (s & 0x20) fill(c, x, y, 3, 12, k);
  if (s & 0x40) fill(c, x, y + 10, 12, 3, k);
}

// 越陡越红
inline Color angleColor(float a) {
  const float t = a < 10 ? 0 : a > 60 ? 1 : (a - 10) / 50;
  if (t < 0.5f) return {(uint8_t)(510 * t), 230, 60};
  return {255, (uint8_t)(230 - 360 * (t - 0.5f)), (uint8_t)(60 - 80 * (t - 0.5f))};
}

inline void degree(Canvas& c, int x, int y, Color k) {
  fill(c, x, y, 4, 1, k);
  fill(c, x, y + 3, 4, 1, k);
  fill(c, x, y + 1, 1, 2, k);
  fill(c, x + 3, y + 1, 1, 2, k);
}

// 左侧大数字，固定占 x = 0..37，右边留给小动画
inline void bigAngle(Canvas& c, int tenths, Color k) {
  const int mag = tenths < 0 ? -tenths : tenths;
  const int whole = mag / 10;
  if (whole >= 100) {  // 墙不可能到这个角度，按异常画
    text(c, 8, 10, "---", {255, 40, 30}, 2);
    return;
  }
  const bool neg = tenths < 0;
  if (whole >= 10) {
    if (neg) fill(c, 0, 10, 2, 2, k);
    bigDigit(c, 3, 3, whole / 10, k);
    bigDigit(c, 17, 3, whole % 10, k);
  } else {
    if (neg) fill(c, 5, 13, 8, 3, k);
    bigDigit(c, 17, 3, whole, k);
  }
  degree(c, 31, 3, k);
  char d[3] = {'.', (char)('0' + mag % 10), 0};
  fill(c, 30, 23, 2, 2, k);
  text(c, 33, 20, d + 1, k);
}

inline void line(Canvas& c, float x0, float y0, float x1, float y1, Color k) {
  for (int i = 0; i <= 40; i++) {
    const float t = i / 40.0f;
    c.set((int)lroundf(x0 + (x1 - x0) * t), (int)lroundf(y0 + (y1 - y0) * t), k);
  }
}

// 右侧：按真实角度倾斜的小墙 + 一个往上爬的小人
inline void miniWall(Canvas& c, float angle, uint32_t now) {
  const float a = (angle < -15 ? -15 : angle > 70 ? 70 : angle) * (float)M_PI / 180;
  const float len = 26, bx = 62 - (a < 0 ? 6 : 0), by = 29;  // 墙脚；正角度向左悬出
  const float ux = -sinf(a), uy = -cosf(a);
  fill(c, 38, 30, 26, 1, {30, 30, 45});
  line(c, bx, by, bx + ux * len, by + uy * len, {110, 110, 150});
  static const Color holds[4] = {{255, 60, 120}, {40, 200, 255}, {255, 200, 0}, {120, 255, 90}};
  for (int i = 0; i < 4; i++) {
    const float s = 5 + i * 6;
    c.set((int)lroundf(bx + ux * s), (int)lroundf(by + uy * s), holds[i]);
  }
  // 小人挂在墙的内侧（左/下方）
  const float p = 4 + (now % 8000) / 8000.0f * (len - 8);
  const bool step = now / 250 % 2;
  const float nx = -cosf(a), ny = sinf(a);
  const Color body{255, 245, 230};
  auto at = [&](float along, float out) {
    c.set((int)lroundf(bx + ux * (p + along) + nx * out), (int)lroundf(by + uy * (p + along) + ny * out), body);
  };
  at(4, 4); at(4, 5); at(5, 4); at(5, 5);             // 头
  for (int i = -1; i <= 2; i++) { at(i, 3); at(i, 4); }  // 身体
  at(step ? 4 : 2, 2); at(step ? 4 : 2, 1);           // 手
  at(step ? -1 : -3, 2); at(step ? -1 : -3, 1);       // 脚
}

inline void sceneStill(Canvas& c, const AngleTracker& t, uint32_t now) {
  const Color k = angleColor(t.angle());
  bigAngle(c, t.tenths(), k);
  miniWall(c, t.angle(), now);
  if (t.justStopped(now, 2500)) {  // 调到位：彩纸
    uint32_t r = 12345;
    for (int i = 0; i < 26; i++) {
      r = r * 1103515245u + 12345u;
      const int x = r >> 16 & 63;
      const int y = (int)((r >> 8 & 31) + now / 60) % H;
      static const Color cs[4] = {{255, 60, 120}, {40, 200, 255}, {255, 220, 0}, {120, 255, 90}};
      c.set(x, y, cs[i & 3]);
    }
  }
}

inline void sceneMoving(Canvas& c, const AngleTracker& t, uint32_t now) {
  const Color k{255, 170, 0};
  bigAngle(c, t.tenths(), k);
  const int phase = now / 90 % 8;
  for (int n = -1; n < 4; n++) {
    const int y = t.direction() > 0 ? n * 8 + 8 - phase : n * 8 + phase;
    for (int i = 0; i < 7; i++) {  // 变陡向上，变缓向下
      const int yy = t.direction() > 0 ? y + (6 - i) / 2 : y + i / 2;
      if (yy >= 24) continue;
      c.set(44 + i, yy, k);
      c.set(57 - i + 1, yy, k);
    }
  }
  if (now / 400 % 2) text(c, 40, 26, "MOVING", {255, 60, 30});
}

inline void sceneNoSignal(Canvas& c, uint32_t now) {
  const Color k{255, 40, 30};
  text(c, (W - textWidth("---", 3)) / 2, 3, "---", k, 3);
  if (now / 600 % 2) text(c, (W - textWidth("NO SIGNAL")) / 2, 24, "NO SIGNAL", k);
}

// 还没校准过：不显示数字，免得把错的角度当真
inline void sceneUncalibrated(Canvas& c) {
  const Color k{90, 160, 255};
  text(c, (W - textWidth("---", 3)) / 2, 3, "---", k, 3);
  text(c, (W - textWidth("SET ANGLE")) / 2, 24, "SET ANGLE", k);
}

// 设置模式：上面照常显示角度，下面显示本次的 WiFi 密码（8 位数字）
inline void sceneSetup(Canvas& c, const AngleTracker& t, const char* password, uint32_t now) {
  char s[8] = "---";
  const int v = t.tenths(), m = v < 0 ? -v : v;
  const bool ok = t.state(now) != State::NoSignal;
  if (ok) snprintf(s, sizeof s, "%s%d.%d", v < 0 ? "-" : "", m / 10 % 100, m % 10);
  text(c, 1, 2, s, ok ? angleColor(t.angle()) : Color{255, 40, 30}, 2);
  text(c, 51, 2, "SET", {90, 160, 255});
  text(c, 1, 18, password, {90, 160, 255}, 2);
}

constexpr uint32_t kAngleMs = 12000, kPxMs = 40;

// 角度永远在屏幕上：滚字时缩到左上角，墙一动立刻切回大数字。
inline void sceneBanner(Canvas& c, const AngleTracker& t, const Banner& b, uint32_t elapsed) {
  char s[8];
  const int v = t.tenths(), m = v < 0 ? -v : v;
  snprintf(s, sizeof s, "%s%d.%d", v < 0 ? "-" : "", m / 10 % 100, m % 10);
  const Color k = angleColor(t.angle());
  text(c, 1, 1, s, k, 2);
  degree(c, 1 + textWidth(s, 2) + 2, 1, k);
  const int shift = (int)(elapsed / kPxMs) - W;
  for (int x = 0; x < W; x++) {
    const int src = x + shift;
    if (src < 0 || src >= b.width) continue;
    for (int y = 0; y < 16; y++)
      if (b.col[src] >> y & 1) {
        const uint8_t h = (uint8_t)((src * 4) & 255);
        c.set(x, 14 + y, {(uint8_t)(255 - h / 3), (uint8_t)(120 + h / 2), 255});
      }
  }
}

class Director {
 public:
  void draw(Canvas& c, const AngleTracker& t, const Banner& b, uint32_t now) {
    const State s = t.state(now);
    if (s != State::Still) {
      cycle_ = now;  // 停下来以后从大数字重新计时
      if (s == State::Moving) sceneMoving(c, t, now);
      else sceneNoSignal(c, now);
      return;
    }
    const uint32_t bannerMs = b.width ? (uint32_t)(b.width + W) * kPxMs : 0;
    uint32_t e = now - cycle_;
    if (e >= kAngleMs + bannerMs) { cycle_ = now; e = 0; }
    if (e < kAngleMs) sceneStill(c, t, now);
    else sceneBanner(c, t, b, e - kAngleMs);
  }

 private:
  uint32_t cycle_ = 0;
};

}  // namespace wall
