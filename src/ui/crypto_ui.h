// SPDX-License-Identifier: MIT
// DualMesh – SD encryption (Settings > System > SD encryption) and unlocking at boot
// i kode-tilstand. Se storage/sd_crypt.h.
//   Locked (passphrase): type the passphrase + Enter.
//   Otherwise: choose off / chip-id / passphrase / efuse with up/down and click:
//     off, chip-id: click twice.  passphrase: type a new passphrase twice.
//     efuse: if there is a key in the chip, click twice to use it; otherwise
//     type USE EFUSE to burn a new one (IRREVERSIBLE; only A-Z and space).
#pragma once
#include <Arduino.h>

#include <cstdint>

#include "storage/sd_crypt.h"
#include "ui/panel.h"

namespace dm {

class CryptoUi : public Panel {
 public:
  using UnlockedFn = void (*)();
  using ModeFn = void (*)(sdcrypt::Mode m);  // save the choice (settings.ini)
  void begin(UnlockedFn on_unlocked, ModeFn on_mode) {
    on_unlocked_ = on_unlocked;
    on_mode_ = on_mode;
  }
  const char* title() const override { return "SD encryption"; }
  void onOpen() override;
  void view(PanelView& v, int rows) override;
  void tapRow(int i) override;
  void key(char c) override;
  void stepY(int dir) override;
  void click() override;
  bool needsRedraw() const override { return millis() - last_draw_ms_ >= 500; }

 private:
  uint32_t last_draw_ms_ = 0;
  enum Input : uint8_t { None, Unlock, NewCode, RepeatCode, Burn };
  void note(const char* t);
  void choose();
  void finish(sdcrypt::Mode m, const char* code);

  UnlockedFn on_unlocked_ = nullptr;
  ModeFn on_mode_ = nullptr;
  int sel_ = 0;
  Input input_ = None;
  char buf_[40] = "", first_[40] = "";
  int armed_ = -1;
  uint32_t armed_ms_ = 0;
  char note_[48] = "";
  uint32_t note_ms_ = 0;
};

}  // namespace dm
