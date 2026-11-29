#pragma once

#define SENTRY_SITE_ID "SLOPE-001"

#ifndef SENTRY_NODE_ID
#define SENTRY_NODE_ID "IMU-MOVE-01"
#endif

#define SAMPLE_INTERVAL_MS 10000
#define HTTP_TIMEOUT_MS 5000

// ESP32 DevKit v1. Battery and soil use ADC1 (GPIO32-39) so Wi-Fi keeps them.
#define PIN_I2C_SDA 21
#define PIN_I2C_SCL 22
#define PIN_SOIL 34
#define PIN_BATTERY 35
#define PIN_RAIN 27
#define PIN_BUZZER 26
#define PIN_LED 2

#define MPU_ADDR 0x68
#define BATTERY_DIVIDER 2.0f
#define RAIN_MM_PER_TIP 0.2794f

// Calibration endpoints for the capacitive probe: raw ADC at air-dry and in water.
#define SOIL_RAW_DRY 3200
#define SOIL_RAW_WET 1200
#define PROBE_DEPTH_CM 20.0f

// Fixed UTC+7 so the device emits RFC 3339 without a zone database.
#define TZ_OFFSET_S 25200

// Full URL. https uses the pinned CA in backend_ca.h; plain http is accepted
// only for a LAN bench (no TLS, token in the clear).
#define BACKEND_URL "https://api.slopeguard.my.id/telemetry"

// Bench self-test. Define exactly one: the firmware boots into a serial-only
// test loop for that sensor (no Wi-Fi, no telemetry). Leave all commented for
// normal operation.
// #define TEST_IMU      // stream accel (g) + gyro (dps) + gravity check
// #define TEST_RAIN     // stream rain-gauge tips + mm since last print
// #define TEST_SOIL     // stream soil ADC raw + calibrated moisture %
// #define TEST_BATTERY  // stream battery voltage (divider applied)
