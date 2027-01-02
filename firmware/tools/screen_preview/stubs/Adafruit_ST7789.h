// Заглушка дисплея: пиксели складываются в массив, считаются отправленные точки
#pragma once
#include <vector>
#include "Arduino.h"
#include "SPI.h"
struct Adafruit_ST7789 {
  static int W, H;
  std::vector<uint16_t> px;
  size_t pushed = 0;
  int fills = 0;                 // сколько раз экран заливался целиком
  std::vector<uint8_t> writes;   // сколько раз точка записана за кадр
  void frame() { writes.assign(W * H, 0); }
  int x0 = 0, y0 = 0, ww = 0;
  Adafruit_ST7789(StubSpi*, int, int, int) {}
  void init(int, int) { px.assign(W * H, 0); }
  void setRotation(int) {}
  void fillScreen(uint16_t c) { fills++; px.assign(W * H, c); }
  int width() { return W; }
  int height() { return H; }
  void startWrite() {}
  void endWrite() {}
  void setAddrWindow(int x, int y, int w, int) { x0 = x; y0 = y; ww = w; }
  void writePixels(uint16_t* p, uint32_t n) {
    pushed += n;
    for (uint32_t i = 0; i < n; i++) {
      size_t k = (y0 + i / ww) * W + x0 + i % ww;
      px.at(k) = p[i];
      if (k < writes.size()) writes[k]++;
    }
  }
};
