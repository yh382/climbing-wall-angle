// bringup/ams_test/src/move_detect.h
// 判断“墙在调角度”（不是有人发力晃 / 压弯）。纯 C++，电脑上可测（host/test_move.cpp）。
// 喂的是传感器发来的角度（已经过 1 秒平均，约 10 Hz）。
// 开始算“在调”要同时满足：
//   1. 离停下时的位置超过 START_DEG（1.5°）；
//   2. 最近连着四段（每段 0.6 秒，共 2.4 秒；每个点取它之前 0.7 秒的平均，残留的晃动再压一遍），每段都朝同一个方向变了 STEP_DEG（0.2°）以上；
//   3. 最近一段不比第二、三段慢太多（≥ 0.7 倍）——匀速才算。
// 有人挂上去压弯墙：角度一下子偏过去然后停住，滤过以后是一条越来越慢的曲线，最近一段只有两段前的三成，第 3 条不满足；
// 来回晃：方向一直在换，第 2 条不满足。真的在调：匀速往一个方向变，2–5 秒内算上（越慢越晚）。
// 算上以后：最近 1.5 秒变得少于 0.3° 就算停下。
// 停着的时候，2 秒内几乎不变（< 0.2°）就把停下的位置更新为当前值（慢慢的漂移不会越攒越多）。
#pragma once
#include <math.h>
#include <stdint.h>

struct MoveDetect {
  static constexpr float START_DEG = 1.5f, STEP_DEG = 0.2f, RATIO = 0.7f, STOP_DEG = 0.3f, REST_DEG = 0.2f;
  static constexpr uint32_t SEG_MS = 600, STOP_MS = 1500, WIN_MS = 700;
  static const int N = 48;   // 约 4.8 秒的历史

  float hist[N];
  uint32_t histMs[N];
  int head = 0, count = 0;
  float ref = 0;   // 停下时的位置
  bool has = false, moving = false;
  uint32_t startMs = 0;

  void reset() { count = 0; has = false; moving = false; }

  // now 毫秒以前最近的一个读数（找不到返回 false）
  bool at(uint32_t now, uint32_t ago, float& v) const {
    for (int i = 0; i < count; ++i) {
      int k = (head - 1 - i + N) % N;
      if ((int32_t)(now - histMs[k]) >= (int32_t)ago) { v = hist[k]; return true; }
    }
    return false;
  }

  // now - ago 往前 WIN_MS 内读数的平均（再压一遍残留的晃动；数不够返回 false）
  bool avgAt(uint32_t now, uint32_t ago, float& v) const {
    float sum = 0;
    int n = 0;
    bool reached = false;
    for (int i = 0; i < count; ++i) {
      int k = (head - 1 - i + N) % N;
      int32_t dt = (int32_t)(now - histMs[k]);
      if (dt < (int32_t)ago) continue;
      if (dt >= (int32_t)(ago + WIN_MS)) { reached = true; break; }
      sum += hist[k];
      ++n;
    }
    if (!reached || !n) return false;
    v = sum / n;
    return true;
  }

  // 返回 1 = 刚开始动，-1 = 刚停下，0 = 没变化
  int add(float raw, uint32_t now) {
    hist[head] = raw;
    histMs[head] = now;
    head = (head + 1) % N;
    if (count < N) ++count;
    if (!has) { has = true; ref = raw; return 0; }

    if (moving) {
      float x;
      if ((int32_t)(now - startMs) > (int32_t)STOP_MS && at(now, STOP_MS, x) && fabsf(raw - x) < STOP_DEG) {
        moving = false;
        ref = raw;
        return -1;
      }
      return 0;
    }

    float a, b, c, d, g;
    bool full = avgAt(now, 0, a) && avgAt(now, SEG_MS, b) && avgAt(now, 2 * SEG_MS, c) && avgAt(now, 3 * SEG_MS, d) &&
                avgAt(now, 4 * SEG_MS, g);
    if (!full) return 0;
    float off = raw - ref;
    float s = off > 0 ? 1.0f : -1.0f;
    float s1 = s * (a - b), s2 = s * (b - c), s3 = s * (c - d), s4 = s * (d - g);   // 从最近一段往前数
    float peak = s2 > s3 ? s2 : s3;
    if (fabsf(off) > START_DEG && s1 > STEP_DEG && s2 > STEP_DEG && s3 > STEP_DEG && s4 > STEP_DEG && s1 >= RATIO * peak) {
      moving = true;
      startMs = now;
      return 1;
    }
    float e;
    if (at(now, 2000, e) && fabsf(raw - e) < REST_DEG) ref = raw;   // 停稳了：跟上慢漂移
    return 0;
  }
};
