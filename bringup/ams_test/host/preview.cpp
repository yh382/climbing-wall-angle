// 电脑上预览音乐画面：读 data/font.bin，画几种歌名，输出 PGM（亮度索引 0–199）。
#include <stdio.h>
#include <vector>
#include "../src/music_view.h"
int main(int argc, char** argv) {
  FILE* f = fopen(argv[1], "rb");
  if (!f) return 1;
  std::vector<uint8_t> data;
  uint8_t tmp[65536]; size_t n;
  while ((n = fread(tmp, 1, sizeof tmp, f)) > 0) data.insert(data.end(), tmp, tmp + n);
  fclose(f);
  text::Font font;
  if (!font.init(data.data(), data.size())) { fprintf(stderr, "bad font\n"); return 1; }
  struct S { const char* t; const char* a; float p; } cases[] = {
    {"如常", "草东没有派对", 0.35f},
    {"给我一点温度（Live版）", "梁博", 0.6f},
    {"我该怎么和你告别", "半梦人乐队", 0.05f},
    {"Come Here", "Michita", 0.7f},
    {"Bloom", "Tony Anderson, Bonnie Brooksbank", 0.9f},
    {"Somewhere Only We Know (Live at the Royal Albert Hall, London, 2023 Remaster)", "Keane", 0.2f},
    {"一首名字特别特别长的中文歌曲用来测试两行之后会不会截断得好看", "某某乐队 feat. 另一位歌手", 0.5f},
    {"說好的幸福呢 😀", "周杰倫", -1},
  };
  music::Geometry g;
  int i = 0;
  for (auto& c : cases) {
    std::vector<uint8_t> buf(g.N * g.N, 0);
    auto L = text::layoutMusic(font, c.t, c.a, g.N / 2, g.N / 2, g.r, g.margin, g.gap);
    music::drawText(buf.data(), g, font, L);
    music::drawArc(buf.data(), g, c.p);
    char name[64]; snprintf(name, sizeof name, "out_%d.pgm", i++);
    FILE* o = fopen(name, "wb");
    fprintf(o, "P5\n%d %d\n199\n", g.N, g.N);
    fwrite(buf.data(), 1, buf.size(), o);
    fclose(o);
  }
  printf("%d\n", i);
}
