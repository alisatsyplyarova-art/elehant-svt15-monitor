// История показаний: файл в памяти
#pragma once
#include "Arduino.h"
#define FILE_READ "r"
#define FILE_WRITE "w"
#define FILE_APPEND "a"
struct File {
  std::string* d = nullptr;
  size_t p = 0;
  explicit operator bool() const { return d != nullptr; }
  bool available() { return p < d->size(); }
  size_t readBytesUntil(char c, char* b, size_t n) {
    size_t k = 0;
    while (p < d->size() && k < n) { char x = (*d)[p++]; if (x == c) break; b[k++] = x; }
    return k;
  }
  void print(const char* s) { *d += s; }
  void close() {}
};
struct StubFs {
  std::string main, tmp;
  bool begin(bool) { return true; }
  size_t totalBytes() { return 131072; }
  size_t usedBytes() { return 8192 + main.size(); }
  std::string& at(const char* n) { return strstr(n, ".tmp") ? tmp : main; }
  bool exists(const char* n) { return !at(n).empty(); }
  void remove(const char* n) { at(n).clear(); }
  void rename(const char* a, const char* b) { at(b) = at(a); at(a).clear(); }
  File open(const char* n, const char* m) { File f; f.d = &at(n); if (*m == 'w') f.d->clear(); return f; }
};
static StubFs LittleFS;
