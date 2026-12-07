// SPDX-License-Identifier: MIT
// DualMesh – MeshCore's companion protocol over BLE, so the official MeshCore app
// can use the T-Deck as a radio. Frame formats and codes are taken from MeshCore's
// examples/companion_radio (v1.18.0, MIT, Copyright (c) 2025 Scott Powell /
// rippleradios.com); the implementation here is our own and covers what the app
// uses day to day:
//   DEVICE_QUERY, APP_START, contacts (get/add/update/remove/reset path),
//   DMs and channel messages (send/receive, queue for the app), channels (get/set),
//   adverts, time (get/set), battery, name, share position, PIN, restart.
// Also: export/import of the identity key (import is saved encrypted and gives a restart),
// auto add (we add all contacts), custom vars (none), repeater frequencies
// (none: the T-Deck is a client).
// From 17 Nov 2026 also the rest of the official companion (the handlers are adapted from
// MeshCores companion_radio/MyMesh.cpp, MIT, Copyright (c) 2025 Scott Powell / rippleradios.com):
// login/logout/status on repeaters and room servers, binary and anonymous requests, telemetry
// from other nodes, find path, trace, share/export/import contact, advert path, statistics,
// signing with the node's key, channel/raw/control data, raw packets, tuning and factory reset
// (= "Reset DualMesh": only /dualmesh/ on SD).
// Radio: if the app chooses the same radio as now, OK is answered; another radio is saved in
// settings.ini (preset or "custom radio values"), and the T-Deck restarts, because
// the scheduler reads the radio at boot. Transmit power from the app is ignored (the region's
// limit applies). Repeater mode is rejected (the T-Deck is a client).
// Privacy: the app only gets our position if "Share position" (MeshCore) is turned on.
#pragma once
#include <cstddef>
#include <cstdint>

#include "net/ble_serial.h"
#include "net/meshcore_node.h"

namespace dm {

class McCompanion : public McListener {
 public:
  struct Hooks {
    uint16_t (*batt_mv)() = nullptr;
    void (*set_name)(const char* name) = nullptr;     // save as meshcore_name
    void (*set_share)(bool on) = nullptr;             // meshcore_share_position
    bool (*share_on)() = nullptr;
    bool (*position)(double& lat, double& lon) = nullptr;  // shared position (or false)
    // Current MeshCore radio: frequency in kHz, bandwidth in Hz, SF, CR, power (dBm).
    void (*radio)(uint32_t& freq_khz, uint32_t& bw_hz, uint8_t& sf, uint8_t& cr, int8_t& dbm) = nullptr;
    void (*set_pin)(uint32_t pin) = nullptr;           // save as the BLE PIN (encrypted)
    // The app chooses a radio (frequency kHz, bandwidth Hz, SF, CR): 0 = as now,
    // 1 = saved (the T-Deck restarts), -1 = invalid.
    int (*set_radio)(uint32_t freq_khz, uint32_t bw_hz, uint8_t sf, uint8_t cr) = nullptr;
    void (*restart)(uint32_t delay_ms) = nullptr;  // e.g. after importing an identity
    // Extra CLI commands (e.g. "get wifi.pwd"): true = known, the answer is in reply.
    bool (*run_cli)(const char* cmd, char* reply, size_t n) = nullptr;
    // GPS as MeshCore's "custom var" gps (0/1): -1 = no GPS.
    int (*gps_get)() = nullptr;
    // Telemetry modes as MeshCore: bit 0-1 answer, 2-3 position, 4-5 environment
    // (0 = no, 1 = contacts with permission, 2 = all/yes).
    uint8_t (*telem_modes)() = nullptr;
    void (*set_telem_modes)(uint8_t modes) = nullptr;
    // Current GPS position for the app's own telemetry (false = no fix).
    bool (*gps_pos)(double& lat, double& lon, double& alt_m) = nullptr;
    void (*gps_set)(bool on) = nullptr;
    // Radio statistics for MeshCore (received, sent, errors, noise floor in dBm).
    void (*radio_stats)(uint32_t& recv, uint32_t& sent, uint32_t& errors, int16_t& noise) = nullptr;
    // Factory reset from the app: delete /dualmesh/ on SD and restart. false = error.
    bool (*factory_reset)() = nullptr;
    // The app sets the path hash size (1-3 bytes): save as meshcore_path_hash and use it at once.
    void (*set_path_hash)(uint8_t bytes) = nullptr;
  };

  void begin(McNode* node, BleSerial* ble, const Hooks& h);
  void loop();
  bool connected() const { return ble_ && ble_->connected(); }
  int queued() const { return n_off_; }

  // McListener
  void onDmRecv(const ContactInfo& c, mesh::Packet* pkt, uint32_t ts, const char* text) override;
  void onChannelRecv(int idx, mesh::Packet* pkt, uint32_t ts, const char* text) override;
  void onAdvertRecv(const ContactInfo& c, bool is_new) override;
  void onPathUpdated(const ContactInfo& c) override;
  ContactInfo* onAckRecv(const uint8_t* data) override;
  void onResponse(const ContactInfo& c, const uint8_t* data, uint8_t len) override;
  bool onPathRecv(ContactInfo& c, const uint8_t* in_path, uint8_t in_len, const uint8_t* out_path,
                  uint8_t out_len, uint8_t extra_type, const uint8_t* extra, uint8_t extra_len) override;
  void onTrace(mesh::Packet* p, uint32_t tag, uint32_t auth, uint8_t flags, const uint8_t* snrs,
               const uint8_t* hashes, uint8_t path_len) override;
  void onControlData(mesh::Packet* p) override;
  void onRxRaw(float snr, float rssi, const uint8_t* raw, int len) override;
  void onRawData(mesh::Packet* p) override;
  void onChannelData(int idx, mesh::Packet* p, uint16_t type, const uint8_t* data, size_t len) override;

 private:
  static constexpr int kMaxOffline = 32, kAcks = 8;
  struct Frame {
    uint8_t len;
    bool chan;
    uint8_t buf[BleSerial::kMaxFrame];
  };
  struct Ack {
    uint32_t ack, sent_ms;
    ContactInfo* c;
  };
  void handle(size_t len);
  void write(const uint8_t* d, size_t n) { ble_->writeFrame(d, n); }
  void ok();
  void err(uint8_t code);
  void writeContact(uint8_t code, const ContactInfo& c);
  void queueOffline(const uint8_t* d, size_t n, bool chan);
  void tickle();

  McNode* node_ = nullptr;
  BleSerial* ble_ = nullptr;
  Hooks h_{};
  uint8_t cmd_[BleSerial::kMaxFrame + 1] = {};
  uint8_t out_[BleSerial::kMaxFrame] = {};
  Frame* off_ = nullptr;  // PSRAM
  int n_off_ = 0;
  uint8_t app_ver_ = 0;
  bool iter_on_ = false;
  ContactsIterator iter_{0};
  uint32_t iter_since_ = 0, iter_recent_ = 0;
  Ack acks_[kAcks] = {};
  int next_ack_ = 0;
  // Pending requests (as MeshCore: one at a time; login/status are matched on the key's 4
  // first bytes, the rest on the tag).
  uint32_t pending_login_ = 0, pending_status_ = 0, pending_telemetry_ = 0, pending_discovery_ = 0,
           pending_req_ = 0;
  void clearPending() { pending_login_ = pending_status_ = pending_telemetry_ = pending_discovery_ = pending_req_ = 0; }
  void sent(int result, uint32_t tag, uint32_t est_timeout);  // RESP_SENT
  bool handleExtra(uint8_t c, size_t len);  // the commands added 17 Nov 2026
  uint8_t* sign_ = nullptr;  // data for signing (PSRAM, at most kMaxSign)
  size_t sign_len_ = 0;
  static constexpr size_t kMaxSign = 8 * 1024;
  uint32_t rx_delay_ = 0, airtime_factor_ = 1000;  // tuning (×1000); kept only in RAM
};

}  // namespace dm
