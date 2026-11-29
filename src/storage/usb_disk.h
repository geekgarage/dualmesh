// SPDX-License-Identifier: MIT
// DualMesh – the SD card as a USB drive (storage mode, wish 22 Nov 2026).
//
// Storage mode is entered by a restart (Settings > System > "SD as USB drive" or
// monitor U + STORAGE): a flag in RTC memory survives the restart, and setup() then calls run()
// instead of starting radio, networks and UI. In storage mode:
//   - only the SPI bus, the screen (LVGL) and the SD card run; FatFs is NOT mounted, so nobody but
//     the PC writes to the card (otherwise the file system is destroyed),
//   - the chip's USB switches from Serial-JTAG to TinyUSB and shows the card as a drive (MSC); the
//     serial port is gone until the T-Deck restarts,
//   - the T-Deck restarts in normal mode when the drive is ejected on the PC or the trackball
//     is clicked (the screen asks you to eject first).
// The flag is cleared at boot, so a power failure or a crash always gives normal mode.
#pragma once
#include <cstdint>

#include "driver/spi_common.h"

namespace dm {
class StatusDisplay;

namespace usbdisk {

// Set the flag and restart (does not return). language = the setting "language" (name or
// id); the screen in storage mode uses that language (the SD card is not mounted, so settings.ini cannot
// be read there; only built-in languages).
[[noreturn]] void rebootIntoStorage(const char* language);
// Was the flag set at this boot? Clears it (call once, early in setup()).
bool takeRequest();
// Storage mode (does not return). The SPI bus and the screen must be started.
[[noreturn]] void run(spi_host_device_t host, int sd_cs, int max_khz, StatusDisplay* disp, int click_pin);

}  // namespace usbdisk
}  // namespace dm
