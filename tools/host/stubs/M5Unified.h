#pragma once
// Minimal M5Unified surface for the desktop harnesses (space, planet, sea and the whole game).
// Each harness defines M5Class::update() to suit how it drives the inputs.
#include "Arduino.h"
#include <stdarg.h>
#include <vector>
void hostLog(const char *fmt, ...);   // SpaceMantis's draw-call log (a no-op in harnesses that don't read it)
struct Vec3 { float x, y, z; };
struct ImuData { Vec3 accel; Vec3 gyro; };
namespace lgfx {                                   // just enough of LovyanGFX for the device-path syntax check
struct swap565_t { uint8_t h, l; };
struct Bus_SPI { struct config_t { uint32_t freq_write = 40000000; } c; const config_t& config() const { return c; } void config(const config_t& v) { c = v; } bool init() { return true; } };
}
struct HostPanel { void* getBus() { return nullptr; } };
struct HostDisplay { void setRotation(int) {} void setBrightness(int) {} void startWrite() {} void endWrite() {} void waitDMA() {}
  HostPanel* getPanel() { return nullptr; }
  template <class T> void pushImageDMA(int, int, int, int, const T*) {} };
class M5Canvas;
extern M5Canvas* g_hostLastCanvas;   // last canvas whose buffer was handed out
// A canvas: a real pixel buffer (the indexed pipeline's fallback writes into it) that also logs every draw call
// (SpaceMantis's harness renders its snapshots from that log: tools/host/space/render.py).
class M5Canvas {
 public:
  M5Canvas(HostDisplay*) {}
  void setColorDepth(int d) { depth_ = d; }
  void setPsram(bool) {}
  void* createSprite(int w, int h) { w_ = w; h_ = h; buf_.assign((size_t)w * h, 0); return buf_.data(); }
  void* getBuffer() { g_hostLastCanvas = this; return buf_.empty() ? nullptr : buf_.data(); }
  void pushSprite(HostDisplay*, int, int) { pushes++; }
  void pushSprite(int, int) { pushes++; hostLog("push\n"); }
  int width() const { return w_; }
  int height() const { return h_; }
  const uint16_t* pixels() const { return buf_.data(); }
  long pushes = 0;
  void fillSprite(uint16_t c) { hostLog("clear %u\n", c); }
  void fillRect(int x, int y, int w, int h, uint16_t c) { hostLog("fr %d %d %d %d %u\n", x, y, w, h, c); }
  void drawRect(int x, int y, int w, int h, uint16_t c) { hostLog("dr %d %d %d %d %u\n", x, y, w, h, c); }
  void fillRoundRect(int x, int y, int w, int h, int, uint16_t c) { fillRect(x, y, w, h, c); }
  void drawRoundRect(int x, int y, int w, int h, int, uint16_t c) { drawRect(x, y, w, h, c); }
  void fillCircle(int x, int y, int r, uint16_t c) { hostLog("fc %d %d %d %u\n", x, y, r, c); }
  void fillEllipse(int x, int y, int rx, int ry, uint16_t c) { hostLog("fe %d %d %d %d %u\n", x, y, rx, ry, c); }
  void drawEllipse(int x, int y, int rx, int ry, uint16_t c) { hostLog("de %d %d %d %d %u\n", x, y, rx, ry, c); }
  void drawCircle(int x, int y, int r, uint16_t c) { hostLog("dc %d %d %d %u\n", x, y, r, c); }
  void drawLine(int a, int b, int c2, int d, uint16_t c) { hostLog("dl %d %d %d %d %u\n", a, b, c2, d, c); }
  void drawPixel(int x, int y, uint16_t c) { hostLog("dp %d %d %u\n", x, y, c); }
  void fillTriangle(int a, int b, int c2, int d, int e, int f, uint16_t c) { hostLog("ft %d %d %d %d %d %d %u\n", a, b, c2, d, e, f, c); }
  void setTextColor(uint16_t c) { col_ = c; }
  void setTextSize(int s) { size_ = s; }
  void setCursor(int x, int y) { cx_ = x; cy_ = y; }
  void print(const char *s) { hostLog("tx %d %d %d %u %s\n", cx_, cy_, size_, col_, s); cx_ += (int)strlen(s) * 6 * size_; }
  void printf(const char *fmt, ...) __attribute__((format(printf, 2, 3))) {
    char b[256]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap); print(b);
  }
 private:
  int w_ = 0, h_ = 0, depth_ = 16;
  std::vector<uint16_t> buf_;
  int cx_ = 0, cy_ = 0, size_ = 1; uint16_t col_ = 0xFFFF;
};
namespace m5 {                                    // (signatures as in M5Unified's IMU_Class.hpp / MPU6886_Class)
enum imu_t { imu_none, imu_unknown, imu_sh200q, imu_mpu6050, imu_mpu6886, imu_mpu9250, imu_bmi270 };
struct IMU_Base { virtual ~IMU_Base() {} };
struct MPU6886_Class : IMU_Base { enum Fodr { ODR_1kHz = 0, ODR_500Hz = 1 }; void enableFIFO(Fodr) {} };
}
struct HostImu {
  ImuData data{{0, 0, 1}, {0, 0, 0}};
  float tempC = 30.f;                              // tests can warm the chip up
  bool isEnabled() { return true; }
  bool loadOffsetFromNVS() { return true; }
  bool update() { return true; }
  ImuData getImuData() { return data; }
  bool getTemp(float* t) { *t = tempC; return true; }
  m5::imu_t getType() const { return m5::imu_mpu6886; }
  m5::IMU_Base* getImuInstancePtr(int) const { return nullptr; }
};
struct HostPower { int last = 0; long changes = 0; void setVibration(int v) { if (v != last) changes++; last = v; } };
struct HostSpkCfg { uint32_t sample_rate = 48000; uint8_t task_priority = 2; uint8_t task_pinned_core = 255; size_t dma_buf_len = 256; size_t dma_buf_count = 8; };
struct HostSpeaker {
  HostSpkCfg cfg; HostSpkCfg config() const { return cfg; } void config(const HostSpkCfg& c) { cfg = c; }
  bool en = false; long blocks = 0;
  bool isEnabled() { return en; } bool begin() { en = true; return true; } void end() { en = false; }
  void setVolume(int) {} size_t isPlaying(int) { return 0; }
  bool playRaw(const int16_t*, size_t, uint32_t, bool, uint32_t, int, bool) { blocks++; return true; }
};
// Touch, two ways: the planet and sea harnesses hold a finger down (down / x / y) and the detail is derived;
// the space harness writes the detail itself (d). pressed = went down this frame, press = is down.
struct TouchDetail {
  int x = 0, y = 0; bool pressed = false, press = false, released = false;
  bool wasPressed() const { return pressed; }
  bool isPressed() const { return press; }
  bool wasReleased() const { return released; }
};
struct HostTouch {
  bool down = false, prev = false; int x = 160, y = 120;
  TouchDetail d;
  TouchDetail getDetail() {
    if (!down && !prev) return d;
    TouchDetail t; t.x = x; t.y = y; t.press = down; t.pressed = down && !prev; t.released = !down && prev; return t;
  }
};
struct HostRtcDT { struct { int year = 2026, month = 10, date = 19; } date; struct { int hours = 18, minutes = 40; } time; };
struct HostRtc { HostRtcDT getDateTime() { return HostRtcDT(); } };
// Buttons: tests set the edge flags for one frame (each harness clears them in M5Class::update()).
struct HostBtn {
  bool pressed = false, clicked = false, hold = false, down = false;
  bool &p = pressed, &click = clicked;            // the space harness's names for the same flags
  bool wasPressed() const { return pressed; } bool wasClicked() const { return clicked; } bool wasHold() const { return hold; }
  bool isPressed() const { return down; } void setHoldThresh(int) {}
  void clear() { pressed = clicked = hold = false; }
};
struct HostCfg { bool output_power = false, internal_imu = false, internal_mic = false, internal_spk = false; };
struct M5Class {
  HostDisplay Display; HostImu Imu; HostPower Power; HostSpeaker Speaker; HostTouch Touch; HostBtn BtnA, BtnB, BtnC; HostRtc Rtc;
  HostCfg config() { return {}; }
  void begin(HostCfg) {}
  void update();
  bool touchLatch = false;
};
extern M5Class M5;
