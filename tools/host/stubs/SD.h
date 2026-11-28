#pragma once
// Host stand-in for the ESP32 SD library: files live under ./sdcard/
#include <stdio.h>
#include <string>
#include <stdint.h>
#include <stddef.h>
#include "SPI.h"
#define FILE_READ "rb"
#define FILE_WRITE "wb"
#define FILE_APPEND "ab"
#define GPIO_NUM_4 4
class File {
 public:
  File(FILE *f = nullptr) : f_(f) {}
  operator bool() const { return f_ != nullptr; }   // (not explicit: as in the ESP32 library)
  size_t write(const uint8_t *b, size_t n) { return f_ ? fwrite(b, 1, n, f_) : 0; }
  size_t read(uint8_t *b, size_t n) { return f_ ? fread(b, 1, n, f_) : 0; }
  void close() { if (f_) fclose(f_); f_ = nullptr; }
  // the rest of the device API (the device-path syntax check; the harnesses' code paths don't use these)
  int read() { return f_ ? fgetc(f_) : -1; }
  int available() { if (!f_) return 0; long p = ftell(f_); fseek(f_, 0, SEEK_END); long e = ftell(f_); fseek(f_, p, SEEK_SET); return (int)(e - p); }
  size_t size() { if (!f_) return 0; long p = ftell(f_); fseek(f_, 0, SEEK_END); long e = ftell(f_); fseek(f_, p, SEEK_SET); return (size_t)e; }
  size_t print(const char *s) { return f_ ? fputs(s, f_) >= 0 : 0; }
  bool isDirectory() const { return false; }
  const char *name() const { return ""; }
  File openNextFile() { return File(); }
 private:
  FILE *f_;
};
class SDClass {
 public:
  bool present = true;
  bool begin(int, SPIClass &, int);
  bool exists(const char *p);
  bool mkdir(const char *p);
  File open(const char *p, const char *mode = FILE_READ);
  bool remove(const char *p);
  bool rename(const char *a, const char *b);
  std::string root = "sdcard";
};
extern SDClass SD;
