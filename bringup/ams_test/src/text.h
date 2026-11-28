// bringup/ams_test/src/text.h
// 位图字库查字、UTF-8 解码、在圆屏里排歌名。纯 C++，电脑上也能测。
// 字库由 tools/make_font.py 生成，格式见那个文件开头。
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <string>
#include <vector>

namespace text {

struct Glyph {
  int8_t ox = 0, oy = 0;  // 相对“笔位、基线”的偏移，y 向下为正
  uint8_t w = 0, h = 0, adv = 0;
  const uint8_t* px = nullptr;  // 游程数据（格式见 make_font.py）
};

// 按行优先解出每个像素，只回调非 0 的：fn(x, y, 值 1–15)
template <typename Fn>
inline void forEachPixel(const Glyph& g, Fn fn) {
  const int total = g.w * g.h;
  const uint8_t* p = g.px;
  int i = 0;
  while (i < total) {
    uint8_t b = *p++;
    if (b < 0x80) { i += b + 1; continue; }
    int v = (b >> 3) & 15, cnt = (b & 7) + 1;
    for (int k = 0; k < cnt && i < total; ++k, ++i) fn(i % g.w, i / g.w, v);
  }
}

class Font {
 public:
  bool init(const uint8_t* data, size_t len) {
    data_ = nullptr;
    if (!data || len < 16 || memcmp(data, "YFNT", 4) != 0) return false;
    if (rd16(data + 4) != 2) return false;
    count_ = rd32(data + 8);
    size_ = data[12];
    lineH_ = data[13];
    ascent_ = data[14];
    if (16 + (size_t)count_ * 8 > len) return false;
    data_ = data;
    len_ = len;
    return true;
  }
  bool ok() const { return data_ != nullptr; }
  int lineHeight() const { return lineH_; }
  int ascent() const { return ascent_; }
  int size() const { return size_; }
  uint32_t count() const { return count_; }

  bool find(uint32_t cp, Glyph& g) const {
    if (!data_) return false;
    uint32_t lo = 0, hi = count_;
    while (lo < hi) {
      uint32_t mid = (lo + hi) / 2;
      uint32_t c = rd32(data_ + 16 + mid * 8);
      if (c == cp) {
        uint32_t off = rd32(data_ + 16 + mid * 8 + 4);
        if (off + 6 > len_) return false;
        const uint8_t* p = data_ + off;
        g.ox = (int8_t)p[0];
        g.oy = (int8_t)p[1];
        g.w = p[2];
        g.h = p[3];
        g.adv = p[4];
        g.px = p + 6;
        return true;
      }
      if (c < cp) lo = mid + 1; else hi = mid;
    }
    return false;
  }

  // 缺字（emoji 等）画成小空心方框，宽度固定
  int boxAdvance() const { return size_ * 6 / 10 + 2; }

  int advance(uint32_t cp) const {
    Glyph g;
    return find(cp, g) ? g.adv : boxAdvance();
  }

 private:
  static uint16_t rd16(const uint8_t* p) { return p[0] | (p[1] << 8); }
  static uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
  const uint8_t* data_ = nullptr;
  size_t len_ = 0;
  uint32_t count_ = 0;
  int size_ = 0, lineH_ = 0, ascent_ = 0;
};

// 从字库包里取第 idx 个字库（格式见 make_font.py）
inline bool loadFromPack(Font& f, const uint8_t* pack, size_t len, int idx) {
  if (!pack || len < 8 || memcmp(pack, "YFPK", 4) != 0) return false;
  uint32_t n = pack[4] | (pack[5] << 8) | (pack[6] << 16) | ((uint32_t)pack[7] << 24);
  if (idx < 0 || (uint32_t)idx >= n || 8 + 8 * n > len) return false;
  const uint8_t* e = pack + 8 + 8 * idx;
  uint32_t off = e[0] | (e[1] << 8) | (e[2] << 16) | ((uint32_t)e[3] << 24);
  uint32_t sz = e[4] | (e[5] << 8) | (e[6] << 16) | ((uint32_t)e[7] << 24);
  if ((size_t)off + sz > len) return false;
  return f.init(pack + off, sz);
}

// UTF-8 → 码位。非法字节当 U+FFFD（画成方框），不崩。
inline std::vector<uint32_t> decodeUtf8(const std::string& s) {
  std::vector<uint32_t> out;
  const uint8_t* p = (const uint8_t*)s.data();
  size_t n = s.size(), i = 0;
  while (i < n) {
    uint8_t c = p[i];
    uint32_t cp;
    int extra;
    if (c < 0x80) { cp = c; extra = 0; }
    else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
    else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
    else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; extra = 3; }
    else { out.push_back(0xFFFD); ++i; continue; }
    bool bad = false;
    for (int k = 1; k <= extra; ++k) {
      if (i + k >= n || (p[i + k] & 0xC0) != 0x80) { bad = true; break; }
      cp = (cp << 6) | (p[i + k] & 0x3F);
    }
    if (bad) { out.push_back(0xFFFD); ++i; continue; }
    i += extra + 1;
    if (cp == '\n' || cp == '\r' || cp == '\t') cp = ' ';
    if (cp < 0x20) continue;  // 其他控制字符丢掉
    out.push_back(cp);
  }
  // 去掉首尾空格
  while (!out.empty() && out.back() == ' ') out.pop_back();
  size_t b = 0;
  while (b < out.size() && out[b] == ' ') ++b;
  out.erase(out.begin(), out.begin() + b);
  return out;
}

struct Line {
  std::vector<uint32_t> cps;
  int width = 0;
  int y = 0;  // 基线的 y（屏幕像素）
};

inline int widthOf(const Font& f, const std::vector<uint32_t>& cps, size_t a, size_t b) {
  int w = 0;
  for (size_t i = a; i < b; ++i) w += f.advance(cps[i]);
  return w;
}

static const uint32_t ELLIPSIS = 0x2026;

inline bool isWordChar(uint32_t c) {
  return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= 0xC0 && c < 0x250) || c == '\'';
}

inline bool isOpening(uint32_t c) {
  return c == '(' || c == '[' || c == 0xFF08 || c == 0x3010 || c == 0x300A || c == 0x300C || c == 0x201C || c == 0x2018;
}

// 从 cps[start] 开始取一行，最宽 maxW。返回这一行结束的位置（不含）。
// 西文单词尽量不拆：断点落在单词中间、而这一行里有空格时，退到最后一个空格。
inline size_t takeLine(const Font& f, const std::vector<uint32_t>& cps, size_t start, int maxW) {
  int w = 0;
  size_t i = start;
  while (i < cps.size()) {
    int a = f.advance(cps[i]);
    if (w + a > maxW) break;
    w += a;
    ++i;
  }
  if (i >= cps.size() || i == start) return i == start ? start + 1 : i;  // 一个字都放不下时也至少放一个
  size_t brk = i;
  if (isWordChar(cps[i]) && isWordChar(cps[i - 1])) {
    // 断在西文单词中间：退到这个单词开头（前面是空格、中文或括号都行）
    size_t k = i;
    while (k > start + 1 && isWordChar(cps[k - 1])) --k;
    if (k > start + 1 || !isWordChar(cps[start])) brk = k;
  }
  // 行尾不留左括号、左引号
  while (brk > start + 1 && isOpening(cps[brk - 1])) --brk;
  return brk;
}

// 把 cps 截到 maxW 以内，放不下就在末尾加“…”
inline std::vector<uint32_t> fitWithEllipsis(const Font& f, const std::vector<uint32_t>& cps, size_t start, int maxW) {
  std::vector<uint32_t> out(cps.begin() + start, cps.end());
  if (widthOf(f, out, 0, out.size()) <= maxW) return out;
  int ell = f.advance(ELLIPSIS);
  int w = 0;
  size_t i = 0;
  while (i < out.size() && w + f.advance(out[i]) + ell <= maxW) w += f.advance(out[i++]);
  out.resize(i);
  while (!out.empty() && out.back() == ' ') out.pop_back();
  out.push_back(ELLIPSIS);
  return out;
}

// 圆里某条横带 [top, bottom] 能用的宽度：取离圆心更远的那条边的弦长，再两边各留 margin
inline int chordWidth(int /*cx*/, int cy, int r, int top, int bottom, int margin) {
  int dy = std::max(abs(top - cy), abs(bottom - cy));
  if (dy >= r) return 0;
  int w = (int)(2.0 * sqrt((double)r * r - (double)dy * dy)) - 2 * margin;
  return w > 0 ? w : 0;
}

struct MusicLayout {
  std::vector<Line> title;  // 1 或 2 行
  Line artist;              // 可能为空
  int top = 0, bottom = 0;  // 文字块上下边（屏幕像素）
};

// 排版：歌名（大字 f）最多 2 行、歌手（小字 fa）1 行，整体在圆心略偏上，每行按所在高度的弦长限宽，放不下用“…”。
inline MusicLayout layoutMusic(const Font& f, const Font& fa, const std::string& title, const std::string& artist,
                               int cx, int cy, int r, int margin, int gap) {
  MusicLayout L;
  std::vector<uint32_t> t = decodeUtf8(title), a = decodeUtf8(artist);
  int lh = f.lineHeight();
  int asc = f.ascent();
  int lha = fa.lineHeight();
  for (int n = 1; n <= 2; ++n) {
    int H = n * lh + (a.empty() ? 0 : gap + lha);
    int top = cy - H / 2 - lh / 6;  // 略偏上
    std::vector<Line> lines;
    size_t pos = 0;
    bool fits = true;
    for (int k = 0; k < n; ++k) {
      int y0 = top + k * lh;
      int maxW = chordWidth(cx, cy, r, y0, y0 + lh, margin);
      Line ln;
      ln.y = y0 + asc;
      if (k == n - 1) {
        size_t rest = pos;
        if (widthOf(f, t, rest, t.size()) > maxW) fits = false;
        ln.cps = fitWithEllipsis(f, t, rest, maxW);
        pos = t.size();
      } else {
        size_t end = takeLine(f, t, pos, maxW);
        ln.cps.assign(t.begin() + pos, t.begin() + end);
        while (!ln.cps.empty() && ln.cps.back() == ' ') ln.cps.pop_back();
        pos = end;
        while (pos < t.size() && t[pos] == ' ') ++pos;
      }
      ln.width = widthOf(f, ln.cps, 0, ln.cps.size());
      lines.push_back(ln);
      if (pos >= t.size()) break;
    }
    if (n == 1 && !fits) continue;  // 一行放不下，试两行
    L.title = lines;
    L.top = top;
    L.bottom = top + (int)lines.size() * lh;
    if (!a.empty()) {
      int y0 = top + (int)lines.size() * lh + gap;
      if ((int)lines.size() < n) y0 = top + n * lh + gap;
      int maxW = chordWidth(cx, cy, r, y0, y0 + lha, margin);
      L.artist.cps = fitWithEllipsis(fa, a, 0, maxW);
      L.artist.width = widthOf(fa, L.artist.cps, 0, L.artist.cps.size());
      L.artist.y = y0 + fa.ascent();
      L.bottom = y0 + lha;
    }
    break;
  }
  return L;
}

// 画一行：put(x, y, 覆盖度 0–15)。居中于 cx。
template <typename Put>
inline void drawLine(const Font& f, const Line& ln, int cx, Put put) {
  int x = cx - ln.width / 2;
  for (uint32_t cp : ln.cps) {
    Glyph g;
    if (f.find(cp, g)) {
      const int gx = x + g.ox, gy = ln.y + g.oy;
      forEachPixel(g, [&](int i, int j, int v) { put(gx + i, gy + j, v); });
      x += g.adv;
    } else {
      int bw = f.boxAdvance() - 4, bh = f.size() * 7 / 10;
      int bx = x + 2, by = ln.y - bh;
      for (int i = 0; i < bw; ++i) { put(bx + i, by, 10); put(bx + i, by + bh - 1, 10); }
      for (int j = 0; j < bh; ++j) { put(bx, by + j, 10); put(bx + bw - 1, by + j, 10); }
      x += f.boxAdvance();
    }
  }
}

}  // namespace text
