// Заглушка Arduino для запуска веб-страниц прошивки на компьютере
#pragma once
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <string>
#define CONFIG_IDF_TARGET_ESP32C3 1
#define PROGMEM
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define LOW 0
#define HIGH 1
inline unsigned uxTaskGetStackHighWaterMark(void*) { return 4096; }
uint32_t millis();
inline void delay(uint32_t) {}
inline void pinMode(int, int) {}
inline int digitalRead(int) { return HIGH; }
inline void digitalWrite(int, int) {}
inline void configTime(long, int, const char*) {}
#define portMUX_TYPE int
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(m) ((void)(m))
#define portEXIT_CRITICAL(m) ((void)(m))

class String {
 public:
  String(const char* s = "") : s_(s ? s : "") {}
  String(const std::string& s) : s_(s) {}
  explicit String(int v) : s_(std::to_string(v)) {}
  size_t length() const { return s_.size(); }
  const char* c_str() const { return s_.c_str(); }
  bool reserve(size_t) { return true; }
  char operator[](size_t i) const { return i < s_.size() ? s_[i] : 0; }
  String& operator+=(const String& o) { s_ += o.s_; return *this; }
  String& operator+=(const char* o) { s_ += o; return *this; }
  String& operator+=(char c) { s_ += c; return *this; }
  friend String operator+(const String& a, const String& b) { return String(a.s_ + b.s_); }
  bool operator==(const String& o) const { return s_ == o.s_; }
  bool operator!=(const String& o) const { return s_ != o.s_; }
  bool operator==(const char* o) const { return s_ == o; }
  bool operator!=(const char* o) const { return s_ != o; }
  long toInt() const { return atol(s_.c_str()); }
  int indexOf(const char* f, size_t p = 0) const { return (int)s_.find(f, p); }
  int indexOf(char c, size_t p = 0) const { return (int)s_.find(c, p); }
  String substring(size_t a, size_t b) const { return String(s_.substr(a, b - a)); }
  void trim() {
    size_t a = s_.find_first_not_of(" \t\r\n"), b = s_.find_last_not_of(" \t\r\n");
    s_ = a == std::string::npos ? "" : s_.substr(a, b - a + 1);
  }
 private:
  std::string s_;
};

struct StubSerial {
  void printf(const char* f, ...) { va_list a; va_start(a, f); vfprintf(stderr, f, a); va_end(a); }
  void println(const char* s = "") { fprintf(stderr, "%s\n", s); }
  void print(const char* s) { fprintf(stderr, "%s", s); }
};
static StubSerial Serial0;
struct StubEsp {
  uint32_t getFreeHeap() { return 92000; }
  uint32_t getMinFreeHeap() { return 61000; }
  uint32_t getMaxAllocHeap() { return 40000; }
  void restart() {}
};
static StubEsp ESP;
