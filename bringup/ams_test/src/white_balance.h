// bringup/ams_test/src/white_balance.h
// 整块屏的白平衡：屏本身偏冷（白点偏蓝），所有往帧缓冲写颜色的地方最后乘上这组增益（×256 定点）。
// 画面代码里的颜色都按电脑上的效果图来写，屏幕上的差别只在这里补。
#pragma once
#include <stdint.h>

namespace wb {
inline int R = 256, G = 256, B = 256;
inline void set(float r, float g, float b) {
  R = (int)(r * 256 + 0.5f);
  G = (int)(g * 256 + 0.5f);
  B = (int)(b * 256 + 0.5f);
}
}  // namespace wb
