#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>

// 240x240 round IPS (GC9A01). Header stays Arduino-free so the native test can
// include it; only display.cpp pulls the Adafruit stack.
namespace display {

struct Status {
  const char* nodeId;
  const char* calVersion;
  float pitchDeg;  // calibrated, relative to baseline
  float rollDeg;
  float soilPct;
  float rainMm;  // this interval
  float batteryV;
  uint32_t seq;
  uint32_t queued;
  uint32_t uptimeS;
  int32_t rssi;
  bool online;
  bool sensorsOk;
  bool alarm;
};

void begin();
void show(const Status& s);

// Bring-up aid: full-screen red/green/blue/white fills with serial echo, then
// back to black. If none of these appear, the panel is not receiving init.
void selftest();

// Bring-up aid, stronger: sweeps {ST7789, GC9A01} x {as-wired, DC/RST swapped,
// SDA/SCL swapped} over software SPI so no hardware-SPI pin mapping is assumed.
// Each attempt is serial-tagged; the screen that turns red identifies the combo.
void diag();

inline const char* health(bool sensorsOk, bool alarm) {
  if (!sensorsOk) return "FAULT";
  return alarm ? "TILT" : "OK";
}

// "42s" / "5m03s" / "3h07m" / "2d04h"
inline void formatUptime(uint32_t seconds, char* out, size_t n) {
  const uint32_t d = seconds / 86400;
  const uint32_t h = (seconds / 3600) % 24;
  const uint32_t m = (seconds / 60) % 60;
  const uint32_t s = seconds % 60;
  if (d) {
    std::snprintf(out, n, "%lud%02luh", static_cast<unsigned long>(d), static_cast<unsigned long>(h));
  } else if (h) {
    std::snprintf(out, n, "%luh%02lum", static_cast<unsigned long>(h), static_cast<unsigned long>(m));
  } else if (m) {
    std::snprintf(out, n, "%lum%02lus", static_cast<unsigned long>(m), static_cast<unsigned long>(s));
  } else {
    std::snprintf(out, n, "%lus", static_cast<unsigned long>(s));
  }
}

}  // namespace display
