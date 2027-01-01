// В Telegram с компьютера ничего не отправляется
#pragma once
#include "WiFiClientSecure.h"
struct HTTPClient {
  void setConnectTimeout(int) {}
  void setTimeout(int) {}
  bool begin(WiFiClientSecure&, const String&) { return false; }
  void addHeader(const char*, const char*) {}
  int GET() { return 0; }
  template <class T> int POST(const T&) { return 0; }
  String getString() { return ""; }
  void end() {}
};
