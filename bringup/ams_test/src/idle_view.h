// bringup/ams_test/src/idle_view.h
// 开机画面（T1：黑底印 logo + TENSIO LAB）和闲时画面（T8：白墙树影慢慢晃 + 淡淡的时间）。
// 纯 C++，板子和电脑共用（电脑上 design/tensio.cpp 出图）。
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

#include <vector>

#include "angle_style.h"
#include "white_balance.h"

namespace idle {

static const int N = 480, S = 240;   // 影子先在半分辨率上画、糊开，再放大

// 开机画面
template <class Cv>
void boot(Cv& cv, const ast::Fonts& F) {
  ast::logo(cv, 240, 222, 230, ast::PAPER, 0.95f, ast::BLACK);
  ast::label(cv, *F.l24, F, "TENSIO LAB", 240, 372, ast::PAPER, 0.75f, 9);
}

// ---------- 树影：开机时算一次 ----------
// 三种“光”：亮处颜色、影子颜色、字色、背光（感知亮度）
struct Look { ast::Col lit, shade, ink; float level; const char* name; };
static const Look LOOKS[] = {
    {{252, 240, 218}, {196, 176, 150}, {96, 74, 56}, 0.60f, "暖阳"},
    {{255, 232, 196}, {205, 170, 135}, {104, 72, 48}, 0.60f, "午后"},
    {{240, 234, 222}, {172, 166, 158}, {70, 66, 60}, 0.55f, "原样提亮"},
};
static const int LOOK_COUNT = 3;
static const int GRAIN_LEVELS = 16;           // 亮度级：阳光渐变 × 墙面颗粒
static const float K_LO = 0.80f, K_HI = 1.08f;

// mask：N×N，0–255 影子浓度；grain：N×N，0–15 亮度级（右上角阳光更亮 + 墙面颗粒）；tmpA、tmpB：各 S×S 个 float 的临时空间
inline void buildShadow(uint8_t* mask, uint8_t* grain, float* m, float* t2) {
  for (int i = 0; i < S * S; ++i) m[i] = 0;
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
  // 羽状复叶（门口那棵树）：小叶轴两边交错长小叶，大小、角度、间距都带随机
  auto twig = [&](float x, float y, float dir, float len) {
    float cx = x, cy = y, d = dir;
    for (float u = 0; u < len; u += 1) { d += (rnd() - 0.5f) * 0.04f; cx += cosf(d); cy += sinf(d); dot(cx, cy); }
    int side = rnd() < 0.5f ? 1 : -1;
    for (float u = 4; u < len; u += 6 + 4 * rnd()) {
      float px = x + u * cosf(dir), py = y + u * sinf(dir);
      if (rnd() < 0.15f) { side = -side; continue; }
      float a = dir + side * (0.6f + 0.7f * rnd()), L = (7 + 6 * rnd()) * (1 - 0.35f * u / len);
      leaf(px + 0.5f * L * cosf(a), py + 0.5f * L * sinf(a), a, L, L * (0.38f + 0.12f * rnd()));
      side = -side;
    }
    float tip = dir + (rnd() - 0.5f) * 0.4f;
    leaf(x + (len + 4) * cosf(dir), y + (len + 4) * sinf(dir), tip, 9, 4);
  };
  float mains[][4] = {{250, 10, 2.55f, 210}, {250, 95, 2.75f, 170}};   // 两根主枝从右上角进来
  for (auto& b : mains) {
    float x = b[0], y = b[1], d = b[2];
    for (float u = 0; u < b[3]; u += 1) {
      d += (rnd() - 0.5f) * 0.03f; x += cosf(d); y += sinf(d); dot(x, y); dot(x + 1, y);
      if ((int)u % 22 == 11 && rnd() < 0.85f) {
        float side = rnd() < 0.5f ? 1.f : -1.f;
        twig(x, y, d + side * (0.5f + 0.6f * rnd()), 30 + 30 * rnd());
      }
    }
  }
  for (int pass = 0; pass < 2; ++pass) {   // 盒式模糊两遍
    const int R = 2;
    for (int y = 0; y < S; ++y) for (int x = 0; x < S; ++x) { float s = 0; int n = 0; for (int k = -R; k <= R; ++k) { int xx = x + k; if (xx >= 0 && xx < S) { s += m[y * S + xx]; ++n; } } t2[y * S + x] = s / n; }
    for (int y = 0; y < S; ++y) for (int x = 0; x < S; ++x) { float s = 0; int n = 0; for (int k = -R; k <= R; ++k) { int yy = y + k; if (yy >= 0 && yy < S) { s += t2[yy * S + x]; ++n; } } m[y * S + x] = s / n; }
  }
  for (int y = 0; y < N; ++y)
    for (int x = 0; x < N; ++x) {
      float fx = x / 2.f, fy = y / 2.f;
      int xi = std::min((int)fx, S - 2), yi = std::min((int)fy, S - 2);
      float ax = fx - xi, ay = fy - yi;
      float s = (m[yi * S + xi] * (1 - ax) + m[yi * S + xi + 1] * ax) * (1 - ay) + (m[(yi + 1) * S + xi] * (1 - ax) + m[(yi + 1) * S + xi + 1] * ax) * ay;
      s = fminf(1, s * 1.3f) * 0.85f;
      mask[y * N + x] = (uint8_t)(s * 255 + 0.5f);
      float g = (ast::h01(x, y, 31) - 0.5f) * 0.06f + (ast::vnoise(x / 3.f, y / 3.f, 32) - 0.5f) * 0.05f;   // ±5.5%
      // 阳光从右上角照进来：右上亮、左下稍暗
      float sx = (x - 400.f) / 480.f, sy = (y - 60.f) / 480.f, d = sqrtf(sx * sx + sy * sy);
      float glow = 1.04f - 0.16f * fminf(1.f, d);
      float k = glow * (1 + g);
      int q = (int)((k - K_LO) / (K_HI - K_LO) * GRAIN_LEVELS);
      grain[y * N + x] = (uint8_t)(q < 0 ? 0 : q >= GRAIN_LEVELS ? GRAIN_LEVELS - 1 : q);
    }
}

// 调色表：64 级影子 × 16 级亮度 → RGB565
inline void buildPalette(uint16_t* pal, int look) {
  const Look& L = LOOKS[look];
  for (int s = 0; s < 64; ++s)
    for (int g = 0; g < GRAIN_LEVELS; ++g) {
      ast::Col c = ast::mix(L.lit, L.shade, s / 63.f);
      float k = K_LO + (g + 0.5f) / GRAIN_LEVELS * (K_HI - K_LO);
      float kr = k * wb::R / 256.f, kg = k * wb::G / 256.f, kb = k * wb::B / 256.f;   // 白平衡
      int r = (int)(c.r * kr * 31 / 255 + 0.5f), gg = (int)(c.g * kg * 63 / 255 + 0.5f), b = (int)(c.b * kb * 31 / 255 + 0.5f);
      r = std::min(r, 31); gg = std::min(gg, 63); b = std::min(b, 31);
      pal[s * GRAIN_LEVELS + g] = (uint16_t)((r << 11) | (gg << 5) | b);
    }
}

// 一帧树影：t 秒。影子整体轻轻晃（每行左右、每列上下各一点位移），只写圆里面的像素
// pace：每画完一段行调用一次（板子上用来让一下 PSRAM，免得屏幕取数跟不上；电脑上传空的）
inline void renderShadow(uint16_t* fb, const uint8_t* mask, const uint8_t* grain, const uint16_t* pal, float t,
                         void (*pace)() = nullptr) {
  static int16_t dyc[N];
  for (int x = 0; x < N; ++x) dyc[x] = (int16_t)lroundf(2.0f * sinf(t * 0.45f + x * 0.011f));
  float base = 3.0f * sinf(t * 0.23f);   // 整枝慢慢摆
  for (int y = 0; y < N; ++y) {
    if (pace && (y & 15) == 15) pace();
    int dxr = (int)lroundf(base + 2.5f * sinf(t * 0.7f + y * 0.013f));
    float dy = y + 0.5f - N / 2.f, hw2 = (N / 2.f) * (N / 2.f) - dy * dy;
    if (hw2 <= 0) continue;
    int hw = (int)ceilf(sqrtf(hw2)), x0 = std::max(0, N / 2 - hw), x1 = std::min(N, N / 2 + hw);
    uint16_t* row = fb + y * N;
    const uint8_t* gr = grain + y * N;
    for (int x = x0; x < x1; ++x) {
      int sx = x + dxr, sy = y + dyc[x];
      sx = sx < 0 ? 0 : sx >= N ? N - 1 : sx;
      sy = sy < 0 ? 0 : sy >= N ? N - 1 : sy;
      row[x] = pal[(mask[sy * N + sx] >> 2) * GRAIN_LEVELS + gr[x]];
    }
  }
}

// 时间和小字（画在树影上）
template <class Cv>
void clock(Cv& cv, const ast::Fonts& F, const char* hhmm, int look) {
  const ast::Col ink = LOOKS[look].ink;
  ast::label(cv, *F.d96, F, hhmm, 240, 268, ink, 0.92f, 0, true);
  ast::label(cv, *F.l24, F, "TENSIO LAB", 240, 322, ink, 0.6f, 9);
}

}  // namespace idle
