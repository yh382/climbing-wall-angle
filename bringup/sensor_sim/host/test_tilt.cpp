// 电脑上测 tilt.h：clang++ -std=c++17 host/test_tilt.cpp -o /tmp/test_tilt && /tmp/test_tilt
#include <stdio.h>
#include "../src/tilt.h"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("失败：%s（第 %d 行）\n", #c, __LINE__); ++fails; } } while (0)
int main() {
  for (int d = 0; d <= 60; d += 5) {   // 静止每 5°，误差 ≤ 0.1°
    TiltFilter f;
    float r = 0, a = d / 57.29578f;
    bool got = false;
    for (int i = 0; i < 500; ++i) got |= f.add(sinf(a), cosf(a), 0.05f, r);
    CHECK(got && fabsf(r - d) <= 0.1f);
  }
  {   // |g| 为 0 或 2 g、重力全在 z 上：都不输出
    TiltFilter f; float r; bool got = false;
    for (int i = 0; i < 200; ++i) got |= f.add(0, 0, 0, r);
    for (int i = 0; i < 200; ++i) got |= f.add(0, 2, 0, r);
    for (int i = 0; i < 200; ++i) got |= f.add(0, 0, 1, r);
    CHECK(!got);
  }
  {   // 10 Hz 出数（每 5 个样本一次）
    TiltFilter f; float r; int outs = 0;
    for (int i = 0; i < 50; ++i) outs += f.add(0.3f, 0.95f, 0, r);
    CHECK(outs == 10);
  }
  printf(fails ? "有 %d 项失败\n" : "全部通过\n", fails);
  return fails != 0;
}
