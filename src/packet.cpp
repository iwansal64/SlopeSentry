#include "sentry/packet.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "config.h"

namespace {

constexpr int kSchemaVersion = 1;

bool idOk(const char* s) {
  if (!s) return false;
  size_t n = 0;
  for (; s[n]; ++n) {
    const char c = s[n];
    if (n == 0) {
      if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return false;
    } else if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) {
      return false;
    }
  }
  return n >= 3 && n <= 32;
}

bool versionOk(const char* s) {
  if (!s) return false;
  size_t n = 0;
  for (; s[n]; ++n) {
    const char c = s[n];
    const bool alnum = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
    if (n == 0) {
      if (!alnum) return false;
    } else if (!(alnum || c == '.' || c == '_' || c == '+' || c == '-')) {
      return false;
    }
  }
  return n >= 1 && n <= 32;
}

bool roleOk(const char* s) {
  return s && (std::string(s) == "movement" || std::string(s) == "reference");
}

bool inRange(float v, float lo, float hi) { return std::isfinite(v) && v >= lo && v <= hi; }

void appendNum(std::string& out, float v) {
  if (!std::isfinite(v)) {
    out += "null";
    return;
  }
  if (v == 0.0f) v = 0.0f;  // collapse -0.000 to 0.000
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%.3f", static_cast<double>(v));
  out += buf;
}

}  // namespace

std::string telemetry::rfc3339(int64_t epoch, int offsetSeconds) {
  int64_t local = epoch + offsetSeconds;
  int64_t days = local / 86400;
  int64_t secs = local % 86400;
  if (secs < 0) {
    secs += 86400;
    --days;
  }
  // Civil-from-days (Howard Hinnant), valid for the whole int64 epoch range.
  int64_t z = days + 719468;
  const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const int64_t doe = z - era * 146097;
  const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int64_t y = yoe + era * 400;
  const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const int64_t mp = (5 * doy + 2) / 153;
  const int64_t d = doy - (153 * mp + 2) / 5 + 1;
  const int64_t m = mp < 10 ? mp + 3 : mp - 9;
  const int64_t year = y + (m <= 2);

  char buf[80];
  std::snprintf(buf, sizeof(buf), "%04lld-%02lld-%02lldT%02lld:%02lld:%02lld%c%02d:%02d",
                static_cast<long long>(year), static_cast<long long>(m),
                static_cast<long long>(d), static_cast<long long>(secs / 3600),
                static_cast<long long>((secs % 3600) / 60), static_cast<long long>(secs % 60),
                offsetSeconds < 0 ? '-' : '+', std::abs(offsetSeconds) / 3600,
                (std::abs(offsetSeconds) % 3600) / 60);
  return buf;
}

std::vector<std::string> telemetry::validate(const Sample& s) {
  std::vector<std::string> errors;
  if (!idOk(s.siteId)) errors.push_back("bad:site_id");
  if (!idOk(s.nodeId)) errors.push_back("bad:node_id");
  if (!roleOk(s.nodeRole)) errors.push_back("bad:node_role");
  if (!versionOk(s.firmware)) errors.push_back("bad:firmware");
  if (!versionOk(s.calibrationVersion)) errors.push_back("bad:calibration_version");

  if (!inRange(s.accel.x, -2, 2)) errors.push_back("range:accel_x_g");
  if (!inRange(s.accel.y, -2, 2)) errors.push_back("range:accel_y_g");
  if (!inRange(s.accel.z, -2, 2)) errors.push_back("range:accel_z_g");
  if (!inRange(s.batteryV, 3.0f, 4.5f)) errors.push_back("range:battery_v");
  if (s.signalDbm < -120 || s.signalDbm > 0) errors.push_back("range:signal_dbm");

  if (!sentry::finiteVec(s.accel) || !sentry::gravityOk(s.accel)) errors.push_back("gravity");
  if (s.hasGyro && !sentry::finiteVec(s.gyro)) errors.push_back("range:gyro");
  if (s.hasRain && !inRange(s.rainMm, 0, 50)) errors.push_back("range:rain_mm_interval");
  if (s.hasSoil && (s.soilRaw < 0 || s.soilRaw > 4095)) errors.push_back("range:soil_moisture_raw");
  if (s.hasSoil && !inRange(s.soilPct, 0, 100)) errors.push_back("range:soil_moisture_pct");
  if (s.epoch <= 0) errors.push_back("bad:ts_device");
  return errors;
}

std::string telemetry::build(const Sample& s) {
  if (!validate(s).empty()) return std::string();

  const sentry::Tilt tilt = sentry::relativeTilt(sentry::tiltFromAccel(s.accel), s.baseline);

  std::string out = "{";
  out += "\"schema_version\":" + std::to_string(kSchemaVersion);
  out += ",\"site_id\":\"" + std::string(s.siteId) + "\"";
  out += ",\"node_id\":\"" + std::string(s.nodeId) + "\"";
  out += ",\"node_role\":\"" + std::string(s.nodeRole) + "\"";
  out += ",\"seq\":" + std::to_string(s.seq);
  out += ",\"ts_device\":\"" + rfc3339(s.epoch, TZ_OFFSET_S) + "\"";
  out += ",\"accel_x_g\":"; appendNum(out, s.accel.x);
  out += ",\"accel_y_g\":"; appendNum(out, s.accel.y);
  out += ",\"accel_z_g\":"; appendNum(out, s.accel.z);
  out += ",\"tilt_pitch_deg\":"; appendNum(out, tilt.pitch);
  out += ",\"tilt_roll_deg\":"; appendNum(out, tilt.roll);
  out += ",\"gyro_x_dps\":"; appendNum(out, s.hasGyro ? s.gyro.x : NAN);
  out += ",\"gyro_y_dps\":"; appendNum(out, s.hasGyro ? s.gyro.y : NAN);
  out += ",\"gyro_z_dps\":"; appendNum(out, s.hasGyro ? s.gyro.z : NAN);
  out += ",\"rain_mm_interval\":"; appendNum(out, s.hasRain ? s.rainMm : NAN);
  out += ",\"soil_moisture_raw\":";
  if (s.hasSoil) out += std::to_string(s.soilRaw); else out += "null";
  out += ",\"soil_moisture_pct\":"; appendNum(out, s.hasSoil ? s.soilPct : NAN);
  out += ",\"probe_depth_cm\":"; appendNum(out, s.hasSoil ? PROBE_DEPTH_CM : NAN);
  out += ",\"temp_c\":null";
  out += ",\"battery_v\":"; appendNum(out, s.batteryV);
  out += ",\"signal_dbm\":" + std::to_string(s.signalDbm);
  out += ",\"sensor_status\":\"" + std::string(s.sensorsOk ? "OK" : "FAULT") + "\"";
  out += ",\"firmware\":\"" + std::string(s.firmware) + "\"";
  out += ",\"calibration_version\":\"" + std::string(s.calibrationVersion) + "\"";
  out += "}";
  return out;
}
