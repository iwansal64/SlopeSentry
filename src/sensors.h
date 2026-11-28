#pragma once
#include <cstdint>

#include "sentry/tilt.h"

namespace sensors {

bool begin();
bool imuPresent();
bool readImu(sentry::Vec3& accel, sentry::Vec3& gyro);

float readBatteryV();
int readSoilRaw();
uint32_t takeRainTips();

}  // namespace sensors
