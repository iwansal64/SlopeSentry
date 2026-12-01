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

// 240x240 IPS over SPI. 7-pin modules have no CS (tied low on the PCB), so
// pass -1: Adafruit_SPITFT skips every CS toggle when _cs < 0.
// SCL module pin = SPI clock (SCK), SDA module pin = MOSI. Neither is I2C.
#define PIN_TFT_CS -1
#define PIN_TFT_SCLK 18
#define PIN_TFT_MOSI 23
#define PIN_TFT_DC 16
#define PIN_TFT_RST 17
#define PIN_TFT_BL 4

// Panel controller. Round 240x240 = GC9A01; square 1.3" 240x240 IPS = ST7789.
// Wrong choice = backlight on, black pixels, no error. Try the other if blank.
// GMT130-V1.0 is a 1.3" 240x240 ST7789 with CS tied low.
#define DISPLAY_ST7789
// #define DISPLAY_GC9A01

// GMT130 needs SPI mode 3 (mode 0/2: init is accepted, panel stays black).
#define DISPLAY_SPI_MODE SPI_MODE3
// GMT130 IPS is inverted by default; flip to false if colours look negative.
#define DISPLAY_INVERT true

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
// #define TEST_IMU // stream accel (g) + gyro (dps) + gravity check
// #define TEST_RAIN     // stream rain-gauge tips + mm since last print
// #define TEST_SOIL     // stream soil ADC raw + calibrated moisture %
// #define TEST_BATTERY  // stream battery voltage (divider applied)
// #define TEST_DISPLAY_RAW  // one-shot: sweep driver x wiring, print each attempt
#define TEST_DISPLAY // cycle demo status screens on the panel
