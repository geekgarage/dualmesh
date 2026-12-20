// SPDX-License-Identifier: MIT
// DualMesh - the T-Deck Plus speaker (MAX98357A on I2S: WS 5, BCK 7, DOUT 6; powered with POWER_ON).
// Plays an alarm tone pattern in its own low-priority task (I2S DMA), so the radio is not delayed.
#pragma once
#include <cstdint>

namespace dm {
namespace speaker {

bool begin();                 // installs the I2S driver (once); false = not available
void setVolume(uint8_t v);    // 0 = silent .. 10 = loudest
void alarm(bool on);          // starts/stops the repeating alarm pattern
bool alarming();
void beep(uint16_t hz, uint16_t ms);  // a single short tone (e.g. a test of the volume)

}  // namespace speaker
}  // namespace dm
