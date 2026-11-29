// SPDX-License-Identifier: MIT
// DualMesh – export/import of the profile, so it can be moved to a new device
// (the user's wish 15 Nov 2026; Settings > Profile).
//
// The profile = the MeshCore identity (private key), name and short name, MeshCore channels,
// MeshCore contacts, Meshtastic channels and WiFi networks. It is written as one file,
// encrypted with a password the user chooses (AES-256-GCM, key = PBKDF2-HMAC-SHA256
// with salt), because the chip-id/efuse key only works on the old device.
//   File: "DMX1" + salt (16) + IV (12) + encrypted contents + tag (16).
//   Saved in /sd/dualmesh/eksport/<name>-<date>.dmp. Import finds *.dmp there and in
//   the SD card's root (so a file can be put on the card from a PC).
// After an export the old device gets a NEW profile (the user's requirement 15 Nov 2026), so the
// same identity does not end up on two devices by mistake: retireIdentity() deletes
// the identity and the names; at the next boot a new key pair and default name are made.
// Channels, contacts and WiFi networks stay on the device.
// Import replaces the current files (they are written with the current SD encryption) and
// the names in settings.ini; then the T-Deck must restart.
#pragma once
#include <cstddef>

namespace dm {

class SdStore;

namespace profile_io {

struct Info {
  char name[32] = "";
  char short_name[8] = "";
  bool identity = false;
  int files = 0;
  int wifi = 0;  // number of WiFi networks
};

bool exportTo(SdStore* store, const char* password, char* out_path, size_t n, char* err, size_t en);
int listFiles(char (*out)[96], int max);
// Old device after export: delete the identity and the names (requires a restart).
bool retireIdentity(SdStore* store);
// Decrypt and read the contents (without writing anything).
bool peek(const char* path, const char* password, Info& info, char* err, size_t en);
// Write the profile. Requires a restart afterwards.
bool importFrom(SdStore* store, const char* path, const char* password, Info& info, char* err,
                size_t en);

}  // namespace profile_io
}  // namespace dm
