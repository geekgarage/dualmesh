// SPDX-License-Identifier: MIT
// DualMesh – reads PMTiles v3 map packs from the SD card (phase 7). Written from the public
// PMTiles specification (github.com/protomaps/PMTiles, spec/v3): 127 byte header, root directory,
// leaf directories and tiles; directories are varint-encoded and usually gzip-compressed (unpacked with
// the ESP32-S3's ROM inflate). The packs are made with tools/maps/make_map.py.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace dm {

class PmTiles {
 public:
  ~PmTiles();
  // Read only the header (area, zoom, name, size) and close the file again: this way all packs on
  // the card are known without keeping them open. false on error (wrong format, unknown compression).
  bool probe(const char* path);
  // Open the file and read the root directory (called by get when needed). false on error.
  bool ensureOpen();
  // Close the file and free the directories; the header is kept, so the pack can be opened again.
  void close();
  bool isOpen() const { return f_ != nullptr; }
  // Does the pack's area overlap the given one (degrees)?
  bool overlaps(double lat0, double lat1, double lon0, double lon1) const;

  // Fetch a tile (z/x/y, XYZ scheme). The data is put in PSRAM and must be freed with free(). nullptr =
  // not in the pack.
  uint8_t* get(int z, uint32_t x, uint32_t y, size_t& len);

  uint8_t minZoom() const { return min_z_; }
  uint8_t maxZoom() const { return max_z_; }
  bool contains(double lat, double lon) const;
  double centerLat() const { return c_lat_e7_ / 1e7; }
  double centerLon() const { return c_lon_e7_ / 1e7; }
  uint8_t centerZoom() const { return c_z_; }
  uint8_t tileType() const { return tile_type_; }  // 2 = PNG
  const char* name() const { return name_; }
  const char* path() const { return path_; }
  uint32_t fileSize() const { return file_size_; }

  static uint64_t tileId(int z, uint32_t x, uint32_t y);

 private:
  struct Entry {
    uint64_t id;
    uint64_t offset;
    uint32_t length;
    uint32_t run;
  };
  // Loaded directory (root or leaf) in PSRAM.
  struct Dir {
    uint64_t offset = 0;  // where it was in the file (key in the cache)
    Entry* e = nullptr;
    uint32_t n = 0;
    uint32_t used = 0;    // LRU counter
  };
  bool readAt(uint64_t off, void* buf, size_t n);
  uint8_t* readBlock(uint64_t off, uint32_t len, size_t& out_len);  // unpacks when needed
  bool parseDir(const uint8_t* p, size_t n, Dir& d);
  Dir* leaf(uint64_t off, uint32_t len);
  static const Entry* find(const Dir& d, uint64_t id);

  FILE* f_ = nullptr;
  char path_[96] = "";
  char name_[64] = "";
  uint32_t file_size_ = 0;
  uint64_t root_off_ = 0, root_len_ = 0, leaf_off_ = 0, data_off_ = 0;
  uint8_t internal_comp_ = 0, tile_comp_ = 0, tile_type_ = 0;
  uint8_t min_z_ = 0, max_z_ = 0, c_z_ = 0;
  int32_t min_lon_e7_ = 0, min_lat_e7_ = 0, max_lon_e7_ = 0, max_lat_e7_ = 0;
  int32_t c_lon_e7_ = 0, c_lat_e7_ = 0;
  Dir root_;
  static constexpr int kLeaves = 4;
  Dir leaves_[kLeaves];
  uint32_t tick_ = 0;
};

}  // namespace dm
