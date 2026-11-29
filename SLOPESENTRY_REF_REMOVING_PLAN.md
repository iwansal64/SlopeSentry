# SlopeSentry — Remove Reference Device Plan

## Goal

Remove the reference-node build and every reference-role firmware path. Keep one
movement device with MPU6050 calibration, rain/soil telemetry, buzzer/LED, and
the existing uplink.

## Shared wire contract v2

Both SlopeSentry and SlopeGuard must implement this exactly:

```text
schema_version = 2
node_role     = "movement" only; reject "reference"
tilt_pitch_deg / tilt_roll_deg = calibrated tilt relative to the persisted baseline
one node per site; no reference packet
```

Calibration rule: one-time operator calibration of the move device, persisted in
NVS. Keep the existing serial `cal` flow. Do not auto-calibrate on every boot; a
tilted boot would become the new zero. The backend trusts the calibrated
`tilt_*_deg` values directly.

## Steps

1. `platformio.ini`
   - Delete `[env:ref]`.
   - Remove the reference-node comment.
   - Change the contract comment to `schema_version 2`.
   - Keep only `[env:move]`.
   - Keep `SENTRY_NODE_ID="IMU-MOVE-01"`.
   - Remove `-DSENTRY_ROLE`.
   - Optionally delete the ignored `.pio/build/ref/` directory.

2. `include/config.h`
   - Remove the `SENTRY_ROLE` block.
   - Keep the `SENTRY_NODE_ID` default.

3. `src/packet.cpp`
   - Set `kSchemaVersion = 2`.
   - `roleOk()` accepts only `"movement"`.

4. `include/sentry/packet.h`
   - Change the comment to `schema_version 2`.
   - Change the `nodeRole` comment to `"movement" only`.

5. `src/main.cpp`
   - Delete `hasEnv()` and `#include <cstring>` if unused.
   - Always read/report rain and soil: `hasRain = true`, `hasSoil = true`.
   - Set `s.nodeRole = "movement"` directly.
   - Replace `SENTRY_ROLE` in the `info` and boot JSON with `"movement"`.
   - Leave calibration logic unchanged: serial `cal` captures pitch/roll zero in
     NVS (`bp`, `br`, `cv`).
   - Do not add boot auto-calibration.

6. `test/test_packet.cpp`
   - Expect `"schema_version":2`.
   - Add an assertion that `nodeRole = "reference"` produces `bad:node_role`.

## Verification

```sh
g++ -std=c++17 -Iinclude src/packet.cpp test/test_packet.cpp -o /tmp/p && /tmp/p
g++ -std=c++17 -Iinclude test/test_tilt.cpp -o /tmp/t && /tmp/t
grep -rniE 'env:ref|IMU-REF|reference|SENTRY_ROLE' src include test platformio.ini
```

The grep should return nothing. PlatformIO is not installed in this environment;
run `pio run -e move` only if available.

## Out of scope

- Gyro bias calibration. Existing `cal` only captures tilt zero.
- New sensors, queue changes, backend code.
