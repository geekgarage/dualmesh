# DualMesh – requirements specification for the T-Deck Plus

Nov 14, 2026

## Purpose and license

DualMesh is a new firmware for the LilyGo T-Deck Plus that speaks MeshCore and Meshtastic with one radio, plus Bluetooth, an MQTT bridge and offline maps. We write everything ourselves; no code from Trail Mate (AGPL) is reused.

| Component | License | Consequence for us |
| --- | --- | --- |
| [MeshCore](https://github.com/meshcore-dev/MeshCore) | MIT | May be used directly as a library, also in closed or MIT-licensed code. Only the copyright notice must be included. |
| Meshtastic firmware | GPL-3.0 | No code is copied. |
| [Meshtastic protobufs](https://jsr.io/@meshtastic/protobufs) | GPL-3.0-only | If we use their .proto files or generated code, the firmware becomes GPL when distributed. |
| The name Meshtastic | Trademark | May only be used to describe compatibility, not as a product name. |
| [RadioLib](https://github.com/jgromes/RadioLib) | MIT | Can be used, but the scheduler has its own faster SX1262 driver. |

**Decision (15 Nov 2026):** DualMesh is released under MIT. The Meshtastic part is written from the public protocol documentation with a handwritten protobuf encoder for the few messages we use, instead of including their .proto files. Whether that is enough to keep the code free of the GPL is a legal question; I am not a lawyer. The simple alternative is to release the whole project as GPL-3.0, and the question disappears.

## Hardware: T-Deck Plus

Everything runs on one ESP32-S3 with 8 MB PSRAM and one SX1262 radio, so radio time and the SPI bus are the scarce resources ([LilyGo wiki](https://wiki.lilygo.cc/products/t-deck-series/t-deck-plus/)).

| Part | Specification | Meaning for the design |
| --- | --- | --- |
| MCU | ESP32-S3FN16R8, 2 cores, 240 MHz | Radio task on one core, UI/map/WiFi on the other |
| Memory | 16 MB flash, 8 MB PSRAM | Firmware + two protocol stacks + map cache fit |
| Radio | SX1262, up to +22 dBm | One radio: requires the scheduler |
| GPS | u-blox MIA-M10Q on the Grove pins | Grove cannot be used for an extra radio module |
| Screen | 2.8" ST7789, 320×240, GT911 touch | Shares the SPI bus with the radio and the SD card |
| Input | QWERTY via I²C (ESP32-C3), trackball | – |
| Storage | microSD | Map tiles and message archive |
| Sound | ES7210, microphone, speaker | Later features |
| Power | 2000 mAh | The scheduler's LowPower mode matters |
| Wireless | WiFi 4 + Bluetooth 5 LE | WiFi and BLE share the 2.4 GHz radio |

Two hardware risks must be resolved on the device:

- **Shared SPI bus:** Long screen transfers must not hold up the radio. The screen must draw in small chunks (LVGL partial buffers), so radio commands wait at most about 1 ms.
- **TCXO:** If the LoRa module has a TCXO, the radio must stay in STDBY\_XOSC between switches, otherwise every startup costs several milliseconds. Voltage and pins are verified against LilyGo's schematic.

## MeshCore: what is required

MeshCore is the cheap half: the library is MIT-licensed, so we use it directly and let it send and receive through our scheduler instead of talking to the radio itself. Where the library connects to the radio (its Radio abstraction) must be confirmed in the source code.

**The protocol** ([packet format](https://docs.meshcore.io/packet_format/), [channels and keys](https://docsearch.algolia.com/mcp/docs/repo/meshcore-dev/meshcore))

- Packet: 1 byte header (route type, payload type, version), optional 4 byte transport codes, path up to 64 bytes, payload up to 184 bytes.
- Payload types: REQ, RESPONSE, TXT\_MSG, ACK, ADVERT, GRP\_TXT, GRP\_DATA, ANON\_REQ, PATH, TRACE, MULTIPART, CONTROL, RAW\_CUSTOM.
- Identity: Ed25519 key pair. Direct messages: X25519 ECDH, AES-128-ECB and a 2 byte HMAC-SHA256.
- Channels: a public channel with a known key, hashtag channels with key = the first 16 bytes of SHA-256("#name"), private channels with a random key.
- Routing: the first message floods and learns the path, after that it is sent directly along the path. Channel messages always flood.
- Radio in EU/UK Narrow: 869.618 MHz, 62.5 kHz, SF8, CR 4/8, sync word 0x12. From version 1.16.0 the preamble is 32 symbols below SF9; older nodes send 16 ([MeshCore 1.16.0](https://meshcore.at/en/news/fw-1-16-0)).

**Features as in the original companion firmware**

- [ ] Contacts from adverts, own adverts (zero-hop and flood) with name and GPS position
- [ ] Direct messages with ACK, retransmission and path learning
- [ ] Public channel, hashtag channels and private channels
- [ ] Room servers: login and fetch stored messages
- [ ] Remote administration of repeaters: login, status, telemetry, CLI
- [ ] Trace, so you can see the path and SNR per hop
- [ ] Regions via transport codes
- [ ] The companion protocol over BLE and USB, so the MeshCore app works (see Bluetooth)
- [ ] Built-in UI on the T-Deck: conversations, channels, contacts, map

The repeater role is not turned on by default on a handheld device: it would use airtime from the shared 10 % quota.

## Meshtastic: what is required

Meshtastic is the expensive half: there is no reusable code under a permissive license, so the whole stack is written from the documentation.

**The protocol** ([overview](https://meshtastic.org/docs/overview/), [encryption](https://meshtastic.org/docs/development/reference/encryption-technical/), [routing](https://meshtastic.org/docs/overview/mesh-algo/))

- A 16 byte radio header in plaintext: destination, sender, packet ID, flags (hop limit, want ack, via MQTT, hop start), channel hash, next hop, relay node. Payload at most 239 bytes.
- Content: protobuf `Data` with a port number (text, position, nodeinfo, telemetry, routing, traceroute, admin and others).
- Channels: AES-CTR with the channel's PSK (16 bytes = AES-128, 32 bytes = AES-256). Nonce = packet ID (8 bytes) + sender (4 bytes) + block counter. The default channel uses the known key `AQ==`. From 2.8.1 a channel can use AES-CCM with a 12 byte tag.
- Direct messages (PKI, from 2.5): X25519 key exchange, AES-256-CCM with an 8 byte tag and a 4 byte extra nonce. Packets can be signed with XEdDSA (from 2.8).
- Routing: managed flooding with a random delay weighted by SNR, the hop limit is counted down. Direct messages use next-hop when the route is learned.
- Radio in EU\_868 LongFast: 869.525 MHz, 250 kHz, SF11, CR 4/5, sync word 0x2B, preamble 16 symbols. The EU has a 10 % duty cycle over a rolling hour.

**Features as in the original firmware (client role)**

- [ ] Text on channels and as direct messages, with ACK/NAK and retransmission
- [ ] PKI: own key, learn others' keys from NodeInfo, encrypted DMs
- [ ] NodeInfo, Position and device telemetry out and in
- [ ] Node database with SNR, hops, last heard, position
- [ ] Rebroadcast according to the Meshtastic rules (the roles CLIENT and CLIENT\_MUTE)
- [ ] Traceroute
- [ ] Up to 8 channels with their own keys
- [ ] Phone API over BLE, so the Meshtastic app works (see Bluetooth)
- [ ] Remote administration (admin messages), waypoints, Store & Forward, range test: later phases

The phone API is the largest single task: the app expects the whole configuration exchange (MyNodeInfo, node list, Config, ModuleConfig, channels) before it works.

## Radio scheduler

The scheduler is written and simulated. It catches every packet it can possibly catch: in the simulation the loss equals the share of time the radio is already busy with a packet on the other network. No solution with one radio can avoid that loss.

**How it works**

1. For each network, the worst-case preamble duration is computed (Meshtastic 131 ms, MeshCore SF8 with older nodes 65.5 ms).
2. From that comes a deadline: the latest time for the next CAD listen if a packet must not slip past.
3. The scheduler always listens on the network whose deadline comes first (Earliest Deadline First). That works for all combinations of frequency, bandwidth, SF and preamble.
4. CAD runs in CAD\_RX mode: on a hit the radio chip goes into receive by itself without waiting for the processor.
5. If the plan does not work out, the scheduler automatically shortens the longest CAD (fewer symbols) until it does. With Meshtastic SF11 and MeshCore SF8 the Meshtastic CAD goes from 4 to 2 symbols.
6. Profiles with an identical channel are merged, and with only one network the radio runs in ordinary continuous receive.
7. Sending listens first (listen before talk) and respects a shared 10 % quota, because 869.525 and 869.618 MHz are in the same EU sub-band.

Two modes: **MaxSensitivity** listens continuously and gives more chances per preamble. **LowPower** starts each CAD as late as possible and lets the radio rest in between; it uses about 30–40 % less radio time without a noticeably larger loss.

**Simulation result** (2 hours per line, MeshCore SF8 with a mixed 16/32 preamble, loss measured against a dedicated radio per network)

| Channel load per network | Loss Meshtastic | Loss MeshCore | Radio active in LowPower |
| --- | --- | --- | --- |
| 2 % | 2.0 % | 0.7 % | 57 % |
| 5 % | 5.2 % | 4.8 % | 59 % |
| 15 % | 11.4 % | 9.5 % | 66 % |
| 30 % | 21.7 % | 18.9 % | 72 % |

With only new MeshCore nodes (32 symbols), only older nodes (16) or MeshCore on SF7 the numbers are within 1–2 percentage points of the table. Mesh networks typically relay messages via several nodes, so the loss the user notices is lower.

**Sensitivity that must be measured on hardware** (5 % load)

- If CAD only catches 90 % of the preambles, the loss rises to 12.5 % for Meshtastic and 5.3 % for MeshCore. The CAD settings must therefore be fine-tuned on the device.
- 1 % false CAD alarms give 13.8 % and 10.6 % loss. The next optimization is to abort reception at once when the chip sees no preamble.
- Own sending every 30 seconds gives 7.0 % and 5.6 % loss.

The code is in the project package: the core (`radio_scheduler`), the SX1262 driver for ESP-IDF and the simulator. The core and the simulator are compiled and run; the driver is only syntax-checked and not tested on a T-Deck.

## Bluetooth to mobile

The T-Deck can offer both official apps at once, because they each use their own BLE service. Each app only sees its own network.

|  | The MeshCore app | The Meshtastic app |
| --- | --- | --- |
| Service | Nordic UART, `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` | `6ba1b218-15a8-461f-9fa8-5dcae273eafd` |
| Format | Binary frames: 1 byte type + data, at most 172 bytes | Protobuf ToRadio / FromRadio / FromNum |
| Startup | CMD\_APP\_START, then device info and contacts | want\_config: MyNodeInfo, nodes, Config, channels, config\_complete |
| Security | Bonding with PIN (MITM protection) | Bonding with PIN |
| Work | Moderate: the protocol is documented, and the MeshCore library has contacts and messages | Large: the whole configuration model must be mimicked |

Sources: [MeshCore companion protocol](https://docs.meshcore.io/companion_protocol/), [Meshtastic client API](https://meshtastic.org/docs/development/device/client-api/).

The ESP32-S3 can handle two simultaneous BLE connections with NimBLE, but BLE and WiFi share the 2.4 GHz radio. During a large map download over WiFi, BLE can become slow. An alternative is a separate DualMesh app that shows both networks in one inbox; that is a larger project and belongs in a later phase.

## MQTT bridge

The bridge uses one shared topic format for both networks. Network, message type and channel are both in the topic and in the JSON content, so you can filter in e.g. Home Assistant or Node-RED.

**Topics** (`<root>` = e.g. `dualmesh/<device id>`)

| Direction | Topic | Content |
| --- | --- | --- |
| Received | `<root>/rx/<net>/chan/<channel>` | Channel message |
| Received | `<root>/rx/<net>/dm/<sender>` | Direct message to us |
| Send | `<root>/tx/<net>/chan/<channel>` | Text out on a channel |
| Send | `<root>/tx/<net>/dm/<recipient>` | Direct message out |
| Status | `<root>/status` | Online, battery, GPS fix, queue length |

`<net>` is `meshcore` or `meshtastic`. Channel names are URL-encoded, so `#test` becomes `%23test`.

**Example of a received message**

```json
{"net":"meshcore","type":"chan","channel":"Public","from":"a1b2c3d4","from_name":"Jens T-Deck","text":"Hello","rssi":-97,"snr":6.5,"hops":2,"ts":1794665954}
```

Rules:

- Only messages we can decrypt ourselves are sent out. Raw encrypted packets can be turned on for debugging.
- The bridge must not send MQTT messages out on LoRa without them counting toward the 10 % quota. Otherwise both networks could be flooded from the internet.
- Optional: Meshtastic's own format (`msh/EU_868/2/e/<channel>/!<node id>`, protobuf `ServiceEnvelope`) for compatibility with existing Meshtastic tools ([Meshtastic MQTT](https://meshtastic.org/docs/software/mqtt/)). MeshCore has no official MQTT format in the firmware.
- Broker: your own, e.g. Mosquitto in a container on a home server, with TLS and username/password. The bridge only runs when the T-Deck is on WiFi.

## Map

The map shows the own GPS position and nodes from both networks. At home you choose an area and a zoom range on the T-Deck, and the tiles are downloaded over WiFi to the SD card. The source server must not be OpenStreetMap's own, though.

**Allowed source.** OpenStreetMap's tile server forbids pre-downloading for offline use and blocks clients that do it ([OSM tile policy](https://operations.osmfoundation.org/policies/tiles/)). Options:

| Source | Advantage | Disadvantage |
| --- | --- | --- |
| Own tile server (e.g. Protomaps PMTiles or tileserver-gl with OSM data) | No limits, also works for friends | Must be set up and updated |
| A commercial provider that allows offline (e.g. with an API key) | No operations | Price and terms must be checked |
| Tiles prepared on a PC and copied to SD | Simple | Not "directly on the T-Deck" |

**Resolution = zoom level.** The user chooses an area and the highest zoom; the T-Deck shows the number of tiles and the expected size before the download. Computed numbers for 256 pixel tiles:

| Area | Zoom | Number of tiles | About size at 20 KB/tile |
| --- | --- | --- | --- |
| 20 × 20 km (e.g. Odense) | 10–14 | 350 | 7 MB |
| 20 × 20 km | 10–15 | 1,250 | 25 MB |
| 20 × 20 km | 10–16 | 4,731 | 95 MB |
| All of Denmark | 6–12 | 7,680 | 150 MB |
| All of Denmark | 6–13 | 29,984 | 600 MB |

The tile count is computed; 20 KB per tile is an estimate that depends on the map style and format. Tiles are stored in a single pack file per area (e.g. PMTiles or MBTiles) rather than thousands of small files, because FAT on SD cards is slow with many files.

Requirements:

- [ ] A download can be paused and resumed and runs in the background while LoRa keeps running
- [ ] A list of downloaded areas with size and date; delete an area
- [ ] The map works fully offline, with position, heading and nodes from both networks
- [ ] Keyboard layouts with special characters per physical key (an overlay above the input, chosen with
      the trackball or touch); more layouts can be installed from the settings and downloaded from
      GitHub (`keyboards/index.txt` + `<id>.kbd`), saved on SD
- [ ] The own position is only shared when the user has turned it on (default off), and other nodes cannot
      fetch it via requests (Meshtastic Position/NodeInfo, MeshCore adverts/telemetry),
      BLE apps or MQTT when it is turned off
- [ ] Raster tiles in the first version; vector tiles may come later if the performance allows it

## Trackball

The trackball's sensitivity must be adjustable, because it can feel wild. It gives short pulses for each direction, and the firmware itself decides how many pulses make one step on the screen.

| Setting | What it does | Default |
| --- | --- | --- |
| Sensitivity (1–10) | Number of pulses per step in lists and menus. A low value = more pulses required, calmer movement | 5 |
| Acceleration (off, low, high) | Fast rolls move several steps, slow rolls exactly one | Low |
| Map sensitivity | A separate setting for panning on the map | 5 |
| Dead zone | Ignores single stray pulses, so a light touch does not move the cursor | On |
| Click delay | Suppresses movement right after a click, so you do not hit the wrong point | 150 ms |
| Invert axes | Swap up/down and left/right | Off |

Requirements:

- [ ] The settings are under Settings → Input and are saved, so they survive a restart
- [ ] Changes take effect at once, with a test field where you can try the trackball
- [ ] The pulses are counted in interrupts and filtered in the input layer, so the UI does not notice the settings

## Architecture and phase plan

The firmware is built with ESP-IDF and FreeRTOS. The radio is owned by one high-priority task on core 0; everything else runs on core 1 and talks to the radio through queues.

**Components**

- **Radio task (core 0):** SX1262 driver and scheduler. Delivers packets tagged with the network.
- **MeshCore stack:** the MeshCore library (MIT) with contacts, channels and routing.
- **Meshtastic stack:** our own implementation of the header, encryption, routing and the necessary protobuf messages.
- **Shared message store:** one inbox with network, channel or DM, timestamp and status, saved on SD.
- **UI (core 1):** LVGL with conversations, channels, nodes, map and settings.
- **Connections:** BLE (both app protocols), WiFi, MQTT bridge, map download.
- **GPS:** position for the map, MeshCore adverts and Meshtastic position messages.

**Phases**

1. **Radio on hardware:** driver and scheduler on the T-Deck Plus. Measure the switch time, fine-tune CAD, solve SPI sharing with the screen. Criterion: the measured loss resembles the simulation.
2. **MeshCore:** the library connected to the scheduler, channels, DMs and contacts in a simple UI.
3. **Meshtastic:** receive and send on LongFast and own channels, NodeInfo, Position, PKI DMs.
4. **Shared UI and message store** for both networks, including settings for the trackball.
5. **Bluetooth:** the MeshCore companion protocol first (least work), then the Meshtastic phone API.
6. **MQTT bridge.**
7. **Map** with GPS and offline download.

Phase 1 decides whether the rest makes sense, so it comes first.

## Open decisions

- [x] **License:** MIT with handwritten Meshtastic encoding (decided 15 Nov 2026).
- [x] **Bluetooth:** the MeshCore app first, then the Meshtastic app (decided 15 Nov 2026; both are done).
- [x] **Radio settings:** all Meshtastic regions/presets and all MeshCore presets are supported globally and chosen in `settings.ini` (decided 15 Nov 2026; default EU).
- [x] **Map source:** map packs made on a PC from OpenStreetMap data (Protomaps builds) and published as GitHub releases (decided Nov 2026).
- [x] **Relaying:** a repeater function can be turned on (default off) (decided 16 Nov 2026).

## Sources

- [LilyGo T-Deck Plus wiki](https://wiki.lilygo.cc/products/t-deck-series/t-deck-plus/)
- [MeshCore packet format](https://docs.meshcore.io/packet_format/) · [companion protocol](https://docs.meshcore.io/companion_protocol/) · [1.16.0 preamble](https://meshcore.at/en/news/fw-1-16-0)
- [Meshtastic overview](https://meshtastic.org/docs/overview/) · [encryption](https://meshtastic.org/docs/development/reference/encryption-technical/) · [client API](https://meshtastic.org/docs/development/device/client-api/) · [MQTT](https://meshtastic.org/docs/software/mqtt/)
- [Meshtastic protobufs (GPL-3.0)](https://jsr.io/@meshtastic/protobufs)
- [OSM tile usage policy](https://operations.osmfoundation.org/policies/tiles/)
