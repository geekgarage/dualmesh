// SPDX-License-Identifier: MIT
// DualMesh – one log line with the internal RAM state at a given moment (29 Nov 2026), to find out which
// step (TLS download, MQTT, Bluetooth) uses the internal RAM. "lowest" is the lowest point since boot, so
// a drop between two lines shows that the step in between went lower. May be called from any task.
#pragma once
#include <esp_heap_caps.h>

#include "storage/sd_log.h"

namespace dm {

inline void memLog(const char* what) {
  DLOG.printf("[MEM] %s: internal %u KB free, largest block %u KB, lowest since boot %u KB\n", what,
              unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
              unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
              unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024));
}

}  // namespace dm
