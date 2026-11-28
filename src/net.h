#pragma once
#include <cstdint>
#include <string>

// Wi-Fi, NTP, and the single uplink transport: HTTP/1.1 POST /telemetry with a
// per-node bearer token. Matches SlopeGuard docs/system_contract.md.
namespace net {

void begin();
void maintain();

bool online();
int64_t epoch();   // UTC seconds, 0 until SNTP answers
int32_t rssi();    // -120 when offline

// Queue one packet. Drops the oldest when full: a bounded queue must pick.
void enqueue(const std::string& body);

// Send queued packets oldest-first. 202/409 count as delivered (409 = the
// server already stored that seq). Contract violations are dropped, transport
// errors stop the flush and keep the queue.
void flush();

size_t pending();

}  // namespace net
