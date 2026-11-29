// SPDX-License-Identifier: MIT
// DualMesh – LVGL connected to the screen (phase 4). LVGL draws into a buffer in PSRAM (320 x 40
// pixels at a time), and StatusDisplay::pushRect sends it in small chunks over the shared
// SPI bus. Started only when it is used (saves RAM otherwise).
#pragma once

namespace dm {
class StatusDisplay;

namespace lvport {
bool begin(StatusDisplay* d);  // can be called several times; true = ready
bool ready();
void handle();      // lv_timer_handler(): call often while LVGL owns the screen
void invalidate();  // redraw the whole screen
}  // namespace lvport
}  // namespace dm
