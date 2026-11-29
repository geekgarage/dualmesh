// SPDX-License-Identifier: MIT
// DualMesh – MQTT bridge (phase 6, see docs/spec.md "MQTT bridge").
//
// Built on ESP-IDF's MQTT client (esp-mqtt, Apache-2.0), which runs in its own task.
// Topics (<root> = mqtt_root, default "dualmesh/<6 hex of MAC>"):
//   <root>/rx/<net>/chan/<channel>   received channel message (JSON)
//   <root>/rx/<net>/dm/<sender>      received DM to us (JSON)
//   <root>/tx/<net>/chan/<channel>   send text on a channel (text or {"text":"..."})
//   <root>/tx/<net>/dm/<recipient>   send DM (MeshCore: name or hex prefix of the key)
//   <root>/result                    answer to every tx (ok/error)
//   <root>/status                    online, battery, GPS fix, networks (retained; LWT = offline)
// <net> = meshcore | meshtastic. Channel names are URL-encoded (#test -> %23test).
// Only messages we have decrypted ourselves are sent out. Sending from MQTT is OFF by
// default, has its own limit (at most one per 10 s) and counts toward the scheduler's 10 % quota.
// The bridge runs only when WiFi is connected. Used only from the loop() task (except
// the event handler, which only puts incoming tx in a queue).
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {

struct Msg;

class MqttBridge {
 public:
  struct Config {
    bool enabled = false;
    char uri[128] = "";    // mqtt://host:1883 or mqtts://host:8883
    char user[64] = "";
    char pass[128] = "";
    char root[64] = "";    // empty = dualmesh/<id>
    bool tx_allowed = false;
    uint16_t status_min = 5;  // 0 = only on connect
  };
  // Sending from MQTT: net = "meshcore"/"meshtastic", dm = DM (otherwise channel), target =
  // channel name/recipient (decoded). Returns true = queued; otherwise the error text in err.
  using TxFn = bool (*)(const char* net, bool dm, const char* target, const char* text, char* err,
                        size_t err_n);
  // Status fields (JSON without { }), e.g. "\"batt_v\":4.10,\"gps_fix\":true".
  using StatusFn = void (*)(char* out, size_t n);

  void begin(TxFn tx, StatusFn status);
  void configure(const Config& c);  // starts/stops the client as needed
  void tick(bool wifi_up);
  void onMessage(const Msg& m);     // from MsgStore (all new messages; only incoming are sent)

  bool connected() const { return connected_; }
  // A TLS handshake to the broker is in progress (mqtts://; at most 20 s, then it counts as over).
  bool tlsHandshake() const;
  const char* stateText() const;
  const char* root() const { return root_; }
  uint32_t published() const { return n_pub_; }

  // Helpers (also used by tests): URL encoding of a topic level and JSON escape.
  static void urlEncode(const char* in, char* out, size_t n);
  static void urlDecode(const char* in, char* out, size_t n);
  static void jsonEscape(const char* in, char* out, size_t n);

 private:
  static void onEvent(void* arg, const char* base, int32_t id, void* data);
  void start();
  void stop();
  void publish(const char* topic, const char* payload, bool retain);
  void publishStatus();
  void handleTx(const char* topic, const char* payload);
  void result(const char* topic, bool ok, const char* err);
  void flushPending();

  // Incoming messages while the bridge is not connected (PSRAM, created on first need).
  static constexpr int kPendMax = 16;
  struct Pending {
    char topic[200];
    char js[768];  // the same size as the JSON in MqttBridge::onMessage
  };
  Pending* pend_ = nullptr;
  int n_pend_ = 0;
  uint32_t n_dropped_ = 0;

  Config cfg_;
  TxFn tx_fn_ = nullptr;
  StatusFn status_fn_ = nullptr;
  void* client_ = nullptr;   // esp_mqtt_client_handle_t
  void* rxq_ = nullptr;      // QueueHandle_t with incoming tx
  char* ca_pem_ = nullptr;   // /sd/dualmesh/mqtt_ca.pem (PSRAM), if it exists
  char root_[64] = "";
  char lwt_topic_[80] = "";
  volatile bool connected_ = false;
  volatile bool just_connected_ = false;
  volatile bool handshake_ = false;  // between MQTT_EVENT_BEFORE_CONNECT and connected/error
  volatile uint32_t handshake_ms_ = 0;
  volatile int last_err_ = 0;
  bool wifi_up_ = false;
  uint32_t last_status_ms_ = 0, last_tx_ms_ = 0;
  uint32_t n_pub_ = 0;
  bool have_tx_ = false;
};

}  // namespace dm
