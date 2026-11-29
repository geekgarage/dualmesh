// SPDX-License-Identifier: MIT
// DualMesh – log to both USB (Serial) and the SD card.
//
// Everything the firmware writes with DLOG.printf/println goes to Serial as before and
// is collected at the same time in a ring buffer in PSRAM. loop() calls flush(), which at most every
// 30 s (or when the buffer is nearly full) writes the buffer in one piece to
// /sd/dualmesh/logs/NNNN.log. One file per boot (NNNN counts up), a new file after
// 4 MB, and the oldest are deleted when there are more than kMaxFiles. Every line in the file
// starts with the uptime (HH:MM:SS.mmm), so the log can be read without a PC connected.
//
// Rare, combined writes: the SD card shares the SPI bus with the radio.
// Without an SD card everything works; the buffer just wraps around.
// Power off: at most the last ~30 s are missing from the file.
//
// Thread safety: write() may be called from all tasks (short critical section);
// begin()/flush() only from the loop() task.
#pragma once
#include <Print.h>

#include <cstddef>
#include <cstdint>

#include "freertos/FreeRTOS.h"

namespace dm {

class SdLog : public Print {
 public:
  SdLog();
  size_t write(uint8_t c) override;
  size_t write(const uint8_t* buf, size_t n) override;

  // Debug log (Settings > System > "Debug log", `debug_log`, default off since 0.1.8): dbg()/dbgln()
  // write only when it is on. The minimal log (off) has boot, events, errors and a status line every
  // 10 min; debug adds the statistics every 10 s, every received packet, message texts and positions.
  void setDebug(bool on) { debug_ = on; }
  bool debug() const { return debug_; }
  void dbg(const char* fmt, ...) __attribute__((format(printf, 2, 3)));
  void dbgln(const char* s) {
    if (debug_) println(s);
  }

  // Called when the SD card is mounted: finds the next file number and cleans up.
  void begin(bool sd_ok);
  // Writes the buffer to SD if interval_ms has passed, or force.
  void flush(bool force = false);
  bool active() const { return sd_ok_; }
  // Sends the log files raw over Serial (for tools/fetch_logs.py and the bug report page):
  // "=== DMLOG-FILE <name> <bytes> ===" + contents for each, at the end "=== DMLOG-END <n> files ===".
  // (Before 0.1.8: DMLOG-FIL and DMLOG-SLUT <n> filer; the bug report page and fetch_logs.py read both.)
  // newest > 0: only the newest files (e.g. 3: this boot and the two before).
  void dumpToSerial(int newest = 0);
  const char* fileName() const { return path_; }
  int fileNo() const { return file_no_; }
  uint32_t droppedBytes() const { return dropped_; }
  uint32_t writtenBytes() const { return written_; }
  // Longest single SD step (open/chunk/fsync) since the last call (us) and when it
  // started (millis).
  // Resets. Used to find the cause of long radio pauses (shared SPI bus).
  uint32_t takeSlowestFlush(uint32_t& at_ms);
  // Deletes all log files (also the current one) and starts over with 0000.log.
  // Returns the number of deleted files (-1 without SD).
  int clearAll();

 private:
  static constexpr size_t kBuf = 64 * 1024;
  static constexpr size_t kFlushAt = 16 * 1024;
  static constexpr uint32_t kIntervalMs = 30000;
  static constexpr uint32_t kMaxFileBytes = 4u * 1024 * 1024;
  static constexpr int kMaxFiles = 100;

  void put(uint8_t c);  // requires the lock
  void openNext();
  void cleanup();

  uint8_t* buf_ = nullptr;
  size_t head_ = 0, len_ = 0;  // ringbuffer
  bool line_start_ = true;
  bool sd_ok_ = false;
  volatile bool debug_ = false;
  volatile bool mute_serial_ = false;  // under dumpToSerial()
  int file_no_ = 0;
  uint32_t file_bytes_ = 0;
  uint32_t last_flush_ms_ = 0;
  uint32_t dropped_ = 0, written_ = 0;
  uint32_t slow_us_ = 0, slow_at_ms_ = 0;
  char path_[48] = "";
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
};

extern SdLog DLOG;

}  // namespace dm
