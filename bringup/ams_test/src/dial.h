// bringup/ams_test/src/dial.h
// 调角度时的画面（PLAN.md 第 3 步的样子）：上面是墙的字母，中间大数字，下面一张小示意图——
// 一条竖直的细线当基准，一条代表墙的线从同一个支点按角度倒出去，两线之间一段弧，
// 停下后一个木色小点沿墙线从下爬到顶。黑底，只用暖白、灰、一点木色。纯 C++。
#pragma once
#include <math.h>
#include <stdio.h>
#include <string>
#include "draw.h"
#include "text.h"

namespace dial {

struct View {
  char label = 'S';
  bool valid = true;
  float angle = 0;     // 度，正 = 往外倒（仰角墙）
  int whole = 0;       // 显示的整数（带回差，见 Whole）
  float climber = -1;  // −1 不画；0–1 小点在墙线上的位置（0 底，1 顶）
};

// 整数角度带回差：和当前显示值差超过 0.6° 才变，避免在 39.5 附近来回跳。
// dir：墙在调时的方向（+1 往大调，−1 往小调，0 停着）。在调的时候“到了才跳”：往大调时到 30.0 才显示 30、往小调时降到 30.0 才显示 30，
// 盯着屏看到 30 就松手，墙就在 30°（四舍五入的话 29.5 就显示 30，松手时差了半度）。往回晃不超过 0.6° 不往回跳。
struct Whole {
  bool has = false;
  int v = 0;
  int update(float a, int dir = 0) {
    if (!has) { v = (int)lroundf(a); has = true; return v; }
    if (dir > 0) {
      int f = (int)floorf(a + 0.001f);
      if (f > v) v = f;
      else if (a < v - 0.6f) v = (int)lroundf(a);
    } else if (dir < 0) {
      int c = (int)ceilf(a - 0.001f);
      if (c < v) v = c;
      else if (a > v + 0.6f) v = (int)lroundf(a);
    } else if (fabsf(a - v) > 0.6f) v = (int)lroundf(a);
    return v;
  }
};

static const uint8_t IDX_NUM = 199;      // 数字：暖白
static const uint8_t IDX_LABEL = 130;    // 字母：灰
static const uint8_t IDX_WALL = 185;     // 墙线
static const uint8_t IDX_PLUMB = 70;     // 竖直基准线
static const uint8_t IDX_ARC = 95;       // 两线之间的弧
static const uint8_t IDX_DOT = 255;      // 小点：木色

// 画一串字，水平居中于 cx，基线 y
inline void drawText(uint8_t* buf, int N, const text::Font& f, const std::string& s, int cx, int y, uint8_t idx) {
  text::Line ln;
  ln.cps = text::decodeUtf8(s);
  ln.width = text::widthOf(f, ln.cps, 0, ln.cps.size());
  ln.y = y;
  draw::Buf b{buf, N};
  text::drawLine(f, ln, cx, [&](int x, int yy, int v) { draw::put(b, x, yy, idx, v / 15.0f); });
}

// buf：N×N 亮度索引图，调用前清零。digits：大数字字库；small：字母用的字库。
inline void render(uint8_t* buf, int N, const View& v, const text::Font& digits, const text::Font& small) {
  draw::Buf b{buf, N};
  const float k = N / 480.0f;
  const int cx = N / 2;

  // 字母
  std::string lab(1, v.label);
  drawText(buf, N, small, lab, cx, (int)(118 * k), IDX_LABEL);

  // 大数字（限 −30 到 90，之外或无效画短横）
  bool show = v.valid && v.angle >= -30.5f && v.angle <= 90.5f;
  if (show) {
    char s[16];
    if (v.whole < 0) snprintf(s, sizeof s, "-%d", -v.whole);
    else snprintf(s, sizeof s, "%d", v.whole);
    drawText(buf, N, digits, s, cx, (int)(262 * k), IDX_NUM);
  } else {
    draw::capsule(b, cx - 34 * k, 212 * k, cx + 34 * k, 212 * k, 3 * k, IDX_NUM);
  }

  // 示意图：支点在下方
  const float px = cx, py = 418 * k, Lw = 128 * k, Lp = 112 * k;
  draw::capsule(b, px, py, px, py - Lp, 1.2f * k, IDX_PLUMB);                  // 竖直基准
  if (show) {
    float a = v.angle * 3.14159265f / 180;
    float ex = px + Lw * sinf(a), ey = py - Lw * cosf(a);
    if (fabsf(v.angle) > 0.5f) draw::arc(b, px, py, 58 * k, 0, a, 1.0f * k, IDX_ARC);  // 两线之间
    draw::capsule(b, px, py, ex, ey, 2.0f * k, IDX_WALL);                       // 墙
    draw::capsule(b, px, py, px, py, 3.5f * k, IDX_WALL);                        // 支点
    if (v.climber >= 0) {
      float t = v.climber > 1 ? 1 : v.climber;
      draw::capsule(b, px + (ex - px) * t, py + (ey - py) * t, px + (ex - px) * t, py + (ey - py) * t, 6.5f * k, IDX_DOT);
    }
  }
}

}  // namespace dial
