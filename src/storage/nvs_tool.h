// SPDX-License-Identifier: MIT
// DualMesh – the internal NVS (flash partition "nvs") is shared with the launcher and other
// firmwares on the T-Deck. DualMesh does not put its own data there; only ESP-IDF itself stores
// Bluetooth pairings ("bt_config.conf"), WiFi setup ("nvs.net80211") and radio
// calibration ("phy"). Here the user can see the namespaces and clear them selectively or
// clear everything (Settings > System > Internal NVS).
// Launcher: if DualMesh runs from an OTA partition, and the factory partition holds another
// app, it counts as a launcher (the name is read from its app description).
#pragma once
#include <cstdint>

namespace dm {
namespace nvstool {

enum Kind : uint8_t { Bluetooth, Wifi, Phy, Other };

struct Ns {
  char name[16];
  uint16_t entries;
  Kind kind;
};

struct Stats {
  uint32_t used = 0, free = 0, total = 0, namespaces = 0;
};

struct Launcher {
  bool found = false;
  char name[32] = "";     // e.g. "Launcher" (the factory app's project name)
  char running[17] = "";  // the partition DualMesh runs from (e.g. "app0", "ota_0")
};

bool stats(Stats& out);
int list(Ns* out, int max);  // namespaces with entry counts
const char* kindText(Kind k);
bool eraseNamespace(const char* ns);
bool eraseAll();  // the whole NVS partition (restart afterwards)
const Launcher& launcher();

}  // namespace nvstool
}  // namespace dm
