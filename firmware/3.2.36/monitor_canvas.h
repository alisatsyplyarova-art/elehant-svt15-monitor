// Холст для цветного экрана: кадр рисуется полосами в ОЗУ, на дисплей уходят только изменившиеся полосы.
// Поэтому нет мерцания, а памяти нужно немного: ширина экрана x UI_BAND_H x 2 байта.
// Буфер статический: он занят с запуска, поэтому нехватка памяти во время работы на экран не влияет.
#pragma once
#include <Arduino.h>

#define UI_BAND_H 16
#ifndef UI_MAX_W
  #define UI_MAX_W 320      // наибольшая ширина экрана, задаётся в monitor_tft.h
#endif

struct UiGlyph { uint16_t cp, off; uint8_t w, h; int8_t x, y; uint8_t adv; };
struct UiFont  { const uint8_t* data; const UiGlyph* glyphs; uint16_t count; uint8_t cap; };   // cap: высота цифр

// Смешивание цветов RGB565, a = 0..15 (15: только fg)
static inline uint16_t uiMix(uint16_t bg, uint16_t fg, uint8_t a) {
  if (a >= 15) return fg;
  if (a == 0) return bg;
  uint32_t b = 15 - a;
  uint32_t r = ((fg >> 11) * a + (bg >> 11) * b + 7) / 15;
  uint32_t g = (((fg >> 5) & 63) * a + ((bg >> 5) & 63) * b + 7) / 15;
  uint32_t l = ((fg & 31) * a + (bg & 31) * b + 7) / 15;
  return (uint16_t)(r << 11 | g << 5 | l);
}

// Следующий символ строки UTF-8; при ошибке в кодировке возвращается '?'
static inline uint16_t uiNext(const char*& s) {
  uint8_t c = (uint8_t)*s++;
  if (c < 0x80) return c;
  int n = (c >> 5) == 6 ? 1 : ((c >> 4) == 14 ? 2 : ((c >> 3) == 30 ? 3 : 0));
  if (n == 0) return '?';
  uint32_t cp = c & (0x3F >> n);
  while (n--) {
    if (((uint8_t)*s & 0xC0) != 0x80) return '?';
    cp = cp << 6 | ((uint8_t)*s++ & 0x3F);
  }
  return cp > 0xFFFF ? '?' : (uint16_t)cp;
}

static inline const UiGlyph* uiGlyph(const UiFont& f, uint16_t cp) {
  int lo = 0, hi = (int)f.count - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    if (f.glyphs[mid].cp == cp) return &f.glyphs[mid];
    if (f.glyphs[mid].cp < cp) lo = mid + 1; else hi = mid - 1;
  }
  return cp == '?' ? nullptr : uiGlyph(f, '?');
}

static inline int uiWidth(const UiFont& f, const char* s) {
  int w = 0;
  while (*s) { const UiGlyph* g = uiGlyph(f, uiNext(s)); if (g) w += g->adv; }
  return w;
}

class UiCanvas {
 public:
  // false: экран шире буфера
  bool begin(int w, int h) {
    w_ = w; h_ = h;
    return w > 0 && w <= UI_MAX_W;
  }
  int w() const { return w_; }
  int h() const { return h_; }
  uint16_t* data() { return buf_; }
  void band(int y) { top_ = y; bottom_ = y + UI_BAND_H < h_ ? y + UI_BAND_H : h_; }
  int bandRows() const { return bottom_ - top_; }

  uint32_t hash() const {
    uint32_t k = 2166136261u;
    for (int i = 0, n = w_ * bandRows(); i < n; i++) k = (k ^ buf_[i]) * 16777619u;
    return k;
  }

  void rect(int x, int y, int w, int h, uint16_t c) {
    int x1 = x + w > w_ ? w_ : x + w, y1 = y + h > bottom_ ? bottom_ : y + h;
    if (x < 0) x = 0;
    if (y < top_) y = top_;
    for (; y < y1; y++) {
      uint16_t* p = buf_ + (y - top_) * w_;
      for (int i = x; i < x1; i++) p[i] = c;
    }
  }

  // Прямоугольник со скруглёнными сглаженными углами
  void round(int x, int y, int w, int h, int r, uint16_t c) {
    if (y >= bottom_ || y + h <= top_) return;
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    rect(x, y + r, w, h - 2 * r, c);
    rect(x + r, y, w - 2 * r, r, c);
    rect(x + r, y + h - r, w - 2 * r, r, c);
    for (int j = 0; j < r; j++) {
      for (int i = 0; i < r; i++) {
        int in = 0;                              // 4x4 подточки, координаты в 1/8 точки
        for (int k = 0; k < 16; k++) {
          int dx = r * 8 - (i * 8 + 1 + (k & 3) * 2), dy = r * 8 - (j * 8 + 1 + (k >> 2) * 2);
          if (dx * dx + dy * dy <= r * r * 64) in++;
        }
        uint8_t a = in > 15 ? 15 : in;
        blend(x + i, y + j, c, a);
        blend(x + w - 1 - i, y + j, c, a);
        blend(x + i, y + h - 1 - j, c, a);
        blend(x + w - 1 - i, y + h - 1 - j, c, a);
      }
    }
  }

  // Текст от x, base: базовая линия. maxW > 0: не поместившийся хвост заменяется на "…".
  // Возвращает x после текста.
  int text(int x, int base, const UiFont& f, const char* s, uint16_t c, int maxW = 0) {
    const UiGlyph* dots = nullptr;
    int lim = 0;
    if (maxW > 0 && uiWidth(f, s) > maxW) {
      dots = uiGlyph(f, 0x2026);
      lim = x + maxW - (dots ? dots->adv : 0);
    }
    while (*s) {
      const UiGlyph* g = uiGlyph(f, uiNext(s));
      if (!g) continue;
      if (dots && x + g->adv > lim) {
        if (x <= lim) { glyph(x, base, f, *dots, c); x += dots->adv; }
        break;
      }
      glyph(x, base, f, *g, c);
      x += g->adv;
    }
    return x;
  }
  void textR(int right, int base, const UiFont& f, const char* s, uint16_t c) {
    text(right - uiWidth(f, s), base, f, s, c);
  }
  void textC(int mid, int base, const UiFont& f, const char* s, uint16_t c, int maxW = 0) {
    int w = uiWidth(f, s);
    if (maxW <= 0) maxW = w_ - 4;
    if (w > maxW) w = maxW;
    text(mid - w / 2, base, f, s, c, maxW);
  }

 private:
  void blend(int x, int y, uint16_t c, uint8_t a) {
    if (x < 0 || x >= w_ || y < top_ || y >= bottom_) return;
    uint16_t& p = buf_[(y - top_) * w_ + x];
    p = uiMix(p, c, a);
  }
  void glyph(int x, int base, const UiFont& f, const UiGlyph& g, uint16_t c) {
    int y0 = base + g.y;
    if (y0 >= bottom_ || y0 + g.h <= top_) return;
    const uint8_t* d = f.data + g.off;
    int i = 0;
    for (int j = 0; j < g.h; j++)
      for (int k = 0; k < g.w; k++, i++) {
        uint8_t a = (i & 1) ? d[i >> 1] & 15 : d[i >> 1] >> 4;
        if (a) blend(x + g.x + k, y0 + j, c, a);
      }
  }

  uint16_t buf_[UI_MAX_W * UI_BAND_H];
  int w_ = 0, h_ = 0, top_ = 0, bottom_ = 0;
};
