// bringup/ams_test/src/match.h
// 从苹果商店的搜索结果里挑和手机上正在放的那首最像的一条（纯 C++，电脑上可测）。
// 同一首歌常常出现在单曲、专辑、合辑里，封面各不相同，所以专辑名最要紧。
#pragma once
#include <string>
#include <vector>
#include "text.h"

namespace match {

struct Cand {
  std::string title, artist, album, art;
};

// 归一化：英文转小写，去掉空格和标点（中英文都算），只留字母、数字和汉字等
inline std::vector<uint32_t> norm(const std::string& s) {
  std::vector<uint32_t> out;
  for (uint32_t c : text::decodeUtf8(s)) {
    if (c >= 'A' && c <= 'Z') c += 32;
    if (c >= 0xFF21 && c <= 0xFF3A) c = c - 0xFF21 + 'a';  // 全角字母
    if (c >= 0xFF41 && c <= 0xFF5A) c = c - 0xFF41 + 'a';
    if (c >= 0xFF10 && c <= 0xFF19) c = c - 0xFF10 + '0';
    bool keep = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (c >= 0xC0 && c < 0x2000 && c != 0xD7 && c != 0xF7) ||
                (c >= 0x3040 && c < 0x3100) || (c >= 0x3400 && c < 0xA000) || (c >= 0xAC00 && c < 0xD7B0);
    if (keep) out.push_back(c);
  }
  return out;
}

// 去掉括号里的部分和“ - ”后面的部分：“Golden Brown (Remastered)”→“Golden Brown”
inline std::string base(const std::string& s) {
  std::string o = s;
  size_t p = std::string::npos;
  for (const char* cut : {" (", "(", " [", "[", "（", " - ", " – "}) {
    size_t k = o.find(cut);
    if (k != std::string::npos && k > 0 && (p == std::string::npos || k < p)) p = k;
  }
  if (p != std::string::npos) o = o.substr(0, p);
  return o;
}

inline bool contains(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {  // a 含 b
  if (b.empty() || b.size() > a.size()) return false;
  for (size_t i = 0; i + b.size() <= a.size(); ++i) {
    size_t k = 0;
    while (k < b.size() && a[i + k] == b[k]) ++k;
    if (k == b.size()) return true;
  }
  return false;
}

// 共有字符比例（简繁体不同时，相同的字也有一半左右）
inline float overlap(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
  if (a.empty() || b.empty()) return 0;
  size_t hit = 0;
  std::vector<bool> used(b.size(), false);
  for (uint32_t c : a)
    for (size_t j = 0; j < b.size(); ++j)
      if (!used[j] && b[j] == c) { used[j] = true; ++hit; break; }
  return (float)hit / (float)std::max(a.size(), b.size());
}

// 0 = 不像；越大越像
inline int sim(const std::string& want, const std::string& got) {
  auto w = norm(want), g = norm(got);
  if (w.empty() || g.empty()) return 0;
  if (w == g) return 4;
  auto wb = norm(base(want)), gb = norm(base(got));
  if (!wb.empty() && wb == gb) return 3;
  if ((!wb.empty() && contains(g, wb)) || (!gb.empty() && contains(w, gb))) return 2;
  // 去掉括号后一半以上的字相同（简繁体不同的同一首歌）
  if (overlap(wb.empty() ? w : wb, gb.empty() ? g : gb) >= 0.5f) return 2;
  if (overlap(w, g) >= 0.5f) return 1;
  return 0;
}

// 挑最好的一条；返回下标，没有可信的返回 -1。
// 必须：歌手像、歌名像。专辑知道的话，专辑对得上的优先。
// albumOnly = true 时是按专辑搜的结果（没有歌名），只看专辑和歌手。
inline int pick(const std::vector<Cand>& cs, const std::string& title, const std::string& artist,
                const std::string& album, bool albumOnly, int* albumScoreOut = nullptr) {
  int best = -1, bestScore = -1, bestAlbum = 0;
  for (size_t i = 0; i < cs.size(); ++i) {
    const Cand& c = cs[i];
    if (c.art.empty()) continue;
    int a = sim(artist, c.artist);
    if (a == 0) continue;
    int al = album.empty() ? 0 : sim(album, c.album);
    int t = 0;
    if (albumOnly) {
      if (al < 2) continue;
    } else {
      t = sim(title, c.title);
      if (t < 2) continue;
    }
    int score = al * 100 + t * 10 + a;
    if (score > bestScore) { bestScore = score; best = (int)i; bestAlbum = al; }
  }
  if (albumScoreOut) *albumScoreOut = bestAlbum;
  return best;
}

}  // namespace match
