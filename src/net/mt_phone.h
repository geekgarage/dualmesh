// SPDX-License-Identifier: MIT
// DualMesh – Meshtastic's phone API (ToRadio/FromRadio), so the Meshtastic app can use the T-Deck
// as a radio. Written from docs/meshtastic_protokol.md section 12 (clean room) with handwritten
// protobuf; no .proto files or generated code.
//
//   want_config_id -> my_info, own node, metadata, 8 channels, config (device, position, power,
//   network, display, lora, bluetooth, security), the other nodes, config_complete_id. Then
//   received packets. Packets from the app are sent via MtNode::sendFromApp; AdminMessage to our own
//   node number (port 6) is answered here: get owner/channel/config/metadata, set owner, channel (secondary),
//   radio (region/preset/hop/power -> restart), remove node, time and restart.
//
// Only the Meshtastic part: the MeshCore app has its own protocol (net/mc_companion.*).
#pragma once
#include <cstddef>
#include <cstdint>

#include "net/mt_node.h"

namespace dm {

class ChannelScan;
class MtBle;

class MtPhone : public MtPhoneSink {
 public:
  struct Info {
    char long_name[40], short_name[8];
    int region, preset, slot, hop_limit, tx_power;  // the protocol's enum values
    bool tx_enabled, relay;
    uint32_t position_secs, nodeinfo_secs, ble_pin;
  };
  struct Hooks {
    void (*info)(Info& out) = nullptr;
    void (*set_owner)(const char* long_name, const char* short_name) = nullptr;
    // Radio from the app: saved, and the T-Deck restarts (the scheduler reads the radio at boot).
    // -1 = unchanged. false = invalid.
    bool (*set_lora)(int region, int preset, int hop_limit, int tx_power, int tx_enabled) = nullptr;
    void (*set_time)(uint32_t unix) = nullptr;
    void (*reboot)(uint32_t delay_ms) = nullptr;
    uint16_t (*batt_mv)() = nullptr;
  };
  void begin(MtNode* node, ChannelScan* chans, MtBle* ble, const Hooks& h);
  void loop();  // ToRadio from the app
  // Next FromRadio for the app (the Bluetooth task). 0 = nothing.
  size_t pop(uint8_t* buf, size_t cap);

  // MtPhoneSink
  void onMeshPacket(uint32_t from, uint32_t to, uint32_t id, int chan, bool pki, uint8_t hop_limit, uint8_t hop_start,
                    bool want_ack, int8_t snr_q4, int16_t rssi, const uint8_t* data, size_t len) override;
  void onImplicitAck(uint32_t id) override;
  void onSendFailed(uint32_t id, uint32_t err) override;

 private:
  void handleToRadio(const uint8_t* p, size_t n);
  void handlePacket(const uint8_t* p, size_t n);
  void handleAdmin(uint32_t req_id, const uint8_t* p, size_t n);
  void sendConfig(uint32_t nonce);
  bool push(const uint8_t* p, size_t n);  // FromRadio into the queue
  void pushQueueStatus(uint32_t packet_id);
  // FromRadio.packet from ourselves (to the app), e.g. an admin answer or a local Routing.
  void pushLocal(uint32_t port, uint32_t request_id, const uint8_t* payload, size_t n);
  size_t encodeChannel(uint8_t* out, size_t cap, int idx);
  size_t encodeConfig(uint8_t* out, size_t cap, int type);
  size_t encodeUser(uint8_t* out, size_t cap, const MtNodeEntry* e);
  size_t encodeMetadata(uint8_t* out, size_t cap);

  MtNode* node_ = nullptr;
  ChannelScan* chans_ = nullptr;
  MtBle* ble_ = nullptr;
  Hooks h_{};
  struct Frame {
    uint16_t len;
    uint8_t buf[400];
  };
  static constexpr int kQ = 260;  // enough for the whole startup sequence with 200 nodes
  Frame* q_ = nullptr;            // PSRAM
  volatile int head_ = 0, tail_ = 0;
  uint32_t from_id_ = 0;  // FromRadio.id
  bool ready_ = false;     // the app has asked for config (packets are sent after that)
  uint32_t app_ids_[8] = {};  // packets from the app with want_ack (broadcast: implicit ACK)
  int app_i_ = 0;
};

}  // namespace dm
