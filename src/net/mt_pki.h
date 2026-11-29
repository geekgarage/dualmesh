// SPDX-License-Identifier: MIT
// DualMesh – Meshtastic identity and PKI (phase 3, step 3). Written from
// docs/meshtastic_protokol.md (sections 3, 4 and 6); no code from Meshtastic.
//
//   - X25519 key pair, saved encrypted in /sd/dualmesh/meshtastic/identity.txt (secret file).
//   - Node number = CRC-32 of the public key.
//   - PKI DMs: shared key = SHA-256(X25519), AES-256-CCM (L=2, 8 byte tag), 4 byte extra
//     nonce after the tag.
//   - XEdDSA: signature of NodeInfo (and other packets) with the X25519 key converted to Ed25519.
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {
namespace mt_pki {

// Load the key from SD (or make a new one and save it). Requires the SD encryption to be unlocked.
// false = no key (without SD: a temporary key for this boot).
bool begin(bool sd);
bool ready();
const uint8_t* publicKey();  // 32 byte
uint32_t nodeNum();          // CRC-32 of the public key

uint32_t crc32(const uint8_t* d, size_t n);

// PKI encryption of a Data protobuf for `peer` (32 byte public key).
// out gets ciphertext || tag(8) || extra nonce(4); returns the length (n + 12) or 0.
size_t encrypt(const uint8_t* peer, uint32_t from, uint32_t id, const uint8_t* plain, size_t n, uint8_t* out);
// Omvendt: in = ciffertekst || tag || ekstra nonce (n byte i alt). Returnerer klartekstens
// length (n - 12), or -1 if the tag does not match.
int decrypt(const uint8_t* peer, uint32_t from, uint32_t id, const uint8_t* in, size_t n, uint8_t* out);

// XEdDSA signature (64 bytes) of the fixed signature buffer for a Data message.
struct SignFields {
  uint32_t from, id, to, portnum, request_id, reply_id, emoji, bitfield;
  bool has_bitfield, want_response;
  const uint8_t* payload;
  size_t payload_len;
};
bool sign(const SignFields& f, uint8_t sig[64]);
bool verify(const uint8_t* peer_x25519, const SignFields& f, const uint8_t sig[64]);

// Self-test: CCM back and forth, sign/verify, CRC-32 known value.
bool selfTest();

}  // namespace mt_pki
}  // namespace dm
