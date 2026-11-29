// SPDX-License-Identifier: MIT
// DualMesh – SD writing that does not hold the shared SPI bus while the card works.
//
// Problem (measured on the trip 16 Nov 2026): ESP-IDF's sdspi driver waits for the card's "busy"
// after every written sector with the bus locked. A cheap card can be busy for 100-800 ms
// (internal housekeeping), and meanwhile the radio can neither do CAD nor receive (gaps of up to
// 477 ms and profile switches of 144 ms).
//
// Solution: after mounting, the FatFs drive's disk driver is replaced with ours: writing happens
// with our own SD commands (CMD24 + data, with CRC) on an extra SPI device, and the bus is released
// right afterwards. Before the next command we wait for the card to be ready, with short
// queries (a few µs on the bus) and a 1 ms pause in between, so the radio gets its turn. Card
// init and reading still use ESP-IDF's driver (reading has no long wait).
#pragma once
#include "driver/spi_master.h"

namespace dm {
namespace sdfw {

// Efter esp_vfs_fat_sdspi_mount: overtag drevet for `card` (sdmmc_card_t*).
bool install(void* card, spi_host_device_t host, int cs_pin, int khz);
// Before unmounting.
void uninstall();
// Statistics for the log: longest busy wait (ms) and number of written sectors since last time.
void takeStats(uint32_t& max_busy_ms, uint32_t& sectors, uint32_t& errors);
// The FatFs drive number of the SD card (-1 = not installed), e.g. for f_getfree("0:").
int pdrv();

}  // namespace sdfw
}  // namespace dm
