#include <Arduino.h>
#include <Preferences.h>

#include "calibration.h"
#include "config.h"
#include "display.h"
#include "net.h"
#include "sensors.h"
#include "sentry/packet.h"
#include "sentry/tilt.h"

#if (defined(TEST_IMU) + defined(TEST_RAIN) + defined(TEST_SOIL) + defined(TEST_BATTERY) + \
     defined(TEST_DISPLAY) + defined(TEST_DISPLAY_RAW)) > 1
#error "Define at most one TEST_<SENSOR> in config.h"
#endif

namespace
{

  constexpr float ALARM_TILT_DEG = 5.0f;
  constexpr int CAL_SAMPLES = 100;
  constexpr uint32_t SEQ_SAVE_EVERY = 32;

  Preferences prefs;
  uint32_t seq = 0;
  uint32_t lastSample = 0;
  sentry::Vec3 lastGoodAccel{0.0f, 0.0f, 1.0f};

  // Skip a block on boot so a reboot cannot re-use a seq the server already
  // stored; save every SEQ_SAVE_EVERY so the block is wider than what is unsaved.
  void beginSeq()
  {
    prefs.begin("sentry", false);
    seq = prefs.getUInt("seq", 0) + SEQ_SAVE_EVERY;
    prefs.putUInt("seq", seq);
  }

  void bumpSeq()
  {
    ++seq;
    if (seq % SEQ_SAVE_EVERY == 0)
      prefs.putUInt("seq", seq);
  }

  void applyFallback(bool ok, const sentry::Tilt &tilt)
  {
    const bool alarm =
        ok && (std::fabs(tilt.pitch) > ALARM_TILT_DEG || std::fabs(tilt.roll) > ALARM_TILT_DEG);
    digitalWrite(PIN_BUZZER, alarm ? HIGH : LOW);
    digitalWrite(PIN_LED, ok ? (alarm ? HIGH : LOW) : (millis() / 250) % 2);
  }

  void showStatus(bool ok, const sentry::Tilt &tilt, float rainMm, float soilPct, float batteryV,
                  uint32_t seq)
  {
    display::Status d{};
    d.nodeId = SENTRY_NODE_ID;
    d.calVersion = calibration::version();
    d.pitchDeg = tilt.pitch;
    d.rollDeg = tilt.roll;
    d.soilPct = soilPct;
    d.rainMm = rainMm;
    d.batteryV = batteryV;
    d.seq = seq;
    d.queued = net::pending();
    d.uptimeS = millis() / 1000;
    d.rssi = net::rssi();
    d.online = net::online();
    d.sensorsOk = ok;
    d.alarm = std::fabs(tilt.pitch) > ALARM_TILT_DEG || std::fabs(tilt.roll) > ALARM_TILT_DEG;
    display::show(d);
  }

  void calibrate()
  {
    sentry::Vec3 sum{0, 0, 0};
    sentry::Vec3 accel, gyro;
    int n = 0;
    for (int i = 0; i < CAL_SAMPLES; ++i)
    {
      if (sensors::readImu(accel, gyro))
      {
        sum.x += accel.x;
        sum.y += accel.y;
        sum.z += accel.z;
        ++n;
      }
      delay(20);
    }
    if (n == 0 || !sentry::gravityOk({sum.x / n, sum.y / n, sum.z / n}))
    {
      Serial.println("{\"cal\":\"failed\",\"reason\":\"imu\"}");
      return;
    }
    calibration::capture(sentry::tiltFromAccel({sum.x / n, sum.y / n, sum.z / n}));
    Serial.printf("{\"cal\":\"%s\",\"pitch\":%.2f,\"roll\":%.2f}\n", calibration::version(),
                  calibration::baseline().pitch, calibration::baseline().roll);
  }

  void handleSerial()
  {
    if (!Serial.available())
      return;
    String line = Serial.readStringUntil('\n');
    line.trim();
    if (line == "cal")
    {
      calibrate();
    }
    else if (line == "info")
    {
      Serial.printf(
          "{\"node_id\":\"%s\",\"role\":\"%s\",\"cal\":\"%s\",\"seq\":%u,\"online\":%d,"
          "\"rssi\":%d,\"queued\":%u}\n",
          SENTRY_NODE_ID, "movement", calibration::version(), static_cast<unsigned>(seq),
          net::online(), static_cast<int>(net::rssi()), static_cast<unsigned>(net::pending()));
    }
    else if (!line.isEmpty())
    {
      Serial.println("{\"cmd\":\"cal|info\"}");
    }
  }

  void sample()
  {
    sentry::Vec3 accel{0, 0, 0};
    sentry::Vec3 gyro{0, 0, 0};
    const bool read = sensors::readImu(accel, gyro);
    const bool ok = read && sentry::finiteVec(accel) && sentry::gravityOk(accel);
    if (ok)
      lastGoodAccel = accel;

    const sentry::Tilt abs = sentry::tiltFromAccel(lastGoodAccel);
    const sentry::Tilt rel = sentry::relativeTilt(abs, calibration::baseline());
    applyFallback(ok, rel);

    const uint32_t tips = sensors::takeRainTips();

    telemetry::Sample s{};
    s.siteId = SENTRY_SITE_ID;
    s.nodeId = SENTRY_NODE_ID;
    s.nodeRole = "movement";
    s.seq = seq;
    s.epoch = net::epoch();
    s.accel = lastGoodAccel;
    s.baseline = calibration::baseline();
    s.gyro = gyro;
    s.hasGyro = read;
    s.hasRain = true;
    // Saturation, not invention: >50 mm per 10 s is outside the gauge and the contract.
    s.rainMm = std::fmin(50.0f, tips * RAIN_MM_PER_TIP);
    s.hasSoil = true;
    s.soilRaw = sensors::readSoilRaw();
    s.soilPct = std::fmax(0.0f, std::fmin(100.0f, 100.0f * (SOIL_RAW_DRY - s.soilRaw) /
                                                      (SOIL_RAW_DRY - SOIL_RAW_WET)));
    s.batteryV = sensors::readBatteryV();
    s.signalDbm = net::rssi();
    s.firmware = "0.1.0";
    s.calibrationVersion = calibration::version();
    s.sensorsOk = ok;

    showStatus(ok, rel, s.rainMm, s.soilPct, s.batteryV, s.seq);

    const std::string body = telemetry::build(s);
    if (body.empty())
    {
      Serial.printf("{\"drop\":\"contract\",\"epoch\":%lld,\"battery_v\":%.2f,\"ok\":%d}\n",
                    static_cast<long long>(s.epoch), s.batteryV, ok);
      return;
    }
    bumpSeq();
    net::enqueue(body);
    Serial.printf("{\"queued\":%u,\"seq\":%u}\n", static_cast<unsigned>(net::pending()),
                  static_cast<unsigned>(s.seq));
  }

#if defined(TEST_IMU) || defined(TEST_RAIN) || defined(TEST_SOIL) || defined(TEST_BATTERY) || \
    defined(TEST_DISPLAY) || defined(TEST_DISPLAY_RAW)

  void printTest()
  {
#if defined(TEST_IMU)
    sentry::Vec3 a{}, g{};
    const bool ok = sensors::readImu(a, g);
    Serial.printf(
        "{\"test\":\"imu\",\"ok\":%d,\"ax\":%.3f,\"ay\":%.3f,\"az\":%.3f,\"gx\":%.2f,"
        "\"gy\":%.2f,\"gz\":%.2f,\"gravity_ok\":%d}\n",
        ok, a.x, a.y, a.z, g.x, g.y, g.z, ok && sentry::gravityOk(a));
#elif defined(TEST_RAIN)
    const uint32_t tips = sensors::takeRainTips();
    Serial.printf("{\"test\":\"rain\",\"tips\":%u,\"mm\":%.3f}\n", static_cast<unsigned>(tips),
                  tips * RAIN_MM_PER_TIP);
#elif defined(TEST_SOIL)
    const int raw = sensors::readSoilRaw();
    const float pct =
        100.0f * (SOIL_RAW_DRY - raw) / static_cast<float>(SOIL_RAW_DRY - SOIL_RAW_WET);
    Serial.printf("{\"test\":\"soil\",\"raw\":%d,\"pct\":%.1f}\n", raw,
                  std::fmax(0.0f, std::fmin(100.0f, pct)));
#elif defined(TEST_BATTERY)
    Serial.printf("{\"test\":\"battery\",\"v\":%.2f}\n", sensors::readBatteryV());
#elif defined(TEST_DISPLAY)
    // Three canned screens, one per health state, so a bench run proves every
    // colour, the degree glyph, and the uptime formatter without a tilted board.
    static uint8_t screen = 0;
    const char *names[] = {"ok", "tilt", "fault"};
    display::Status d{};
    d.nodeId = SENTRY_NODE_ID;
    d.calVersion = "cal-9";
    d.pitchDeg = screen == 1 ? 12.3f : 0.4f;
    d.rollDeg = screen == 1 ? -8.7f : -0.2f;
    d.soilPct = 47.0f;
    d.rainMm = 1.4f;
    d.batteryV = 3.92f;
    d.seq = 12345 + screen;
    d.queued = 2;
    d.uptimeS = 3725;
    d.rssi = -61;
    d.online = screen != 2;
    d.sensorsOk = screen != 2;
    d.alarm = screen == 1;
    display::show(d);
    Serial.printf("{\"test\":\"display\",\"screen\":\"%s\",\"health\":\"%s\"}\n", names[screen],
                  display::health(d.sensorsOk, d.alarm));
    screen = (screen + 1) % 3;
#endif
  }

#endif // TEST_*

} // namespace

#if defined(TEST_IMU) || defined(TEST_RAIN) || defined(TEST_SOIL) || defined(TEST_BATTERY) || \
    defined(TEST_DISPLAY) || defined(TEST_DISPLAY_RAW)

void setup()
{
  Serial.begin(115200);
  delay(200);
#if defined(TEST_DISPLAY_RAW)
  display::diag();
#elif defined(TEST_DISPLAY)
  display::begin();
  display::selftest();
#else
  sensors::begin();
#endif
  Serial.printf("{\"mode\":\"test\",\"sensor\":\"%s\",\"interval_ms\":1000}\n",
#if defined(TEST_IMU)
                "imu"
#elif defined(TEST_RAIN)
                "rain"
#elif defined(TEST_SOIL)
                "soil"
#elif defined(TEST_DISPLAY_RAW)
                "display_diag"
#elif defined(TEST_DISPLAY)
                "display"
#else
                "battery"
#endif
  );
}

void loop()
{
  printTest();
  delay(1000);
}

#else

void setup()
{
  Serial.begin(115200);
  delay(200);
  calibration::begin();
  beginSeq();
  if (!sensors::begin())
    Serial.println("{\"error\":\"imu_absent\"}");
  display::begin();
  net::begin();
  Serial.printf("{\"node_id\":\"%s\",\"role\":\"movement\",\"cal\":\"%s\",\"sample_ms\":%d}\n",
                SENTRY_NODE_ID, calibration::version(), SAMPLE_INTERVAL_MS);
}

void loop()
{
  handleSerial();
  net::maintain();
  net::flush();

  const uint32_t now = millis();
  if (now - lastSample >= SAMPLE_INTERVAL_MS)
  {
    lastSample = now;
    sample();
  }
}

#endif // TEST_*
