// bringup/ams_test/src/calib.h
// 角度校准：传感器读数（raw，度）→ 墙的真实角度。纯 C++，电脑上可测（host/test_calib.cpp）。
//
// 为什么只归零不够：MPU6050 两个轴各有一点零偏（几十 mg）和比例误差（1–2%），算出来的角度误差
// 不是一个常数，而是随角度慢慢变的一条曲线（K 板实测：0° 归零后，20° 时读 19.4°）。
//
// 做法：记几个“这时候墙是多少度”的点（墙停稳时读数 → 墙上的角度），点和点之间按直线插值，
// 两头用最近那一段的斜率往外延。
//   - 1 个点（归零）：只平移。
//   - 2 个点（0° + 一个常用角度，比如 20° 或 40°）：这两个角度上完全对上，中间误差很小。
//   - 3–6 个点：整个用到的范围都对上（电脑上模拟：常见零偏下 0–60° 最大误差从 ~0.7° 降到 < 0.1°）。
// 读数跨 ±180°（传感器倒着装）也没问题：所有点都按离第一个点的角度差来算。
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

namespace cal {

inline float wrap180(float d) {
  while (d > 180) d -= 360;
  while (d < -180) d += 360;
  return d;
}

struct Point {
  float raw;   // 传感器读数（度）
  float deg;   // 那时墙的真实角度（度）
};

enum Result { Added, Replaced, TooClose, Inconsistent, Full };

struct Table {
  static const int MAX = 6;
  static constexpr float MIN_GAP = 3.0f;               // 两个点至少隔这么多度，近了就换掉旧的
  static constexpr float SLOPE_MIN = 0.85f, SLOPE_MAX = 1.15f;   // 相邻两点：真实角度差 / 读数差，超出就是输错了
  uint8_t version = 1;
  uint8_t n = 0;
  Point p[MAX];   // p[0] 是基准（一般是归零那个点），其余按离基准的读数差从小到大排

  float rel(float raw) const { return wrap180(raw - p[0].raw); }

  // 读数 → 角度
  float apply(float raw) const {
    if (n == 0) return wrap180(raw);
    float d = rel(raw);
    if (n == 1) return d + p[0].deg;
    // 按 rel 排好的下标（p[0] 的 rel 是 0，但不一定是最小的）
    int idx[MAX];
    sorted(idx);
    int a, b;
    float d0 = rel(p[idx[0]].raw), dn = rel(p[idx[n - 1]].raw);
    if (d <= d0) { a = idx[0]; b = idx[1]; }
    else if (d >= dn) { a = idx[n - 2]; b = idx[n - 1]; }
    else {
      int k = 0;
      while (k + 1 < n && rel(p[idx[k + 1]].raw) < d) ++k;
      a = idx[k]; b = idx[k + 1];
    }
    float da = rel(p[a].raw), db = rel(p[b].raw);
    return p[a].deg + (d - da) * (p[b].deg - p[a].deg) / (db - da);
  }

  // 从头来：只留一个点（归零：这时墙是 deg 度，一般是 0）。重新装过传感器以后用这个
  void reset(float raw, float deg = 0) {
    n = 1;
    p[0] = {raw, deg};
  }

  // 加一个点。离已有的点不到 MIN_GAP 度就替换那个点；和相邻点算出来的斜率不对就拒绝（多半是角度输错了）
  Result add(float raw, float deg) {
    if (n == 0) { reset(raw, deg); return Added; }
    float d = rel(raw);
    for (int i = 0; i < n; ++i) {
      if (fabsf(rel(p[i].raw) - d) < MIN_GAP) {
        Table t = *this;
        t.p[i] = {raw, deg};
        if (i == 0) t.rebase();
        if (!t.consistent()) return Inconsistent;
        *this = t;
        return Replaced;
      }
    }
    if (n >= MAX) return Full;
    Table t = *this;
    t.p[t.n++] = {raw, deg};
    if (!t.consistent()) return Inconsistent;
    *this = t;
    return Added;
  }

  // 旧格式（零点 + 倍数）换成点：零点 → 0°；倍数不是 1 就再加一个 40° 的点
  void fromZeroGain(float zero, float gain) {
    reset(zero, 0);
    if (fabsf(gain - 1) > 1e-4f && gain != 0) add(wrap180(zero + 40 / gain), 40);
  }

  bool consistent() const {
    if (n < 2) return true;
    int idx[MAX];
    sorted(idx);
    for (int k = 0; k + 1 < n; ++k) {
      float dd = rel(p[idx[k + 1]].raw) - rel(p[idx[k]].raw);
      if (dd < MIN_GAP * 0.5f) return false;
      float s = (p[idx[k + 1]].deg - p[idx[k]].deg) / dd;
      if (fabsf(s) < SLOPE_MIN || fabsf(s) > SLOPE_MAX) return false;
      // 方向要一致：传感器装反（斜率为负）也行，但所有段同号
      if (k > 0) {
        float d0 = rel(p[idx[k]].raw) - rel(p[idx[k - 1]].raw);
        float s0 = (p[idx[k]].deg - p[idx[k - 1]].deg) / d0;
        if (s0 * s < 0) return false;
      }
    }
    return true;
  }

 private:
  void sorted(int* idx) const {
    for (int i = 0; i < n; ++i) idx[i] = i;
    for (int i = 1; i < n; ++i)
      for (int j = i; j > 0 && rel(p[idx[j]].raw) < rel(p[idx[j - 1]].raw); --j) {
        int t = idx[j]; idx[j] = idx[j - 1]; idx[j - 1] = t;
      }
  }
  void rebase() {}   // p[0] 换了读数以后，其余点的 rel 跟着它算，不用改
};

}  // namespace cal
