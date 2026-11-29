// SPDX-License-Identifier: MIT
// DualMesh – small PNG decoder for map tiles (phase 7). Supports the PNGs the map packs use:
// palette (1/2/4/8 bit, from tools/maps/make_map.py), 8-bit grayscale and 8-bit RGB/RGBA
// (transparency ignored), without interlacing. Inflate comes from the ESP32-S3's ROM (miniz).
// The result is RGB565 with the bytes swapped (like LVGL with LV_COLOR_16_SWAP = 1).
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {
namespace png {

// Decode into out (w x h pixels). The image must have exactly that size. false on error.
bool decode565(const uint8_t* data, size_t len, uint16_t* out, int w, int h);

}  // namespace png
}  // namespace dm
