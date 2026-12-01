// bringup/ams_test/src/settings_view.h
// 设置页（用户 2026-11-27 选的 S2：一圈图标的主菜单）。纯 C++，板子和电脑共用（电脑上 design/settings.cpp 出图）。
// 每页的按钮位置都写在 namespace sv 的常量里，画图和触摸判断用同一份。
#pragma once
#include <math.h>
#include <stdint.h>

#include <string>

#include "angle_style.h"

namespace sv {
using ast::Col;
static const Col AMBER = ast::AMBER, PAPER = ast::PAPER, BLACK = ast::BLACK;
inline Col gray(float v) { return ast::gray(v); }

enum Page : uint8_t { Ring, Brightness, Wifi, Phones, Pairing, Forget, Zero, Clock, Styles, WifiSetup, ScreenRules, PAGE_COUNT };

// ---------- 小工具 ----------
inline int textWidth(const text::Font& f, const std::string& s) {
  auto c = text::decodeUtf8(s);
  return text::widthOf(f, c, 0, c.size());
}
template <class Cv>
void left(Cv& cv, const text::Font& f, const ast::Fonts& F, const std::string& s, float x, int base, Col c, float a = 1) {
  ast::label(cv, f, F, s, x + textWidth(f, s) / 2.f, base, c, a);
}
template <class Cv>
void title(Cv& cv, const ast::Fonts& F, const std::string& s) {
  ast::capsule(cv, 222, 70, 258, 70, 1.0f, gray(0.45f));   // 铭牌上的那根石条
  ast::label(cv, *F.t34, F, s, 240, 112, gray(0.62f));
}
// 返回按钮：左边正中一个小圆圈里的“‹”。每页的内容都要躲开 BACK_ZONE（点这一片都算返回）
static const float BACK_X = 46, BACK_Y = 240, BACK_R = 22;
inline bool backHit(int x, int y) { return x < 84 && fabsf(y - BACK_Y) < 56; }
template <class Cv>
void back(Cv& cv) {
  ast::arc(cv, BACK_X, BACK_Y, BACK_R, 0, 359.9f, 1.2f, gray(0.35f));
  ast::capsule(cv, BACK_X + 4, BACK_Y - 9, BACK_X - 5, BACK_Y, 1.6f, gray(0.75f));
  ast::capsule(cv, BACK_X - 5, BACK_Y, BACK_X + 4, BACK_Y + 9, 1.6f, gray(0.75f));
}
template <class Cv>
void button(Cv& cv, const ast::Fonts& F, float x0, float x1, float y, const std::string& s, bool on = true) {
  ast::capsule(cv, x0, y, x1, y, 26, on ? AMBER : gray(0.25f), 0.95f);
  ast::label(cv, *F.t34, F, s, (x0 + x1) / 2, (int)y + 12, on ? BLACK : gray(0.6f));
}

// ---------- 图标（细线） ----------
template <class Cv> void iconSun(Cv& cv, float x, float y, Col c) {
  ast::arc(cv, x, y, 9, 0, 359.9f, 1.4f, c);
  for (int k = 0; k < 8; ++k) { float t = k * ast::PI_F / 4; ast::capsule(cv, x + 14 * sinf(t), y - 14 * cosf(t), x + 19 * sinf(t), y - 19 * cosf(t), 1.3f, c); }
}
template <class Cv> void iconWifi(Cv& cv, float x, float y, Col c) {
  for (int k = 0; k < 3; ++k) ast::arc(cv, x, y + 10, 7 + k * 8, -45, 45, 1.4f, c);
  ast::disc(cv, x, y + 10, 2.2f, c);
}
template <class Cv> void iconPhone(Cv& cv, float x, float y, Col c) {
  float w = 12, h = 20;
  ast::capsule(cv, x - w, y - h, x + w, y - h, 1.4f, c); ast::capsule(cv, x - w, y + h, x + w, y + h, 1.4f, c);
  ast::capsule(cv, x - w, y - h, x - w, y + h, 1.4f, c); ast::capsule(cv, x + w, y - h, x + w, y + h, 1.4f, c);
  ast::capsule(cv, x - 4, y + h - 6, x + 4, y + h - 6, 1.2f, c);
}
template <class Cv> void iconAngle(Cv& cv, float x, float y, Col c) {
  ast::capsule(cv, x - 12, y + 14, x - 12, y - 18, 1.2f, gray(0.4f));
  ast::capsule(cv, x - 12, y + 14, x + 10, y - 16, 1.6f, c);
  ast::arc(cv, x - 12, y + 14, 14, 0, 36, 1.2f, c);
}
template <class Cv> void iconClock(Cv& cv, float x, float y, Col c) {
  ast::arc(cv, x, y, 17, 0, 359.9f, 1.4f, c);
  ast::capsule(cv, x, y, x, y - 10, 1.4f, c); ast::capsule(cv, x, y, x + 8, y + 3, 1.4f, c);
}
template <class Cv> void iconStyle(Cv& cv, float x, float y, Col c) {
  for (int i = 0; i < 2; ++i) for (int j = 0; j < 2; ++j) ast::arc(cv, x - 8 + i * 16, y - 8 + j * 16, 5.5f, 0, 359.9f, 1.3f, c);
}
template <class Cv> void signal(Cv& cv, float x, float y, int bars, Col c) {
  for (int k = 0; k < 4; ++k) ast::capsule(cv, x + k * 7, y, x + k * 7, y - 5 - k * 5, 1.4f, c, k < bars ? 1.f : 0.25f);
}

// ---------- 主菜单：六个图标一圈 ----------
static const float RING_R = 160, RING_HIT = 56;
static const Page RING_PAGES[6] = {Brightness, Wifi, Phones, Zero, ScreenRules, Styles};
static const char* const RING_NAMES[6] = {"亮度", "Wi‑Fi", "手机", "校准", "亮屏", "风格"};
inline void ringPos(int k, float& x, float& y) {
  float t = (k * 60) * ast::PI_F / 180;
  x = 240 + RING_R * sinf(t);
  y = 240 - RING_R * cosf(t);
}
inline bool ringCenterHit(int x, int y) { return hypotf(x - 240, y - 250) < 70; }   // 点中间 = 退出设置
inline int ringHit(int x, int y) {   // 点到第几个，没点到 -1
  for (int k = 0; k < 6; ++k) {
    float px, py;
    ringPos(k, px, py);
    if (hypotf(x - px, y - py) < RING_HIT) return k;
  }
  return -1;
}
template <class Cv>
void ring(Cv& cv, const ast::Fonts& F, int hot = -1) {   // hot：刚点到的那个，画成橙色
  ast::logo(cv, 240, 226, 70, gray(0.55f), 1, BLACK, false);
  ast::label(cv, *F.t34, F, "设置", 240, 300, gray(0.75f));
  ast::label(cv, *F.l24, F, "点中间退出", 240, 334, gray(0.3f));
  for (int k = 0; k < 6; ++k) {
    float x, y;
    ringPos(k, x, y);
    Col c = k == hot ? AMBER : gray(0.8f);
    switch (k) {
      case 0: iconSun(cv, x, y - 10, c); break;
      case 1: iconWifi(cv, x, y - 14, c); break;
      case 2: iconPhone(cv, x, y - 10, c); break;
      case 3: iconAngle(cv, x, y - 10, c); break;
      case 4: iconClock(cv, x, y - 10, c); break;
      case 5: iconStyle(cv, x, y - 10, c); break;
    }
    ast::label(cv, *F.l24, F, RING_NAMES[k], x, (int)y + 34, k == hot ? AMBER : gray(0.55f));
  }
}

// ---------- 亮度：沿边拖的弧 ----------
static const float BR_R = 160, BR_A0 = -135, BR_A1 = 135;   // 收小一圈，给左边的返回按钮留位置
static const float BR_SEG_X[3] = {170, 240, 310}, BR_SEG_Y = 444;   // 弧缺口下面
static const char* const BR_SEG[3] = {"放歌", "调角度", "闲时"};
// 触点落在弧附近时给出 0–1 的值（返回 false = 不在弧上）
inline bool brightnessHit(int x, int y, float& v) {
  if (backHit(x, y)) return false;
  float dx = x - 239.5f, dy = y - 239.5f, d = hypotf(dx, dy);
  if (fabsf(d - BR_R) > 36) return false;
  float a = atan2f(dx, -dy) * 180 / ast::PI_F;   // 0 = 正上方，顺时针为正
  if (a < BR_A0 - 20 || a > BR_A1 + 20) return false;
  v = (a - BR_A0) / (BR_A1 - BR_A0);
  v = v < 0 ? 0 : v > 1 ? 1 : v;
  return true;
}
inline int brightnessSegHit(int x, int y) {
  for (int k = 0; k < 3; ++k) if (fabsf(x - BR_SEG_X[k]) < 34 && fabsf(y - (BR_SEG_Y - 8)) < 26) return k;
  return -1;
}
template <class Cv>
void brightness(Cv& cv, const ast::Fonts& F, int which, float v) {
  float av = BR_A0 + (BR_A1 - BR_A0) * v;
  ast::arc(cv, 239.5f, 239.5f, BR_R, BR_A0, BR_A1, 3.0f, ast::WARM, 0.14f);
  ast::arc(cv, 239.5f, 239.5f, BR_R, BR_A0, av, 3.4f, AMBER, 0.95f);
  float t = av * ast::PI_F / 180, kx = 239.5f + BR_R * sinf(t), ky = 239.5f - BR_R * cosf(t);
  ast::disc(cv, kx, ky, 14, AMBER);
  ast::disc(cv, kx, ky, 5, BLACK);
  ast::label(cv, *F.t34, F, std::string(BR_SEG[which]) + "亮度", 240, 170, gray(0.62f));
  int pct = (int)lroundf(v * 100);
  ast::label(cv, *F.d96, F, std::to_string(pct), 232, 276, gray(0.97f), 1, 0, true);
  int w = ast::digitCell(*F.d96) * (int)std::to_string(pct).size();
  ast::label(cv, *F.t34, F, "%", 232 + w / 2.f + 12, 276, gray(0.7f));
  for (int k = 0; k < 3; ++k) {
    ast::label(cv, *F.l24, F, BR_SEG[k], BR_SEG_X[k], (int)BR_SEG_Y, k == which ? AMBER : gray(0.45f));
    if (k == which) ast::capsule(cv, BR_SEG_X[k] - 18, BR_SEG_Y + 12, BR_SEG_X[k] + 18, BR_SEG_Y + 12, 1.2f, AMBER);
  }
  ast::label(cv, *F.l24, F, "沿环拖动", 240, 318, gray(0.3f));
  back(cv);
}

// ---------- Wi‑Fi：现在连的哪个 + “换 Wi‑Fi” ----------
static const float WF_BTN_X0 = 168, WF_BTN_X1 = 312, WF_BTN_Y = 372;
inline bool wifiChangeHit(int x, int y) { return x > WF_BTN_X0 - 30 && x < WF_BTN_X1 + 30 && fabsf(y - WF_BTN_Y) < 34; }
template <class Cv>
void wifi(Cv& cv, const ast::Fonts& F, const std::string& ssid, bool connected, int bars, const std::string& ip,
          const std::string& status = "没连上") {   // 没连上时 ssid 是存着的网络名，status 写现在在干什么
  title(cv, F, "Wi‑Fi");
  if (connected) {
    ast::label(cv, *F.t42, F, ssid, 230, 220, gray(0.97f));
    signal(cv, 230 + textWidth(*F.t42, ssid) / 2.f + 16, 216, bars, AMBER);
    ast::label(cv, *F.l24, F, "已连接", 240, 258, AMBER);
    ast::label(cv, *F.l24, F, ip, 240, 290, gray(0.4f), 1, 1);
  } else {
    ast::label(cv, *F.t42, F, ssid.empty() ? "没有设置" : ssid, 240, 220, gray(0.75f));
    ast::label(cv, *F.l24, F, status, 240, 258, gray(0.5f));
  }
  button(cv, F, WF_BTN_X0, WF_BTN_X1, WF_BTN_Y, "换 Wi‑Fi");
  back(cv);
}

// 换 Wi‑Fi：二维码 + 步骤；连的过程和结果也在这页显示
// state：1 扫描中 2 等手机 3 正在连 4 连上了 5 没连上（和 wifisetup::State 一样）
template <class Cv>
void wifiSetup(Cv& cv, const ast::Fonts& F, int state, const uint8_t* bits, int n, const std::string& target,
               const char* failHint = "密码可能不对，在手机上再试一次") {
  if (state == 2 || state == 5) {
    if (n > 0) {   // 二维码：米色底、留白边
      int m = 190 / (n + 4), size = m * (n + 4), x0 = 240 - size / 2, y0 = 70;
      for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
          int i = x / m - 2, j = y / m - 2;
          bool dark = i >= 0 && j >= 0 && i < n && j < n && bits[j * n + i];
          cv.set(x0 + x, y0 + y, dark ? ast::INK : PAPER);
        }
    }
    if (state == 5) {
      ast::label(cv, *F.t34, F, "没连上 " + target, 240, 318, AMBER);
      ast::label(cv, *F.l24, F, failHint, 240, 352, gray(0.6f));
    } else {
      ast::label(cv, *F.t34, F, "用 iPhone 相机扫码", 240, 318, gray(0.9f));
      ast::label(cv, *F.l24, F, "会弹出一个网页：选 Wi‑Fi、输密码", 240, 352, gray(0.55f));
    }
    ast::label(cv, *F.l24, F, "10 分钟没人用自动关", 240, 418, gray(0.28f));
  } else if (state == 1) {
    ast::label(cv, *F.t34, F, "正在找附近的 Wi‑Fi…", 240, 250, gray(0.8f));
  } else if (state == 3) {
    ast::label(cv, *F.l24, F, "正在连", 240, 206, gray(0.55f));
    ast::label(cv, *F.t42, F, target, 240, 258, gray(0.97f));
    ast::arc(cv, 239.5f, 239.5f, 214, -40, 40, 2.6f, AMBER, 0.9f);
  } else if (state == 4) {
    ast::label(cv, *F.l24, F, "已连上", 240, 206, AMBER);
    ast::label(cv, *F.t42, F, target, 240, 258, gray(0.97f));
  }
  back(cv);
}

// ---------- 手机 ----------
struct PhoneRow { std::string name, status; bool on; };
static const float PH_ROW_Y0 = 186, PH_ROW_DY = 84, PH_BTN_X0 = 150, PH_BTN_X1 = 330, PH_BTN_Y = 358;
inline int phonesRowHit(int x, int y, int n) {
  for (int k = 0; k < n; ++k) if (fabsf(y - (PH_ROW_Y0 + k * PH_ROW_DY + 4)) < 38 && x > 80 && x < 420) return k;
  return -1;
}
inline bool phonesPairHit(int x, int y) { return x > PH_BTN_X0 - 30 && x < PH_BTN_X1 + 30 && fabsf(y - PH_BTN_Y) < 34; }
template <class Cv>
void phones(Cv& cv, const ast::Fonts& F, const PhoneRow* rows, int n, bool canPair) {
  title(cv, F, "手机");
  if (n == 0) ast::label(cv, *F.l24, F, "还没有配对的手机", 240, 230, gray(0.5f));
  for (int k = 0; k < n && k < 2; ++k) {   // 圆屏上放两行；第三部以后再说
    float y = PH_ROW_Y0 + k * PH_ROW_DY;
    iconPhone(cv, 112, y - 8, rows[k].on ? AMBER : gray(0.45f));
    left(cv, *F.t34, F, rows[k].name, 146, (int)y, gray(rows[k].on ? 0.95f : 0.6f));
    left(cv, *F.l24, F, rows[k].status, 146, (int)y + 32, rows[k].on ? AMBER : gray(0.4f));
  }
  button(cv, F, PH_BTN_X0, PH_BTN_X1, PH_BTN_Y, "＋ 配对新手机", canPair);
  ast::label(cv, *F.l24, F, canPair ? "最多 3 部 · 点一部可以忘记" : "已经 3 部了 · 先忘记一部", 240, 418, gray(0.3f));
  back(cv);
}

// 配对中：倒数环 + 步骤
template <class Cv>
void pairing(Cv& cv, const ast::Fonts& F, int secondsLeft, int total, const char* devName) {
  ast::arc(cv, 239.5f, 239.5f, 214, 0, 359.9f, 2.0f, ast::WARM, 0.12f);
  if (secondsLeft > 0) ast::arc(cv, 239.5f, 239.5f, 214, 0, 360.f * secondsLeft / total, 2.6f, AMBER, 0.95f);
  ast::label(cv, *F.t34, F, "配对中", 240, 118, gray(0.75f));
  char mmss[8];
  snprintf(mmss, sizeof mmss, "%02d:%02d", secondsLeft / 60, secondsLeft % 60);
  ast::label(cv, *F.d96, F, mmss, 240, 222, gray(0.97f), 1, 0, true);
  ast::label(cv, *F.l24, F, devName, 240, 262, AMBER, 1, 4);
  ast::label(cv, *F.l24, F, "1  iPhone 打开 LightBlue", 240, 314, gray(0.7f));
  ast::label(cv, *F.l24, F, "2  点 WALL-ANGLE-S → 连接", 240, 346, gray(0.7f));
  ast::label(cv, *F.l24, F, "3  弹窗里点“配对”", 240, 378, gray(0.7f));
  ast::label(cv, *F.l24, F, "点一下取消", 240, 428, gray(0.28f));
}

// 忘记一部手机：确认
static const float FG_BTN_Y = 330;
inline int forgetHit(int x, int y) {   // 0 = 忘记，1 = 取消
  if (fabsf(y - FG_BTN_Y) > 34) return -1;
  if (x > 110 && x < 232) return 0;
  if (x > 248 && x < 370) return 1;
  return -1;
}
template <class Cv>
void forget(Cv& cv, const ast::Fonts& F, const std::string& name) {
  title(cv, F, "忘记这部手机？");
  ast::label(cv, *F.t42, F, name, 240, 236, gray(0.95f));
  ast::label(cv, *F.l24, F, "以后它要重新配对才能显示歌名", 240, 276, gray(0.45f));
  button(cv, F, 136, 206, FG_BTN_Y, "忘记");
  ast::capsule(cv, 274, FG_BTN_Y, 344, FG_BTN_Y, 26, gray(0.18f), 1);
  ast::label(cv, *F.t34, F, "取消", 309, (int)FG_BTN_Y + 12, gray(0.85f));
}

// ---------- 角度归零 ----------
static const float ZR_BTN_X0 = 168, ZR_BTN_X1 = 312, ZR_BTN_Y = 350;
inline bool zeroHit(int x, int y) { return x > ZR_BTN_X0 - 30 && x < ZR_BTN_X1 + 30 && fabsf(y - ZR_BTN_Y) < 34; }
// angle：扣掉零点以后的角度（点完“设为 0°”马上变成 0.0°）；offset：当作 0° 的那个传感器读数；justSet：刚点过（按钮闪“已设好”）
// name：墙名；other：另一面墙的名字（屏 1 点这一行换着归零；屏 2 传 nullptr）
inline bool zeroNameHit(int x, int y) { return x > 90 && y > 128 && y < 176; }
template <class Cv>
void zero(Cv& cv, const ast::Fonts& F, const char* name, const char* other, bool hasSensor, float angle, float offset, bool justSet) {
  title(cv, F, "角度归零");
  std::string head = std::string(name) + " · 现在的角度";
  ast::label(cv, *F.l24, F, head, 240, 158, other ? AMBER : gray(0.5f), 1, 1);
  if (other) ast::label(cv, *F.l24, F, std::string("点这一行换 ") + other, 240, 444, gray(0.35f));
  if (hasSensor) {
    char b[16];
    if (fabsf(angle) < 0.05f) angle = 0;   // 不显示 -0.0
    snprintf(b, sizeof b, "%.1f\xC2\xB0", angle);
    ast::label(cv, *F.d150, F, b, 240, 296, gray(0.97f), 1, 0, true);
  } else {
    ast::label(cv, *F.t42, F, "还没接传感器", 240, 262, gray(0.5f));
  }
  button(cv, F, ZR_BTN_X0, ZR_BTN_X1, ZR_BTN_Y, justSet ? "已设好" : "设为 0°", hasSensor && !justSet);
  char b[64];
  if (fabsf(offset) > 0.05f) snprintf(b, sizeof b, "传感器读数 %.1f\xC2\xB0 已当作 0\xC2\xB0", offset);
  else snprintf(b, sizeof b, "先把墙放到竖直，再点");
  ast::label(cv, *F.l24, F, b, 240, 412, gray(0.45f));
  back(cv);
}

// ---------- 角度校准：墙停在一个已知角度时，记一个“读数 = 墙上的角度”的点（calib.h） ----------
// 中间大数字是现在算出来的角度；“墙上是 [−] 20° [+]”选墙上显示的角度；点“记下”。屏 1 点墙名换 K / T。
static const float CB_PM_Y = 318, CB_M_X = 176, CB_P_X = 304, CB_BTN_Y = 382;
static const float CB_REC_X0 = 152, CB_REC_X1 = 224, CB_CLR_X0 = 302, CB_CLR_X1 = 336;   // 胶囊两头各再出去 26
inline bool calibNameHit(int x, int y) { return x > 90 && y > 128 && y < 176; }
inline int calibStepHit(int x, int y) {   // -1 减，+1 加，0 没点到
  if (hypotf(x - CB_M_X, y - (CB_PM_Y - 14)) < 32) return -1;
  if (hypotf(x - CB_P_X, y - (CB_PM_Y - 14)) < 32) return 1;
  return 0;
}
inline bool calibRecordHit(int x, int y) { return x > CB_REC_X0 - 20 && x < CB_REC_X1 + 10 && fabsf(y - CB_BTN_Y) < 32; }
inline bool calibClearHit(int x, int y) { return x > CB_CLR_X0 - 10 && x < CB_CLR_X1 + 20 && fabsf(y - CB_BTN_Y) < 32; }
// pts / npts：已经记下的墙上角度；msg：一行提示（nullptr 就显示已记的点）；warn：提示用橙色
template <class Cv>
void calib(Cv& cv, const ast::Fonts& F, const char* name, const char* other, bool hasSensor, bool moving, float angle, int target,
           const float* pts, int npts, const char* msg, bool warn, bool justSet, bool clearArmed = false) {
  title(cv, F, "角度校准");
  std::string head = std::string(name) + (other ? std::string(" · 点这行换 ") + other[0] : "");
  ast::label(cv, *F.l24, F, head, 240, 158, other ? AMBER : gray(0.5f), 1, 1);
  if (hasSensor) {
    char b[16];
    if (fabsf(angle) < 0.05f) angle = 0;
    snprintf(b, sizeof b, "%.1f\xC2\xB0", angle);
    ast::label(cv, *F.d96, F, b, 240, 268, moving ? gray(0.55f) : gray(0.97f), 1, 0, true);
  } else {
    ast::label(cv, *F.t42, F, "还没接传感器", 240, 250, gray(0.5f));
  }
  // 墙上是 [−] 20° [+]
  ast::label(cv, *F.l24, F, "墙上是", 112, (int)CB_PM_Y - 4, gray(0.6f));
  auto pm = [&](float x, float y, bool plus) {
    ast::arc(cv, x, y, 19, 0, 359.9f, 1.3f, gray(0.5f));
    ast::capsule(cv, x - 8, y, x + 8, y, 1.6f, gray(0.85f));
    if (plus) ast::capsule(cv, x, y - 8, x, y + 8, 1.6f, gray(0.85f));
  };
  pm(CB_M_X, CB_PM_Y - 14, false);
  pm(CB_P_X, CB_PM_Y - 14, true);
  char t[12];
  snprintf(t, sizeof t, "%d\xC2\xB0", target);
  ast::label(cv, *F.t42, F, t, 240, (int)CB_PM_Y, AMBER, 1, 0, true);
  // 记下 / 清空
  bool can = hasSensor && !moving && !justSet;
  button(cv, F, CB_REC_X0, CB_REC_X1, CB_BTN_Y, justSet ? "记下了" : "记下", can);
  ast::capsule(cv, CB_CLR_X0, CB_BTN_Y, CB_CLR_X1, CB_BTN_Y, 26, clearArmed ? AMBER : gray(0.16f), clearArmed ? 0.95f : 1);
  ast::label(cv, *F.t34, F, clearArmed ? "确定" : "清空", (CB_CLR_X0 + CB_CLR_X1) / 2, (int)CB_BTN_Y + 12, clearArmed ? BLACK : gray(0.75f));
  // 最下面一行：提示，或者已记的点
  std::string foot;
  if (msg) foot = msg;
  else if (moving) foot = "墙在动，停稳再记";
  else if (!npts) foot = "还没校准：先放到 0°，记一个点";
  else {
    foot = "已记";
    for (int i = 0; i < npts; ++i) { char b[12]; snprintf(b, sizeof b, " %g\xC2\xB0", pts[i]); foot += b; }
  }
  ast::label(cv, *F.l24, F, foot, 240, 432, (msg && warn) || moving ? AMBER : gray(0.45f));
  back(cv);
}

// ---------- 闲时（没放歌时）显示角度：开关 + 时段（2026-12-01 前是时钟） ----------
static const float CK_SW_X = 344, CK_SW_Y = 169, CK_PM_XL = 150, CK_PM_XR = 330;   // 加减按钮贴着数字，左边留给返回
static const float CK_ROW_Y[2] = {266, 356};
// 0 = 开关；1/2 = 开始时间 −/+；3/4 = 结束时间 −/+
inline int clockHit(int x, int y) {
  if (hypotf(x - CK_SW_X, y - CK_SW_Y) < 40) return 0;
  for (int r = 0; r < 2; ++r) {
    float py = CK_ROW_Y[r] - 15;
    if (hypotf(x - CK_PM_XL, y - py) < 32) return 1 + r * 2;
    if (hypotf(x - CK_PM_XR, y - py) < 32) return 2 + r * 2;
  }
  return -1;
}
template <class Cv>
void clock(Cv& cv, const ast::Fonts& F, bool on, int fromHour, int toHour) {
  title(cv, F, "闲时角度");
  ast::label(cv, *F.t34, F, "没放歌时显示", 196, 180, gray(0.85f));
  ast::capsule(cv, CK_SW_X - 18, CK_SW_Y, CK_SW_X + 18, CK_SW_Y, 15, on ? AMBER : gray(0.25f), 0.95f);
  ast::disc(cv, CK_SW_X + (on ? 18 : -18), CK_SW_Y, 11, on ? PAPER : gray(0.6f));
  auto pm = [&](float x, float y, bool plus) {
    ast::arc(cv, x, y, 17, 0, 359.9f, 1.3f, gray(0.45f));
    ast::capsule(cv, x - 8, y, x + 8, y, 1.5f, gray(0.8f));
    if (plus) ast::capsule(cv, x, y - 8, x, y + 8, 1.5f, gray(0.8f));
  };
  int hs[2] = {fromHour, toHour};
  float a = on ? 0.97f : 0.4f;
  for (int k = 0; k < 2; ++k) {
    char b[8];
    snprintf(b, sizeof b, "%02d:00", hs[k]);
    ast::label(cv, *F.t42, F, b, 240, (int)CK_ROW_Y[k], gray(a), 1, 0, true);
    pm(CK_PM_XL, CK_ROW_Y[k] - 15, false);
    pm(CK_PM_XR, CK_ROW_Y[k] - 15, true);
  }
  ast::label(cv, *F.l24, F, "到", 240, 308, gray(0.4f));
  back(cv);
}

// ---------- 亮屏：什么时候亮、亮多久（一页说清楚；点一行换一档，时钟那行进时段页） ----------
static const float SR_Y[3] = {182, 258, 334};   // 三行的中线
static const float SR_LX = 104, SR_RX = 392;     // 左边说明靠左、右边数值靠右
inline int screenRulesHit(int x, int y) {
  if (x < 90) return -1;
  for (int k = 0; k < 3; ++k) if (fabsf(y - SR_Y[k]) < 36) return k;
  return -1;
}
template <class Cv>
inline void leftLabel(Cv& cv, const text::Font& f, const ast::Fonts& F, const std::string& s, float x, int y, ast::Col c, float a = 1) {
  ast::label(cv, f, F, s, x + textWidth(f, s) / 2.0f, y, c, a);
}
template <class Cv>
inline void rightLabel(Cv& cv, const text::Font& f, const ast::Fonts& F, const std::string& s, float x, int y, ast::Col c, float a = 1) {
  ast::label(cv, f, F, s, x - textWidth(f, s) / 2.0f, y, c, a);
}
static const int PAUSE_STEPS[4] = {10, 30, 60, 0};
static const int ANGLE_STEPS[5] = {5, 15, 30, 60, 0};
template <size_t N>
inline int nextStep(const int (&steps)[N], int cur) {
  for (size_t i = 0; i < N; ++i) if (steps[i] == cur) return steps[(i + 1) % N];
  return steps[0];
}
// pauseSec / angleSec：0 = 一直亮；clockOn + 时段
template <class Cv>
void screenRules(Cv& cv, const ast::Fonts& F, int pauseSec, int angleSec, bool clockOn, int fromHour, int toHour, bool timeOk = true) {
  title(cv, F, "亮屏");
  auto secs = [](int s) { char b[16]; if (s <= 0) snprintf(b, sizeof b, "一直亮"); else if (s < 60) snprintf(b, sizeof b, "%d 秒", s); else snprintf(b, sizeof b, "%d 分钟", s / 60); return std::string(b); };
  const char* what[3] = {"暂停放歌后", "墙停下后", "没放歌时"};
  std::string val[3] = {secs(pauseSec), secs(angleSec), ""};
  val[2] = clockOn ? "角度" : "黑屏";
  for (int k = 0; k < 3; ++k) {
    int base = (int)SR_Y[k] + 12;
    leftLabel(cv, *F.t34, F, what[k], SR_LX, base, gray(0.85f));
    rightLabel(cv, *F.t34, F, val[k], SR_RX, base, AMBER);
    if (k < 2) ast::capsule(cv, SR_LX, SR_Y[k] + 38, SR_RX, SR_Y[k] + 38, 0.6f, gray(0.22f));
  }
  if (clockOn) {   // 角度只在这个时段显示，其余时间黑屏（点第三行进去改时段）
    char b[48];
    snprintf(b, sizeof b, "%02d:00–%02d:00 显示，其余时间黑屏", fromHour, toHour);
    if (!timeOk) snprintf(b, sizeof b, "还不知道时间：先一直亮");   // 时间要从网上对；没对上时不知道在不在时段里，先一直亮
    ast::label(cv, *F.l24, F, b, 240, (int)SR_Y[2] + 52, timeOk ? gray(0.5f) : AMBER);
  }
  ast::label(cv, *F.l24, F, "点一行改", 240, 438, gray(0.35f));
  back(cv);
}

// ---------- 角度风格：2×2 小图，点一下选进 / 移出轮换；“试一下”演示一次 ----------
static const float ST_R = 52, ST_DX = 64, ST_Y0 = 206, ST_Y1 = 330, ST_BTN_Y = 414;
inline void stylePos(int k, float& x, float& y) { x = 240 + (k % 2 ? ST_DX : -ST_DX); y = k < 2 ? ST_Y0 : ST_Y1; }
inline int styleHit(int x, int y) {
  for (int k = 0; k < 4; ++k) {
    float px, py;
    stylePos(k, px, py);
    if (hypotf(x - px, y - py) < ST_R + 6) return k;
  }
  if (fabsf(y - ST_BTN_Y) < 30 && x > 170 && x < 310) return 4;   // 试一下
  return -1;
}
// 小图：把一张 480×480 的 RGB565 画面缩成 D×D（块平均）
static const int THUMB_D = 104;
inline void makeThumb(const uint16_t* src, uint16_t* dst, int D = THUMB_D) {
  const float sc = 480.f / D;
  for (int j = 0; j < D; ++j)
    for (int i = 0; i < D; ++i) {
      int x0 = (int)(i * sc), x1 = (int)((i + 1) * sc), y0 = (int)(j * sc), y1 = (int)((j + 1) * sc);
      uint32_t r = 0, g = 0, b = 0, n = 0;
      for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
          uint16_t v = src[y * 480 + x];
          r += v >> 11; g += (v >> 5) & 63; b += v & 31; ++n;
        }
      dst[j * D + i] = (uint16_t)(((r / n) << 11) | ((g / n) << 5) | (b / n));
    }
}
// 把小图按圆形贴到帧缓冲（没选上的压暗）
inline void blitThumb(uint16_t* fb, const uint16_t* th, int cx, int cy, bool dim, int D = THUMB_D) {
  float r = D / 2.f;
  for (int j = 0; j < D; ++j)
    for (int i = 0; i < D; ++i) {
      float dx = i + 0.5f - r, dy = j + 0.5f - r;
      if (dx * dx + dy * dy > r * r) continue;
      uint16_t v = th[j * D + i];
      if (dim) v = (uint16_t)((((v >> 11) * 3 / 8) << 11) | ((((v >> 5) & 63) * 3 / 8) << 5) | ((v & 31) * 3 / 8));
      int x = cx - D / 2 + i, y = cy - D / 2 + j;
      if ((unsigned)x < 480u && (unsigned)y < 480u) fb[y * 480 + x] = v;
    }
}
// 小图由调用方先贴好（各自 104×104 的圆）；这里画选中圈、对勾和文字
template <class Cv>
void styles(Cv& cv, const ast::Fonts& F, unsigned mask) {
  ast::label(cv, *F.t34, F, "角度风格", 240, 112, gray(0.62f));
  for (int k = 0; k < 4; ++k) {
    float x, y;
    stylePos(k, x, y);
    bool on = mask & (1u << k);
    ast::arc(cv, x, y, ST_R + 4, 0, 359.9f, on ? 2.0f : 1.0f, on ? AMBER : gray(0.3f));
    if (on) {   // 右下角一个橙色小对勾
      float cx = x + ST_R * 0.72f, cy = y + ST_R * 0.72f;
      ast::disc(cv, cx, cy, 11, AMBER);
      ast::capsule(cv, cx - 5, cy, cx - 1, cy + 4, 1.6f, BLACK);
      ast::capsule(cv, cx - 1, cy + 4, cx + 5, cy - 4, 1.6f, BLACK);
    }
  }
  ast::capsule(cv, 190, ST_BTN_Y, 290, ST_BTN_Y, 20, gray(0.18f), 1);
  ast::label(cv, *F.l24, F, "试一下", 240, (int)ST_BTN_Y + 9, gray(0.9f));
  back(cv);
}

}  // namespace sv
