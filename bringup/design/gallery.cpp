// bringup/design/gallery.cpp
// 电脑上一口气渲染各种页面的效果图（480×480，和板子同一套字库、背景、表盘代码）。
// 用法：gallery <字库包> <输出目录> <封面1.rgb> <封面2.rgb>
// 每个页面输出一个 <编号>.rgb（480×480×3），再由 make_sheet.py 拼成带说明的大图。
#include <math.h>
#include <stdio.h>
#include <string>
#include <vector>

#include "../ams_test/src/bg.h"
#include "../ams_test/src/dial.h"
#include "../ams_test/src/match.h"
#include "../ams_test/src/music_view.h"
#include "../ams_test/src/text.h"

static const int N = 480;
static const float PI = 3.14159265f;
struct C3 { float r, g, b; };
static const C3 WARM{241, 239, 232}, WOOD{250, 199, 117}, BLACK{0, 0, 0};
static C3 gray(float v) { return {WARM.r * v, WARM.g * v, WARM.b * v}; }

struct Img {
  std::vector<float> c = std::vector<float>(N * N * 3, 0.f);
  // a = 不透明度 × 覆盖度；两者都要先各自限制在 0–1，再相乘（见 cov()）
  void blend(int x, int y, C3 col, float a) {
    if (x < 0 || y < 0 || x >= N || y >= N || a <= 0) return;
    if (a > 1) a = 1;
    float* p = &c[(y * N + x) * 3];
    p[0] += (col.r - p[0]) * a; p[1] += (col.g - p[1]) * a; p[2] += (col.b - p[2]) * a;
  }
  void save(const std::string& path) {
    std::vector<uint8_t> o(N * N * 3);
    for (size_t i = 0; i < o.size(); ++i) o[i] = (uint8_t)(c[i] < 0 ? 0 : c[i] > 255 ? 255 : c[i] + 0.5f);
    FILE* f = fopen(path.c_str(), "wb");
    fwrite(o.data(), 1, o.size(), f);
    fclose(f);
  }
  void from565(const uint16_t* fb) {
    for (int i = 0; i < N * N; ++i) {
      uint16_t v = fb[i];
      c[i * 3] = ((v >> 11) & 31) * 255 / 31.f; c[i * 3 + 1] = ((v >> 5) & 63) * 255 / 63.f; c[i * 3 + 2] = (v & 31) * 255 / 31.f;
    }
  }
};

// ---------- 基本图形（RGB 版，抗锯齿） ----------
static inline float cov(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static void capsule(Img& im, float ax, float ay, float bx, float by, float r, C3 col, float alpha = 1) {
  float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
  for (int y = (int)floorf(fminf(ay, by) - r - 1); y <= (int)ceilf(fmaxf(ay, by) + r + 1); ++y)
    for (int x = (int)floorf(fminf(ax, bx) - r - 1); x <= (int)ceilf(fmaxf(ax, bx) + r + 1); ++x) {
      float px = x - ax, py = y - ay, t = l2 > 0 ? (px * dx + py * dy) / l2 : 0;
      t = t < 0 ? 0 : t > 1 ? 1 : t;
      float ex = px - t * dx, ey = py - t * dy;
      im.blend(x, y, col, alpha * cov(r + 0.5f - sqrtf(ex * ex + ey * ey)));
    }
}
static void disc(Img& im, float x, float y, float r, C3 col, float a = 1) { capsule(im, x, y, x, y, r, col, a); }
// 角度：0 = 正上方，顺时针为正（度）
static void arcDeg(Img& im, float cx, float cy, float R, float d0, float d1, float r, C3 col, float a = 1) {
  if (d1 < d0) std::swap(d0, d1);
  float a0 = d0 * PI / 180, a1 = d1 * PI / 180;
  int n = (int)((a1 - a0) * R / 2.5f) + 2;
  // 逐像素画，避免分段叠加变亮：在包围盒里算到圆弧的距离
  float minx = cx - R - r - 2, maxx = cx + R + r + 2, miny = cy - R - r - 2, maxy = cy + R + r + 2;
  (void)n;
  for (int y = (int)minx * 0 + (int)miny; y <= (int)maxy; ++y)
    for (int x = (int)minx; x <= (int)maxx; ++x) {
      float dx = x - cx, dy = y - cy, d = sqrtf(dx * dx + dy * dy);
      if (fabsf(d - R) > r + 1) continue;
      float ang = atan2f(dx, -dy);
      while (ang < a0) ang += 2 * PI;
      while (ang >= a0 + 2 * PI) ang -= 2 * PI;
      float cov;
      if (ang >= a0 && ang <= a1) cov = r + 0.5f - fabsf(d - R);
      else {  // 圆头
        float e0x = cx + R * sinf(a0), e0y = cy - R * cosf(a0), e1x = cx + R * sinf(a1), e1y = cy - R * cosf(a1);
        float d0e = hypotf(x - e0x, y - e0y), d1e = hypotf(x - e1x, y - e1y);
        cov = r + 0.5f - fminf(d0e, d1e);
      }
      im.blend(x, y, col, a * ::cov(cov));
    }
}
static void tri(Img& im, float x0, float y0, float x1, float y1, float x2, float y2, C3 col, float a = 1) {
  float ar = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
  if (ar < 0) { std::swap(x1, x2); std::swap(y1, y2); }
  float xs[3] = {x0, x1, x2}, ys[3] = {y0, y1, y2};
  for (int y = (int)fminf(y0, fminf(y1, y2)) - 1; y <= (int)fmaxf(y0, fmaxf(y1, y2)) + 1; ++y)
    for (int x = (int)fminf(x0, fminf(x1, x2)) - 1; x <= (int)fmaxf(x0, fmaxf(x1, x2)) + 1; ++x) {
      float dmin = 1e9f;
      for (int k = 0; k < 3; ++k) {
        float ax = xs[k], ay = ys[k], bx = xs[(k + 1) % 3], by = ys[(k + 1) % 3], ex = bx - ax, ey = by - ay, l = hypotf(ex, ey);
        dmin = fminf(dmin, -((x - ax) * ey - (y - ay) * ex) / l);
      }
      im.blend(x, y, col, a * cov(dmin + 0.5f));
    }
}
static void quad(Img& im, float* p, C3 col, float a) {  // p = x0 y0 x1 y1 x2 y2 x3 y3（凸四边形，一次填完）
  float area = 0;
  for (int k = 0; k < 4; ++k) area += p[k * 2] * p[(k * 2 + 3) % 8] - p[(k * 2 + 2) % 8] * p[k * 2 + 1];
  float sgn = area < 0 ? 1 : -1;
  float minx = 1e9, maxx = -1e9, miny = 1e9, maxy = -1e9;
  for (int k = 0; k < 4; ++k) { minx = fminf(minx, p[k * 2]); maxx = fmaxf(maxx, p[k * 2]); miny = fminf(miny, p[k * 2 + 1]); maxy = fmaxf(maxy, p[k * 2 + 1]); }
  for (int y = (int)miny - 1; y <= (int)maxy + 1; ++y)
    for (int x = (int)minx - 1; x <= (int)maxx + 1; ++x) {
      float dmin = 1e9f;
      for (int k = 0; k < 4; ++k) {
        float ax = p[k * 2], ay = p[k * 2 + 1], bx = p[(k * 2 + 2) % 8], by = p[(k * 2 + 3) % 8];
        float ex = bx - ax, ey = by - ay, l = hypotf(ex, ey);
        dmin = fminf(dmin, sgn * ((x - ax) * ey - (y - ay) * ex) / l);
      }
      im.blend(x, y, col, a * cov(dmin + 0.5f));
    }
}

// ---------- 文字 ----------
static std::vector<text::Font> F;  // 0:42 1:34 2:150d 3:24 4:96d 5:170d
enum { F42 = 0, F34, F150, F24, F96, F170 };
static int textW(int f, const std::string& s) { auto c = text::decodeUtf8(s); return text::widthOf(F[f], c, 0, c.size()); }
// align: 0 居中、-1 左对齐（x 为左边）、1 右对齐
static void txt(Img& im, int f, const std::string& s, int x, int base, C3 col, float a = 1, int align = 0) {
  text::Line ln;
  ln.cps = text::decodeUtf8(s);
  ln.width = text::widthOf(F[f], ln.cps, 0, ln.cps.size());
  ln.y = base;
  int cx = align == 0 ? x : align < 0 ? x + ln.width / 2 : x - ln.width / 2;
  text::drawLine(F[f], ln, cx, [&](int px, int py, int v) { im.blend(px, py, col, a * v / 15.f); });
}

// ---------- 音乐背景（直接用板子上的 bg::renderLow + compose） ----------
static void musicBg(Img& im, const bg::Tex& tex, int dim, const music::Geometry& g, const text::MusicLayout* L) {
  static std::vector<uint8_t> low(bg::L * bg::L * 3), alpha(N * N, 0);
  static std::vector<uint16_t> fb(N * N);
  bg::renderLow(low.data(), tex, tex, 0, 7.0f);
  int rd[N];
  if (L) bg::textBand(rd, N, L->top - 10, L->bottom + 6, 70, 200);
  std::fill(alpha.begin(), alpha.end(), 0);
  std::fill(fb.begin(), fb.end(), 0);
  bg::compose(fb.data(), N, low.data(), alpha.data(), dim, 0, L ? rd : nullptr);
  im.from565(fb.data());
  (void)g;
}
static void ring(Img& im, float frac, C3 col) {
  arcDeg(im, 239.5f, 239.5f, 228, 0, 359.9f, 1.6f, WARM, 0.10f);
  if (frac > 0) arcDeg(im, 239.5f, 239.5f, 228, 0, 360 * frac, 1.8f, col, 0.92f);
}
static C3 domCol(const bg::Tex& t) { uint8_t c[3]; bg::dominant(t, c); return {(float)c[0], (float)c[1], (float)c[2]}; }

// ---------- 角度页面 ----------
static void wallDiagram(Img& im, float px, float py, float len, float ang, float climber, float scale = 1) {
  float a = ang * PI / 180, ex = px + len * sinf(a), ey = py - len * cosf(a);
  capsule(im, px, py, px, py - len * 0.88f, 1.2f * scale, gray(0.35f));
  if (fabsf(ang) > 0.5f) arcDeg(im, px, py, len * 0.45f, 0, ang, 1.0f * scale, gray(0.5f));
  capsule(im, px, py, ex, ey, 2.0f * scale, gray(0.93f));
  disc(im, px, py, 3.5f * scale, gray(0.93f));
  if (climber >= 0) disc(im, px + (ex - px) * climber, py + (ey - py) * climber, 6.5f * scale, WOOD);
}

static void angleA(Img& im, float ang) {  // 现在的版本
  std::vector<uint8_t> b(N * N, 0);
  dial::View v; v.angle = ang; dial::Whole w; v.whole = w.update(ang); v.climber = 0.55f;
  dial::render(b.data(), N, v, F[F150], F[F42]);
  for (int i = 0; i < N * N; ++i) {
    int x = b[i];
    C3 c = x >= 200 ? C3{WOOD.r * (x - 200) / 55.f, WOOD.g * (x - 200) / 55.f, WOOD.b * (x - 200) / 55.f} : gray(x / 199.f);
    im.c[i * 3] = c.r; im.c[i * 3 + 1] = c.g; im.c[i * 3 + 2] = c.b;
  }
}

static void angleB(Img& im, float ang) {  // 量角器表盘
  float cx = 240, cy = 252;
  for (int a = -30; a <= 90; a += 5) {
    bool major = a % 15 == 0;
    float r0 = major ? 188 : 198, r1 = 214, t = a * PI / 180;
    capsule(im, cx + r0 * sinf(t), cy - r0 * cosf(t), cx + r1 * sinf(t), cy - r1 * cosf(t), major ? 1.3f : 0.8f, gray(major ? 0.55f : 0.3f));
    if (a % 30 == 0) txt(im, F24, std::to_string(a), (int)(cx + 166 * sinf(t)), (int)(cy - 166 * cosf(t) + 9), gray(0.5f));
  }
  float t = ang * PI / 180;
  capsule(im, cx, cy, cx, cy - 150, 1.0f, gray(0.3f));
  arcDeg(im, cx, cy, 70, 0, ang, 1.3f, WOOD, 0.8f);
  capsule(im, cx, cy, cx + 186 * sinf(t), cy - 186 * cosf(t), 2.2f, gray(0.95f));
  disc(im, cx + 186 * 0.6f * sinf(t), cy - 186 * 0.6f * cosf(t), 7, WOOD);
  disc(im, cx, cy, 6, gray(0.95f));
  txt(im, F96, std::to_string((int)lroundf(ang)), 240, 412, gray(0.97f));
  txt(im, F24, "S", 240, 320, gray(0.55f));
}

static void angleC(Img& im, float ang) {  // 一条贯穿全屏的墙线
  float s = ang >= 0 ? 1 : -1;
  float px = 240 - s * 10, py = 452, t = ang * PI / 180;
  for (int k = 0; k < 14; ++k) capsule(im, px, py - 14 - k * 26, px, py - 26 - k * 26, 1.0f, gray(0.3f));   // 竖直虚线
  capsule(im, px - 70, py, px + 70, py, 1.0f, gray(0.3f));                                                    // 地面
  float L = 440;
  capsule(im, px, py, px + L * sinf(t), py - L * cosf(t), 2.4f, gray(0.95f));
  arcDeg(im, px, py, 96, 0, ang, 1.3f, WOOD, 0.85f);
  disc(im, px + 230 * sinf(t), py - 230 * cosf(t), 8, WOOD);
  int nx = (int)(240 - s * 118);
  txt(im, F150, std::to_string((int)lroundf(ang)), nx, 300, gray(0.97f));
  txt(im, F34, "S", nx, 120, gray(0.55f));
}

static void angleD(Img& im, float ang, bool overCover = false) {  // 只看数字 + 外圈刻度
  if (!overCover) for (auto& v : im.c) v = 0;
  float cx = 239.5f, cy = 239.5f, R = 222;
  arcDeg(im, cx, cy, R, -30, 90, 1.4f, WARM, 0.22f);
  for (int a = -30; a <= 90; a += 30) {
    float t = a * PI / 180;
    capsule(im, cx + (R - 10) * sinf(t), cy - (R - 10) * cosf(t), cx + (R + 6) * sinf(t), cy - (R + 6) * cosf(t), 1.1f, gray(0.45f));
  }
  if (ang > 0.5f) arcDeg(im, cx, cy, R, 0, ang, 2.6f, WOOD, 0.95f);
  float t = ang * PI / 180;
  disc(im, cx + R * sinf(t), cy - R * cosf(t), 7, WOOD);
  txt(im, F170, std::to_string((int)lroundf(ang)), 240, 332, gray(0.97f));
  txt(im, F34, "S", 240, 152, gray(0.55f));
}

static void angleE(Img& im, float ang) {  // 一面墙的样子：木色墙板、岩点，小人在爬
  float px = 225, py = 438, t = ang * PI / 180;
  float dx = sinf(t), dy = -cosf(t), nx = cosf(t), ny = sinf(t);  // 沿墙方向、垂直方向
  float L = 290, W = 46;
  capsule(im, 130, py + 2, 330, py + 2, 1.0f, gray(0.3f));
  float q[8] = {px - nx * W, py - ny * W, px + nx * W, py + ny * W, px + nx * W + dx * L, py + ny * W + dy * L, px - nx * W + dx * L, py - ny * W + dy * L};
  float lift = fmaxf(q[1], q[3]) - py;   // 墙板底边转过去以后有一角会低于地面，整块往上提
  for (int k = 1; k < 8; k += 2) q[k] -= lift;
  py -= lift;
  quad(im, q, WOOD, 0.16f);
  for (int k = 0; k < 4; ++k) capsule(im, q[k * 2], q[k * 2 + 1], q[(k * 2 + 2) % 8], q[(k * 2 + 3) % 8], 1.0f, WOOD, 0.55f);
  float holds[][2] = {{0.12f, -0.4f}, {0.2f, 0.45f}, {0.3f, -0.1f}, {0.42f, 0.5f}, {0.5f, -0.55f}, {0.62f, 0.15f}, {0.72f, -0.35f}, {0.82f, 0.4f}, {0.92f, -0.05f}};
  for (auto& h : holds) disc(im, px + dx * L * h[0] + nx * W * h[1], py + dy * L * h[0] + ny * W * h[1], 4.5f, gray(0.75f));
  disc(im, px + dx * L * 0.55f + nx * 8, py + dy * L * 0.55f + ny * 8, 9, WOOD);
  arcDeg(im, px, py, 70, 0, ang, 1.2f, gray(0.5f));
  txt(im, F96, std::to_string((int)lroundf(ang)), 128, 220, gray(0.97f));
  txt(im, F24, "SPRAY WALL", 128, 112, gray(0.55f));
}

static void angleF(Img& im) {  // K、T 同屏
  struct R { const char* l; float a; float cl; int y; } rows[] = {{"K", 25, -1, 152}, {"T", 40, 0.6f, 335}};
  for (auto& r : rows) {
    txt(im, F34, r.l, 104, r.y - 18, gray(0.55f));
    txt(im, F96, std::to_string((int)r.a), 215, r.y + 22, gray(0.97f));
    wallDiagram(im, 345, r.y + 52, 84, r.a, r.cl, 0.8f);
  }
  capsule(im, 90, 244, 390, 244, 0.8f, gray(0.3f));
}

// ---------- 音乐页面 ----------
static const char* T1 = "如常";
static const char* A1 = "草东没有派对";

static void musicM1(Img& im, const bg::Tex& tex, const music::Geometry& g) {
  auto L = text::layoutMusic(F[F42], F[F34], T1, A1, 240, 240, g.r, g.margin, g.gap);
  musicBg(im, tex, 125, g, &L);
  for (auto& ln : L.title) { text::Line l = ln; text::drawLine(F[F42], l, 240, [&](int x, int y, int v) { im.blend(x, y, WARM, v / 15.f); }); }
  text::drawLine(F[F34], L.artist, 240, [&](int x, int y, int v) { im.blend(x, y, WARM, 0.75f * v / 15.f); });
  ring(im, 0.38f, domCol(tex));
}

static void sharpCover(Img& im, const std::vector<uint8_t>& rgb, int sw, int sh, float x0, float y0, float size, float radius) {
  for (int y = (int)y0; y < (int)(y0 + size); ++y)
    for (int x = (int)x0; x < (int)(x0 + size); ++x) {
      // 圆角
      float lx = x + 0.5f - x0, ly = y + 0.5f - y0, cxr = fminf(fmaxf(lx, radius), size - radius), cyr = fminf(fmaxf(ly, radius), size - radius);
      float d = hypotf(lx - cxr, ly - cyr), a = radius + 0.5f - d;
      if (a <= 0) continue;
      float u = lx / size * (sw - 1), v = ly / size * (sh - 1);
      int ui = (int)u, vi = (int)v, u1 = std::min(ui + 1, sw - 1), v1 = std::min(vi + 1, sh - 1);
      float fu = u - ui, fv = v - vi;
      C3 c;
      float* cc = &c.r;
      for (int k = 0; k < 3; ++k) {
        float p = rgb[(vi * sw + ui) * 3 + k] * (1 - fu) + rgb[(vi * sw + u1) * 3 + k] * fu;
        float q = rgb[(v1 * sw + ui) * 3 + k] * (1 - fu) + rgb[(v1 * sw + u1) * 3 + k] * fu;
        cc[k] = p * (1 - fv) + q * fv;
      }
      im.blend(x, y, c, a);
    }
}

static void musicM2(Img& im, const bg::Tex& tex, const std::vector<uint8_t>& cover, const music::Geometry& g) {
  musicBg(im, tex, 90, g, nullptr);
  sharpCover(im, cover, 100, 100, 240 - 84, 64, 168, 14);
  txt(im, F42, T1, 240, 296, WARM);
  txt(im, F34, A1, 240, 346, WARM, 0.75f);
  ring(im, 0.38f, domCol(tex));
}

static void musicM3(Img& im, const bg::Tex& tex, const music::Geometry& g) {
  auto L = text::layoutMusic(F[F42], F[F34], "给我一点温度（Live版）", "梁博", 240, 240, g.r, g.margin, g.gap);
  for (auto& ln : L.title) text::drawLine(F[F42], ln, 240, [&](int x, int y, int v) { im.blend(x, y, WARM, v / 15.f); });
  text::drawLine(F[F34], L.artist, 240, [&](int x, int y, int v) { im.blend(x, y, WARM, 0.6f * v / 15.f); });
  ring(im, 0.62f, domCol(tex));
}

static void musicM4(Img& im, const bg::Tex& tex, const music::Geometry& g) {
  musicBg(im, tex, 120, g, nullptr);
  txt(im, F42, "我该怎么和你告别", 240, 200, WARM);
  txt(im, F34, "半梦人乐队", 240, 248, WARM, 0.7f);
  capsule(im, 215, 282, 265, 282, 0.8f, WARM, 0.35f);
  txt(im, F24, "（这里显示正在唱的这一句歌词）", 240, 326, WARM, 0.9f);
  txt(im, F24, "（下一句，淡一点）", 240, 362, WARM, 0.45f);
  ring(im, 0.15f, domCol(tex));
}

// ---------- 其他内容 ----------
static void otherClock(Img& im) {
  float cx = 239.5f, cy = 239.5f;
  for (int k = 0; k < 60; ++k) {
    float t = k * 6 * PI / 180;
    bool h = k % 5 == 0, q = k % 15 == 0;
    float r0 = q ? 196 : h ? 204 : 212, r1 = 220;
    capsule(im, cx + r0 * sinf(t), cy - r0 * cosf(t), cx + r1 * sinf(t), cy - r1 * cosf(t), q ? 1.6f : h ? 1.1f : 0.6f, gray(q ? 0.8f : h ? 0.55f : 0.25f));
  }
  float hh = (10 + 8 / 60.f) * 30, mm = 8 * 6, ss = 33 * 6;
  auto hand = [&](float deg, float len, float r, C3 c) { float t = deg * PI / 180; capsule(im, cx, cy, cx + len * sinf(t), cy - len * cosf(t), r, c); };
  hand(hh, 110, 3.2f, gray(0.95f));
  hand(mm, 170, 2.0f, gray(0.95f));
  float t = ss * PI / 180;
  disc(im, cx + 200 * sinf(t), cy - 200 * cosf(t), 5, WOOD);
  disc(im, cx, cy, 5, gray(0.95f));
  txt(im, F24, "11月27日 周五", 240, 340, gray(0.55f));
}

static void otherTimer(Img& im) {
  float cx = 239.5f, cy = 239.5f;
  arcDeg(im, cx, cy, 206, 0, 359.9f, 4, WARM, 0.12f);
  arcDeg(im, cx, cy, 206, 0, 360 * 0.43f, 5, WOOD, 0.95f);
  txt(im, F34, "挂", 240, 140, gray(0.7f));
  txt(im, F170, "4", 240, 318, gray(0.97f));
  txt(im, F24, "第 3 / 6 组 · 接着休息 3 秒", 240, 370, gray(0.55f));
}

static void otherStats(Img& im) {
  txt(im, F24, "SPRAY WALL · 今天", 240, 112, gray(0.55f));
  txt(im, F96, "6", 205, 230, gray(0.97f));
  txt(im, F34, "次调整", 275, 222, gray(0.7f), 1, -1);
  int bins[] = {1, 0, 1, 3, 1, 0, 0};  // 0,10,...,60
  const char* lab[] = {"0", "10", "20", "30", "40", "50", "60"};
  float x0 = 122, w = 34, gap = 6, base = 360;
  for (int k = 0; k < 7; ++k) {
    float x = x0 + k * (w + gap), h = bins[k] * 28 + 3;
    C3 c = k == 3 ? WOOD : gray(0.55f);
    float a = k == 3 ? 0.95f : 0.6f;
    for (int y = (int)(base - h); y < (int)base; ++y) capsule(im, x + 4, (float)y, x + w - 4, (float)y, 0.6f, c, a);
    txt(im, F24, lab[k], (int)(x + w / 2), (int)base + 30, gray(0.45f));
  }
  txt(im, F24, "最常用 30°", 240, 425, WOOD);
}

static void otherNotice(Img& im) {
  txt(im, F24, "本周六 19:00", 240, 170, gray(0.6f));
  txt(im, F42, "定线之夜", 240, 240, gray(0.97f));
  capsule(im, 210, 268, 270, 268, 1.0f, WOOD, 0.9f);
  txt(im, F24, "新线 12 条 · V2–V8", 240, 318, gray(0.7f));
  txt(im, F24, "一起来试线", 240, 354, gray(0.5f));
}

static void otherQr(Img& im) {
  // 示意二维码（不是真码）：白底、黑块、三个定位角
  float s = 200, x0 = 240 - s / 2, y0 = 70, m = s / 25;
  for (int y = (int)y0 - 10; y < (int)(y0 + s + 10); ++y) capsule(im, x0 - 10, (float)y, x0 + s + 10, (float)y, 0.6f, gray(0.97f));
  uint32_t h = 12345;
  for (int j = 0; j < 25; ++j)
    for (int i = 0; i < 25; ++i) {
      bool finder = (i < 7 && j < 7) || (i > 17 && j < 7) || (i < 7 && j > 17);
      bool on;
      if (finder) {
        int fi = i > 17 ? i - 18 : i, fj = j > 17 ? j - 18 : j;
        on = fi == 0 || fi == 6 || fj == 0 || fj == 6 || (fi >= 2 && fi <= 4 && fj >= 2 && fj <= 4);
      } else { h = h * 1103515245 + 12345; on = (h >> 16) & 1; }
      if (!on) continue;
      for (int y = (int)(y0 + j * m); y < (int)(y0 + (j + 1) * m); ++y)
        for (int x = (int)(x0 + i * m); x < (int)(x0 + (i + 1) * m); ++x) im.blend(x, y, BLACK, 1);
    }
  txt(im, F34, "扫码连 Wi‑Fi", 240, 338, gray(0.95f));
  txt(im, F24, "密码在码里，不用问前台", 240, 376, gray(0.5f));
}

static void otherWeather(Img& im) {
  float cx = 240, cy = 140;
  disc(im, cx, cy, 20, WOOD, 0.9f);
  for (int k = 0; k < 8; ++k) { float t = k * 45 * PI / 180; capsule(im, cx + 30 * sinf(t), cy - 30 * cosf(t), cx + 40 * sinf(t), cy - 40 * cosf(t), 1.5f, WOOD, 0.8f); }
  txt(im, F96, "18°", 240, 290, gray(0.97f));
  txt(im, F24, "湿度 42%", 240, 336, gray(0.6f));
  txt(im, F34, "今天手感不错", 240, 386, gray(0.85f));
}

static std::vector<uint8_t> rd(const char* p) {
  FILE* f = fopen(p, "rb");
  std::vector<uint8_t> d;
  if (!f) return d;
  uint8_t b[65536]; size_t n;
  while ((n = fread(b, 1, sizeof b, f)) > 0) d.insert(d.end(), b, b + n);
  fclose(f);
  return d;
}

#ifndef GALLERY_NO_MAIN
int main(int argc, char** argv) {
  if (argc < 5) { fprintf(stderr, "用法见文件开头\n"); return 1; }
  auto pack = rd(argv[1]);
  F.resize(6);
  for (int i = 0; i < 6; ++i) if (!text::loadFromPack(F[i], pack.data(), pack.size(), i)) { fprintf(stderr, "字库 %d 读不出\n", i); return 1; }
  std::string out = argv[2];
  auto c1 = rd(argv[3]), c2 = rd(argv[4]);
  bg::Tex t1, t2, ts;
  bg::fromRGB888(t1, c1.data(), 100, 100);
  bg::fromRGB888(t2, c2.data(), 100, 100);
  bg::fromSeed(ts, "Somewhere Only We Know\nKeane");
  music::Geometry g;
  auto run = [&](const char* code, auto fn) { Img im; fn(im); im.save(out + "/" + code + ".rgb"); };
  const float ANG = 38;
  run("A", [&](Img& im) { angleA(im, ANG); });
  run("B", [&](Img& im) { angleB(im, ANG); });
  run("C", [&](Img& im) { angleC(im, ANG); });
  run("D", [&](Img& im) { angleD(im, ANG); });
  run("E", [&](Img& im) { angleE(im, ANG); });
  run("F", [&](Img& im) { angleF(im); });
  run("G", [&](Img& im) { musicBg(im, t1, 70, g, nullptr); angleD(im, ANG, true); });
  run("M1", [&](Img& im) { musicM1(im, t1, g); });
  run("M2", [&](Img& im) { musicM2(im, t1, c1, g); });
  run("M3", [&](Img& im) { musicM3(im, t2, g); });
  run("M4", [&](Img& im) { musicM4(im, ts, g); });
  run("O1", [&](Img& im) { otherClock(im); });
  run("O2", [&](Img& im) { otherTimer(im); });
  run("O3", [&](Img& im) { otherStats(im); });
  run("O4", [&](Img& im) { otherNotice(im); });
  run("O5", [&](Img& im) { otherQr(im); });
  run("O6", [&](Img& im) { otherWeather(im); });
  printf("ok\n");
  return 0;
}
#endif
