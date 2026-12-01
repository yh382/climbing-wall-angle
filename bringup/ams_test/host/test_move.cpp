// 电脑上测 move_detect.h：clang++ -std=c++17 host/test_move.cpp -o /tmp/test_move && /tmp/test_move
// 真实角度 → 传感器的 1 秒平均（时间常数 1 秒，10 Hz 出数）→ MoveDetect
#include <stdio.h>
#include <stdlib.h>
#include <functional>
#ifndef SENSOR_TAU
#define SENSOR_TAU 1.0   // 传感器 tilt.h 的平均时间常数（秒）
#endif
#include "../src/move_detect.h"
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("失败：" __VA_ARGS__); printf("\n"); ++fails; } } while (0)

struct Result { int starts = 0, stops = 0, earlies = 0, cancels = 0; double firstStart = -1, lastStop = -1, firstEarly = -1, earlyAt = -1, maxFlash = 0; };
// truth(t 秒) → 角度；跑 secs 秒
static std::function<bool(double)> lost;   // lost(t) 为真：这个包丢了（模拟信号差）
static Result run(std::function<double(double)> truth, double secs, unsigned seed = 1) {
  srand(seed);
  MoveDetect m;
  Result r;
  double f = truth(0);
  const double k = 0.1 / (SENSOR_TAU + 0.1);   // 传感器的平均（一阶低通，时间常数 SENSOR_TAU 秒，10 Hz 出数）
  for (int i = 0; i * 0.1 <= secs; ++i) {
    double t = i * 0.1;
    double avg = 0;   // 50 Hz 的 5 个样本平均
    for (int j = 0; j < 5; ++j) avg += truth(t - 0.08 + 0.02 * j) + ((rand() % 1000) / 1000.0 - 0.5) * 0.1;
    f += k * (avg / 5 - f);
    if (lost && lost(t)) continue;
    int e = m.add((float)f, (uint32_t)(t * 1000) + 5000);
    if (e == 1) { ++r.starts; if (r.firstStart < 0) r.firstStart = t; }
    if (e == 2) { ++r.earlies; r.earlyAt = t; if (r.firstEarly < 0) r.firstEarly = t; }
    if (e == -2) { ++r.cancels; if (t - r.earlyAt > r.maxFlash) r.maxFlash = t - r.earlyAt; }
    if (e == -1) { ++r.stops; r.lastStop = t; }
  }
  return r;
}
static double ramp(double t, double t0, double a0, double a1, double v) {
  double d = a1 - a0, dur = fabs(d) / v;
  if (t <= t0) return a0;
  if (t >= t0 + dur) return a1;
  return a0 + d * (t - t0) / dur;
}

int main() {
  {   // 来回晃：3 Hz ±2°、1 Hz ±3°、0.3 Hz ±1.5°，各 10 分钟
    double fq[] = {3, 1, 0.3}, amp[] = {2, 3, 1.5};
    for (int i = 0; i < 3; ++i) {
      Result r = run([&](double t) { return 30 + amp[i] * sin(2 * M_PI * fq[i] * t); }, 600);
      CHECK(r.starts == 0, "%.1f Hz ±%.1f° 晃动被当成在调（%d 次）", fq[i], amp[i], r.starts);
    }
  }
  {   // 有人挂上去压弯：突然偏 2°，挂 5 秒松开，反复 50 次
    for (double D : {2.0, -2.0, 4.0, -6.0}) {   // 不管压弯多少度
      Result r = run([&](double t) { double p = fmod(t, 12); return 30 + (p > 2 && p < 7 ? D : 0.0); }, 600);
      CHECK(r.starts == 0, "压弯 %.0f° 被当成在调（%d 次）", D, r.starts);
    }
    {   // 慢慢使劲：1 秒内压弯 3°，挂住
      Result r = run([](double t) { double p = fmod(t, 12); return 30 + (p < 2 ? 0 : p < 3 ? 3 * (p - 2) : p < 7 ? 3 : 0); }, 600);
      CHECK(r.starts == 0, "1 秒内慢慢压弯 3° 被当成在调（%d 次）", r.starts);
    }
    Result r2 = run([](double t) { double p = fmod(t, 12); return 30 - (p > 2 && p < 7 ? 2.0 : 0.0) + 0.8 * sin(2 * M_PI * 2 * t); }, 600);
    CHECK(r2.starts == 0, "压弯 2° 加晃动被当成在调（%d 次）", r2.starts);
  }
  {   // 随机：压弯 0.5–3°（正反都有），0–1 秒压下去，挂 2–8 秒，同时 1–5 Hz 晃 ±0–1°（真墙被人压弯一般不到 1–2°）；200 组 × 1 分钟
    int bad = 0, flashes = 0;
    double worstFlash = 0;
    srand(7);
    for (int n = 0; n < 200; ++n) {
      double D = (0.5 + 2.5 * (rand() % 1000) / 1000.0) * (rand() & 1 ? 1 : -1), up = 1.0 * (rand() % 1000) / 1000.0,
             hold = 2 + 6 * (rand() % 1000) / 1000.0, fq = 1 + 4 * (rand() % 1000) / 1000.0, A = 1.0 * (rand() % 1000) / 1000.0;
      Result r = run([&](double t) {
        double p = fmod(t, hold + 6), x = p < 2 ? 0 : p < 2 + up ? (p - 2) / (up > 0 ? up : 1) : p < 2 + up + hold ? 1 : 0;
        return 30 + D * x + A * sin(2 * M_PI * fq * t);
      }, 60, n + 11);
      flashes += r.cancels;
      if (r.maxFlash > worstFlash) worstFlash = r.maxFlash;
      if (r.starts) { ++bad; if (bad <= 3) printf("  误判：压弯 %.1f°，%.1f 秒压下去，晃 %.1f Hz ±%.1f°\n", D, up, fq, A); }
    }
    CHECK(bad == 0, "随机压弯 200 组里误判 %d 组", bad);
    printf("  随机压弯 200 组（每组 1 分钟，反复压）：先亮又取消共 %d 次，最长亮 %.1f 秒\n", flashes, worstFlash);
    CHECK(worstFlash <= 6.0, "压弯时先亮最长 %.1f 秒（> 6 秒）", worstFlash);
  }
  {   // 慢慢漂：0.05°/秒，10 分钟漂 30°
    Result r = run([](double t) { return 10 + 0.05 * t; }, 600);
    CHECK(r.starts == 0, "慢漂被当成在调（%d 次）", r.starts);
  }
  {   // 真的在调：各种速度，20° → 40°，第 10 秒开始
    double vs[] = {0.15, 0.27, 0.5, 1, 3};      // spray wall 实测约 0.27°/秒
    double limit[] = {14, 8, 6, 5, 4};
    for (int i = 0; i < 5; ++i) {
      double v = vs[i];
      Result r = run([&](double t) { return ramp(t, 10, 20, 40, v); }, 10 + 20 / v + 15);
      double end = 10 + 20 / v;
      CHECK(r.starts == 1 && r.firstStart - 10 <= limit[i], "%.1f°/秒：开始 %d 次，第一次在开动后 %.1f 秒（要 ≤ %.0f 秒）", v, r.starts,
            r.firstStart - 10, limit[i]);
      CHECK(r.stops == 1 && r.lastStop > end && r.lastStop - end < 8, "%.1f°/秒：停下 %d 次，停后 %.1f 秒才判停", v, r.stops, r.lastStop - end);
      printf("  %.2f°/秒：开动后 %.1f 秒先亮，%.1f 秒确认，停后 %.1f 秒判停\n", v, r.firstEarly - 10, r.firstStart - 10, r.lastStop - end);
      double early = r.firstEarly >= 0 ? r.firstEarly : r.firstStart;
      CHECK(early - 10 <= (v < 0.2 ? 5.5 : v < 0.4 ? 3.5 : 2.5), "%.2f°/秒：开动后 %.1f 秒才亮（太慢）", v, early - 10);
      CHECK(r.cancels == 0, "%.2f°/秒：真的在调却取消了 %d 次（画面会闪）", v, r.cancels);
    }
    // 信号差（屏 1 实测）：随机丢一半包，还有 2–5 秒整段收不到；0.27 / 0.32 / 1°/秒都要一直亮到停（不能中途取消）
    for (double v : {0.27, 0.32, 1.0}) {
      for (unsigned sd = 1; sd <= 20; ++sd) {
        srand(sd * 97);
        double gaps[8][2];
        for (int g = 0; g < 8; ++g) { double a = 10 + (20 / v) * (rand() % 1000) / 1000.0; gaps[g][0] = a; gaps[g][1] = a + 2 + 3 * (rand() % 1000) / 1000.0; }
        unsigned st = sd * 13;
        lost = [&, st](double t) mutable {
          for (auto& g : gaps) if (t >= g[0] && t < g[1]) return true;
          st = st * 1103515245u + 12345u;
          return (st >> 16) % 2 == 0;
        };
        Result r = run([&](double t) { return ramp(t, 10, 20, 40, v); }, 10 + 20 / v + 15, sd);
        lost = nullptr;
        CHECK(r.cancels == 0 && r.stops >= 1, "信号差 %.2f°/秒（第 %u 组）：取消 %d 次、停下 %d 次", v, sd, r.cancels, r.stops);
      }
    }
    // 调的时候有人在晃：1°/秒 + 3 Hz ±2°
    Result r = run([](double t) { return ramp(t, 10, 20, 40, 1) + 2 * sin(2 * M_PI * 3 * t); }, 50);
    CHECK(r.starts == 1 && r.stops == 1, "调的时候有人晃：开始 %d 次、停下 %d 次", r.starts, r.stops);
  }
  printf(fails ? "有 %d 项失败\n" : "全部通过\n", fails);
  return fails != 0;
}
