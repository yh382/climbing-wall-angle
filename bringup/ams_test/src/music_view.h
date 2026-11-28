// bringup/ams_test/src/music_view.h
// 把歌名画进一张 8 位“亮度索引”图（0 黑 … 199 暖白），和 PLAN.md 第 3 步的调色板一致。纯 C++。
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "text.h"
#include "draw.h"

namespace music {

static const uint8_t IDX_TITLE = 199;   // 暖白
static const uint8_t IDX_ARTIST = 150;  // 浅灰
static const uint8_t IDX_ARC = 60;      // 暗灰

struct Geometry {
  int N = 480;        // 屏幕边长（像素）
  int r = 220;        // 文字可用半径（逻辑 110）
  int margin = 24;    // 每行两边再留（逻辑 12）
  int gap = 10;       // 歌名和歌手之间
  float arcR = 214;   // 进度弧半径（离边 26 px：圆屏的环别贴边，见 design/RESEARCH.md）
  float arcW = 4.5f;  // 进度弧宽
};

inline void plot(uint8_t* buf, int N, int x, int y, uint8_t idx) {
  if (x < 0 || y < 0 || x >= N || y >= N) return;
  uint8_t& p = buf[y * N + x];
  if (idx > p) p = idx;
}

inline void drawText(uint8_t* buf, const Geometry& g, const text::Font& f, const text::Font& fa, const text::MusicLayout& L) {
  int c = g.N / 2;
  for (const auto& ln : L.title)
    text::drawLine(f, ln, c, [&](int x, int y, int v) { plot(buf, g.N, x, y, (uint8_t)(IDX_TITLE * v / 15)); });
  if (!L.artist.cps.empty())
    text::drawLine(fa, L.artist, c, [&](int x, int y, int v) { plot(buf, g.N, x, y, (uint8_t)(IDX_ARTIST * v / 15)); });
}

// 触摸反馈图标，画在 (cx, cy)：1 暂停、2 播放、3 下一首、4 上一首
inline void drawIcon(uint8_t* buf, int N, int kind, float cx, float cy) {
  draw::Buf b{buf, N};
  const uint8_t c = IDX_TITLE;
  if (kind == 1) {
    draw::capsule(b, cx - 9, cy - 14, cx - 9, cy + 14, 4, c);
    draw::capsule(b, cx + 9, cy - 14, cx + 9, cy + 14, 4, c);
  } else if (kind == 2) {
    draw::triangle(b, cx - 11, cy - 17, cx - 11, cy + 17, cx + 17, cy, c);
  } else if (kind == 3 || kind == 4) {
    float s = kind == 3 ? 1 : -1;
    draw::triangle(b, cx - s * 16, cy - 14, cx - s * 16, cy + 14, cx + s * 6, cy, c);
    draw::capsule(b, cx + s * 12, cy - 14, cx + s * 12, cy + 14, 3, c);
  }
}

// 进度弧：从正上方顺时针，frac 0–1。frac < 0 不画。
inline void drawArc(uint8_t* buf, const Geometry& g, float frac) {
  if (frac < 0) return;
  if (frac > 1) frac = 1;
  float c = (g.N - 1) / 2.0f;
  float half = g.arcW / 2;
  int r0 = (int)(g.arcR - half - 2), r1 = (int)(g.arcR + half + 2);
  float limit = frac * 2 * (float)M_PI;
  for (int y = (int)(c - r1); y <= (int)(c + r1); ++y)
    for (int x = (int)(c - r1); x <= (int)(c + r1); ++x) {
      float dx = x - c, dy = y - c;
      float d2 = dx * dx + dy * dy;
      if (d2 < (float)r0 * r0 || d2 > (float)r1 * r1) continue;
      float d = sqrtf(d2);
      float cov = half + 0.5f - fabsf(d - g.arcR);
      if (cov <= 0) continue;
      if (cov > 1) cov = 1;
      float a = atan2f(dx, -dy);  // 正上方 0，顺时针为正
      if (a < 0) a += 2 * (float)M_PI;
      if (a > limit) continue;
      plot(buf, g.N, x, y, (uint8_t)(IDX_ARC * cov));
    }
}

}  // namespace music
