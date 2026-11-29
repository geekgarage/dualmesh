// SPDX-License-Identifier: MIT
#include "storage/sd_log.h"

#include <Arduino.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "esp_heap_caps.h"
#include "esp_timer.h"

namespace dm {

SdLog DLOG;

namespace {
constexpr const char* kDir = "/sd/dualmesh/logs";
uint8_t* g_out = nullptr;  // copy of the buffer, written without the lock

int fileNumber(const char* name) {
  // "NNNN.log" -> NNNN, otherwise -1
  char* end = nullptr;
  const long n = std::strtol(name, &end, 10);
  return (end != name && std::strcmp(end, ".log") == 0 && n >= 0) ? int(n) : -1;
}
}  // namespace

SdLog::SdLog() {}

void SdLog::put(uint8_t c) {
  const size_t pos = (head_ + len_) % kBuf;
  buf_[pos] = c;
  if (len_ < kBuf) {
    ++len_;
  } else {  // full: the oldest byte is overwritten
    head_ = (head_ + 1) % kBuf;
    ++dropped_;
  }
}

size_t SdLog::write(uint8_t c) { return write(&c, 1); }

void SdLog::dbg(const char* fmt, ...) {
  if (!debug_) return;
  char small[192];
  va_list ap;
  va_start(ap, fmt);
  const int n = vsnprintf(small, sizeof(small), fmt, ap);
  va_end(ap);
  if (n < 0) return;
  if (size_t(n) < sizeof(small)) {
    write(reinterpret_cast<const uint8_t*>(small), size_t(n));
    return;
  }
  char* big = static_cast<char*>(malloc(size_t(n) + 1));  // long lines ([STAT], [DIAG])
  if (!big) return;
  va_start(ap, fmt);
  vsnprintf(big, size_t(n) + 1, fmt, ap);
  va_end(ap);
  write(reinterpret_cast<const uint8_t*>(big), size_t(n));
  free(big);
}

size_t SdLog::write(const uint8_t* data, size_t n) {
  if (!mute_serial_) Serial.write(data, n);
  if (!buf_) {
    // First call (static construction is too early for PSRAM allocation).
    void* p = heap_caps_malloc(kBuf, MALLOC_CAP_SPIRAM);
    if (!p) return n;
    buf_ = static_cast<uint8_t*>(p);
  }
  const uint32_t ms = millis();
  char stamp[16];
  const uint32_t s = ms / 1000;
  const int sl = std::snprintf(stamp, sizeof(stamp), "%02lu:%02lu:%02lu.%03lu ",
                               (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60),
                               (unsigned long)(s % 60), (unsigned long)(ms % 1000));
  portENTER_CRITICAL(&mux_);
  for (size_t i = 0; i < n; ++i) {
    const uint8_t c = data[i];
    if (c == '\r') continue;  // the file uses only \n
    if (line_start_) {
      if (c == '\n') {
        put(c);
        continue;  // empty lines without a timestamp
      }
      for (int k = 0; k < sl; ++k) put(uint8_t(stamp[k]));
      line_start_ = false;
    }
    put(c);
    if (c == '\n') line_start_ = true;
  }
  portEXIT_CRITICAL(&mux_);
  return n;
}

void SdLog::cleanup() {
  DIR* d = opendir(kDir);
  if (!d) return;
  int nums[kMaxFiles + 64];
  int count = 0, total = 0;
  while (dirent* e = readdir(d)) {
    const int n = fileNumber(e->d_name);
    if (n < 0) continue;
    ++total;
    if (count < int(sizeof(nums) / sizeof(nums[0]))) nums[count++] = n;
  }
  closedir(d);
  // Delete the oldest (lowest numbers), so there is room for one new file.
  while (total >= kMaxFiles && count > 0) {
    int lo = 0;
    for (int i = 1; i < count; ++i)
      if (nums[i] < nums[lo]) lo = i;
    char p[48];
    std::snprintf(p, sizeof(p), "%s/%04d.log", kDir, nums[lo]);
    std::remove(p);
    nums[lo] = nums[--count];
    --total;
  }
}

void SdLog::openNext() {
  cleanup();
  std::snprintf(path_, sizeof(path_), "%s/%04d.log", kDir, file_no_);
  file_bytes_ = 0;
}

void SdLog::begin(bool sd_ok) {
  sd_ok_ = false;
  if (!sd_ok) return;
  mkdir("/sd/dualmesh", 0775);
  mkdir(kDir, 0775);
  DIR* d = opendir(kDir);
  if (!d) return;
  int max_no = -1;
  while (dirent* e = readdir(d)) {
    const int n = fileNumber(e->d_name);
    if (n > max_no) max_no = n;
  }
  closedir(d);
  if (!g_out) g_out = static_cast<uint8_t*>(heap_caps_malloc(kBuf, MALLOC_CAP_SPIRAM));
  if (!g_out) return;
  file_no_ = (max_no + 1) % 10000;
  openNext();
  sd_ok_ = true;
  // Create the file and write the boot lines now, before the radio runs: the first
  // write to a new file (directory entry + first cluster) measured 37-149 ms and gave
  // equally long gaps in radio listening when it happened 30 s after boot.
  flush(true);
}

int SdLog::clearAll() {
  if (!sd_ok_) return -1;
  flush(true);  // empty the buffer first, so nothing old lands in the new file
  DIR* d = opendir(kDir);
  if (!d) return -1;
  char names[kMaxFiles + 8][16];
  int n = 0;
  while (dirent* e = readdir(d))
    if (fileNumber(e->d_name) >= 0 && n < kMaxFiles + 8)
      std::snprintf(names[n++], sizeof(names[0]), "%s", e->d_name);
  closedir(d);
  int removed = 0;
  char p[64];
  for (int i = 0; i < n; ++i) {
    std::snprintf(p, sizeof(p), "%s/%s", kDir, names[i]);
    if (std::remove(p) == 0) ++removed;
    vTaskDelay(1);  // delt SPI-bus
  }
  file_no_ = 0;
  openNext();
  return removed;
}

uint32_t SdLog::takeSlowestFlush(uint32_t& at_ms) {
  const uint32_t us = slow_us_;
  at_ms = slow_at_ms_;
  slow_us_ = 0;
  return us;
}

void SdLog::flush(bool force) {
  if (!sd_ok_ || !buf_) return;
  const uint32_t now = millis();
  if (!force && len_ < kFlushAt && now - last_flush_ms_ < kIntervalMs) return;
  last_flush_ms_ = now;
  // Swap buffers under the lock (O(1)); write the old one without the lock.
  portENTER_CRITICAL(&mux_);
  uint8_t* full = buf_;
  const size_t head = head_, n = len_;
  buf_ = g_out;
  head_ = 0;
  len_ = 0;
  g_out = full;
  portEXIT_CRITICAL(&mux_);
  if (n == 0) return;
  if (file_bytes_ >= kMaxFileBytes) {
    file_no_ = (file_no_ + 1) % 10000;
    openNext();
  }
  // Measured: the longest single step (open / one chunk / fsync+close), i.e. how long
  // the bus was busy at most in one stretch – not the pauses between the chunks.
  uint32_t step_max = 0, step_at = now;
  int64_t t0 = esp_timer_get_time();
  auto step = [&]() {
    const int64_t t1 = esp_timer_get_time();
    const uint32_t dt = uint32_t(t1 - t0);
    if (dt > step_max) {
      step_max = dt;
      step_at = uint32_t(t0 / 1000);
    }
    t0 = t1;
  };
  FILE* f = std::fopen(path_, "a");
  step();
  if (!f) {
    dropped_ += n;
    return;
  }
  // Write in chunks of 512 B with a short pause in between: the SD card shares the SPI bus with
  // the radio, and one long write holds the bus, so a profile switch can wait
  // > 100 ms. With small chunks the radio task gets its turn between each.
  setvbuf(f, nullptr, _IONBF, 0);
  constexpr size_t kChunk = 512;
  size_t w = 0;
  for (size_t done = 0; done < n;) {
    const size_t pos = (head + done) % kBuf;
    size_t c = n - done;
    if (c > kChunk) c = kChunk;
    if (pos + c > kBuf) c = kBuf - pos;  // the ring buffer wraps around
    const size_t k = std::fwrite(g_out + pos, 1, c, f);
    step();
    w += k;
    done += c;
    if (k != c) break;
    if (done < n) {
      vTaskDelay(1);
      t0 = esp_timer_get_time();
    }
  }
  fsync(fileno(f));
  std::fclose(f);
  step();
  if (step_max > slow_us_) {
    slow_us_ = step_max;
    slow_at_ms_ = step_at;
  }
  file_bytes_ += w;
  written_ += w;
  if (w != n) dropped_ += n - w;
}

}  // namespace dm

namespace dm {

void SdLog::dumpToSerial(int newest) {
  flush(true);
  DIR* d = sd_ok_ ? opendir(kDir) : nullptr;
  int nums[kMaxFiles + 64];
  int count = 0;
  if (d) {
    while (dirent* e = readdir(d)) {
      const int n = fileNumber(e->d_name);
      if (n >= 0 && count < int(sizeof(nums) / sizeof(nums[0]))) nums[count++] = n;
    }
    closedir(d);
  }
  // Oldest first.
  for (int i = 1; i < count; ++i)
    for (int j = i; j > 0 && nums[j] < nums[j - 1]; --j) {
      const int t = nums[j];
      nums[j] = nums[j - 1];
      nums[j - 1] = t;
    }
  mute_serial_ = true;  // other log output must not mix into the dump
  static uint8_t chunk[2048];
  const int first = (newest > 0 && count > newest) ? count - newest : 0;
  for (int i = first; i < count; ++i) {
    char p[48];
    std::snprintf(p, sizeof(p), "%s/%04d.log", kDir, nums[i]);
    struct stat st;
    if (stat(p, &st) != 0) continue;
    FILE* f = std::fopen(p, "r");
    if (!f) continue;
    Serial.printf("\n=== DMLOG-FILE %04d.log %ld ===\n", nums[i], long(st.st_size));
    size_t r;
    while ((r = std::fread(chunk, 1, sizeof(chunk), f)) > 0) Serial.write(chunk, r);
    std::fclose(f);
  }
  Serial.printf("\n=== DMLOG-END %d files ===\n", count - first);
  mute_serial_ = false;
}

}  // namespace dm
