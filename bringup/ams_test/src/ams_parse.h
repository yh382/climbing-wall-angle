// bringup/ams_test/src/ams_parse.h
// 解析苹果 AMS（Apple Media Service）的数据。纯 C++，不依赖蓝牙库，电脑上也能测。
// 数值全部来自苹果官方规范（2014-09-17 版）：
// https://developer.apple.com/library/archive/documentation/CoreBluetooth/Reference/AppleMediaService_Reference/
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string>

namespace ams {

// EntityID（附录表 A-2）
enum : uint8_t { ENTITY_PLAYER = 0, ENTITY_QUEUE = 1, ENTITY_TRACK = 2 };
// PlayerAttributeID（表 A-4）
enum : uint8_t { PLAYER_NAME = 0, PLAYER_PLAYBACK_INFO = 1, PLAYER_VOLUME = 2 };
// TrackAttributeID（表 A-8）
enum : uint8_t { TRACK_ARTIST = 0, TRACK_ALBUM = 1, TRACK_TITLE = 2, TRACK_DURATION = 3 };
// EntityUpdateFlags（表 A-3）
enum : uint8_t { FLAG_TRUNCATED = 1 << 0 };
// PlaybackState（表 A-4）
enum : int { STATE_PAUSED = 0, STATE_PLAYING = 1, STATE_REWINDING = 2, STATE_FAST_FORWARDING = 3 };

// Entity Update 通知：第 1 字节 EntityID，第 2 字节 AttributeID，第 3 字节标志，之后是 UTF-8 字符串。
struct Update {
  uint8_t entity = 0, attr = 0, flags = 0;
  std::string value;
  bool truncated() const { return (flags & FLAG_TRUNCATED) != 0; }
};

inline bool parseUpdate(const uint8_t* d, size_t n, Update& out) {
  if (!d || n < 3) return false;
  out.entity = d[0];
  out.attr = d[1];
  out.flags = d[2];
  out.value.assign(reinterpret_cast<const char*>(d + 3), n - 3);
  return true;
}

// 严格解析一个浮点数（整个字符串都要是数字）。
inline bool parseFloat(const std::string& s, float& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  float v = strtof(s.c_str(), &end);
  if (end == s.c_str() || *end != '\0') return false;
  if (!(v == v) || v > 1e9f || v < -1e9f) return false;  // NaN / 离谱的值
  out = v;
  return true;
}

// PlaybackInfo = "状态,速率,已播秒数"
struct Playback {
  int state = -1;
  float rate = 0.f;
  float elapsed = 0.f;
};

inline bool parsePlayback(const std::string& s, Playback& out) {
  size_t a = s.find(',');
  if (a == std::string::npos) return false;
  size_t b = s.find(',', a + 1);
  if (b == std::string::npos) return false;
  float st, rate, el;
  if (!parseFloat(s.substr(0, a), st)) return false;
  if (!parseFloat(s.substr(a + 1, b - a - 1), rate)) return false;
  if (!parseFloat(s.substr(b + 1), el)) return false;
  int sti = static_cast<int>(st);
  if (sti < 0 || sti > 3 || static_cast<float>(sti) != st) return false;
  out.state = sti;
  out.rate = rate;
  out.elapsed = el < 0 ? 0 : el;
  return true;
}

// 当前进度 = 已播秒数 + (现在 − 收到时刻) × 速率。
// 差值按有符号算：蓝牙任务可能在调用方取 nowMs 之后才记下收到时刻，差值是负的，当 0。
// （以前按无符号算，负数变成 40 多亿毫秒，进度环会满一下再跳回来。）毫秒回绕照样对。
inline float currentElapsed(const Playback& p, uint32_t receivedMs, uint32_t nowMs) {
  int32_t dt = (int32_t)(nowMs - receivedMs);
  if (dt < 0) dt = 0;
  float v = p.elapsed + (dt / 1000.0f) * p.rate;
  return v < 0 ? 0 : v;
}

}  // namespace ams
