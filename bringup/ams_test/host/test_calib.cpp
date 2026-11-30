// 电脑上测 calib.h：clang++ -std=c++17 host/test_calib.cpp -o /tmp/test_calib && /tmp/test_calib
// 模拟一块有零偏、比例误差、装歪了的 MPU6050，看只归零 / 两点 / 三点校准后 0–60° 的误差
#include <stdio.h>
#include <initializer_list>
#include "../src/calib.h"
#include "../../sensor_sim/src/tilt.h"
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("失败："); printf(__VA_ARGS__); printf("\n"); ++fails; } } while (0)

struct Sensor {   // 板面内两个轴：x、y（g），装的时候转了 phi 度
  float phi, sx, sy, bx, by;
  float raw(float deg) const {   // 墙在 deg 度时传感器报的角度（过 TiltFilter，和真机一样）
    float a = (deg + phi) * 0.01745329f;
    float x = sx * sinf(a) + bx, y = sy * cosf(a) + by;
    TiltFilter f;
    float r = 0;
    for (int i = 0; i < 300; ++i) f.add(x, y, 0.03f, r);
    return r;
  }
};

static float maxErr(const cal::Table& t, const Sensor& s, float lo, float hi, float* at = nullptr) {
  float worst = 0;
  for (float d = lo; d <= hi + 1e-3f; d += 1) {
    float e = fabsf(t.apply(s.raw(d)) - d);
    if (e > worst) { worst = e; if (at) *at = d; }
  }
  return worst;
}

int main() {
  // 零偏 ±20 mg、比例误差 ±1.5% 的几块“坏”传感器；phi 含倒装（跨 ±180°）
  const Sensor S[] = {
      {0, 1.0f, 1.0f, 0, 0},
      {180 + 1.0f, 1.015f, 0.99f, 0.02f, -0.015f},
      {-25, 0.985f, 1.01f, -0.02f, 0.02f},
      {90, 1.01f, 1.0f, 0.015f, 0.01f},
      {179.5f, 1.0f, 1.015f, -0.018f, -0.02f},
  };
  printf("传感器  只归零(0–60°)  0+20 两点(0–30° / 0–60°)  0+20+45 三点(0–60°)  0+15+30+45+60 五点\n");
  for (auto& s : S) {
    cal::Table z;  z.reset(s.raw(0));
    cal::Table two = z; two.add(s.raw(20), 20);
    cal::Table three = two; three.add(s.raw(45), 45);
    cal::Table five = z; for (float d : {15.f, 30.f, 45.f, 60.f}) five.add(s.raw(d), d);
    float e0 = maxErr(z, s, 0, 60), e2a = maxErr(two, s, 0, 30), e2b = maxErr(two, s, 0, 60), e3 = maxErr(three, s, 0, 60), e5 = maxErr(five, s, 0, 60);
    printf("phi %6.1f  %6.2f°        %5.2f° / %5.2f°              %5.2f°              %5.2f°\n", s.phi, e0, e2a, e2b, e3, e5);
    CHECK(fabsf(two.apply(s.raw(20)) - 20) < 0.02f, "两点校准后 20° 没对上（phi %.1f）", s.phi);
    CHECK(fabsf(two.apply(s.raw(0))) < 0.02f, "两点校准后 0° 没对上（phi %.1f）", s.phi);
    CHECK(e2a <= 0.3f, "两点 0–30° 误差 %.2f° > 0.3°（phi %.1f）", e2a, s.phi);
    CHECK(e3 <= 0.3f, "三点 0–60° 误差 %.2f° > 0.3°（phi %.1f）", e3, s.phi);
    CHECK(e5 <= 0.1f, "五点 0–60° 误差 %.2f° > 0.1°（phi %.1f）", e5, s.phi);
    CHECK(e3 <= e0 + 1e-3f, "三点反而比只归零差（phi %.1f）", s.phi);
  }
  {   // 输错了：20° 那个点输成 30°（斜率 1.5）→ 拒绝，表不变
    Sensor s{0, 1, 1, 0, 0};
    cal::Table t; t.reset(s.raw(0));
    CHECK(t.add(s.raw(20), 30) == cal::Inconsistent, "输错的点没被拒绝");
    CHECK(t.n == 1, "拒绝以后表被改了");
    CHECK(t.add(s.raw(20), 20) == cal::Added && t.n == 2, "正常的点加不进去");
    CHECK(t.add(s.raw(21), 21) == cal::Replaced && t.n == 2, "离得近的点没替换旧的");
    CHECK(t.add(s.raw(10), -10) == cal::Inconsistent, "方向反了的点没被拒绝");
  }
  {   // 旧格式（零点 + 倍数）换成点：结果一样
    cal::Table t; t.fromZeroGain(-179.05f, 1.03f);
    float r = cal::wrap180(-179.05f + 20);
    CHECK(fabsf(t.apply(r) - 20 * 1.03f) < 0.05f, "旧格式转换不对：%.2f", t.apply(r));
    cal::Table u; u.fromZeroGain(10, 1);
    CHECK(u.n == 1 && fabsf(u.apply(30) - 20) < 1e-4f, "倍数 1 时应该只有零点");
  }
  {   // K 板实测：0° 归零读数 -179.05，墙 20° 时读 -159.64（显示 19.41）→ 加一个 20° 的点后显示 20.00
    cal::Table t; t.reset(-179.05f);
    CHECK(fabsf(t.apply(-159.64f) - 19.41f) < 0.01f, "只归零时应该是 19.41：%.2f", t.apply(-159.64f));
    t.add(-159.64f, 20);
    printf("K 板：加 20° 的点以前 19.41°，以后 %.2f°\n", t.apply(-159.64f));
    CHECK(fabsf(t.apply(-159.64f) - 20) < 0.01f, "K 板 20° 没对上");
  }
  printf(fails ? "有 %d 项失败\n" : "全部通过\n", fails);
  return fails != 0;
}
