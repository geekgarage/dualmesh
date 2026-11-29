// SPDX-License-Identifier: MIT
// DualMesh – our Meshtastic channels: the primary one (from settings.ini, the default key) and
// those the user has added (/sd/dualmesh/meshtastic/channels.txt, "name<TAB>psk-base64",
// secret). MeshCore's channels are in McNode.
//
// (Earlier the module also found "nearby channels" from heard packets and a word list. That
// was removed at the user's wish 17 Nov 2026: neither MeshCore nor Meshtastic has it
// officially; there is Public/primary and the channels you add yourself. The class name is kept.)
//
// Meshtastic: byte 13 of the header is the channel hash = XOR of the name's bytes XOR XOR of the key's bytes.
// Runs in the loop() task.
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {

class MsgStore;

struct MtChannel {
  char name[24];
  char psk_b64[48];     // as typed/saved ("AQ==" = the default key)
  uint8_t key[32];
  uint8_t klen;         // 0 = no encryption, 16 or 32
  uint8_t hash;
  char conv[20];        // conversation id ("mtc_xxxxxxxx")
};

class ChannelScan {
 public:
  static constexpr int kMaxMt = 8;

  void begin(bool sd_mounted, const char* mt_primary, MsgStore* store);

  // Our Meshtastic channels: 0 = primary, then the added ones.
  int mtChannelCount() const { return n_mtc_; }
  const MtChannel& mtChannel(int i) const { return mtc_[i]; }
  // Add (name 1-11 characters, PSK base64 of 1/16/32 bytes, empty = "AQ=="). Returns the index or -1.
  int addMtChannel(const char* name, const char* psk_b64, const char** note);
  // Delete channel no. i (not the primary one, which is set in Settings) and save.
  bool removeMtChannel(int i);
  uint32_t version() const { return version_; }

  void dump() const;  // our channels in the log ([CHANNEL], monitor 'k')

 private:
  bool parseMt(const char* name, const char* psk_b64, MtChannel& out, const char** note) const;
  bool saveMt() const;

  MtChannel mtc_[kMaxMt] = {};
  int n_mtc_ = 0;
  char mt_primary_[24] = "";
  bool sd_ = false;
  MsgStore* store_ = nullptr;
  uint32_t version_ = 0;
};

}  // namespace dm
