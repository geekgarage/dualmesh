# The Meshtastic protocol – facts for DualMesh

This document describes **facts** about Meshtastic's radio protocol that DualMesh must know to
be able to talk to Meshtastic nodes: byte formats, constants, field numbers and the steps of the
algorithms. It is written in our own words from the public documentation and an analysis of the
Meshtastic firmware (v2.8.2, GPL-3.0) after the clean room decision of 17 Nov 2026 (see
`DEVELOPMENT.md`). The document contains no code, comments or structure from Meshtastic.
DualMesh's code is written from this document. When the Meshtastic part is finished, our
code is compared with Meshtastic's to make sure the GPL license is not broken.

All integers are little-endian unless stated otherwise.

## 1. Radio packet

16 byte header in plaintext, then the encrypted payload (at most 239 bytes, 255 in all).

| Byte | Field |
| --- | --- |
| 0-3 | `to`: the recipient's node number; `0xFFFFFFFF` = all |
| 4-7 | `from`: the sender's node number |
| 8-11 | `id`: packet id (random, not 0) |
| 12 | flags: bits 0-2 hop_limit, bit 3 want_ack, bit 4 via_mqtt, bits 5-7 hop_start |
| 13 | channel hash; 0 for PKI-encrypted DMs |
| 14 | next_hop (last byte of the next hop; 0 = flood) |
| 15 | relay_node (last byte of the node that sent the packet last) |

Hops = hop_start - hop_limit.

## 2. Channel encryption (AES-CTR)

- Key: the channel's PSK (16 bytes = AES-128, 32 bytes = AES-256, 0 = no encryption). A 1 byte PSK:
  0 = none, 1 = the default key, 2-255 = the default key with the last byte increased by (value - 1).
- Nonce (16 bytes): bytes 0-7 the packet id as a 64-bit number, bytes 8-11 the sender's node number, bytes 12-15
  the block counter (starts at 0, 4 byte counter).
- Channel hash: XOR of the name's bytes XOR XOR of the key's bytes. Empty name = the preset name.
- (2.8.1+, experimental: AES-CCM channel with a 12 byte tag, AAD = from and to; not used yet.)

## 3. Node identity and node number

- Each node has an X25519 key pair. The private key is "clamped" before use: byte 0 `&= 0xF8`,
  byte 31 `= (byte 31 & 0x7F) | 0x40`. The public key = X25519(private, the base point 9).
- **From 2.8: node number = CRC-32 of the 32 byte public key** (standard CRC-32 as in
  zlib/IEEE 802.3: polynomial 0xEDB88320 reflected, start 0xFFFFFFFF, final XOR 0xFFFFFFFF).
  Before a key exists, and in older versions (measured: 2.7.26), the node number is the last 4 bytes
  of the MAC address (e.g. MAC ..:..:aa:bb:cc:dd = !aabbccdd). The node number is arbitrary for other
  nodes: 2.7.26 accepted our CRC-based number without further ado (measured 17 Nov 2026).
- The node's id text is `!` + the node number as 8 lower-case hex digits.

## 4. PKI-encrypted DMs (from 2.5)

- Used only for packets we send ourselves to one specific node when we know its public key,
  and not for the ports TRACEROUTE (70), NODEINFO (4), ROUTING (5) and POSITION (3).
- Shared key = SHA-256( X25519(our private key, the recipient's public key) ), 32 bytes.
- Encryption: **AES-256-CCM** (RFC 3610) with L = 2 (13 byte nonce), tag M = 8 bytes, no AAD.
- Nonce: start with the 16 byte channel nonce (packet id 64 bit, sender 32 bit); a random
  4 byte "extra nonce" is written over bytes 4-7. CCM uses the first 13 bytes.
- Payload on the radio: ciphertext || tag (8 bytes) || extra nonce (4 bytes). Overhead 12 bytes.
- If the recipient's key is not known (e.g. older firmware before 2.5, if NodeInfo has no public_key),
  the DM is sent as an ordinary channel packet (AES-CTR with the channel's key, `to` = the recipient);
  everyone on the channel can then read it.
- The header's channel hash is 0. The recipient tries PKI when hash = 0, `to` = us, and the packet has
  more than 12 bytes of payload; it uses the sender's known public key. If the tag check does not
  succeed, the packet is not for us/not readable.

## 5. Data (protobuf inside the decrypted payload)

| Field | Name | Type |
| --- | --- | --- |
| 1 | portnum | varint |
| 2 | payload | bytes |
| 3 | want_response | varint (bool) |
| 4 | dest | fixed32 |
| 5 | source | fixed32 |
| 6 | request_id | fixed32 |
| 7 | reply_id | fixed32 |
| 8 | emoji | fixed32 (reaction when ≠ 0) |
| 9 | bitfield | varint (bit 0 ok_to_mqtt, bit 1 want_response) |
| 10 | xeddsa_signature | bytes (64) |

**bitfield is required in practice (2.8, seen 22 Nov 2026):** firmware from 2.5 always sets
bitfield in its own packets. A received packet with hop_start = 0 and without bitfield is taken to come
from firmware before 2.3 (which did not know hop_start) and is dropped after decoding ("hop_start
invalid/missing"). That hits ACKs with hop_limit 0 in particular. So always send field 9 (also with
the value 0); in the signature it counts as "bitfield present" (section 6).

Ports: 1 text, 3 Position, 4 NodeInfo (User), 5 Routing, 67 Telemetry, 70 Traceroute.

User (port 4): 1 id (text), 2 long_name, 3 short_name, 4 macaddr, 5 hw_model, 6 is_licensed,
7 role, 8 public_key (32 bytes), 9 is_unmessagable. hw_model 50 = T-Deck, 43 = Heltec V3.
Roles: 0 CLIENT, 1 CLIENT_MUTE, 2 ROUTER, 4 REPEATER, 5 TRACKER, 6 SENSOR.

Position (port 3): 1 latitude_i (sfixed32, degrees × 1e7), 2 longitude_i, 3 altitude (int32),
4 time (fixed32), 23 precision_bits (32 = exact).

Routing (port 5): 1 route_request, 2 route_reply, 3 error_reason (varint). Error codes: 0 NONE (=
ACK), 1 NO_ROUTE, 2 GOT_NAK, 3 TIMEOUT, 5 MAX_RETRANSMIT, 6 NO_CHANNEL, 7 TOO_LARGE, 8
NO_RESPONSE, 9 DUTY_CYCLE_LIMIT, 32 BAD_REQUEST, 33 NOT_AUTHORIZED, 34 PKI_FAILED, 35
PKI_UNKNOWN_PUBKEY, 36 ADMIN_BAD_SESSION_KEY, 37 ADMIN_PUBLIC_KEY_UNAUTHORIZED (admin from a
key the node does not have as an admin key). Routing also has a newer optional `ack_proof` field (see 8).

Telemetry (port 67): 1 time, 2 device_metrics (1 battery_level, 2 voltage float, 3
channel_utilization, 4 air_util_tx, 5 uptime_seconds).

## 6. XEdDSA signature (from 2.8)

- The signature is in Data field 10 (64 bytes). It covers a buffer built in a fixed way (not the
  protobuf itself): version (1 byte, 0x01) | from | id | to | portnum | request_id | reply_id |
  emoji | bitfield (0 if not set) (all 4 bytes LE) | flags (1 byte: bit 0 want_response, bit 1
  bitfield present) | Data.payload. Header length 34 bytes.
- The key is the node's X25519 key converted to Ed25519 per the XEdDSA specification (Signal): scalar a
  = the clamped private key, A = a·B; if A has sign bit 1, -a is used (mod the group order), so A
  always has sign bit 0. Signing: r = SHA-512(0xFE || 31 × 0xFF || a || M || Z) mod q (Z =
  64 random bytes), R = r·B, h = SHA-512(R || A || M) mod q, s = r + h·a mod q, signature = R || s.
- Verification = ordinary Ed25519 verification with A, where A is derived from the public
  X25519 key u as y = (u - 1)/(u + 1) mod p with sign bit 0.
- **First contact:** a node that does not know our key yet accepts it from a signed
  NodeInfo when the signature matches and CRC-32 of the key = the sender's node number. Unsigned
  NodeInfo is still accepted in the default policy (TOFU), unless the node has signed before
  ("Balanced") or the policy is "Strict".
- A known node that suddenly has another key is ignored.
- Traceroute is not signed (every hop changes it).

## 7. ACK, NAK and retransmission

- A packet with want_ack to us is answered with Routing (port 5) to the sender: error_reason 0 (ACK)
  and `request_id` = the received packet's id. Routing is never sent PKI-encrypted, but on the channel
  (the primary channel for errors such as NO_CHANNEL and PKI_UNKNOWN_PUBKEY).
- Observed with 2.8.2 (17 Nov 2026): a NAK (e.g. 37 on an admin request) comes with
  want_ack and is retransmitted until it is itself acknowledged with an ACK. An ACK (error 0) never has want_ack.
- If a want_ack packet to us cannot be decrypted with PKI, the answer is NAK PKI_UNKNOWN_PUBKEY (35);
  if it cannot be decoded at all, NO_CHANNEL (6), both on the primary channel.
- The sender retransmits a want_ack packet until an ACK/NAK with request_id = the packet's id arrives
  (unicast: 3 attempts in all). If the sender hears its own packet relayed by another node,
  that is an "implicit ACK" for broadcast and stops retransmissions (for a DM: only delivered to the network,
  not to the recipient).
- **Next-hop routing (2.6+, seen with 2.8.2 22 Nov 2026):** a DM with `next_hop` set (byte 14 ≠ 0)
  is retransmitted by the sender (3 attempts in all), also when want_ack is 0, e.g. an answer to a
  request. If the packet is for us, `next_hop` = the last byte of our node number and
  hop_limit > 0, the recipient answers with an ACK (Routing, error 0, request_id = the packet's id) with
  hop_limit 0, on the same channel as the packet (for PKI: the primary one). Otherwise the packet is repeated, and
  the sender finally reports MAX_RETRANSMIT to itself.
- Wait before retransmission ≈ 2 × the packet's airtime + the contention window's slots + processing time
  (for LongFast typically a few seconds).

## 8. ACK proof (Routing.ack_proof, 2.8, guidance only)

- proof = the first N bytes of HMAC-SHA256(shared key, "ack" || ackFrom || ackTo || request_id
  || Routing bytes without ack_proof). Only for PKI packets. In 2.8.2 an ACK without proof is accepted, so
  the field is optional for us for now.

## 9. Relaying (flood)

- Roles: CLIENT (0) relays others' packets; CLIENT_MUTE (1) never. Also a
  "rebroadcast mode": ALL (everything, also packets on channels the node cannot read), LOCAL_ONLY (only
  packets the node can decode on its own channels, plus PKI DMs between known nodes), NONE.
- Conditions for relaying: the packet is neither to us nor from us, hop_limit > 0, id ≠ 0,
  it has not been seen before (history of (from, id)), and next_hop is 0 (flood) or the last byte
  of our node number.
- The relayed packet is the same (same id, same encrypted payload); only the header changes:
  hop_limit - 1, hop_start unchanged, want_ack/via_mqtt unchanged, relay_node = the last byte of our
  node number. If we send by next_hop, next_hop is set to our known next hop or 0 (flood).
- Wait before relaying (CLIENT): 2 × CWmax × slot + random(0 .. 2^CW - 1) × slot, where
  CW = a linear mapping of the received SNR from [-20, 10] dB to [CWmin = 3, CWmax = 8] (weak
  signal = short wait). slot = (NUM_SYM_CAD + 0.5) × Tsym + 7.6 ms with NUM_SYM_CAD = 2
  (at least 2.25 symbols); Tsym = 2^SF / BW (ms, BW in kHz). LongFast: Tsym 8.19 ms, slot ≈ 28 ms,
  wait ≈ 0.45-7.6 s. ROUTER waits only random(0 .. 2 × CW - 1) × slot.
- If a CLIENT hears the packet sent by another node while its own copy is waiting, the copy is cancelled. If it hears
  a copy with more hops left than the waiting one, the waiting one is replaced by the new one (still
  hop_limit - 1).
- If the node hears an answer/ACK (Data with request_id) to a DM that is not to it, a waiting
  relay of the original DM (from = the answer's to, id = request_id) is cancelled.
- If the original sender repeats the packet itself (hop_start = hop_limit, i.e. 0 hops), and our
  copy is already sent, it is relayed again; if the packet is to us with want_ack, the ACK is sent again.
- Answers (e.g. ACK) use hop_limit = used hops + 2, but at most the normal hop_limit (3).
- Wait before retransmitting own packets: 2 × airtime + (2^CW + 2 × CWmax + 2^5) × slot +
  4500 ms, CW from the channel utilization (3-8).

## 10. Own telemetry (port 67)

- Telemetry: 1 time (fixed32, unix time), 2 device_metrics: 1 battery_level (varint, 0-100; 101 =
  power supply/charger), 2 voltage (float, V), 3 channel_utilization (float, %), 4 air_util_tx
  (float, %), 5 uptime_seconds (varint).
- Sent as a broadcast without want_response, by default every 30 minutes (1800 s). No position.
- A request (Telemetry with want_response) is answered with our DeviceMetrics to the asker
  (request_id = the request's id); a multi-hop broadcast request is only answered by
  ROUTER/SENSOR.

## 11. Traceroute (port 70)

- The payload is RouteDiscovery: 1 route (repeated fixed32, node numbers toward the target), 2 snr_towards
  (repeated int32, SNR × 4 per hop toward the target), 3 route_back (repeated fixed32, the way back),
  4 snr_back (repeated int32). Repeated numbers are normally sent "packed" (a field with a length), but a
  recipient must also be able to read them one by one. Negative int32 are 10 byte varints. At most 8 per list.
- Request: Data port 70 with want_response, request_id 0, sent directly to the target (never
  PKI-encrypted, never signed). Each node that relays it changes the payload: first
  "unknown hops" are inserted, so the number of route entries = the number of hops the packet has taken (unknown node =
  0xFFFFFFFF, unknown SNR = -128), then the node's own SNR (received SNR × 4, rounded,
  -127..127) and its node number are added.
- The target does the same, but adds only its SNR (not its number), and answers the sender with
  RouteDiscovery in a Data port 70 with request_id = the request's id. On the way back,
  route_back/snr_back are used in the same way; the sender finally adds its own SNR to snr_back.
- A broadcast request that has already taken hops (hop_limit < hop_start) is not answered.

## 12. The phone API over Bluetooth (the app)

**GATT service** `6ba1b218-15a8-461f-9fa8-5dcae273eafd` with three characteristics:
ToRadio `f75c76d2-129e-4dad-a1dd-7866124401e7` (write: one ToRadio protobuf per write),
FromRadio `2c55e69e-4993-11ed-b878-0242ac120002` (read: one FromRadio per read; empty = nothing new;
during the startup sequence a read must not be empty), FromNum `ed9da18c-a800-4f66-a670-aa7547e34453`
(read/notify: uint32 counter, notified when there is something new in FromRadio). Pairing with a PIN.

**ToRadio:** 1 packet (MeshPacket), 3 want_config_id (uint32), 4 disconnect (bool), 7 heartbeat.
**FromRadio:** 1 id, 2 packet, 3 my_info, 4 node_info, 5 config, 7 config_complete_id, 8 rebooted,
9 moduleConfig, 10 channel, 11 queueStatus, 13 metadata.

**Startup sequence** after want_config_id = n: my_info, own node_info, metadata, channel for each
of the 8 slots (also empty ones, role DISABLED), config (one per type), moduleConfig, the other nodes'
node_info, config_complete_id = n. After that received packets are sent as FromRadio.packet.
Newer apps ask in two rounds: n = 69420 means only the configuration (everything above except the
other nodes' node_info), n = 69421 only the nodes (own node_info, the other nodes', then complete).
Other values: everything in one round. Heartbeat (ToRadio 7): nonce 1 = the node broadcasts its
NodeInfo; otherwise the node answers with a queueStatus at the app's next read (it comes before
everything else). Without that answer the Meshtastic app (Android) closes the connection after about 87 s
(observed: HCI reason 0x13 from the phone) and connects again.

**QueueStatus** (FromRadio 11), sent after each packet from the app: 1 res (int32, 0 = ok),
2 free (free slots), 3 maxlen, 4 mesh_packet_id (the packet's id).

**MeshPacket:** 1 from (fixed32), 2 to (fixed32), 3 channel (index), 4 decoded (Data), 5 encrypted,
6 id (fixed32), 7 rx_time (fixed32), 8 rx_snr (float), 9 hop_limit, 10 want_ack, 11 priority,
12 rx_rssi (int32), 14 via_mqtt, 15 hop_start, 16 public_key, 17 pki_encrypted, 18 next_hop,
19 relay_node.
**MyNodeInfo:** 1 my_node_num, 8 reboot_count, 11 min_app_version (30200), 12 device_id (bytes),
13 pio_env, 14 firmware_edition, 15 nodedb_count.
**NodeInfo:** 1 num, 2 user (User), 3 position, 4 snr (float), 5 last_heard (fixed32), 6
device_metrics (DeviceMetrics), 7 channel, 9 hops_away, 10 is_favorite.
**DeviceMetadata:** 1 firmware_version (text), 2 device_state_version, 3 canShutdown, 4 hasWifi,
5 hasBluetooth, 7 role, 8 position_flags, 9 hw_model, 11 hasPKC, 12 excluded_modules.
**Channel:** 1 index, 2 settings (ChannelSettings: 2 psk, 3 name, 4 id, 5 uplink, 6 downlink), 3
role (0 DISABLED, 1 PRIMARY, 2 SECONDARY).
**Config:** 1 device (1 role, 6 rebroadcast_mode, 7 node_info_broadcast_secs), 2 position (1
position_broadcast_secs, 4 gps_enabled), 6 lora (1 use_preset, 2 modem_preset, 7 region, 8
hop_limit, 9 tx_enabled, 10 tx_power, 11 channel_num), 7 bluetooth (1 enabled, 2 mode, 3 fixed_pin),
8 security (1 public_key, 9 packet_signature_policy). ConfigType: 0 device, 1 position, 2 power,
3 network, 4 display, 5 lora, 6 bluetooth, 7 security.
**The app's own settings** are sent as AdminMessage (port 6) to our own node number with
want_response; the answer is an AdminMessage from us with request_id: 1 get_channel_request (index + 1),
2 get_channel_response, 3 get_owner_request, 4 get_owner_response (User), 5 get_config_request
(ConfigType), 6 get_config_response, 12 get_device_metadata_request, 13 ..._response, 32 set_owner,
33 set_channel, 34 set_config, 38 remove_by_nodenum, 39 set_favorite_node, 43 set_time_only,
64 begin_edit_settings, 65 commit_edit_settings, 97 reboot_seconds.
**Delivery status to the app:** for a packet with want_ack a Routing (port 5, request_id =
the packet's id) is sent from the recipient (ACK/NAK), or, for broadcast, a locally made Routing with error 0 when
we hear the packet relayed ("implicit ACK"); if it is given up after retransmissions: error 5
(MAX_RETRANSMIT).

## 13. Waypoint (port 8)

1 id (uint32), 2 latitude_i (sfixed32, degrees × 1e7), 3 longitude_i, 4 expire (unix time, 0 =
never), 5 locked_to (node number, 0 = anyone may change it), 6 name (≤ 30), 7 description (≤ 100), 8 icon
(fixed32, a Unicode character, e.g. an emoji). Normally sent as a broadcast on a channel. The same id = an update;
expire in the past = delete.
