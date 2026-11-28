#pragma once
#include <cmath>

namespace sentry {

struct Vec3 {
  float x, y, z;
};

struct Tilt {
  float pitch, roll;
};

constexpr float DEG = 57.2957795f;

inline float magnitude(const Vec3& v) {
  return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
}

// Static tilt from gravity. Roll is folded into [-90, 90] so the wire contract
// never sees the atan2 180-degree ambiguity.
inline Tilt tiltFromAccel(const Vec3& a) {
  Tilt t;
  t.pitch = std::atan2(-a.x, std::sqrt(a.y * a.y + a.z * a.z)) * DEG;
  t.roll = std::atan2(a.y, a.z) * DEG;
  if (t.roll > 90.0f) t.roll -= 180.0f;
  if (t.roll < -90.0f) t.roll += 180.0f;
  return t;
}

// Contract tilt is relative to the calibrated baseline, clamped into the
// server's +/-90 band (a larger difference is a mounting fault, not 270 deg).
inline Tilt relativeTilt(const Tilt& current, const Tilt& baseline) {
  auto delta = [](float c, float b) {
    float d = std::fmod(c - b + 540.0f, 360.0f) - 180.0f;
    return std::fmax(-90.0f, std::fmin(90.0f, d));
  };
  return {delta(current.pitch, baseline.pitch), delta(current.roll, baseline.roll)};
}

// SlopeGuard contract: gravity magnitude outside 0.3..1.7 g is a sensor fault.
inline bool gravityOk(const Vec3& a) {
  const float m = magnitude(a);
  return m >= 0.3f && m <= 1.7f;
}

inline bool finiteVec(const Vec3& v) {
  return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

}  // namespace sentry
