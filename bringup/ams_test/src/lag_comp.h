// bringup/ams_test/src/lag_comp.h
// 补传感器的滞后。纯 C++，电脑上可测（host/test_lag.cpp）。
// 传感器（sensor_sim/src/tilt.h）把角度做了时间常数 1 秒的平均：y 追真角度 x，dy/dt = (x − y) / τ。
// 反过来 x = y + τ·dy/dt：用最近 0.6 秒读数拟一条直线求斜率，就能算回真角度。
// 墙匀速 0.27°/秒时，平均后的读数比真的慢 0.27°；补了以后差 0.03° 左右。
// 只在墙在调的时候补（MoveDetect 先亮 / 确认）：停着时斜率只剩噪声和晃动，补了反而把它放大。
#pragma once
#include <math.h>
#include <stdint.h>

struct LagComp {
  static constexpr float TAU = 1.0f;         // 要和传感器 tilt.h 的时间常数一致
  static constexpr uint32_t FIT_MS = 600;    // 拟直线用最近多久的读数
  static constexpr float MAX_DEG = 4.0f;     // 最多补这么多（有人猛晃时别补飞了；3°/秒的墙也够）
  static const int N = 16;                   // 10 Hz 出数，16 个够 0.6 秒

  float v[N];
  uint32_t t[N];
  int head = 0, count = 0;

  void reset() { count = 0; }
  void add(float raw, uint32_t now) {
    v[head] = raw;
    t[head] = now;
    head = (head + 1) % N;
    if (count < N) ++count;
  }
  // 最近 FIT_MS 内读数的斜率（°/秒）；点不够返回 0
  float slope(uint32_t now) const {
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    int n = 0;
    for (int i = 0; i < count; ++i) {
      int k = (head - 1 - i + N) % N;
      int32_t dt = (int32_t)(now - t[k]);
      if (dt > (int32_t)FIT_MS) break;
      double x = -dt / 1000.0, y = v[k];
      sx += x; sy += y; sxx += x * x; sxy += x * y; ++n;
    }
    if (n < 4) return 0;
    double d = n * sxx - sx * sx;
    return d > 1e-9 ? (float)((n * sxy - sx * sy) / d) : 0;
  }
  // 补过的读数：on（墙在调）时 raw + τ·斜率，否则原样
  float apply(float raw, uint32_t now, bool on) const {
    if (!on) return raw;
    float c = TAU * slope(now);
    if (c > MAX_DEG) c = MAX_DEG;
    if (c < -MAX_DEG) c = -MAX_DEG;
    return raw + c;
  }
};
