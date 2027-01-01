// Цветной TFT по SPI: ST7735 (1.77" 160x128) или ST7789 (240x240, 240x320, 135x240 и другие)
// Библиотеки: Adafruit GFX Library, Adafruit ST7735 and ST7789 Library
// Нужен DISPLAY_TYPE 2 (ST7735) или 3 (ST7789), задаётся в файле .ino
// Компоновка считается от размера экрана: одна и та же для всех плат и поворотов.
#pragma once
#include <time.h>
#include "monitor_common.h"
#include "monitor_profile.h"
// Буфер полосы по длинной стороне дисплея: подходит для любого поворота
#if DISPLAY_TYPE == DISPLAY_ST7735
  #define UI_MAX_W 160
#elif ST7789_W > ST7789_H
  #define UI_MAX_W ST7789_W
#else
  #define UI_MAX_W ST7789_H
#endif
#include "monitor_canvas.h"
#include "monitor_fonts.h"
#include <SPI.h>
#include <Adafruit_GFX.h>
#if DISPLAY_TYPE == DISPLAY_ST7735
  #include <Adafruit_ST7735.h>
  typedef Adafruit_ST7735 TftDriver;
#else
  #include <Adafruit_ST7789.h>
  typedef Adafruit_ST7789 TftDriver;
#endif

// Пины и настройки: monitor_profile.h, monitor_boards.h

// Цвета RGB565
#define UI_RGB(r, g, b) ((uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))
#define C_BG    UI_RGB(0, 0, 0)
#define C_CARD  UI_RGB(24, 32, 40)
#define C_FG    UI_RGB(255, 255, 255)
#define C_DIM   UI_RGB(160, 172, 184)   // второстепенный текст
#define C_OFF   UI_RGB(72, 84, 96)      // незаполненные столбики сигнала
#define C_TOTAL UI_RGB(20, 120, 80)     // поле "Общий"
#define C_HOT   UI_RGB(196, 84, 16)     // поле тарифа 1
#define C_COLD  UI_RGB(16, 104, 184)    // поле однотарифного счётчика
#define C_GAS   UI_RGB(140, 100, 0)     // поле газового счётчика
#define C_HEAT  UI_RGB(152, 32, 80)     // поле счётчика тепла
#define C_STRIP UI_RGB(12, 52, 92)      // строка тарифа 2
#define C_STALE UI_RGB(70, 76, 84)      // поля, когда данные устарели
#define C_OK    UI_RGB(72, 220, 120)
#define C_WARN  UI_RGB(255, 208, 64)
#define C_BAD   UI_RGB(255, 80, 72)
#define C_ALARM UI_RGB(200, 18, 18)     // окно тревоги
#define C_REMND UI_RGB(96, 40, 160)     // окно напоминания
#define C_NOTE  UI_RGB(16, 88, 176)     // заголовок окна и выбранная строка меню

class Svt15Tft {
 public:
  Svt15Tft() : tft_(&SPI, TFT_CS, TFT_DC, TFT_RST) {}

  void begin() {
    if (TFT_BL >= 0) {                // отдельная подсветка (встроенный дисплей)
      pinMode(TFT_BL, OUTPUT);
      digitalWrite(TFT_BL, HIGH);
    }
    SPI.begin(TFT_SCK, -1, TFT_MOSI, -1);
#if DISPLAY_TYPE == DISPLAY_ST7735
    tft_.initR(ST7735_INIT);
#else
    tft_.init(ST7789_W, ST7789_H);
#endif
    tft_.setRotation(TFT_ROTATION);
    tft_.fillScreen(C_BG);
    w_ = tft_.width();
    h_ = tft_.height();
    ready_ = c_.begin(w_, h_);
    big_ = w_ >= 240 && h_ >= 200;
    pad_ = w_ >= 240 ? 8 : 4;
    hdrH_ = big_ ? 30 : 18;
    lineH_ = big_ ? 22 : 15;
    invalidate();
    SVT_SERIAL.printf("TFT %dx%d%s\n", w_, h_, ready_ ? "" : ", display is wider than buffer");
  }

  // Самотест: красный, зелёный, синий
  void selfTest() {
    const uint16_t cols[3] = {0xF800, 0x07E0, 0x001F};
    for (int i = 0; i < 3; i++) {
      tft_.fillScreen(cols[i]);
      delay(400);
    }
    invalidate();
  }

  void showSplash()    { scene_ = SPLASH; render(); }
  void showSearching() { scene_ = SEARCH; render(); }
  void showMenu(const MenuView& v) { menu_ = &v; scene_ = MENU; render(); }

  // Названия тарифов, заданные пользователем (UTF-8); пустая строка: название по умолчанию
  void setTariffLabels(const char* a, const char* b) {
    snprintf(lab1_, sizeof(lab1_), "%s", a);
    snprintf(lab2_, sizeof(lab2_), "%s", b);
  }

  void showMeter(const MeterData& m, uint8_t index, uint8_t count) {
    m_ = &m;
    idx_ = index;
    cnt_ = count;
    scene_ = METER;
    render();
  }

  // Окно информации: страница 1 счётчик (m = nullptr: счётчиков нет), 2 сеть и прибор
  void showInfo(uint8_t page, const MeterData* m) {
    page_ = page;
    m_ = m;
    scene_ = INFO;
    render();
  }

  // Ход обновления прошивки: проценты и пояснение
  void showUpdate(int pct, const char* text) {
    updPct_ = pct;
    updText_ = text;
    scene_ = UPDATE;
    render();
  }

  void showCode() { scene_ = CODE; render(); }                // код обновления на весь экран
  void setUpdateCode(const char* code) { updCode_ = code; }   // код обновления для окна информации
  void setWifiInfo(const WifiInfo& w) { wifi_ = w; }
  void setAlert(const AlertInfo& a) { alert_ = a; }
  void setClock(const ClockInfo& c) { clock_ = c; }

 private:
  enum Scene : uint8_t { SPLASH, SEARCH, METER, MENU, INFO, UPDATE, CODE };

  // ---------- вывод ----------
  void invalidate() { for (uint8_t i = 0; i < MAX_BANDS; i++) sent_[i] = false; }

  // Кадр рисуется полосами, на дисплей отправляются только полосы, которые изменились
  void render() {
    if (!ready_) return;
    now_ = millis();
    for (int y = 0, i = 0; y < h_ && i < MAX_BANDS; y += UI_BAND_H, i++) {
      c_.band(y);
      c_.rect(0, 0, w_, h_, C_BG);
      switch (scene_) {
        case SPLASH: drawSplash(); break;
        case SEARCH: drawSearch(); break;
        case METER:  drawMeter();  break;
        case MENU:   drawMenu();   break;
        case INFO:   drawInfo();   break;
        case UPDATE: drawUpdate(); break;
        case CODE:   drawCode();   break;
      }
      uint32_t k = c_.hash();
      if (sent_[i] && hash_[i] == k) continue;
      hash_[i] = k;
      sent_[i] = true;
      tft_.startWrite();
      tft_.setAddrWindow(0, y, w_, c_.bandRows());
      tft_.writePixels(c_.data(), (uint32_t)w_ * c_.bandRows());
      tft_.endWrite();
    }
  }

  // ---------- общие элементы ----------
  const UiFont& font() const { return big_ ? F_M : F_S; }
  // Базовая линия, при которой цифры стоят по центру полосы высотой h
  static int mid(int y, int h, const UiFont& f) { return y + (h + f.cap) / 2; }

  // Время ЧЧ:ММ справа; возвращает левую границу. Двоеточие мигает, ширина не меняется.
  int drawClock(int right, int y, int h) {
    const UiFont& f = font();
    char a[3] = "--", b[3] = "--";
    if (clock_.valid) {
      snprintf(a, sizeof(a), "%02u", (unsigned)(clock_.hour % 100));
      snprintf(b, sizeof(b), "%02u", (unsigned)(clock_.min % 100));
    }
    uint16_t col = clock_.valid ? C_FG : C_WARN;
    int base = mid(y, h, f), x = right - uiWidth(f, a) - uiWidth(f, b) - uiWidth(f, ":");
    int p = c_.text(x, base, f, a, col);
    if (!clock_.valid || (now_ / 500UL) % 2 == 0) c_.text(p, base, f, ":", col);
    c_.text(p + uiWidth(f, ":"), base, f, b, col);
    return x;
  }

  static const char* typeName(uint8_t t) {
    return t == 1 ? "Газ" : (t == 2 ? "Вода" : (t == 4 ? "Тепло" : "Счётчик"));
  }

  static uint16_t typeColor(uint8_t t) { return t == 1 ? C_GAS : (t == 4 ? C_HEAT : C_COLD); }

  static const char* wifiState(const char* s) {
    static const char* const tr[][2] = {
      {"start", "запуск"}, {"wait", "подключение"}, {"no net", "сеть не найдена"}, {"bad pass", "неверный пароль"},
      {"refused", "отказ роутера"}, {"lost", "связь потеряна"}, {"fail", "ошибка"}};
    for (auto& t : tr) if (strcmp(s, t[0]) == 0) return t[1];
    return s[0] ? s : "подключение";
  }

  // Строка сети: адрес и название или причина отказа; справа дата, если помещается
  void drawNet(int y) {
    const UiFont& f = font();
    int base = mid(y, lineH_, f), right = w_ - pad_;
    char d[16] = "", b[64] = "";
    if (clock_.valid) snprintf(d, sizeof(d), "%02u.%02u.%04u", clock_.day, clock_.mon, clock_.year);
    uint16_t col = C_DIM;
    if (wifi_.enabled && wifi_.connected) {
      snprintf(b, sizeof(b), "%s  %s", wifi_.ip, wifi_.ssid);
    } else if (wifi_.apName[0]) {
      snprintf(b, sizeof(b), "%s  %s", wifi_.ap, wifi_.apName);
      col = C_WARN;
    } else if (wifi_.enabled) {
      snprintf(b, sizeof(b), "Wi-Fi: %s", wifiState(wifi_.state));
      col = C_WARN;
    }
    int room = right - pad_;
    // название сети можно сократить, адрес и причину отказа нельзя
    if (wifi_.connected && uiWidth(f, b) + 8 + uiWidth(f, "00.00.0000") > room + 24) snprintf(b, sizeof(b), "%s", wifi_.ip);
    int need = wifi_.connected ? uiWidth(f, wifi_.ip) : uiWidth(f, b);
    if (d[0] && need + 8 + uiWidth(f, d) > room) d[5] = 0;      // ДД.ММ
    if (d[0] && need + 8 + uiWidth(f, d) <= room) {
      c_.textR(right, base, f, d, C_DIM);
      room -= uiWidth(f, d) + 8;
    }
    if (b[0]) c_.text(pad_, base, f, b, col, room);
  }

  void drawBattery(int x, int base, uint8_t pct, uint16_t col) {
    int bh = font().cap, bw = bh * 2 - 2, y = base - bh;
    c_.rect(x, y, bw, bh, col);
    c_.rect(x + 1, y + 1, bw - 2, bh - 2, C_BG);
    c_.rect(x + bw, y + bh / 4, big_ ? 2 : 1, bh - 2 * (bh / 4), col);
    int in = (bw - 4) * (pct > 100 ? 100 : pct) / 100;
    c_.rect(x + 2, y + 2, in < 1 ? 1 : in, bh - 4, col);
  }

  void drawBars(int x, int base, int bars) {
    int bw = big_ ? 4 : 3, step = (font().cap + 2) / 4;
    uint16_t col = bars >= 3 ? C_OK : (bars == 2 ? C_WARN : C_BAD);
    for (int i = 0; i < 4; i++) {
      int bh = (i + 1) * step;
      c_.rect(x + i * (bw + 1), base - bh, bw, bh, i < bars ? col : C_OFF);
    }
  }

  const UiFont& title(const char* s) const { return uiWidth(F_M, s) <= w_ - 8 ? F_M : F_S; }

  // ---------- экраны ----------
  void drawSplash() {
    c_.textC(w_ / 2, h_ / 2 - 4, title("Монитор Элехант"), "Монитор Элехант", C_FG);
    c_.textC(w_ / 2, h_ / 2 + 16, F_S, "версия " SVT15_LCD_VERSION, C_DIM);
  }

  void drawCode() {
    c_.textC(w_ / 2, h_ / 2 - 30, title("Код обновления"), "Код обновления", C_FG);
    c_.textC(w_ / 2, h_ / 2 + 8, F_D34, updCode_, C_OK);
    c_.textC(w_ / 2, h_ / 2 + 34, font(), "введите на странице", C_DIM);
  }

  void drawUpdate() {
    c_.textC(w_ / 2, h_ / 2 - 30, title("Обновление"), "Обновление", C_FG);
    char b[8];
    snprintf(b, sizeof(b), "%d%%", updPct_);
    c_.textC(w_ / 2, h_ / 2 - 2, F_M, b, C_FG);
    int x = 3 * pad_, w = w_ - 2 * x, y = h_ / 2 + 10;
    c_.rect(x, y, w, 10, C_OFF);
    c_.rect(x, y, w * updPct_ / 100, 10, C_OK);
    c_.textC(w_ / 2, y + 32, font(), updText_, C_WARN);
  }

  void drawSearch() {
    drawClock(w_ - pad_, 0, hdrH_);
    static const char* const dots[4] = {"", ".", "..", "..."};
    const char* s = "Поиск счётчиков";
    const UiFont& f = title("Поиск счётчиков...");
    int x = (w_ - uiWidth(f, s) - uiWidth(f, "...")) / 2;
    x = c_.text(x, h_ / 2, f, s, C_FG);
    c_.text(x, h_ / 2, f, dots[(now_ / 500UL) % 4], C_FG);
    c_.textC(w_ / 2, h_ / 2 + 18, F_S, w_ < 150 ? "Ждём Bluetooth" : "Ждём сигнал по Bluetooth", C_DIM);
    drawNet(h_ - lineH_ - 1);
  }

  const char* unit() const { return m_->type == 4 ? "ГДж" : "м³"; }

  static void fmt(char* out, size_t n, bool has, double v, uint8_t dec) {
    if (has) snprintf(out, n, "%.*f", dec, v);
    else snprintf(out, n, "---");
  }

  // Самый крупный шрифт цифр, в котором целая часть помещается в w x h
  static int digitsFit(const char* v, int w, int h) {
    char a[24];
    whole(v, a, sizeof(a));
    for (int i = 0; i < 4; i++) if (digits(i).cap <= h && uiWidth(digits(i), a) <= w) return i;
    return 4;
  }
  static const UiFont& digits(int i) {
    static const UiFont* const fonts[] = {&F_D50, &F_D42, &F_D34, &F_D28, &F_D22};
    return *fonts[i];
  }
  static void whole(const char* v, char* out, size_t n) {
    snprintf(out, n, "%s", v);
    char* dot = strchr(out, '.');
    if (dot) *dot = 0;
  }

  // Поле показания: название, крупная целая часть, под ней дробная и единица измерения
  void drawTile(int x, int y, int w, int h, const char* label, const char* v, uint16_t bg, int size) {
    const UiFont& lf = big_ ? F_M : F_S;
    c_.rect(x, y, w, h, bg);
    int cx = x + w / 2, top = lf.cap + (big_ ? 14 : 8), fracH = F_M.cap + (big_ ? 14 : 9);
    c_.textC(cx, y + top - 2, lf, label, C_FG, w - 6);
    char a[24], b[32];
    whole(v, a, sizeof(a));
    const char* dot = strchr(v, '.');
    snprintf(b, sizeof(b), "%s %s", dot ? dot : "", unit());
    c_.textC(cx, mid(y + top, h - fracH - top, digits(size)), digits(size), a, C_FG, w);
    c_.textC(cx, y + h - (fracH - F_M.cap) / 2 - 1, F_M, b, uiMix(bg, C_FG, 13), w - 4);
  }

  // Общий и горячая одного размера (их передают), холодная строкой под ними
  void drawMeter() {
    if (alert_.show && alert_.full) { drawAlertWindow(); return; }
    const MeterData& m = *m_;
    const UiFont& f = font();
    int line = big_ ? 28 : 19, net = big_ ? 24 : 15, tiles = h_ - 2 * line - net;
    bool old = svt15AgeMs(m, now_) > NO_DATA_MS;
    if (!m.valid) {
      c_.textC(w_ / 2, h_ / 2, F_M, "Нет данных", C_BAD);
      return;
    }
    char v1[24], v2[24], vt[24], b[40];
    fmt(v1, sizeof(v1), m.hasT1, m.t1, m.dec);
    int room = tiles - (big_ ? 2 * F_M.cap + 32 : F_S.cap + F_M.cap + 21);
    uint16_t sb = C_STRIP;
    if (m.twoTariff) {
      fmt(v2, sizeof(v2), m.hasT2, m.t2, m.dec);
      fmt(vt, sizeof(vt), m.hasT1 && m.hasT2, m.t1 + m.t2, m.dec);
      int half = w_ / 2;
      int s1 = digitsFit(vt, half - 6, room), s2 = digitsFit(v1, half - 6, room);
      int size = s1 > s2 ? s1 : s2;
      drawTile(0, line, half, tiles, "Общий", vt, old ? C_STALE : C_TOTAL, size);
      drawTile(half, line, w_ - half, tiles, lab1_[0] ? lab1_ : (m.type == 2 ? "Горячая" : "Тариф 1"), v1,
               old ? uiMix(C_BG, C_STALE, 11) : C_HOT, size);
    } else {
      drawTile(0, line, w_, tiles, lab1_[0] ? lab1_ : "Показания", v1, old ? C_STALE : typeColor(m.type), digitsFit(v1, w_ - 8, room));
    }

    drawTop(0, line, old);
    drawNetLine(h_ - net, net);
    int low = line + tiles;                     // строка под показаниями: холодная, номер или тревога
    if (alert_.show) { drawAlertStrip(low, line); return; }

    c_.rect(0, low, w_, line, sb);
    int base = mid(low, line, f);
    if (m.twoTariff) {
      const UiFont& vf = big_ ? F_M : F_B;
      const char* name = lab2_[0] ? lab2_ : (m.type == 2 ? "Холодная" : "Тариф 2");
      snprintf(b, sizeof(b), "%s %s", v2, unit());
      if (uiWidth(f, name) + uiWidth(vf, b) + 6 > w_ - 2 * pad_) snprintf(b, sizeof(b), "%s", v2);
      c_.textR(w_ - pad_, mid(low, line, vf), vf, b, C_FG);
      c_.text(pad_, base, f, name, uiMix(sb, C_FG, 12), w_ - 2 * pad_ - uiWidth(vf, b) - 6);
    } else {
      snprintf(b, sizeof(b), "%s  №%lu", typeName(m.type), (unsigned long)m.id);
      c_.text(pad_, base, f, b, C_FG, w_ - 2 * pad_);
    }
  }

  // Сеть видна всегда: адрес и название; без домашней сети адрес и название сети прибора
  void drawNetLine(int y, int h) {
    const UiFont& f = font();
    int base = mid(y, h, f) - 1, x = pad_, right = w_ - pad_;
    bool ap = !wifi_.connected && wifi_.apName[0];   // дома сети нет: показать сеть прибора
    if (!wifi_.connected && !ap) {
      char b[64];
      snprintf(b, sizeof(b), "Wi-Fi: %s", wifiState(wifi_.state));
      c_.text(x, base, f, b, C_WARN, right - x);
      return;
    }
    // адрес и веб-имя сменяются каждые 4 секунды
    char host[sizeof(wifi_.host)];
    bool web = wifi_.host[0] && (now_ / 4000UL) % 2 == 1;
    if (web) fitHost(host, sizeof(host), right - x);
    x = c_.text(x, base, f, web ? host : (wifi_.connected ? wifi_.ip : wifi_.ap), C_FG) + 8;
    const char* name = wifi_.connected ? wifi_.ssid : wifi_.apName;
    uint16_t col = ap ? C_WARN : C_DIM;
    int w = uiWidth(f, name);
    if (w <= right - x) c_.text(right - w, base, f, name, col);
    else if (right - x >= 4 * f.cap) c_.text(x, base, f, name, col, right - x);
  }

  // Веб-адрес по ширине: у длинного сокращается имя, а окончание .local остаётся
  void fitHost(char* out, size_t n, int w) const {
    const UiFont& f = font();
    snprintf(out, n, "%s", wifi_.host);
    if (uiWidth(f, out) <= w) return;
    const char* dot = strrchr(wifi_.host, '.');
    const char* tail = dot ? dot : "";
    for (int k = (dot ? dot - wifi_.host : (int)strlen(wifi_.host)) - 1; k > 0; k--) {
      snprintf(out, n, "%.*s..%s", k, wifi_.host, tail);
      if (uiWidth(f, out) <= w) return;
    }
  }

  // Верхняя строка: заряд батареи счётчика, температура и время видны всегда, между ними каждые
  // 4 секунды сменяются сигнал с возрастом данных, номер счётчика и его место в списке
  void drawTop(int y, int h, bool old) {
    const MeterData& m = *m_;
    const UiFont& f = font();
    int base = mid(y, h, f), x = pad_, gap = big_ ? 14 : 7, right = drawClock(w_ - pad_, y, h) - 5;
    uint32_t phase = now_ / 4000UL;
    char b[40];
    uint16_t bc = m.battery <= LOW_BAT_PCT ? C_BAD : C_OK;
    drawBattery(x, base, m.battery, bc);
    x += f.cap * 2 + (big_ ? 6 : 3);
    if (w_ >= 150) {                            // на узком экране только значок
      snprintf(b, sizeof(b), "%u%%", m.battery);
      x = c_.text(x, base, f, b, m.battery <= LOW_BAT_PCT ? C_BAD : C_FG);
    }
    x += gap;
    if (m.hasTemp) {                            // температура видна всегда
      snprintf(b, sizeof(b), "%.1f°", m.temp);
      x = c_.text(x, base, f, b, C_FG) + gap;
    }
    if (m.mem & 3) {                            // свежего пакета после включения ещё не было
      if (phase % 2 == 0 || !m.seenUtc) snprintf(b, sizeof(b), "Из памяти");
      else memText(b, sizeof(b), "");
      if (x + uiWidth(f, b) > right) {          // мало места: «память», дата, время
        memText(b, sizeof(b), "");
        char* sp = m.seenUtc ? strchr(b, ' ') : nullptr;
        if (!sp || (phase % 3 == 0 && x + uiWidth(f, "память") <= right)) snprintf(b, sizeof(b), "память");
        else if (phase % 3 != 2) *sp = 0;
        else { char t[8]; snprintf(t, sizeof(t), "%.6s", sp + 1); snprintf(b, sizeof(b), "в %s", t); }
      }
      c_.text(x, base, f, b, old ? C_BAD : C_WARN, right - x);
      return;
    }
    char age[16];
    ageText(age, sizeof(age));
    int xa = x + (big_ ? 19 : 15) + gap;
    bool both = xa + uiWidth(f, age) <= right;  // сигнал и возраст рядом; не помещаются: по очереди
    bool showAge = false;
    if (phase % 3 == 1) {                       // номер, если помещается
      snprintf(b, sizeof(b), "№%lu", (unsigned long)m.id);
      const char* t = x + uiWidth(f, b) <= right ? b : b + strlen("№");
      if (x + uiWidth(f, t) <= right) { c_.text(x, base, f, t, C_DIM); return; }
      showAge = true;
    } else if (phase % 3 == 2) {
      if (cnt_ > 1 && phase % 6 == 2) {
        snprintf(b, sizeof(b), "%u/%u", idx_ + 1, cnt_);
        if (x + uiWidth(f, b) <= right) { c_.text(x, base, f, b, C_DIM); return; }
      }
      showAge = true;
    }
    if (both || !showAge) drawBars(x, base, svt15SignalBars(m.rssi));
    if (both || showAge) c_.text(both ? xa : x, base, f, age, old ? C_BAD : C_DIM, right - (both ? xa : x));
  }

  // Когда были приняты сохранённые показания: «31.12 23:55», перед датой может стоять слово
  void memText(char* t, size_t n, const char* word) const {
    if (!m_->seenUtc) { snprintf(t, n, "Из памяти"); return; }
    time_t l = (time_t)m_->seenUtc + clock_.tzMin * 60;
    struct tm d;
    gmtime_r(&l, &d);
    snprintf(t, n, "%s%02u.%02u %02u:%02u", word, d.tm_mday % 100u, (d.tm_mon + 1) % 100u, d.tm_hour % 100u, d.tm_min % 100u);
  }

  void ageText(char* t, size_t n) const {
    uint32_t mins = svt15AgeMs(*m_, now_) / 60000UL;
    if (mins < 60)        snprintf(t, n, "%lu мин", (unsigned long)mins);
    else if (mins < 2880) snprintf(t, n, "%lu ч", (unsigned long)(mins / 60));
    else                  snprintf(t, n, "%lu д", (unsigned long)(mins / 1440));
  }

  // ---------- тревоги и напоминания ----------
  const char* alertTitle() const {
    static const char* const names[] = {"Низкий заряд", "Перегрев", "Нет данных", "Нет расхода",
                                        "Суточный лимит", "Слабый сигнал"};
    if (alert_.kind == 2) return "Передайте показания";
    return alert_.type < 6 ? names[alert_.type] : alert_.titleL;
  }

  // Окно на весь экран: тревога со значением и порогом или напоминание с показаниями для передачи
  void drawAlertWindow() {
    bool rem = alert_.kind == 2;
    uint16_t bg = rem ? C_REMND : C_ALARM;
    const UiFont& f = font();
    const UiFont& tf = big_ ? F_M : F_B;
    int fh = big_ ? 32 : 20, hh = big_ ? 40 : 26, numB = h_ - fh - (big_ ? 9 : 6);
    char b[40];
    c_.rect(0, 0, w_, h_, bg);
    c_.rect(0, h_ - fh, w_, fh, uiMix(C_BG, bg, 9));
#if SVT_ACK_SINGLE_BUTTON
    const char* hint = rem ? "любая кнопка: передано" : "любая кнопка: принять";
#else
    const char* hint = rem ? "обе кнопки: передано" : "обе кнопки: принять";
#endif
    c_.textC(w_ / 2, mid(h_ - fh, fh, f), f, hint, C_FG);

    snprintf(b, sizeof(b), "№%s", alert_.sn);
    int x = c_.text(pad_ + 2, numB, f, b, C_FG);
    b[0] = 0;
    if (alert_.count > 1) snprintf(b, sizeof(b), "%u из %u", alert_.pos, alert_.count);
    else if (clock_.valid) snprintf(b, sizeof(b), "%02u.%02u.%04u", clock_.day, clock_.mon, clock_.year);
    if (x + 6 + uiWidth(f, b) <= w_ - pad_) c_.textR(w_ - pad_ - 2, numB, f, b, C_FG);
    int y1 = numB - f.cap - 5;                    // нижняя граница середины окна

    if (rem) {
      const UiFont& rf = uiWidth(tf, alertTitle()) <= w_ - 4 ? tf : F_S;
      c_.textC(w_ / 2, mid(0, hh, rf), rf, alertTitle(), C_FG);
      char v1[24], vt[24];
      fmt(v1, sizeof(v1), alert_.hasT1, alert_.t1, 3);
      fmt(vt, sizeof(vt), alert_.hasT1 && alert_.hasT2, alert_.t1 + alert_.t2, 3);
      int gap = 4, w = (w_ - 3 * gap) / 2, h = y1 - hh;
      int room = h - f.cap - 14;
      if (alert_.twoTariff) {
        int a = digitsFit(vt, w - 6, room), c = digitsFit(v1, w - 6, room), size = a > c ? a : c;
        drawSend(gap, hh, w, h, "Общий", vt, C_TOTAL, size);
        drawSend(w_ - gap - w, hh, w, h, alert_.meterType == 2 ? "Горячая" : "Тариф 1", v1, C_HOT, size);
      } else {
        drawSend(gap, hh, w_ - 2 * gap, h, "Показания", v1, typeColor(alert_.meterType), digitsFit(v1, w_ - 16, room));
      }
      return;
    }

    // знак тревоги и название
    int th = big_ ? 24 : 18, ty = (hh - th) / 2 + 1, tx = pad_ + 2;
    for (int j = 0; j < th; j++) c_.rect(tx + (th - 1 - j) / 2, ty + j, j + 2, 1, C_WARN);
    int bar = th / 9, bx = tx + (th + 1 - bar) / 2;
    c_.rect(bx, ty + th * 3 / 8, bar, th * 3 / 8 - 1, C_ALARM);
    c_.rect(bx, ty + th - bar - 2, bar, bar, C_ALARM);
    c_.text(tx + th + 7, mid(0, hh, tf), tf, alertTitle(), C_FG, w_ - tx - th - 9);

    // значение крупно, единица рядом; порог под ним
    c_.textC(w_ / 2, y1, f, alert_.detail, uiMix(bg, C_FG, 13));
    char num[20];
    snprintf(num, sizeof(num), "%s", alert_.value);
    char* sp = strchr(num, ' ');
    const char* u = "";
    if (sp) { *sp = 0; u = sp + 1; }
    int h = y1 - f.cap - 4 - hh, uw = uiWidth(F_M, u) + 5, size = digitsFit("0", w_, h);
    while (size < 4 && uiWidth(digits(size), num) + uw > w_ - 8) size++;
    const UiFont& df = digits(size);
    int left = (w_ - uiWidth(df, num) - uw) / 2, base = mid(hh, h, df);
    c_.text(c_.text(left, base, df, num, C_FG) + 5, base, F_M, u, C_FG);
  }

  // Показание для передачи: целые кубометры, без округления
  void drawSend(int x, int y, int w, int h, const char* label, const char* v, uint16_t bg, int size) {
    const UiFont& f = font();
    char a[24];
    whole(v, a, sizeof(a));
    c_.round(x, y, w, h, 4, bg);
    c_.textC(x + w / 2, y + f.cap + 5, f, label, C_FG, w - 6);
    int top = y + f.cap + 7;
    c_.textC(x + w / 2, mid(top, y + h - top, digits(size)), digits(size), a, C_FG, w);
  }

  // Полоса внизу, когда окно уже показано: показания остаются видны
  void drawAlertStrip(int y, int h) {
    const UiFont& f = font();
    uint16_t bg = alert_.kind == 1 ? C_ALARM : C_REMND;
    c_.rect(0, y, w_, h, bg);
    int base = mid(y, h, f), right = w_ - pad_, e;
#if SVT_ACK_SINGLE_BUTTON
    const char* tail = "кнопка: ОК";
#else
    const char* tail = "обе: ОК";
#endif
    if ((now_ / 4000UL) % 2 == 0) {             // название и значение, затем номер и подсказка
      e = c_.text(pad_, base, f, alertTitle(), C_FG, right - pad_);
      if (alert_.kind == 1) tail = alert_.value;
    } else {
      char r[40];
      if (alert_.count > 1 && w_ >= 150) snprintf(r, sizeof(r), "№%s  %u/%u", alert_.sn, alert_.pos, alert_.count);
      else snprintf(r, sizeof(r), "№%s", alert_.sn);
      e = c_.text(pad_, base, f, r, C_FG, right - pad_);
    }
    if (e + 6 + uiWidth(f, tail) <= right) c_.textR(right, base, f, tail, C_FG);
  }

  // ---------- окно информации ----------
  void infoRow(int k, const char* name, const char* v, uint16_t col) {
    const UiFont& f = font();
    int top = big_ ? 32 : 20, h = (h_ - top - (big_ ? 24 : 17)) / 6, y = top + k * h, base = mid(y, h, f);
    if (k % 2) c_.rect(0, y, w_, h, C_CARD);
    int x = c_.text(pad_, base, f, name, C_DIM) + 6, w = uiWidth(f, v), room = w_ - pad_ - x;
    if (w > room) c_.text(x, base, f, v, col, room);
    else c_.text(w_ - pad_ - w, base, f, v, col);
  }

  static uint16_t level(int rssi) {
    int n = svt15SignalBars(rssi);
    return n >= 3 ? C_OK : (n == 2 ? C_WARN : C_BAD);
  }

  void drawInfo() {
    const UiFont& f = font();
    const UiFont& tf = big_ ? F_M : F_B;
    int hh = big_ ? 32 : 20;
    c_.rect(0, 0, w_, hh, C_NOTE);
    c_.text(pad_, mid(0, hh, tf), tf, page_ == 1 ? "Счётчик" : "Сеть и прибор", C_FG);
    c_.textR(w_ - pad_, mid(0, hh, f), f, page_ == 1 ? "1/2" : "2/2", C_FG);
    int fh = big_ ? 24 : 17;
    c_.textC(w_ / 2, mid(h_ - fh, fh, F_S), F_S, "обе кнопки: закрыть", C_DIM);
    char b[40];
    if (page_ == 1) {
      if (!m_) { c_.textC(w_ / 2, h_ / 2, tf, "Счётчиков пока нет", C_WARN); return; }
      const MeterData& m = *m_;
      snprintf(b, sizeof(b), "%s %lu", typeName(m.type), (unsigned long)m.id);
      infoRow(0, "Номер", b, C_FG);
      if (m.hasTemp) snprintf(b, sizeof(b), "%.1f°", m.temp); else snprintf(b, sizeof(b), "—");
      infoRow(1, "Температура", b, C_FG);
      snprintf(b, sizeof(b), "%u %%", m.battery);
      infoRow(2, "Батарея", b, m.battery <= LOW_BAT_PCT ? C_BAD : C_OK);
      snprintf(b, sizeof(b), "%d дБм", m.rssi);
      infoRow(3, "Сигнал", b, level(m.rssi));
      int q = svt15Quality(m);
      if (q >= 0) snprintf(b, sizeof(b), "%d %%", q); else snprintf(b, sizeof(b), "—");
      infoRow(4, "Принято пакетов", b, C_FG);
      char t[16];
      ageText(t, sizeof(t));
      snprintf(b, sizeof(b), "%s назад", t);
      if (m.mem & 3) memText(b, sizeof(b), "Память ");
      infoRow(5, "Данные", b, svt15AgeMs(m, now_) > NO_DATA_MS ? C_BAD : C_FG);
      return;
    }
    infoRow(0, "Wi-Fi", wifi_.enabled ? wifi_.ssid : "выключен", C_FG);
    if (!wifi_.enabled || wifi_.connected) infoRow(1, "Адрес", wifi_.connected ? wifi_.ip : "—", C_FG);
    else infoRow(1, "Связь", wifiState(wifi_.state), C_WARN);
    if (wifi_.connected) snprintf(b, sizeof(b), "%d дБм", wifi_.rssi); else snprintf(b, sizeof(b), "—");
    infoRow(2, "Сигнал Wi-Fi", b, wifi_.connected ? level(wifi_.rssi) : C_FG);
    infoRow(3, "Точка доступа", wifi_.ap[0] ? wifi_.ap : "выключена", C_FG);
    if (clock_.valid) snprintf(b, sizeof(b), "%02u.%02u.%04u", clock_.day, clock_.mon, clock_.year);
    else snprintf(b, sizeof(b), "не установлена");
    infoRow(4, "Дата", b, clock_.valid ? C_FG : C_WARN);
    if (updCode_[0]) {
      snprintf(b, sizeof(b), SVT15_LCD_VERSION "  код %s", updCode_);   // код для страницы /update
      infoRow(5, "Версия", b, C_FG);
    } else {
      infoRow(5, "Прошивка", SVT15_LCD_VERSION, C_FG);
    }
  }

  // Перевод строк сервисного меню; данные (SSID, пароль, адрес) не переводятся
  static const char* menuRu(const char* s) {
    static const char* const tr[][2] = {
      {"SERVICE", "Сервис"}, {"AP", "Точка доступа"}, {"Reset", "Сброс"}, {"Exit", "Выход"},
      {"Password", "Пароль"}, {"SSID", "Имя сети"}, {"IP", "Адрес"}, {"AP IP", "Адрес"},
      {"Reset AP", "Сбросить точку доступа"}, {"Back", "Назад"}, {"RESET", "Сброс"},
      {"Settings reset", "Сбросить настройки"}, {"Full reset", "Полный сброс"}, {"CONFIRM", "Подтверждение"},
      {"Reset AP to", "Вернуть точке доступа"}, {"factory?", "заводские настройки?"},
      {"settings?", "настройки?"}, {"Are you sure?", "Вы уверены?"}, {"Meters kept", "Счётчики сохранятся"},
      {"Full reset?", "Полный сброс?"}, {"DATA WILL BE", "Данные будут"}, {"ERASED FOREVER", "стёрты навсегда"},
      {"No", "Нет"}, {"Yes", "Да"}, {"AP reset", "Точка доступа сброшена"}, {"Reset done", "Сброс выполнен"},
      {"Restarting...", "Перезапуск..."}, {"Home: ON", "Домашняя сеть: вкл"}, {"Home: OFF", "Домашняя сеть: выкл"},
      {"no link", "нет связи"}};
    for (auto& t : tr) if (strcmp(s, t[0]) == 0) return t[1];
    return s;
  }

  void drawMenu() {
    const MenuView& v = *menu_;
    const UiFont& f = font();
    bool text = !strcmp(v.title, "SSID") || !strcmp(v.title, "Password") || !strcmp(v.title, "AP IP");
    bool net = !strcmp(v.title, "Wi-Fi");
    bool confirm = !strcmp(v.title, "CONFIRM");
    c_.rect(0, 0, w_, hdrH_, C_CARD);
    c_.text(pad_, mid(0, hdrH_, f), f, menuRu(v.title), C_FG, w_ - 2 * pad_);

    int y0 = hdrH_ + 4, bottom = h_ - lineH_ - 2, lh = lineH_ + 2;
    int cap = (bottom - y0) / lh;
    if (cap < 1) cap = 1;
    int first = v.sel >= cap ? v.sel - cap + 1 : 0;
    for (int k = 0; k < cap && first + k < v.n; k++) {
      int i = first + k, y = y0 + k * lh;
      const char* s = v.line[i];
      if (net && i == 2 && !strncmp(s, "IP ", 3) == 0 && strcmp(s, "no link")) s = wifiState(s);
      else if (!text && !(net && i == 1)) s = menuRu(s);
      if (confirm && i == 0 && !strcmp(v.line[0], "Reset")) s = "Сбросить";
      if (i == v.sel) c_.round(pad_ / 2, y, w_ - pad_, lh - 1, 4, C_NOTE);
      c_.text(pad_ + 4, mid(y, lh - 1, f), f, s, C_FG, w_ - 2 * pad_ - 8);
    }
    const char* hint = v.sel >= 0 ? "Обе кнопки: выбрать" : (text || net ? "Обе кнопки: назад" : "");
    c_.text(pad_, mid(h_ - lineH_ - 1, lineH_, F_S), F_S, hint, C_DIM, w_ - 2 * pad_);
  }

  int updPct_ = 0;
  const char* updText_ = "";
  const char* updCode_ = "";
  static const uint8_t MAX_BANDS = 40;       // до 320 строк
  TftDriver tft_;
  UiCanvas c_;
  WifiInfo wifi_;
  AlertInfo alert_;
  ClockInfo clock_;
  const MeterData* m_ = nullptr;             // действительны только во время render()
  const MenuView* menu_ = nullptr;
  Scene scene_ = SPLASH;
  uint8_t idx_ = 0, cnt_ = 0, page_ = 1;
  char lab1_[24] = "", lab2_[24] = "";
  bool ready_ = false, big_ = false;
  int w_ = 0, h_ = 0, pad_ = 4, hdrH_ = 18, lineH_ = 15;
  uint32_t now_ = 0;
  uint32_t hash_[MAX_BANDS] = {0};
  bool sent_[MAX_BANDS] = {false};
};
