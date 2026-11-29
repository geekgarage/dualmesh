// SPDX-License-Identifier: MIT
// DualMesh – GPS (T-Deck Plus: u-blox MIA-M10Q or L76K on UART, GPIO 43/44).
//
// Reads NMEA (RMC + GGA from all systems: GP/GN/GL/GA/GB) with our own small
// parser. The baud rate and the pins' direction are found automatically (38400, 9600, 115200;
// RX 44/TX 43 and vice versa) until valid sentences with checksum arrive.
// The time from RMC (status A) is set in the shared clock (wallclock, source GPS).
// The position is used only for what the user has turned on (sharing is off by
// default) and for SOS.
// Runs in the loop() task.
#pragma once
#include <cstdint>

namespace dm {

struct GpsFix {
  bool valid = false;       // the latest RMC/GGA had a fix
  int32_t lat_e7 = 0, lon_e7 = 0;  // grader x 1e7
  int32_t alt_dm = 0;       // altitude above sea level, decimeters
  uint8_t sats = 0;
  uint16_t hdop_x10 = 0;
  uint16_t speed_kmh_x10 = 0;
  uint16_t course_x10 = 0;
  uint32_t fix_ms = 0;      // millis() of the last valid position (0 = never)
  uint32_t unix = 0;        // UTC from the latest valid RMC
};

class Gps {
 public:
  enum class State : uint8_t { Off, Searching, NoFix, Fix };
  void begin(bool enabled, bool set_time);
  void setEnabled(bool on);
  void setTimeSync(bool on) { set_time_ = on; }
  bool enabled() const { return enabled_; }
  // Power save: the module asleep (u-blox UBX-RXM-PMREQ, backup; satellite data is kept) and woken
  // again by activity on UART. The latest position is kept (lastPosition gets older).
  void setSleep(bool sleep);
  bool sleeping() const { return sleep_; }
  // Turned off with setEnabled(false), the sleep command is also sent (before, we only closed the port).
  void tick();
  State state() const;
  const char* stateText() const;
  const GpsFix& fix() const { return fix_; }
  // Latest known position (also old). age_s = seconds since. false = none.
  bool lastPosition(int32_t& lat_e7, int32_t& lon_e7, int32_t& alt_m, uint32_t& age_s) const;
  uint32_t sentences() const { return ok_; }
  uint32_t badChecksums() const { return bad_; }
  uint32_t baud() const { return found_ ? kBauds[baud_i_] : 0; }
  uint8_t satsInView() const { return sats_view_; }

 private:
  static constexpr uint32_t kBauds[3] = {38400, 9600, 115200};
  void openPort();
  void handle(char* s);
  void parseRmc(char** f, int n);
  void parseGga(char** f, int n);

  void sendPmreq();  // UBX-RXM-PMREQ: backup until something arrives on UART
  void wake();
  bool enabled_ = false, set_time_ = true, found_ = false, sleep_ = false;
  uint32_t sleep_bytes_ = 0, sleep_ms_ = 0, wake_ms_ = 0;  // sleep statistics; wake_ms_ = 0: nothing woken
  int baud_i_ = 0;
  bool swap_ = false;
  uint32_t open_ms_ = 0, last_ok_ms_ = 0, last_time_set_ms_ = 0;
  char buf_[100];
  int len_ = 0;
  uint32_t ok_ = 0, bad_ = 0;
  uint8_t sats_view_ = 0;
  GpsFix fix_;
};

}  // namespace dm
