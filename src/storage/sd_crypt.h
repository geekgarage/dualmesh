// SPDX-License-Identifier: MIT
// DualMesh – encryption of secret files on the SD card (the user's wish 15 Nov 2026):
//   /sd/dualmesh/wifi.txt                 WiFi passwords
//   /sd/dualmesh/meshcore/identity.txt    MeshCore's private key
//   /sd/dualmesh/meshcore/channels.txt    MeshCore channel keys
//   /sd/dualmesh/meshtastic/channels.txt  Meshtastic channel keys (PSK)
//
// The user chooses the key's source (Settings > System > SD encryption, `sd_crypto`):
//   off        – plain text
//   chip-id    – key derived from the chip's unique ID (eFuse OPTIONAL_UNIQUE_ID + MAC).
//                Protects a lost SD card; not against whoever has the T-Deck itself.
//   passphrase – key derived from a passphrase typed at every boot (PBKDF2-HMAC-SHA256
//                with salt). Until it is typed, the secret files are locked.
//   efuse      – key = HMAC from an eFuse key (purpose HMAC_UP), which software cannot
//                read. If such a key already exists, it is offered; otherwise a new one can
//                be burned (IRREVERSIBLE, uses one of the chip's 6 key slots).
// No key is stored on SD or in the internal NVS. crypto.txt (not secret) only has
// the salt and a check value for the passphrase mode.
//
// File format: "DMC1" + mode (1 byte) + IV (12) + AES-256-GCM encrypted contents + tag (16).
// Files without "DMC1" are read as plain text (old files) and encrypted at the next write.
// A file that cannot be decrypted (wrong key, other card/T-Deck) is NEVER overwritten.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace dm {
namespace sdcrypt {

enum Mode : uint8_t { Off = 0, Chip = 1, Code = 2, Efuse = 3 };

const char* modeName(Mode m);  // "off", "chip-id", "passphrase", "efuse" (stored in settings.ini)
bool modeFromName(const char* s, Mode& out);

// Boot (after SD is mounted). Passphrase mode: locked until unlock() succeeds.
// efuse mode without a key in the chip: locked (the files cannot be read here).
void init(Mode m);
Mode mode();
bool locked();
bool unlock(const char* code);
const char* status();  // short text for screen/log

// efuse: existing HMAC_UP key (block 0-5) or -1; number of free key slots.
int efuseKeyBlock();
int efuseFreeBlocks();
// Burns a new random HMAC_UP key. IRREVERSIBLE. Returns the block or -1.
int efuseBurnNew();

// Change mode: reads all secret files with the current key and writes them
// with the new one. code is used only for Code. false + err on error (nothing changed).
bool change(Mode m, const char* code, char* err, size_t err_n);

// Read: decrypted (or plain) file as FILE* (fmemopen); nullptr if it is
// missing or cannot be decrypted. Close with closeRead().
FILE* openRead(const char* path);
void closeRead(FILE* f);
// Write: memory stream; commit() encrypts and writes atomically (path.tmp -> path).
FILE* openWrite();
bool commit(FILE* f, const char* path);
// The file exists but could not be decrypted during this boot.
bool unreadable(const char* path);
// The user replaces the file deliberately (profile import): may be overwritten again.
void clearUnreadable(const char* path);
// Key from a passphrase/password – also for profile export. kdf 1 = old (SHA-256 x
// 10000, only to read old files), 2 = PBKDF2-HMAC-SHA256 with kPbkdf2Rounds rounds.
constexpr int kKdfOld = 1, kKdfPbkdf2 = 2;
constexpr uint32_t kPbkdf2Rounds = 30000;  // about 1.9 s on the ESP32-S3 (100,000 took 6.2 s)
void deriveKey(const char* code, const uint8_t salt[16], uint8_t out[32], int kdf = kKdfPbkdf2);
// Overwrite a file with zeros and delete it (so old secrets cannot be recovered from
// the card's sectors; the SD card's own wear leveling may still have a copy, though).
void shred(const char* path);
// PBKDF2: our fast version against mbedtls (used in the profile self-test). true = equal.
bool pbkdfSelfTest();

}  // namespace sdcrypt
}  // namespace dm
