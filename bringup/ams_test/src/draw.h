// bringup/ams_test/src/draw.h
// 抗锯齿基本图形，画进 8 位“亮度索引”图（0–199 黑→暖白，200–255 黑→木色）。纯 C++。
// 同一个像素取较亮的值（不叠加）。
#pragma once
#include <math.h>
#include <stdint.h>

namespace draw {

struct Buf {
  uint8_t* px;
  int N;
};

inline float lum(uint8_t v) { return v >= 200 ? (v - 200) / 55.0f : v / 199.0f; }

// 覆盖度 cov（0–1）乘到颜色上：暖白段 idx×cov，木色段 200 + (idx−200)×cov。同一像素保留较亮的。
inline void put(Buf b, int x, int y, uint8_t idx, float cov) {
  if (x < 0 || y < 0 || x >= b.N || y >= b.N || cov <= 0) return;
  if (cov > 1) cov = 1;
  uint8_t v = idx >= 200 ? (uint8_t)(200 + (idx - 200) * cov + 0.5f) : (uint8_t)(idx * cov + 0.5f);
  uint8_t& p = b.px[y * b.N + x];
  if (lum(v) > lum(p)) p = v;
}

// 圆头线段（点到线段的距离），半径 r。长度 0 就是圆点。
inline void capsule(Buf b, float ax, float ay, float bx, float by, float r, uint8_t idx) {
  float minx = fminf(ax, bx) - r - 1, maxx = fmaxf(ax, bx) + r + 1;
  float miny = fminf(ay, by) - r - 1, maxy = fmaxf(ay, by) + r + 1;
  float dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
  for (int y = (int)floorf(miny); y <= (int)ceilf(maxy); ++y)
    for (int x = (int)floorf(minx); x <= (int)ceilf(maxx); ++x) {
      float px = x - ax, py = y - ay;
      float t = len2 > 0 ? (px * dx + py * dy) / len2 : 0;
      if (t < 0) t = 0;
      if (t > 1) t = 1;
      float ex = px - t * dx, ey = py - t * dy;
      float d = sqrtf(ex * ex + ey * ey);
      put(b, x, y, idx, r + 0.5f - d);
    }
}

// 实心三角形，边缘抗锯齿
inline void triangle(Buf b, float x0, float y0, float x1, float y1, float x2, float y2, uint8_t idx) {
  // 统一成逆时针
  float area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
  if (area < 0) { float tx = x1, ty = y1; x1 = x2; y1 = y2; x2 = tx; y2 = ty; }
  float xs[3] = {x0, x1, x2}, ys[3] = {y0, y1, y2};
  float minx = fminf(x0, fminf(x1, x2)) - 1, maxx = fmaxf(x0, fmaxf(x1, x2)) + 1;
  float miny = fminf(y0, fminf(y1, y2)) - 1, maxy = fmaxf(y0, fmaxf(y1, y2)) + 1;
  for (int y = (int)floorf(miny); y <= (int)ceilf(maxy); ++y)
    for (int x = (int)floorf(minx); x <= (int)ceilf(maxx); ++x) {
      float dmin = 1e9f;
      for (int k = 0; k < 3; ++k) {
        float ax = xs[k], ay = ys[k], bx = xs[(k + 1) % 3], by = ys[(k + 1) % 3];
        float ex = bx - ax, ey = by - ay, l = sqrtf(ex * ex + ey * ey);
        if (l <= 0) continue;
        float d = ((x - ax) * ey - (y - ay) * ex) / l;  // 在边的内侧为负
        d = -d;
        if (d < dmin) dmin = d;
      }
      put(b, x, y, idx, dmin + 0.5f);
    }
}

// 圆弧：圆心 (cx,cy)、半径 R，从角度 a0 到 a1（弧度，0 = 正上方，顺时针为正），线半径 r
inline void arc(Buf b, float cx, float cy, float R, float a0, float a1, float r, uint8_t idx) {
  if (a1 < a0) { float t = a0; a0 = a1; a1 = t; }
  int n = (int)((a1 - a0) * R / 3) + 2;
  float px = cx + R * sinf(a0), py = cy - R * cosf(a0);
  for (int i = 1; i <= n; ++i) {
    float a = a0 + (a1 - a0) * i / n;
    float qx = cx + R * sinf(a), qy = cy - R * cosf(a);
    capsule(b, px, py, qx, qy, r, idx);
    px = qx; py = qy;
  }
}

}  // namespace draw
