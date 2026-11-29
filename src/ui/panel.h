// SPDX-License-Identifier: MIT
// DualMesh – a "panel" is a subscreen opened from Settings (e.g. WiFi, GPS,
// Bluetooth). It describes its content as a data model (PanelView), which AppUi draws with
// LVGL, and gets all keys. Trackball left (a clear jerk) closes the panel unless
// it uses left/right itself (wantsX). Empty Backspace/Esc normally asks to close
// (wantsClose). Everything is drawn with LVGL (requirement 22 Nov 2026: no text grid).
#pragma once
#include <cstdarg>
#include <cstdint>
#include <cstdio>

#include "ui/status_display.h"  // farverne (color::)

namespace dm {

// Shared data model for subscreens in LVGL (chosen 22 Nov 2026): the panel describes its rows,
// and AppUi draws them in the same style as Settings.
struct PanelRow {
  enum Kind : uint8_t { Blank, Header, Item, Info };
  Kind kind = Blank;
  char label[48] = "";
  char value[40] = "";
  uint16_t fg = color::White;   // the label (Header: the bar's color)
  uint16_t vfg = color::Gray;   // the value on the right
  bool sel = false;             // the selection bar
  bool confirm = false;         // waiting for a second click/Backspace (yellow bar)
};

struct PanelView {
  static constexpr int kMaxRows = 20;  // Status has ~17 rows (scrolls); others use at most 7
  // Reset without a temporary copy on the stack (the model takes ~2 KB).
  void clear() {
    title[0] = status[0] = status2[0] = status3[0] = note[0] = input_text[0] = hint[0] = side[0] = 0;
    status_fg = color::White;
    note_fg = color::Gray;
    nrows = 0;
    scroll_up = scroll_down = input = false;
  }
  char title[40] = "";           // the title bar (empty = the panel's title())
  char status[64] = "";          // top line (e.g. "Connected: Home")
  uint16_t status_fg = color::White;
  char status2[64] = "";         // second line (12 px), e.g. IP and signal
  char status3[64] = "";         // right side of the title bar (12 px), e.g. time
  PanelRow rows[kMaxRows];
  int nrows = 0;
  bool scroll_up = false, scroll_down = false;  // more rows above/below
  char note[64] = "";            // the line below the list (message, question or explanation)
  uint16_t note_fg = color::Gray;
  bool input = false;            // yellow input line instead of the help
  char input_text[80] = "";
  char hint[64] = "";            // the help line at the bottom
  // Large QR code (qrSize() > 104): the code fills the left side, and on the right only this
  // text is shown (white), below it `note` (in note_fg) and at the bottom `hint` (gray), all wrapped.
  char side[240] = "";

  // Add a row (nullptr when there is no room). The value is printf-formatted.
  PanelRow* add(PanelRow::Kind k, uint16_t fg, const char* label, uint16_t vfg = color::White,
                const char* vfmt = nullptr, ...) {
    if (nrows >= kMaxRows) return nullptr;
    PanelRow& r = rows[nrows++];
    r = PanelRow{};
    r.kind = k;
    r.fg = fg;
    r.vfg = vfg;
    snprintf(r.label, sizeof(r.label), "%s", label ? label : "");
    if (vfmt) {
      va_list ap;
      va_start(ap, vfmt);
      vsnprintf(r.value, sizeof(r.value), vfmt, ap);
      va_end(ap);
    }
    return &r;
  }
  // Label (gray) + value (white) as plain display.
  template <typename... A>
  PanelRow* info(const char* label, const char* vfmt, A... a) {
    return add(PanelRow::Info, color::Gray, label, color::White, vfmt, a...);
  }
};

class Panel {
 public:
  virtual ~Panel() = default;
  // The data model for LVGL (at most `rows` list rows are shown).
  virtual void view(PanelView& v, int rows) = 0;
  // Tap on list row no. i (index in PanelView::rows).
  virtual void tapRow(int) {}
  virtual const char* title() const = 0;
  virtual void onOpen() {}
  virtual void key(char c) = 0;
  virtual void stepY(int dir) = 0;
  virtual bool wantsX() const { return false; }
  virtual void stepX(int) {}
  virtual void click() = 0;
  virtual bool needsRedraw() const { return false; }
  // Text shown as a QR code, or nullptr. Up to 104 px: to the right of the list.
  virtual const char* qrText() const { return nullptr; }
  // The QR code's size in px. Over 104 it fills the left side, and only PanelView::side is shown.
  virtual int qrSize() const { return 104; }
  // The panel wants to close (e.g. empty Backspace). Reset by AppUi on close.
  bool wantsClose() const { return close_; }
  void clearClose() { close_ = false; }

 protected:
  void requestClose() { close_ = true; }

 private:
  bool close_ = false;
};

}  // namespace dm
