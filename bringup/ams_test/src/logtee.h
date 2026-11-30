// bringup/ams_test/src/logtee.h
// 串口日志同时从两个口出：板子上印 USB 的口（芯片自带 USB）和印 UART 的口（板上的 USB 转串口芯片，UART0）。
// 屏装上墙以后一般只插 UART 口供电，这样插着电也能看日志、发命令。两个口发来的命令都收。
// 用法：每个用到 Serial 的 .cpp 在所有 #include 的最后 include 这个文件。
#pragma once
#include <Arduino.h>

class LogTee : public Stream {
 public:
  void begin(unsigned long baud) {
    HWCDCSerial.begin(baud);
    Serial0.setTxBufferSize(4096);   // 有缓冲：115200 发 1 KB 要 90 ms，没缓冲会卡住主循环
    Serial0.begin(baud);             // UART0：TX 43 / RX 44，接板上的 USB 转串口芯片
  }
  size_t write(uint8_t c) override {
    HWCDCSerial.write(c);
    return Serial0.write(c);
  }
  size_t write(const uint8_t* b, size_t n) override {
    HWCDCSerial.write(b, n);
    return Serial0.write(b, n);
  }
  int available() override { return HWCDCSerial.available() + Serial0.available(); }
  int read() override { return HWCDCSerial.available() ? HWCDCSerial.read() : Serial0.read(); }
  int peek() override { return HWCDCSerial.available() ? HWCDCSerial.peek() : Serial0.peek(); }
  void flush() override {
    HWCDCSerial.flush();
    Serial0.flush();
  }
  void setTxTimeoutMs(uint32_t ms) { HWCDCSerial.setTxTimeoutMs(ms); }   // 没插 USB 口时别卡住
  operator bool() const { return true; }
};
inline LogTee logTee;

#undef Serial
#define Serial logTee
