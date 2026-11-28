#include "net.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <time.h>

#include <cstdio>

#include "backend_ca.h"
#include "config.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "include/secrets.h missing: copy secrets.example.h; uplink stays offline"
#define SENTRY_WIFI_SSID ""
#define SENTRY_WIFI_PASS ""
#define SENTRY_TOKEN ""
#endif

namespace {

constexpr size_t QUEUE_CAP = 48;
constexpr uint32_t RETRY_MS = 5000;
constexpr uint32_t WIFI_RETRY_MS = 10000;

std::string queue[QUEUE_CAP];
size_t head = 0;
size_t count = 0;
uint32_t lastAttempt = 0;
uint32_t lastWifiTry = 0;

// ponytail: RAM-only queue. Move to NVS/file when packets must survive a
// power cut; server-side duplicate rejection makes retries safe either way.
void push(const std::string& body) {
  if (count == QUEUE_CAP) {
    head = (head + 1) % QUEUE_CAP;
    --count;
  }
  queue[(head + count) % QUEUE_CAP] = body;
  ++count;
}

}  // namespace

void net::begin() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(SENTRY_WIFI_SSID, SENTRY_WIFI_PASS);
  configTime(0, 0, "pool.ntp.org", "time.google.com");
}

void net::maintain() {
  if (WiFi.status() == WL_CONNECTED) return;
  const uint32_t now = millis();
  if (now - lastWifiTry < WIFI_RETRY_MS) return;
  lastWifiTry = now;
  WiFi.reconnect();
}

bool net::online() { return WiFi.status() == WL_CONNECTED; }

int64_t net::epoch() {
  const time_t t = time(nullptr);
  return t > 1700000000 ? static_cast<int64_t>(t) : 0;
}

int32_t net::rssi() { return online() ? WiFi.RSSI() : -120; }

void net::enqueue(const std::string& body) { push(body); }

size_t net::pending() { return count; }

void net::flush() {
  if (count == 0 || !online() || epoch() == 0) return;
  const uint32_t now = millis();
  if (now - lastAttempt < RETRY_MS) return;
  lastAttempt = now;

  while (count > 0) {
    const std::string& body = queue[head];
    HTTPClient http;
    const String url = BACKEND_URL;
    const bool tls = url.startsWith("https://");
    if (!(tls ? http.begin(url, BACKEND_CA_CERT) : http.begin(url))) return;
    http.setTimeout(HTTP_TIMEOUT_MS);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Authorization", String("Bearer ") + SENTRY_TOKEN);
    const int status = http.POST(reinterpret_cast<uint8_t*>(const_cast<char*>(body.data())), body.size());
    if (status < 0 || status >= 500) {
      http.end();
      return;  // transport/server down: keep the queue
    }
    if (status == 401) {
      Serial.println("{\"uplink\":\"unauthorized\"}");
    } else if (status != 202 && status != 409 && status != 200) {
      Serial.printf("{\"uplink\":%d,\"body\":\"", status);
      Serial.print(http.getString());
      Serial.println("\"}");
    }
    http.end();
    head = (head + 1) % QUEUE_CAP;
    --count;
  }
}
