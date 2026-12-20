// SPDX-License-Identifier: MIT
// DualMesh - "Family": follow-me position sharing and parent mode (geofence alarms) over a private
// channel on both networks. Hardware-independent (no Arduino/ESP-IDF), tested in host/tests/test_family.cpp.
//
// A device is identified by its Meshtastic node number (every DualMesh device has one, also with
// Meshtastic turned off), so its positions from both networks are merged:
//   Meshtastic: a standard Position (port 3) on the family channel; the sender's node number is the id.
//   MeshCore:   a group datagram (GRP_DATA, data type kMcDataType = MeshCore's developer namespace) on the
//               family channel, payload encoded by encodeMc() and starting with the magic "DMF1".
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {
namespace family {

enum class Mode : uint8_t { Off, Follow, Child, Parent };
enum class Role : uint8_t { Follow = 1, Child = 2, Parent = 3 };

constexpr uint16_t kMcDataType = 0xFFFF;  // MeshCore DATA_TYPE_DEV
constexpr int kMaxChildren = 8;
constexpr size_t kMcPayloadMax = 48;

// One position report (both networks).
struct Report {
  uint32_t node = 0;      // the sender's Meshtastic node number (the id)
  Role role = Role::Follow;
  int32_t lat_e7 = 0, lon_e7 = 0;
  uint16_t acc_m = 0;     // estimated accuracy in metres (0 = unknown)
  uint8_t batt = 0;       // 0-100 %, 101 = external power, 0xFF = unknown
  uint16_t seq = 0;       // increases with every report (duplicates from the other network are dropped)
  uint32_t ts = 0;        // unix time (0 = unknown)
  char name[13] = "";     // short display name
};

// The MeshCore payload: "DMF1", role, lat, lon, acc, batt, node, seq, ts, name (up to 12 bytes, no NUL).
size_t encodeMc(const Report& r, uint8_t* out, size_t cap);
bool decodeMc(const uint8_t* in, size_t n, Report& r);

double distanceM(int32_t lat1_e7, int32_t lon1_e7, int32_t lat2_e7, int32_t lon2_e7);
double bearingDeg(int32_t lat1_e7, int32_t lon1_e7, int32_t lat2_e7, int32_t lon2_e7);  // 0 = north
const char* compass8(double deg);  // "N", "NE", ...

// The parent's watch over its children: distance alarms with hysteresis and "not heard" alarms.
class Watch {
 public:
  enum class State : uint8_t { Ok, Away, Lost };
  struct Child {
    uint32_t node = 0;
    char name[13] = "";
    bool heard = false;
    int32_t lat_e7 = 0, lon_e7 = 0;
    uint16_t acc_m = 0;
    uint8_t batt = 0xFF;
    uint32_t heard_ms = 0;     // when the last report arrived
    uint16_t seq = 0;
    uint8_t away_count = 0;    // consecutive reports beyond the radius
    State state = State::Ok;
    uint32_t alarm_ms = 0;     // when the current alarm last sounded (0 = none)
    bool acked = false;
    double dist_m = -1;        // the last computed distance (-1 = unknown)
  };
  struct Config {
    uint32_t radius_m = 100;
    uint32_t lost_ms = 3 * 60 * 1000;
    uint32_t repeat_ms = 2 * 60 * 1000;  // an acknowledged alarm sounds again after this if it persists
  };

  void setConfig(const Config& c) { cfg_ = c; }
  // The children (node numbers); keeps what is known about children that stay on the list.
  void setChildren(const uint32_t* nodes, int n, uint32_t now_ms);
  int count() const { return n_; }
  const Child& at(int i) const { return c_[i]; }
  bool isChild(uint32_t node) const { return find(node) >= 0; }
  // A report from a child (from either network). Returns false if it is not a child or a duplicate (the same
  // seq, or any report within 5 s of the last one: the copy from the other network).
  bool report(const Report& r, uint32_t now_ms);
  // The parent's own position (call with ok = false when there is no fix).
  void setOwn(bool ok, int32_t lat_e7, int32_t lon_e7, uint16_t acc_m) {
    own_ok_ = ok, own_lat_ = lat_e7, own_lon_ = lon_e7, own_acc_ = acc_m;
  }
  bool ownOk() const { return own_ok_; }
  // Re-evaluates every child; returns the index of a child whose alarm should sound now, else -1.
  int tick(uint32_t now_ms);
  void ack(int i) {
    if (i >= 0 && i < n_) c_[i].acked = true;
  }
  void ackAll() {
    for (int i = 0; i < n_; ++i) c_[i].acked = true;
  }
  bool anyAlarm() const;

 private:
  int find(uint32_t node) const;
  Config cfg_;
  Child c_[kMaxChildren];
  int n_ = 0;
  bool own_ok_ = false;
  int32_t own_lat_ = 0, own_lon_ = 0;
  uint16_t own_acc_ = 0;
};

// Parses "!1a2b3c4d,!5e6f7a8b" (or without '!') into node numbers; returns the count.
int parseNodes(const char* csv, uint32_t* out, int max);

}  // namespace family
}  // namespace dm
