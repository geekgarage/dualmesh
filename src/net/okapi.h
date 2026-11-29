// SPDX-License-Identifier: MIT
// DualMesh – geocaches from Opencaching over WiFi (OKAPI, the open API on opencaching.de and others).
// Requires the user's own free API key (consumer key, Level 1). The download runs in its own
// task (TLS takes a few seconds) and saves the result as GPX in
// /sd/dualmesh/caches/opencaching.gpx, so the ordinary GPX reader is used, and the caches also
// work offline afterwards.
#pragma once
#include <cstddef>

namespace dm {
namespace okapi {

enum class State { Idle, Busy, Done, Failed };

// Start a download around (lat, lon). false = missing key/WiFi or already running.
bool start(const char* site, const char* key, double lat, double lon, int radius_km);
// Done/Failed is reported once (msg = short message to the user); then Idle.
State poll(char* msg, size_t n);
// A fetch is running.
bool busy();

}  // namespace okapi
}  // namespace dm
