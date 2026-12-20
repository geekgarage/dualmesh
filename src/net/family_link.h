// SPDX-License-Identifier: MIT
// DualMesh - Family mode on the T-Deck: sends the own position on the family channel (follow me, child)
// on both networks and receives the others' (parent: the watch and its alarms). The logic that needs no
// hardware is in lib/dualmesh/src/family.*. Runs in the loop() task.
#pragma once
#include <cstddef>
#include <cstdint>

#include "family.h"

namespace dm {

class FamilyLink {
 public:
  struct Hooks {
    // Own GPS position: false = no current fix. acc_m = an accuracy estimate.
    bool (*own_pos)(int32_t& lat_e7, int32_t& lon_e7, int32_t& alt_m, uint16_t& acc_m) = nullptr;
    int (*battery)() = nullptr;                         // 0-100, 101 = external power, -1 = unknown
    // Channel lookups by name (-1 = the channel does not exist on that network or the network is off).
    int (*mc_channel)(const char* name) = nullptr;
    int (*mt_channel)(const char* name) = nullptr;
    bool (*mc_send)(int idx, const uint8_t* data, int len) = nullptr;     // GRP_DATA on our channel
    bool (*mt_send)(int idx, int32_t la, int32_t lo, int32_t alt) = nullptr;  // Position on our channel
    // Airtime of one report on each network (ms), for the 10 % limit; 0 = the network is off.
    uint32_t (*mc_airtime_ms)() = nullptr;
    uint32_t (*mt_airtime_ms)() = nullptr;
    void (*name)(char* out, size_t n) = nullptr;        // the own short name for the report
    uint32_t (*own_node)() = nullptr;                   // the own Meshtastic node number (the family id)
    void (*follow_ended)() = nullptr;                   // follow me ran out (main saves mode = off)
    void (*alarm)(int child) = nullptr;                 // a child's alarm should sound now
  };
  struct Config {
    family::Mode mode = family::Mode::Off;
    char channel[24] = "";
    uint32_t interval_s = 30;
    uint32_t follow_min = 60;
    uint32_t radius_m = 100;
    uint32_t lost_min = 3;
    uint32_t children[family::kMaxChildren] = {};
    int n_children = 0;
  };

  void begin(const Hooks& h) { h_ = h; }
  void configure(const Config& c);
  const Config& config() const { return cfg_; }
  void tick(uint32_t now_ms);

  // Received reports (from the network callbacks).
  void onMcData(int mc_idx, uint16_t data_type, const uint8_t* data, size_t len);
  void onMtPosition(uint32_t from, int mt_chan, int32_t lat_e7, int32_t lon_e7, const char* name);

  // What the UI shows.
  bool sending() const;               // follow me or child is active and the channel exists
  uint32_t followLeftS() const;       // follow me: seconds left (0 = not running)
  const char* problem() const { return problem_; }  // why nothing is sent/watched ("" = fine)
  family::Watch& watch() { return watch_; }
  uint32_t sentCount() const { return sent_; }
  uint32_t effectiveIntervalS() const { return eff_interval_s_; }

  // Others heard on the family channel (follow me and children), for the map and the parent's picker.
  struct Heard {
    uint32_t node = 0;
    char name[13] = "";
    int32_t lat_e7 = 0, lon_e7 = 0;
    uint32_t heard_ms = 0;
    family::Role role = family::Role::Follow;
  };
  static constexpr int kHeard = 12;
  int heardCount() const { return n_heard_; }
  const Heard& heardAt(int i) const { return heard_[i]; }

 private:
  void sendNow(uint32_t now_ms);
  void addHeard(const family::Report& r, uint32_t now_ms);
  void resolve();

  Hooks h_{};
  Config cfg_{};
  family::Watch watch_;
  int mc_idx_ = -1, mt_idx_ = -1;
  uint32_t next_ms_ = 0, follow_end_ms_ = 0, sent_ = 0, eff_interval_s_ = 30;
  uint16_t seq_ = 0;
  const char* problem_ = "";
  Heard heard_[kHeard];
  int n_heard_ = 0;
};

}  // namespace dm
