// SPDX-License-Identifier: MIT
// DualMesh – Reset DualMesh (Settings > System). Deletes everything in /dualmesh/ on the SD card
// EXCEPT exported profiles (/dualmesh/eksport/). The launcher, other folders and the
// internal NVS are not touched.
//   Choose "Export profile and reset" (password twice; the file is checked) or
//   "Reset without export". Confirm with RESET + Enter. Then restart.
#pragma once
#include <Arduino.h>

#include <cstdint>

#include "ui/panel.h"

namespace dm {

class SdStore;

class ResetUi : public Panel {
 public:
  using ResetFn = bool (*)();      // nulstil (true = OK)
  using RestartFn = void (*)(uint32_t delay_ms);
  void begin(SdStore* store, ResetFn reset, RestartFn restart) {
    store_ = store;
    reset_ = reset;
    restart_ = restart;
  }
  const char* title() const override { return "Reset DualMesh"; }
  void onOpen() override;
  void view(PanelView& v, int rows) override;
  void tapRow(int i) override;
  void key(char c) override;
  void stepY(int dir) override;
  void click() override;
  bool needsRedraw() const override { return millis() - last_draw_ms_ >= 500; }

 private:
  enum Step : uint8_t { Choose, Pass, Pass2, Confirm };
  void note(const char* t);
  void enter();

  SdStore* store_ = nullptr;
  ResetFn reset_ = nullptr;
  RestartFn restart_ = nullptr;
  Step step_ = Choose;
  int sel_ = 0;
  bool exported_ = false;
  char buf_[40] = "", pass_[40] = "", file_[96] = "";
  char note_[48] = "";
  uint32_t note_ms_ = 0, last_draw_ms_ = 0;
};

}  // namespace dm
