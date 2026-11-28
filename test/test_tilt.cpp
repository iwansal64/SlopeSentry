// Native self-check: g++ -std=c++17 -Iinclude test/test_tilt.cpp -o /tmp/t && /tmp/t
#include <cassert>
#include <cmath>
#include <cstdio>

#include "sentry/tilt.h"

int main() {
  const sentry::Vec3 flat{0.0f, 0.0f, 1.0f};
  assert(std::fabs(sentry::magnitude(flat) - 1.0f) < 1e-5f);
  assert(sentry::gravityOk(flat));
  assert(!sentry::gravityOk({0.0f, 0.0f, 0.0f}));
  assert(!sentry::gravityOk({0.0f, 0.0f, 2.0f}));
  assert(!sentry::finiteVec({NAN, 0.0f, 1.0f}));

  const sentry::Tilt level = sentry::tiltFromAccel(flat);
  assert(std::fabs(level.pitch) < 1e-3f && std::fabs(level.roll) < 1e-3f);

  // 30 deg pitch about Y: g maps to (-sin30, 0, cos30).
  const sentry::Tilt p = sentry::tiltFromAccel({-0.5f, 0.0f, 0.866025f});
  assert(std::fabs(p.pitch - 30.0f) < 0.01f);
  assert(std::fabs(p.roll) < 0.01f);

  // Roll 20 deg: (0, sin20, cos20).
  const sentry::Tilt r = sentry::tiltFromAccel({0.0f, 0.342020f, 0.939693f});
  assert(std::fabs(r.roll - 20.0f) < 0.01f);

  // Inverted orientation must stay inside the +/-90 contract band.
  const sentry::Tilt inv = sentry::tiltFromAccel({0.0f, 0.0f, -1.0f});
  assert(inv.roll >= -90.0f && inv.roll <= 90.0f);

  // Relative tilt: baseline subtraction and rollover at +/-90.
  const sentry::Tilt same = sentry::relativeTilt(level, level);
  assert(same.pitch == 0.0f && same.roll == 0.0f);
  const sentry::Tilt moved = sentry::relativeTilt({5.0f, -2.0f}, {4.0f, -3.0f});
  assert(std::fabs(moved.pitch - 1.0f) < 1e-4f);
  assert(std::fabs(moved.roll - 1.0f) < 1e-4f);
  const sentry::Tilt clamped = sentry::relativeTilt({170.0f, 0.0f}, {0.0f, 0.0f});
  assert(clamped.pitch == 90.0f);
  const sentry::Tilt half = sentry::relativeTilt({180.0f, 0.0f}, {0.0f, 0.0f});
  assert(half.pitch == -90.0f);

  std::puts("tilt ok");
  return 0;
}
