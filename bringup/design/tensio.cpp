// bringup/design/tensio.cpp
// 按 Tensio Lab 的调性出的一组效果图（T1–T8）。复用 gallery.cpp 里的画图、字库、背景代码。
// 用法：tensio <字库包> <输出目录> <封面1.rgb>
// 馆的元素（来自用户 2026-11-27 发的照片和 logo）：
//   logo = 五根倾斜约 34° 的圆角长条，黑色油墨、带印章颗粒，米色纸底；
//   门头 = 白色拉毛墙、拉丝铝窗框、灯箱字是暖橙色；铭牌是洞石（米灰、横向小孔）上刻细体大写字，上面浮一根石条；
//   室内 = 白墙、胶合板墙（橙木色）、全白或全黑的岩点、木梁、射灯；墙上有树影。
#define GALLERY_NO_MAIN
#include "gallery.cpp"
#include <tuple>
#include "../ams_test/src/angle_style.h"
#include "../ams_test/src/idle_view.h"

// 板子上的角度画面代码（angle_style.h）画到这张图上
struct ImgCv {
  Img& im;
  void blend(int x, int y, ast::Col c, float a) { im.blend(x, y, {c.r, c.g, c.b}, a); }
  void set(int x, int y, ast::Col c) { if (x < 0 || y < 0 || x >= N || y >= N) return; float* p = &im.c[(y * N + x) * 3]; p[0] = c.r; p[1] = c.g; p[2] = c.b; }
};

static const C3 PAPER{241, 236, 219}, INK{26, 24, 22}, AMBER{238, 162, 90}, STONE{222, 210, 190}, ALU{150, 155, 160};
static C3 mix(C3 a, C3 b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }

// ---------- 噪声 ----------
static inline uint32_t hsh(int x, int y, uint32_t s = 0) {
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + s * 2246822519u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}
static inline float h01(int x, int y, uint32_t s = 0) { return (hsh(x, y, s) & 0xffffff) / 16777216.f; }
static float vnoise(float x, float y, uint32_t s) {
  int xi = (int)floorf(x), yi = (int)floorf(y);
  float fx = x - xi, fy = y - yi;
  fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
  float a = h01(xi, yi, s), b = h01(xi + 1, yi, s), c = h01(xi, yi + 1, s), d = h01(xi + 1, yi + 1, s);
  return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}

// 印章颗粒：油墨里随机露出的小白点（密度随低频噪声起伏），返回 0–1 的“没印上”程度
static float speckle(float x, float y) {
  float dens = 0.04f + 0.10f * vnoise(x / 23, y / 23, 7);
  float v = h01((int)x, (int)y, 3) < dens ? 0.85f : 0;
  if (h01((int)(x / 2), (int)(y / 2), 5) < dens * 0.35f) v = fmaxf(v, 0.6f);
  return v;
}

// ---------- 圆角长条（logo 的基本形），angDeg = 长边偏离竖直的角度，顺时针为正 ----------
static void bar(Img& im, float cx, float cy, float len, float wid, float rad, float angDeg, C3 col, float a = 1, bool stamp = true, C3 paper = BLACK) {
  float t = angDeg * PI / 180, ux = sinf(t), uy = -cosf(t), vx = cosf(t), vy = sinf(t);
  float hx = len / 2 - rad, hy = wid / 2 - rad, ext = len / 2 + wid / 2 + 2;
  for (int y = (int)(cy - ext); y <= (int)(cy + ext); ++y)
    for (int x = (int)(cx - ext); x <= (int)(cx + ext); ++x) {
      float px = x + 0.5f - cx, py = y + 0.5f - cy;
      float u = fabsf(px * ux + py * uy) - hx, v = fabsf(px * vx + py * vy) - hy;
      float d = hypotf(fmaxf(u, 0), fmaxf(v, 0)) + fminf(fmaxf(u, v), 0) - rad;
      float c = cov(0.5f - d);
      if (c <= 0) continue;
      // 边缘有一点毛：印章不是完美的直边
      if (stamp && d > -1.5f) c *= 0.75f + 0.25f * h01(x, y, 9);
      im.blend(x, y, col, a * c);
      if (stamp) { float s = speckle(x, y); if (s > 0) im.blend(x, y, paper, a * c * s); }
    }
}

// logo：在 1109×1109 原图上量的五根长条（中心、长、宽），整体缩放到 size 宽
struct LogoBar { float x, y, len, wid; };
static const LogoBar LOGO[] = {{208, 385, 312, 143}, {330, 530, 636, 145}, {650, 405, 325, 140}, {780, 545, 650, 145}, {895, 700, 285, 140}};
static const float LOGO_ANG = 34;
static void logo(Img& im, float cx, float cy, float size, C3 col, float a = 1, C3 paper = BLACK, bool stamp = true) {
  float s = size / 1000.f;  // 原图里五根条大约占 1000 像素宽
  for (auto& b : LOGO) bar(im, cx + (b.x - 545) * s, cy + (b.y - 535) * s, b.len * s, b.wid * s, 16 * s, LOGO_ANG, col, a, stamp, paper);
  // 连接处：A 条某个角和旁边 B 条之间的缝用一个小圆补上（原图里那三个小结）
  float t = LOGO_ANG * PI / 180, ux = sinf(t), uy = -cosf(t), vx = cosf(t), vy = sinf(t);
  struct J { int a, end, side, b; } js[] = {{0, 1, 1, 1}, {1, 1, 1, 2}, {4, -1, -1, 3}};
  for (auto& j : js) {
    const LogoBar &A = LOGO[j.a], &B = LOGO[j.b];
    float px = A.x + j.end * (A.len / 2 - 10) * ux + j.side * (A.wid / 2 - 4) * vx;
    float py = A.y + j.end * (A.len / 2 - 10) * uy + j.side * (A.wid / 2 - 4) * vy;
    float sv = (px - B.x) * vx + (py - B.y) * vy, gap = fabsf(sv) - B.wid / 2, sg = sv > 0 ? 1 : -1;
    float jx = px - sg * (gap / 2) * vx, jy = py - sg * (gap / 2) * vy;
    disc(im, cx + (jx - 545) * s, cy + (jy - 535) * s, (gap / 2 + 1.5f) * s, col, a);
  }
}

// ---------- 文字：字距、等宽数字、刻字 ----------
static int digitCell(int f) { int m = 0; for (char d = '0'; d <= '9'; ++d) m = std::max(m, F[f].advance((uint32_t)d)); return m; }
static bool isDigit(uint32_t c) { return c >= '0' && c <= '9'; }
// 一行字：track = 额外字距；tab = 数字按同一宽度排；° 不计入宽度（挂在数字右边，数字视觉上居中）
template <typename Put>
static void run(int f, const std::string& s, float cx, int base, int track, bool tab, Put put) {
  auto cps = text::decodeUtf8(s);
  int cell = digitCell(f), w = 0;
  auto adv = [&](uint32_t c) { return tab && isDigit(c) ? cell : F[f].advance(c); };
  for (size_t i = 0; i < cps.size(); ++i) {
    if (cps[i] == 0xB0) continue;
    w += adv(cps[i]) + (i + 1 < cps.size() ? track : 0);
  }
  float x = cx - w / 2.f;
  for (uint32_t c : cps) {
    text::Glyph g;
    int a = adv(c);
    bool ok = F[f].find(c, g);
    if (!ok && c == 0xB0) ok = F[F150].find(c, g);  // 170 号字库收不进 °（偏移超出 int8），借 150 号的
    if (ok) {
      int off = tab && isDigit(c) ? (cell - g.adv) / 2 : 0;
      int gx = (int)lroundf(x) + off + g.ox, gy = base + g.oy;
      text::forEachPixel(g, [&](int i, int j, int v) { put(gx + i, gy + j, v); });
    }
    x += a + track;
  }
}
static void label(Img& im, int f, const std::string& s, float cx, int base, C3 col, float a = 1, int track = 0, bool tab = false) {
  run(f, s, cx, base, track, tab, [&](int x, int y, int v) { im.blend(x, y, col, a * v / 15.f); });
}
// 印上去的字：油墨 + 颗粒
static void inked(Img& im, int f, const std::string& s, float cx, int base, C3 ink, C3 paper, int track = 0, bool tab = true) {
  run(f, s, cx, base, track, tab, [&](int x, int y, int v) {
    float c = v / 15.f;
    im.blend(x, y, ink, c);
    float sp = speckle(x, y);
    if (sp > 0) im.blend(x, y, paper, c * sp * 0.8f);
  });
}
// 刻进石头的字：下边一像素亮（光从上来，槽的下壁受光），本体暗
static void engraved(Img& im, int f, const std::string& s, float cx, int base, C3 dark, C3 hi, int track = 0, bool tab = true) {
  run(f, s, cx, base + 1, track, tab, [&](int x, int y, int v) { im.blend(x, y, hi, 0.7f * v / 15.f); });
  run(f, s, cx, base, track, tab, [&](int x, int y, int v) { im.blend(x, y, dark, v / 15.f); });
}

// ---------- 背景 ----------
static void fill(Img& im, C3 c) { for (int i = 0; i < N * N; ++i) { im.c[i * 3] = c.r; im.c[i * 3 + 1] = c.g; im.c[i * 3 + 2] = c.b; } }
static void paperBg(Img& im) {
  for (int y = 0; y < N; ++y)
    for (int x = 0; x < N; ++x) {
      float n = vnoise(x / 60.f, y / 60.f, 11) * 0.03f + (h01(x, y, 12) - 0.5f) * 0.025f;
      C3 c{PAPER.r * (0.985f + n), PAPER.g * (0.985f + n), PAPER.b * (0.985f + n)};
      im.c[(y * N + x) * 3] = c.r; im.c[(y * N + x) * 3 + 1] = c.g; im.c[(y * N + x) * 3 + 2] = c.b;
    }
  uint32_t h = 99;
  for (int k = 0; k < 70; ++k) {  // 纸上的灰点
    h = h * 1103515245 + 12345; float x = (h >> 8) % N; h = h * 1103515245 + 12345; float y = (h >> 8) % N;
    h = h * 1103515245 + 12345; disc(im, x, y, 0.4f + (h >> 20) % 10 / 10.f, INK, 0.35f);
  }
}
// 洞石：横向纹理 + 横向小孔
static void travertineBg(Img& im, float bright = 1) {
  for (int y = 0; y < N; ++y)
    for (int x = 0; x < N; ++x) {
      float n1 = vnoise(x / 110.f, y / 10.f, 21), n2 = vnoise(x / 40.f, y / 4.f, 22), n3 = h01(x, y, 23) - 0.5f;
      float k = bright * (0.90f + 0.09f * n1 + 0.04f * n2 + 0.025f * n3);
      float* p = &im.c[(y * N + x) * 3];
      p[0] = STONE.r * k; p[1] = STONE.g * k; p[2] = STONE.b * k;
    }
  uint32_t h = 7;
  C3 pit{150 * bright, 132 * bright, 110 * bright};
  for (int k = 0; k < 900; ++k) {
    h = h * 1103515245 + 12345; float x = (h >> 8) % N; h = h * 1103515245 + 12345; float y = (h >> 8) % N;
    if (vnoise(x / 140.f, y / 14.f, 24) < 0.62f) continue;  // 孔成带出现，不是均匀撒
    h = h * 1103515245 + 12345; float l = 1 + (h >> 16) % 9 * ((h >> 12) % 4 == 0 ? 2.5f : 1);
    h = h * 1103515245 + 12345; float r = 0.5f + (h >> 16) % 8 / 10.f;
    capsule(im, x, y, x + l, y + ((int)((h >> 8) % 3) - 1) * 0.6f, r, pit, 0.25f + 0.3f * h01((int)x, (int)y, 25));
    capsule(im, x, y + r + 0.8f, x + l, y + r + 0.8f, 0.5f, {255, 250, 240}, 0.15f);  // 孔下沿亮一点
  }
}
// 拉毛白墙 + 树影（照片 4）
static void leafShadowBg(Img& im, float dim = 1) {
  static std::vector<float> m;
  const int S = 240;  // 半分辨率画影子再糊开
  m.assign(S * S, 0);
  auto leaf = [&](float cx, float cy, float ang, float L, float W) {
    float ux = cosf(ang), uy = sinf(ang);
    for (int y = (int)(cy - L); y <= (int)(cy + L); ++y)
      for (int x = (int)(cx - L); x <= (int)(cx + L); ++x) {
        if (x < 0 || y < 0 || x >= S || y >= S) continue;
        float px = x - cx, py = y - cy, u = (px * ux + py * uy) / (L / 2), v = (-px * uy + py * ux) / (W / 2);
        if (u * u + v * v < 1) m[y * S + x] = 1;
      }
  };
  uint32_t h = 3;
  auto rnd = [&]() { h = h * 1103515245 + 12345; return ((h >> 8) & 0xffff) / 65536.f; };
  auto dot = [&](float x, float y) { int xi = (int)x, yi = (int)y; if (xi >= 0 && yi >= 0 && xi < S && yi < S) m[yi * S + xi] = 1; };
  // 羽状复叶（照片里门口那棵树）：一根小叶轴，两边交错长小叶，大小、角度、间距都带随机
  auto twig = [&](float x, float y, float dir, float len) {
    float cx = x, cy = y, d = dir;
    for (float u = 0; u < len; u += 1) { d += (rnd() - 0.5f) * 0.04f; cx += cosf(d); cy += sinf(d); dot(cx, cy); }
    cx = x; cy = y; d = dir;
    int side = rnd() < 0.5f ? 1 : -1;
    for (float u = 4; u < len; u += 6 + 4 * rnd()) {
      float px = x + u * cosf(dir), py = y + u * sinf(dir);
      if (rnd() < 0.15f) { side = -side; continue; }
      float a = dir + side * (0.6f + 0.7f * rnd()), L = (7 + 6 * rnd()) * (1 - 0.35f * u / len);
      leaf(px + 0.5f * L * cosf(a), py + 0.5f * L * sinf(a), a, L, L * (0.38f + 0.12f * rnd()));
      side = -side;
    }
    float tip = dir + (rnd() - 0.5f) * 0.4f;  // 顶端一片
    leaf(x + (len + 4) * cosf(dir), y + (len + 4) * sinf(dir), tip, 9, 4);
  };
  // 两根主枝从右上角进来，沿途分出小叶轴
  float mains[][5] = {{250, 10, 2.55f, 210, 0}, {250, 95, 2.75f, 170, 1}};
  for (auto& b : mains) {
    float x = b[0], y = b[1], d = b[2];
    for (float u = 0; u < b[3]; u += 1) {
      d += (rnd() - 0.5f) * 0.03f; x += cosf(d); y += sinf(d); dot(x, y); dot(x + 1, y);
      if ((int)u % 22 == 11 && rnd() < 0.85f) {
        float side = rnd() < 0.5f ? 1 : -1;
        twig(x, y, d + side * (0.5f + 0.6f * rnd()), 30 + 30 * rnd());
      }
    }
  }
  for (int pass = 0; pass < 2; ++pass) {  // 盒式模糊三遍 ≈ 高斯
    std::vector<float> t2(S * S);
    const int R = 2;
    for (int y = 0; y < S; ++y) for (int x = 0; x < S; ++x) { float s = 0; int n = 0; for (int k = -R; k <= R; ++k) { int xx = x + k; if (xx >= 0 && xx < S) { s += m[y * S + xx]; ++n; } } t2[y * S + x] = s / n; }
    for (int y = 0; y < S; ++y) for (int x = 0; x < S; ++x) { float s = 0; int n = 0; for (int k = -R; k <= R; ++k) { int yy = y + k; if (yy >= 0 && yy < S) { s += t2[yy * S + x]; ++n; } } m[y * S + x] = s / n; }
  }
  C3 lit{214 * dim, 205 * dim, 190 * dim}, shade{150 * dim, 147 * dim, 143 * dim};
  for (int y = 0; y < N; ++y)
    for (int x = 0; x < N; ++x) {
      float fx = x / 2.f, fy = y / 2.f; int xi = std::min((int)fx, S - 2), yi = std::min((int)fy, S - 2); float ax = fx - xi, ay = fy - yi;
      float s = (m[yi * S + xi] * (1 - ax) + m[yi * S + xi + 1] * ax) * (1 - ay) + (m[(yi + 1) * S + xi] * (1 - ax) + m[(yi + 1) * S + xi + 1] * ax) * ay;
      s = fminf(1, s * 1.3f) * 0.85f;
      float grain = 1 + (h01(x, y, 31) - 0.5f) * 0.06f + (vnoise(x / 3.f, y / 3.f, 32) - 0.5f) * 0.05f;
      C3 c = mix(lit, shade, s);
      float* p = &im.c[(y * N + x) * 3];
      p[0] = c.r * grain; p[1] = c.g * grain; p[2] = c.b * grain;
    }
}

// ---------- 页面 ----------
static void roundTicks(Img& im, float R, C3 major, C3 minor, float a = 1) {
  for (int d = -30; d <= 90; d += 5) {
    bool big = d % 30 == 0;
    float t = d * PI / 180, r0 = big ? R - 14 : R - 7;
    capsule(im, 239.5f + r0 * sinf(t), 239.5f - r0 * cosf(t), 239.5f + R * sinf(t), 239.5f - R * cosf(t), big ? 1.2f : 0.7f, big ? major : minor, a);
  }
}

// T1 开机：logo 印在黑底上
static void t1Boot(Img& im) {
  logo(im, 240, 222, 230, PAPER, 0.95f, BLACK);
  label(im, F24, "TENSIO LAB", 240, 372, PAPER, 0.75f, 9);
}

// T2 仪器：黑底、细刻度、等宽数字、暖橙弧
static void t2Instrument(Img& im, float ang) {
  float R = 206;
  roundTicks(im, R, gray(0.6f), gray(0.28f));
  arcDeg(im, 239.5f, 239.5f, R + 10, 0, ang, 2.2f, AMBER, 0.95f);
  float t = ang * PI / 180;
  disc(im, 239.5f + (R + 10) * sinf(t), 239.5f - (R + 10) * cosf(t), 6, AMBER);
  label(im, F170, std::to_string((int)lroundf(ang)) + "°", 240, 318, gray(0.97f), 1, 0, true);
  capsule(im, 222, 128, 258, 128, 1.0f, gray(0.55f));  // 照铭牌上那根浮着的石条
  label(im, F24, "SPRAY WALL", 240, 164, gray(0.6f), 1, 6);
  logo(im, 240, 392, 44, gray(0.5f), 1, BLACK, false);
}

// T3 logo 里的长条就是墙：一根印章质感的长条转到当前角度
static void t3Bar(Img& im, float ang) {
  float px = 268, py = 428, t = ang * PI / 180, L = 290, W = 60;
  float gy = py + (W / 2) * sinf(fabsf(t)) + 3;  // 地面放在长条圆头下面
  for (int k = 0; k < 13; ++k) capsule(im, px, py - 12 - k * 28, px, py - 24 - k * 28, 0.9f, gray(0.3f));  // 竖直
  capsule(im, px - 90, gy, px + 150, gy, 0.9f, gray(0.3f));
  // 长条底边中点放在支点上
  bar(im, px + (L / 2) * sinf(t) + (W / 2) * cosf(t) * 0, py - (L / 2) * cosf(t), L, W, 8, ang, PAPER, 0.95f, true, BLACK);
  arcDeg(im, px, py, 112, 0, ang, 1.4f, AMBER, 0.9f);
  label(im, F150, std::to_string((int)lroundf(ang)) + "°", 132, 268, gray(0.97f), 1, 0, true);
  label(im, F24, "SPRAY WALL", 132, 118, gray(0.6f), 1, 5);
}

// T4 纸印：米色纸底、油墨数字、logo 长条当指针
static void t4Paper(Img& im, float ang) {
  paperBg(im);
  float R = 206;
  roundTicks(im, R, mix(PAPER, INK, 0.75f), mix(PAPER, INK, 0.35f));
  float t = ang * PI / 180;
  // 外圈一小段长条当指针（logo 的形）
  bar(im, 239.5f + (R - 34) * sinf(t), 239.5f - (R - 34) * cosf(t), 46, 16, 4, ang, INK, 1, true, PAPER);
  inked(im, F170, std::to_string((int)lroundf(ang)) + "°", 240, 318, INK, PAPER);
  label(im, F24, "SPRAY WALL", 240, 164, INK, 0.7f, 6);
  logo(im, 240, 392, 44, INK, 0.9f, PAPER, false);
}

// T5 洞石铭牌：刻字
static void t5Stone(Img& im, float ang) {
  travertineBg(im);
  C3 dark{96, 84, 70}, hi{250, 244, 232};
  // 上面浮着的那根石条（亮一点、带一条阴影）
  for (int y = 118; y < 128; ++y) capsule(im, 198, (float)y + 5, 286, (float)y + 5, 0.5f, BLACK, 0.06f);
  for (int y = 118; y < 128; ++y) capsule(im, 196, (float)y, 284, (float)y, 0.5f, mix(STONE, {255, 255, 255}, 0.08f), 1);
  engraved(im, F24, "SPRAY WALL", 240, 172, dark, hi, 6, false);
  engraved(im, F170, std::to_string((int)lroundf(ang)) + "°", 240, 326, dark, hi);
  float R = 206, t = ang * PI / 180;
  for (int d = -30; d <= 90; d += 5) {  // 刻度也是刻出来的
    bool big = d % 30 == 0; float tt = d * PI / 180, r0 = big ? R - 14 : R - 7;
    capsule(im, 240.5f + r0 * sinf(tt), 240.5f - r0 * cosf(tt), 240.5f + R * sinf(tt), 240.5f - R * cosf(tt), big ? 1.1f : 0.7f, hi, 0.6f);
    capsule(im, 239.5f + r0 * sinf(tt), 239.5f - r0 * cosf(tt), 239.5f + R * sinf(tt), 239.5f - R * cosf(tt), big ? 1.1f : 0.7f, dark, big ? 0.9f : 0.5f);
  }
  disc(im, 239.5f + (R + 12) * sinf(t), 239.5f - (R + 12) * cosf(t), 6, AMBER);
  arcDeg(im, 239.5f, 239.5f, R + 12, 0, ang, 1.6f, AMBER, 0.9f);
}

// T6 音乐（Tensio 版 M1）：进度环往里收、加粗，底部一个很淡的 logo
static void t6Music(Img& im, const bg::Tex& tex, const music::Geometry& g) {
  auto L = text::layoutMusic(F[F42], F[F34], T1, A1, 240, 240, g.r, g.margin, g.gap);
  musicBg(im, tex, 125, g, &L);
  for (auto& ln : L.title) text::drawLine(F[F42], ln, 240, [&](int x, int y, int v) { im.blend(x, y, WARM, v / 15.f); });
  text::drawLine(F[F34], L.artist, 240, [&](int x, int y, int v) { im.blend(x, y, WARM, 0.75f * v / 15.f); });
  arcDeg(im, 239.5f, 239.5f, 214, 0, 359.9f, 2.0f, WARM, 0.12f);
  arcDeg(im, 239.5f, 239.5f, 214, 0, 360 * 0.38f, 2.4f, domCol(tex), 0.95f);
  logo(im, 240, 388, 40, WARM, 0.45f, BLACK, false);
}

// T7 展签：纸底、清晰封面、像美术馆墙上的作品标签
static void t7Label(Img& im, const std::vector<uint8_t>& cover, const bg::Tex& tex) {
  paperBg(im);
  sharpCover(im, cover, 100, 100, 240 - 80, 78, 160, 3);
  label(im, F42, T1, 240, 298, INK, 1);
  label(im, F34, A1, 240, 344, INK, 0.62f);
  capsule(im, 222, 372, 258, 372, 0.9f, INK, 0.5f);
  // 进度：一根细线，走过的部分用封面主色
  float x0 = 168, x1 = 312, f = 0.38f;
  capsule(im, x0, 398, x1, 398, 0.8f, INK, 0.18f);
  capsule(im, x0, 398, x0 + (x1 - x0) * f, 398, 1.3f, domCol(tex), 1);
}

// T8 闲时：白墙树影上的时间
static void t8Clock(Img& im) {
  leafShadowBg(im);
  C3 ink{70, 66, 60};
  label(im, F96, "08:25", 240, 268, ink, 0.92f, 0, true);
  label(im, F24, "TENSIO LAB", 240, 322, ink, 0.6f, 9);
}

// ---------- K、T 一起动：两行版（屏 1） ----------
// 共同排法：上行 K、下行 T；字母在左，数字（等宽）在右；两行中间一根短横线（铭牌上的石条）。
// 外圈同一套刻度，K 用灯箱橙、T 用本风格的主色，字母颜色和各自的指针一致。
static const float KX = 162, NX = 272, ROW1 = 230, ROW2 = 368;
static std::string deg(float a) { return std::to_string((int)lroundf(a)) + "°"; }
static void ringPointer(Img& im, float R, float ang, C3 col, float w, bool arc = true) {
  float t = ang * PI / 180;
  if (arc && fabsf(ang) > 0.5f) arcDeg(im, 239.5f, 239.5f, R, 0, ang, w, col, 0.95f);
  disc(im, 239.5f + R * sinf(t), 239.5f - R * cosf(t), w + 3.5f, col);
}

// T2 两行：外圈 K（橙），刻度里面一圈 T（暖白）
static void t2Two(Img& im, float ka, float ta) {
  float R = 206;
  roundTicks(im, R, gray(0.6f), gray(0.28f));
  ringPointer(im, R + 10, ka, AMBER, 2.2f);
  ringPointer(im, R - 26, ta, gray(0.9f), 1.6f);
  label(im, F42, "K", KX, ROW1 - 22, AMBER, 1);
  label(im, F96, deg(ka), NX, ROW1, gray(0.97f), 1, 0, true);
  capsule(im, 222, (ROW1 + ROW2) / 2 - 34, 258, (ROW1 + ROW2) / 2 - 34, 1.0f, gray(0.5f));
  label(im, F42, "T", KX, ROW2 - 22, gray(0.9f), 1);
  label(im, F96, deg(ta), NX, ROW2, gray(0.97f), 1, 0, true);
}

// T3 两行：两根 logo 长条并排立在地上，各转到自己的角度——两块墙同时动时，看起来就是半个 logo
static void t3Two(Img& im, float ka, float ta) {
  float gy = 412, L = 190, W = 48;
  capsule(im, 96, gy, 384, gy, 0.9f, gray(0.3f));
  struct { float px, a; const char* l; C3 c; } b[] = {{178, ka, "K", AMBER}, {318, ta, "T", gray(0.9f)}};
  for (auto& k : b) {
    float t = k.a * PI / 180, py = gy - (W / 2) * sinf(fabsf(t)) - 3;
    for (int j = 0; j < 6; ++j) capsule(im, k.px, py - 10 - j * 26, k.px, py - 20 - j * 26, 0.9f, gray(0.28f));
    bar(im, k.px + (L / 2) * sinf(t), py - (L / 2) * cosf(t), L, W, 7, k.a, PAPER, 0.95f, true, BLACK);
    arcDeg(im, k.px, py, 64, 0, k.a, 1.3f, k.c, 0.9f);
  }
  // 数字在上半，左右各一个
  label(im, F34, "K", 150, 96, AMBER, 1, 0);
  label(im, F96, deg(ka), 150, 186, gray(0.97f), 1, 0, true);
  label(im, F34, "T", 330, 96, gray(0.9f), 1, 0);
  label(im, F96, deg(ta), 330, 186, gray(0.97f), 1, 0, true);
}

// T4 两行：纸底油墨；外圈两段小长条当指针，K 橙、T 墨
static void t4Two(Img& im, float ka, float ta) {
  paperBg(im);
  float R = 206;
  roundTicks(im, R, mix(PAPER, INK, 0.75f), mix(PAPER, INK, 0.35f));
  for (auto [a, c, r] : {std::tuple{ka, AMBER, R - 30}, std::tuple{ta, INK, R - 30}}) {
    float t = a * PI / 180;
    bar(im, 239.5f + r * sinf(t), 239.5f - r * cosf(t), 40, 14, 4, a, c, 1, true, PAPER);
  }
  inked(im, F42, "K", KX, ROW1 - 22, AMBER, PAPER, 0, false);
  inked(im, F96, deg(ka), NX, ROW1, INK, PAPER);
  capsule(im, 222, (ROW1 + ROW2) / 2 - 34, 258, (ROW1 + ROW2) / 2 - 34, 1.0f, INK, 0.6f);
  inked(im, F42, "T", KX, ROW2 - 22, INK, PAPER, 0, false);
  inked(im, F96, deg(ta), NX, ROW2, INK, PAPER);
}

// T5 两行：洞石刻字；中间那根浮着的石条把两行隔开；K 橙点在外圈，T 是刻出来的点
static void t5Two(Img& im, float ka, float ta) {
  travertineBg(im);
  C3 dark{96, 84, 70}, hi{250, 244, 232};
  float R = 206;
  for (int d = -30; d <= 90; d += 5) {
    bool big = d % 30 == 0; float tt = d * PI / 180, r0 = big ? R - 14 : R - 7;
    capsule(im, 240.5f + r0 * sinf(tt), 240.5f - r0 * cosf(tt), 240.5f + R * sinf(tt), 240.5f - R * cosf(tt), big ? 1.1f : 0.7f, hi, 0.6f);
    capsule(im, 239.5f + r0 * sinf(tt), 239.5f - r0 * cosf(tt), 239.5f + R * sinf(tt), 239.5f - R * cosf(tt), big ? 1.1f : 0.7f, dark, big ? 0.9f : 0.5f);
  }
  ringPointer(im, R + 12, ka, AMBER, 1.6f);
  { float t = ta * PI / 180, x = 239.5f + (R - 26) * sinf(t), y = 239.5f - (R - 26) * cosf(t);
    disc(im, x, y + 1, 5.5f, hi, 0.7f); disc(im, x, y, 5.5f, dark); }
  float my = (ROW1 + ROW2) / 2 - 38;
  for (int y = 0; y < 8; ++y) capsule(im, 198, my + y + 5, 286, my + y + 5, 0.5f, BLACK, 0.06f);
  for (int y = 0; y < 8; ++y) capsule(im, 196, my + y, 284, my + y, 0.5f, mix(STONE, {255, 255, 255}, 0.08f), 1);
  label(im, F42, "K", KX, ROW1 - 22, AMBER, 1);
  engraved(im, F96, deg(ka), NX, ROW1, dark, hi);
  engraved(im, F42, "T", KX, ROW2 - 22, dark, hi, 0, false);
  engraved(im, F96, deg(ta), NX, ROW2, dark, hi);
}

#ifndef TENSIO_NO_MAIN
int main(int argc, char** argv) {
  if (argc < 4) { fprintf(stderr, "用法见文件开头\n"); return 1; }
  auto pack = rd(argv[1]);
  F.resize(6);
  for (int i = 0; i < 6; ++i) if (!text::loadFromPack(F[i], pack.data(), pack.size(), i)) { fprintf(stderr, "字库 %d 读不出\n", i); return 1; }
  std::string out = argv[2];
  auto c1 = rd(argv[3]);
  bg::Tex t1;
  bg::fromRGB888(t1, c1.data(), 100, 100);
  music::Geometry g;
  auto go = [&](const char* code, auto fn) { fprintf(stderr, "%s\n", code); Img im; fn(im); im.save(out + "/" + code + ".rgb"); };
  const float ANG = 38;
  // T1、T8 也用板子上的同一份代码（idle_view.h）画
  ast::Fonts AF0{&F[F150], &F[F170], &F[F96], &F[F42], &F[F34], &F[F24]};
  go("T1", [&](Img& im) { ImgCv cv{im}; idle::boot(cv, AF0); });
  // T2–T5 和两行版都用板子上的同一份代码（angle_style.h）画
  ast::Fonts AF{&F[F150], &F[F170], &F[F96], &F[F42], &F[F34], &F[F24]};
  const char* codes[] = {"T2", "T3", "T4", "T5"};
  for (int st = 0; st < 4; ++st)
    go(codes[st], [&](Img& im) { ImgCv cv{im}; ast::background(cv, st); ast::single(cv, st, ANG, (int)ANG, AF, "SPRAY WALL"); });
  go("T6", [&](Img& im) { t6Music(im, t1, g); });
  go("T7", [&](Img& im) { t7Label(im, c1, t1); });
  {
    std::vector<uint8_t> mask(N * N), grain(N * N);
    std::vector<float> ta(idle::S * idle::S), tb(idle::S * idle::S);
    idle::buildShadow(mask.data(), grain.data(), ta.data(), tb.data());
    const char* icodes[] = {"T8", "I2", "I3"};   // T8 = 暖阳（默认），I2 = 午后，I3 = 原样提亮
    for (int lk = 0; lk < idle::LOOK_COUNT; ++lk)
      go(icodes[lk], [&](Img& im) {
        std::vector<uint16_t> pal(64 * idle::GRAIN_LEVELS), fb(N * N, 0);
        idle::buildPalette(pal.data(), lk);
        idle::renderShadow(fb.data(), mask.data(), grain.data(), pal.data(), 0);
        im.from565(fb.data());
        ImgCv cv{im};
        idle::clock(cv, AF0, "08:25", lk);
      });
  }
  // 单独一张 logo 大图，用来和原图对比形状
  const float KA = 25, TA = 40;
  const char* kcodes[] = {"T2k", "T3k", "T4k", "T5k"};
  for (int st = 0; st < 4; ++st)
    go(kcodes[st], [&](Img& im) { ImgCv cv{im}; ast::background(cv, st); ast::dual(cv, st, KA, (int)KA, TA, (int)TA, AF); });
  go("logo", [&](Img& im) { fill(im, PAPER); logo(im, 240, 240, 420, INK, 1, PAPER); });
  printf("ok\n");
  return 0;
}
#endif
