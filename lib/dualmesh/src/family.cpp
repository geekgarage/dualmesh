// SPDX-License-Identifier: MIT
#include "family.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace dm {
namespace family {

namespace {
void put16(uint8_t* p, uint16_t v) { p[0] = uint8_t(v), p[1] = uint8_t(v >> 8); }
void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = uint8_t(v >> (8 * i));
}
uint16_t get16(const uint8_t* p) { return uint16_t(p[0] | (p[1] << 8)); }
uint32_t get32(const uint8_t* p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
constexpr size_t kFixed = 4 + 1 + 4 + 4 + 2 + 1 + 4 + 2 + 4;  // 26 bytes before the name
constexpr double kPi = 3.14159265358979323846;
double rad(int32_t e7) { return e7 / 1e7 * kPi / 180.0; }
}  // namespace

size_t encodeMc(const Report& r, uint8_t* out, size_t cap) {
  size_t nl = std::strlen(r.name);
  if (nl > 12) nl = 12;
  if (cap < kFixed + nl) return 0;
  std::memcpy(out, "DMF1", 4);
  out[4] = uint8_t(r.role);
  put32(out + 5, uint32_t(r.lat_e7));
  put32(out + 9, uint32_t(r.lon_e7));
  put16(out + 13, r.acc_m);
  out[15] = r.batt;
  put32(out + 16, r.node);
  put16(out + 20, r.seq);
  put32(out + 22, r.ts);
  std::memcpy(out + kFixed, r.name, nl);
  return kFixed + nl;
}

bool decodeMc(const uint8_t* in, size_t n, Report& r) {
  if (n < kFixed || std::memcmp(in, "DMF1", 4) != 0) return false;
  const uint8_t role = in[4];
  if (role < 1 || role > 3) return false;
  r = Report{};
  r.role = Role(role);
  r.lat_e7 = int32_t(get32(in + 5));
  r.lon_e7 = int32_t(get32(in + 9));
  r.acc_m = get16(in + 13);
  r.batt = in[15];
  r.node = get32(in + 16);
  r.seq = get16(in + 20);
  r.ts = get32(in + 22);
  size_t nl = n - kFixed;
  if (nl > 12) nl = 12;
  std::memcpy(r.name, in + kFixed, nl);
  r.name[nl] = 0;
  for (size_t i = 0; i < nl; ++i)  // control characters never reach the screen
    if (uint8_t(r.name[i]) < 0x20) r.name[i] = '?';
  if (r.lat_e7 < -900000000 || r.lat_e7 > 900000000 || r.lon_e7 < -1800000000 || r.lon_e7 > 1800000000)
    return false;
  return r.node != 0;
}

double distanceM(int32_t lat1, int32_t lon1, int32_t lat2, int32_t lon2) {
  const double p1 = rad(lat1), p2 = rad(lat2), dp = p2 - p1, dl = rad(lon2) - rad(lon1);
  const double a = std::sin(dp / 2) * std::sin(dp / 2) + std::cos(p1) * std::cos(p2) * std::sin(dl / 2) * std::sin(dl / 2);
  return 2 * 6371000.0 * std::atan2(std::sqrt(a), std::sqrt(1 - a));
}

double bearingDeg(int32_t lat1, int32_t lon1, int32_t lat2, int32_t lon2) {
  const double p1 = rad(lat1), p2 = rad(lat2), dl = rad(lon2) - rad(lon1);
  const double y = std::sin(dl) * std::cos(p2);
  const double x = std::cos(p1) * std::sin(p2) - std::sin(p1) * std::cos(p2) * std::cos(dl);
  double b = std::atan2(y, x) * 180.0 / kPi;
  if (b < 0) b += 360.0;
  return b;
}

const char* compass8(double deg) {
  static const char* const k[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return k[int((deg + 22.5) / 45.0) % 8];
}

int Watch::find(uint32_t node) const {
  for (int i = 0; i < n_; ++i)
    if (c_[i].node == node) return i;
  return -1;
}

void Watch::setChildren(const uint32_t* nodes, int n, uint32_t now_ms) {
  Child next[kMaxChildren];
  int k = 0;
  for (int i = 0; i < n && k < kMaxChildren; ++i) {
    if (!nodes[i]) continue;
    bool dup = false;
    for (int j = 0; j < k; ++j) dup |= next[j].node == nodes[i];
    if (dup) continue;
    const int old = find(nodes[i]);
    if (old >= 0) {
      next[k] = c_[old];
    } else {
      next[k] = Child{};
      next[k].node = nodes[i];
      next[k].heard_ms = now_ms;  // "not heard" counts from when the child was added
    }
    ++k;
  }
  for (int i = 0; i < k; ++i) c_[i] = next[i];
  n_ = k;
}

bool Watch::report(const Report& r, uint32_t now_ms) {
  const int i = find(r.node);
  if (i < 0) return false;
  Child& c = c_[i];
  // The same report arrives on both networks within seconds (reports are >= 15 s apart): keep the first, so
  // one report never counts twice towards "two in a row".
  if (c.heard && now_ms - c.heard_ms < 5000) return false;
  if (c.heard && r.seq && r.seq == c.seq && now_ms - c.heard_ms < 60000) return false;
  c.heard = true;
  c.lat_e7 = r.lat_e7;
  c.lon_e7 = r.lon_e7;
  c.acc_m = r.acc_m;
  if (r.batt != 0xFF) c.batt = r.batt;
  c.heard_ms = now_ms;
  if (r.seq) c.seq = r.seq;
  if (r.name[0]) std::snprintf(c.name, sizeof(c.name), "%s", r.name);
  // A new position decides the distance state; two in a row beyond the radius are needed (GPS jitter).
  if (own_ok_) {
    c.dist_m = distanceM(own_lat_, own_lon_, c.lat_e7, c.lon_e7);
    const double slack = double(c.acc_m) + double(own_acc_);
    if (c.dist_m - slack > double(cfg_.radius_m)) {
      if (c.away_count < 255) ++c.away_count;
    } else if (c.dist_m < cfg_.radius_m * 0.9) {
      c.away_count = 0;
    }
  }
  return true;
}

int Watch::tick(uint32_t now_ms) {
  int sound = -1;
  for (int i = 0; i < n_; ++i) {
    Child& c = c_[i];
    State st;
    if (now_ms - c.heard_ms > cfg_.lost_ms) st = State::Lost;
    else if (c.away_count >= 2) st = State::Away;
    else if (c.state == State::Away && c.away_count == 1) st = State::Away;  // hysteresis: stays away
    else st = State::Ok;
    if (st != c.state) {  // a new alarm sounds at once; back to Ok clears it
      c.state = st;
      c.acked = false;
      c.alarm_ms = 0;
    }
    if (st == State::Ok) continue;
    // A new alarm sounds at once; an acknowledged one sounds again after repeat_ms while it lasts.
    const bool due = !c.alarm_ms || (c.acked && now_ms - c.alarm_ms >= cfg_.repeat_ms);
    if (due && sound < 0) {
      c.alarm_ms = now_ms ? now_ms : 1;
      c.acked = false;
      sound = i;
    }
  }
  return sound;
}

bool Watch::anyAlarm() const {
  for (int i = 0; i < n_; ++i)
    if (c_[i].state != State::Ok && !c_[i].acked) return true;
  return false;
}

int parseNodes(const char* csv, uint32_t* out, int max) {
  int n = 0;
  const char* p = csv ? csv : "";
  while (*p && n < max) {
    while (*p == ' ' || *p == ',' || *p == ';') ++p;
    if (*p == '!') ++p;
    char* end = nullptr;
    const unsigned long v = std::strtoul(p, &end, 16);
    if (end == p) {
      while (*p && *p != ',') ++p;
      continue;
    }
    if (v) out[n++] = uint32_t(v);
    p = end;
  }
  return n;
}

}  // namespace family
}  // namespace dm
