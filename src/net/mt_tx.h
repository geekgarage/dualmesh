// SPDX-License-Identifier: MIT
// DualMesh – minimal Meshtastic sending (built from the public
// protocol description; no .proto files or generated code).
//
// Packet: 16 byte header (dest, sender, packet id, flags, channel hash, next_hop,
// relay_node) + Data protobuf encrypted with AES-CTR (nonce = packet id 64 bit LE +
// sender 32 bit LE). Data: portnum (field 1) + payload (field 2).
// Used by MtNode for all Meshtastic sending (text, NodeInfo, Position, SOS, ...).
//
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {

struct MtChannel;

namespace mt_tx {

// Our node number: CRC-32 of the public key when the identity is ready (setNodeNum),
// otherwise the last 4 bytes of the MAC address.
uint32_t nodeNum();
void setNodeNum(uint32_t n);

static constexpr uint32_t kBroadcast = 0xFFFFFFFFu;

// General packet: Data{portnum, payload, want_response, request_id} to `to` (kBroadcast =
// all), encrypted with the channel's key. id_out = the packet's id. Returns the length (0 = error).
struct Opts {
  uint32_t to = kBroadcast;
  uint8_t hop_limit = 3;
  bool want_ack = false;
  bool want_response = false;
  uint32_t request_id = 0;
  uint32_t id = 0;                    // 0 = random
  const uint8_t* signature = nullptr; // 64 byte XEdDSA (Data felt 10)
};
// Data.bitfield (field 9), which we always send: bit 1 = want_response, bit 0 (ok_to_mqtt) = 0.
// Without the field Meshtastic 2.8 drops packets with hop_start 0 (docs/meshtastic_protokol.md 5).
inline uint32_t bitfieldOf(const Opts& o) { return o.want_response ? 2u : 0u; }
// Data protobuf in plaintext (for PKI encryption or signature). Returns the length.
size_t encodeData(uint32_t port, const uint8_t* payload, size_t n, const Opts& o, uint8_t* out, size_t cap);
// 16 byte header.
void header(uint8_t* out, uint32_t to, uint32_t id, uint8_t hop_limit, bool want_ack, uint8_t hash);
uint32_t newId();
size_t buildData(const MtChannel& ch, uint32_t port, const uint8_t* payload, size_t n, const Opts& o,
                 uint32_t* id_out, uint8_t* out, size_t cap);

// Broadcast text (TEXT_MESSAGE_APP, port 1). Returns the packet's length (0 = error).
size_t buildText(const MtChannel& ch, const char* text, uint8_t hop_limit, uint8_t* out,
                 size_t cap);
// Position (POSITION_APP, port 3): latitude/longitude in degrees x 1e7, altitude in m, unix time
// (0 = unknown), precision_bits (32 = full precision).
size_t buildPosition(const MtChannel& ch, int32_t lat_e7, int32_t lon_e7, int32_t alt_m,
                     uint32_t unix, uint32_t precision_bits, uint8_t hop_limit, uint8_t* out,
                     size_t cap);

}  // namespace mt_tx
}  // namespace dm
