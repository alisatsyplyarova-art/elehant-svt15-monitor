#pragma once
#include "Arduino.h"
#define WL_CONNECTED 3
#define WIFI_STA 1
#define WIFI_AP_STA 3
#define WIFI_SCAN_RUNNING (-1)
#define WIFI_SCAN_FAILED (-2)
enum arduino_event_id_t { ARDUINO_EVENT_WIFI_STA_DISCONNECTED, ARDUINO_EVENT_WIFI_STA_GOT_IP,
                          ARDUINO_EVENT_WIFI_AP_STACONNECTED, ARDUINO_EVENT_WIFI_AP_STADISCONNECTED };
struct arduino_event_info_t { struct { uint8_t reason; } wifi_sta_disconnected; };
struct IPAddress { const char* s; String toString() const { return s; } };
struct StubWiFi {
  bool up = false;
  int scan = WIFI_SCAN_FAILED;
  template <class F> void onEvent(F) {}
  void mode(int) {}
  void softAP(const char*, const char*, int, int, int) {}
  void softAPdisconnect(bool) {}
  void disconnect(bool = false) {}
  void setAutoReconnect(bool) {}
  void begin(const char*, const char*) {}
  int status() { return up ? WL_CONNECTED : 0; }
  int channel() { return 6; }
  int softAPgetStationNum() { return 1; }
  IPAddress softAPIP() { return {"192.168.4.1"}; }
  IPAddress localIP() { return {"192.168.1.47"}; }
  int RSSI() { return -58; }
  // поиск: первый ответ «идёт», второй с результатом
  int scanComplete() { return scan; }
  void scanNetworks(bool) { scan = 4; }
  void scanDelete() { scan = WIFI_SCAN_FAILED; }
  String SSID(int i) { const char* n[] = {"Home_24", "TP-Link_5A10", "Home_24", "Длинное название домашней"}; return n[i]; }
  int RSSI(int i) { const int r[] = {-58, -71, -80, -84}; return r[i]; }
};
static StubWiFi WiFi;
