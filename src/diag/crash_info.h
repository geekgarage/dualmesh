// SPDX-License-Identifier: MIT
// DualMesh – the latest crash from ESP-IDF's core dump in flash (the partition "coredump" in
// default_16MB.csv; core dump to flash is enabled in Arduino-ESP32 2.0.x's sdkconfig).
//
// On a crash (panic, interrupt watchdog) ESP-IDF itself writes a core dump before the chip
// restarts. At the next boot logAtBoot() writes a summary with [CRASH] in the log (and thus
// on SD), so the crash can be seen even if no PC was connected. The dump stays until
// the user deletes it (Settings > System > Bug report) or a new crash overwrites it.
#pragma once
#include <Print.h>

#include "diag_report.h"

namespace dm {
namespace crashinfo {

// Reads the summary of the saved core dump. false = no (valid) dump.
bool read(diag::CrashSummary& out);

// true if the crash came from another build than the one running now (ELF hash).
bool fromOtherBuild(const diag::CrashSummary& c);

// Called once at boot when the log is running: writes [CRASH] lines if this boot
// was caused by a crash (ESP_RST_PANIC / ESP_RST_INT_WDT) and a dump exists.
void logAtBoot(Print& log);

// Deletes the saved dump (64 KB flash: about 0.5-1 s with the flash cache disabled – the radio
// may miss a packet). true = deleted.
bool erase();

// Short ASCII code for this boot's reason (for the report link), e.g. "PANIC", "TASK_WDT".
const char* resetCode();

}  // namespace crashinfo
}  // namespace dm
