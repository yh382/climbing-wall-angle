// bringup/ams_test/src/angle_style.h
// 角度画面的四种 Tensio 风格（仪器 / logo 长条 / 纸印 / 洞石），单墙一行版和 K、T 两行版。
// 纯 C++，板子和电脑共用：电脑上 design/tensio.cpp 用它出效果图，板子上 main.cpp 用它画到 RGB565 帧缓冲。
// 画布 Cv 只要两个方法：blend(x, y, Col, 不透明度 0–1) 和 set(x, y, Col)（背景用），尺寸 480×480。
#pragma once
#include <math.h>
#include <stdint.h>

#include <algorithm>
#include <string>
#include <vector>

#include "text.h"

namespace ast {

static const int N = 480;
static const float PI_F = 3.14159265f;
struct Col { float r, g, b; };
static const Col BLACK{0, 0, 0}, WARM{241, 239, 232}, PAPER{241, 236, 219}, INK{26, 24, 22}, AMBER{238, 162, 90},
    STONE{222, 210, 190};
inline Col gray(float v) { return {WARM.r * v, WARM.g * v, WARM.b * v}; }
inline Col mix(Col a, Col b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
inline float cov(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

enum Style : uint8_t { Instrument = 0, Bar, Paper, Stone, STYLE_COUNT };
inline const char* styleName(int s) {
  static const char* n[] = {"仪器", "logo 长条", "纸印", "洞石"};
  return s >= 0 && s < STYLE_COUNT ? n[s] : "?";
}
inline bool lightBg(int s) { return s == Paper || s == Stone; }

// d150：150 号数字（也借它的 °）；d170 / d96：大、中数字；t42 / t34：字母 K、T；l24：小标注（英文）
struct Fonts { const text::Font *d150, *d170, *d96, *t42, *t34, *l24, *big = nullptr; };   // big：K、T 两行用的大粗数字（字库包第 7 套，没有就是空）

// ---------- 噪声 ----------
inline uint32_t hsh(int x, int y, uint32_t s = 0) {
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + s * 2246822519u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}
inline float h01(int x, int y, uint32_t s = 0) { return (hsh(x, y, s) & 0xffffff) / 16777216.f; }
inline float vnoise(float x, float y, uint32_t s) {
  int xi = (int)floorf(x), yi = (int)floorf(y);
  float fx = x - xi, fy = y - yi;
  fx = fx * fx * (3 - 2 * fx);
  fy = fy * fy * (3 - 2 * fy);
  float a = h01(xi, yi, s), b = h01(xi + 1, yi, s), c = h01(xi, yi + 1, s), d = h01(xi + 1, yi + 1, s);
  return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}
// 印章颗粒：油墨里随机露出的小白点，返回 0–1 的“没印上”程度
inline float speckle(float x, float y) {
  float dens = 0.04f + 0.10f * vnoise(x / 23, y / 23, 7);
  float v = h01((int)x, (int)y, 3) < dens ? 0.85f : 0;
  if (h01((int)(x / 2), (int)(y / 2), 5) < dens * 0.35f) v = fmaxf(v, 0.6f);
  return v;
}

// ---------- 基本图形（抗锯齿） ----------
template <class Cv>
void capsule(Cv& cv, float ax, float ay, float bx, float by, float r, Col col, float alpha = 1) {
  float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
  for (int y = (int)floorf(fminf(ay, by) - r - 1); y <= (int)ceilf(fmaxf(ay, by) + r + 1); ++y)
    for (int x = (int)floorf(fminf(ax, bx) - r - 1); x <= (int)ceilf(fmaxf(ax, bx) + r + 1); ++x) {
      float px = x - ax, py = y - ay, t = l2 > 0 ? (px * dx + py * dy) / l2 : 0;
      t = t < 0 ? 0 : t > 1 ? 1 : t;
      float ex = px - t * dx, ey = py - t * dy;
      cv.blend(x, y, col, alpha * cov(r + 0.5f - sqrtf(ex * ex + ey * ey)));
    }
}
template <class Cv>
void disc(Cv& cv, float x, float y, float r, Col col, float a = 1) { capsule(cv, x, y, x, y, r, col, a); }

// 圆弧：角度 0 = 正上方，顺时针为正（度），圆头。只扫圆环上的像素（板子上要快）
template <class Cv>
void arc(Cv& cv, float cx, float cy, float R, float d0, float d1, float r, Col col, float a = 1) {
  if (d1 < d0) std::swap(d0, d1);
  float a0 = d0 * PI_F / 180, a1 = d1 * PI_F / 180;
  float e0x = cx + R * sinf(a0), e0y = cy - R * cosf(a0), e1x = cx + R * sinf(a1), e1y = cy - R * cosf(a1);
  float ro = R + r + 2, ri = R - r - 2, pad = r + 2;
  // 只扫这段弧的包围盒：两个端点 + 中间经过的上下左右四个极点
  float bx0 = fminf(e0x, e1x), bx1 = fmaxf(e0x, e1x), by0 = fminf(e0y, e1y), by1 = fmaxf(e0y, e1y);
  for (int k = -4; k <= 8; ++k) {
    float c = k * PI_F / 2;
    if (c < a0 || c > a1) continue;
    float qx = cx + R * sinf(c), qy = cy - R * cosf(c);
    bx0 = fminf(bx0, qx); bx1 = fmaxf(bx1, qx); by0 = fminf(by0, qy); by1 = fmaxf(by1, qy);
  }
  const int X0 = (int)floorf(bx0 - pad), X1 = (int)ceilf(bx1 + pad);
  auto px = [&](int x, int y) {
    float dx = x - cx, dy = y - cy, d = sqrtf(dx * dx + dy * dy);
    if (fabsf(d - R) > r + 1) return;
    float ang = atan2f(dx, -dy);
    while (ang < a0) ang += 2 * PI_F;
    while (ang >= a0 + 2 * PI_F) ang -= 2 * PI_F;
    float c;
    if (ang <= a1) c = r + 0.5f - fabsf(d - R);
    else c = r + 0.5f - fminf(hypotf(x - e0x, y - e0y), hypotf(x - e1x, y - e1y));
    cv.blend(x, y, col, a * cov(c));
  };
  for (int y = (int)floorf(fmaxf(cy - ro, by0 - pad)); y <= (int)ceilf(fminf(cy + ro, by1 + pad)); ++y) {
    float dy = y - cy, o2 = ro * ro - dy * dy;
    if (o2 < 0) continue;
    float xo = sqrtf(o2), i2 = ri * ri - dy * dy, xi = i2 > 0 ? sqrtf(i2) : 0;
    auto span = [&](int a, int b) { for (int x = std::max(a, X0); x <= std::min(b, X1); ++x) px(x, y); };
    if (xi < 2) {
      span((int)floorf(cx - xo), (int)ceilf(cx + xo));
    } else {
      span((int)floorf(cx - xo), (int)ceilf(cx - xi));
      span((int)floorf(cx + xi), (int)ceilf(cx + xo));
    }
  }
}

// 圆角长条（logo 的基本形），angDeg = 长边偏离竖直的角度，顺时针为正；stamp = 印章颗粒（跟着长条一起转）
template <class Cv>
void bar(Cv& cv, float cx, float cy, float len, float wid, float rad, float angDeg, Col col, float a = 1, bool stamp = true,
         Col paper = BLACK) {
  float t = angDeg * PI_F / 180, ux = sinf(t), uy = -cosf(t), vx = cosf(t), vy = sinf(t);
  float hx = len / 2 - rad, hy = wid / 2 - rad, lu = len / 2 + 1, lv = wid / 2 + 1;
  float ey = fabsf(uy) * len / 2 + fabsf(vy) * wid / 2 + 2;
  for (int y = (int)floorf(cy - ey); y <= (int)ceilf(cy + ey); ++y) {
    float py = y + 0.5f - cy;
    // 这一行里长条占的 x 范围：|u| ≤ lu 且 |v| ≤ lv，u、v 都是 x 的一次函数
    float lo = -1e9f, hi = 1e9f;
    auto clip = [&](float c, float k, float m) {
      if (fabsf(c) < 1e-6f) { if (fabsf(k) > m) { lo = 1; hi = 0; } return; }
      float p0 = (-m - k) / c, p1 = (m - k) / c;
      lo = fmaxf(lo, fminf(p0, p1)); hi = fminf(hi, fmaxf(p0, p1));
    };
    clip(ux, py * uy, lu);
    clip(vx, py * vy, lv);
    if (lo > hi) continue;
    for (int x = (int)floorf(cx + lo - 0.5f); x <= (int)ceilf(cx + hi - 0.5f); ++x) {
      float px = x + 0.5f - cx;
      float su = px * ux + py * uy, sv = px * vx + py * vy;
      float u = fabsf(su) - hx, v = fabsf(sv) - hy;
      float d = (u > 0 || v > 0) ? hypotf(fmaxf(u, 0), fmaxf(v, 0)) - rad : fmaxf(u, v) - rad;
      float c = cov(0.5f - d);
      if (c <= 0) continue;
      if (stamp && d > -1.5f) c *= 0.75f + 0.25f * h01((int)(su + 4096), (int)(sv + 4096), 9);   // 印章的边有一点毛
      cv.blend(x, y, col, a * c);
      if (stamp) {
        float s = speckle(su + 4096, sv + 4096);
        if (s > 0) cv.blend(x, y, paper, a * c * s);
      }
    }
  }
}

// logo：照用户发的原图量的五根长条（1109×1109 图上的中心、长、宽），整体缩放到 size 宽
struct LogoBar { float x, y, len, wid; };
static const LogoBar LOGO[] = {{208, 385, 312, 143}, {330, 530, 636, 145}, {650, 405, 325, 140}, {780, 545, 650, 145}, {895, 700, 285, 140}};
static const float LOGO_ANG = 34;
template <class Cv>
void logo(Cv& cv, float cx, float cy, float size, Col col, float a = 1, Col paper = BLACK, bool stamp = true) {
  float s = size / 1000.f;
  for (auto& b : LOGO) bar(cv, cx + (b.x - 545) * s, cy + (b.y - 535) * s, b.len * s, b.wid * s, 16 * s, LOGO_ANG, col, a, stamp, paper);
  float t = LOGO_ANG * PI_F / 180, ux = sinf(t), uy = -cosf(t), vx = cosf(t), vy = sinf(t);
  struct J { int a, end, side, b; } js[] = {{0, 1, 1, 1}, {1, 1, 1, 2}, {4, -1, -1, 3}};
  for (auto& j : js) {   // 三个小结：A 条的角和旁边 B 条之间的缝
    const LogoBar &A = LOGO[j.a], &B = LOGO[j.b];
    float px = A.x + j.end * (A.len / 2 - 10) * ux + j.side * (A.wid / 2 - 4) * vx;
    float py = A.y + j.end * (A.len / 2 - 10) * uy + j.side * (A.wid / 2 - 4) * vy;
    float sv = (px - B.x) * vx + (py - B.y) * vy, gap = fabsf(sv) - B.wid / 2, sg = sv > 0 ? 1.f : -1.f;
    float jx = px - sg * (gap / 2) * vx, jy = py - sg * (gap / 2) * vy;
    disc(cv, cx + (jx - 545) * s, cy + (jy - 535) * s, (gap / 2 + 1.5f) * s, col, a);
  }
}

// ---------- 文字：字距、等宽数字、印字、刻字 ----------
inline bool isDigit(uint32_t c) { return c >= '0' && c <= '9'; }
inline int digitCell(const text::Font& f) {
  int m = 0;
  for (char d = '0'; d <= '9'; ++d) m = std::max(m, f.advance((uint32_t)d));
  return m;
}
// 一行字居中于 cx：track = 额外字距；tab = 数字等宽；° 不算宽度（挂在数字右边，数字视觉上居中）
template <typename Put>
void run(const text::Font& f, const Fonts& F, const std::string& s, float cx, int base, int track, bool tab, Put put) {
  auto cps = text::decodeUtf8(s);
  int cell = digitCell(f), w = 0;
  auto adv = [&](uint32_t c) { return tab && isDigit(c) ? cell : f.advance(c); };
  for (size_t i = 0; i < cps.size(); ++i) {
    if (cps[i] == 0xB0) continue;
    w += adv(cps[i]) + (i + 1 < cps.size() ? track : 0);
  }
  float x = cx - w / 2.f;
  for (uint32_t c : cps) {
    text::Glyph g;
    int a = adv(c);
    bool ok = f.find(c, g);
    if (!ok && c == 0xB0 && F.d150) ok = F.d150->find(c, g);   // 170 号收不进 °（偏移超出 int8），借 150 号的
    if (ok) {
      int off = tab && isDigit(c) ? (cell - g.adv) / 2 : 0;
      int gx = (int)lroundf(x) + off + g.ox, gy = base + g.oy;
      text::forEachPixel(g, [&](int i, int j, int v) { put(gx + i, gy + j, v); });
    }
    x += a + track;
  }
}
template <class Cv>
void label(Cv& cv, const text::Font& f, const Fonts& F, const std::string& s, float cx, int base, Col col, float a = 1,
           int track = 0, bool tab = false) {
  run(f, F, s, cx, base, track, tab, [&](int x, int y, int v) { cv.blend(x, y, col, a * v / 15.f); });
}
template <class Cv>
void inked(Cv& cv, const text::Font& f, const Fonts& F, const std::string& s, float cx, int base, Col ink, Col paper,
           int track = 0, bool tab = true) {
  run(f, F, s, cx, base, track, tab, [&](int x, int y, int v) {
    float c = v / 15.f;
    cv.blend(x, y, ink, c);
    float sp = speckle(x, y);
    if (sp > 0) cv.blend(x, y, paper, c * sp * 0.8f);
  });
}
// 刻进石头的字：下边一像素亮（槽的下壁受光），本体暗
template <class Cv>
void engraved(Cv& cv, const text::Font& f, const Fonts& F, const std::string& s, float cx, int base, Col dark, Col hi,
              int track = 0, bool tab = true) {
  run(f, F, s, cx, base + 1, track, tab, [&](int x, int y, int v) { cv.blend(x, y, hi, 0.7f * v / 15.f); });
  run(f, F, s, cx, base, track, tab, [&](int x, int y, int v) { cv.blend(x, y, dark, v / 15.f); });
}

// ---------- 背景（亮底两种；板子上开机算一次存起来） ----------
template <class Cv>
void paperBg(Cv& cv) {
  for (int y = 0; y < N; ++y)
    for (int x = 0; x < N; ++x) {
      float n = vnoise(x / 60.f, y / 60.f, 11) * 0.03f + (h01(x, y, 12) - 0.5f) * 0.025f, k = 0.985f + n;
      cv.set(x, y, {PAPER.r * k, PAPER.g * k, PAPER.b * k});
    }
  uint32_t h = 99;
  for (int k = 0; k < 70; ++k) {   // 纸上的灰点
    h = h * 1103515245 + 12345; float x = (h >> 8) % N;
    h = h * 1103515245 + 12345; float y = (h >> 8) % N;
    h = h * 1103515245 + 12345; disc(cv, x, y, 0.4f + (h >> 20) % 10 / 10.f, INK, 0.35f);
  }
}
template <class Cv>
void travertineBg(Cv& cv) {
  for (int y = 0; y < N; ++y)
    for (int x = 0; x < N; ++x) {
      float n1 = vnoise(x / 110.f, y / 10.f, 21), n2 = vnoise(x / 40.f, y / 4.f, 22), n3 = h01(x, y, 23) - 0.5f;
      float k = 0.90f + 0.09f * n1 + 0.04f * n2 + 0.025f * n3;
      cv.set(x, y, {STONE.r * k, STONE.g * k, STONE.b * k});
    }
  uint32_t h = 7;
  const Col pit{150, 132, 110};
  for (int k = 0; k < 900; ++k) {   // 横向小孔，成带出现
    h = h * 1103515245 + 12345; float x = (h >> 8) % N;
    h = h * 1103515245 + 12345; float y = (h >> 8) % N;
    if (vnoise(x / 140.f, y / 14.f, 24) < 0.62f) continue;
    h = h * 1103515245 + 12345; float l = 1 + (h >> 16) % 9 * ((h >> 12) % 4 == 0 ? 2.5f : 1);
    h = h * 1103515245 + 12345; float r = 0.5f + (h >> 16) % 8 / 10.f;
    capsule(cv, x, y, x + l, y + ((int)((h >> 8) % 3) - 1) * 0.6f, r, pit, 0.25f + 0.3f * h01((int)x, (int)y, 25));
    capsule(cv, x, y + r + 0.8f, x + l, y + r + 0.8f, 0.5f, Col{255, 250, 240}, 0.15f);
  }
}
template <class Cv>
void background(Cv& cv, int style) {
  if (style == Paper) paperBg(cv);
  else if (style == Stone) travertineBg(cv);
}

// ---------- 页面 ----------
static const float CX = 239.5f, CY = 239.5f, R = 206;
template <class Cv>
void ticks(Cv& cv, Col major, Col minor) {
  for (int d = -30; d <= 90; d += 5) {
    bool big = d % 30 == 0;
    float t = d * PI_F / 180, r0 = big ? R - 14 : R - 7;
    capsule(cv, CX + r0 * sinf(t), CY - r0 * cosf(t), CX + R * sinf(t), CY - R * cosf(t), big ? 1.2f : 0.7f, big ? major : minor);
  }
}
template <class Cv>
void engravedTicks(Cv& cv, Col dark, Col hi) {   // 刻出来的刻度
  for (int d = -30; d <= 90; d += 5) {
    bool big = d % 30 == 0;
    float t = d * PI_F / 180, r0 = big ? R - 14 : R - 7;
    capsule(cv, CX + 1 + r0 * sinf(t), CY + 1 - r0 * cosf(t), CX + 1 + R * sinf(t), CY + 1 - R * cosf(t), big ? 1.1f : 0.7f, hi, 0.6f);
    capsule(cv, CX + r0 * sinf(t), CY - r0 * cosf(t), CX + R * sinf(t), CY - R * cosf(t), big ? 1.1f : 0.7f, dark, big ? 0.9f : 0.5f);
  }
}
template <class Cv>
void pointer(Cv& cv, float r, float ang, Col col, float w) {   // 从 0° 到当前角度的弧 + 端点
  float t = ang * PI_F / 180;
  if (fabsf(ang) > 0.5f) arc(cv, CX, CY, r, 0, ang, w, col, 0.95f);
  disc(cv, CX + r * sinf(t), CY - r * cosf(t), w + 3.5f, col);
}
template <class Cv>
void stoneBar(Cv& cv, float y0) {   // 洞石铭牌上浮着的那根石条（带一点阴影）
  for (int y = 0; y < 10; ++y) capsule(cv, 198, y0 + y + 5, 286, y0 + y + 5, 0.5f, BLACK, 0.06f);
  for (int y = 0; y < 10; ++y) capsule(cv, 196, y0 + y, 284, y0 + y, 0.5f, mix(STONE, Col{255, 255, 255}, 0.08f), 1);
}
static const Col STONE_DARK{96, 84, 70}, STONE_HI{250, 244, 232};
inline std::string deg(int v) { return std::to_string(v) + "\xC2\xB0"; }

static const float BAR_PX = 240, BAR_PY = 420;   // logo 长条风格：长条的支点
// 每次调整开头画一次的部分（刻度、logo、小标注……），和每帧要画的部分（数字、指针、长条）分开：
// 板子上先把背景 + 静态部分画进一张底图，之后每帧只拷底图再画动态部分。
template <class Cv>
void singleStatic(Cv& cv, int style, const Fonts& F, const char* name) {
  switch (style) {
    case Instrument:
      ticks(cv, gray(0.6f), gray(0.28f));
      capsule(cv, 222, 128, 258, 128, 1.0f, gray(0.55f));
      label(cv, *F.l24, F, name, 240, 164, gray(0.6f), 1, 6);
      logo(cv, 240, 392, 44, gray(0.5f), 1, BLACK, false);
      break;
    case Bar: {   // 上面大数字，下面中间一根短长条：转到 ±60° 也还在圆里
      for (int k = 0; k < 6; ++k) capsule(cv, BAR_PX, BAR_PY - 12 - k * 26, BAR_PX, BAR_PY - 22 - k * 26, 0.9f, gray(0.3f));
      label(cv, *F.l24, F, name, 240, 96, gray(0.6f), 1, 6);
      break;
    }
    case Paper:
      ticks(cv, mix(PAPER, INK, 0.75f), mix(PAPER, INK, 0.35f));
      label(cv, *F.l24, F, name, 240, 164, INK, 0.7f, 6);
      logo(cv, 240, 392, 44, INK, 0.9f, PAPER, false);
      break;
    case Stone:
      stoneBar(cv, 118);
      engraved(cv, *F.l24, F, name, 240, 172, STONE_DARK, STONE_HI, 6, false);
      engravedTicks(cv, STONE_DARK, STONE_HI);
      break;
  }
}
// 单墙：ang 画指针（连续），whole 是显示的整数（带回差，不会在两个数之间跳）
template <class Cv>
void singleDynamic(Cv& cv, int style, float ang, int whole, const Fonts& F) {
  const text::Font& big = F.d170 ? *F.d170 : *F.d150;
  float t = ang * PI_F / 180;
  switch (style) {
    case Instrument:
      pointer(cv, R + 10, ang, AMBER, 2.2f);
      label(cv, big, F, deg(whole), 240, 318, gray(0.97f), 1, 0, true);
      break;
    case Bar: {
      float L = 150, W = 46, gy = BAR_PY + (W / 2) * sinf(fabsf(t)) + 3;
      capsule(cv, BAR_PX - 95, gy, BAR_PX + 95, gy, 0.9f, gray(0.3f));
      bar(cv, BAR_PX + (L / 2) * sinf(t), BAR_PY - (L / 2) * cosf(t), L, W, 7, ang, PAPER, 0.95f, true, BLACK);
      if (fabsf(ang) > 0.5f) arc(cv, BAR_PX, BAR_PY, 72, 0, ang, 1.4f, AMBER, 0.9f);
      label(cv, big, F, deg(whole), 240, 258, gray(0.97f), 1, 0, true);
      break;
    }
    case Paper:
      bar(cv, CX + (R - 34) * sinf(t), CY - (R - 34) * cosf(t), 46, 16, 4, ang, INK, 1, true, PAPER);
      inked(cv, big, F, deg(whole), 240, 318, INK, PAPER);
      break;
    case Stone:
      engraved(cv, big, F, deg(whole), 240, 326, STONE_DARK, STONE_HI);
      pointer(cv, R + 12, ang, AMBER, 1.6f);
      break;
  }
}
template <class Cv>
void single(Cv& cv, int style, float ang, int whole, const Fonts& F, const char* name) {
  singleStatic(cv, style, F, name);
  singleDynamic(cv, style, ang, whole, F);
}

// K、T 一起动：上行 K（灯箱橙），下行 T（本风格主色）
static const float KX = 162, NX = 272, ROW1 = 230, ROW2 = 368;
template <class Cv>
void dualStatic(Cv& cv, int style, const Fonts& F) {
  const float midY = (ROW1 + ROW2) / 2;
  switch (style) {
    case Instrument:
      ticks(cv, gray(0.6f), gray(0.28f));
      label(cv, *F.t42, F, "K", KX, ROW1 - 22, AMBER);
      capsule(cv, 222, midY - 34, 258, midY - 34, 1.0f, gray(0.5f));
      label(cv, *F.t42, F, "T", KX, ROW2 - 22, gray(0.9f));
      break;
    case Bar:
      label(cv, *F.t34, F, "K", 142, 104, AMBER);
      label(cv, *F.t34, F, "T", 338, 104, gray(0.9f));
      capsule(cv, 96, 412, 384, 412, 0.9f, gray(0.3f));
      break;
    case Paper:
      ticks(cv, mix(PAPER, INK, 0.75f), mix(PAPER, INK, 0.35f));
      inked(cv, *F.t42, F, "K", KX, ROW1 - 22, AMBER, PAPER, 0, false);
      capsule(cv, 222, midY - 34, 258, midY - 34, 1.0f, INK, 0.6f);
      inked(cv, *F.t42, F, "T", KX, ROW2 - 22, INK, PAPER, 0, false);
      break;
    case Stone:
      engravedTicks(cv, STONE_DARK, STONE_HI);
      stoneBar(cv, midY - 38);
      label(cv, *F.t42, F, "K", KX, ROW1 - 22, AMBER);
      engraved(cv, *F.t42, F, "T", KX, ROW2 - 22, STONE_DARK, STONE_HI, 0, false);
      break;
  }
}
// kOk / tOk：这面墙有没有信号。没信号：数字写“--”，不画它的指针
template <class Cv>
void dualDynamic(Cv& cv, int style, float ka, int kw, float ta, int tw, const Fonts& F, bool kOk = true, bool tOk = true) {
  std::string ks = kOk ? deg(kw) : "--", ts = tOk ? deg(tw) : "--";
  switch (style) {
    case Instrument:
      if (kOk) pointer(cv, R + 10, ka, AMBER, 2.2f);
      if (tOk) pointer(cv, R - 26, ta, gray(0.9f), 1.6f);
      label(cv, *F.d96, F, ks, NX, ROW1, gray(0.97f), 1, 0, true);
      label(cv, *F.d96, F, ts, NX, ROW2, gray(0.97f), 1, 0, true);
      break;
    case Bar: {
      float gy = 412, L = 120, W = 40;   // 短一点、往里收：转到 ±60° 也不出圆
      struct { float px, a; Col c; bool ok; } b[] = {{160, ka, AMBER, kOk}, {320, ta, gray(0.9f), tOk}};
      for (auto& k : b) {
        if (!k.ok) continue;
        float t = k.a * PI_F / 180, py = gy - (W / 2) * sinf(fabsf(t)) - 3;
        for (int j = 0; j < 5; ++j) capsule(cv, k.px, py - 10 - j * 26, k.px, py - 20 - j * 26, 0.9f, gray(0.28f));
        bar(cv, k.px + (L / 2) * sinf(t), py - (L / 2) * cosf(t), L, W, 7, k.a, PAPER, 0.95f, true, BLACK);
        if (fabsf(k.a) > 0.5f) arc(cv, k.px, py, 56, 0, k.a, 1.3f, k.c, 0.9f);
      }
      label(cv, *F.d96, F, ks, 142, 196, gray(0.97f), 1, 0, true);
      label(cv, *F.d96, F, ts, 338, 196, gray(0.97f), 1, 0, true);
      break;
    }
    case Paper: {
      float tk = ka * PI_F / 180, tt = ta * PI_F / 180;
      if (kOk) bar(cv, CX + (R - 30) * sinf(tk), CY - (R - 30) * cosf(tk), 40, 14, 4, ka, AMBER, 1, true, PAPER);
      if (tOk) bar(cv, CX + (R - 30) * sinf(tt), CY - (R - 30) * cosf(tt), 40, 14, 4, ta, INK, 1, true, PAPER);
      inked(cv, *F.d96, F, ks, NX, ROW1, INK, PAPER);
      inked(cv, *F.d96, F, ts, NX, ROW2, INK, PAPER);
      break;
    }
    case Stone: {
      if (kOk) pointer(cv, R + 12, ka, AMBER, 1.6f);
      float t = ta * PI_F / 180, x = CX + (R - 26) * sinf(t), y = CY - (R - 26) * cosf(t);
      if (tOk) {
        disc(cv, x, y + 1, 5.5f, STONE_HI, 0.7f);
        disc(cv, x, y, 5.5f, STONE_DARK);
      }
      engraved(cv, *F.d96, F, ks, NX, ROW1, STONE_DARK, STONE_HI);
      engraved(cv, *F.d96, F, ts, NX, ROW2, STONE_DARK, STONE_HI);
      break;
    }
  }
}
// ---------- K、T 两行·大字（2026-12-01 用户要的：越简单越好、看得清最重要） ----------
// 上行：向左的短尖三角 + K 板角度；下行：向右的短尖三角 + T 板角度。数字用大粗字（F.big，字库里带 h 的那套）。
// dark = 黑底白字；否则纸色底墨字。没信号的那面数字写“--”。
template <class Cv>
void tri(Cv& cv, float tipX, float cy, float depth, float h, bool left, Col col, float a = 1) {   // 实心三角，4×4 抗锯齿
  float bx = left ? tipX + depth : tipX - depth;
  float x0 = std::min(tipX, bx), x1 = std::max(tipX, bx);
  for (int y = (int)floorf(cy - h / 2); y <= (int)ceilf(cy + h / 2); ++y)
    for (int x = (int)floorf(x0); x <= (int)ceilf(x1); ++x) {
      int in = 0;
      for (int sy = 0; sy < 4; ++sy)
        for (int sx = 0; sx < 4; ++sx) {
          float px = x + (sx + 0.5f) / 4, py = y + (sy + 0.5f) / 4;
          float d = left ? px - tipX : tipX - px;          // 离尖多远
          if (d < 0 || d > depth) continue;
          if (fabsf(py - cy) <= (h / 2) * (d / depth)) ++in;
        }
      if (in) cv.blend(x, y, col, a * in / 16.f);
    }
}
inline int textW(const text::Font& f, const std::string& s, int track = 0, bool tab = true) {   // 和 run() 一样量宽度（° 不算）
  auto cps = text::decodeUtf8(s);
  int cell = digitCell(f), w = 0, n = 0;
  for (uint32_t c : cps) if (c != 0xB0) { w += tab && isDigit(c) ? cell : f.advance(c); ++n; }
  return w + (n > 1 ? (n - 1) * track : 0);
}
static const float BIG_ROW1 = 214, BIG_ROW2 = 380, BIG_GAP = 22;
static const int BIG_TRACK = 10;   // 大粗字字距：粗了以后字会挨在一起
// 不动的部分：只有 Tensio 的 logo，放在第二行数字下面（K BOARD 字样不要）
static const float BIG_LOGO_Y = 430, BIG_LOGO_S = 44;
template <class Cv>
void dualBigStatic(Cv& cv, bool dark, float logoY = BIG_LOGO_Y, float logoS = BIG_LOGO_S) {
  if (dark) logo(cv, 240, logoY, logoS, gray(0.5f), 1, BLACK, false);
  else logo(cv, 240, logoY, logoS, INK, 0.9f, PAPER, false);
}
template <class Cv>
void dualBig(Cv& cv, bool dark, float ka, int kw, float ta, int tw, const text::Font& big, const Fonts& F, bool kOk = true, bool tOk = true,
             float triD = 60, float triH = 92) {   // 三角“大”号（用户 2026-12-01 挑的）
  const float BIG_TRI_D = triD, BIG_TRI_H = triH;
  Col num = dark ? gray(0.97f) : INK, tCol = dark ? gray(0.97f) : INK;
  text::Glyph g8;
  float capH = big.find('8', g8) ? -g8.oy : 110;     // 数字高度（基线往上）
  // 两行左边对齐，整体按“88”或更宽的那行居中（−12 这种更宽的数整体往左挪，° 不出圆）
  float wRef = std::max({(float)textW(big, "88", BIG_TRACK), kOk ? (float)textW(big, std::to_string(kw), BIG_TRACK) : 0.f,
                         tOk ? (float)textW(big, std::to_string(tw), BIG_TRACK) : 0.f});
  float ringR = capH * 0.11f, ringW = capH * 0.045f;  // °：自己画一个细圈（粗字的 ° 是个实心疙瘩）
  float left = 240 - (BIG_TRI_D + BIG_GAP + wRef + 8 + 2 * ringR) / 2;
  float numL = left + BIG_TRI_D + BIG_GAP;
  struct { float base; bool ok; int w; bool isK; } rows[] = {{BIG_ROW1, kOk, kw, true}, {BIG_ROW2, tOk, tw, false}};
  for (auto& r : rows) {
    float cy = r.base - capH / 2;
    if (r.isK) tri(cv, left, cy, BIG_TRI_D, BIG_TRI_H, true, AMBER);
    else tri(cv, left + BIG_TRI_D, cy, BIG_TRI_D, BIG_TRI_H, false, tCol);
    std::string s = r.ok ? std::to_string(r.w) : "--";
    int w = textW(big, s, BIG_TRACK);
    label(cv, big, F, s, numL + w / 2.0f, (int)r.base, num, 1, BIG_TRACK, true);
    if (r.ok) arc(cv, numL + w + 8 + ringR, r.base - capH + ringR, ringR, 0, 359.9f, ringW / 2, num);
  }
}

// ---------- 单墙·大字（屏 2，2026-12-01）：一个特大粗数字 + 细圈 °，下面 Tensio logo ----------
// 大粗字库最大只能到 160 号（字形偏移是 int8），单墙要更大：把字形解到缓冲里双线性放大再画。
inline std::vector<uint8_t>& glyphBuf() { static std::vector<uint8_t> b; return b; }
template <class Cv>
void scaledText(Cv& cv, const text::Font& f, const std::string& s, float left, float base, float sc, int track, Col col) {
  int cell = digitCell(f);
  float x = left;
  for (uint32_t c : text::decodeUtf8(s)) {
    text::Glyph g;
    int a = isDigit(c) ? cell : f.advance(c);
    if (f.find(c, g) && g.w && g.h) {
      auto& buf = glyphBuf();
      buf.assign(g.w * g.h, 0);
      text::forEachPixel(g, [&](int i, int j, int v) { buf[j * g.w + i] = v; });
      float gx = x + (isDigit(c) ? (cell - g.adv) / 2.f : 0) * sc + g.ox * sc, gy = base + g.oy * sc;
      int X0 = (int)floorf(gx), X1 = (int)ceilf(gx + g.w * sc), Y0 = (int)floorf(gy), Y1 = (int)ceilf(gy + g.h * sc);
      auto at = [&](int i, int j) { return (i < 0 || j < 0 || i >= g.w || j >= g.h) ? 0 : buf[j * g.w + i]; };
      for (int Y = Y0; Y < Y1; ++Y)
        for (int X = X0; X < X1; ++X) {
          float u = (X + 0.5f - gx) / sc - 0.5f, v = (Y + 0.5f - gy) / sc - 0.5f;
          int i = (int)floorf(u), j = (int)floorf(v);
          float fu = u - i, fv = v - j;
          float val = (at(i, j) * (1 - fu) + at(i + 1, j) * fu) * (1 - fv) + (at(i, j + 1) * (1 - fu) + at(i + 1, j + 1) * fu) * fv;
          if (val > 0.05f) cv.blend(X, Y, col, val / 15.f);
        }
    }
    x += (a + track) * sc;
  }
}
static const float SB_LOGO_Y = 420, SB_LOGO_S = 44, SB_MAX_SCALE = 1.55f, SB_MAX_W = 360;
template <class Cv>
void singleBigStatic(Cv& cv, bool dark) { dualBigStatic(cv, dark, SB_LOGO_Y, SB_LOGO_S); }
template <class Cv>
void singleBig(Cv& cv, bool dark, int whole, const text::Font& big, bool ok = true) {
  Col num = dark ? gray(0.97f) : INK;
  text::Glyph g8;
  float capH = big.find('8', g8) ? -g8.oy : 110;
  std::string s = ok ? std::to_string(whole) : "--";
  float ring0 = ok ? 8 + capH * 0.22f : 0;           // ° 占的宽度（没放大时）
  float w0 = textW(big, s, BIG_TRACK), sc = std::min(SB_MAX_SCALE, SB_MAX_W / std::max(w0 + ring0, 1.f));   // 连 ° 一起放得下
  float w = w0 * sc, cap = capH * sc, ringR = cap * 0.11f, ringW = cap * 0.045f;
  float base = 236 + cap / 2;                         // 数字竖着居中在 236（下面留给 logo）
  float left = std::min(240 - w / 2, 240 + SB_MAX_W / 2 - w - ring0 * sc);   // 数字本身居中，° 挂在右边；太宽就整体左挪
  scaledText(cv, big, s, left, base, sc, BIG_TRACK, num);
  if (ok) arc(cv, left + w + 8 * sc + ringR, base - cap + ringR, ringR, 0, 359.9f, ringW / 2, num);
}

template <class Cv>
void dual(Cv& cv, int style, float ka, int kw, float ta, int tw, const Fonts& F) {
  dualStatic(cv, style, F);
  dualDynamic(cv, style, ka, kw, ta, tw, F);
}

}  // namespace ast
