// SPDX-License-Identifier: MIT
// DualMesh – the map's model (phase 7): map packs in /sd/dualmesh/maps/*.pmtiles, center and zoom,
// and a tile cache in PSRAM (decoded RGB565 tiles). Drawn by AppUi (app_ui_lv.cpp).
// At most a few tiles are loaded per draw (pump), so the UI does not stutter; the SD bus is shared
// with the radio.
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {

class PmTiles;

// A dot on the map: own position (kind 0) or a node (1 = MeshCore, 2 = Meshtastic).
struct MapMarker {
  double lat = 0, lon = 0;
  uint16_t color = 0xFFFF;  // RGB565 (kontaktfarven)
  uint8_t kind = 0;
  int16_t heading = -1;  // own heading in degrees (0 = north), -1 = unknown/stationary
  char label[20] = "";
};
// Fills out (at most max) and returns the count; own position first if known.
using MapMarkersFn = int (*)(MapMarker* out, int max);

class MapView {
 public:
  static constexpr int kTile = 256;
  // All packs on the card are known (header only, ~400 bytes per pack in PSRAM), but at most kOpen are
  // open at a time (root directory in PSRAM and an open file; the SD card may have few files open). The map
  // uses all packs as one map: a tile is fetched from the first pack that covers it, so you
  // can drive from one pack into the next (e.g. a whole country in many parts).
  static constexpr int kMaxPacks = 4096;
  static constexpr int kOpen = 4;  // 4: where four packs meet in a corner, all are open
  static constexpr int kCache = 20;  // fliser i PSRAM (20 x 128 KB = 2,5 MB)

  // Finds packs on the SD card (call again after new ones are added).
  void scan(bool sd_mounted);
  int packCount() const { return n_packs_; }
  const PmTiles* pack(int i) const { return packs_[i]; }  // the header's information (name, zoom, ...)
  void goToPack(int i);       // center on the pack (its center and zoom)
  bool removePack(int i);     // delete the file from SD and find the packs again
  bool hasMaps() const { return n_packs_ > 0; }
  int minZoom() const { return min_z_; }
  int maxZoom() const { return max_z_; }

  // The view: center (degrees) and zoom.
  void setCenter(double lat, double lon);
  double centerLat() const;
  double centerLon() const;
  int zoom() const { return z_; }
  void setZoom(int z);
  void panPx(int dx, int dy);  // move the center by screen pixels
  bool centered() const { return centered_; }  // center set (from a pack or GPS)

  // World pixel (at the current zoom) for a position.
  double worldX(double lon) const;
  double worldY(double lat) const;
  double cx() const { return cx_; }  // centrum i verdenspixel
  double cy() const { return cy_; }

  // Decoded tile (RGB565, byte-swapped), or nullptr. state: 0 = loading, 1 = ready, 2 = missing.
  const uint16_t* tile(int z, int32_t x, int32_t y, int& state);
  // Load at most max tiles from the queue; true if something was loaded (draw again).
  bool pump(int max);
  uint32_t version() const { return version_; }

 private:
  struct Slot {
    int8_t z = -1;
    int32_t x = 0, y = 0;
    uint8_t state = 0;  // 0 empty/queued, 1 ready, 2 missing
    uint16_t* px = nullptr;
    uint32_t used = 0;
  };
  Slot* find(int z, int32_t x, int32_t y);
  Slot* claim(int z, int32_t x, int32_t y);
  bool load(Slot& s);

  void clearPacks();
  bool openPack(int i);  // open pack i (close the least recently used if kOpen is reached)

  PmTiles** packs_ = nullptr;  // kMaxPacks pladser i PSRAM
  int n_packs_ = 0;
  int open_[kOpen] = {-1, -1, -1, -1};
  uint32_t open_used_[kOpen] = {};
  int min_z_ = 0, max_z_ = 0;
  int z_ = 12;
  double cx_ = 0, cy_ = 0;  // center in world pixels at z_
  bool centered_ = false;
  Slot cache_[kCache];
  uint32_t tick_ = 0, version_ = 0;
};

}  // namespace dm
