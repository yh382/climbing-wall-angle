// bringup/sensor_sim/src/tilt.h
// 加速度 → 角度（PLAN.md 第 2 步 TiltFilter），纯 C++，电脑上可测（host/test_tilt.cpp）。
// 板面垂直于墙的转轴，只用板面内两个轴：raw = atan2(x, y)（度）；z 只用来查装没装错。
// 50 Hz 喂入；|g| 不在 0.7–1.3 的样本丢掉；每 5 个样本出一次（10 Hz）：没丢的取平均（平均向量，不平均角度），
// 再过时间常数 1 秒的一阶低通；5 个全丢就不输出；低通后 x²+y² < 0.25（重力大半在 z 上 = 装错面）不输出。
#pragma once
#include <math.h>

struct TiltFilter {
  float sx = 0, sy = 0, sz = 0, lx = 0, ly = 0, lz = 0;
  int n = 0, cnt = 0;
  bool init = false;

  bool add(float x, float y, float z, float& rawDeg) {
    float m = sqrtf(x * x + y * y + z * z);
    if (m >= 0.7f && m <= 1.3f) { sx += x; sy += y; sz += z; ++n; }
    if (++cnt < 5) return false;
    cnt = 0;
    if (!n) return false;
    float ax = sx / n, ay = sy / n, az = sz / n;
    sx = sy = sz = 0;
    n = 0;
    const float k = 0.1f / (1.0f + 0.1f);   // 每 0.1 秒一次，时间常数 1 秒
    if (!init) { lx = ax; ly = ay; lz = az; init = true; }
    else { lx += k * (ax - lx); ly += k * (ay - ly); lz += k * (az - lz); }
    if (lx * lx + ly * ly < 0.25f) return false;
    rawDeg = atan2f(lx, ly) * 57.29578f;
    return true;
  }
};
