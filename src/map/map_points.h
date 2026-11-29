// SPDX-License-Identifier: MIT
// DualMesh – saved points on the map (shared locations): position + where it was shared
// (channel or DM name). Saved in /sd/dualmesh/maps/points.txt (tab-separated, atomic).
#pragma once
#include <cstdint>

namespace dm {

struct MapPoint {
  double lat = 0, lon = 0;
  char label[24] = "";  // channel/DM where the location was shared (waypoint: its name)
  uint8_t kind = 0;     // 0 shared/saved location, 1 Meshtastic waypoint
  uint32_t wp_id = 0;   // waypointets id (kind 1)
};

class MapPoints {
 public:
  static constexpr int kMax = 64;
  void load(bool sd_mounted);
  int count() const { return n_; }
  const MapPoint& at(int i) const { return pts_[i]; }
  // Adds (same place + same label = nothing new); the oldest is dropped when the list is full.
  void add(double lat, double lon, const char* label);
  // Meshtastic waypoint: the same id is updated; removeWaypoint when expired/deleted.
  void upsertWaypoint(uint32_t id, double lat, double lon, const char* name);
  void removeWaypoint(uint32_t id);
  void remove(int i);
  void clear();  // all points gone (the file is emptied)

 private:
  void save();
  MapPoint pts_[kMax];
  int n_ = 0;
  bool sd_ = false;
};

}  // namespace dm
