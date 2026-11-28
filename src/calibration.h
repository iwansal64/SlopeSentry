#pragma once
#include "sentry/tilt.h"

// Calibrated mounting zero, persisted in NVS so a reboot keeps the same datum.
namespace calibration {

void begin();
sentry::Tilt baseline();
const char* version();

// Store a new zero. Bumps calibration_version so SlopeGuard can trace the
// packet to the configuration it was taken under.
void capture(const sentry::Tilt& tilt);

}  // namespace calibration
