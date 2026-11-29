// SPDX-License-Identifier: MIT
#include "ui/crypto_ui.h"

#include <Arduino.h>

#include <cstdio>
#include <cstring>

#include <lvgl.h>  // LV_SYMBOL_OK

#include "i18n.h"
#include "ui/status_display.h"

namespace dm {

namespace {
// The confirmation word in the selected language (USE EFUSE / BRUG EFUSE). The English word always works too.
bool confirmed(const char* typed) {
  static const char* const kWord = "USE EFUSE";  // translated in lang/*.txt (da: BRUG EFUSE)
  char w[24];
  const char* t = i18n::tr(kWord, w, sizeof(w));
  return strcmp(typed, kWord) == 0 || strcmp(typed, t) == 0;
}

struct Opt {
  const char* line;
  const char* d1;
  const char* d2;
};
const Opt kOpts[4] = {
    {"off      plain text", "The files are stored unencrypted.", "Anyone with the SD card can read the passwords."},
    {"chip ID  locked to this T-Deck", "Protects a lost SD card. Weak: the ID", "can be read by whoever has the T-Deck."},
    {"password password at every start", "Strong. Enter the password at start. Forgotten", "password = WiFi passwords/keys/identity lost."},
    {"eFuse    key in the chip", "Strongest: the key cannot be read out.", "Only this T-Deck can read the files."},
};
}  // namespace

void CryptoUi::onOpen() {
  sel_ = int(sdcrypt::mode());
  armed_ = -1;
  input_ = sdcrypt::locked() && sdcrypt::mode() == sdcrypt::Code ? Unlock : None;
  buf_[0] = 0;
}

void CryptoUi::note(const char* t) {
  snprintf(note_, sizeof(note_), "%s", t);
  note_ms_ = millis();
}

void CryptoUi::view(PanelView& v, int) {
  last_draw_ms_ = millis();
  v.clear();
  snprintf(v.status, sizeof(v.status), "SD encryption: %s", sdcrypt::status());
  v.status_fg = sdcrypt::locked() ? color::Red : color::White;
  if (sdcrypt::locked() && sdcrypt::mode() == sdcrypt::Code) {
    v.add(PanelRow::Info, color::White, "WiFi passwords, channel keys and the MeshCore");
    v.add(PanelRow::Info, color::White, "identity are encrypted with a password.");
    v.add(PanelRow::Info, color::Yellow, "Type the password and press Enter.");
    v.add(PanelRow::Blank, color::Gray, "");
    v.add(PanelRow::Info, color::Gray, "The radio runs meanwhile; MeshCore and WiFi");
    v.add(PanelRow::Info, color::Gray, "start when the password is entered.");
  } else if (sdcrypt::locked()) {
    v.add(PanelRow::Info, color::Red, "No eFuse key in this chip:");
    v.add(PanelRow::Info, color::White, "the secret files cannot be read here.");
    v.add(PanelRow::Blank, color::Gray, "");
    v.add(PanelRow::Info, color::Gray, "Use the SD card in the right T-Deck,");
    v.add(PanelRow::Info, color::Gray, "or reset DualMesh (R + JA, USB).");
  } else {
    const int kb = sdcrypt::efuseKeyBlock();
    if (kb >= 0) snprintf(v.status2, sizeof(v.status2), "eFuse: key exists (block %d) and can be used", kb);
    else snprintf(v.status2, sizeof(v.status2), "eFuse: no key, %d free slots", sdcrypt::efuseFreeBlocks());
    static const char* const kNames[4] = {"Off", "Chip ID", "Password", "eFuse"};
    static const char* const kWhat[4] = {"plain text", "locked to this T-Deck", "password at every start",
                                         "key in the chip"};
    for (int i = 0; i < 4; ++i) {
      const bool cur = i == int(sdcrypt::mode());
      char lab[32];
      snprintf(lab, sizeof(lab), "%s%s", cur ? LV_SYMBOL_OK " " : "", kNames[i]);
      PanelRow* r = v.add(PanelRow::Item, cur ? color::Green : color::White, lab, color::Gray, "%s", kWhat[i]);
      if (r && i == sel_ && input_ == None) {
        r->sel = true;
        r->confirm = armed_ == i && millis() - armed_ms_ < 4000;
      }
    }
    v.add(PanelRow::Blank, color::Gray, "");
    v.add(PanelRow::Info, color::White, kOpts[sel_].d1);
    v.add(PanelRow::Info, color::White, kOpts[sel_].d2);
  }
  if (note_[0] && millis() - note_ms_ < 5000) {
    snprintf(v.note, sizeof(v.note), "%s", note_);
    v.note_fg = color::Green;
  } else if (armed_ >= 0 && millis() - armed_ms_ < 4000) {
    snprintf(v.note, sizeof(v.note), "%s",
             armed_ == int(sdcrypt::Efuse) ? "Click again: use the eFuse key" : "Click again to switch");
    v.note_fg = color::Yellow;
  } else if (input_ != None) {
    const char* q = input_ == Unlock ? "Password:" : input_ == NewCode ? "New password (at least 4 chars):"
                  : input_ == RepeatCode ? "Repeat the password:" : "IRREVERSIBLE! Type USE EFUSE and press Enter:";
    snprintf(v.note, sizeof(v.note), "%s", q);
    v.note_fg = input_ == Burn ? color::Red : color::Yellow;
  } else if (!sdcrypt::locked()) {
    snprintf(v.note, sizeof(v.note), LV_SYMBOL_OK " = current");
  }
  if (input_ != None) {
    v.input = true;
    const size_t n = strlen(buf_);
    if (input_ == Burn) {
      snprintf(v.input_text, sizeof(v.input_text), "%s_", buf_);
    } else {  // passphrases are shown as stars
      size_t k = 0;
      for (; k < n && k < sizeof(v.input_text) - 2; ++k) v.input_text[k] = '*';
      v.input_text[k++] = '_';
      v.input_text[k] = 0;
    }
  } else {
    snprintf(v.hint, sizeof(v.hint), "Up/down: choose   Click: switch   Backspace: back");
  }
  return;
}

void CryptoUi::tapRow(int i) {
  if (input_ != None || sdcrypt::locked() || i < 0 || i > 3) return;
  if (sel_ != i) armed_ = -1;
  sel_ = i;
  click();
}

void CryptoUi::stepY(int dir) {
  if (input_ != None || sdcrypt::locked()) return;
  sel_ += dir;
  if (sel_ < 0) sel_ = 0;
  if (sel_ > 3) sel_ = 3;
  armed_ = -1;
}

void CryptoUi::finish(sdcrypt::Mode m, const char* code) {
  char err[48];
  if (sdcrypt::change(m, code, err, sizeof(err))) {
    if (on_mode_) on_mode_(m);
    char t[48];
    snprintf(t, sizeof(t), "Switched to %s", sdcrypt::modeName(m));
    note(t);
  } else {
    note(err);
  }
}

void CryptoUi::choose() {
  const sdcrypt::Mode m = sdcrypt::Mode(sel_);
  if (m == sdcrypt::mode()) {
    note("Already chosen");
    return;
  }
  if (m == sdcrypt::Code) {
    input_ = NewCode;
    buf_[0] = 0;
    return;
  }
  if (m == sdcrypt::Efuse && sdcrypt::efuseKeyBlock() < 0) {
    if (sdcrypt::efuseFreeBlocks() <= 0) {
      note("No free eFuse slot");
      return;
    }
    input_ = Burn;
    buf_[0] = 0;
    return;
  }
  if (armed_ == sel_ && millis() - armed_ms_ < 4000) {
    armed_ = -1;
    finish(m, nullptr);
  } else {
    armed_ = sel_;
    armed_ms_ = millis();
  }
}

void CryptoUi::click() {
  if (input_ != None) {
    key('\r');
    return;
  }
  if (sdcrypt::locked()) return;
  choose();
}

void CryptoUi::key(char c) {
  const bool enter = c == '\r' || c == '\n';
  const bool bksp = c == 0x08 || c == 0x7F;
  if (input_ == None) {
    if (enter) click();
    else if (bksp) requestClose();
    return;
  }
  const size_t n = strlen(buf_);
  if (bksp) {
    if (n) {
      size_t l = n;
      do {
        --l;
      } while (l && (uint8_t(buf_[l]) & 0xC0) == 0x80);
      buf_[l] = 0;
    } else if (input_ == Unlock) {
      requestClose();  // can be opened again from Settings > System > SD encryption
    } else {
      input_ = None;
    }
    return;
  }
  if (!enter) {
    if (uint8_t(c) >= 0x20 && n + 1 < sizeof(buf_)) {
      buf_[n] = c;
      buf_[n + 1] = 0;
    }
    return;
  }
  switch (input_) {
    case Unlock:
      if (sdcrypt::unlock(buf_)) {
        input_ = None;
        note("Unlocked");
        if (on_unlocked_) on_unlocked_();
        requestClose();
      } else {
        note("Wrong password");
      }
      break;
    case NewCode:
      if (n < 4) {
        note("At least 4 characters");
        return;
      }
      snprintf(first_, sizeof(first_), "%s", buf_);
      input_ = RepeatCode;
      break;
    case RepeatCode:
      input_ = None;
      if (strcmp(first_, buf_) != 0) note("The passphrases differ");
      else finish(sdcrypt::Code, buf_);
      memset(first_, 0, sizeof(first_));
      break;
    case Burn:
      input_ = None;
      if (!confirmed(buf_)) {
        note("Cancelled (not USE EFUSE)");
      } else if (sdcrypt::efuseBurnNew() < 0) {
        note("eFuse burning failed");
      } else {
        finish(sdcrypt::Efuse, nullptr);
      }
      break;
    default:
      break;
  }
  memset(buf_, 0, sizeof(buf_));
}

}  // namespace dm
