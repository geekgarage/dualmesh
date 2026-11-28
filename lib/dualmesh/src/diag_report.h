// SPDX-License-Identifier: MIT
// DualMesh – bug report: crash summary and a pre-filled GitHub issue link (shown as a QR code).
//
// Hardware-independent (no Arduino/ESP-IDF), so it can be tested on a PC (host/tests/test_report.cpp).
// The crash data itself is read by src/diag/crash_info.* from ESP-IDF's core dump in flash.
//
// Privacy: the link contains ONLY the firmware version, boot reason and crash addresses (PC,
// backtrace, ELF hash). No names, keys, positions or messages. The full log goes through the web
// page docs/rapport/, which cleans it on the user's own computer.
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {
namespace diag {

struct CrashSummary {
  bool present = false;
  char task[16] = "";       // the task that crashed (e.g. loopTask)
  uint32_t pc = 0;          // program counter at the crash
  uint32_t cause = 0;       // Xtensa EXCCAUSE
  uint32_t vaddr = 0;       // the address that was accessed (EXCVADDR)
  uint32_t bt[16] = {};     // backtrace (PCs), newest first
  uint8_t depth = 0;
  bool corrupted = false;   // the backtrace stopped at a corrupted stack
  char elf[17] = "";        // the first 16 hex characters of the crashed build's ELF SHA-256
};

// The name of an Xtensa exception as ESP-IDF prints it (e.g. "LoadProhibited").
const char* causeName(uint32_t cause);

// "LoadProhibited in loopTask, PC 0x4200abcd, address 0x00000000"
size_t formatCrashLine(const CrashSummary& c, char* out, size_t n);

// Backtrace. decoder = true: "0x4200abcd:0x00000000 ..." (esp32_exception_decoder in the
// PlatformIO monitor understands this format); otherwise only the addresses "0x4200abcd 0x42001234 ...".
size_t formatBacktrace(const CrashSummary& c, char* out, size_t n, bool decoder, int max_frames = 16);

struct ReportInfo {
  const char* fw_version = "";   // DM_FW_VERSION
  const char* git_rev = "";      // DM_GIT_REV
  const char* board = "";        // e.g. "T-Deck Plus"
  const char* reset_reason = ""; // short ASCII code for this boot, e.g. "PANIC"
  const CrashSummary* crash = nullptr;
};

// Builds <repo_url>/issues/new?template=bug_report.yml&version=...&boot=...&crash=...
// The field ids match .github/ISSUE_TEMPLATE/bug_report.yml. If the link is longer than max_len,
// backtrace addresses are removed from the end until it fits. Returns the length (0 = did not
// fit). max_len 287 = QR version 12 with medium error correction (LVGL's lv_qrcode), which at
// 3 px per module gives a 195 px code that can be scanned from the T-Deck's screen.
size_t buildIssueUrl(const char* repo_url, const ReportInfo& info, char* out, size_t n,
                     size_t max_len = 287);

// Percent-encoding for a URL query (everything except A-Z a-z 0-9 - _ . ~ is encoded).
size_t urlEncode(const char* in, char* out, size_t n);

}  // namespace diag
}  // namespace dm
