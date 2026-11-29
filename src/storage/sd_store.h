// SPDX-License-Identifier: MIT
// DualMesh – settings and data on the microSD card.
//
// Everything that must survive a restart is on the SD card (not in the internal
// NVS): settings, learned radio values and messages, contacts and
// map tiles. Code and "hot" data stay in flash/RAM: the SD card is slower
// and shares the SPI bus with the radio.
//
// All DualMesh files are under /dualmesh/ on the card. Other files (e.g. a
// launcher's firmware files) are never touched; "reset" deletes only /dualmesh/.
//
// File format: /sd/dualmesh/settings.ini, one "key=value" per line, '#' is a
// comment. Readable and editable on a PC. Saved atomically (tmp file + .bak),
// so a power failure in the middle of a write never leaves a broken file.
//
// Thread safety: begin() is called in setup() before the radio task starts; after that
// the rest is used only from the loop() task.
#pragma once
#include <cstddef>
#include <cstdint>

#include "driver/spi_common.h"

namespace dm {

enum class SdState : uint8_t {
  NotStarted,
  NoCard,       // no card (or it does not answer)
  Ready,        // FAT mounted, DualMesh can save
  Unsupported,  // the card has a file system we cannot read (exFAT, NTFS, ...): ask before formatting
  Error,
};

class SdStore {
 public:
  // Mounts the card on an already initialized SPI bus. A completely empty card
  // (no boot signature) is formatted automatically as FAT: there is nothing to lose.
  // A card with an unknown file system is NEVER formatted without formatCard().
  SdState begin(spi_host_device_t host, int cs_pin, int max_khz = 20000);
  SdState state() const { return state_; }
  bool mounted() const { return state_ == SdState::Ready; }
  const char* status() const;             // short text for screen/log
  const char* foundFs() const { return fs_name_; }  // e.g. "exFAT" on Unsupported
  bool autoFormatted() const { return auto_formatted_; }
  int lastError() const { return last_err_; }  // esp_err_t from the last error (diagnosis)
  const char* diag() const { return diag_; }   // e.g. MBR/boot sector on an unknown format

  // Formats the WHOLE card as FAT (erases everything). Only after the user's
  // explicit confirmation (serial monitor or the menu).
  bool formatCard();

  // Deletes only DualMesh's own data (/dualmesh/) and forgets the settings in
  // RAM. Everything else on the card (launcher, other firmwares) stays untouched, and
  // exported profiles (/dualmesh/eksport/) and map packs are kept.
  bool resetDualMesh();

  bool load();  // reads settings.ini (or .bak if it is missing); old Danish values are converted
  void migrateValues();
  bool save();  // writes only if something has changed

  const char* get(const char* key) const;
  long getInt(const char* key, long def) const;
  void set(const char* key, const char* value);
  void setInt(const char* key, long value);
  bool dirty() const { return dirty_; }
  // All entries (settings + learned radio values), e.g. for the settings dump in the debug log.
  size_t count() const { return n_; }
  const char* keyAt(size_t i) const { return i < n_ ? e_[i].key : ""; }
  const char* valueAt(size_t i) const { return i < n_ ? e_[i].val : ""; }

 private:
  // At most kMax keys (settings + learned radio values); 64 was too few (17 Nov 2026: new
  // keys were silently dropped). Kept in PSRAM.
  static constexpr size_t kMax = 192, kKey = 48, kVal = 128;  // e.g. the test message's text
  struct Entry { char key[kKey]; char val[kVal]; };
  int find(const char* key) const;
  bool parse(const char* path);
  bool mount(bool format_if_unreadable);
  void probe();  // reads sector 0 when FAT mounting fails
  void classifyVbr(const uint8_t* vbr);

  Entry* e_ = nullptr;  // PSRAM, kMax entries
  bool ensure();
  size_t n_ = 0;
  bool dirty_ = false, auto_formatted_ = false;
  SdState state_ = SdState::NotStarted;
  const char* fs_name_ = "";
  spi_host_device_t host_ = SPI2_HOST;
  int cs_ = -1, khz_ = 20000;
  void* card_ = nullptr;  // sdmmc_card_t*
  int last_err_ = 0;
  char diag_[128] = "";
};

}  // namespace dm
