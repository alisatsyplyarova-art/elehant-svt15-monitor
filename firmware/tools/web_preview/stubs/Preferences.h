// Хранилище не нужно: работают значения по умолчанию
#pragma once
#include "Arduino.h"
class Preferences {
 public:
  bool begin(const char*, bool) { return false; }
  void end() {}
  void clear() {}
  void remove(const char*) {}
  size_t getBytesLength(const char*) { return 0; }
  size_t getBytes(const char*, void*, size_t) { return 0; }
  size_t putBytes(const char*, const void*, size_t n) { return n; }
  String getString(const char*, const char* d) { return d; }
  void putString(const char*, const String&) {}
  bool getBool(const char*, bool d) { return d; }
  uint8_t getUChar(const char*, uint8_t d) { return d; }
  uint16_t getUShort(const char*, uint16_t d) { return d; }
  int16_t getShort(const char*, int16_t d) { return d; }
  uint32_t getUInt(const char*, uint32_t d) { return d; }
  void putBool(const char*, bool) {}
  void putUChar(const char*, uint8_t) {}
  void putUShort(const char*, uint16_t) {}
  void putShort(const char*, int16_t) {}
  void putUInt(const char*, uint32_t) {}
};
