// Native self-check: g++ -std=c++17 -Iinclude test/test_display.cpp -o /tmp/d && /tmp/d
#include <cassert>
#include <cstdio>
#include <cstring>

#include "display.h"

int main() {
  assert(std::strcmp(display::health(true, false), "OK") == 0);
  assert(std::strcmp(display::health(true, true), "TILT") == 0);
  assert(std::strcmp(display::health(false, false), "FAULT") == 0);
  assert(std::strcmp(display::health(false, true), "FAULT") == 0);

  char buf[16];
  display::formatUptime(0, buf, sizeof(buf));
  assert(std::strcmp(buf, "0s") == 0);
  display::formatUptime(42, buf, sizeof(buf));
  assert(std::strcmp(buf, "42s") == 0);
  display::formatUptime(303, buf, sizeof(buf));
  assert(std::strcmp(buf, "5m03s") == 0);
  display::formatUptime(3725, buf, sizeof(buf));
  assert(std::strcmp(buf, "1h02m") == 0);
  display::formatUptime(2 * 86400 + 4 * 3600 + 59, buf, sizeof(buf));
  assert(std::strcmp(buf, "2d04h") == 0);

  std::puts("display ok");
  return 0;
}
