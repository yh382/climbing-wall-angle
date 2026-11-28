// bringup/ams_test/src/gesture.h
// 把按下/抬起的点变成手势：轻点、左滑、右滑、长按。纯 C++，电脑上可测。
#pragma once
#include <stdint.h>
#include <stdlib.h>

namespace gesture {

enum class G { None, Tap, SwipeLeft, SwipeRight, LongPress };

struct Recognizer {
  int tapMove = 25;          // 轻点：移动不超过这么多像素
  uint32_t tapMs = 450;      // 轻点：按下不超过这么久
  int swipeMin = 70;         // 滑动：横向至少这么多像素
  uint32_t swipeMs = 900;    // 滑动：这么久之内完成
  uint32_t longMs = 1500;    // 长按：按住不动这么久（按住期间触发一次）
  uint32_t lostMs = 160;     // 按着时这么久没新数据，当作已经抬起（轮询 40 ms 一次）

  bool down = false, longFired = false;
  int x0 = 0, y0 = 0, x = 0, y = 0;
  uint32_t t0 = 0, last = 0;

  // 有新触摸数据时调用
  G feed(bool pressed, int px, int py, uint32_t now) {
    last = now;
    if (pressed) {
      if (!down) { down = true; longFired = false; x0 = x = px; y0 = y = py; t0 = now; return G::None; }
      x = px; y = py;
      return checkLong(now);
    }
    return release(now);
  }
  // 每次循环都调用（处理长按、丢失抬起）
  G tick(uint32_t now) {
    if (!down) return G::None;
    if (now - last > lostMs) return release(now);
    return checkLong(now);
  }

 private:
  G checkLong(uint32_t now) {
    if (!longFired && now - t0 >= longMs && abs(x - x0) <= tapMove && abs(y - y0) <= tapMove) {
      longFired = true;
      return G::LongPress;
    }
    return G::None;
  }
  G release(uint32_t now) {
    if (!down) return G::None;
    down = false;
    if (longFired) return G::None;
    int dx = x - x0, dy = y - y0;
    uint32_t dt = now - t0;
    if (abs(dx) >= swipeMin && abs(dx) * 2 >= abs(dy) * 3 && dt <= swipeMs) return dx < 0 ? G::SwipeLeft : G::SwipeRight;
    if (abs(dx) <= tapMove && abs(dy) <= tapMove && dt <= tapMs) return G::Tap;
    return G::None;
  }
};

}  // namespace gesture
