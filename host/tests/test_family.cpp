// SPDX-License-Identifier: MIT
// Host test of lib/dualmesh/src/family.*: the MeshCore payload, distances and the parent's alarms.
#include <cmath>
#include <cstdio>
#include <cstring>

#include "family.h"

using namespace dm::family;

static int fails = 0;
#define CHECK(c)                                              \
  do {                                                        \
    if (!(c)) {                                               \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
      ++fails;                                                \
    }                                                         \
  } while (0)

// A point d metres north of (lat, lon).
static int32_t north(int32_t lat_e7, double d) { return lat_e7 + int32_t(d / 111195.0 * 1e7); }

int main() {
  // Payload round trip, rejection of foreign and broken data.
  Report r;
  r.node = 0x1a2b3c4d;
  r.role = Role::Child;
  r.lat_e7 = 556761000;
  r.lon_e7 = 125683000;
  r.acc_m = 7;
  r.batt = 88;
  r.seq = 42;
  r.ts = 1797000000;
  std::snprintf(r.name, sizeof(r.name), "%.12s", "Anna-test-long-name");  // the field keeps 12
  uint8_t buf[kMcPayloadMax];
  const size_t n = encodeMc(r, buf, sizeof(buf));
  CHECK(n == 26 + 12);
  Report d;
  CHECK(decodeMc(buf, n, d));
  CHECK(d.node == r.node && d.role == Role::Child && d.lat_e7 == r.lat_e7 && d.lon_e7 == r.lon_e7);
  CHECK(d.acc_m == 7 && d.batt == 88 && d.seq == 42 && d.ts == r.ts && !std::strcmp(d.name, "Anna-test-lo"));
  CHECK(!decodeMc(buf, 20, d));                       // too short
  buf[0] = 'X';
  CHECK(!decodeMc(buf, n, d));                        // no magic
  buf[0] = 'D';
  buf[4] = 9;
  CHECK(!decodeMc(buf, n, d));                        // unknown role
  CHECK(encodeMc(r, buf, 10) == 0);                   // no room

  // Distances and bearings.
  const int32_t la = 556761000, lo = 125683000;
  CHECK(std::fabs(distanceM(la, lo, north(la, 100), lo) - 100) < 1);
  CHECK(std::fabs(bearingDeg(la, lo, north(la, 100), lo)) < 1);
  CHECK(!std::strcmp(compass8(90), "E") && !std::strcmp(compass8(350), "N") && !std::strcmp(compass8(225), "SW"));

  // Node lists.
  uint32_t nodes[kMaxChildren];
  CHECK(parseNodes("!1a2b3c4d, 5e6f7a8b ,!zz", nodes, kMaxChildren) == 2 && nodes[1] == 0x5e6f7a8b);

  // The watch: radius 100 m, lost after 3 min.
  Watch w;
  Watch::Config c;
  c.radius_m = 100;
  w.setConfig(c);
  w.setChildren(nodes, 2, 0);
  w.setOwn(true, la, lo, 5);
  Report k;
  k.node = 0x1a2b3c4d;
  k.lat_e7 = north(la, 50);
  k.lon_e7 = lo;
  k.acc_m = 5;
  k.seq = 1;
  CHECK(w.report(k, 1000));
  CHECK(!w.report(k, 1500));                        // the same seq from the other network
  k.node = 0x5e6f7a8b;
  CHECK(w.report(k, 1000));
  k.node = 0x99;
  CHECK(!w.report(k, 1000));                        // not a child
  CHECK(w.tick(2000) == -1);                        // both 50 m away: ok

  // One report beyond the radius is not enough (GPS jitter); two are.
  k.node = 0x1a2b3c4d;
  k.lat_e7 = north(la, 130);
  k.seq = 2;
  w.report(k, 30000);
  CHECK(w.tick(30000) == -1);
  k.seq = 3;
  w.report(k, 60000);
  CHECK(w.tick(60000) == 0);                        // alarm for child 0
  CHECK(w.at(0).state == Watch::State::Away && w.anyAlarm());
  CHECK(w.tick(61000) == -1);                       // sounds once until acknowledged
  w.ack(0);
  CHECK(!w.anyAlarm());
  CHECK(w.tick(100000) == -1);                      // acknowledged: quiet for 2 min ...
  k.seq = 4;
  w.report(k, 179000);
  k.node = 0x5e6f7a8b;
  k.lat_e7 = north(la, 50);
  k.seq = 5;
  w.report(k, 179000);                              // the second child is still heard
  k.node = 0x1a2b3c4d;
  k.lat_e7 = north(la, 130);
  CHECK(w.tick(181000) == 0);                       // ... then again while it lasts

  // Within 105 m (between 90 % and 100 % of the radius) it stays away; under 90 m it clears.
  k.lat_e7 = north(la, 95);
  k.seq = 6;
  w.report(k, 182000);
  w.tick(182000);
  CHECK(w.at(0).state == Watch::State::Away);
  k.lat_e7 = north(la, 60);
  k.seq = 7;
  w.report(k, 212000);
  w.tick(212000);
  CHECK(w.at(0).state == Watch::State::Ok && !w.anyAlarm());

  // Not heard for more than 3 min: "lost".
  CHECK(w.tick(212000 + 3 * 60000 + 1) >= 0);
  CHECK(w.at(1).state == Watch::State::Lost || w.at(0).state == Watch::State::Lost);

  // Changing the list keeps what is known about children that stay.
  const uint32_t one[] = {0x1a2b3c4d};
  w.setChildren(one, 1, 500000);
  CHECK(w.count() == 1 && w.at(0).heard && w.at(0).seq == 7);

  if (fails) {
    std::printf("test_family: %d FAILED\n", fails);
    return 1;
  }
  std::printf("test_family: OK\n");
  return 0;
}
