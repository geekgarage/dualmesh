// SPDX-License-Identifier: MIT
#include "ui/profile_ui.h"

#include <Arduino.h>

#include <cstdio>
#include <cstring>

#include "ui/status_display.h"

namespace dm {

namespace {
const char* baseName(const char* p) {
  const char* s = strrchr(p, '/');
  return s ? s + 1 : p;
}
void wipe(char* p, size_t n) {
  volatile char* v = p;
  while (n--) *v++ = 0;
}
}  // namespace

void ProfileUi::onOpen() {
  wipe(buf_, sizeof(buf_));
  wipe(pass_, sizeof(pass_));
  result_[0] = 0;
  sel_ = 0;
  if (import_) {
    n_files_ = profile_io::listFiles(files_, kMaxFiles);
    step_ = Pick;
  } else {
    step_ = Warn;
  }
}

void ProfileUi::note(const char* t) {
  snprintf(note_, sizeof(note_), "%s", t);
  note_ms_ = millis();
}

void ProfileUi::view(PanelView& v, int rows) {
  last_draw_ms_ = millis();
  v.clear();
  v.status_fg = color::Yellow;
  if (!import_ && step_ == Warn) {
    snprintf(v.status, sizeof(v.status), "Export profile");
    snprintf(v.status2, sizeof(v.status2), "Identity, names, channels, contacts and WiFi networks");
    snprintf(v.status3, sizeof(v.status3), "encrypted file");
    v.add(PanelRow::Header, color::Red, "THIS T-DECK GETS A NEW PROFILE");
    v.add(PanelRow::Info, color::Yellow, "After the export the identity and the");
    v.add(PanelRow::Info, color::Yellow, "name are deleted here; a new one is made at restart.");
    v.add(PanelRow::Info, color::Yellow, "So the same profile never runs on two");
    v.add(PanelRow::Info, color::Yellow, "devices. Channels, contacts and WiFi");
    v.add(PanelRow::Info, color::Yellow, "stay. Keep the file safe!");
  } else if (!import_) {
    snprintf(v.status, sizeof(v.status), "Export profile");
    snprintf(v.status2, sizeof(v.status2), "Move the file to the new device and choose Import there.");
    if (step_ == Done) {
      v.add(PanelRow::Info, color::Gray, "Saved", color::Green, "%.36s", baseName(result_));
      v.info("Folder", "/dualmesh/eksport/");
      v.add(PanelRow::Blank, color::Gray, "");
      v.add(PanelRow::Info, color::Yellow, "This T-Deck has got a new profile");
      v.add(PanelRow::Info, color::Yellow, "and restarts in a few seconds.");
      v.add(PanelRow::Info, color::Gray, "Copy the file away before you reset.");
    } else {
      v.add(PanelRow::Info, color::Red, "This T-Deck gets a new profile afterwards.");
    }
  } else if (step_ == Pick) {
    snprintf(v.status, sizeof(v.status), "Import profile: choose file");
    snprintf(v.status2, sizeof(v.status2), "From /dualmesh/eksport/ or the SD card root");
    if (!n_files_) {
      v.add(PanelRow::Info, color::White, "No .dmp files found.");
      v.add(PanelRow::Info, color::Gray, "Put the file on the card from a PC.");
    }
    if (rows > PanelView::kMaxRows) rows = PanelView::kMaxRows;
    const int top = sel_ >= rows ? sel_ - rows + 1 : 0;
    v.scroll_up = top > 0;
    v.scroll_down = top + rows < n_files_;
    for (int i = top; i < n_files_ && i < top + rows; ++i) {
      PanelRow* r = v.add(PanelRow::Item, color::White, baseName(files_[i]));
      if (r) r->sel = i == sel_;
    }
  } else {
    snprintf(v.status, sizeof(v.status), "Import: %.50s", baseName(files_[sel_]));
    if (step_ == Confirm) {
      v.info("Name", "%.32s", info_.name[0] ? info_.name : "(default)");
      v.info("Short name", "%.4s", info_.short_name[0] ? info_.short_name : "(auto)");
      v.add(PanelRow::Info, color::Gray, "MeshCore identity", info_.identity ? color::White : color::Red, "%s",
            info_.identity ? "yes" : "NO");
      v.info("Files / WiFi networks", "%d / %d", info_.files, info_.wifi);
      v.add(PanelRow::Header, color::Red, "The current profile is REPLACED");
      v.add(PanelRow::Info, color::Gray, "Export it first if you want to keep");
      v.add(PanelRow::Info, color::Gray, "it. The T-Deck restarts.");
    } else {
      v.add(PanelRow::Info, color::White, "Enter the password for the file.");
    }
  }
  if (note_[0] && millis() - note_ms_ < 5000) {
    snprintf(v.note, sizeof(v.note), "%s", note_);
    v.note_fg = color::Green;
  } else {
    const char* q = step_ == Pass      ? (import_ ? "Password:" : "New password (at least 6 chars):")
                    : step_ == Pass2   ? "Repeat the password:"
                    : step_ == Confirm ? "Enter = replace the profile and restart"
                    : step_ == Warn    ? "Enter = continue   Backspace = cancel"
                                       : "";
    snprintf(v.note, sizeof(v.note), "%s", q);
    v.note_fg = color::Yellow;
  }
  if (step_ == Pass || step_ == Pass2) {
    v.input = true;
    size_t k = 0;
    for (size_t i = 0; buf_[i] && k < sizeof(v.input_text) - 2; ++i) v.input_text[k++] = '*';
    v.input_text[k++] = '_';
    v.input_text[k] = 0;
  } else {
    snprintf(v.hint, sizeof(v.hint), "%s", step_ == Pick ? "Click: choose   Backspace: back" : "Backspace: back");
  }
  return;
}

void ProfileUi::tapRow(int i) {
  if (step_ != Pick || !n_files_ || i < 0) return;
  const int top = sel_ >= 7 ? sel_ - 7 + 1 : 0;  // as in view() with AppUi::kPanelRows
  if (top + i >= n_files_) return;
  sel_ = top + i;
  enter();
}

void ProfileUi::stepY(int dir) {
  if (step_ != Pick) return;
  sel_ += dir;
  if (sel_ < 0) sel_ = 0;
  if (sel_ >= n_files_) sel_ = n_files_ ? n_files_ - 1 : 0;
}

void ProfileUi::click() { enter(); }

void ProfileUi::enter() {
  char err[48] = "";
  switch (step_) {
    case Warn:
      step_ = Pass;
      break;
    case Pick:
      if (n_files_) step_ = Pass;
      break;
    case Pass:
      if (import_) {
        if (profile_io::peek(files_[sel_], buf_, info_, err, sizeof(err))) {
          snprintf(pass_, sizeof(pass_), "%s", buf_);
          step_ = Confirm;
        } else {
          note(err);
        }
      } else if (strlen(buf_) < 6) {
        note("At least 6 characters");
        return;
      } else {
        snprintf(pass_, sizeof(pass_), "%s", buf_);
        step_ = Pass2;
      }
      break;
    case Pass2:
      if (strcmp(pass_, buf_) != 0) {
        note("The passwords differ");
        step_ = Pass;
      } else if (profile_io::exportTo(store_, pass_, result_, sizeof(result_), err, sizeof(err))) {
        // Check: the file must be readable with the passphrase before the identity here is deleted.
        profile_io::Info chk;
        if (!profile_io::peek(result_, pass_, chk, err, sizeof(err)) || !chk.identity) {
          note("Check failed - nothing deleted");
          step_ = Pass;
        } else {
          profile_io::retireIdentity(store_);
          step_ = Done;
          done_ms_ = millis();
          if (restart_) restart_(8000);  // restart in 8 s (also if the screen is closed)
          note("Exported and checked");
        }
      } else {
        note(err);
        step_ = Pass;
      }
      wipe(pass_, sizeof(pass_));
      break;
    case Confirm:
      if (profile_io::importFrom(store_, files_[sel_], pass_, info_, err, sizeof(err))) {
        wipe(pass_, sizeof(pass_));
        if (restart_) restart_(0);
      } else {
        note(err);
      }
      break;
    case Done:
      if (restart_) restart_(0);  // a new profile requires a restart
      break;
  }
  wipe(buf_, sizeof(buf_));
}

void ProfileUi::key(char c) {
  const bool enter_key = c == '\r' || c == '\n';
  const bool bksp = c == 0x08 || c == 0x7F;
  if (enter_key) {
    enter();
    return;
  }
  if (step_ == Pass || step_ == Pass2) {
    const size_t n = strlen(buf_);
    if (bksp) {
      if (n) buf_[n - 1] = 0;
      else requestClose();
    } else if (uint8_t(c) >= 0x20 && n + 1 < sizeof(buf_)) {
      buf_[n] = c;
      buf_[n + 1] = 0;
    }
    return;
  }
  if (bksp && step_ != Done) requestClose();
}

}  // namespace dm
