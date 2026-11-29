// g++ -std=c++17 -Iinclude src/packet.cpp test/test_packet.cpp -o /tmp/p && /tmp/p
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>

#include "sentry/packet.h"

namespace {

telemetry::Sample base() {
  telemetry::Sample s{};
  s.siteId = "SLOPE-001";
  s.nodeId = "IMU-MOVE-01";
  s.nodeRole = "movement";
  s.seq = 7;
  s.epoch = 1795500000;  // 2026-11-24T06:00:00Z
  s.accel = {0.0f, 0.0f, 1.0f};
  s.baseline = {0.0f, 0.0f};
  s.gyro = {0.0f, 0.0f, 0.0f};
  s.hasGyro = false;
  s.hasRain = false;
  s.hasSoil = false;
  s.batteryV = 4.01f;
  s.signalDbm = -76;
  s.firmware = "0.1.0";
  s.calibrationVersion = "cal-1";
  s.sensorsOk = true;
  return s;
}

}  // namespace

int main() {
  assert(telemetry::rfc3339(1795500000, 25200) == "2026-11-24T13:00:00+07:00");

  telemetry::Sample s = base();
  assert(telemetry::validate(s).empty());
  const std::string json = telemetry::build(s);
  assert(!json.empty());
  assert(json.find("\"schema_version\":2") != std::string::npos);
  assert(json.find("\"tilt_pitch_deg\":0.000") != std::string::npos);

  telemetry::Sample offset = base();
  offset.baseline = {2.0f, -1.0f};
  offset.accel = {-0.5f, 0.0f, 0.866025f};
  const std::string off = telemetry::build(offset);
  assert(off.find("\"tilt_pitch_deg\":28.000") != std::string::npos);
  assert(off.find("\"tilt_roll_deg\":1.000") != std::string::npos);
  assert(json.find("\"gyro_x_dps\":null") != std::string::npos);
  assert(json.find("\"soil_moisture_raw\":null") != std::string::npos);
  assert(json.find("\"temp_c\":null") != std::string::npos);

  telemetry::Sample bad = base();
  bad.accel = {0.0f, 0.0f, 0.0f};
  assert(telemetry::validate(bad).size() > 0);
  assert(telemetry::build(bad).empty());

  telemetry::Sample nan = base();
  nan.accel = {NAN, 0.0f, 1.0f};
  assert(telemetry::build(nan).empty());

  telemetry::Sample lowBatt = base();
  lowBatt.batteryV = 2.5f;
  assert(telemetry::build(lowBatt).empty());

  telemetry::Sample badId = base();
  badId.nodeId = "lowercase";
  assert(telemetry::build(badId).empty());

  telemetry::Sample refRole = base();
  refRole.nodeRole = "reference";
  const auto errors = telemetry::validate(refRole);
  assert(errors.size() == 1 && errors[0] == "bad:node_role");
  assert(telemetry::build(refRole).empty());

  telemetry::Sample fault = base();
  fault.sensorsOk = false;
  assert(telemetry::build(fault).find("\"sensor_status\":\"FAULT\"") != std::string::npos);

  std::puts("packet ok");
  return 0;
}
