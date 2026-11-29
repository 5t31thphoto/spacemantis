#pragma once
#include <stddef.h>
#include <stdint.h>
class Preferences {
 public:
  bool begin(const char *ns, bool ro);
  void end() {}
  bool isKey(const char *) { return false; }
  bool remove(const char *) { return true; }
  size_t putBytes(const char *k, const void *v, size_t n);
  size_t getBytesLength(const char *k);
  size_t getBytes(const char *k, void *v, size_t n);
  // the typed values (the device-path syntax check: tools/host/devcheck.sh; no harness stores these)
  size_t putBool(const char *, bool) { return 1; } bool getBool(const char *, bool d = false) { return d; }
  size_t putUInt(const char *, uint32_t) { return 4; } uint32_t getUInt(const char *, uint32_t d = 0) { return d; }
  size_t putUChar(const char *, uint8_t) { return 1; } uint8_t getUChar(const char *, uint8_t d = 0) { return d; }
  size_t putChar(const char *, int8_t) { return 1; } int8_t getChar(const char *, int8_t d = 0) { return d; }
  size_t putFloat(const char *, float) { return 4; } float getFloat(const char *, float d = 0) { return d; }
 private:
  const char *ns_ = "";
};
