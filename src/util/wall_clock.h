// SPDX-License-Identifier: MIT
// DualMesh – shared clock (real time). The T-Deck has no battery-backed RTC, so the time
// is set from the best source available:
//   GPS (bedst) > NTP over WiFi > Mesh (3 enige MeshCore-afsendere).
// A worse source never overwrites a better one. When the time is set, both the ESP32's
// system clock (time(), localtime with the TZ from settings.ini) and MeshCore's RTC
// (used in our own packets) are updated.
#pragma once
#include <cstdint>

namespace mesh {
class RTCClock;
}

namespace dm {
namespace wallclock {

enum Source : uint8_t { None, Mesh, App, Ntp, Gps };  // App = the phone's time via the MeshCore app

void setRtc(mesh::RTCClock* rtc);
// Set the time. Returns false if a better source has already set it
// (the same source may update it). Times before 1 Jan 2025 are rejected.
bool set(uint32_t unix, Source src);
bool valid();
uint32_t now();          // unix time, 0 if unknown
Source source();
const char* sourceName(Source s);
uint32_t setAtMs();      // millis() when the time was last set
// "HH:MM" in local time (or "--:--").
void formatHm(uint32_t unix, char* out, int n);

}  // namespace wallclock
}  // namespace dm
