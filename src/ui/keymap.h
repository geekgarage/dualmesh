// SPDX-License-Identifier: MIT
// DualMesh – special characters per physical key from keyboard layouts.
//
// Layouts (keyboards/*.kbd in the repo) are built into the firmware. Installed
// layouts are on SD in /sd/dualmesh/keyboards/<id>.kbd and take precedence over the
// built-in ones with the same id. The active layouts are the screen language's (e.g. "da"; English has
// none) plus settings.ini keyboard_extra (e.g. "de,latin"), in that order in the overlay. The layout
// "symbols" is always loaded separately for Alt + letter. Layouts can be downloaded over WiFi.
#pragma once
#include <cstdint>

namespace dm {

class KeyMap {
 public:
  static constexpr int kMaxVariants = 16;

  // active_csv: e.g. "da,latin" (empty = no letter variants). Also loads the "symbols" layout.
  // Returns the number of layouts found.
  int begin(const char* active_csv, bool sd_ok);
  // Variants for a physical key (e.g. 'a' -> "å","æ",...). Returns the count. with_symbols: also the
  // Alt symbols of a lowercase letter (for keyboards in character mode, where Alt cannot be read).
  int variants(char key, const char* out[], int max, bool with_symbols = false) const;
  // Alt + letter: the global symbols for a lowercase letter (layout "symbols", all languages).
  int symbols(char letter, const char* out[], int max) const;
  const char* loadedSummary() const { return summary_; }
  // Is the layout built into the firmware (keyboards/*.kbd at build time)?
  static bool hasBuiltin(const char* id);

  static constexpr int kMaxSymbols = 8;

 private:
  bool loadText(const char* text);
  void loadSymbols(bool sd_ok);
  static bool readSd(const char* id, char* buf, int size);

  char var_[95][kMaxVariants][5] = {};  // ASCII 32..126
  uint8_t count_[95] = {};
  char sym_[26][kMaxSymbols][5] = {};  // a..z
  uint8_t sym_n_[26] = {};
  char summary_[96] = "";
};

}  // namespace dm
