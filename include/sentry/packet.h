#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "sentry/tilt.h"

// One telemetry packet, schema_version 1. Authoritative contract:
// ../SlopeGuard/docs/system_contract.md (rust/slopeguard/src/contract.rs).
namespace telemetry {

struct Sample {
  const char* siteId;
  const char* nodeId;
  const char* nodeRole;  // "movement" | "reference"
  uint32_t seq;
  int64_t epoch;  // UTC seconds; rfc3339() applies the site offset
  sentry::Vec3 accel;
  sentry::Tilt baseline;  // calibrated zero, from NVS
  sentry::Vec3 gyro;
  bool hasGyro;
  bool hasRain;
  float rainMm;
  bool hasSoil;
  int soilRaw;
  float soilPct;
  float batteryV;
  int32_t signalDbm;
  const char* firmware;
  const char* calibrationVersion;
  bool sensorsOk;  // false -> sensor_status "FAULT"
};

std::string rfc3339(int64_t epoch, int offsetSeconds);

// Error codes mirroring contract.rs; empty when the packet is acceptable.
std::vector<std::string> validate(const Sample& s);

// Serialized JSON, or "" when validate() reports any error. Missing optional
// sensors serialize as null, never 0.
std::string build(const Sample& s);

}  // namespace telemetry
