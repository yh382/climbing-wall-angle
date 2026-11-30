// bringup/design/settings.cpp
// 设置页效果图（S1–S9）：亮度、Wi‑Fi、手机配对、角度归零、闲时时钟、风格。Tensio 调性：黑底、暖白、灯箱橙。
// 用法：settings <字库包> <输出目录>   出 S1.rgb … S9.rgb，再用 make_sheet.py 拼图
#define TENSIO_NO_MAIN
#include "tensio.cpp"
#include "../ams_test/src/settings_view.h"

static const C3 DIM{120, 116, 110};
static void chevronBack(Img& im) {   // 左边缘一个淡淡的“‹”：右滑返回
  capsule(im, 30, 240, 20, 228, 1.2f, gray(0.35f));
  capsule(im, 30, 240, 20, 252, 1.2f, gray(0.35f));
}
static void title(Img& im, const std::string& s) {
  capsule(im, 222, 70, 258, 70, 1.0f, gray(0.45f));   // 铭牌上的那根石条
  label(im, F34, s, 240, 112, gray(0.62f));
}
// 列表：中间一行是选中的（大、亮、左边一个橙点），往外越来越小、越淡
struct Row { std::string text, sub; };
static void wheelList(Img& im, const std::vector<Row>& rows, int sel, float cy = 250) {
  for (int i = 0; i < (int)rows.size(); ++i) {
    int d = i - sel;
    if (abs(d) > 2) continue;
    static const float off[] = {-150, -80, 0, 96, 156};   // 选中那行下面多留出橙色小字的位置
    float y = cy + off[d + 2];
    if (y < 150) continue;   // 别压到标题
    if (d == 0) {
      label(im, F42, rows[i].text, 240, (int)y + 14, gray(0.97f));
      int w = textW(F42, rows[i].text);
      disc(im, 240 - w / 2.f - 22, y, 5, AMBER);
      if (!rows[i].sub.empty()) label(im, F24, rows[i].sub, 240, (int)y + 48, AMBER, 0.95f);
    } else {
      int f = abs(d) == 1 ? F34 : F24;
      label(im, f, rows[i].text, 240, (int)y + (f == F34 ? 12 : 8), gray(abs(d) == 1 ? 0.55f : 0.28f));
    }
  }
}

// ---------- 小图标（细线） ----------
static void iconSun(Img& im, float x, float y, C3 c) {
  arcDeg(im, x, y, 9, 0, 359.9f, 1.4f, c);
  for (int k = 0; k < 8; ++k) { float t = k * PI / 4; capsule(im, x + 14 * sinf(t), y - 14 * cosf(t), x + 19 * sinf(t), y - 19 * cosf(t), 1.3f, c); }
}
static void iconWifi(Img& im, float x, float y, C3 c) {
  for (int k = 0; k < 3; ++k) arcDeg(im, x, y + 10, 7 + k * 8, -45, 45, 1.4f, c);
  disc(im, x, y + 10, 2.2f, c);
}
static void iconPhone(Img& im, float x, float y, C3 c) {
  float w = 12, h = 20;
  capsule(im, x - w, y - h, x + w, y - h, 1.4f, c); capsule(im, x - w, y + h, x + w, y + h, 1.4f, c);
  capsule(im, x - w, y - h, x - w, y + h, 1.4f, c); capsule(im, x + w, y - h, x + w, y + h, 1.4f, c);
  capsule(im, x - 4, y + h - 6, x + 4, y + h - 6, 1.2f, c);
}
static void iconAngle(Img& im, float x, float y, C3 c) {
  capsule(im, x - 12, y + 14, x - 12, y - 18, 1.2f, gray(0.4f));
  capsule(im, x - 12, y + 14, x + 10, y - 16, 1.6f, c);
  arcDeg(im, x - 12, y + 14, 14, 0, 36, 1.2f, c);
}
static void iconClock(Img& im, float x, float y, C3 c) {
  arcDeg(im, x, y, 17, 0, 359.9f, 1.4f, c);
  capsule(im, x, y, x, y - 10, 1.4f, c); capsule(im, x, y, x + 8, y + 3, 1.4f, c);
}
static void iconStyle(Img& im, float x, float y, C3 c) {
  for (int i = 0; i < 2; ++i) for (int j = 0; j < 2; ++j) {
    float cx = x - 8 + i * 16, cy = y - 8 + j * 16;
    arcDeg(im, cx, cy, 5.5f, 0, 359.9f, 1.3f, c);
  }
}
static void signal(Img& im, float x, float y, int bars, C3 c) {
  for (int k = 0; k < 4; ++k) capsule(im, x + k * 7, y, x + k * 7, y - 5 - k * 5, 1.4f, c, k < bars ? 1.f : 0.25f);
}

// S1 主菜单 · 滚动列表
static void s1List(Img& im) {
  title(im, "设置");
  wheelList(im, {{"亮度", ""}, {"Wi‑Fi", "已连 TensioLab"}, {"手机", "1 部已连接"}, {"角度归零", ""}, {"闲时时钟", ""}, {"角度风格", ""}}, 1, 256);
}

// S2 主菜单 · 一圈图标
static void s2Ring(Img& im) {
  logo(im, 240, 226, 70, gray(0.55f), 1, BLACK, false);
  label(im, F34, "设置", 240, 300, gray(0.75f));
  struct It { const char* name; int icon; } it[] = {{"亮度", 0}, {"Wi‑Fi", 1}, {"手机", 2}, {"归零", 3}, {"时钟", 4}, {"风格", 5}};
  for (int k = 0; k < 6; ++k) {
    float t = (k * 60) * PI / 180, x = 240 + 160 * sinf(t), y = 240 - 160 * cosf(t);
    C3 c = k == 1 ? AMBER : gray(0.8f);
    switch (it[k].icon) {
      case 0: iconSun(im, x, y - 10, c); break;
      case 1: iconWifi(im, x, y - 14, c); break;
      case 2: iconPhone(im, x, y - 10, c); break;
      case 3: iconAngle(im, x, y - 10, c); break;
      case 4: iconClock(im, x, y - 10, c); break;
      case 5: iconStyle(im, x, y - 10, c); break;
    }
    label(im, F24, it[k].name, x, (int)y + 34, k == 1 ? AMBER : gray(0.55f));
  }
}

// S3 亮度：沿边拖的弧形滑条
static void s3Brightness(Img& im) {
  float R = 200, v = 0.7f, a0 = -135, a1 = 135, av = a0 + (a1 - a0) * v;
  arcDeg(im, 239.5f, 239.5f, R, a0, a1, 3.0f, WARM, 0.14f);
  arcDeg(im, 239.5f, 239.5f, R, a0, av, 3.4f, AMBER, 0.95f);
  float t = av * PI / 180, kx = 239.5f + R * sinf(t), ky = 239.5f - R * cosf(t);
  disc(im, kx, ky, 14, AMBER);
  disc(im, kx, ky, 5, BLACK);
  label(im, F34, "放歌亮度", 240, 150, gray(0.62f));
  label(im, F150, "70", 228, 300, gray(0.97f), 1, 0, true);
  label(im, F34, "%", 312, 300, gray(0.7f));
  // 三个画面各一档：当前是放歌
  const char* seg[] = {"放歌", "调角度", "闲时"};
  float xs[] = {170, 240, 310};
  for (int k = 0; k < 3; ++k) {
    label(im, F24, seg[k], xs[k], 360, k == 0 ? AMBER : gray(0.45f));
    if (k == 0) capsule(im, xs[k] - 18, 372, xs[k] + 18, 372, 1.2f, AMBER);
  }
  label(im, F24, "沿边拖动", 240, 420, gray(0.28f));
  chevronBack(im);
}

// S4 Wi‑Fi 列表
static void s4WifiList(Img& im) {
  title(im, "Wi‑Fi");
  struct N { const char* name; int bars; bool cur; } ns[] = {{"ChinaNet-5G", 2, false}, {"TensioLab", 4, true}, {"TensioLab-Guest", 3, false}, {"MERCURY_2A1", 1, false}};
  int sel = 1;
  for (int i = 0; i < 4; ++i) {
    int d = i - sel;
    static const float off[] = {-150, -80, 0, 96, 156};
    float y = 256 + off[d + 2];
    if (y < 150) continue;
    if (d == 0) {
      label(im, F42, ns[i].name, 226, (int)y + 14, gray(0.97f));
      signal(im, 226 + textW(F42, ns[i].name) / 2.f + 16, y + 10, ns[i].bars, AMBER);
      label(im, F24, "已连接 · 点一下换密码", 240, (int)y + 48, AMBER);
    } else {
      int f = abs(d) == 1 ? F34 : F24;
      label(im, f, ns[i].name, 230, (int)y + (f == F34 ? 12 : 8), gray(abs(d) == 1 ? 0.55f : 0.28f));
      signal(im, 230 + textW(f, ns[i].name) / 2.f + 14, y + (f == F34 ? 8 : 4), ns[i].bars, gray(0.4f));
    }
  }
  chevronBack(im);
}

// S5 Wi‑Fi 扫码：手机扫码，在手机上输密码
static void s5WifiQr(Img& im) {
  label(im, F34, "连 TensioLab", 240, 98, gray(0.85f));
  float s = 190, x0 = 240 - s / 2, y0 = 122, m = s / 25;
  for (int y = (int)y0 - 10; y < (int)(y0 + s + 10); ++y) capsule(im, x0 - 10, (float)y, x0 + s + 10, (float)y, 0.6f, PAPER);
  uint32_t h = 777;
  for (int j = 0; j < 25; ++j)
    for (int i = 0; i < 25; ++i) {
      bool finder = (i < 7 && j < 7) || (i > 17 && j < 7) || (i < 7 && j > 17);
      bool on;
      if (finder) { int fi = i > 17 ? i - 18 : i, fj = j > 17 ? j - 18 : j; on = fi == 0 || fi == 6 || fj == 0 || fj == 6 || (fi >= 2 && fi <= 4 && fj >= 2 && fj <= 4); }
      else { h = h * 1103515245 + 12345; on = (h >> 16) & 1; }
      if (!on) continue;
      for (int y = (int)(y0 + j * m); y < (int)(y0 + (j + 1) * m); ++y)
        for (int x = (int)(x0 + i * m); x < (int)(x0 + (i + 1) * m); ++x) im.blend(x, y, INK, 1);
    }
  label(im, F24, "用手机扫码，在手机上输密码", 240, 364, gray(0.85f));
  label(im, F24, "输完这里自动连上", 240, 396, gray(0.5f));
}

// S6 手机：已配对的手机 + 配对新手机
static void s6Phones(Img& im) {
  title(im, "手机");
  struct P { const char* name; const char* st; bool on; } ps[] = {{"Yanu 的 iPhone", "已连接 · 在放歌", true}, {"前台 iPhone", "已配对 · 不在附近", false}};
  for (int k = 0; k < 2; ++k) {
    float y = 186 + k * 84;
    iconPhone(im, 112, y - 8, ps[k].on ? AMBER : gray(0.45f));
    txt(im, F34, ps[k].name, 146, (int)y, gray(ps[k].on ? 0.95f : 0.6f), 1, -1);   // 左对齐
    txt(im, F24, ps[k].st, 146, (int)y + 32, ps[k].on ? AMBER : gray(0.4f), 1, -1);
  }
  float bx0 = 150, bx1 = 330, by = 358;
  capsule(im, bx0, by, bx1, by, 26, AMBER, 0.95f);
  label(im, F34, "＋ 配对新手机", 240, (int)by + 12, BLACK);
  label(im, F24, "最多 3 部 · 长按可忘记", 240, 418, gray(0.3f));
  chevronBack(im);
}

// S7 配对中：3 分钟倒数
static void s7Pairing(Img& im) {
  arcDeg(im, 239.5f, 239.5f, 214, 0, 359.9f, 2.0f, WARM, 0.12f);
  arcDeg(im, 239.5f, 239.5f, 214, 0, 360 * (161 / 180.f), 2.6f, AMBER, 0.95f);
  label(im, F34, "配对中", 240, 118, gray(0.75f));
  label(im, F96, "02:41", 240, 222, gray(0.97f), 1, 0, true);
  label(im, F24, "WALL-ANGLE-S", 240, 262, AMBER, 1, 4);
  label(im, F24, "1  iPhone 打开 LightBlue", 240, 314, gray(0.7f));
  label(im, F24, "2  点 WALL-ANGLE-S → 连接", 240, 346, gray(0.7f));
  label(im, F24, "3  弹窗里点“配对”", 240, 378, gray(0.7f));
  label(im, F24, "点一下取消", 240, 428, gray(0.28f));
}

// S8 角度归零
static void s8Zero(Img& im) {
  title(im, "角度归零");
  label(im, F24, "SPRAY WALL · 传感器现在读数", 240, 158, gray(0.5f), 1, 1);
  label(im, F150, "2.3°", 240, 296, gray(0.97f), 1, 0, true);
  float bx0 = 168, bx1 = 312, by = 350;
  capsule(im, bx0, by, bx1, by, 26, AMBER, 0.95f);
  label(im, F34, "设为 0°", 240, (int)by + 12, BLACK);
  label(im, F24, "先把墙放到竖直，再点", 240, 412, gray(0.45f));
  chevronBack(im);
}

// S9 闲时时钟：开关 + 显示时段（两行，两边加减）
static void s9Clock(Img& im) {
  title(im, "闲时时钟");
  label(im, F34, "没放歌时显示", 196, 180, gray(0.85f));
  float sx = 344, sy = 169;   // 开关（开）
  capsule(im, sx - 18, sy, sx + 18, sy, 15, AMBER, 0.95f);
  disc(im, sx + 18, sy, 11, PAPER);
  auto pm = [&](float x, float y, bool plus) {
    arcDeg(im, x, y, 17, 0, 359.9f, 1.3f, gray(0.45f));
    capsule(im, x - 8, y, x + 8, y, 1.5f, gray(0.8f));
    if (plus) capsule(im, x, y - 8, x, y + 8, 1.5f, gray(0.8f));
  };
  const char* t[] = {"07:00", "24:00"};
  float ys[] = {272, 378};
  for (int k = 0; k < 2; ++k) {
    label(im, F96, t[k], 240, (int)ys[k], gray(0.97f), 1, 0, true);
    pm(92, ys[k] - 34, false);
    pm(388, ys[k] - 34, true);
  }
  label(im, F24, "到", 240, 306, gray(0.4f));
  chevronBack(im);
}

// 板子上的设置页代码（settings_view.h）画的版本
static std::vector<uint16_t> to565(const Img& im) {
  std::vector<uint16_t> o(N * N);
  for (int i = 0; i < N * N; ++i) {
    auto q = [&](float v, int bits) { int m = (1 << bits) - 1; int k = (int)(v / 255.f * m + 0.5f); return k < 0 ? 0 : k > m ? m : k; };
    o[i] = (uint16_t)((q(im.c[i * 3], 5) << 11) | (q(im.c[i * 3 + 1], 6) << 5) | q(im.c[i * 3 + 2], 5));
  }
  return o;
}
static void board(const std::string& out, const ast::Fonts& AF) {
  auto go = [&](const char* code, auto fn) { Img im; ImgCv cv{im}; fn(im, cv); im.save(out + "/" + code + ".rgb"); };
  go("S2", [&](Img&, ImgCv& cv) { sv::ring(cv, AF, 1); });
  go("S3", [&](Img&, ImgCv& cv) { sv::brightness(cv, AF, 0, 0.7f); });
  go("S6", [&](Img&, ImgCv& cv) {
    sv::PhoneRow r[] = {{"Yanu 的 iPhone", "已连接 · 在放歌", true}, {"前台 iPhone", "已配对 · 不在附近", false}};
    sv::phones(cv, AF, r, 2, true);
  });
  go("S7", [&](Img&, ImgCv& cv) { sv::pairing(cv, AF, 161, 180, "WALL-ANGLE-S"); });
  go("S8", [&](Img&, ImgCv& cv) { sv::zero(cv, AF, "SPRAY WALL", nullptr, true, 4.9f, 0, false); });     // 还没归零：显示 4.9°
  go("S14", [&](Img&, ImgCv& cv) { sv::screenRules(cv, AF, 30, 15, true, 7, 24); });
  go("S14b", [&](Img&, ImgCv& cv) { sv::screenRules(cv, AF, 60, 0, false, 7, 24); });
  {
    static const float one[] = {0}, two[] = {0, 20}, three[] = {0, 20, 45};
    go("C1", [&](Img&, ImgCv& cv) { sv::calib(cv, AF, "K BOARD", "T BOARD", true, false, 19.5f, 20, one, 1, nullptr, false, false); });
    go("C2", [&](Img&, ImgCv& cv) { sv::calib(cv, AF, "K BOARD", "T BOARD", true, false, 20.0f, 20, two, 2, nullptr, false, true); });
    go("C3", [&](Img&, ImgCv& cv) { sv::calib(cv, AF, "K BOARD", "T BOARD", true, false, 31.2f, 40, two, 2, "对不上：角度选错了？", true, false); });
    go("C4", [&](Img&, ImgCv& cv) { sv::calib(cv, AF, "SPRAY WALL", nullptr, true, true, 37.8f, 45, three, 3, nullptr, false, false); });
  }
  go("S8b", [&](Img&, ImgCv& cv) { sv::zero(cv, AF, "SPRAY WALL", nullptr, true, 0.0f, 4.9f, true); });   // 刚点完：0.0°、按钮“已设好”
  go("S8d", [&](Img&, ImgCv& cv) { sv::zero(cv, AF, "K BOARD", "T BOARD", true, 0.3f, 2.1f, false); });   // 屏 1：点墙名换 K / T
  go("S8c", [&](Img&, ImgCv& cv) { sv::zero(cv, AF, "SPRAY WALL", nullptr, true, 0.1f, 4.9f, false); });  // 过 2 秒：按钮恢复，下面写清楚
  go("S9", [&](Img&, ImgCv& cv) { sv::clock(cv, AF, true, 7, 24); });
  go("S10", [&](Img& im, ImgCv& cv) {
    unsigned mask = 0b1011;   // 示意：纸印没选
    std::vector<uint16_t> fb = to565(im);
    for (int st = 0; st < 4; ++st) {
      Img t; ImgCv tc{t};
      ast::background(tc, st);
      ast::single(tc, st, 38, 38, AF, "SPRAY WALL");
      auto big = to565(t);
      std::vector<uint16_t> th(sv::THUMB_D * sv::THUMB_D);
      sv::makeThumb(big.data(), th.data());
      float x, y;
      sv::stylePos(st, x, y);
      sv::blitThumb(fb.data(), th.data(), (int)x, (int)y, !(mask & (1u << st)));
    }
    im.from565(fb.data());
    sv::styles(cv, AF, mask);
  });
  go("S11", [&](Img&, ImgCv& cv) { sv::forget(cv, AF, "前台 iPhone"); });
  go("S12", [&](Img&, ImgCv& cv) { sv::wifi(cv, AF, "TensioLab", true, 4, "192.168.1.54"); });
  go("S13", [&](Img&, ImgCv& cv) {   // 换 Wi‑Fi：示意二维码（不是真码）
    static uint8_t bits[29 * 29];
    uint32_t h = 9;
    for (int j = 0; j < 29; ++j)
      for (int i = 0; i < 29; ++i) {
        bool f = (i < 7 && j < 7) || (i > 21 && j < 7) || (i < 7 && j > 21);
        int fi = i > 21 ? i - 22 : i, fj = j > 21 ? j - 22 : j;
        h = h * 1103515245 + 12345;
        bits[j * 29 + i] = f ? (fi == 0 || fi == 6 || fj == 0 || fj == 6 || (fi >= 2 && fi <= 4 && fj >= 2 && fj <= 4)) : ((h >> 16) & 1);
      }
    sv::wifiSetup(cv, AF, 2, bits, 29, "");
  });
}

int main(int argc, char** argv) {
  if (argc < 3) { fprintf(stderr, "用法见文件开头\n"); return 1; }
  auto pack = rd(argv[1]);
  F.resize(6);
  for (int i = 0; i < 6; ++i) if (!text::loadFromPack(F[i], pack.data(), pack.size(), i)) { fprintf(stderr, "字库 %d 读不出\n", i); return 1; }
  std::string out = argv[2];
  auto go = [&](const char* code, auto fn) { Img im; fn(im); im.save(out + "/" + code + ".rgb"); };
  go("S1", s1List);
  go("S2", s2Ring);
  go("S3", s3Brightness);
  go("S4", s4WifiList);
  go("S5", s5WifiQr);
  go("S6", s6Phones);
  go("S7", s7Pairing);
  go("S8", s8Zero);
  go("S9", s9Clock);
  ast::Fonts AF{&F[F150], &F[F170], &F[F96], &F[F42], &F[F34], &F[F24]};
  board(out, AF);   // S2、S3、S6–S9 用板子代码重画（覆盖上面的），另出 S10–S12
  printf("ok\n");
  return 0;
}
