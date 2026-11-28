#include "sensors.h"

#include <Arduino.h>
#include <Wire.h>

#include "config.h"

namespace {

bool imuReady = false;
volatile uint32_t rainTips = 0;

void IRAM_ATTR onRainTip() { rainTips = rainTips + 1; }

bool writeReg(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

uint8_t readReg(uint8_t reg) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return 0;
  if (Wire.requestFrom(MPU_ADDR, 1) != 1) return 0;
  return Wire.read();
}

int16_t s16(uint8_t hi, uint8_t lo) {
  return static_cast<int16_t>((static_cast<uint16_t>(hi) << 8) | lo);
}

}  // namespace

bool sensors::begin() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(400000);

  // WHO_AM_I: MPU6050 clones answer 0x68/0x70/0x72/0x98.
  const uint8_t who = readReg(0x75);
  imuReady = who == 0x68 || who == 0x70 || who == 0x72 || who == 0x98;
  if (imuReady) {
    writeReg(0x6B, 0x00);  // wake
    writeReg(0x1A, 0x03);  // DLPF 44 Hz
    writeReg(0x1C, 0x00);  // accel +/-2 g
    writeReg(0x1B, 0x00);  // gyro +/-250 dps
  }

  pinMode(PIN_RAIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_RAIN), onRainTip, FALLING);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  analogReadResolution(12);
  return imuReady;
}

bool sensors::imuPresent() { return imuReady; }

bool sensors::readImu(sentry::Vec3& accel, sentry::Vec3& gyro) {
  if (!imuReady) return false;
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(MPU_ADDR, 14) != 14) return false;

  uint8_t b[14];
  for (uint8_t& v : b) v = Wire.read();

  accel.x = s16(b[0], b[1]) / 16384.0f;
  accel.y = s16(b[2], b[3]) / 16384.0f;
  accel.z = s16(b[4], b[5]) / 16384.0f;
  gyro.x = s16(b[8], b[9]) / 131.0f;
  gyro.y = s16(b[10], b[11]) / 131.0f;
  gyro.z = s16(b[12], b[13]) / 131.0f;
  return true;
}

float sensors::readBatteryV() {
  const uint32_t mv = analogReadMilliVolts(PIN_BATTERY);
  return (mv / 1000.0f) * BATTERY_DIVIDER;
}

int sensors::readSoilRaw() { return analogRead(PIN_SOIL); }

uint32_t sensors::takeRainTips() {
  noInterrupts();
  const uint32_t n = rainTips;
  rainTips = 0;
  interrupts();
  return n;
}
