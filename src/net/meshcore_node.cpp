// SPDX-License-Identifier: MIT
#include "storage/sd_log.h"
#include "net/meshcore_node.h"

#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <ctime>
#include <cstdio>
#include <cstring>

#include "esp_random.h"
#include "storage/sd_crypt.h"
#include "util/b64.h"
#include "util/wall_clock.h"
#include "i18n.h"

namespace dm {

static constexpr const char* kDir = "/sd/dualmesh/meshcore";
static constexpr const char* kIdFile = "/sd/dualmesh/meshcore/identity.txt";
static constexpr const char* kIdTmp = "/sd/dualmesh/meshcore/identity.tmp";
static constexpr const char* kContactsFile = "/sd/dualmesh/meshcore/contacts.txt";
static constexpr const char* kContactsTmp = "/sd/dualmesh/meshcore/contacts.tmp";
static constexpr const char* kChannelsFile = "/sd/dualmesh/meshcore/channels.txt";
static constexpr const char* kChannelsTmp = "/sd/dualmesh/meshcore/channels.tmp";
// MeshCore's public channel (shared key, as in all MeshCore apps).
static constexpr const char* kPublicPsk = "izOH6cXN6mrJ5e26oRXNcg==";

void EspRng::random(uint8_t* dest, size_t sz) { esp_fill_random(dest, sz); }

static const char* advType(uint8_t t) {
  switch (t) {
    case ADV_TYPE_CHAT: return "chat";
    case ADV_TYPE_REPEATER: return "repeater";
    case ADV_TYPE_ROOM: return "room";
    case ADV_TYPE_SENSOR: return "sensor";
    default: return "?";
  }
}

// The identity is saved as one hex line in MeshCore's own binary format
// (LocalIdentity::writeTo/readFrom: private key followed by public key).
static constexpr size_t kIdBytes = PRV_KEY_SIZE + PUB_KEY_SIZE;

bool McNode::loadIdentity() {
  FILE* f = sdcrypt::openRead(kIdFile);  // dekrypteret (se storage/sd_crypt.h)
  if (!f) return false;
  char hex[2 * kIdBytes + 8] = "", line[2 * kIdBytes + 16];
  while (std::fgets(line, sizeof(line), f)) {
    line[std::strcspn(line, "\r\n")] = 0;
    if (!std::strncmp(line, "id=", 3)) std::strncpy(hex, line + 3, sizeof(hex) - 1);
  }
  sdcrypt::closeRead(f);
  uint8_t buf[kIdBytes];
  if (std::strlen(hex) != 2 * kIdBytes || !mesh::Utils::fromHex(buf, sizeof(buf), hex)) return false;
  self_id.readFrom(buf, sizeof(buf));
  return true;
}

bool McNode::saveIdentity() {
  uint8_t buf[kIdBytes];
  if (self_id.writeTo(buf, sizeof(buf)) != sizeof(buf)) return false;
  char hex[2 * kIdBytes + 1];
  mesh::Utils::toHex(hex, buf, sizeof(buf));
  mkdir(kDir, 0775);
  FILE* f = sdcrypt::openWrite();
  if (!f) return false;
  std::fprintf(f, "# DualMesh MeshCore identity. SECRET: contains the private key.\nid=%s\n", hex);
  return sdcrypt::commit(f, kIdFile);
}

void McNode::setName(const char* name) {
  if (name && *name)
    std::snprintf(name_, sizeof(name_), "%s", name);
  else
    std::snprintf(name_, sizeof(name_), "DualMesh-%02X%02X", self_id.pub_key[0], self_id.pub_key[1]);
}

void McNode::start(bool sd_ok, const char* name) {
  if (sd_ok && loadIdentity()) {
    id_note_ = "loaded from SD";
  } else if (sd_ok && sdcrypt::unreadable(kIdFile)) {
    // Encrypted with another key (locked/other card): use a temporary identity
    // and NEVER overwrite the saved one.
    self_id = mesh::LocalIdentity(&rng_);
    id_note_ = "TEMPORARY (saved identity cannot be decrypted)";
  } else {
    self_id = mesh::LocalIdentity(&rng_);  // new Ed25519 key pair
    id_note_ = !sd_ok ? "temporary (no SD card)"
                      : (saveIdentity() ? "new, saved on SD" : "new, COULD NOT be saved");
  }
  if (name && *name) {
    std::snprintf(name_, sizeof(name_), "%s", name);
  } else {
    std::snprintf(name_, sizeof(name_), "DualMesh-%02X%02X", self_id.pub_key[0], self_id.pub_key[1]);
  }
  sd_ok_ = sd_ok;
  begin();
  addChannel("Public", kPublicPsk);
  if (sd_ok_) {
    loadChannels();
    const int n = loadContacts();
    if (n > 0) dm::DLOG.printf("[MC] %d contacts loaded from SD\n", n);
  }
}

const char* McNode::channelName(const mesh::GroupChannel& ch) {
  static char name[32];
  const int i = findChannelIdx(ch);
  ChannelDetails d;
  if (i < 0 || !getChannel(i, d) || !d.name[0]) return "?";
  snprintf(name, sizeof(name), "%s", d.name);
  return name;
}

int McNode::channelCount() {
  int n = 0;
  ChannelDetails d;
  while (n < MAX_GROUP_CHANNELS && getChannel(n, d) && d.name[0]) ++n;
  return n;
}

// Key length: 16 bytes, unless the last 16 are not zero (as MeshCore itself).
static int keyLen(const mesh::GroupChannel& ch) {
  for (int i = 16; i < 32; ++i)
    if (ch.secret[i]) return 32;
  return 16;
}

void McNode::channelConvId(const mesh::GroupChannel& ch, char* out, size_t n) {
  snprintf(out, n, "mcc_%08lx", (unsigned long)fnv1a(ch.secret, size_t(keyLen(ch))));
}

void McNode::dmConvId(const uint8_t* pub, char* out, size_t n) {
  snprintf(out, n, "mcd_%02x%02x%02x%02x%02x%02x", pub[0], pub[1], pub[2], pub[3], pub[4], pub[5]);
}

void McNode::channelKeyB64(const mesh::GroupChannel& ch, char* out, size_t n) {
  b64Encode(ch.secret, size_t(keyLen(ch)), out, n);
}

int McNode::addUserChannel(const char* name_in, const char* psk_b64, const char** note) {
  static const char* dummy;
  if (!note) note = &dummy;
  char name[32];
  snprintf(name, sizeof(name), "%s", name_in ? name_in : "");
  while (std::strlen(name) && name[std::strlen(name) - 1] == ' ') name[std::strlen(name) - 1] = 0;
  if (!name[0]) {
    *note = "The name is missing";
    return -1;
  }
  uint8_t key[32] = {};
  int klen = 0;
  const bool hashtag = name[0] == '#';
  if (psk_b64 && *psk_b64) {
    klen = b64Decode(psk_b64, key, sizeof(key));
    if (klen != 16 && klen != 32) {
      *note = "The key must be 16/32 bytes base64";
      return -1;
    }
  } else if (hashtag) {
    for (char* p = name; *p; ++p) *p = char(std::tolower(uint8_t(*p)));
    if (std::strlen(name) < 2) {
      *note = "Type a name after #";
      return -1;
    }
    mesh::Utils::sha256(key, 16, reinterpret_cast<const uint8_t*>(name), int(std::strlen(name)));
    klen = 16;
  } else {
    esp_fill_random(key, 16);  // new private channel
    klen = 16;
  }
  // Does it already exist (same key)?
  const int n = channelCount();
  for (int i = 0; i < n; ++i) {
    ChannelDetails d;
    if (getChannel(i, d) && std::memcmp(d.channel.secret, key, 32) == 0) {
      *note = "The channel already exists";
      return i;
    }
  }
  if (n >= MAX_GROUP_CHANNELS) {
    *note = "Too many channels";
    return -1;
  }
  char b64[48];
  b64Encode(key, size_t(klen), b64, sizeof(b64));
  if (putChannel(name, b64) < 0) {
    *note = "Could not add the channel";
    return -1;
  }
  *note = !sd_ok_ ? "Added (not saved: no SD)"
                  : (saveChannels() ? "Channel added and saved" : "Added, but NOT saved");
  dm::DLOG.printf("[MC] channel added: %s (%s, %d byte key)\n", name,
                  psk_b64 && *psk_b64 ? "own key" : (hashtag ? "hashtag" : "new random"),
                  klen);
  return n;
}

int McNode::putChannel(const char* name, const char* psk_b64) {
  const int idx = channelCount();
  if (idx >= MAX_GROUP_CHANNELS || !name || !*name) return -1;
  ChannelDetails d;
  std::memset(&d, 0, sizeof(d));
  const int len = b64Decode(psk_b64, d.channel.secret, sizeof(d.channel.secret));
  if (len != 16 && len != 32) return -1;
  snprintf(d.name, sizeof(d.name), "%s", name);
  return setChannel(idx, d) ? idx : -1;
}

void McNode::compactChannels() {
  int w = 0;
  for (int r = 0; r < MAX_GROUP_CHANNELS; ++r) {
    ChannelDetails d;
    if (!getChannel(r, d) || !d.name[0]) continue;
    if (w != r) setChannel(w, d);
    ++w;
  }
  ChannelDetails z;
  std::memset(&z, 0, sizeof(z));
  for (int i = w; i < MAX_GROUP_CHANNELS; ++i) {
    ChannelDetails d;
    if (getChannel(i, d) && d.name[0]) setChannel(i, z);
  }
}

bool McNode::removeChannel(int idx) {
  const int n = channelCount();
  if (idx < 1 || idx >= n) return false;  // Public (0) cannot be deleted
  ChannelDetails gone;
  getChannel(idx, gone);
  for (int i = idx; i + 1 < n; ++i) {
    ChannelDetails d;
    getChannel(i + 1, d);
    setChannel(i, d);
  }
  ChannelDetails z;
  std::memset(&z, 0, sizeof(z));
  setChannel(n - 1, z);
  const bool saved = saveChannels();
  dm::DLOG.printf("[MC] channel deleted: %s (%s)\n", gone.name, saved ? "saved" : sd_ok_ ? "NOT saved" : "no SD");
  return true;
}

// Channels besides Public: "name<TAB>key-base64" per line.
bool McNode::loadChannels() {
  FILE* f = sdcrypt::openRead(kChannelsFile);
  if (!f) return false;
  char line[128];
  int n = 0;
  while (std::fgets(line, sizeof(line), f)) {
    if (line[0] == '#' || line[0] == '\n') continue;
    line[std::strcspn(line, "\r\n")] = 0;
    char* tab = std::strchr(line, '\t');
    if (!tab) continue;
    *tab = 0;
    if (channelCount() >= MAX_GROUP_CHANNELS) break;
    if (putChannel(line, tab + 1) >= 0) ++n;
  }
  sdcrypt::closeRead(f);
  dm::DLOG.printf("[MC] %d channels loaded from SD\n", n);
  return true;
}

bool McNode::saveChannels() {
  if (!sd_ok_) return false;
  mkdir(kDir, 0775);
  FILE* f = sdcrypt::openWrite();
  if (!f) return false;
  std::fprintf(f, "# DualMesh MeshCore channels (Public is built in). name<TAB>key-base64. SECRET.\n");
  const int n = channelCount();
  for (int i = 1; i < n; ++i) {
    ChannelDetails d;
    if (!getChannel(i, d)) continue;
    char b64[48];
    channelKeyB64(d.channel, b64, sizeof(b64));
    std::fprintf(f, "%s\t%s\n", d.name, b64);
  }
  return sdcrypt::commit(f, kChannelsFile);
}

// Clock without RTC/GPS: collect the senders' time (as a difference to our uptime) and trust
// it only when 3 different senders agree within 2 min (one node with a
// wrong clock cannot move us). The median of those that agree is used. Only once per boot.
void McNode::noteRemoteTime(uint32_t ts, uint32_t src) {
  if (wallclock::valid() || ts < 1735689600u) return;  // before 1/1-2025 = the sender's clock is not set
  const int64_t up = int64_t(millis() / 1000);
  const int64_t off = int64_t(ts) - up;
  int slot = -1;
  for (int i = 0; i < n_tcand_; ++i)
    if (tcand_[i].src == src) slot = i;
  if (slot < 0) {
    if (n_tcand_ < kTimeCands) slot = n_tcand_++;
    else slot = next_tcand_++ % kTimeCands;
  }
  tcand_[slot] = {off, src};
  for (int i = 0; i < n_tcand_; ++i) {
    int64_t agree[kTimeCands];
    int n = 0;
    for (int j = 0; j < n_tcand_; ++j) {
      const int64_t d = tcand_[j].off - tcand_[i].off;
      if (d >= -120 && d <= 120) agree[n++] = tcand_[j].off;
    }
    if (n < 3) continue;
    std::sort(agree, agree + n);
    const uint32_t now = uint32_t(agree[n / 2] + up);
    DLOG.printf("[CLOCK] %d MeshCore senders agree on the time\n", n);
    wallclock::set(now, wallclock::Mesh);
    return;
  }
}

bool McNode::timeValid() const { return wallclock::valid(); }
uint32_t McNode::nowTs() const { return wallclock::now(); }

const McNode::AdvertPathRec* McNode::findAdvertPath(const uint8_t* pub_prefix) const {
  for (const AdvertPathRec& r : advert_paths_)
    if (r.ts && std::memcmp(r.prefix, pub_prefix, sizeof(r.prefix)) == 0) return &r;
  return nullptr;
}

void McNode::onDiscoveredContact(ContactInfo& c, bool is_new, uint8_t path_len, const uint8_t* path) {
  stats_.adverts++;
  // The advert's path is saved (newest 16, the oldest is overwritten), so the app can show it.
  if (path && mesh::Packet::isValidPathLen(path_len)) {
    AdvertPathRec* p = &advert_paths_[0];
    for (AdvertPathRec& r : advert_paths_) {
      if (std::memcmp(r.prefix, c.id.pub_key, sizeof(r.prefix)) == 0) {
        p = &r;
        break;
      }
      if (r.ts < p->ts) p = &r;
    }
    std::memcpy(p->prefix, c.id.pub_key, sizeof(p->prefix));
    p->ts = getRTCClock()->getCurrentTime();
    if (!p->ts) p->ts = 1;
    p->path_len = mesh::Packet::copyPath(p->path, path, path_len);
  }
  if (!clock_set_ && !wallclock::valid()) {  // no RTC: continue from the contacts' time (monotonic)
    bootstrapRTCfromContacts();
    clock_set_ = true;
  }
  noteRemoteTime(c.last_advert_timestamp, fnv1a(c.id.pub_key, 4));
  if (is_new) stats_.new_contacts++;
  if (listener_) listener_->onAdvertRecv(c, is_new);
  contacts_dirty_ = true;
  dm::DLOG.dbg("[MC] advert %s: \"%s\" (%s) hop=%u", is_new ? "NEW" : "known", c.name, advType(c.type),
                unsigned(path_len & 63));
  if (c.gps_lat || c.gps_lon) dm::DLOG.dbg(" pos=%.4f,%.4f", c.gps_lat / 1e6, c.gps_lon / 1e6);
  dm::DLOG.dbg(" contacts=%d\n", getNumContacts());
}

void McNode::onMessageRecv(const ContactInfo& c, mesh::Packet* pkt, uint32_t sender_ts, const char* text) {
  stats_.direct_msgs++;
  if (listener_) listener_->onDmRecv(c, pkt, sender_ts, text);
  noteRemoteTime(sender_ts, fnv1a(c.id.pub_key, 4));
  dm::DLOG.dbg("[MC] DM from \"%s\": %s\n", c.name, text);
  if (store_) {
    Msg m;
    m.rx_ms = millis();
    m.ts = nowTs();
    m.kind = Msg::DirectIn;
    if (pkt) {
      m.has_sig = true;
      m.rssi = int16_t(radioRssi());
      m.snr_q4 = pkt->_snr;
    }
    dmConvId(c.id.pub_key, m.conv, sizeof(m.conv));
    snprintf(m.peer, sizeof(m.peer), "%s", c.name);
    snprintf(m.text, sizeof(m.text), "%s", text);
    store_->push(m);
  }
}

void McNode::onSignedMessageRecv(const ContactInfo& c, mesh::Packet*, uint32_t, const uint8_t*,
                                 const char* text) {
  stats_.direct_msgs++;
  dm::DLOG.dbg("[MC] signed DM from \"%s\": %s\n", c.name, text);
}

void McNode::onChannelMessageRecv(const mesh::GroupChannel& ch, mesh::Packet* pkt, uint32_t sender_ts,
                                  const char* text) {
  stats_.channel_msgs++;
  {  // the sender comes before ": " in the text
    const char* colon = std::strstr(text, ": ");
    noteRemoteTime(sender_ts, fnv1a(text, colon ? size_t(colon - text) : std::strlen(text)));
  }
  dm::DLOG.dbg("[MC] #%s (hop=%u): %s\n", channelName(ch), unsigned(pkt->getPathHashCount()), text);
  if (listener_) listener_->onChannelRecv(findChannelIdx(ch), pkt, sender_ts, text);
  if (store_) {
    Msg m;
    m.rx_ms = millis();
    m.ts = nowTs();
    m.kind = Msg::ChannelIn;
    m.hops = pkt->getPathHashCount();
    m.has_sig = true;
    m.rssi = int16_t(radioRssi());
    m.snr_q4 = pkt->_snr;
    channelConvId(ch, m.conv, sizeof(m.conv));
    snprintf(m.peer, sizeof(m.peer), "%s", channelName(ch));
    snprintf(m.text, sizeof(m.text), "%s", text);
    store_->push(m);
  }
}

bool McNode::importPrivateKey(const uint8_t prv[64]) {
  if (!mesh::LocalIdentity::validatePrivateKey(prv)) return false;
  mesh::LocalIdentity id;
  id.readFrom(prv, 64);  // the public key is derived
  const mesh::LocalIdentity old = self_id;
  self_id = id;
  if (!sd_ok_ || !saveIdentity()) {
    self_id = old;
    return false;
  }
  dm::DLOG.println("[MC] new identity imported from the MeshCore app (saved) - restart required");
  return true;
}

// Other nodes' requests. Only telemetry (REQ_TYPE_GET_TELEMETRY_DATA = 3) is answered,
// and only as the user has allowed (Settings > MeshCore > Telemetry reply etc.).
uint8_t McNode::onContactRequest(const ContactInfo& c, uint32_t ts, const uint8_t* data, uint8_t len,
                                 uint8_t* reply) {
  if (!len || data[0] != 0x03 || !telem_fn_) return 0;
  const uint8_t n = telem_fn_(c, len > 1 ? data[1] : 0, reply + 4, 100);
  if (!n) {
    dm::DLOG.dbg("[MC] telemetry request from \"%s\" rejected (not allowed)\n", c.name);
    return 0;
  }
  std::memcpy(reply, &ts, 4);  // the sender's time is mirrored back (as MeshCore)
  dm::DLOG.dbg("[MC] telemetry sent to \"%s\" (%u bytes)\n", c.name, unsigned(n));
  return uint8_t(4 + n);
}

bool McNode::sendAdvert() { return sendAdvertMode(true); }

int McNode::sendDirectFromApp(const ContactInfo& to, uint32_t ts, uint8_t attempt, const char* text,
                              uint32_t& ack, uint32_t& timeout) {
  const int r = sendMessage(to, ts, attempt, text, ack, timeout);
  if (store_ && attempt == 0) {
    Msg m;
    m.rx_ms = millis();
    m.ts = nowTs();
    m.kind = Msg::DirectOut;
    m.status = r == MSG_SEND_FAILED ? Msg::Failed : Msg::Queued;
    dmConvId(to.id.pub_key, m.conv, sizeof(m.conv));
    snprintf(m.peer, sizeof(m.peer), "%s", to.name);
    snprintf(m.text, sizeof(m.text), "%s", text);
    store_->push(m, true);
  }
  dm::DLOG.dbg("[BLE] DM from the app to \"%s\" %s\n", to.name, r == MSG_SEND_FAILED ? "FAILED" : "sent");
  return r;
}

bool McNode::sendChannelFromApp(int idx, uint32_t ts, const char* text) {
  ChannelDetails d;
  if (!text || !*text || !getChannel(idx, d)) return false;
  const bool ok = sendGroupMessage(ts, d.channel, name_, text, int(std::strlen(text)));
  if (store_) {
    Msg m;
    m.rx_ms = millis();
    m.ts = nowTs();
    m.kind = Msg::ChannelOut;
    m.status = ok ? Msg::Queued : Msg::Failed;
    channelConvId(d.channel, m.conv, sizeof(m.conv));
    snprintf(m.peer, sizeof(m.peer), "%s", d.name);
    snprintf(m.text, sizeof(m.text), "%s", text);
    store_->push(m);
  }
  dm::DLOG.dbg("[BLE] channel message from the app to %s %s\n", d.name, ok ? "sent" : "FAILED");
  return ok;
}

bool McNode::sendAdvertMode(bool flood) {
  double lat = 0, lon = 0;
  const bool pos = pos_fn_ && pos_fn_(lat, lon);
  mesh::Packet* p = pos ? createSelfAdvert(name_, lat, lon) : createSelfAdvert(name_);
  dm::DLOG.dbg("[MC] advert %s%s\n", pos ? "WITH position" : "without position", flood ? "" : " (zero hop)");
  if (!p) return false;
  if (flood) sendFlood(p, 0, path_hash_size_);
  else sendZeroHop(p);
  return true;
}

bool McNode::sendChannel(int idx, const char* text, bool record) {
  ChannelDetails d;
  if (!text || !*text || idx < 0 || idx >= channelCount() || !getChannel(idx, d)) return false;
  const bool ok = sendGroupMessage(getRTCClock()->getCurrentTime(), d.channel, name_, text,
                                   int(std::strlen(text)));
  if (store_ && record) {
    Msg m;
    m.rx_ms = millis();
    m.ts = nowTs();
    m.kind = Msg::ChannelOut;
    m.status = ok ? Msg::Queued : Msg::Failed;
    channelConvId(d.channel, m.conv, sizeof(m.conv));
    snprintf(m.peer, sizeof(m.peer), "%s", d.name);
    snprintf(m.text, sizeof(m.text), "%s: %s", name_, text);
    store_->push(m);
  }
  return ok;
}

// A status line in a DM (as MtNode::noteInDm), stored in the UI language.
void McNode::noteInDm(const uint8_t* pub, const char* text) {
  if (!store_) return;
  Msg m;
  m.rx_ms = millis();
  m.ts = nowTs();
  m.kind = Msg::DirectIn;
  dmConvId(pub, m.conv, sizeof(m.conv));
  const ContactInfo* c = lookupContactByPubKey(pub, PUB_KEY_SIZE);
  snprintf(m.peer, sizeof(m.peer), "%s", c ? c->name : "?");
  const char* out = dm::i18n::tr(text, m.text, sizeof(m.text));
  if (out != m.text) snprintf(m.text, sizeof(m.text), "%s", out);
  store_->push(m);
}

int McNode::channelIndexByName(const char* name) {
  if (!name || !*name) return -1;
  const int n = channelCount();
  for (int i = 0; i < n; ++i) {
    ChannelDetails d;
    if (getChannel(i, d) && !std::strcmp(d.name, name)) return i;
  }
  return -1;
}

bool McNode::sendChannelData(int idx, uint16_t data_type, const uint8_t* data, int len) {
  ChannelDetails d;
  if (idx < 0 || !getChannel(idx, d)) return false;
  return sendGroupData(d.channel, nullptr, OUT_PATH_UNKNOWN, data_type, data, len);
}

bool McNode::sendDirect(const ContactInfo& to, const char* text) {
  if (!text || !*text) return false;
  uint32_t ack = 0, timeout = 0;
  const int r = sendMessage(to, getRTCClock()->getCurrentTime(), 0, text, ack, timeout);
  uint32_t seq = 0;
  if (store_) {
    Msg m;
    m.rx_ms = millis();
    m.ts = nowTs();
    m.kind = Msg::DirectOut;
    m.status = r == MSG_SEND_FAILED ? Msg::Failed : Msg::Queued;
    dmConvId(to.id.pub_key, m.conv, sizeof(m.conv));
    snprintf(m.peer, sizeof(m.peer), "%s", to.name);
    snprintf(m.text, sizeof(m.text), "%s", text);
    // Saved on SD when the status is final (delivered/error).
    seq = store_->push(m, r == MSG_SEND_FAILED);
  }
  if (r == MSG_SEND_FAILED) return false;
  if (pending_seq_ && store_) store_->setStatus(pending_seq_, Msg::Failed, true);  // erstattet
  pending_ack_ = ack;
  std::memcpy(pending_pub_, to.id.pub_key, PUB_KEY_SIZE);
  pending_seq_ = seq;
  dm::DLOG.dbg("[MC] DM to \"%s\" sent (%s), waiting for acknowledgment\n", to.name,
                r == MSG_SEND_SENT_DIRECT ? "direct" : "flood");
  return true;
}

ContactInfo* McNode::processAck(const uint8_t* data) {
  if (!pending_ack_ || std::memcmp(data, &pending_ack_, 4) != 0)
    return listener_ ? listener_->onAckRecv(data) : nullptr;
  pending_ack_ = 0;
  if (pending_seq_ && store_) store_->setStatus(pending_seq_, Msg::Delivered, true);
  pending_seq_ = 0;
  dm::DLOG.dbgln("[MC] DM acknowledged (delivered)");
  return lookupContactByPubKey(pending_pub_, PUB_KEY_SIZE);
}

void McNode::onSendTimeout() {
  if (pending_seq_) {
    if (store_) store_->setStatus(pending_seq_, Msg::Failed, true);
    dm::DLOG.println("[MC] DM: no acknowledgment (timeout)");
    // Why it usually happens, in the conversation (idea from a contributor's fork, 12 Dec 2026): the other
    // node cannot read the DM when it does not have us as a contact or has an old key, and stays silent.
    noteInDm(pending_pub_, "No receipt. They may not have you as a contact (or have an old key): "
                           "send an advert from the gear menu, then try again.");
  }
  pending_seq_ = 0;
  pending_ack_ = 0;
}

// Contacts: one line per contact, tab-separated, the name last:
// pub_hex  type  flags  out_path_len  out_path_hex  last_advert  lastmod  lat  lon  name
int McNode::loadContacts() {
  FILE* f = std::fopen(kContactsFile, "r");
  if (!f) return 0;
  int n = 0;
  char line[512];
  while (std::fgets(line, sizeof(line), f)) {
    if (line[0] == '#' || line[0] == '\n') continue;
    line[std::strcspn(line, "\r\n")] = 0;
    char* fld[10] = {};
    int k = 0;
    for (char* p = line; k < 10 && p; ++k) {
      fld[k] = p;
      char* t = (k < 9) ? std::strchr(p, '\t') : nullptr;
      if (t) *t = 0;
      p = t ? t + 1 : nullptr;
    }
    if (k < 10 || std::strlen(fld[0]) != 2 * PUB_KEY_SIZE) continue;
    ContactInfo c;
    std::memset(&c, 0, sizeof(c));
    uint8_t pub[PUB_KEY_SIZE];
    if (!mesh::Utils::fromHex(pub, PUB_KEY_SIZE, fld[0])) continue;
    c.id = mesh::Identity(pub);
    c.type = uint8_t(std::strtoul(fld[1], nullptr, 10));
    c.flags = uint8_t(std::strtoul(fld[2], nullptr, 10));
    c.out_path_len = uint8_t(std::strtoul(fld[3], nullptr, 10));
    if (std::strlen(fld[4]) == 2 * MAX_PATH_SIZE) mesh::Utils::fromHex(c.out_path, MAX_PATH_SIZE, fld[4]);
    c.last_advert_timestamp = std::strtoul(fld[5], nullptr, 10);
    c.lastmod = std::strtoul(fld[6], nullptr, 10);
    c.gps_lat = int32_t(std::strtol(fld[7], nullptr, 10));
    c.gps_lon = int32_t(std::strtol(fld[8], nullptr, 10));
    snprintf(c.name, sizeof(c.name), "%s", fld[9]);
    c.shared_secret_valid = false;
    if (addContact(c)) ++n;
  }
  std::fclose(f);
  contacts_dirty_ = false;
  return n;
}

bool McNode::saveContactsIfDirty(uint32_t min_interval_ms) {
  if (!sd_ok_ || !contacts_dirty_) return true;
  const uint32_t now = millis();
  if (last_contacts_save_ms_ && now - last_contacts_save_ms_ < min_interval_ms) return true;
  last_contacts_save_ms_ = now;
  mkdir(kDir, 0775);
  FILE* f = std::fopen(kContactsTmp, "w");
  if (!f) return false;
  std::fprintf(f, "# DualMesh MeshCore contacts (tab-separated). The name is the last field.\n");
  ContactsIterator it = startContactsIterator();
  ContactInfo c;
  int n = 0;
  char pub[2 * PUB_KEY_SIZE + 1], path[2 * MAX_PATH_SIZE + 1];
  while (it.hasNext(this, c)) {
    mesh::Utils::toHex(pub, c.id.pub_key, PUB_KEY_SIZE);
    mesh::Utils::toHex(path, c.out_path, MAX_PATH_SIZE);
    std::fprintf(f, "%s\t%u\t%u\t%u\t%s\t%lu\t%lu\t%ld\t%ld\t%s\n", pub, c.type, c.flags,
                 c.out_path_len, path, (unsigned long)c.last_advert_timestamp,
                 (unsigned long)c.lastmod, (long)c.gps_lat, (long)c.gps_lon, c.name);
    ++n;
  }
  std::fflush(f);
  const bool ok = std::ferror(f) == 0;
  std::fclose(f);
  if (!ok) return false;
  std::remove(kContactsFile);
  if (std::rename(kContactsTmp, kContactsFile) != 0) return false;
  contacts_dirty_ = false;
  dm::DLOG.dbg("[MC] %d contacts saved on SD\n", n);
  return true;
}

int McNode::contactsSnapshot(ContactInfo* out, int max) {
  int n = 0;
  ContactsIterator it = startContactsIterator();
  ContactInfo c;
  while (n < max && it.hasNext(this, c)) out[n++] = c;
  // newest first (last changed according to our clock)
  for (int i = 1; i < n; ++i)
    for (int j = i; j > 0 && out[j].lastmod > out[j - 1].lastmod; --j) {
      ContactInfo t = out[j];
      out[j] = out[j - 1];
      out[j - 1] = t;
    }
  return n;
}

// The same time limits as MeshCore's companion firmware (MIT).
uint32_t McNode::calcFloodTimeoutMillisFor(uint32_t airtime) const { return 500 + 16 * airtime; }
uint32_t McNode::calcDirectTimeoutMillisFor(uint32_t airtime, uint8_t path_len) const {
  return 500 + (airtime * 6 + 250) * ((path_len & 63) + 1);
}

}  // namespace dm
