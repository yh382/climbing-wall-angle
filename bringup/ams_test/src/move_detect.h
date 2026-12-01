// bringup/ams_test/src/move_detect.h
// 判断“墙在调角度”（不是有人发力晃 / 压弯）。纯 C++，电脑上可测（host/test_move.cpp）。
// 喂的是传感器发来的角度（已经过 1 秒平均，约 10 Hz）。
// 开始算“在调”要同时满足：
//   1. 离停下时的位置超过 START_DEG（1.0°）；
//   2. 最近连着四段（每段 0.8 秒，共 3.2 秒；每个点取它之前 1 秒的平均，残留的晃动再压一遍），每段都朝同一个方向变了 STEP_DEG（0.1°）以上
//      ——最慢 0.125°/秒也算（spray wall 实测约 0.27°/秒；原来要 0.33°/秒以上，慢的墙一直认不出来）；
//   3. 最近一段不比第二、三段慢太多（≥ 0.7 倍）——匀速才算。
// 有人挂上去压弯墙：角度一下子偏过去然后停住，滤过以后是一条越来越慢的曲线，最近一段只有两段前的三成，第 3 条不满足；
// 来回晃：方向一直在换，第 2 条不满足。真的在调：匀速往一个方向变，3–9 秒内算上（越慢越晚：0.27°/秒约 5.5 秒）。
// 算上以后：最近 3 秒变得少于 0.25° 就算停下。
// 停着的时候，4 秒内几乎不变（< 0.2°）就把停下的位置更新为当前值（慢慢的漂移不会越攒越多）。
#pragma once
#include <math.h>
#include <stdint.h>

struct MoveDetect {
  static constexpr float START_DEG = 1.0f, STEP_DEG = 0.1f, RATIO = 0.7f, STOP_DEG = 0.25f, REST_DEG = 0.2f;
  static constexpr uint32_t SEG_MS = 800, STOP_MS = 3000, WIN_MS = 1000, REST_MS = 4000;
  static const int NSEG = 4;   // 看最近几段
  static const int N = 120;   // 约 12 秒的历史
  // “先亮”：离停的位置 > EARLY_DEG，并且最近两段（每段 EARLY_SEG_MS，每点往前 EARLY_WIN_MS 平均）都朝同一个方向变了 > EARLY_STEP
  // → 先把角度画面亮出来（maybe）；之后按上面的严格条件确认。CONFIRM_MS 内没确认、或者已经不动了（CANCEL_MS 内变得 < CANCEL_DEG）、
  // 或者方向反了 → 取消（多半是有人发力压了墙），马上淡出；取消后 COOLDOWN_MS 内不再“先亮”（免得墙弹回来又闪一次）。
  static constexpr float EARLY_DEG = 0.2f, EARLY_STEP = 0.025f, CANCEL_DEG = 0.12f;
  static constexpr uint32_t EARLY_SEG_MS = 250, EARLY_WIN_MS = 250, CONFIRM_MS = 7000, CANCEL_MS = 1500, COOLDOWN_MS = 4000;
  // 信号差、包断断续续时严格确认可能一直凑不齐数。到了 CONFIRM_MS 还没确认，但最近 PROG_MS 一直朝同一个方向走了 > PROG_DEG，
  // 就接着亮（有人压墙是压下去就不动了，不会一直往一个方向走）。这样先亮了很久、离停的位置也超过 START_DEG 以后才停，
  // 就当成真的调完了（返回 −1，像确认过的一样再亮几秒），不是“取消”。
  static constexpr uint32_t PROG_MS = 3000;
  static constexpr float PROG_DEG = 0.3f;

  float hist[N];
  uint32_t histMs[N];
  int head = 0, count = 0;
  float ref = 0;   // 停下时的位置
  bool has = false, moving = false, maybe = false;
  uint32_t startMs = 0, maybeMs = 0, cancelMs = 0;
  float maybeSign = 0;

  void reset() { count = 0; has = false; moving = false; maybe = false; cancelMs = 0; }

  // 在调的方向：+1 往大、−1 往小，没在调 0
  int dir() const {
    if (maybe) return maybeSign > 0 ? 1 : -1;
    if (moving && count) return hist[(head - 1 + N) % N] - ref > 0 ? 1 : -1;
    return 0;
  }

  // now 毫秒以前最近的一个读数（找不到返回 false）
  bool at(uint32_t now, uint32_t ago, float& v) const {
    for (int i = 0; i < count; ++i) {
      int k = (head - 1 - i + N) % N;
      if ((int32_t)(now - histMs[k]) >= (int32_t)ago) { v = hist[k]; return true; }
    }
    return false;
  }

  // now - ago 往前 WIN_MS 内读数的平均（再压一遍残留的晃动；数不够返回 false）
  bool avgAt(uint32_t now, uint32_t ago, float& v, uint32_t win = WIN_MS) const {
    float sum = 0;
    int n = 0;
    bool reached = false;
    for (int i = 0; i < count; ++i) {
      int k = (head - 1 - i + N) % N;
      int32_t dt = (int32_t)(now - histMs[k]);
      if (dt < (int32_t)ago) continue;
      if (dt >= (int32_t)(ago + win)) { reached = true; break; }
      sum += hist[k];
      ++n;
    }
    if (!reached || !n) return false;
    v = sum / n;
    return true;
  }

  // 返回 2 = 先亮（可能在调），1 = 确认在调，-1 = 停下（确认过的，或先亮了一直走、没凑齐数确认），-2 = 取消（先亮了但其实没在调），0 = 没变化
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

    if (maybe) {   // 先亮了：等确认，或者取消
      float x;
      float y;   // 不动了：最近一段和 CANCEL_MS 以前那一段（各自平均，压掉晃动）差不到 CANCEL_DEG
      bool stopped = (int32_t)(now - maybeMs) > (int32_t)CANCEL_MS && avgAt(now, 0, x, EARLY_WIN_MS) &&
                     avgAt(now, CANCEL_MS, y, EARLY_WIN_MS) && fabsf(x - y) < CANCEL_DEG;
      bool reversed = (raw - ref) * maybeSign < 0;
      if (strict(raw, now)) { maybe = false; moving = true; startMs = now; return 1; }
      bool late = (int32_t)(now - maybeMs) > (int32_t)CONFIRM_MS;
      if (late && !stopped && !reversed && at(now, PROG_MS, x) && maybeSign * (raw - x) > PROG_DEG) return 0;   // 还在往一个方向走：接着亮
      if (stopped || reversed || late) {
        bool done = late && !reversed && fabsf(raw - ref) > START_DEG;   // 一直走了 7 秒多、走了 1° 以上：是真的调了
        maybe = false; ref = raw;
        if (done) return -1;
        cancelMs = now; return -2;
      }
      return 0;
    }
    if (strict(raw, now)) { moving = true; startMs = now; return 1; }
    if (early(raw, now)) { maybe = true; maybeMs = now; maybeSign = raw - ref > 0 ? 1.f : -1.f; return 2; }
    float e;
    if (at(now, REST_MS, e) && fabsf(raw - e) < REST_DEG) ref = raw;   // 停稳了：跟上慢漂移
    return 0;
  }

  bool early(float raw, uint32_t now) const {
    if (cancelMs && (int32_t)(now - cancelMs) < (int32_t)COOLDOWN_MS) return false;
    float off = raw - ref;
    if (fabsf(off) <= EARLY_DEG) return false;
    float a, b, c;
    if (!avgAt(now, 0, a, EARLY_WIN_MS) || !avgAt(now, EARLY_SEG_MS, b, EARLY_WIN_MS) || !avgAt(now, 2 * EARLY_SEG_MS, c, EARLY_WIN_MS)) return false;
    float sg = off > 0 ? 1.f : -1.f;
    return sg * (a - b) > EARLY_STEP && sg * (b - c) > EARLY_STEP;
  }

  bool strict(float raw, uint32_t now) const {
    float v[NSEG + 1];   // v[k]：k 段以前那一刻（往前 WIN_MS 平均）
    for (int k = 0; k <= NSEG; ++k)
      if (!avgAt(now, k * SEG_MS, v[k])) return false;
    float off = raw - ref;
    float sg = off > 0 ? 1.0f : -1.0f;
    float seg[NSEG];   // 从最近一段往前数，每段朝 off 方向变了多少
    bool allUp = true;
    for (int k = 0; k < NSEG; ++k) { seg[k] = sg * (v[k] - v[k + 1]); if (seg[k] <= STEP_DEG) allUp = false; }
    float peak = 0;
    for (int k = 1; k < NSEG && k <= 2; ++k) peak = seg[k] > peak ? seg[k] : peak;
    return fabsf(off) > START_DEG && allUp && seg[0] >= RATIO * peak;
  }
};
