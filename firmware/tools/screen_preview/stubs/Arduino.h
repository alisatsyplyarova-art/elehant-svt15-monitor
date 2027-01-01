// Заглушка Arduino для рисования экрана на компьютере
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#define CONFIG_IDF_TARGET_ESP32S3 1
#define PROGMEM
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define LOW 0
#define HIGH 1
extern uint32_t g_ms;
inline uint32_t millis() { return g_ms; }
inline void delay(uint32_t) {}
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
struct StubSerial { template <class... A> void printf(const char*, A...) {} void println(const char* = "") {} void print(const char*) {} };
static StubSerial Serial0;
