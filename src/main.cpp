#include <Arduino.h>

#include "calibration.h"
#include "config.h"
#include "sensors.h"
#include "sentry/tilt.h"

// Sensor layer: sample, calibrate the mounting zero, run the local fallback.
// Backend uplink lives in the next commit.
namespace {

constexpr float ALARM_TILT_DEG = 5.0f;
constexpr int CAL_SAMPLES = 100;

uint32_t lastSample = 0;
sentry::Vec3 lastGoodAccel{0.0f, 0.0f, 1.0f};

void applyFallback(bool ok, const sentry::Tilt& tilt) {
  const bool alarm =
      ok && (std::fabs(tilt.pitch) > ALARM_TILT_DEG || std::fabs(tilt.roll) > ALARM_TILT_DEG);
  digitalWrite(PIN_BUZZER, alarm ? HIGH : LOW);
  digitalWrite(PIN_LED, ok ? (alarm ? HIGH : LOW) : (millis() / 250) % 2);
}

void calibrate() {
  sentry::Vec3 sum{0, 0, 0};
  sentry::Vec3 accel, gyro;
  int n = 0;
  for (int i = 0; i < CAL_SAMPLES; ++i) {
    if (sensors::readImu(accel, gyro)) {
      sum.x += accel.x;
      sum.y += accel.y;
      sum.z += accel.z;
      ++n;
    }
    delay(20);
  }
  if (n == 0 || !sentry::gravityOk({sum.x / n, sum.y / n, sum.z / n})) {
    Serial.println("{\"cal\":\"failed\",\"reason\":\"imu\"}");
    return;
  }
  const sentry::Tilt zero = sentry::tiltFromAccel({sum.x / n, sum.y / n, sum.z / n});
  calibration::capture(zero);
  Serial.printf("{\"cal\":\"%s\",\"pitch\":%.2f,\"roll\":%.2f}\n", calibration::version(),
                zero.pitch, zero.roll);
}

void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line == "cal") calibrate();
  else if (line == "info") Serial.printf("{\"node_id\":\"%s\",\"role\":\"%s\",\"cal\":\"%s\"}\n",
                                         SENTRY_NODE_ID, SENTRY_ROLE, calibration::version());
  else if (!line.isEmpty()) Serial.println("{\"cmd\":\"cal|info\"}");
}

void sample() {
  sentry::Vec3 accel{0, 0, 0};
  sentry::Vec3 gyro{0, 0, 0};
  const bool read = sensors::readImu(accel, gyro);
  const bool ok = read && sentry::finiteVec(accel) && sentry::gravityOk(accel);
  if (ok) lastGoodAccel = accel;

  const sentry::Tilt abs = sentry::tiltFromAccel(lastGoodAccel);
  const sentry::Tilt rel = sentry::relativeTilt(abs, calibration::baseline());
  applyFallback(ok, rel);

  Serial.printf(
      "{\"ok\":%d,\"ax\":%.3f,\"ay\":%.3f,\"az\":%.3f,\"pitch\":%.2f,\"roll\":%.2f,"
      "\"gyro\":[%.2f,%.2f,%.2f],\"rain_tips\":%u,\"soil_raw\":%d,\"battery_v\":%.2f}\n",
      ok, lastGoodAccel.x, lastGoodAccel.y, lastGoodAccel.z, rel.pitch, rel.roll, gyro.x, gyro.y,
      gyro.z, sensors::takeRainTips(), sensors::readSoilRaw(), sensors::readBatteryV());
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  calibration::begin();
  if (!sensors::begin()) Serial.println("{\"error\":\"imu_absent\"}");
  Serial.printf("{\"node_id\":\"%s\",\"role\":\"%s\",\"cal\":\"%s\",\"sample_ms\":%d}\n",
                SENTRY_NODE_ID, SENTRY_ROLE, calibration::version(), SAMPLE_INTERVAL_MS);
}

void loop() {
  handleSerial();
  const uint32_t now = millis();
  if (now - lastSample >= SAMPLE_INTERVAL_MS) {
    lastSample = now;
    sample();
  }
}
