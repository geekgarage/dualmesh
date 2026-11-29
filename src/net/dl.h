// SPDX-License-Identifier: MIT
// DualMesh – downloading over HTTPS from GitHub (and others): catalogs, keyboard layouts, language files,
// map packs and firmware updates. One download at a time in its own task (TLS and SD take time,
// the loop task must not wait). Redirects are followed (GitHub's release files are on another
// domain). Large files are downloaded to <path>.part and resumed with Range after an interruption; only
// when everything is downloaded is the old file replaced. OTA is written directly to the other app partition and
// checked with SHA-256 before it is selected for the next boot.
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {
namespace dl {

enum class State { Idle, Busy, Done, Failed };

// Known addresses (the repo is public).
constexpr const char* kRaw = "https://raw.githubusercontent.com/geekgarage/dualmesh/main/";
constexpr const char* kLatest = "https://github.com/geekgarage/dualmesh/releases/latest/download/";

// Small text file (catalog, version.txt) into memory (at most 64 KB). Get it with text().
bool startText(const char* url);
// File to the SD card (path = full path under /sd). resume = resume from <path>.part.
// expect = expected size (0 = unknown); too little room on the card is rejected.
// sha256_hex (only without resume): the file is saved only if SHA-256 matches (e.g. firmware for a launcher).
bool startFile(const char* url, const char* path, bool resume, uint64_t expect = 0, const char* sha256_hex = nullptr);
// Firmware update: the image is written to the next app partition; sha256_hex must match.
bool startOta(const char* url, uint32_t size, const char* sha256_hex);

// Done/Failed is reported once (msg = short message to the user); then Idle.
State poll(char* msg, size_t n);
bool busy();
void cancel();
// Progress of the running download: downloaded, total (0 = unknown), bytes per second.
void progress(uint64_t& done, uint64_t& total, uint32_t& bps);
// The text from the latest startText (valid until the next start). Empty on error.
const char* text();
// Free space on the SD card in bytes (0 = unknown).
uint64_t sdFree();

}  // namespace dl
}  // namespace dm
