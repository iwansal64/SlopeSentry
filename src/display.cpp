#include "display.h"

#include <Adafruit_GC9A01A.h>
#include <Adafruit_ST7789.h>
#include <Arduino.h>
#include <SPI.h>

#include <cmath>
#include <cstdio>
#include <cstring>

#include "config.h"

#if defined(DISPLAY_ST7789)
using Panel = Adafruit_ST7789;
#elif defined(DISPLAY_GC9A01)
using Panel = Adafruit_GC9A01A;
#else
#error "Define DISPLAY_ST7789 or DISPLAY_GC9A01 in config.h"
#endif

namespace
{

  Panel tft(PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);

  constexpr uint16_t kBg = 0x000C; // #000060
  constexpr uint16_t kFg = 0xFFFF;
  constexpr uint16_t kDim = 0xBDF7; // light grey: 0x8410 is unreadable on blue
  constexpr uint16_t kOk = 0x07E0;
  constexpr uint16_t kAlarm = 0xFD20; // tilt: orange
  constexpr uint16_t kFault = 0xF800; // fault: red

  // Default font is 6x8 pixels per char at size 1; centre against the 240 px panel.
  void centered(const char *text, int16_t y, uint8_t size, uint16_t color)
  {
    tft.setTextSize(size);
    tft.setTextColor(color, kBg);
    const int16_t w = static_cast<int16_t>(std::strlen(text)) * 6 * size;
    tft.setCursor((tft.width() - w) / 2, y);
    tft.print(text);
  }

  void degree(char *buf, size_t n, float v)
  {
    std::snprintf(buf, n, "%.1f%c", static_cast<double>(v), static_cast<char>(0xF8)); // CP437 deg
  }

} // namespace

void display::begin()
{
  pinMode(PIN_TFT_BL, OUTPUT);
  digitalWrite(PIN_TFT_BL, HIGH);
#if defined(DISPLAY_ST7789)
  tft.init(240, 240, DISPLAY_SPI_MODE);
  tft.setSPISpeed(40000000);
  tft.invertDisplay(DISPLAY_INVERT);
#else
  tft.begin();
#endif
  tft.setRotation(0);
  tft.cp437(true);
  tft.fillScreen(kBg);
}

void display::selftest()
{
  const struct
  {
    const char *name;
    uint16_t color;
  } steps[] = {{"red", 0xF800}, {"green", 0x07E0}, {"blue", 0x001F}, {"white", 0xFFFF}};
  for (const auto &step : steps)
  {
    tft.fillScreen(step.color);
    Serial.printf("{\"test\":\"display\",\"fill\":\"%s\"}\n", step.name);
    delay(800);
  }
  tft.fillScreen(kBg);
}

void display::diag()
{
  pinMode(PIN_TFT_BL, OUTPUT);
  digitalWrite(PIN_TFT_BL, LOW);
  delay(400);
  digitalWrite(PIN_TFT_BL, HIGH);
  delay(400);
  Serial.println("{\"diag\":\"backlight\",\"pulse\":1}");

  struct Combo
  {
    bool st7789;
    const char *tag;
    int dc, rst, mosi, sclk;
    uint8_t mode;
    uint16_t color;
  };
  const Combo combos[] = {
      {true, "st7789-mode0", PIN_TFT_DC, PIN_TFT_RST, PIN_TFT_MOSI, PIN_TFT_SCLK, SPI_MODE0, 0xF800},
      {true, "st7789-mode2", PIN_TFT_DC, PIN_TFT_RST, PIN_TFT_MOSI, PIN_TFT_SCLK, SPI_MODE2, 0x8410},
      {true, "st7789-mode3", PIN_TFT_DC, PIN_TFT_RST, PIN_TFT_MOSI, PIN_TFT_SCLK, SPI_MODE3, 0x07E0},
      {true, "st7789-dc-rst-swapped", PIN_TFT_RST, PIN_TFT_DC, PIN_TFT_MOSI, PIN_TFT_SCLK, SPI_MODE0, 0x001F},
      {true, "st7789-sda-scl-swapped", PIN_TFT_DC, PIN_TFT_RST, PIN_TFT_SCLK, PIN_TFT_MOSI, SPI_MODE0, 0x07FF},
      {false, "gc9a01-mode0", PIN_TFT_DC, PIN_TFT_RST, PIN_TFT_MOSI, PIN_TFT_SCLK, SPI_MODE0, 0xF81F},
      {false, "gc9a01-mode2", PIN_TFT_DC, PIN_TFT_RST, PIN_TFT_MOSI, PIN_TFT_SCLK, SPI_MODE2, 0x4208},
      {false, "gc9a01-mode3", PIN_TFT_DC, PIN_TFT_RST, PIN_TFT_MOSI, PIN_TFT_SCLK, SPI_MODE3, 0xFFE0},
      {false, "gc9a01-dc-rst-swapped", PIN_TFT_RST, PIN_TFT_DC, PIN_TFT_MOSI, PIN_TFT_SCLK, SPI_MODE0, 0xFFFF},
      {false, "gc9a01-sda-scl-swapped", PIN_TFT_DC, PIN_TFT_RST, PIN_TFT_SCLK, PIN_TFT_MOSI, SPI_MODE0, 0xFC18},
  };
  for (const Combo &c : combos)
  {
    Serial.printf("{\"diag\":\"try\",\"driver\":\"%s\",\"tag\":\"%s\"}\n",
                  c.st7789 ? "st7789" : "gc9a01", c.tag);
    if (c.st7789)
    {
      Adafruit_ST7789 d(PIN_TFT_CS, c.dc, c.mosi, c.sclk, c.rst);
      d.init(240, 240, c.mode);
      d.fillScreen(c.color);
      delay(2500);
      d.fillScreen(0x0000);
    }
    else
    {
      Adafruit_GC9A01A d(PIN_TFT_CS, c.dc, c.mosi, c.sclk, c.rst);
      d.begin();
      d.fillScreen(c.color);
      delay(2500);
      d.fillScreen(0x0000);
    }
    Serial.println("{\"diag\":\"done\"}");
  }
}

void display::show(const Status &s)
{
  tft.fillScreen(kBg);

  centered(s.nodeId ? s.nodeId : "", 6, 1, kFg);

  char line[40];
  if (s.online)
  {
    std::snprintf(line, sizeof(line), "ONLINE %d dBm", static_cast<int>(s.rssi));
  }
  else
  {
    std::snprintf(line, sizeof(line), "OFFLINE");
  }
  centered(line, 18, 1, s.online ? kOk : kFault);

  char value[16];
  degree(value, sizeof(value), s.pitchDeg);
  centered("PITCH", 36, 1, kDim);
  centered(value, 46, 4, s.alarm ? kAlarm : kFg);

  degree(value, sizeof(value), s.rollDeg);
  centered("ROLL", 84, 1, kDim);
  centered(value, 94, 4, s.alarm ? kAlarm : kFg);

  const bool fault = !s.sensorsOk;
  const uint16_t healthColor = fault ? kFault : (s.alarm ? kAlarm : kOk);
  centered(health(s.sensorsOk, s.alarm), 134, 2, healthColor);

  std::snprintf(line, sizeof(line), "SOIL %.0f%%  RAIN %.1fmm", static_cast<double>(s.soilPct),
                static_cast<double>(s.rainMm));
  centered(line, 158, 1, kFg);

  std::snprintf(line, sizeof(line), "BATT %.2fV  SEQ %lu", static_cast<double>(s.batteryV),
                static_cast<unsigned long>(s.seq));
  centered(line, 172, 1, kFg);

  char up[12];
  formatUptime(s.uptimeS, up, sizeof(up));
  std::snprintf(line, sizeof(line), "UP %s  Q %lu", up, static_cast<unsigned long>(s.queued));
  centered(line, 186, 1, kDim);

  centered(s.calVersion ? s.calVersion : "", 200, 1, kDim);
}
