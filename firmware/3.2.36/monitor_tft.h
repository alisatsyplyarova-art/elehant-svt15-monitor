// Цветной TFT по SPI: ST7735 (1.77" 160x128) или ST7789 (240x240, 240x320, 135x240 и другие)
// Библиотеки: Adafruit GFX Library, Adafruit ST7735 and ST7789 Library
// Нужен DISPLAY_TYPE 2 (ST7735) или 3 (ST7789), задаётся в файле .ino
// Компоновка считается от размера экрана: одна и та же для всех плат и поворотов.
#pragma once
#include "monitor_common.h"
#include "monitor_profile.h"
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
#define C_HOT   UI_RGB(255, 148, 64)    // тариф 1
#define C_COLD  UI_RGB(80, 192, 255)    // тариф 2
#define C_OK    UI_RGB(72, 220, 120)
#define C_WARN  UI_RGB(255, 208, 64)
#define C_BAD   UI_RGB(255, 80, 72)
#define C_ALARM UI_RGB(200, 24, 24)     // фон тревоги
#define C_NOTE  UI_RGB(16, 88, 176)     // фон напоминания и выбранной строки меню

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
    SVT_SERIAL.printf("TFT %dx%d%s\n", w_, h_, ready_ ? "" : ", no memory for canvas");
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

  void setWifiInfo(const WifiInfo& w) { wifi_ = w; }
  void setAlert(const AlertInfo& a) { alert_ = a; }
  void setClock(const ClockInfo& c) { clock_ = c; }

 private:
  enum Scene : uint8_t { SPLASH, SEARCH, METER, MENU };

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

  static const char* wifiState(const char* s) {
    static const char* const tr[][2] = {
      {"wait", "подключение"}, {"no net", "сеть не найдена"}, {"bad pass", "неверный пароль"},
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

  void drawHeader() {
    const UiFont& f = font();
    int base = mid(0, hdrH_, f);
    int right = drawClock(w_ - pad_, 0, hdrH_) - 6;
    char b[48];
    int x = pad_;
    if (cnt_ > 1) {
      snprintf(b, sizeof(b), "%u/%u", idx_ + 1, cnt_);
      x = c_.text(x, base, f, b, C_DIM) + (big_ ? 10 : 6);
    }
    snprintf(b, sizeof(b), "%s %lu", typeName(m_->type), (unsigned long)m_->id);
    if (uiWidth(f, b) > right - x) snprintf(b, sizeof(b), "%lu", (unsigned long)m_->id);
    c_.text(x, base, f, b, C_FG, right - x);
  }

  const char* unit() const { return m_->type == 4 ? "ГДж" : "м³"; }

  // Размещение показания в карточке: название слева в строке или сверху
  // Знак суммы из шрифта, крупнее остальных подписей
  const UiFont& labelFont(const char* label) const { return strcmp(label, "Σ") == 0 ? F_M : font(); }
  struct Place { bool stacked; int x, y, w, h, labelW; };

  Place place(int x, int y, int w, int h, const char* label, const char* v) const {
    const UiFont& f = font();
    int lx = x + (big_ ? 10 : 7), lw = w - (big_ ? 18 : 12);
    int need = uiWidth(labelFont(label), label), room = lw - uiWidth(F_D20, v) - uiWidth(f, unit()) - 9;
    Place p;
    p.stacked = h >= f.cap + F_D20.cap + 10 && (h >= 64 || need > room);
    if (p.stacked) {
      int top = f.cap + (h >= 64 ? 12 : 7);
      p.labelW = lw;
      p.x = lx; p.y = y + top; p.w = lw; p.h = h - top - 3;
    } else {
      p.labelW = need < room ? need : (room >= 24 ? room : 0);     // на совсем короткое место название не ставим
      int used = p.labelW ? p.labelW + 6 : 0;
      p.x = lx + used; p.y = y + 3; p.w = lw - used; p.h = h - 6;
    }
    return p;
  }

  // Номер самого крупного шрифта, в который помещается показание
  static const UiFont& digits(int i) {
    static const UiFont* const fonts[] = {&F_D50, &F_D36, &F_D26, &F_D20};
    return *fonts[i];
  }
  int fit(const Place& p, const char* v) const {
    int uw = uiWidth(font(), unit()) + 3;
    for (int i = 0; i < 3; i++)
      if (digits(i).cap <= p.h && uiWidth(digits(i), v) + uw <= p.w) return i;
    return 3;
  }

  struct Card { int x, y, w, h; const char* label; const char* v; uint16_t col; };

  // Карточки показаний: цифры во всех карточках одного размера
  void drawCards(const Card* cards, int n) {
    const UiFont& uf = font();
    int size = 0;
    for (int i = 0; i < n; i++) {
      const Card& k = cards[i];
      int s = fit(place(k.x, k.y, k.w, k.h, k.label, k.v), k.v);
      if (s > size) size = s;
    }
    const UiFont& f = digits(size);
    for (int i = 0; i < n; i++) {
      const Card& k = cards[i];
      Place p = place(k.x, k.y, k.w, k.h, k.label, k.v);
      c_.round(k.x, k.y, k.w, k.h, big_ ? 6 : 4, C_CARD);
      c_.rect(k.x, k.y + 5, big_ ? 4 : 3, k.h - 10, k.col);
      int lx = k.x + (big_ ? 10 : 7);
      if (p.labelW) c_.text(lx, p.stacked ? p.y - 3 : mid(k.y, k.h, labelFont(k.label)), p.stacked ? uf : labelFont(k.label), k.label, C_DIM, p.labelW);

      // целая часть ярче дробной, единица измерения мелко
      int total = uiWidth(f, k.v), uw = uiWidth(uf, unit()) + 3;
      bool showUnit = total + uw <= p.w;
      if (showUnit) total += uw;
      int x = p.x + (!p.stacked && total < p.w ? p.w - total : 0), base = mid(p.y, p.h, f);
      char a[24];
      snprintf(a, sizeof(a), "%s", k.v);
      char* dot = strchr(a, '.');
      if (dot) *dot = 0;
      x = c_.text(x, base, f, a, k.col);
      if (dot) { *dot = '.'; x = c_.text(x, base, f, dot, uiMix(C_CARD, k.col, 10)); }
      if (showUnit) c_.text(x + 3, base, uf, unit(), C_DIM);
    }
  }

  void drawValues(int y, int h) {
    const MeterData& m = *m_;
    int x = pad_ / 2, w = w_ - pad_, gap = big_ ? 5 : 3;
    char v1[24], v2[24], vt[24];
    fmt(v1, sizeof(v1), m.hasT1, m.t1, m.dec);
    if (!m.twoTariff) {
      Card k = {x, y, w, h, lab1_[0] ? lab1_ : "Показания", v1, m.type == 2 ? C_COLD : C_HOT};
      drawCards(&k, 1);
      return;
    }
    fmt(v2, sizeof(v2), m.hasT2, m.t2, m.dec);
    fmt(vt, sizeof(vt), m.hasT1 && m.hasT2, m.t1 + m.t2, m.dec);
    const char* n1 = lab1_[0] ? lab1_ : (m.type == 2 ? "Горячая" : "Тариф 1");
    const char* n2 = lab2_[0] ? lab2_ : (m.type == 2 ? "Холодная" : "Тариф 2");
    int row = (h - 2 * gap) / 3;
    if (w_ >= 240 && row < 40) {               // широкий низкий экран: тарифы рядом, сумма под ними
      int sum = h / 3, top = h - sum - gap, cw = (w - gap) / 2;
      const Card k[] = {{x, y, cw, top, n1, v1, C_HOT}, {x + w - cw, y, cw, top, n2, v2, C_COLD},
                        {x, y + top + gap, w, sum, "Σ", vt, C_FG}};
      drawCards(k, 3);
    } else {
      const Card k[] = {{x, y, w, row, n1, v1, C_HOT}, {x, y + row + gap, w, row, n2, v2, C_COLD},
                        {x, y + 2 * (row + gap), w, h - 2 * (row + gap), "Σ", vt, C_FG}};
      drawCards(k, 3);
    }
  }

  static void fmt(char* out, size_t n, bool has, double v, uint8_t dec) {
    if (has) snprintf(out, n, "%.*f", dec, v);
    else snprintf(out, n, "---");
  }

  // Температура, батарея, сигнал и возраст данных
  void drawStatus(int y) {
    const MeterData& m = *m_;
    const UiFont& f = font();
    int base = mid(y, lineH_, f), x = pad_, gap = big_ ? 14 : 7;
    char b[40];
    if (m.hasTemp) {
      snprintf(b, sizeof(b), "%.1f°", m.temp);
      x = c_.text(x, base, f, b, C_FG) + gap;
    }
    uint16_t bc = m.battery <= LOW_BAT_PCT ? C_BAD : C_FG;
    if (w_ >= 150) {                            // на узком экране только проценты
      drawBattery(x, base, m.battery, bc);
      x += f.cap * 2 + (big_ ? 4 : 2);
    }
    snprintf(b, sizeof(b), "%u%%", m.battery);
    x = c_.text(x, base, f, b, bc) + gap;
    drawBars(x, base, svt15SignalBars(m.rssi));
    x += big_ ? 19 : 15;

    uint32_t age = now_ - m.lastSeenMs, mins = age / 60000UL;
    bool old = age > NO_DATA_MS;
    char t[16];
    if (mins < 1)         snprintf(t, sizeof(t), "сейчас");
    else if (mins < 60)   snprintf(t, sizeof(t), "%lu мин", (unsigned long)mins);
    else if (mins < 2880) snprintf(t, sizeof(t), "%lu ч", (unsigned long)(mins / 60));
    else                  snprintf(t, sizeof(t), "%lu д", (unsigned long)(mins / 1440));
    int room = w_ - pad_ - x - gap;
    snprintf(b, sizeof(b), old ? "нет данных %s" : (mins < 1 ? "%s" : "%s назад"), t);
    if (uiWidth(f, b) > room) snprintf(b, sizeof(b), "%s", t);
    c_.textR(w_ - pad_, base, f, b, old ? C_BAD : C_DIM);
  }

  // Тревога или напоминание: мигающая плашка внизу, показания остаются видны
  void drawAlert(int y, int h) {
    static const char* const names[] = {"Низкий заряд", "Перегрев", "Нет данных", "Нет расхода",
                                        "Суточный лимит", "Слабый сигнал"};
    const UiFont& f = font();
    uint16_t bg = alert_.kind == 1 ? C_ALARM : C_NOTE;
    if (!alert_.phase) bg = uiMix(C_BG, bg, 9);
    c_.round(pad_ / 2, y, w_ - pad_, h, big_ ? 6 : 4, bg);
    int x = pad_ + 3, right = w_ - pad_ - 3, row = h / 2;
    int b1 = mid(y + 1, row, f), b2 = mid(y + row - 1, row, f);
    const char* title = alert_.kind == 2 ? "Передайте показания"
                        : (alert_.type < 6 ? names[alert_.type] : alert_.titleL);
    c_.text(x, b1, f, title, C_FG, right - x);
    char r[40];
    if (alert_.kind == 1) {
      reasonRu(alert_.reasonL, r, sizeof(r));
      int room = right - x - uiWidth(f, title) - 8;
      if (uiWidth(f, r) > room) {                // порог не помещается: только само значение
        for (char* q = r; *q; q++) if (*q == ' ' && q[1] != (char)0xD0) { *q = 0; break; }
      }
      if (uiWidth(f, r) <= room) c_.textR(right, b1, f, r, C_FG);
    }
    if (alert_.count > 1) snprintf(r, sizeof(r), "№%s  %u/%u", alert_.sn, alert_.pos, alert_.count);
    else snprintf(r, sizeof(r), "№%s", alert_.sn);
    int e = c_.text(x, b2, f, r, C_FG, right - x);
#if SVT_ACK_SINGLE_BUTTON
    const char* hint = "кнопка: ОК";
#else
    const char* hint = "обе кнопки: ОК";
#endif
    if (e + 8 + uiWidth(f, hint) <= right) c_.textR(right, b2, f, hint, C_FG);
  }

  // "36.5C>=30C" -> "36.5° ≥ 30°", "80h>72h" -> "80ч > 72ч", "520L>500L" -> "520л > 500л"
  static void reasonRu(const char* s, char* out, size_t n) {
    size_t k = 0;
    out[0] = 0;
    for (; *s && k + 8 < n; s++) {
      const char* t = nullptr;
      if (s[0] == '>' && s[1] == '=') { t = " ≥ "; s++; }
      else if (s[0] == '<' && s[1] == '=') { t = " ≤ "; s++; }
      else if (*s == '>') t = " > ";
      else if (*s == 'C') t = "°";
      else if (*s == 'h') t = "ч";
      else if (*s == 'L') t = "л";
      else if (strcmp(s, "dBm") == 0) { t = " дБм"; s += 2; }
      if (t) k += snprintf(out + k, n - k, "%s", t);
      else { out[k++] = *s; out[k] = 0; }
    }
  }

  void drawMeter() {
    drawHeader();
    if (!m_->valid) {
      c_.textC(w_ / 2, h_ / 2, F_M, "Нет данных", C_BAD);
      drawNet(h_ - lineH_ - 1);
      return;
    }
    int foot = 2 * lineH_ + 1, fy = h_ - foot;
    drawValues(hdrH_, fy - hdrH_ - (big_ ? 5 : 2));
    if (alert_.show) {
      drawAlert(fy, foot - 1);
    } else {
      drawStatus(fy);
      drawNet(fy + lineH_);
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

  static const uint8_t MAX_BANDS = 30;       // до 480 строк
  TftDriver tft_;
  UiCanvas c_;
  WifiInfo wifi_;
  AlertInfo alert_;
  ClockInfo clock_;
  const MeterData* m_ = nullptr;             // действительны только во время render()
  const MenuView* menu_ = nullptr;
  Scene scene_ = SPLASH;
  uint8_t idx_ = 0, cnt_ = 0;
  char lab1_[24] = "", lab2_[24] = "";
  bool ready_ = false, big_ = false;
  int w_ = 0, h_ = 0, pad_ = 4, hdrH_ = 18, lineH_ = 15;
  uint32_t now_ = 0;
  uint32_t hash_[MAX_BANDS] = {0};
  bool sent_[MAX_BANDS] = {false};
};
