// SPDX-License-Identifier: MIT
// DualMesh – WiFi (station): status, scanning, saved networks, hidden networks and
// time from NTP.
//
// Saved networks are on SD in /sd/dualmesh/wifi.txt (secret: "ssid<TAB>password<TAB>hidden"
// per line, the last connected at the top), not in the internal NVS (WiFi.persistent(false)).
// If WiFi is on (at boot, when WiFi is turned on, or when the connection is lost), the
// last connected network is tried directly first, then the strongest saved network
// nearby (hidden ones are tried directly): at most 6 attempts with 10 s in between, then it stops
// (the user's requirement 15 and 17 Nov 2026). If an attempt fails, the reason is in
// lastError() (wrong password, network not found, no IP ...). Scan/connect on the WiFi screen
// always works.
// Time: when connected, the time is fetched with SNTP (configTzTime) and set in the
// shared clock (wallclock, source NTP).
//
// Note: a WiFi beacon only has the router's uptime (TSF in µs), not a time of day,
// so the time cannot be read from networks we are not connected to.
// Runs in the loop() task.
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {

class SdStore;

class WifiMgr {
 public:
  enum class State : uint8_t { Off, Idle, Connecting, Connected, Failed };
  struct Net {
    char ssid[33];
    int8_t rssi;
    uint8_t channel;
    bool secure;
    bool known;
  };
  struct Known {
    char ssid[33];
    char pass[65];
    bool hidden;
  };

  void begin(SdStore* store);
  void tick();
  // Turn on/off; persist = save in settings.ini (wifi_enabled).
  void setEnabled(bool on, bool persist);
  bool enabled() const { return enabled_; }
  void applySettings();  // wifi_ntp / ntp_server / timezone from settings.ini

  void startScan();
  bool scanning() const { return scanning_; }
  int netCount() const { return n_nets_; }
  const Net& net(int i) const { return nets_[i]; }
  uint32_t version() const { return version_; }  // changes on a new scan/status

  // Connect (and remember the network if remember - but only when the connection has succeeded).
  // hidden = the network does not broadcast its SSID.
  void connect(const char* ssid, const char* pass, bool hidden, bool remember);
  void disconnect();
  bool forget(const char* ssid);
  int knownCount() const { return n_known_; }
  const Known& known(int i) const { return known_[i]; }
  int findKnown(const char* ssid) const;

  State state() const { return state_; }
  const char* stateText() const;
  const char* ssid() const { return cur_ssid_; }
  int rssi() const;
  void ipText(char* out, int n) const;
  uint32_t lastNtpMs() const { return ntp_ms_; }  // millis() at the latest NTP sync (0 = never)
  // Why the latest attempt failed (at most 40 characters; empty = no error).
  const char* lastError() const { return err_; }

 private:
  void rememberLast(const char* ssid);  // move the connected network to the top of wifi.txt
  void failReason(char* out, size_t n) const;
  char err_[48] = "";
  void storePending();
  Known pending_ = {};        // network that is saved when the connection succeeds
  bool pending_save_ = false;
  bool try_last_ = false;  // next auto attempt: the last connected network directly
  void load();
  bool save();
  bool autoConnect();  // false = no saved network to try
  void startNtp();

  SdStore* store_ = nullptr;
  bool enabled_ = false, ntp_on_ = true, ntp_started_ = false;
  char ntp_server_[48] = "pool.ntp.org";
  State state_ = State::Off;
  bool scanning_ = false, scan_for_auto_ = false;
  static constexpr int kMaxNets = 24, kMaxKnown = 8;
  Net nets_[kMaxNets] = {};
  int n_nets_ = 0;
  Known known_[kMaxKnown] = {};
  int n_known_ = 0;
  char cur_ssid_[33] = "";
  uint32_t scan_start_ms_ = 0;
  uint32_t connect_ms_ = 0, next_auto_ms_ = 0, ntp_ms_ = 0, version_ = 1;
  static constexpr int kAutoTries = 6;
  static constexpr uint32_t kAutoGapMs = 10000;
  int auto_left_ = 0;  // automatic attempts left
  bool auto_conn_ = false;  // the running connection is an auto attempt
  void autoFailed(const char* why);
  int hidden_try_ = 0;  // next hidden network to try on auto connect
};

}  // namespace dm
