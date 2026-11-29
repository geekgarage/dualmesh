// SPDX-License-Identifier: MIT
// DualMesh – "Bug report" (Settings > System, the user's wish 17 Nov 2026).
//
// Page 1: version, this boot's reason and the latest saved crash (core dump in flash) and
// how to send the full log (the web page docs/rapport/ over USB, scrubbing on your own PC).
// Page 2 (Enter/click): a large QR code with a prefilled GitHub issue (diag::buildIssueUrl). The link
// has only version, boot reason and crash addresses – no names, keys, positions or
// messages. "x" twice (within 4 s) deletes the saved crash.
#pragma once
#include <Arduino.h>

#include <cstdint>
#include <cstdio>

#include "diag/crash_info.h"
#include "diag_report.h"
#include "ui/panel.h"
#include "ui/status_display.h"
#include "version.h"

namespace dm {

class ReportUi : public Panel {
 public:
  // reset_text: this boot's reason in words (as in the log).
  void begin(const char* board, const char* reset_text) {
    board_ = board;
    reset_text_ = reset_text;
  }
  const char* title() const override { return "Error report"; }
  void onOpen() override {
    page_ = 0;
    confirm_ms_ = 0;
    note_ = nullptr;
    refresh();
  }
  const char* qrText() const override { return page_ == 1 && url_[0] ? url_ : nullptr; }
  int qrSize() const override { return 210; }  // version 12 with 3 px per module (195 px)

  // Page 1: crash and explanation. Page 2: large QR code on the left and short text on the right.
  void view(PanelView& v, int) override {
    v.clear();
    if (page_ == 1) {
      // Next to the large code: explanation (white), warning (note, yellow) and help (gray).
      snprintf(v.side, sizeof(v.side), "Scan with your phone. Opens a filled-in GitHub issue.");
      snprintf(v.note, sizeof(v.note), "Opens the GitHub app: tap Bug report");  // the app shows the template choice first
      v.note_fg = color::Yellow;
      snprintf(v.hint, sizeof(v.hint), "Backspace: back");
      return;
    }
    snprintf(v.status, sizeof(v.status), "DualMesh %s (%.16s)", DM_FW_VERSION, DM_GIT_REV);
    snprintf(v.status2, sizeof(v.status2), "This start: %.45s", reset_text_ ? reset_text_ : "?");
    v.add(PanelRow::Header, color::Gold, "Latest saved crash");
    if (crash_.present) {
      char t[40];
      snprintf(t, sizeof(t), "%s i %.15s", diag::causeName(crash_.cause), crash_.task);
      v.add(PanelRow::Info, color::Yellow, t);
      v.info("PC / address", "0x%08lx / 0x%08lx", (unsigned long)crash_.pc, (unsigned long)crash_.vaddr);
      v.add(PanelRow::Info, color::Gray, "Build", other_build_ ? color::Yellow : color::White, "%s",
            other_build_ ? "a DIFFERENT build than this" : "this build");
    } else {
      v.add(PanelRow::Info, color::Gray, "Nothing saved.");
    }
    PanelRow* q = v.add(PanelRow::Item, color::Green, "Show QR code for GitHub issue");
    if (q) q->sel = true;
    v.add(PanelRow::Info, color::Gray, "Full log: T-Deck on USB, open", color::LightBlue, "");
    v.add(PanelRow::Info, color::LightBlue, DM_REPORT_URL_SHORT);
    if (note_) {
      snprintf(v.note, sizeof(v.note), "%s", note_);
      v.note_fg = color::Green;
    } else if (confirming()) {
      snprintf(v.note, sizeof(v.note), "Press x again to delete the crash");
      v.note_fg = color::Yellow;
    } else {
      snprintf(v.note, sizeof(v.note), "The log is cleaned on your PC before anything is sent.");
    }
    snprintf(v.hint, sizeof(v.hint), "%s", crash_.present ? "x x: delete saved crash   Backspace: back"
                                                         : "Backspace: back");
    return;
  }
  void tapRow(int i) override {
    if (i >= 0 && i < PanelView::kMaxRows) click();  // only the QR row can be selected
  }

  void key(char c) override {
    if (c == '\r' || c == '\n') {
      page_ ^= 1;
      return;
    }
    if (c == 0x08 || c == 0x7F || c == 0x1B) {
      if (page_ == 1) page_ = 0;
      else requestClose();
      return;
    }
    if ((c == 'x' || c == 'X') && page_ == 0 && crash_.present) {
      if (confirming()) {
        confirm_ms_ = 0;
        note_ = crashinfo::erase() ? "Saved crash deleted" : "Could not delete the crash";
        refresh();
      } else {
        confirm_ms_ = millis() | 1;
        note_ = nullptr;
      }
    }
  }
  void stepY(int) override {}
  void click() override { page_ ^= 1; }
  bool needsRedraw() const override {
    // The confirmation "Press x again" disappears by itself after 4 s (one new draw).
    if (confirm_ms_ && millis() - confirm_ms_ >= 4000) {
      confirm_ms_ = 0;
      return true;
    }
    return false;
  }

 private:
  bool confirming() const { return confirm_ms_ && millis() - confirm_ms_ < 4000; }
  void refresh() {
    crashinfo::read(crash_);
    other_build_ = crashinfo::fromOtherBuild(crash_);
    diag::ReportInfo info;
    info.fw_version = DM_FW_VERSION;
    info.git_rev = DM_GIT_REV;
    info.board = board_;
    info.reset_reason = crashinfo::resetCode();
    info.crash = &crash_;
    diag::buildIssueUrl(DM_PROJECT_URL, info, url_, sizeof(url_));
  }

  const char* board_ = "T-Deck Plus";
  const char* reset_text_ = nullptr;
  const char* note_ = nullptr;
  diag::CrashSummary crash_;
  bool other_build_ = false;
  uint8_t page_ = 0;
  mutable uint32_t confirm_ms_ = 0;
  char url_[320] = "";
};

}  // namespace dm
