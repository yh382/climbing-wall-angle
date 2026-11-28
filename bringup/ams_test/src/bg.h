// bringup/ams_test/src/bg.h
// 歌名背景：把封面缩成很小、反复模糊，再用缓慢的波纹扭动、放大到全屏，像水面下看封面。
// 没有封面时，用歌名算出一组颜色代替。纯 C++，电脑上也能预览。
#pragma once
#include "white_balance.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <string>

namespace bg {

static const int T = 64;   // 模糊后的小图边长（越大封面越看得清）
static const int L = 120;  // 每帧先算的低分辨率画面边长（放大 4 倍到 480）

struct Tex {
  uint8_t rgb[T * T * 3];
};

// ---------- 做小图 ----------
inline void blurPass(float* f, int r) {  // 方框模糊一遍，边缘按镜像处理
  float* tmp = (float*)malloc(sizeof(float) * T * T * 3);  // 12 KB，不放栈上
  if (!tmp) return;
  for (int y = 0; y < T; ++y)
    for (int x = 0; x < T; ++x)
      for (int c = 0; c < 3; ++c) {
        float s = 0;
        for (int k = -r; k <= r; ++k) {
          int xx = x + k;
          if (xx < 0) xx = -xx;
          if (xx >= T) xx = 2 * T - 2 - xx;
          s += f[(y * T + xx) * 3 + c];
        }
        tmp[(y * T + x) * 3 + c] = s / (2 * r + 1);
      }
  for (int y = 0; y < T; ++y)
    for (int x = 0; x < T; ++x)
      for (int c = 0; c < 3; ++c) {
        float s = 0;
        for (int k = -r; k <= r; ++k) {
          int yy = y + k;
          if (yy < 0) yy = -yy;
          if (yy >= T) yy = 2 * T - 2 - yy;
          s += tmp[(yy * T + x) * 3 + c];
        }
        f[(y * T + x) * 3 + c] = s / (2 * r + 1);
      }
  free(tmp);
}

// 模糊之后颜色会发灰，稍微提一点饱和度
inline void finish(Tex& t, float* f, float sat) {
  for (int i = 0; i < T * T; ++i) {
    float r = f[i * 3], g = f[i * 3 + 1], b = f[i * 3 + 2];
    float l = 0.299f * r + 0.587f * g + 0.114f * b;
    float o[3] = {l + (r - l) * sat, l + (g - l) * sat, l + (b - l) * sat};
    for (int c = 0; c < 3; ++c) {
      float v = o[c];
      t.rgb[i * 3 + c] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
    }
  }
}

// 模糊程度：方框模糊的遍数和半径（三遍近似高斯）。封面要认得出来，所以很轻。
static int BLUR_PASSES = 1, BLUR_R = 1;

// 封面（RGB888，任意大小）→ 小图：区域平均缩小，再轻轻模糊
inline void fromRGB888(Tex& t, const uint8_t* src, int w, int h) {
  float* f = (float*)malloc(sizeof(float) * T * T * 3);
  if (!f) return;
  for (int y = 0; y < T; ++y)
    for (int x = 0; x < T; ++x) {
      int x0 = x * w / T, x1 = (x + 1) * w / T, y0 = y * h / T, y1 = (y + 1) * h / T;
      if (x1 <= x0) x1 = x0 + 1;
      if (y1 <= y0) y1 = y0 + 1;
      float s[3] = {0, 0, 0};
      int n = 0;
      for (int yy = y0; yy < y1 && yy < h; ++yy)
        for (int xx = x0; xx < x1 && xx < w; ++xx, ++n)
          for (int c = 0; c < 3; ++c) s[c] += src[(yy * w + xx) * 3 + c];
      for (int c = 0; c < 3; ++c) f[(y * T + x) * 3 + c] = n ? s[c] / n : 0;
    }
  for (int i = 0; i < BLUR_PASSES; ++i) blurPass(f, BLUR_R);
  finish(t, f, 1.15f);
  free(f);
}

inline uint32_t hash32(const std::string& s) {
  uint32_t h = 2166136261u;  // FNV-1a
  for (unsigned char c : s) { h ^= c; h *= 16777619u; }
  return h;
}

inline void hsv(float h, float s, float v, float out[3]) {
  h = fmodf(h, 1.0f) * 6;
  int i = (int)h;
  float f = h - i, p = v * (1 - s), q = v * (1 - s * f), u = v * (1 - s * (1 - f));
  float r, g, b;
  switch (i % 6) {
    case 0: r = v; g = u; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = u; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = u; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
  }
  out[0] = r * 255; out[1] = g * 255; out[2] = b * 255;
}

// 没有封面：按歌名算三团颜色（同一首歌每次一样），模糊成一张小图
inline void fromSeed(Tex& t, const std::string& key) {
  float* f = (float*)malloc(sizeof(float) * T * T * 3);
  if (!f) return;
  uint32_t h = hash32(key);
  float base = (h & 0xFFFF) / 65536.0f;
  float cols[3][3];
  hsv(base, 0.55f, 0.85f, cols[0]);
  hsv(base + 0.08f + ((h >> 16) & 0xFF) / 2550.0f, 0.45f, 0.70f, cols[1]);
  hsv(base + 0.5f, 0.35f, 0.55f, cols[2]);
  float cx[3] = {0.25f + ((h >> 4) & 7) / 30.0f, 0.75f - ((h >> 8) & 7) / 30.0f, 0.5f};
  float cy[3] = {0.3f, 0.45f + ((h >> 12) & 7) / 40.0f, 0.8f};
  for (int y = 0; y < T; ++y)
    for (int x = 0; x < T; ++x) {
      float u = (x + 0.5f) / T, v = (y + 0.5f) / T;
      float s[3] = {0, 0, 0}, wsum = 0.0001f;
      for (int k = 0; k < 3; ++k) {
        float d2 = (u - cx[k]) * (u - cx[k]) + (v - cy[k]) * (v - cy[k]);
        float w = expf(-d2 * 9);
        for (int c = 0; c < 3; ++c) s[c] += cols[k][c] * w;
        wsum += w;
      }
      for (int c = 0; c < 3; ++c) f[(y * T + x) * 3 + c] = s[c] / wsum;
    }
  blurPass(f, 3);
  finish(t, f, 1.0f);
  free(f);
}

// 封面主色：按色相分 24 格，按“饱和度 × 亮度”加权，取最重的一格的平均色，再调到够亮、不刺眼。
// 封面几乎是黑白灰时，返回暖白。
inline void dominant(const Tex& t, uint8_t out[3]) {
  float wsum[24] = {0}, acc[24][3] = {{0}};
  for (int i = 0; i < T * T; ++i) {
    float r = t.rgb[i * 3] / 255.0f, g = t.rgb[i * 3 + 1] / 255.0f, b = t.rgb[i * 3 + 2] / 255.0f;
    float mx = fmaxf(r, fmaxf(g, b)), mn = fminf(r, fminf(g, b));
    float d = mx - mn;
    if (mx <= 0 || d <= 0) continue;
    float s = d / mx;
    float h;
    if (mx == r) h = fmodf((g - b) / d, 6.0f);
    else if (mx == g) h = (b - r) / d + 2;
    else h = (r - g) / d + 4;
    if (h < 0) h += 6;
    int bin = (int)(h / 6 * 24) % 24;
    float w = s * s * mx;
    wsum[bin] += w;
    acc[bin][0] += r * w; acc[bin][1] += g * w; acc[bin][2] += b * w;
  }
  int best = 0;
  float tot = 0;
  for (int k = 0; k < 24; ++k) { tot += wsum[k]; if (wsum[k] > wsum[best]) best = k; }
  if (tot < 2.0f || wsum[best] <= 0) { out[0] = 241; out[1] = 239; out[2] = 232; return; }
  float c[3] = {acc[best][0] / wsum[best], acc[best][1] / wsum[best], acc[best][2] / wsum[best]};
  // 调亮：最大分量拉到 0.92；饱和度限制在 0.35–0.75
  float mx = fmaxf(c[0], fmaxf(c[1], c[2]));
  for (int k = 0; k < 3; ++k) c[k] = c[k] / mx * 0.92f;
  float l = (c[0] + c[1] + c[2]) / 3;
  float mn = fminf(c[0], fminf(c[1], c[2]));
  float s = (0.92f - mn) / 0.92f;
  float want = s < 0.35f ? 0.35f : (s > 0.75f ? 0.75f : s);
  if (s > 0) for (int k = 0; k < 3; ++k) c[k] = l + (c[k] - l) * (want / s);
  for (int k = 0; k < 3; ++k) out[k] = (uint8_t)(c[k] < 0 ? 0 : c[k] > 1 ? 255 : c[k] * 255);
}

// 进度环：每帧直接叠在 RGB565 画面上，不经过文字层，所以能每帧走、很顺。
// 先算一次环上所有像素（位置、角度、覆盖度），每帧只改这几千个像素。
struct RingPx {
  uint32_t idx;
  uint16_t ang;   // 0–65535 对应 0–360°，正上方为 0，顺时针
  uint8_t cov;    // 0–255
};

inline int buildRing(RingPx* out, int maxN, int N, float R, float w) {
  float c = (N - 1) / 2.0f, half = w / 2;
  int n = 0;
  int r1 = (int)(R + half + 2);
  for (int y = (int)(c - r1); y <= (int)(c + r1); ++y)
    for (int x = (int)(c - r1); x <= (int)(c + r1); ++x) {
      float dx = x - c, dy = y - c, d = sqrtf(dx * dx + dy * dy);
      float cov = half + 0.5f - fabsf(d - R);
      if (cov <= 0 || x < 0 || y < 0 || x >= N || y >= N) continue;
      if (cov > 1) cov = 1;
      float a = atan2f(dx, -dy);
      if (a < 0) a += 6.2831853f;
      if (n < maxN) out[n++] = {(uint32_t)(y * N + x), (uint16_t)(a / 6.2831853f * 65535), (uint8_t)(cov * 255)};
    }
  return n;
}

// frac：进度 0–1（<0 只画底环）。color：弧的颜色。trackA/arcA：底环和弧的不透明度（0–256）。
// 弧的前端按角度做亚像素过渡，一点一点长出来，不跳格。
inline void drawRing(uint16_t* fb, const RingPx* ring, int n, float R, float frac, const uint8_t color[3], int trackA, int arcA) {
  int limit = frac < 0 ? -100000 : (int)(frac * 65536);
  float perPx = 65536.0f / (6.2831853f * R);  // 一个像素对应多少角度单位
  const int TR = 241 * wb::R >> 8, TG = 239 * wb::G >> 8, TB = 232 * wb::B >> 8;    // 底环用暖白（已乘白平衡）
  const int CR = color[0] * wb::R >> 8, CG = color[1] * wb::G >> 8, CB = color[2] * wb::B >> 8;
  for (int i = 0; i < n; ++i) {
    const RingPx& p = ring[i];
    float t = (limit - (int)p.ang) / perPx + 0.5f;  // 1 = 完全在弧里，0 = 在弧外
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    uint16_t v = fb[p.idx];
    int r = (v >> 11) << 3, g = ((v >> 5) & 63) << 2, b = (v & 31) << 3;
    // 先叠底环，再按 t 叠弧
    int a1 = trackA * p.cov >> 8;
    r += (TR - r) * a1 >> 8; g += (TG - g) * a1 >> 8; b += (TB - b) * a1 >> 8;
    int a2 = (int)(arcA * t) * p.cov >> 8;
    r += (CR - r) * a2 >> 8; g += (CG - g) * a2 >> 8; b += (CB - b) * a2 >> 8;
    fb[p.idx] = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
  }
}

// ---------- 每帧 ----------
static float WAVE = 1.0f;   // 波纹强度
static float ZOOM = 0.85f;  // 1 = 整张封面铺满圆屏的外接正方形
inline float mirror01(float s) {  // 镜像折回到 0–1
  if (s >= 0 && s <= 1) return s;
  s = fmodf(s, 2.0f);
  if (s < 0) s += 2;
  return s > 1 ? 2 - s : s;
}

inline void sample(const Tex& t, float u, float v, float out[3]) {
  float x = mirror01(u) * (T - 1), y = mirror01(v) * (T - 1);
  int x0 = (int)x, y0 = (int)y;
  int x1 = x0 + 1 < T ? x0 + 1 : x0, y1 = y0 + 1 < T ? y0 + 1 : y0;
  float wx = x - x0, wy = y - y0;
  for (int c = 0; c < 3; ++c) {
    float a = t.rgb[(y0 * T + x0) * 3 + c] * (1 - wx) + t.rgb[(y0 * T + x1) * 3 + c] * wx;
    float b = t.rgb[(y1 * T + x0) * 3 + c] * (1 - wx) + t.rgb[(y1 * T + x1) * 3 + c] * wx;
    out[c] = a * (1 - wy) + b * wy;
  }
}

// 低分辨率画面（L×L×3）。a、b 两张小图按 mix 混合（换歌时淡入淡出），t 秒。
inline void renderLow(uint8_t* out, const Tex& a, const Tex& b, float mix, float t) {
  const float TAU = 6.2831853f;
  float du[L], dv[L];
  for (int i = 0; i < L; ++i) {
    float s = (float)i / (L - 1) - 0.5f;
    du[i] = WAVE * (0.035f * sinf(TAU * (0.9f * s + 0.045f * t)) + 0.02f * sinf(TAU * (1.7f * s - 0.031f * t + 0.3f)));
    dv[i] = WAVE * (0.035f * sinf(TAU * (0.8f * s - 0.038f * t)) + 0.02f * sinf(TAU * (1.5f * s + 0.027f * t + 0.7f)));
  }
  float ang = 0.12f * sinf(TAU * 0.011f * t);           // 很慢地来回转一点
  float zoom = ZOOM + 0.03f * sinf(TAU * 0.017f * t);     // 看到封面大部分，慢慢呼吸
  float ca = cosf(ang) * zoom, sa = sinf(ang) * zoom;
  for (int y = 0; y < L; ++y) {
    float v = (float)y / (L - 1) - 0.5f;
    for (int x = 0; x < L; ++x) {
      float u = (float)x / (L - 1) - 0.5f;
      float uu = u + du[y], vv = v + dv[x];
      float su = ca * uu - sa * vv + 0.5f, sv = sa * uu + ca * vv + 0.5f;
      float pa[3], pb[3];
      sample(a, su, sv, pa);
      uint8_t* o = out + (y * L + x) * 3;
      if (mix <= 0) {
        for (int c = 0; c < 3; ++c) o[c] = (uint8_t)pa[c];
      } else {
        sample(b, su, sv, pb);
        for (int c = 0; c < 3; ++c) o[c] = (uint8_t)(pa[c] * (1 - mix) + pb[c] * mix);
      }
    }
  }
}

// 放大到 N×N（N = 4L），压暗 dim（0–256），叠文字（alpha：0–199 的亮度索引图，叠暖白），抖动后转 RGB565。
// 每行背景再乘一个系数（0–256）：文字那一条压暗一点，上下羽化，字在亮封面上也看得清。不增加内存读写。
inline void textBand(int* rowDim, int N, int top, int bottom, int feather, int inside) {
  for (int y = 0; y < N; ++y) {
    int d = y < top ? top - y : (y > bottom ? y - bottom : 0);
    if (d >= feather) rowDim[y] = 256;
    else rowDim[y] = inside + (256 - inside) * d / feather;
  }
}

// aL/aR：每行文字层（alpha）非 0 的范围 [aL, aR)，没有就 aL >= aR。只在这段里读 alpha，省 PSRAM 读。
// 圆屏外的四个角看不见，不画。
inline void compose(uint16_t* fb, int N, const uint8_t* low, const uint8_t* alpha, int dim, int frame,
                    const int* rowDim = nullptr, const int16_t* aL = nullptr, const int16_t* aR = nullptr) {
  static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  static int16_t xi[1024];
  static uint16_t xw[1024];
  static int16_t cL[1024], cR[1024];
  static int built = 0;
  static int A256[200];
  const int S = N / L;
  if (built != N) {
    for (int x = 0; x < N; ++x) {
      float fx = (x + 0.5f) / S - 0.5f;
      if (fx < 0) fx = 0;
      if (fx > L - 1) fx = L - 1;
      int x0 = (int)fx;
      if (x0 > L - 2) x0 = L - 2;
      xi[x] = (int16_t)(x0 * 3);
      xw[x] = (uint16_t)((fx - x0) * 256 + 0.5f);  // 0–256
    }
    float c = (N - 1) / 2.0f, r = N / 2.0f + 1;
    for (int y = 0; y < N; ++y) {
      float dy = y - c;
      float h = r * r - dy * dy;
      int half = h > 0 ? (int)sqrtf(h) + 1 : 0;
      int l = (int)c - half, rr = (int)c + half + 2;
      cL[y] = (int16_t)(l < 0 ? 0 : l);
      cR[y] = (int16_t)(rr > N ? N : rr);
      cL[y] &= ~1;                       // 两个像素一起写，从偶数开始
      if (cR[y] & 1) cR[y] = cR[y] + 1 > N ? N : cR[y] + 1;
    }
    for (int i = 0; i < 200; ++i) A256[i] = (i * 256 + 99) / 199;
    built = N;
  }
  int row[L * 3];
  const int WR = 241, WG = 239, WB = 232;
  for (int y = 0; y < N; ++y) {
    float fy = (y + 0.5f) / S - 0.5f;
    if (fy < 0) fy = 0;
    if (fy > L - 1) fy = L - 1;
    int y0 = (int)fy;
    if (y0 > L - 2) y0 = L - 2;
    int wy = (int)((fy - y0) * 256);
    const uint8_t* r0 = low + y0 * L * 3;
    const uint8_t* r1 = r0 + L * 3;
    int dy = rowDim ? (dim * rowDim[y]) >> 8 : dim;
    for (int i = 0; i < L * 3; ++i) row[i] = ((r0[i] * (256 - wy) + r1[i] * wy) * dy) >> 8;  // 值 ×256
    const uint8_t* ar = alpha + y * N;
    uint32_t* o = (uint32_t*)(fb + y * N);
    const uint8_t* by = bayer[(y + frame) & 3];
    int xl = cL[y], xr = cR[y];
    int al = aL ? aL[y] : 0, arr = aR ? aR[y] : N;
    for (int x = xl; x < xr; x += 2) {
      uint32_t two = 0;
      for (int k = 0; k < 2; ++k) {
        int xx = x + k;
        const int* p = row + xi[xx];
        int w = xw[xx];
        int r = (p[0] * (256 - w) + p[3] * w) >> 8;
        int g = (p[1] * (256 - w) + p[4] * w) >> 8;
        int b = (p[2] * (256 - w) + p[5] * w) >> 8;
        if (xx >= al && xx < arr) {
          int a = ar[xx];
          if (a) {  // 文字：按亮度索引往暖白混
            int a256 = A256[a < 200 ? a : 199];
            r = (r * (256 - a256) + WR * a256 * 256) >> 8;
            g = (g * (256 - a256) + WG * a256 * 256) >> 8;
            b = (b * (256 - a256) + WB * a256 * 256) >> 8;
          }
        }
        r = (r * wb::R) >> 8;   // 白平衡（屏偏冷，见 white_balance.h）
        g = (g * wb::G) >> 8;
        b = (b * wb::B) >> 8;
        int d = by[xx & 3];
        r = (r + d * 128) >> 8;   // 抖动：5 位通道一步是 8，6 位是 4
        g = (g + d * 64) >> 8;
        b = (b + d * 128) >> 8;
        if (r > 255) r = 255;
        if (g > 255) g = 255;
        if (b > 255) b = 255;
        uint32_t px = (uint32_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
        two |= px << (16 * k);
      }
      o[x >> 1] = two;
    }
  }
}

}  // namespace bg
