// SPDX-License-Identifier: MIT
// DualMesh – Meshtastic node (phase 3). Written from the public
// protocol description with a handwritten protobuf reader; no .proto files or generated
// code (the license rules in DEVELOPMENT.md).
//
// Every received Meshtastic packet (16 byte header + encrypted Data) is decrypted with our
// channels (AES-CTR, the channel's PSK), and Data is decoded:
//   port 1  TEXT_MESSAGE_APP  -> Chat (channel) or DM (dest = us)
//   port 3  POSITION_APP      -> the node's position
//   port 4  NODEINFO_APP      -> name, short name, hardware, role, public key
//   port 5  ROUTING_APP       -> ACK/NAK (DM status)
//   port 67 TELEMETRY_APP     -> battery/voltage (DeviceMetrics)
// The node database (at most kMax nodes, PSRAM) is saved on SD in /sd/dualmesh/meshtastic/nodes.txt
// (tab-separated; not secret - public keys and names), at most every minute on change.
// Unknown fields are skipped, so new Meshtastic versions do not break anything.
#pragma once
#include <cstddef>
#include <cstdint>

#include "net/msg_store.h"
#include "net/mt_tx.h"

namespace dm {

class ChannelScan;
class MsgStore;

struct MtNodeEntry {
  uint32_t num;          // nodenummer (!xxxxxxxx)
  char long_name[40];
  char short_name[8];
  uint8_t hw;            // HardwareModel
  uint8_t role;          // Config.DeviceConfig.Role
  bool has_key;
  uint8_t pubkey[32];    // X25519 (for PKI DMs)
  bool has_pos;
  int32_t lat_e7, lon_e7, alt_m;
  uint32_t pos_ts;       // the position's time (unix, 0 = unknown)
  uint32_t last_ts;      // last heard (unix, 0 = the clock was not set)
  uint32_t last_ms;      // last heard (millis, 0 = loaded from SD)
  int16_t rssi;
  int8_t snr_q4;
  uint8_t hops;          // hop_start - hop_limit at the latest packet
  uint8_t batt;          // battery % (0 = unknown, 101 = powered)
  uint16_t mv;           // voltage in mV (0 = unknown)
  uint32_t pkts;
};

// The Meshtastic app (phone API, net/mt_phone.*) gets the packets we receive, and word of the
// delivery status of the packets it has sent itself.
class MtPhoneSink {
 public:
  virtual ~MtPhoneSink() = default;
  // En afkodet pakke: data = Data-protobuf'en (klartekst).
  virtual void onMeshPacket(uint32_t from, uint32_t to, uint32_t id, int chan, bool pki, uint8_t hop_limit,
                            uint8_t hop_start, bool want_ack, int8_t snr_q4, int16_t rssi, const uint8_t* data,
                            size_t len) = 0;
  virtual void onImplicitAck(uint32_t id) = 0;               // our packet heard relayed
  virtual void onSendFailed(uint32_t id, uint32_t err) = 0;  // given up (e.g. 5 = MAX_RETRANSMIT)
};

class MtNode {
 public:
  static constexpr int kMax = 200;

  // Sending. send = put a finished packet in the radio's queue; position = own position
  // after "Share position" for Meshtastic (false = not shared; precision 32 = exact).
  struct Config {
    bool tx = true;                 // "May transmit"
    char long_name[40] = "";
    char short_name[8] = "";
    uint8_t hop_limit = 3;
    uint16_t nodeinfo_h = 3;        // NodeInfo interval (hours, 0 = only at start/on request)
    uint16_t position_min = 30;     // position interval when sharing is on (0 = never)
    // Relaying: 0 = off (role CLIENT_MUTE), 1 = only packets on our channels and
    // PKI DMs between known nodes, 2 = all (role CLIENT in both cases).
    uint8_t relay = 0;
    uint16_t slot_ms = 28;          // the contention window's slot (depends on SF/BW)
    uint16_t telemetry_min = 0;     // own telemetry (battery/voltage/uptime); 0 = off
    // Channel for the regular broadcasts of position and telemetry (name; empty = the primary one).
    // If the channel does not exist, nothing is sent (never silently on the public primary).
    char data_channel[24] = "";
    bool (*send)(const uint8_t* pkt, size_t len) = nullptr;
    // Battery: level 0-100 (101 = power supply) and voltage in volts; false = unknown.
    bool (*battery)(uint8_t& level, float& volts) = nullptr;
    bool (*position)(int32_t& lat_e7, int32_t& lon_e7, int32_t& alt_m, uint32_t& precision) = nullptr;
  };
  void configure(const Config& c) { cfg_ = c; }
  // Text on our channel no. chan (0 = primary). Put in Chat as "sent" and becomes
  // "delivered" when another node relays it (as in Meshtastic).
  bool sendText(int chan, const char* text);
  // chan: our channel (index) the answer is sent on; default = the primary one. An answer to a request
  // goes back on the channel it came from (as Meshtastic).
  bool sendNodeInfo(uint32_t to = 0xFFFFFFFFu, uint32_t request_id = 0, bool want_response = false, int chan = 0);
  bool sendPosition(uint32_t to = 0xFFFFFFFFu, uint32_t request_id = 0, int chan = 0);
  // A position given by the caller (family mode: exact, on its private channel), broadcast and signed.
  bool sendPositionAt(int32_t lat_e7, int32_t lon_e7, int32_t alt_m, int chan);
  int channelIndexByName(const char* name) const;  // -1 = not one of ours
  bool sendTelemetry(uint32_t to = 0xFFFFFFFFu, uint32_t request_id = 0, int chan = 0);
  // Telemetry payload (time + DeviceMetrics) in pl (at least 64 bytes); also used locally for the app.
  size_t telemetryPayload(uint8_t* pl, uint8_t& level, float& volts);
  // PKI-encrypted DM with want_ack and up to 3 attempts. Status in Chat: sent ->
  // delivered (ACK from the recipient) or ERROR. Returns 1 = sent, 0 = error, -1 = the recipient's
  // key is not known yet (we have asked for its NodeInfo).
  int sendDm(uint32_t to, const char* text);
  void setPhone(MtPhoneSink* p) { phone_ = p; }
  // A packet from the app: data = the Data protobuf. chan = channel index. PKI is used for DMs when
  // the recipient's key is known (not NodeInfo/Position/Routing/Traceroute). want_ack on a DM gives
  // retransmission like our own. Returns false if it could not be sent.
  bool sendFromApp(uint32_t to, int chan, const uint8_t* data, size_t len, bool want_ack, uint32_t id,
                   uint8_t hop_limit);
  const Config& config() const { return cfg_; }
  // Traceroute to a node (docs/meshtastic_protokol.md section 11). The result is put in
  // the DM conversation with the node and logged. false = could not be sent.
  bool sendTraceroute(uint32_t to);
  // Ask one node for position (3), telemetry (67) or NodeInfo (4); the answer is written in the DM.
  bool requestInfo(uint32_t to, uint32_t port);
  // Waypoint (port 8, docs/meshtastic_protokol.md section 13): send a point to everyone on channel no.
  // chan (id 0 = new random id; returned in id). Received waypoints are given to WaypointFn
  // (expire in the past = delete).
  // expire: unix time when the point expires (0 = never, 1 = delete the one with this id at others).
  bool sendWaypoint(int chan, double lat, double lon, const char* name, const char* desc, uint32_t& id,
                    uint32_t expire = 0);
  struct Waypoint {
    uint32_t id, expire, from;
    double lat, lon;
    char name[32], desc[104];
    int chan;
  };
  using WaypointFn = void (*)(const Waypoint& w);
  void setWaypointFn(WaypointFn f) { waypoint_fn_ = f; }
  // A Position received on one of our channels (chan = our channel index, -1 = PKI).
  using PositionFn = void (*)(uint32_t from, int chan, int32_t lat_e7, int32_t lon_e7);
  void setPositionFn(PositionFn f) { position_fn_ = f; }
  // The channel for regular broadcasts ("Data channel"; 0 = primary, -1 = does not exist).
  int dataChannelIndex() const { return dataChannel(); }

  void begin(ChannelScan* scan, MsgStore* store, bool sd);
  // A received Meshtastic packet (raw, incl. header).
  void onPacket(const uint8_t* raw, size_t len, int16_t rssi, int8_t snr_q4, uint32_t t_ms);
  void tick(uint32_t now_ms);  // save the node database on SD when it has changed (at most every minute)

  int count() const { return n_; }
  // Delete a node from the node database (the Contact tab). It comes back if we hear it.
  bool removeNode(uint32_t num);
  const MtNodeEntry& at(int i) const { return nodes_[i]; }  // newest first
  const MtNodeEntry* find(uint32_t num) const;
  // Long name, otherwise short name, otherwise "!xxxxxxxx".
  const char* nameOf(uint32_t num, char* buf, size_t n) const;
  uint32_t version() const { return version_; }

  static void dmConvId(uint32_t num, char* out, size_t n);  // "mtd_xxxxxxxx"
  static const char* hwName(uint8_t hw);
  static const char* roleName(uint8_t role);

  struct Stats {
    uint32_t pkts, decoded, undecoded, text, position, nodeinfo, routing, telemetry, other, dupes;
    uint32_t relayed, relay_canceled;
  };
  const Stats& stats() const { return st_; }
  // Self-test (monitor 'X'): constructed packets from a made-up node on the primary channel
  // (NodeInfo, Position, Telemetry, text, repeat) through the receiving path. Does not write in
  // the conversations, and the made-up node is removed afterwards.
  bool selfTest();

 private:
  MtNodeEntry* touch(uint32_t num, int16_t rssi, int8_t snr_q4, uint8_t hops, uint32_t t_ms);
  bool seen(uint32_t from, uint32_t id);
  void load();
  void save();
  void handleText(uint32_t from, uint32_t to, int chan, const uint8_t* p, size_t n, uint8_t hops,
                  uint32_t t_ms, uint32_t emoji);
  void handlePosition(MtNodeEntry* e, const uint8_t* p, size_t n);
  void handleUser(MtNodeEntry* e, const uint8_t* p, size_t n, bool signed_ok);
  void handleTelemetry(MtNodeEntry* e, const uint8_t* p, size_t n);
  void handleRouting(uint32_t from, uint32_t request_id, const uint8_t* p, size_t n);
  void handleTraceroute(const uint8_t* p, size_t n, bool want_response, uint32_t request_id, uint32_t from,
                        uint32_t to, uint32_t id, int chan, uint8_t hops, int8_t snr_q4);
  uint32_t trace_id_ = 0, trace_to_ = 0;  // our running traceroute
  // Decoded Data message.
  struct DataMsg {
    uint32_t port = 0, dest = 0, request_id = 0, reply_id = 0, emoji = 0, bitfield = 0;
    bool want_response = false, has_bitfield = false;
    const uint8_t* payload = nullptr;
    size_t plen = 0;
    const uint8_t* sig = nullptr;  // 64 bytes, if signed
  };
  static bool parseData(const uint8_t* p, size_t n, DataMsg& d);
  // Handle a decoded packet. chan = our channel (index) or -1 for PKI.
  void dispatch(const DataMsg& d, uint32_t from, uint32_t to, uint32_t id, int chan, bool pki, bool want_ack,
                uint8_t hops, int16_t rssi, int8_t snr_q4, uint32_t t_ms);
  bool checkSignature(const DataMsg& d, uint32_t from, uint32_t to, uint32_t id, bool& signed_ok);
  // hop = kDefaultHop: our normal hop_limit; 0 = only the direct neighbor (ACK to a next-hop sender).
  static constexpr uint8_t kDefaultHop = 0xFF;
  void sendRouting(uint32_t to, uint32_t request_id, uint32_t err, int chan, uint8_t hop = kDefaultHop);
  // The current packet's header (set in onPacket before dispatch): next_hop (byte 14) and hop_limit.
  uint8_t rx_next_hop_ = 0, rx_hop_limit_ = 0;
  int16_t rx_rssi_ = 0;
  int8_t rx_snr_q4_ = 0;
  // Videresendelse (docs/meshtastic_protokol.md afsnit 9).
  struct Relay {
    uint32_t from, id, due_ms;
    uint8_t len;
    uint8_t pkt[255];
  };
  Relay relay_[6] = {};
  Relay* findRelay(uint32_t from, uint32_t id);
  void maybeRelay(const uint8_t* raw, size_t len, int8_t snr_q4, bool readable);
  void cancelRelay(uint32_t from, uint32_t id, const char* why);
  uint32_t relayDelayMs(int8_t snr_q4) const;
  // The latest sent ACKs, so a repeated want_ack packet (the ACK was lost) can get a new one.
  struct AckMemo {
    uint32_t from, id;
    uint8_t chan, hop;
  };
  AckMemo acks_[8] = {};
  int ack_i_ = 0;
  // NodeInfo requests to unknown senders (askNodeInfo): who and when.
  void askNodeInfo(uint32_t num, int chan, uint32_t t_ms);
  struct AskMemo {
    uint32_t num, ms;
  };
  static constexpr int kAsks = 32;
  AskMemo asks_[kAsks] = {};
  int ask_i_ = 0;
  uint32_t ask_any_ms_ = 0;
  uint32_t next_telemetry_ms_ = 300000;

  ChannelScan* scan_ = nullptr;
  MsgStore* store_ = nullptr;
  bool sd_ = false;
  MtNodeEntry* nodes_ = nullptr;  // PSRAM
  int n_ = 0;
  bool dirty_ = false;
  uint32_t saved_ms_ = 0;
  uint32_t version_ = 0;
  uint32_t seen_[64][2] = {};
  int seen_i_ = 0;
  Stats st_{};
  bool testing_ = false;
  Config cfg_{};
  uint32_t next_nodeinfo_ms_ = 60000, next_position_ms_ = 120000;
  struct Pending {
    uint32_t id, seq, ms;
  };
  Pending pending_[16] = {};  // own channel messages waiting to be heard relayed
  int pending_i_ = 0;
  bool sendRaw(const uint8_t* pkt, size_t len);
  int chanOr0(int c) const;
  int dataChannel() const;  // index for cfg_.data_channel, 0 = primary, -1 = does not exist
  WaypointFn waypoint_fn_ = nullptr;
  PositionFn position_fn_ = nullptr;
  bool sendPos(int32_t la, int32_t lo, int32_t alt, uint32_t prec, uint32_t to, uint32_t request_id, int chan);
  void handleWaypoint(uint32_t from, int chan, const uint8_t* p, size_t n);
  bool signOwn(uint32_t port, const mt_tx::Opts& o, const uint8_t* payload, size_t n, uint8_t sig[64]);
  static constexpr uint32_t kDmRetryMs = 20000;
  struct PendingDm {
    uint32_t id, to, seq, next_ms;
    uint8_t tries, len;
    bool relayed;
    uint8_t pkt[255];
  };
  PendingDm dms_[4] = {};
  MtPhoneSink* phone_ = nullptr;
  // st: Delivered (ACK), Mesh (heard relayed, no ACK) or Failed.
  void dmFinal(PendingDm& p, Msg::Status st, const char* why);
  void ccPhone(uint32_t to, uint32_t id, int chan, bool pki, const char* text, size_t tl, bool want_ack);
  // A request from the gear menu that is waiting for an answer.
  static constexpr uint32_t kReqWindowMs = 60000;
  uint32_t req_to_ = 0, req_port_ = 0, req_id_ = 0, req_ms_ = 0;
  static const char* reqName(uint32_t port);
  void requestResult(const MtNodeEntry* e);
  void noteInDm(uint32_t num, const char* text);
  void onOwnEcho(uint32_t id);
  char test_text_[64] = "";
};

}  // namespace dm
