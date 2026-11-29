// SPDX-License-Identifier: MIT
// DualMesh – inflate (deflate/zlib) with the ESP32-S3's ROM miniz, but with the decompressor on the heap:
// tinfl_decompress_mem_to_mem puts it (about 11 KB) on the stack, and the loop task only has 8 KB.
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {
// zlib = true: the data has a zlib header (PNG). Returns the number of bytes written, or SIZE_MAX on error.
size_t inflateTo(uint8_t* out, size_t out_len, const uint8_t* in, size_t in_len, bool zlib);
}  // namespace dm
