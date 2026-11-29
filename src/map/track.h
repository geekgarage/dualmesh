// SPDX-License-Identifier: MIT
// DualMesh – tracks (wish 22 Nov 2026): records where you have been and draws the route on the map.
// The recording is written continuously to /sd/dualmesh/tracks/<name>.csv ("latitude,longitude,unixtime,altitude"
// per line, in chunks every 30 s so the SD bus is not blocked), and when the track is stopped,
// <name>.gpx is made too (opens in other map apps). A recording continues after a restart. A saved
// track can be shown on the map (one at a time) and deleted.
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {

// A point in Mercator coordinates 0..1 (world pixel = mx * 256 * 2^zoom), so the map does not have to
// compute log/tan for every point on every draw.
struct TrackPt {
  float mx, my;
};

class Track {
 public:
  static constexpr int kMax = 20000;  // in PSRAM (160 KB); thinned out when full (the file has all)
  void clear() { n_ = 0; }
  void add(double lat, double lon);
  int count() const { return n_; }
  const TrackPt* points() const { return pts_; }
  bool bounds(double& lat0, double& lon0, double& lat1, double& lon1) const;

 private:
  TrackPt* pts_ = nullptr;
  int n_ = 0;
};

class TrackLog {
 public:
  using PersistFn = void (*)(const char* file);  // saves the name of the active recording ("" = none)
  void begin(bool sd_mounted, const char* resume, PersistFn persist);
  void setFilter(int interval_s, int min_m) {
    interval_s_ = interval_s < 1 ? 1 : interval_s;
    min_m_ = min_m < 1 ? 1 : min_m;
  }

  bool recording() const { return rec_; }
  bool start();  // new recording (name from the clock)
  void stop();   // save (csv + gpx)
  const char* name() const { return name_; }
  const Track& live() const { return live_; }
  // Called often from loop: fix = current GPS position.
  void tick(bool fix, double lat, double lon, int32_t alt_m, uint32_t unix_time, uint32_t now_ms);

  // Saved tracks: list (newest first), show one, delete.
  int list(char names[][28], int max) const;
  bool show(const char* name);
  void hide() { shown_.clear(), shown_name_[0] = 0; }
  const Track& shown() const { return shown_; }
  const char* shownName() const { return shown_name_; }
  bool remove(const char* name);
  uint32_t version() const { return version_; }  // changes when a track must be drawn again

 private:
  void flush();
  void writeGpx();
  bool sd_ = false, rec_ = false;
  PersistFn persist_ = nullptr;
  char name_[28] = "";
  Track live_, shown_;
  char shown_name_[28] = "";
  char* pend_ = nullptr;  // lines waiting to be written
  size_t pend_n_ = 0;
  uint32_t last_flush_ms_ = 0, last_pt_ms_ = 0;
  double last_lat_ = 0, last_lon_ = 0;
  bool have_last_ = false;
  int interval_s_ = 5, min_m_ = 10;
  uint32_t version_ = 0;
};

}  // namespace dm
