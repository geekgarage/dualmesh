// SPDX-License-Identifier: MIT
// DualMesh – MeshCore client built on MeshCore's BaseChatMesh (MIT).
//
// Receives adverts (contacts), channel messages and DMs and sends
// them. The identity (Ed25519 key pair) is saved on SD in
// /sd/dualmesh/meshcore/identity.txt. Runs in the loop() task.
#pragma once
#include <helpers/ArduinoHelpers.h>
#include <helpers/BaseChatMesh.h>
#include <helpers/SimpleMeshTables.h>
#include <helpers/StaticPoolPacketManager.h>

#include "net/meshcore_radio.h"
#include "net/msg_store.h"

namespace dm {

// Cryptographic randomness from the ESP32's hardware RNG (keys must not come from random()).
class EspRng : public mesh::RNG {
 public:
  void random(uint8_t* dest, size_t sz) override;
};

// Listens for MeshCore events (used by the companion protocol for the app over BLE).
class McListener {
 public:
  virtual ~McListener() = default;
  virtual void onDmRecv(const ContactInfo&, mesh::Packet*, uint32_t, const char*) {}
  virtual void onChannelRecv(int, mesh::Packet*, uint32_t, const char*) {}
  virtual void onAdvertRecv(const ContactInfo&, bool) {}
  virtual void onPathUpdated(const ContactInfo&) {}
  // Acknowledgment of a DM the app has sent: return the contact (otherwise nullptr).
  virtual ContactInfo* onAckRecv(const uint8_t*) { return nullptr; }
  // Answer to a request (login, status, telemetry, binary): the data starts with a tag (4 bytes).
  virtual void onResponse(const ContactInfo&, const uint8_t*, uint8_t) {}
  // Path received (e.g. the answer to "find path"): true = handled, do NOT answer with our path.
  virtual bool onPathRecv(ContactInfo&, const uint8_t*, uint8_t, const uint8_t*, uint8_t, uint8_t,
                          const uint8_t*, uint8_t) { return false; }
  virtual void onTrace(mesh::Packet*, uint32_t, uint32_t, uint8_t, const uint8_t*, const uint8_t*, uint8_t) {}
  virtual void onControlData(mesh::Packet*) {}
  virtual void onRawData(mesh::Packet*) {}
  // Every received packet, raw (the app's "Rx Log").
  virtual void onRxRaw(float, float, const uint8_t*, int) {}
  virtual void onChannelData(int, mesh::Packet*, uint16_t, const uint8_t*, size_t) {}
};

struct McNodeStats {
  uint32_t adverts = 0, new_contacts = 0, channel_msgs = 0, direct_msgs = 0;
};

class McNode : public BaseChatMesh {
 public:
  McNode(McRadio& radio, mesh::MillisecondClock& ms, mesh::RNG& rng, mesh::RTCClock& rtc,
         mesh::PacketManager& mgr, mesh::MeshTables& tables)
      : BaseChatMesh(radio, ms, rng, rtc, mgr, tables), rng_(rng) {}

  // sd_ok: the identity can be saved/loaded. name: empty = "DualMesh-XXXX".
  void start(bool sd_ok, const char* name);
  const char* nodeName() const { return name_; }
  // New name (used in the next advert and in channel messages). Empty = "DualMesh-XXXX".
  void setName(const char* name);
  const char* identityNote() const { return id_note_; }
  const McNodeStats& nodeStats() const { return stats_; }
  int contactCount() const { return getNumContacts(); }

  // Sending. Adverts only have a position if PosFn gives one
  // (privacy requirement: main.cpp only gives it when the user has turned sharing on,
  // or when SOS is active).
  using PosFn = bool (*)(double& lat, double& lon);
  void setPositionFn(PosFn f) { pos_fn_ = f; }
  // Telemetry for another node: writes Cayenne LPP in out and returns the length, or 0
  // = no answer (not allowed). inv_mask = the request's "do not want" bits.
  using TelemFn = uint8_t (*)(const ContactInfo& c, uint8_t inv_mask, uint8_t* out, uint8_t max);
  void setTelemetryFn(TelemFn f) { telem_fn_ = f; }
  bool sendAdvert();
  bool sendAdvertMode(bool flood);  // flood = as sendAdvert, otherwise only direct neighbors
  // Path hash size (bytes per repeater in a flood's path, 1-3) for everything we send as flood, as
  // MeshCore's path_hash_mode + 1. Repeaters add their own hash in the packet's size.
  void setPathHashSize(uint8_t n) { path_hash_size_ = (n >= 1 && n <= 3) ? n : 1; }
  uint8_t pathHashSize() const { return path_hash_size_; }
  void setListener(McListener* l) { listener_ = l; }
  const uint8_t* selfPubKey() const { return self_id.pub_key; }
  bool saveChannelsNow() { return saveChannels(); }
  // The identity key to/from the MeshCore app (64 byte private key, MeshCore's format).
  void exportPrivateKey(uint8_t out[64]) { self_id.writeTo(out, 64); }
  // Saves a new identity (encrypted on SD). Requires a restart afterwards. false = invalid/not saved.
  bool importPrivateKey(const uint8_t prv[64]);
  void markContactsDirty() { contacts_dirty_ = true; }
  // From the app (also shown in the T-Deck's conversations).
  int sendDirectFromApp(const ContactInfo& to, uint32_t ts, uint8_t attempt, const char* text,
                        uint32_t& ack, uint32_t& timeout);
  bool sendChannelFromApp(int idx, uint32_t ts, const char* text);
  // record = show/save it in the conversation (the test message is not saved).
  bool sendPublic(const char* text, bool record = true) { return sendChannel(0, text, record); }
  bool sendChannel(int idx, const char* text, bool record = true);

  // Channels: 0 = Public (fixed); the others are saved on SD (/sd/dualmesh/meshcore/channels.txt,
  // "name<TAB>key-base64"). Name "#name" = hashtag channel (key = SHA-256("#name")[0:16]).
  int channelCount();
  bool channelAt(int idx, ChannelDetails& out) { return getChannel(idx, out); }
  int channelIndexByName(const char* name);  // -1 = not found
  // A group datagram (GRP_DATA) on channel idx, as flood; nothing is recorded in the conversation.
  bool sendChannelData(int idx, uint16_t data_type, const uint8_t* data, int len);
  // Group datagrams received on our channels (besides the app listener), e.g. family positions.
  using ChannelDataFn = void (*)(int idx, uint16_t data_type, const uint8_t* data, size_t len);
  void setChannelDataFn(ChannelDataFn f) { chan_data_fn_ = f; }
  // Add: psk_b64 empty = hashtag (for "#name") or a new random key. Returns the
  // index (also if the channel already exists) or -1; *note = short explanation.
  int addUserChannel(const char* name, const char* psk_b64, const char** note);
  // Delete channel no. idx (not Public) and save. The following ones move up one place.
  bool removeChannel(int idx);
  // Compact the channels without holes (the app deletes by giving a slot an empty name).
  void compactChannels();
  static void channelConvId(const mesh::GroupChannel& ch, char* out, size_t n);
  static void dmConvId(const uint8_t* pub, char* out, size_t n);
  void noteInDm(const uint8_t* pub, const char* text);  // a status line in the DM (UI language)
  // The key as base64 (16 bytes, or 32 if it is that long), for sharing.
  static void channelKeyB64(const mesh::GroupChannel& ch, char* out, size_t n);
  // DM to a contact; followed until acknowledged (Msg::Delivered/Failed in the store).
  bool sendDirect(const ContactInfo& to, const char* text);

  void setStore(MsgStore* s) { store_ = s; }
  // Contacts on SD (/sd/dualmesh/meshcore/contacts.txt). Save is called regularly
  // from loop(); writes only when something has changed.
  int loadContacts();
  bool saveContactsIfDirty(uint32_t min_interval_ms = 60000);
  // The latest received advert paths (as MeshCore's companion, for the app's "advert path").
  struct AdvertPathRec {
    uint8_t prefix[7];
    uint8_t path_len;
    uint32_t ts;
    uint8_t path[MAX_PATH_SIZE];
  };
  const AdvertPathRec* findAdvertPath(const uint8_t* pub_prefix) const;
  // Connections to room servers/repeaters after login (BaseChatMesh has them as protected).
  bool connStart(const ContactInfo& c, uint16_t keep_alive_secs) { return startConnection(c, keep_alive_secs); }
  void connStop(const uint8_t* pub_key) { stopConnection(pub_key); }
  bool connHas(const uint8_t* pub_key) { return hasConnectionTo(pub_key); }
  int outboundTotal() const { return _mgr->getOutboundTotal(); }
  float radioRssi() const { return _radio->getLastRSSI(); }
  float radioSnr() const { return _radio->getLastSNR(); }
  // Sign data with the node's Ed25519 key (the app's "sign"), 64 byte signature.
  void signData(uint8_t* sig, const uint8_t* data, size_t len) { self_id.sign(sig, data, int(len)); }
  // Copy of the contacts for the UI, newest first (last heard). Returns the count.
  int contactsSnapshot(ContactInfo* out, int max);
  bool clockSet() const { return clock_set_; }
  // Real time known (shared clock, see util/wall_clock.h)? From the mesh it is set when at least
  // 3 different senders (adverts, DMs, channel messages) agree within 2 min.
  bool timeValid() const;
  // Unix time now, or 0 if the real time is not known yet.
  uint32_t nowTs() const;

 protected:
  void onDiscoveredContact(ContactInfo& contact, bool is_new, uint8_t path_len,
                           const uint8_t* path) override;
  ContactInfo* processAck(const uint8_t* data) override;
  void onContactPathUpdated(const ContactInfo& c) override {
    contacts_dirty_ = true;
    if (listener_) listener_->onPathUpdated(c);
  }
  void onMessageRecv(const ContactInfo& contact, mesh::Packet* pkt, uint32_t sender_timestamp,
                     const char* text) override;
  void onCommandDataRecv(const ContactInfo&, mesh::Packet*, uint32_t, const char*) override {}
  void onCLICommandRecv(const ContactInfo&, mesh::Packet*, uint32_t, const char*, char*) override {}
  void onSignedMessageRecv(const ContactInfo& contact, mesh::Packet* pkt, uint32_t sender_timestamp,
                           const uint8_t* sender_prefix, const char* text) override;
  uint32_t calcFloodTimeoutMillisFor(uint32_t pkt_airtime_millis) const override;
  uint32_t calcDirectTimeoutMillisFor(uint32_t pkt_airtime_millis, uint8_t path_len) const override;
  void onSendTimeout() override;
  // All floods from BaseChatMesh (messages, ACKs, paths, requests) with our path hash size.
  void sendFloodScoped(const ContactInfo& recipient, mesh::Packet* pkt, uint32_t delay_millis = 0) override {
    sendFlood(pkt, delay_millis, path_hash_size_);
  }
  void sendFloodScoped(const mesh::GroupChannel& channel, mesh::Packet* pkt, uint32_t delay_millis = 0) override {
    sendFlood(pkt, delay_millis, path_hash_size_);
  }
  void onChannelMessageRecv(const mesh::GroupChannel& channel, mesh::Packet* pkt, uint32_t timestamp,
                            const char* text) override;
  uint8_t onContactRequest(const ContactInfo& c, uint32_t ts, const uint8_t* data, uint8_t len,
                           uint8_t* reply) override;
  void onContactResponse(const ContactInfo& c, const uint8_t* data, uint8_t len) override {
    if (listener_ && len >= 4) listener_->onResponse(c, data, len);
  }
  bool onContactPathRecv(ContactInfo& from, uint8_t* in_path, uint8_t in_path_len, uint8_t* out_path,
                         uint8_t out_path_len, uint8_t extra_type, uint8_t* extra, uint8_t extra_len) override {
    if (listener_ && listener_->onPathRecv(from, in_path, in_path_len, out_path, out_path_len, extra_type, extra,
                                            extra_len))
      return false;  // answer to "find path": do not send our path back
    return BaseChatMesh::onContactPathRecv(from, in_path, in_path_len, out_path, out_path_len, extra_type, extra,
                                           extra_len);
  }
  void onTraceRecv(mesh::Packet* p, uint32_t tag, uint32_t auth, uint8_t flags, const uint8_t* snrs,
                   const uint8_t* hashes, uint8_t path_len) override {
    if (listener_) listener_->onTrace(p, tag, auth, flags, snrs, hashes, path_len);
  }
  void onControlDataRecv(mesh::Packet* p) override {
    if (listener_) listener_->onControlData(p);
  }
  void onRawDataRecv(mesh::Packet* p) override {
    if (listener_) listener_->onRawData(p);
  }
  void logRxRaw(float snr, float rssi, const uint8_t raw[], int len) override {
    if (listener_) listener_->onRxRaw(snr, rssi, raw, len);
  }
  void onChannelDataRecv(const mesh::GroupChannel& ch, mesh::Packet* p, uint16_t type, const uint8_t* data,
                         size_t len) override {
    const int idx = findChannelIdx(ch);
    if (listener_) listener_->onChannelData(idx, p, type, data, len);
    if (chan_data_fn_) chan_data_fn_(idx, type, data, len);
  }

 private:
  bool loadIdentity();
  bool saveIdentity();
  const char* channelName(const mesh::GroupChannel& ch);

  mesh::RNG& rng_;
  McNodeStats stats_{};
  char name_[32] = "";
  ChannelDataFn chan_data_fn_ = nullptr;
  uint8_t path_hash_size_ = 1;
  const char* id_note_ = "";
  bool clock_set_ = false;
  PosFn pos_fn_ = nullptr;
  TelemFn telem_fn_ = nullptr;
  McListener* listener_ = nullptr;
  struct TimeCand {
    int64_t off;   // the sender's time - our uptime (s)
    uint32_t src;  // who (hash), so one node does not count several times
  };
  static constexpr int kTimeCands = 8;
  TimeCand tcand_[kTimeCands] = {};
  int n_tcand_ = 0, next_tcand_ = 0;
  void noteRemoteTime(uint32_t ts, uint32_t src);
  MsgStore* store_ = nullptr;
  bool contacts_dirty_ = false, sd_ok_ = false;
  AdvertPathRec advert_paths_[16] = {};
  uint32_t last_contacts_save_ms_ = 0;
  bool loadChannels();
  // Put a channel in the first free slot (setChannel, not MeshCore's addChannel, whose
  // internal counter does not know about deletions). -1 = full or wrong key.
  int putChannel(const char* name, const char* psk_b64);
  bool saveChannels();
  // Ventende DM-kvittering (én ad gangen i fase 2).
  uint32_t pending_ack_ = 0;
  uint8_t pending_pub_[PUB_KEY_SIZE] = {};
  uint32_t pending_seq_ = 0;  // the message's sequence number in MsgStore
};

}  // namespace dm
