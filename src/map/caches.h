// SPDX-License-Identifier: MIT
// DualMesh – geocaches (wish 22 Nov 2026). Source 1: GPX files the user puts in
// /sd/dualmesh/caches/*.gpx (e.g. a Pocket Query from geocaching.com or a download from
// opencaching.de; both use the Groundspeak extension). Source 2: Opencaching over WiFi (net/okapi.*).
// Caches are kept in PSRAM; finds are saved in /sd/dualmesh/caches/found.txt
// ("code<TAB>unixtime<TAB>status<TAB>note", status F = found, N = not found).
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {

struct Geocache {
  enum Type : uint8_t { Traditional, Multi, Mystery, Letterbox, Wherigo, Event, Earth, Virtual, Webcam, Other };
  char code[12];   // e.g. GC12345 / OC1234
  char name[48];
  double lat, lon;
  float mx, my;      // Mercator 0..1 (the map does not compute log/tan per cache on every draw)
  uint8_t type;
  uint8_t size;      // 0 unknown, 1 micro, 2 small, 3 regular, 4 large, 5 other, 6 virtual
  uint8_t diff2;     // difficulty x 2 (1..10)
  uint8_t terr2;     // terrain x 2
  uint8_t found;     // 0 no, 1 found, 2 not found (DNF), 3 removed (hidden in list and on map)
  uint32_t hint;     // offset in the hint pool (0 = none)
};

class Caches {
 public:
  static constexpr int kMax = 3000;
  void load(bool sd_mounted);  // reads all GPX files + found.txt
  int count() const { return n_; }
  const Geocache& at(int i) const { return c_[i]; }
  const char* hint(const Geocache& g) const { return g.hint && pool_ ? pool_ + g.hint : ""; }
  int find(const char* code) const;
  // Found (1) / not found (2) / removed (3) / reset (0); saved on SD.
  void mark(int i, uint8_t status);
  // Field notes (geocache_visits.txt, UTF-16LE: "CODE,2026-11-22T20:15Z,Found it,\"\"") from
  // found.txt; can be uploaded on geocaching.com and Opencaching. Number of lines or -1.
  int exportFieldNotes() const;
  static const char* typeName(uint8_t t);
  static const char* sizeName(uint8_t s);
  static uint16_t typeColor(uint8_t t);  // RGB565
  // Nearest caches (index) sorted by distance from (lat, lon).
  // filter: 0 all (not removed), 1 not found, 2 only removed.
  int nearest(double lat, double lon, int filter, int* out, int max) const;
  // Selected navigation target (-1 = none).
  int target() const { return target_; }
  void setTarget(int i) {
    target_ = i;
    ++version_;
  }
  uint32_t version() const { return version_; }

 private:
  void parseFile(const char* path);
  void loadFound();
  uint32_t addHint(const char* s, size_t n);
  Geocache* c_ = nullptr;
  int n_ = 0;
  char* pool_ = nullptr;
  uint32_t pool_n_ = 0;
  bool sd_ = false;
  int target_ = -1;
  uint32_t version_ = 0;
};

// Distance (m) and bearing (degrees, 0 = north) between two points.
double geoDistance(double la0, double lo0, double la1, double lo1);
double geoBearing(double la0, double lo0, double la1, double lo1);
const char* compass(double deg);  // "N", "NE", ...

}  // namespace dm
