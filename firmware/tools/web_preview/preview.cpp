// Открывает веб-страницы прошивки на компьютере, теми же функциями, что работают на плате.
// Запуск: run.sh [порт] [empty], затем http://127.0.0.1:8080/. С empty: новая плата без счётчиков.
#include <sys/time.h>
#include "stubs/Arduino.h"
#define BOARD_ESP32C3 1
#define BOARD_ESP32 2
#define BOARD_ESP32T 3
#define BOARD_ESP32S 4
#define BOARD_TYPE 1
#define DISPLAY_LCD5110 1
#define DISPLAY_ST7735 2
#define DISPLAY_ST7789 3
#define DISPLAY_TYPE 2
#define SVT_WDT_WIFI_MIN 0
#define SVT_AP_OFF_MIN 15
// часы компьютера не трогаем, храним сдвиг
static time_t g_shift = 0;
#define SVT_TIME() (time(nullptr) + g_shift)
#define SVT_SETTIME(e) (g_shift = (e) - time(nullptr))
#include "monitor_web.h"

int g_port = 8080;
uint32_t millis() {   // плата «работает» пять суток
  timeval t;
  gettimeofday(&t, nullptr);
  static const time_t t0 = t.tv_sec;
  return 432000000u + (uint32_t)((t.tv_sec - t0) * 1000 + t.tv_usec / 1000);
}

static MeterData meter(uint8_t type, uint32_t id, double t1, double t2, bool two, int bat, int rssi, uint32_t ageS) {
  MeterData m;
  m.type = type; m.id = id; m.t1 = t1; m.t2 = t2; m.twoTariff = two;
  m.hasT1 = m.valid = true; m.hasT2 = two; m.hasTemp = type != 1;
  m.temp = 21.4f; m.battery = (uint8_t)bat; m.rssi = (int8_t)rssi; m.fw = 1.5f;
  m.lastSeenMs = millis() - ageS * 1000;
  return m;
}

int main(int argc, char** argv) {
  if (argc > 1) g_port = atoi(argv[1]);
  bool empty = argc > 2;
  static MeterManager meters;
  static WifiManager wifi;
  static TimeManager clk;
  static HistoryManager hist;
  static AlertManager alerts;
  static MeterCfgStore store;
  static TelegramManager tg;
  static Svt15Web web;
  clk.begin();
  clk.setTz(180, false);
  hist.begin(&clk, &meters);
  alerts.begin(&meters, &clk);
  wifi.begin(false);
  tg.begin(&meters, &alerts, &clk, &wifi, &store);
  if (!empty) {
    uint8_t n;
    meters.update(meter(2, 12345678, 123.45, 234.56, true, 87, -67, 42), &n);
    MeterData mem = meter(2, 87654321, 48.207, 91.3, true, 12, -88, 260);
    mem.mem = 3;                     // показания после включения: «Из памяти»
    meters.update(mem, &n);
    meters.update(meter(1, 5550123, 1204.87, 0, false, 64, -79, 400000), &n);
    // История как на плате: запись каждые 2 часа и в 23:55, неделю назад трое суток плата была выключена
    static const double DAYUSE[12] = {0, 0, 0, 30, 24, 8, 6, 9, 8, 14, 34, 17};   // литры за два часа
    double a = 110, b = 210, gas = 1100;
    for (int d = 40; d >= 0; d--) {
      char day[11];
      TimeManager::fmtDate(clk.local() - d * 86400, day);
      bool off = d >= 12 && d <= 14;
      for (int h = 0; h <= 12; h++) {
        if (d == 0 && h * 120 > (int)clk.minuteOfDay()) break;
        char l[200];
        if (!off) {
          snprintf(l, sizeof(l), "%s,12345678,2,%.3f,%.3f,21.4,87,-67,0,%02d:%s\n%s,5550123,1,%.3f,,,64,-79,0,%02d:%s\n",
                   day, a, b, h == 12 ? 23 : h * 2, h == 12 ? "55" : "00", day, gas, h == 12 ? 23 : h * 2, h == 12 ? "55" : "00");
          LittleFS.main += l;
        } else if (h == 12) {
          snprintf(l, sizeof(l), "%s,12345678,2,%.3f,%.3f,21.4,87,-67,999,23:55\n", day, a, b);
          LittleFS.main += l;
        }
        if (h < 12) {
          double k = 0.7 + ((d * 7 + h * 3) % 10) * 0.07;
          a += DAYUSE[h] * k * 0.4 / 1000;
          b += DAYUSE[h] * k / 1000;
          gas += 0.1 + k * 0.1;
        }
      }
    }
    wifi.saveSta("Home_24", "password", true);
    WiFi.up = true;
    tg.cfg.token = "123456789:EXAMPLE_TOKEN_FOR_PREVIEW";
    tg.cfg.chat = "-100200300";
    tg.cfg.botName = "example_bot";
    tg.cfg.enabled = true;
  } else {
    g_shift = -time(nullptr);
  }
  web.begin(&meters, &wifi, &clk, &hist, &alerts, &store, &tg);
  for (;;) { alerts.loop(); web.loop(); }
}
