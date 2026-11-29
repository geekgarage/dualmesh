// SPDX-License-Identifier: MIT
// DualMesh – WiFi screen (opened from Settings > WiFi networks).
//
//   Rows 1-3: status (connected/IP/signal) and time (NTP).
//   Rows 4-12: "WiFi: on/off", "Scan for networks", "Hidden network ...",
//               scanned networks (strongest first; * = saved, > = connected) and
//               saved networks not seen.
//   Row 13: note / question.  Row 14: help or input.
//   Click/Enter: run / connect (the password is asked for on locked networks); clicking the
//   connected network twice = disconnect. Backspace on a saved network = forget
//   (press twice). Empty Backspace or trackball left = back.
#pragma once
#include <cstdint>

#include "ui/panel.h"

namespace dm {

class WifiMgr;

class WifiUi : public Panel {
 public:
  void begin(WifiMgr* w) { wifi_ = w; }
  const char* title() const override { return "WiFi"; }
  void onOpen() override;
  void view(PanelView& v, int rows) override;
  void tapRow(int i) override;
  void key(char c) override;
  void stepY(int dir) override;
  void click() override;
  bool needsRedraw() const override;

 private:
  enum ItemType : uint8_t { Toggle, Scan, Hidden, Seen, KnownOnly };
  struct Item {
    ItemType type;
    int idx;
  };
  static constexpr int kMaxItems = 3 + 24 + 8, kListTop = 4, kListRows = 9;
  int collect(Item* out) const;
  void activate(const Item& it);
  void note(const char* fmt, ...);
  const char* itemSsid(const Item& it) const;

  WifiMgr* wifi_ = nullptr;
  int sel_ = 0, top_ = 0;
  uint32_t drawn_version_ = 0, last_draw_ms_ = 0;
  int armed_ = -1;  // item waiting for a second click/backspace
  uint8_t armed_kind_ = 0;  // 1 = afbryd, 2 = glem
  uint32_t armed_ms_ = 0;
  // Input: 0 = none, 1 = SSID (hidden), 2 = password.
  uint8_t input_ = 0;
  bool input_hidden_ = false;
  char in_ssid_[33] = "";
  char in_buf_[65] = "";
  char note_[48] = "";
  uint32_t note_ms_ = 0;
};

}  // namespace dm
