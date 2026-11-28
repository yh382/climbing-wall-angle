// 角度核心：Modbus 收发 + 校准 + 滤波 + 移动判断。
// 纯 C++，不依赖 Arduino，可在电脑上测试（见 host/）。
#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>

namespace wall {

// ---------- 维特标准 Modbus（SINDT 485，默认地址 0x50，9600 8N1）----------
constexpr uint8_t kSensorAddr = 0x50;
constexpr uint16_t kRegRoll = 0x3D;  // X 轴角度，±180°

inline uint16_t crc16(const uint8_t* p, size_t n) {
  uint16_t crc = 0xFFFF;
  while (n--) {
    crc ^= *p++;
    for (int i = 0; i < 8; i++) crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
  }
  return crc;
}

inline void buildRead(uint8_t out[8], uint8_t addr, uint16_t reg, uint16_t count) {
  out[0] = addr;
  out[1] = 0x03;
  out[2] = reg >> 8;
  out[3] = reg & 0xFF;
  out[4] = count >> 8;
  out[5] = count & 0xFF;
  const uint16_t c = crc16(out, 6);
  out[6] = c & 0xFF;
  out[7] = c >> 8;
}

// 逐字节喂入，收到一帧完整且校验正确的“2 个寄存器”应答时返回 true。
// 滑动窗口：自动跳过 485 模块的回显和线上杂波。
class RollParser {
 public:
  bool feed(uint8_t b, float& rollDeg) {
    for (int i = 0; i < 8; i++) w_[i] = w_[i + 1];
    w_[8] = b;
    if (w_[0] != kSensorAddr || w_[1] != 0x03 || w_[2] != 4) return false;
    if (crc16(w_, 7) != (uint16_t)(w_[7] | (w_[8] << 8))) return false;
    rollDeg = (int16_t)((w_[3] << 8) | w_[4]) / 32768.0f * 180.0f;
    for (auto& x : w_) x = 0;
    return true;
  }

 private:
  uint8_t w_[9] = {};
};

// ---------- 角度 ----------
inline float wrap180(float a) {
  while (a > 180) a -= 360;
  while (a <= -180) a += 360;
  return a;
}

enum class State { NoSignal, Still, Moving };

class AngleTracker {
 public:
  float offset = 0;       // 墙角 = sign * 传感器角 + offset
  bool reversed = false;  // 传感器装反时为 true

  void addSample(float raw, uint32_t now) {
    const float a = wrap180((reversed ? -raw : raw) + offset);
    // 第一次、或者断线恢复后，直接采用新值，不从旧值慢慢爬过去
    if (!has_ || now - last_ > kStaleMs) {
      reset(a, now);
    } else {
      const float dt = (now - last_) / 1000.0f;
      const float k = 1 - expf(-dt / 0.4f);
      filt_ = wrap180(filt_ + k * wrap180(a - filt_));
      slow_ = wrap180(slow_ + (1 - expf(-dt / 1.0f)) * wrap180(a - slow_));
    }
    raw_ = raw;
    last_ = now;
    has_ = true;

    // 判断墙是否在动：用更慢的滤波每秒比一次，人爬墙的晃动会互相抵消。
    // 一秒变化很大，或连续两秒同方向变化，才算开始移动。
    if (now - refAt_ >= 1000) {
      const float d = wrap180(slow_ - ref_);
      const bool twice = fabsf(d) >= 0.3f && fabsf(prevD_) >= 0.3f && (d > 0) == (prevD_ > 0);
      if (fabsf(d) >= 0.7f || twice || (moving_ && fabsf(d) >= 0.15f)) {
        moving_ = true;
        dir_ = d > 0 ? 1 : -1;
        stillSince_ = now;
      } else if (moving_ && now - stillSince_ >= 1500) {
        moving_ = false;
        stoppedAt_ = now;
        stoppedOnce_ = true;
      }
      prevD_ = d;
      ref_ = slow_;
      refAt_ = now;
    }
    // 十分位带回差，避免 39.9/40.0 来回跳
    if (fabsf(wrap180(filt_ - tenths_ / 10.0f)) > 0.08f) tenths_ = (int)lroundf(filt_ * 10);
  }

  State state(uint32_t now) const {
    // 宁可显示“无信号”，也不显示过时的角度
    if (!has_ || now - last_ > kStaleMs) return State::NoSignal;
    return moving_ ? State::Moving : State::Still;
  }

  // 用水平仪量到的真实角度校准。信号断开或墙在动时拒绝。
  bool calibrate(float knownDeg, bool rev, uint32_t now) {
    if (state(now) != State::Still) return false;
    reversed = rev;
    offset = wrap180(knownDeg - (rev ? -raw_ : raw_));
    reset(knownDeg, now);
    return true;
  }

  float angle() const { return filt_; }
  int tenths() const { return tenths_; }
  int direction() const { return dir_; }
  bool justStopped(uint32_t now, uint32_t window) const {
    return stoppedOnce_ && !moving_ && now - stoppedAt_ < window;
  }

 private:
  static constexpr uint32_t kStaleMs = 1000;

  void reset(float a, uint32_t now) {
    filt_ = slow_ = ref_ = a;
    prevD_ = 0;
    refAt_ = now;
    tenths_ = (int)lroundf(a * 10);
    moving_ = false;
    stoppedOnce_ = false;
  }

  bool has_ = false, moving_ = false, stoppedOnce_ = false;
  float raw_ = 0, filt_ = 0, slow_ = 0, ref_ = 0, prevD_ = 0;
  int tenths_ = 0, dir_ = 1;
  uint32_t last_ = 0, refAt_ = 0, stillSince_ = 0, stoppedAt_ = 0;
};

}  // namespace wall
