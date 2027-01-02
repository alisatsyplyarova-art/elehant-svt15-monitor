// Версия 3.2.36, изменения: новый цветной экран: общий и горячая крупно,
// после включения сразу главный экран с последними сохранёнными показаниями,
// окна тревоги, напоминания и информации (UP+DOWN коротко), русский текст, без мерцания.
// Monitor Elehant (monitor_elehant): BLE-приём (пассивный) + таблица счётчиков + дисплей + Wi-Fi AP+STA + WEB + Serial0
// Плата и дисплей выбираются ниже (BOARD_TYPE, DISPLAY_TYPE). Пины: monitor_boards.h, общие настройки: monitor_profile.h

// ======================= ВЫБОР ПЛАТЫ =======================
//   1 = ESP32-C3 (режим экономии ОЗУ), в Arduino IDE: ESP32C3 Dev Module
//   2 = ESP32 классический (DevKit),   в Arduino IDE: ESP32 Dev Module
//   3 = ESP32-T (плата T-Display со встроенным дисплеем), в Arduino IDE: ESP32 Dev Module
//   4 = ESP32-S (ESP32-S3 Dual Type-C),   в Arduino IDE: ESP32S3 Dev Module
#define BOARD_ESP32C3 1
#define BOARD_ESP32   2
#define BOARD_ESP32T  3
#define BOARD_ESP32S  4
#ifndef BOARD_TYPE
#define BOARD_TYPE    1   // <-- ВЫБОР ПЛАТЫ: 1, 2, 3 или 4
#endif
// ===========================================================

// ===================== ВЫБОР ДИСПЛЕЯ =====================
//   1 = Nokia 5110 (монохромный 84x48)
//   2 = цветной TFT 1.77" 160x128 (ST7735)
//   3 = цветной TFT на ST7789
#define DISPLAY_LCD5110 1
#define DISPLAY_ST7735  2
#define DISPLAY_ST7789  3
#ifndef DISPLAY_TYPE
#define DISPLAY_TYPE    2   // <-- ВЫБОР ДИСПЛЕЯ: 1, 2 или 3
#endif
// У платы ESP32-T дисплей встроенный (ST7789): выбор игнорируется
#if BOARD_TYPE == BOARD_ESP32T
  #undef DISPLAY_TYPE
  #define DISPLAY_TYPE DISPLAY_ST7789
#endif
// =========================================================

// ===================== НАСТРОЙКИ ПЛАТЫ =====================
// Сторож Wi-Fi: если домашняя сеть настроена, но не подключается дольше этого времени (минут),
// плата перезапускается. Точка доступа продолжает работать до перезапуска.
// 0 — сторож выключен: без домашней сети плата не перезапускается, а продолжает попытки подключения.
#define SVT_WDT_WIFI_MIN 0
// Точка доступа выключается через столько минут после подключения к домашней сети (0 — не выключать).
#define SVT_AP_OFF_MIN 15
// Сторож зависания: если программа остановилась на столько секунд, плата перезапускается.
#define SVT_HANG_SEC 300
// ===========================================================

#include "monitor_profile.h"
#include "monitor_common.h"
#if SVT_BLE_NIMBLE
  #include <NimBLEDevice.h>
#else
  #include <BLEDevice.h>
  #include <BLEScan.h>
  #include <BLEAdvertisedDevice.h>
#endif
#include "monitor_decoder.h"
#include "monitor_meters.h"
#include "monitor_time.h"
#include "monitor_history.h"
#include "monitor_alarms.h"
#include "monitor_wifi.h"
#include "monitor_web.h"
#include "monitor_captive.h"
#include "monitor_buttons.h"
#include "monitor_service.h"
#include "monitor_ota.h"

#if DISPLAY_TYPE == DISPLAY_LCD5110
  #include "monitor_lcd5110.h"
  typedef Svt15Lcd Svt15Display;
#else
  #include "monitor_tft.h"
  typedef Svt15Tft Svt15Display;
#endif

#include <esp_task_wdt.h>

Svt15Display display;
MeterManager meters;
TimeManager clk;
HistoryManager history;
AlertManager alerts;
WifiManager wifi;
Svt15Web web;
CaptiveDns captive;
MeterCfgStore store;
TelegramManager tg;
ServiceMenu svc;
OtaManager ota;
Buttons buttons;
#if !SVT_BLE_NIMBLE
BLEScan* scan;
#endif
uint8_t current = 0;
uint8_t infoPage = 0;     // окно информации: 0 закрыто, 1 счётчик, 2 сеть и прибор
uint32_t infoMs = 0;      // последнее нажатие в окне информации

// ---------- очередь событий: BLE-задача только кладёт данные, печать в loop() ----------
struct PacketEvent {
  MeterData m;        // как декодировано из пакета
  uint8_t raw[19];
  uint8_t rawLen;
  int8_t idx;         // индекс в таблице
  uint8_t total;      // счётчиков в таблице
};
PacketEvent evq[SVT_EVQ_SIZE];
volatile uint8_t evHead = 0, evTail = 0;

// ---------- BLE ----------
// Обработка одного BLE-объявления (общая для обеих BLE-библиотек)
static void handleAdvert(const uint8_t* mfg, size_t len, int rssi) {
  if (len == 0) return;

  MeterData m;
  if (!decodeSVT15(mfg, len, m)) return;
  m.rssi = rssi;
  m.lastSeenMs = millis();

  uint8_t total = 0;
  int idx = meters.update(m, &total);
  if (idx < 0) return;   // таблица полна

  uint8_t next = (evHead + 1) % SVT_EVQ_SIZE;
  if (next == evTail) return;   // очередь занята: печать пропускаем
  PacketEvent& e = evq[evHead];
  e.m = m;
  e.rawLen = len > 19 ? 19 : len;
  memcpy(e.raw, mfg, e.rawLen);
  e.idx = idx;
  e.total = total;
  evHead = next;
}

#if SVT_BLE_NIMBLE
// NimBLE-Arduino 2.x: сканирование идёт непрерывно в собственной задаче библиотеки
class NimCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* dev) override {
    std::string mfg = dev->getManufacturerData();
    handleAdvert((const uint8_t*)mfg.data(), mfg.size(), dev->getRSSI());
  }
};
static NimCallbacks nimCallbacks;

static bool bleOn = false;
static uint32_t bleRetryMs = 0;

static bool bleStart() {
  if (bleOn) return true;
  bleRetryMs = millis();
  if (!NimBLEDevice::init("")) {
    SVT_SERIAL.println("BLE: start failed, will retry");
    return false;
  }
  NimBLEScan* s = NimBLEDevice::getScan();
  s->setScanCallbacks(&nimCallbacks, false);  // повторы фильтруются, фильтр сбрасывается перезапуском скана
  s->setActiveScan(false);                    // пассивное сканирование
  s->setInterval(SVT_BLE_SCAN_INTERVAL_MS);
  s->setWindow(SVT_BLE_SCAN_WINDOW_MS);
  s->setMaxResults(0);                        // результаты в памяти не копить
  s->start(0, false, true);                   // 0: сканировать до остановки (перезапуск раз в 5 с в loop())
  bleOn = true;
  return true;
}

// Для HTTPS (monitor_telegram.h): выключить Bluetooth и вернуть его память, затем включить снова
static bool bleRadio(bool on) {
  if (on) return bleStart();
  if (!bleOn) return true;
  NimBLEDevice::getScan()->stop();
  bleOn = false;
  return NimBLEDevice::deinit(true);
}
#else
class MyCallbacks : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice device) {
    String mfg = device.getManufacturerData();
    handleAdvert((const uint8_t*)mfg.c_str(), mfg.length(), device.getRSSI());
  }
};

void scanTask(void*) {
  for (;;) {
    scan->start(5, false);
    scan->clearResults();
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}
#endif

// ---------- память ----------
// Свободно сейчас, минимум с запуска и самый большой свободный блок
static void heapNote(const char* where) {
  SVT_SERIAL.printf("Heap %-8s free=%u min=%u maxBlock=%u\n", where, (unsigned)ESP.getFreeHeap(),
                    (unsigned)ESP.getMinFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
}

// ---------- кнопки ----------
bool pressed(uint8_t pin) {
  static uint32_t last[2] = {0, 0};
  uint8_t i = (pin == BTN_UP_PIN) ? 0 : 1;
  if (digitalRead(pin) == LOW && millis() - last[i] > 200) {
    last[i] = millis();
    return true;
  }
  return false;
}

// Один счётчик: UP листает главный экран, счётчик, сеть и прибор по кругу, DOWN в обратную сторону
static uint8_t infoStep(uint8_t page, BtnEvent ev) { return (page + (ev == BTN_UP ? 1 : 2)) % 3; }

// Проверка подключения кнопок: в Serial видно, какой вывод замкнулся на GND и какое нажатие распознано
static void buttonLog(BtnEvent ev) {
  static uint8_t last = 0;
  static uint32_t ms = 0;
  uint8_t s = (digitalRead(BTN_UP_PIN) == LOW ? 1 : 0) | (digitalRead(BTN_DOWN_PIN) == LOW ? 2 : 0);
  if (s != last && millis() - ms >= 30) {
    last = s;
    ms = millis();
    SVT_SERIAL.printf("BTN: UP GPIO%d=%s DOWN GPIO%d=%s\n", BTN_UP_PIN, s & 1 ? "pressed" : "-", BTN_DOWN_PIN, s & 2 ? "pressed" : "-");
  }
  static const char* const names[] = {"", "UP", "DOWN", "both", "both 3 s"};
  if (ev != BTN_NONE) SVT_SERIAL.printf("BTN: %s\n", names[ev]);
}

// Главный экран до запуска Bluetooth и Wi-Fi: показания из памяти, ждать первый пакет не нужно
void firstScreen() {
  WifiInfo wi;
  wi.enabled = true;
  strcpy(wi.state, "start");
  display.setWifiInfo(wi);
  ClockInfo ci;
  clk.fillInfo(ci);
  display.setClock(ci);
  MeterData m;
  if (meters.get(0, m)) {
    display.setTariffLabels(store.customName(m.type, m.id, 1), store.customName(m.type, m.id, 2));
    display.showMeter(m, 0, meters.count());
  } else {
    display.showSearching();
  }
  SVT_SERIAL.printf("First screen: %lu ms\n", (unsigned long)millis());
}

void setup() {
  SVT_SERIAL.begin(115200);
  pinMode(BTN_UP_PIN, BTN_UP_MODE);
  pinMode(BTN_DOWN_PIN, BTN_DOWN_MODE);

  SVT_SERIAL.println();
  SVT_SERIAL.println("monitor_elehant " SVT15_LCD_VERSION " start");
  SVT_SERIAL.println("Board: " BOARD_NAME);
  SVT_SERIAL.printf("Reset reason: %d\n", (int)esp_reset_reason());   // 1 питание, 3 программа, 4 сбой, 5-7 сторож, 9 просадка питания
#if SVT_BLE_NIMBLE
  SVT_SERIAL.println("BLE: NimBLE");
#else
  SVT_SERIAL.println("BLE: built-in (Bluedroid)");
#endif

  // UP+DOWN при включении 5 сек: заводские SSID и пароль AP
  bool resetAp = svtApRecoveryRequested();
  if (resetAp) SVT_SERIAL.println("AP parameters reset to factory");

  heapNote("boot");
  display.begin();
#if SVT_SELFTEST
  display.selfTest();
#endif
  clk.begin();                          // часовой пояс и NTP из памяти
  meters.begin();                       // восстановить счётчики из памяти
  SVT_SERIAL.printf("Restored meters: %u\n", meters.count());
  store.begin();                        // настройки и названия счётчиков
  firstScreen();                        // сразу главный экран с последними сохранёнными показаниями
  history.begin(&clk, &meters);         // LittleFS и история
  alerts.begin(&meters, &clk);          // тревоги и напоминания
  tg.begin(&meters, &alerts, &clk, &wifi, &store);
  heapNote("meters");

#if SVT_BLE_NIMBLE
  bleStart();
  svtRadio = bleRadio;
#else
  BLEDevice::init("");
  scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(new MyCallbacks());
  scan->setActiveScan(false);  // пассивное сканирование
  xTaskCreate(scanTask, "scan", SVT_SCAN_STACK, NULL, 1, NULL);
#endif

  heapNote("ble");
  wifi.begin(resetAp);                  // точка доступа
  web.begin(&meters, &wifi, &clk, &history, &alerts, &store, &tg);   // WEB-интерфейс
  ota.begin(&web.server(), history.ok(), [](int pct, const char* text) { display.showUpdate(pct, text); },
            []() { meters.save(); });   // обновление по воздуху: страница /update
  display.setUpdateCode(ota.code());
  svc.begin(&wifi);
#if SVT_FAKE_INTERNET
  captive.begin();                      // DNS точки доступа: любое имя -> адрес платы
#endif
  SVT_SERIAL.printf("AP: SSID=%s IP=%s\n", wifi.apSsid().c_str(), wifi.apIp().c_str());
  if (wifi.staEnabled()) SVT_SERIAL.printf("STA: connecting to %s\n", wifi.staSsid().c_str());
  heapNote("web");
  esp_task_wdt_config_t wd = {};
  wd.timeout_ms = SVT_HANG_SEC * 1000UL;
  wd.trigger_panic = true;
  if (esp_task_wdt_reconfigure(&wd) == ESP_OK) enableLoopWDT();
}

void loop() {
  web.loop();
#if SVT_FAKE_INTERNET
  captive.loop();
#endif

  // печать принятых пакетов
  while (evTail != evHead) {
    PacketEvent& e = evq[evTail];
#if SVT_DEBUG
    svt15PrintRaw(e.m, e.raw, e.rawLen);
#endif
    MeterData merged;
    if (meters.get(e.idx, merged)) svt15PrintSerial(merged, e.idx, e.total);
    evTail = (evTail + 1) % SVT_EVQ_SIZE;
  }

  // кнопки: одиночные (переключение или подтверждение тревоги), обе коротко (подтвердить все
  // или открыть окно информации), обе удерживать 3 с (сервисное меню). В сервисном меню кнопки управляют меню.
  uint8_t cnt = meters.count();
  BtnEvent ev = buttons.poll();
  buttonLog(ev);
  if (svc.active()) {
    svc.onEvent(ev);
  } else if (ev == BTN_BOTH_LONG) {
    svc.open();
  } else if (ev == BTN_BOTH) {
    if (alerts.visibleCount() > 0) alerts.ackAll();
#if DISPLAY_TYPE != DISPLAY_LCD5110
    else { infoPage = infoPage ? 0 : 1; infoMs = millis(); }   // окно информации: открыть или закрыть
  } else if (infoPage && alerts.visibleCount() == 0 && (ev == BTN_UP || ev == BTN_DOWN)) {
    if (cnt <= 1) infoPage = infoStep(infoPage, ev);           // один счётчик: после последней страницы главный экран
    else infoPage = infoPage == 1 ? 2 : 1;
    infoMs = millis();
  } else if (cnt <= 1 && alerts.visibleCount() == 0 && (ev == BTN_UP || ev == BTN_DOWN)) {
    infoPage = infoStep(0, ev);                                // листать нечего: кнопка открывает окно информации
    infoMs = millis();
#endif
  } else if (ev == BTN_UP || ev == BTN_DOWN) {
    if (alerts.visibleCount() > 0 && SVT_ACK_SINGLE_BUTTON) alerts.ackCurrent();
    else if (cnt) current = (ev == BTN_UP) ? (current + 1) % cnt : (current + cnt - 1) % cnt;
  }
  if (cnt && current >= cnt) current = 0;
  // окно информации закрывается само через минуту; тревога и меню важнее
  if (infoPage && (svc.active() || alerts.visibleCount() > 0 || millis() - infoMs > 60000UL)) infoPage = 0;
  svc.loop();
  ota.loop();
  tg.loop();

  // экран
  static uint32_t lastDraw = 0;
  if (ev != BTN_NONE) lastDraw = millis() - 1000UL;   // на кнопку экран отвечает сразу
  if (millis() - lastDraw > 500) {
    lastDraw = millis();
    WifiInfo wi;
    wifi.fillInfo(wi);
    display.setWifiInfo(wi);
    AlertInfo ai;
    alerts.current(ai);
    display.setAlert(ai);
    ClockInfo ci;
    clk.fillInfo(ci);
    display.setClock(ci);
    MeterData m;
    if (svc.active()) {
      MenuView v;
      svc.build(v);
      display.showMenu(v);
    } else if (ota.showCode()) {
      display.showCode();
#if DISPLAY_TYPE != DISPLAY_LCD5110
    } else if (infoPage) {
      bool ok = cnt && meters.get(current, m);
      display.showInfo(infoPage, ok ? &m : nullptr);
#endif
    } else if (cnt && meters.get(current, m)) {
      display.setTariffLabels(store.customName(m.type, m.id, 1), store.customName(m.type, m.id, 2));
      display.showMeter(m, current, cnt);
    } else {
      display.showSearching();
    }
  }

  meters.loop();   // сохранение в память
  clk.loop(wifi.staConnected());   // NTP, когда есть домашняя сеть
  history.loop();                  // запись истории раз в сутки
  alerts.loop();                   // тревоги и напоминания

#if SVT_BLE_NIMBLE
  // Перезапуск сканирования раз в 5 секунд: сбрасывает фильтр повторов (обновляются RSSI и возраст данных)
  // и очищает результаты, поэтому память под них не растёт
  static uint32_t lastScan = 0;
  if (!bleOn) {
    if (millis() - bleRetryMs > 30000UL) bleStart();
  } else if (millis() - lastScan > 5000UL) {
    lastScan = millis();
    NimBLEScan* s = NimBLEDevice::getScan();
    s->stop();
    s->clearResults();
    s->start(0, false, true);
  }
#endif

  // Аварийное восстановление AP и после запуска: в первые 30 секунд удерживать UP+DOWN 5 секунд.
  // Нужно для платы, где кнопка занята загрузчиком (BOOT на ESP32-T).
  static uint32_t bothSince = 0;
  static bool recovered = false;
  if (!recovered && millis() < 30000UL) {
    if (digitalRead(BTN_UP_PIN) == LOW && digitalRead(BTN_DOWN_PIN) == LOW) {
      if (bothSince == 0) bothSince = millis();
      else if (millis() - bothSince >= 5000UL) {
        recovered = true;
        wifi.factoryApReset();
      }
    } else {
      bothSince = 0;
    }
  }

  // Память раз в минуту: свободно сейчас и минимум с момента запуска
  static uint32_t lastHeap = 0;
  if (millis() - lastHeap > (millis() < 60000UL ? 10000UL : 60000UL)) {
    lastHeap = millis();
    SVT_SERIAL.printf("Heap: free=%u min=%u maxBlock=%u stack=%u up=%lus apClients=%d sta=%s\n", (unsigned)ESP.getFreeHeap(),
                      (unsigned)ESP.getMinFreeHeap(), (unsigned)ESP.getMaxAllocHeap(),
                      (unsigned)uxTaskGetStackHighWaterMark(nullptr), (unsigned long)(millis() / 1000UL), wifi.apClients(),
                      wifi.staConnected() ? "up" : "down");
  }
}
