// 电脑上测 lag_comp.h + dial::Whole 的“到了才跳”：clang++ -std=c++17 -I src host/test_lag.cpp -o /tmp/test_lag && /tmp/test_lag
// 真实角度 → 传感器的 1 秒平均（同 test_move.cpp）→ MoveDetect + LagComp → 整数显示。
// 3°/秒的墙：传感器每 0.1 秒出一个数，两个数之间墙就走 0.3°，跳到 N 时最多差半度，这是出数频率的上限。
// 看两件事：1）屏上的数和真角度差多少；2）盯着屏，数字刚跳到 N 的那一刻，墙真实在几度（跳到 N 就松手，墙就停在那）。
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <functional>
#include "../src/move_detect.h"
#include "../src/lag_comp.h"
struct Whole0 {   // 以前的整数显示：差 0.6° 才变
  bool has = false;
  int v = 0;
  int update(float a) {
    if (!has || fabsf(a - v) > 0.6f) { v = (int)lroundf(a); has = true; }
    return v;
  }
};
#include "../src/dial.h"
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("失败：" __VA_ARGS__); printf("\n"); ++fails; } } while (0)

struct Stat {
  double maxErr = 0, sumErr = 0;   // 屏上的数（小数）和真角度差多少：显示满 1 秒以后
  int n = 0;
  double jumpWorst = 0, jumpSum = 0;   // 数字刚跳到 N 时，真角度离 N 多远（往调的方向为正 = 已经过了）
  int jumps = 0, backs = 0;            // 跳了几次；往回跳了几次（闪）
  double restErr = 0;                  // 停下 6 秒以后屏上的数和真角度差多少
};
// ref：拿来比的“墙真实在哪”（有人晃时是不算晃的墙位置；不给就用 truth）
static Stat run(std::function<double(double)> truth, double secs, bool comp, double stopAt, std::function<double(double)> ref = nullptr,
                unsigned seed = 1) {
  if (!ref) ref = truth;
  srand(seed);
  MoveDetect m;
  LagComp lag;
  dial::Whole w;
  Whole0 w0;
  Stat s;
  double f = truth(0);
  const double k = 0.1 / 1.1;
  int shownFor = 0, last = -999, lastDir = 0;
  for (int i = 0; i * 0.1 <= secs; ++i) {
    double t = i * 0.1;
    double avg = 0;
    for (int j = 0; j < 5; ++j) avg += truth(t - 0.08 + 0.02 * j) + ((rand() % 1000) / 1000.0 - 0.5) * 0.1;
    f += k * (avg / 5 - f);
    uint32_t now = (uint32_t)(t * 1000) + 5000;
    lag.add((float)f, now);
    m.add((float)f, now);
    bool on = m.moving || m.maybe;
    float a = comp ? lag.apply((float)f, now, on) : (float)f;
    int d = m.dir();
    int shown = comp ? w.update(a, d) : w0.update(a);
    if (on) {
      ++shownFor;
      if (shownFor > 10) { double e = fabs(a - ref(t)); s.maxErr = fmax(s.maxErr, e); s.sumErr += a - ref(t); ++s.n; }
      if (d) lastDir = d;
      if (last != -999 && shown != last) {
        if ((shown - last) * lastDir > 0) {
          double over = (ref(t) - shown) * lastDir;
          if (shownFor > 10) { s.jumpWorst = fabs(over) > fabs(s.jumpWorst) ? over : s.jumpWorst; s.jumpSum += over; ++s.jumps; }
        } else ++s.backs;
      }
    } else shownFor = 0;
    last = shown;
    if (stopAt > 0 && t > stopAt + 6) s.restErr = fmax(s.restErr, fabs(a - ref(t)));
  }
  return s;
}
static double ramp(double t, double t0, double a0, double a1, double v) {
  double d = a1 - a0, dur = fabs(d) / v;
  if (t <= t0) return a0;
  if (t >= t0 + dur) return a1;
  return a0 + d * (t - t0) / dur;
}

int main() {
  printf("匀速调 20°→40° 和 40°→20°（数字刚跳到 N 时墙在哪：+ = 已经过了 N，− = 还没到）\n");
  for (double v : {0.15, 0.27, 0.5, 1.0, 3.0}) {
    for (int up = 1; up >= 0; --up) {
      double a0 = up ? 20 : 40, a1 = up ? 40 : 20, end = 10 + 20 / v;
      auto tr = [&](double t) { return ramp(t, 10, a0, a1, v); };
      Stat o = run(tr, end + 15, false, end), c = run(tr, end + 15, true, end);
      printf("  %.2f°/秒 %s：以前 跳到 N 时差 %+.2f°（最差 %+.2f°），读数平均差 %+.2f°  |  现在 跳到 N 时差 %+.2f°（最差 %+.2f°），读数最多差 %.2f°，停后 %.2f°\n",
             v, up ? "往大" : "往小", o.jumps ? o.jumpSum / o.jumps : 0, o.jumpWorst, o.n ? o.sumErr / o.n : 0,
             c.jumps ? c.jumpSum / c.jumps : 0, c.jumpWorst, c.maxErr, c.restErr);
      CHECK(c.jumps >= 10, "%.2f°/秒：数字只跳了 %d 次", v, c.jumps);
      CHECK(fabs(c.jumpWorst) <= (v < 1.5 ? 0.15 : 0.6), "%.2f°/秒：跳到 N 时墙差了 %+.2f°", v, c.jumpWorst);
      CHECK(c.backs == 0, "%.2f°/秒：数字往回跳了 %d 次", v, c.backs);
      CHECK(c.restErr <= 0.1, "%.2f°/秒：停下以后差 %.2f°", v, c.restErr);
    }
  }
  printf("调的时候有人在晃\n");
  struct { double v, fq, A; } sw[] = {{1, 3, 2}, {0.27, 2, 0.5}, {0.27, 1, 0.3}, {0.5, 4, 1}};
  for (auto& x : sw) {
    double end = 10 + 20 / x.v;
    auto tr = [&](double t) { return ramp(t, 10, 20, 40, x.v) + x.A * sin(2 * M_PI * x.fq * t); };
    auto base = [&](double t) { return ramp(t, 10, 20, 40, x.v); };
    // 拿“不晃的墙位置”比：屏上应该跟着墙走，不跟着晃
    Stat o = run(tr, end + 15, false, 0, base), c = run(tr, end + 15, true, 0, base);
    printf("  %.2f°/秒 + %.0f Hz ±%.1f°：以前 跳到 N 时最差 %+.2f°、往回跳 %d 次  |  现在 最差 %+.2f°、往回跳 %d 次\n", x.v, x.fq, x.A, o.jumpWorst,
           o.backs, c.jumpWorst, c.backs);
    CHECK(fabs(c.jumpWorst) <= fabs(o.jumpWorst) + 0.1, "%.2f°/秒 + 晃：跳到 N 时最差 %+.2f°（以前 %+.2f°）", x.v, c.jumpWorst, o.jumpWorst);
    CHECK(c.backs <= o.backs + 1, "%.2f°/秒 + 晃：数字往回跳 %d 次（以前 %d 次）", x.v, c.backs, o.backs);
  }
  printf(fails ? "有 %d 项失败\n" : "全部通过\n", fails);
  return fails != 0;
}
