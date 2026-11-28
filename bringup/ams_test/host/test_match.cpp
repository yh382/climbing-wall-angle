// 电脑上测封面挑选：数据来自 2026-11-26 实测的苹果商店搜索结果
#include <stdio.h>
#include "../src/match.h"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)
int main() {
  using match::Cand;
  std::vector<Cand> golden = {
    {"Golden Brown", "The Stranglers", "Golden Brown - Single", "u0"},
    {"Golden Brown (Slowed Down Version)", "The Stranglers", "Golden Brown - Single", "u1"},
    {"Golden Brown", "The Stranglers", "La folie", "u2"},
    {"Golden Brown", "The Stranglers", "The Best Ever Time to Relax", "u3"},
    {"Golden", "Harry Styles", "Fine Line", "u4"},
  };
  CHECK(match::pick(golden, "Golden Brown", "The Stranglers", "La Folie", false) == 2);   // 专辑对上的那条
  CHECK(match::pick(golden, "Golden Brown", "The Stranglers", "", false) == 0);           // 不知道专辑：第一条
  CHECK(match::pick(golden, "Golden", "Harry Styles", "Fine Line", false) == 4);
  CHECK(match::pick(golden, "Watermelon Sugar", "Harry Styles", "", false) == -1);       // 歌名不像：不要
  std::vector<Cand> ghost = {
    {"Time Go", "Caught a Ghost", "Human Nature", "a"},
    {"Ghost", "Ava Max", "Diamonds & Dancefloors", "b"},
  };
  CHECK(match::pick(ghost, "Time Go", "Caught A Ghost", "Human Nature", false) == 0);    // 大小写
  CHECK(match::pick(ghost, "Time Go", "Someone Else", "", false) == -1);                 // 歌手不对：不要
  std::vector<Cand> cd = {{"如常", "草東沒有派對", "瓦合", "x"}};
  CHECK(match::pick(cd, "如常", "草东没有派对", "瓦合", false) == 0);                     // 简繁体
  std::vector<Cand> lb = {{"給我一點溫度", "梁博", "給我一點溫度 - Single", "y"}};
  CHECK(match::pick(lb, "给我一点温度（Live版）", "梁博", "", false) == 0);                // 括号 + 简繁
  CHECK(match::sim("Confirmation (SSBD)", "Confirmation") >= 2);
  CHECK(match::base("Golden Brown (Remastered 2001)") == "Golden Brown");
  std::vector<Cand> albums = {{"", "The Stranglers", "La folie", "z"}};
  CHECK(match::pick(albums, "", "The Stranglers", "La Folie", true) == 0);
  printf("%s（%d 个失败）\n", fails ? "有失败" : "全部通过", fails);
  return fails ? 1 : 0;
}
