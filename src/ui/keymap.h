// SPDX-License-Identifier: MIT
// DualMesh – special characters per physical key from keyboard layouts.
//
// Layouts (keyboards/*.kbd in the repo) are built into the firmware. Installed
// layouts are on SD in /sd/dualmesh/keyboards/<id>.kbd and take precedence over the
// built-in ones with the same id. settings.ini: keyboard_layouts = da,latin (order
// = the order in the overlay). They can be downloaded over WiFi (Settings > Keyboard).
#pragma once
#include <cstdint>

namespace dm {

class KeyMap {
 public:
  static constexpr int kMaxVariants = 16;

  // active_csv: e.g. "da,latin". Returns the number of layouts found.
  int begin(const char* active_csv, bool sd_ok);
  // Variants for a physical key (e.g. 'a' -> "å","æ",...). Returns the count.
  int variants(char key, const char* out[], int max) const;
  const char* loadedSummary() const { return summary_; }
  // Is the layout built into the firmware (keyboards/*.kbd at build time)?
  static bool hasBuiltin(const char* id);

 private:
  bool loadText(const char* text);
  static bool readSd(const char* id, char* buf, int size);

  char var_[95][kMaxVariants][5] = {};  // ASCII 32..126
  uint8_t count_[95] = {};
  char summary_[96] = "";
};

}  // namespace dm
