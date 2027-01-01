// Рисует экраны прошивки в файлы PPM теми же функциями, что работают на плате.
// Сборка и запуск: make_preview.sh
#include "stubs/Arduino.h"
#define BOARD_ESP32C3 1
#define BOARD_ESP32 2
#define BOARD_ESP32T 3
#define BOARD_ESP32S 4
#define BOARD_TYPE 4
#define DISPLAY_ST7735 2
#define DISPLAY_ST7789 3
#define DISPLAY_TYPE 3
#define private public
#include "monitor_tft.h"
#undef private
#include <string>

uint32_t g_ms = 400000000;
int Adafruit_ST7789::W = 0, Adafruit_ST7789::H = 0;

static void dump(Svt15Tft& d, const std::string& path) {
  FILE* f = fopen(path.c_str(), "wb");
  if (!f) { perror(path.c_str()); exit(1); }
  fprintf(f, "P6 %d %d 255\n", d.w_, d.h_);
  for (uint16_t p : d.tft_.px) {
    uint8_t c[3] = {uint8_t((p >> 11) * 255 / 31), uint8_t(((p >> 5) & 63) * 255 / 63), uint8_t((p & 31) * 255 / 31)};
    fwrite(c, 1, 3, f);
  }
  fclose(f);
}

static void menu(MenuView& v, const char* t, std::initializer_list<const char*> l, int sel) {
  v = MenuView();
  snprintf(v.title, sizeof(v.title), "%s", t);
  for (auto s : l) snprintf(v.line[v.n++], sizeof(v.line[0]), "%s", s);
  v.sel = sel;
}

int main(int argc, char** argv) {
  std::string out = argc > 1 ? argv[1] : ".";
  const int sizes[][2] = {{160, 128}, {128, 160}, {240, 135}, {320, 170}, {240, 240}, {320, 240}, {240, 320}};
  for (auto& s : sizes) {
    Adafruit_ST7789::W = s[0];
    Adafruit_ST7789::H = s[1];
    Svt15Tft d;
    d.begin();
    std::string p = out + "/" + std::to_string(s[0]) + "x" + std::to_string(s[1]) + "_";
    d.showSplash(); dump(d, p + "splash.ppm");
    ClockInfo c; c.valid = true; c.year = 2027; c.mon = 1; c.day = 1; c.hour = 14; c.min = 5;
    WifiInfo w; w.enabled = w.connected = true; strcpy(w.ssid, "HomeWiFi"); strcpy(w.ip, "192.168.100.15"); strcpy(w.ap, "192.168.4.1");
    d.setClock(c); d.setWifiInfo(w);
    d.showSearching(); dump(d, p + "search.ppm");
    MeterData m; m.id = 12345678; m.valid = m.twoTariff = m.hasT1 = m.hasT2 = true;
    m.t1 = 123.456; m.t2 = 207.891; m.temp = 21.5; m.battery = 87; m.rssi = -72; m.lastSeenMs = g_ms - 300000;
    d.showMeter(m, 0, 3); dump(d, p + "two.ppm");
    // повторный кадр без изменений ничего не отправляет
    size_t n = d.tft_.pushed;
    d.showMeter(m, 0, 3);
    if (d.tft_.pushed != n) { fprintf(stderr, "лишняя отправка кадра\n"); return 1; }
    g_ms += 500;                       // двоеточие: меняется только шапка
    d.showMeter(m, 0, 3);
    if (d.tft_.pushed == n || d.tft_.pushed - n > (size_t)s[0] * 32) { fprintf(stderr, "перерисовано слишком много\n"); return 1; }
    g_ms -= 500;
    AlertInfo a; a.show = a.full = true; a.kind = 1; a.type = 4; a.phase = true; a.pos = 1; a.count = 2;
    strcpy(a.sn, "12345678"); strcpy(a.value, "520 л"); strcpy(a.detail, "горячая, лимит 500 л");
    a.twoTariff = a.hasT1 = a.hasT2 = true; a.t1 = m.t1; a.t2 = m.t2;
    d.setAlert(a); d.showMeter(m, 0, 3); dump(d, p + "alarm.ppm");
    a.full = false; d.setAlert(a); d.showMeter(m, 0, 3); dump(d, p + "strip.ppm");
    a.full = true; a.type = 5; strcpy(a.value, "-92 дБм"); strcpy(a.detail, "порог -85 дБм");
    d.setAlert(a); d.showMeter(m, 0, 3); dump(d, p + "weak.ppm");
    a.kind = 2; a.count = 1; d.setAlert(a); d.showMeter(m, 0, 3); dump(d, p + "reminder.ppm");
    d.setAlert(AlertInfo());
    MeterData big = m; big.t1 = 12345.6789; big.t2 = 98765.4321; big.dec = 4; big.battery = 12; big.rssi = -95; big.hasT2 = true;
    big.lastSeenMs = g_ms - 300000000;
    WifiInfo bad; bad.enabled = true; strcpy(bad.state, "bad pass");
    d.setWifiInfo(bad); d.setTariffLabels("Кухня ванна", "Холодная");
    d.showMeter(big, 11, 40); dump(d, p + "worst.ppm");
    d.setTariffLabels("", ""); d.setWifiInfo(w);
    MeterData one = m; one.twoTariff = false; one.hasT2 = false; one.type = 1; one.hasTemp = false; one.t1 = 1523.07; one.dec = 2;
    one.lastSeenMs = g_ms;
    WifiInfo off; strcpy(off.ap, "192.168.4.1"); d.setWifiInfo(off);
    d.showMeter(one, 0, 1); dump(d, p + "one.ppm");
    strcpy(w.ssid, "Ochen dlinnoe imya seti"); d.setWifiInfo(w);
    one.type = 2; one.hasTemp = true; one.t1 = 84.512; one.dec = 3; d.showMeter(one, 0, 1); dump(d, p + "water.ppm");
    one.type = 4; one.t1 = 12.3456; one.dec = 4; d.showMeter(one, 0, 1); dump(d, p + "heat.ppm");
    m.rx = 96; m.lost = 4; w.rssi = -61; d.setWifiInfo(w);
    d.showInfo(1, &m); dump(d, p + "info1.ppm");
    d.showInfo(2, &m); dump(d, p + "info2.ppm");
    d.showInfo(1, nullptr); dump(d, p + "info0.ppm");
    g_ms += 4000; d.showMeter(m, 0, 3); dump(d, p + "number.ppm"); g_ms -= 4000;
    MenuView v;
    menu(v, "AP", {"SSID", "Password", "IP", "Reset AP", "Back"}, 1); d.showMenu(v); dump(d, p + "menu.ppm");
    menu(v, "CONFIRM", {"DATA WILL BE", "ERASED FOREVER", "No", "Yes"}, 2); d.showMenu(v); dump(d, p + "confirm.ppm");
    menu(v, "Wi-Fi", {"Home: ON", "HomeWiFi", "IP 192.168.100.15", "RSSI -61"}, -1); d.showMenu(v); dump(d, p + "wifi.ppm");
  }
}
