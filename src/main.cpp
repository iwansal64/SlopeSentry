#include <Arduino.h>
#include <Preferences.h>

#include <cstring>

#include "calibration.h"
#include "config.h"
#include "net.h"
#include "sensors.h"
#include "sentry/packet.h"
#include "sentry/tilt.h"

namespace {

constexpr float ALARM_TILT_DEG = 5.0f;
constexpr int CAL_SAMPLES = 100;
constexpr uint32_t SEQ_SAVE_EVERY = 32;

Preferences prefs;
uint32_t seq = 0;
uint32_t lastSample = 0;
sentry::Vec3 lastGoodAccel{0.0f, 0.0f, 1.0f};

// Skip a block on boot so a reboot cannot re-use a seq the server already
// stored; save every SEQ_SAVE_EVERY so the block is wider than what is unsaved.
void beginSeq() {
  prefs.begin("sentry", false);
  seq = prefs.getUInt("seq", 0) + SEQ_SAVE_EVERY;
  prefs.putUInt("seq", seq);
}

void bumpSeq() {
  ++seq;
  if (seq % SEQ_SAVE_EVERY == 0) prefs.putUInt("seq", seq);
}

bool hasEnv() { return std::strcmp(SENTRY_ROLE, "movement") == 0; }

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
  calibration::capture(sentry::tiltFromAccel({sum.x / n, sum.y / n, sum.z / n}));
  Serial.printf("{\"cal\":\"%s\",\"pitch\":%.2f,\"roll\":%.2f}\n", calibration::version(),
                calibration::baseline().pitch, calibration::baseline().roll);
}

void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line == "cal") {
    calibrate();
  } else if (line == "info") {
    Serial.printf(
        "{\"node_id\":\"%s\",\"role\":\"%s\",\"cal\":\"%s\",\"seq\":%u,\"online\":%d,"
        "\"rssi\":%d,\"queued\":%u}\n",
        SENTRY_NODE_ID, SENTRY_ROLE, calibration::version(), static_cast<unsigned>(seq),
        net::online(), static_cast<int>(net::rssi()), static_cast<unsigned>(net::pending()));
  } else if (!line.isEmpty()) {
    Serial.println("{\"cmd\":\"cal|info\"}");
  }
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

  const bool env = hasEnv();
  const uint32_t tips = env ? sensors::takeRainTips() : 0;

  telemetry::Sample s{};
  s.siteId = SENTRY_SITE_ID;
  s.nodeId = SENTRY_NODE_ID;
  s.nodeRole = SENTRY_ROLE;
  s.seq = seq;
  s.epoch = net::epoch();
  s.accel = lastGoodAccel;
  s.baseline = calibration::baseline();
  s.gyro = gyro;
  s.hasGyro = read;
  s.hasRain = env;
  // Saturation, not invention: >50 mm per 10 s is outside the gauge and the contract.
  s.rainMm = std::fmin(50.0f, tips * RAIN_MM_PER_TIP);
  s.hasSoil = env;
  s.soilRaw = env ? sensors::readSoilRaw() : 0;
  s.soilPct = env ? std::fmax(0.0f, std::fmin(100.0f, 100.0f * (SOIL_RAW_DRY - s.soilRaw) /
                                                              (SOIL_RAW_DRY - SOIL_RAW_WET)))
                  : 0.0f;
  s.batteryV = sensors::readBatteryV();
  s.signalDbm = net::rssi();
  s.firmware = "0.1.0";
  s.calibrationVersion = calibration::version();
  s.sensorsOk = ok;

  const std::string body = telemetry::build(s);
  if (body.empty()) {
    Serial.printf("{\"drop\":\"contract\",\"epoch\":%lld,\"battery_v\":%.2f,\"ok\":%d}\n",
                  static_cast<long long>(s.epoch), s.batteryV, ok);
    return;
  }
  bumpSeq();
  net::enqueue(body);
  Serial.printf("{\"queued\":%u,\"seq\":%u}\n", static_cast<unsigned>(net::pending()),
                static_cast<unsigned>(s.seq));
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  calibration::begin();
  beginSeq();
  if (!sensors::begin()) Serial.println("{\"error\":\"imu_absent\"}");
  net::begin();
  Serial.printf("{\"node_id\":\"%s\",\"role\":\"%s\",\"cal\":\"%s\",\"sample_ms\":%d}\n",
                SENTRY_NODE_ID, SENTRY_ROLE, calibration::version(), SAMPLE_INTERVAL_MS);
}

void loop() {
  handleSerial();
  net::maintain();
  net::flush();

  const uint32_t now = millis();
  if (now - lastSample >= SAMPLE_INTERVAL_MS) {
    lastSample = now;
    sample();
  }
}
