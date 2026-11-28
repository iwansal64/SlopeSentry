#include "calibration.h"

#include <Arduino.h>
#include <Preferences.h>

#include <cstdio>

namespace {

Preferences prefs;
sentry::Tilt zero{0.0f, 0.0f};
uint8_t revision = 1;
char versionBuf[16] = "cal-1";

void refreshVersion() {
  std::snprintf(versionBuf, sizeof(versionBuf), "cal-%u", revision);
}

}  // namespace

void calibration::begin() {
  prefs.begin("sentry", false);
  zero.pitch = prefs.getFloat("bp", 0.0f);
  zero.roll = prefs.getFloat("br", 0.0f);
  revision = prefs.getUChar("cv", 1);
  refreshVersion();
}

sentry::Tilt calibration::baseline() { return zero; }

const char* calibration::version() { return versionBuf; }

void calibration::capture(const sentry::Tilt& tilt) {
  zero = tilt;
  revision++;
  if (revision == 0) revision = 1;
  prefs.putFloat("bp", zero.pitch);
  prefs.putFloat("br", zero.roll);
  prefs.putUChar("cv", revision);
  refreshVersion();
}
