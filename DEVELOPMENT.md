# DualMesh – firmware for the LilyGo T-Deck Plus

New firmware written from scratch that speaks **MeshCore and Meshtastic with one SX1262 radio** via a
time-sharing scheduler. The first priority is the two protocols; then BLE, the MQTT bridge, maps and UI.
Full requirements: `docs/spec.md` (read it before larger design decisions).

**Language (decided 29 Nov 2026):** everything in the repository is English: code, comments, log
texts, UI source strings, commit messages, docs, issues and this file. Danish is a translation of the
UI (`lang/da.txt`, built in) and of the public pages (`README.da.md`, the report page's `?lang=da`).
Answer the user in the language they write in. Old logs and settings files are Danish; the firmware
and the report page still read them (see "Language" and "Bug report").

## License rules (important)

- The project is **MIT** (decided 15 Nov 2026, see `LICENSE`). All source files start
  with `// SPDX-License-Identifier: MIT`.
- **Never copy code from Trail Mate (AGPL) or the Meshtastic firmware (GPL-3.0).**
- **Do not use Meshtastic's `.proto` files or generated protobuf code** (GPL-3.0). The Meshtastic part is
  written from the public protocol documentation with a handwritten protobuf encoder/decoder
  for the few messages we use.
- **Clean room for Meshtastic (decided 17 Nov 2026):** the Meshtastic firmware's code
  may be READ to understand the protocol, but only as analysis: facts (byte formats, nonces,
  constants, field numbers, algorithm steps) are written in `docs/meshtastic_protokol.md` without code,
  copied comments or their structure, and our code is written from that document in our
  own style. **When the Meshtastic part is finished, our code must be compared with Meshtastic's**
  to make sure the GPL license is not broken (review; requirement). Reference checkouts:
  `C:\Codex\tools\gplref\fw` (firmware) and `gplref\pb` (protobufs); `tools/gpl_compare.py`.
- The MeshCore library (MIT) and RadioLib (MIT) may be used; keep their copyright notice.
- "Meshtastic" may only be used to describe compatibility, not as a product name.
- Basis for the choice (measured in meshtastic/protobufs, Nov 2025 → Nov 2026, v2.7.14 → v2.8.2): the
  messages we send over the radio only got new optional fields, none were removed or
  renumbered (`User`, `Position` unchanged; `Data.xeddsa_signature`, `Routing.ack_proof`,
  `ChannelSettings.use_aead`; 9 new port numbers). Unknown fields must be ignored by our decoder, so
  older DualMesh keeps working. Watch new releases; the security features (XEdDSA
  signatures, ack proof, AES-CCM) must be written ourselves from the public description.

## Hardware

ESP32-S3FN16R8 (16 MB flash, 8 MB OPI PSRAM), SX1262, ST7789 320×240, keyboard via I²C (ESP32-C3),
trackball, microSD, u-blox MIA-M10Q GPS on the Grove pins.

- `POWER_ON` = GPIO10 powers the radio, screen and keyboard.
- Radio (CS 9), screen (CS 12) and SD (CS 39) share the SPI bus (SCK 40, MISO 38, MOSI 41). Inactive
  CS must be held high, also the radio's before its driver starts (otherwise SD init fails at random).
  Long screen transfers must not block the radio (draw in small chunks).
- The radio has a TCXO: `XOSC_START_ERR` at boot is expected and cleared. Stay in STDBY_XOSC between
  switches, but note: a CAD always ends in STDBY_RC (TCXO off), so every CAD pays the TCXO startup.

## Build, flash and test

PlatformIO, env `tdeck_plus` (Arduino framework, but the SX1262 driver uses ESP-IDF's
`spi_master` directly). The platform is pinned to `espressif32@6.5.0` (Arduino-ESP32 2.0.14 / IDF
4.4.6); unpinned, a new PC fetches 8.x (Arduino 3), which does not build.
On Windows, new installations default to Documents\Codex for the workspace and **`C:\Codex\tools`** for tools:
`PLATFORMIO_CORE_DIR=C:\Codex\tools\platformio` (user environment variable); if `pio` is not on PATH, use
`C:/Codex/tools/platformio/penv/Scripts/pio.exe`. Old logs are in `logs/` (ignored by git),
Heltec firmware (Meshtastic) in `C:\Codex\tools\mtfw_*`.
**The tools path must be short:** with Arduino 2.0.14 GCC gets several hundred `-I` paths with the
PlatformIO folder in front; with PlatformIO in OneDrive (72 characters) the command line went over Windows'
32,767 characters ("xtensa-esp32s3-elf-g++: error: CreateProcess: No such file or directory").
`python` must be on PATH during the build (`tools/git_rev.py`; otherwise "exited 9009").
`tools/dev/setup_pc.ps1` (default `-Root` = Documents\Codex, `-Tools` = C:\Codex\tools) prepares a
Windows PC (Git, GitHub CLI, Python 3.11, CMake, Ninja, WinLibs GCC,
Node.js, PlatformIO 6.2.0, venvs `mqtt-venv`/`mtvenv`/`fontvenv` with pinned versions, MQTT scripts
from `tools/dev/mqtt/` to `<Tools>\mqtt`), builds and runs the host tests.
`serial_bridge.py [COMx]` takes the port as an argument (default COM5).

```bash
pio run -e tdeck_plus                 # build
pio run -e tdeck_plus -t upload       # flash (T-Deck on USB)
pio device monitor -e tdeck_plus      # serial log, 115200; runs until stopped
```

- The monitor is interactive and does not stop by itself: run it as a background task and read the output,
  or read the saved logs (`platformio-device-monitor-*.log` in the root; older logs are in `logs/`).
- Keys in the monitor: `s` = statistics now, `p` = plan, `h` = help (all keys), `k` = channels,
  `M` = message store self-test, `P` = profile self-test, `I` = report header (version, boot, crash),
  `d` = send the 3 newest SD logs (the bug report page), `=` + `key=value` + Enter = set a setting (saved and
  applied like Save in the menu; `mqtt_pass` goes to the encrypted file). **Radio settings (e.g. `*_tx_power`)
  do NOT restart by themselves** via `=`: restart afterwards (an RTS pulse on the port as esptool does, or open
  the port again).
- Opening the COM port restarts the T-Deck. For longer tests: `C:\Codex\tools\mqtt\serial_bridge.py`
  keeps the port open, logs to `serial.log` and sends lines from `cmd.txt`.
- Upload fails: ask the user to hold the trackball down, press reset and release (boot mode).
- Under bmorcelli's Launcher a build larger than the running app partition (`dualme`, 3,735,552 bytes at
  0x1a0000 on 29 Nov 2026) cannot be flashed with esptool to that partition; install it via the Launcher from
  the SD card. Never write in the Launcher's partitions (the user's rule).
- Host simulator and tests (CMake + Ninja + GCC from WinLibs (14 on the old PC, 16.2 on the new one; same
  simulation result), installed via winget in `C:\Codex\tools\winlibs`; the same package
  has clang, clang-tidy, clang-format and gdb). Visual Studio has no C++ part, so always give
  `-G Ninja`. If the tools are not on PATH in an old shell, read PATH again from the registry.
  The simulation runs in about 1 s and is deterministic; diff against `host/sim_results.txt`:
  ```bash
  cmake -S host -B build -G Ninja -DCMAKE_CXX_COMPILER=g++ && cmake --build build && ./build/sim > build/sim_ny.txt && ./build/test_phy && ./build/test_report && ./build/test_presets && ./build/test_i18n
  ```
- **Never transmit with the radio without an antenna mounted.** Confirmed 15 Nov 2026:
  the antenna is mounted, and transmitting may be enabled when the code is ready. Always respect the region's
  duty cycle and power limit (e.g. EU 869.4–869.65 MHz: 10 %, 27 dBm), and start carefully
  (few, short packets) before automatic sending is turned on. If the antenna is removed, the
  ban applies again.
- You cannot see the screen or feel the trackball: ask the user how the UI looks and feels.

## Development on Linux (since 30 Nov 2026)

Development moved from the Windows PC to a Linux container (Ubuntu 24.04). The Windows notes above
still apply on the PC; here:
- Repo in `~/work/dualmesh`, PlatformIO 6.2.0 at `/opt/pio/bin/pio` (packages in `~/.platformio`),
  venvs in `/opt/venvs/` (`mtvenv`: meshtastic, meshcore-cli, esptool, pyserial; `mqtt-venv`;
  `fontvenv`), local tools and test files in `~/tools/` (never in the repo). No PowerShell.
- The build and the host tests work unchanged (GCC 13); the simulation output is identical to
  `host/sim_results.txt`. The first build fetches the platform; a stalled PlatformIO download never ends
  by itself: stop it and run again.
- **The T-Deck stays on the PC** and is reached through `tools/dev/tdeck_bridge.py` (RFC 2217):
  `rfc2217://<pc-ip>:2217?ign_set_control` works as the port for `fetch_logs.py`, `pio device monitor`,
  `serial_bridge.py` and self-tests (the T-Deck does not restart when a client connects). **Only one
  ESP32 on the PC's USB:** with several connected (7 Dec 2026) the T-Deck restarted on connects and the bridge
  failed now and then. Send `=` and then `key=value` only after the `[MENU]` prompt. Fetching logs
  over it runs at ~16 KB/s. **Flashing through the bridge does not work:** flash on the PC or install
  from the SD card via the launcher.
- **The Heltec test peer is on this machine's USB** (`/dev/ttyACM0`; the stable name is
  `/dev/serial/by-id/*Espressif*`). `python tools/dev/heltec_switch.py -q mt|mc|status` switches it
  between stock Meshtastic and stock MeshCore (~1¼ min, no buttons: esptool enters the bootloader over
  native USB). Each firmware is a full flash snapshot outside the repo (it holds the peer's keys); the
  running one is saved before a switch, so identities, channels and contacts are kept. Always use `-q`
  (one result line). `meshcore-cli` cannot take a by-id path (it reads the ':' of the MAC as options):
  give it the real `/dev/ttyACMn`.
- Machine-specific values (IP addresses, device ids) are kept in local notes, never in the repo.

## Code structure

| Path | Contents |
| --- | --- |
| `src/main.cpp` | setup/loop: radio task, scheduler, networks, monitor, statistics every 10 s |
| `src/hal/sx1262_hal.*` | SX1262 driver, direct registers via ESP-IDF SPI |
| `src/ui/` | The UI (LVGL); `status_display` = the screen driver (init, pixels, backlight, colors) |
| `src/net/meshcore_radio.*` | MeshCore's `mesh::Radio` over the scheduler (FreeRTOS queues between the radio and loop tasks) |
| `src/net/meshcore_node.*` | MeshCore client (`BaseChatMesh`): adverts/contacts, channels, DMs; identity on SD |
| `lib/meshcore/` | Pinned copy of the MeshCore files we use (MIT); updated only with `tools/sync_meshcore.py` |
| `lib/ed25519/` | MeshCore's ed25519 (orlp, zlib license), fetched with the same script |
| `src/net/msg_store.*` | Messages per conversation (channel/DM, both networks): ring buffer in PSRAM + one file per conversation on SD, unread |
| `src/util/b64.h` | Small base64 (densaugeo/base64 can only be included in one place) |
| `src/ui/input.*` | Keyboard (I²C 0x55, SDA 18/SCL 8) and trackball (GPIO 2 right, 3 up, 1 left, 15 down, 0 click) |
| `src/ui/keymap.*`, `keyboards/` | Special characters per key from layouts (`*.kbd`); built in via `tools/gen_keyboards.py`, installed ones on SD |
| `src/ui/font8x16.h` | GENERATED by `tools/gen_font.py`; no longer built in, but it is the character set for the LVGL fonts and checked in `gen_keyboards.py` |
| `src/ui/app_ui.*` | The UI logic (input, tabs, typing, screen off, SOS); drawn in `app_ui_lv.cpp` |
| `src/net/channel_scan.*`, `src/ui/channels_ui.*` | Our Meshtastic channels (primary + added) and the "Channel" tab (add/delete). Scanning of heard channels removed 17 Nov 2026 |
| `src/storage/sd_store.*` | Settings on the SD card (`/sd/dualmesh/settings.ini`, ESP-IDF sdspi on the shared bus) |
| `lib/dualmesh/src/` | Hardware-independent core: `radio_scheduler`, `lora_profile.h`, `phy_math.h`, `radio_hal.h`, `i18n.*`, `geo_text.h` |
| `lib/dualmesh/src/presets_*` | All Meshtastic regions/presets and MeshCore presets (global), test in `host/tests/test_presets.cpp` |
| `src/util/wall_clock.*` | Shared clock: GPS > NTP > app > mesh; sets the system clock + MeshCore RTC |
| `src/net/wifi_mgr.*`, `src/ui/wifi_ui.*` | WiFi: status, scan, saved/hidden networks (`/sd/dualmesh/wifi.txt`), NTP |
| `src/hal/gps.*`, `src/ui/gps_ui.*` | GPS (own NMEA parser, auto baud/pin) and GPS status |
| `src/net/mt_tx.*` | Meshtastic packet building (header, AES-CTR, Data) |
| `src/net/mt_node.*` | Meshtastic node (phase 3): decoding of Data/ports, node database (`/sd/dualmesh/meshtastic/nodes.txt`), DMs with ACK, self-test `X` |
| `src/net/mt_pki.*` | Meshtastic identity (X25519), PKI (AES-256-CCM) and XEdDSA signatures |
| `docs/meshtastic_protokol.md` | Clean room facts about the Meshtastic protocol (no code); our code is written from it |
| `src/net/ble_serial.*`, `src/net/mc_companion.*`, `src/ui/ble_ui.h` | BLE + MeshCore's companion protocol for the MeshCore app |
| `src/net/mt_ble.*`, `src/net/mt_phone.*` | BLE + Meshtastic's phone API for the Meshtastic app |
| `src/storage/sd_crypt.*`, `src/ui/crypto_ui.*` | Encryption of secret SD files (off/chip-id/passphrase/efuse) |
| `src/storage/nvs_tool.*`, `src/ui/nvs_ui.*` | Internal NVS: show/clear namespaces, launcher detection |
| `src/storage/profile_io.*`, `src/ui/profile_ui.*` | Export/import of the profile (password-encrypted file) |
| `src/ui/contact_colors.*`, `src/ui/colors_ui.*` | A color per contact (from the key, can be chosen) |
| `src/ui/perms_ui.*` | Telemetry permissions per contact (T/P/M in the contact flags) |
| `src/net/mqtt_bridge.*`, `src/ui/mqtt_ui.h` | MQTT bridge (esp-mqtt): rx/tx/status/result topics, Settings > MQTT |
| `src/ui/panel.h` | Subscreens opened from Settings and their shared data model (`PanelView`) |
| `src/ui/lv/lv_port.*`, `src/ui/app_ui_lv.cpp` | LVGL (phase 4): screen driver over the shared SPI and all drawing (tabs, Chat, lists, subscreens) |
| `src/ui/lv/fonts/`, `fonts/montserrat/` | GENERATED Montserrat (OFL) with æøå by `tools/gen_lvgl_font.py` (FreeType, `C:\Codex\tools\fontvenv`) |
| `src/ui/lang.*`, `lang/`, `src/ui/lang_builtin.h` | UI languages: English is the source, `lang/da.txt` the Danish translation (built in by `tools/gen_lang.py`) |
| `src/map/` | Map packs (PMTiles), PNG decoder, map view, points, tracks, geocaches |
| `src/net/dl.*`, `src/ui/downloads_ui.h`, `src/ui/ota_ui.h` | HTTPS downloads (catalogs, layouts, languages, map packs) and OTA |
| `assets/logo/` | The DualMesh logo (SVG master, PNG, firmware headers, scripts; README) |
| `src/diag/crash_info.*` | The latest crash from ESP-IDF's core dump in flash; `[CRASH]` lines at boot after a crash |
| `lib/dualmesh/src/diag_report.*` | Crash summary and the GitHub issue link for the QR code (hardware-independent, test in `host/tests/test_report.cpp`) |
| `src/ui/report_ui.h` | Settings > System > "Bug report": the latest crash + a large QR code to a prefilled issue |
| `docs/rapport/` | The bug report page (GitHub Pages): fetches the log over WebSerial or from files, scrubs it in the browser (`scrub.js`), creates an issue |
| `tools/gen_scrub_vocab.py` | Makes `docs/rapport/vocab.js` (the firmware's own words) and `corpus.js` (test corpus) from the source code |
| `.github/ISSUE_TEMPLATE/bug_report.yml` | The issue template; the field ids `version`, `boot`, `crash` are filled from the QR code and the page; label `bug report` |
| `src/ui/logo/dualmesh_logo_tdeck.h` | Copy of the logo header (RGB565): boot logo in full screen (`pushRect565` right after screen init, before the wait for the USB terminal), at least 5 s (`AppUi::holdSplashUntil`; wish: an ad in videos about the firmware, but it must not bother anyone). Shown at 0.84 s |
| `host/` | Simulator (`sim/`) and tests (`tests/`); `sim_results.txt` is the latest simulation |

**Storage (decided 15 Nov 2026):** everything that must survive a restart is on the
SD card, not in internal NVS/flash: settings, learned radio values and messages, contacts,
keys and map tiles. Code and data used continuously stay in flash/RAM (SD is slower and
shares the SPI bus with the radio). Use `SdStore` (not Arduino's `SD.h`, which would initialize the
bus again). Write rarely and only on change; files must be readable and written atomically (tmp + .bak).
Without an SD card everything must work, just without saving. The internal NVS (0x9000) has data from
earlier firmwares on the T-Deck (measured 15 Nov 2026: 504 of 630 entries used, 35 namespaces);
never clear it automatically, and do not put our own data there. Exception (permission 15 Nov
2026): ESP-IDF's own Bluetooth pairing keys and WiFi PHY calibration may be in NVS.
NVS can be cleared in Settings > System > "Internal NVS" (`storage/nvs_tool.*`,
`ui/nvs_ui.*`): usage, launcher detection (another app in factory, or "launch" in the name in another
app partition), "Clear Bluetooth pairings", "Clear WiFi and radio data" (nvs.net80211 + phy),
one namespace at a time (two clicks; others' are marked "other fw"), and "Clear ALL NVS" (type ERASE ALL;
warns about the launcher's settings). Restart after clearing Bluetooth/WiFi/all of NVS.

**SD card and launcher compatibility:** all DualMesh files are in `/dualmesh/` on the card.
"Reset DualMesh" (`SdStore::resetDualMesh`) deletes only that folder, but keeps `eksport/` and
the map packs `maps/*.pmtiles` + `*.pmtiles.part` (wish 23 Nov 2026; points in maps/ are deleted).
The folder names on the card (`eksport/`, `msgs/`, ...) and the file formats stay as they are (old cards keep working).
Confirmation words in the menu: English (RESET, ERASE ALL, USE EFUSE) always works; in Danish also
NULSTIL, SLET ALT, BRUG EFUSE. A launcher's firmware files and
other folders are never touched, and internal NVS/flash is not touched either. Do not use our own
partition table for data: under a launcher, it decides the layout. Formatting
(`SdStore::formatCard`) erases the whole card: a completely empty card (no boot signature) is formatted
automatically; everything else (exFAT, NTFS, FAT32 that FatFs rejects, ...) only after confirmation.
ESP-IDF's FatFs has no exFAT (`FF_FS_EXFAT 0`) and requires ≥ 65,525 clusters for FAT32.
In the menu: Settings > System > "Reset DualMesh" (`ui/reset_ui.*`): choose "Export profile and
reset" (password, the file is checked) or "Reset without export", confirm with RESET + Enter, restart at once.
Serial monitor: `R` + `YES` = reset DualMesh, `F` + `FORMAT` = format the card, `U` + `STORAGE` = USB drive.
The GUI must call the same functions with a confirmation dialog.

**Boot stability → GUI:** `RadioScheduler::settleState()` gives `Calibrating` (≈ 5 s: measures
real times), `AdaptingCad` (the CAD threshold is still rising; more false alarms and less listening time,
typically 1–2 min without a saved threshold) or `Stable`. The UI shows "stabilizing…"
until `Stable`. Anything new that is unstable right after boot must be reported the same way.

**Location and privacy (requirement 15 Nov 2026):** the own position is only sent if the user
has turned it on (per network and preferably per channel/contact), and the default is off. Other nodes must never
be able to fetch the position without permission: Meshtastic position requests (Position with
`want_response`, NodeInfo answers) and MeshCore adverts/telemetry requests must respect
the setting, and we do not answer with a position when it is off. Also applies to BLE apps and
the MQTT bridge. A reduced precision is offered as a middle way ("approx." ≈ 1 km).

**MeshCore integration (phase 2):** MeshCore v1.18.0 (`companion-v1.18.0`, 81dbae5) is in `lib/meshcore`
as selected files; MeshCore's own library build builds all their board and
radio drivers and requires their `target.h`, so it is not used. Never edit `lib/meshcore`; update
with `python tools/sync_meshcore.py <tag>` and add files to the list in the script. Dependencies:
rweather/Crypto and densaugeo/base64. The adapter reports `isReceiving()` = busy while the radio
listens on the other network, so MeshCore's Dispatcher waits instead of timing out (it gives up
after 1.5 × airtime). Identity: `/sd/dualmesh/meshcore/identity.txt` (secret, MeshCore's
binary format as hex). Name: `meshcore_name` in settings.ini (empty = `DualMesh-XXXX`).
Contacts (350, about 80 KB) live in `McNode`, which `main.cpp` allocates in PSRAM.

The core in `lib/dualmesh` must not depend on Arduino/ESP-IDF, so it can be built and tested on a PC.
Changes in the scheduler must run through the simulator and be compared with `host/sim_results.txt`.

## Scheduler (short)

EDF scheduler: for each network, the duration of the shortest preamble is computed, and from that a deadline
for the next CAD. The network with the earliest deadline gets the radio. CAD runs in CAD_RX mode.
If the plan is not possible, the longest CAD is shortened automatically. Profiles with the same channel are merged.
Modes: `MaxSensitivity` and `LowPower`. Sending uses LBT and a shared 10 % duty cycle
(869.4–869.65 MHz).

**Radio settings (global, collected 15 Nov 2026):**
- Meshtastic (`presets_meshtastic.*`): 34 regions + 3 unlisted enum values (UA_868, EU_874,
  EU_917; no known band plan, never give a profile) and 16 modem presets (+ deprecated
  VERY_LONG_SLOW). Source: meshtastic.org's LoRa documentation and frequency calculator and
  the protobuf enum values. Channel frequency = band start + BW/2 + padding + slot·(spacing + 2·padding
  + BW); slot = the region's fixed slot or djb2(channel name) % number of slots (unnamed channel =
  the preset name, e.g. "LongFast"). Sync 0x2B, preamble 16 (12 on 2.4 GHz). EU_868/EU_866/EU_N_868
  each have their own presets (Lite = EU_866, Narrow = EU_N_868; no Turbo in the EU). Tested against known
  standards: EU 869.525, US 906.875, ANZ 919.875 MHz.
- The SX1262 cannot do LORA_24 (2.4 GHz) or the 2 m bands (144 MHz); the ITU regions require a license.
  30 regions work on the T-Deck.
- MeshCore (`presets_meshcore.*`): 27 presets from the official app API
  `https://api.meshcore.nz/api/v1/config` (`suggested_radio_settings`, see MeshCore
  `docs/radio_presets.md`); new ones can be added: `/dualmesh/meshcore/presets.txt` on SD
  (`title;freq_hz;bw_hz;sf;cr[;path_hash_size[;deprecated]]`, `mc::loadExtraPresets`, test in
  `test_presets.cpp`; the same title replaces, new ones are added; 22 Nov 2026, loading a real
  file on hardware not tried). Sync
  0x12, preamble 32 at SF ≤ 8 otherwise 16 (MeshCore ≥ 1.16); the scheduler plans for 16 for
  older nodes. Some presets have `path_hash_size` (a network setting for phase 2).
- Choices in `/dualmesh/settings.ini`: `meshtastic_region`, `meshtastic_preset`, `meshtastic_channel`,
  `meshtastic_slot`, `meshcore_preset` (title as in the app), `meshcore_custom`
  (`freq_hz,bw_hz,sf,cr`). Default: EU_868/LONG_FAST + "EU/UK (Narrow)". `l` in the monitor
  lists everything. Invalid values give a log line and fall back to EU.
- Global simulation (`sim_results.txt`, the last section): all 27 MeshCore presets have at least one
  Meshtastic region on the same band; 36 different combinations, loss 2–10 % at 5 % load
  each. SF7 presets (USA, Canada, NL, HU and others) get a 1-symbol CAD because of the 16-symbol assumption.
  **Same channel:** MeshCore "EU/UK (Deprecated)" = Meshtastic EU LongFast with another sync word;
  CAD cannot tell them apart (~55 % loss). The firmware warns; the GUI must warn clearly.

## Current state

The current rules and state per area. The dated test reports, measurements and lessons behind them (phases 1-4,
the field log and trip results) are in `docs/status_history.md`; read it when a topic's history matters.

### Radio and scheduler (phase 1)

- Profile switch ≈ 270 µs from STDBY_XOSC (p98 ≈ 2 ms incl. TCXO); the scheduler runs stably; early abort on
  false CAD hits is on (noise hits ≈ 0-4 %).
- **TCXO:** a CAD always ends in STDBY_RC, so the TCXO restarts before the next operation. Startup 1000 µs
  (`Sx1262Pins::tcxo_delay_us`, `-DDM_TCXO_DELAY_US=`; 250-5000 µs tested), added to `cad_fixed_us` in the plan.
- **Self-calibration** (`SchedulerConfig::calibrate`): the first ~128 CADs and profile switches per network are
  measured, then the plan is made again with p98 values (switch R, CAD overhead O beyond N symbols, with/without
  a preceding switch). An SX1262 CAD takes ≈ (N+0.9)·Tsym.
- **Choice: never below 2 CAD symbols, unless the gap is otherwise > 15 % too long** (`min_cad_syms`,
  `late_tolerance`): a 1-symbol CAD on Meshtastic SF11 gave 3-8× more false alarms and needed `det_peak` 30
  instead of 25. With EU/UK (Narrow) MeshCore plans ≈ 40 ms against an allowed ≈ 36.7 ms, so `late` ≈ 160/10 s
  is expected and explained in `[PLAN]`.
- Statistics: `maxgap` = clean gaps (only CAD/idle between; must be ≤ the allowed gap), `late` = clean gaps
  over it in the window, `maxgap-rx` = gaps with RX/TX between (large by nature). `[DIAG]` = chip state after
  CAD, switch time, BUSY wait, TCXO errors. Each 10 s window has `window: maxgap=… at HH:MM:SS.mmm` and
  `window-max`; a clean gap > 1.5 × allowed or a switch > 10 ms writes one `[SLOW]` line with the gap, the
  switch and the longest SD step. (Before 0.1.8: `maxhul`, `sene`, `maxhul-rx`, `[TRAEG]`.)
- The RX timeout after a CAD hit includes the LoRa header's 8 symbols (the SX1262 stops the timer only at the
  header, `StopTimerOnPre = 0`); without them short packets and early CAD hits were lost.
- The screen sends in chunks of 512 B (keeps switch times down). The learned CAD threshold is saved on SD
  (`cad_peak_<frequency>_sf<SF>_bw<BW>` in settings.ini; first after 3 min, then at most every 10 min, only on
  change) and loaded at boot, so the state is `stable` after ~20 s. `settleState()` only describes the boot.
- **The SD card must not hold the shared SPI bus:** `storage/sd_fastwrite.*` takes over the FatFs drive
  (`ff_diskio_register`): own CMD24 writes on an extra SPI device (manual CS 39), the bus is released while the
  card is busy (short queries + 1 ms pause), reads via `sdmmc_read_sectors` after a ready check; `[SD] wrote N
  sectors, longest busy X ms` every minute. (sdspi held the bus up to 776 ms → radio gaps of 477 ms.)
- **Noise floor** (`Sx1262Hal::noiseFloorDbm`): at a CAD hit GetRssiInst (0x15) is read; if no preamble comes,
  the sample counts (as MeshCore: only below floor + 14 dB, average of 32, at least -120, reset after 64
  rejected); per frequency, `[NOISE]` every minute, the app's Noise Floor shows MeshCore's; 0 with one network
  (RxContinuous, no CAD). `Sx1262Hal::freqErrorHz` gives `[FREQ]` for good packets and `freq_error=` in `[RXERR]`.
- The simulator has a T-Deck timing model (`SimParams::tcxo_us`, `cad_extra_syms`, `p_detect_1sym`).
- **Open:** on trips almost no Meshtastic was heard while time-sharing with MeshCore EU/UK (Narrow) (the 1-symbol
  Meshtastic CAD is suspected); suggested test: a trip with MeshCore off. A loss measurement against the
  Heltec (phase 1's criterion) is still missing.

### Test peer facts (Heltec Wireless Tracker)

- Its MeshCore transmitter drifts during long packets: at 62.5 kHz short DMs arrive clean, adverts get CRC errors
  (not our error, the same with Meshtastic off). Test MeshCore against it with short messages or at 250 kHz.
  At 22 dBm a few cm away it overloads the T-Deck (CRC errors); use low power.
- Meshtastic 2.8: next-hop answers must be acknowledged with an ACK with hop_limit 0, and packets with hop_start 0
  without `Data.bitfield` are dropped, so we always send `bitfield`. Signed packets need policy BALANCED there
  (the default COMPATIBLE does not sign). MeshCore telemetry requests need `telemetry_mode_base 2` on it.

### Input and navigation

- **Keyboard:** raw mode (5x7 matrix, LilyGo command 0x03); we translate keys ourselves with LilyGo's tables
  (Sym = digits/symbols, Shift = upper case, Alt + letter = symbols). Older keyboard firmware without raw mode
  (0xFF answer) or that answers with the character in every byte (issue #1/#3: 6+ keys in 4+ columns on the
  first press) falls back to character mode; `keyboard_raw_mode=0` forces it. All keys, the trackball and touch
  light the keyboard (`keyboard_backlight`, off after `keyboard_backlight_timeout_s`). Lesson: read the clock
  FRESH after I²C input before comparing times (a uint32 overflow gave "blinking").
- **Special characters (wish 15 Nov 2026, approved):** a key with variants shows them in a bar above the input
  (the selected one as an enlarged card; the base key is not shown in the bar); the trackball browses (the
  character changes at once), a tap selects, the next key/click confirms. Layouts are `keyboards/*.kbd`
  (`<key>=<variants>`), built in with `tools/gen_keyboards.py` (checks that the LVGL fonts have the
  characters). **The active layout follows the screen language** (`lang::activeId()`: Danish = `da`, English =
  none) plus `keyboard_extra` ("Extra characters", default empty, e.g. `de,latin`); the old `keyboard_layouts`
  is ignored (wish 5 Dec 2026: English users were confused by the Danish bar). **Alt + letter** (raw mode,
  `Keyboard::kAltFlag`) types the first symbol of the built-in `keyboards/symbols.kbd` (not in the download
  catalog) and shows the rest in the bar (`AppUi::handleAlt`, `ov_alt_`); in character mode (no Alt) the
  symbols are in the letter's bar (`KeyMap::variants(..., with_symbols)`). Approved on the T-Deck 5 Dec 2026.
  Installed layouts (`/sd/dualmesh/keyboards/<id>.kbd`) take precedence over built-in ones; Settings > Keyboard >
  "Get layouts" downloads them (catalog `keyboards/index.txt`). The bar also works in Settings text fields that
  allow it (names, test message, quick replies) and the channel name under "+ Add"
  (`SettingsUi::textField`, `ChannelsUi::textField`); technical fields stay ASCII.
- **Trackball settings** (apply at once): `trackball_sensitivity` 1-10, `trackball_invert_x/y`,
  `trackball_click_delay_ms`, `trackball_deadzone` (see "Trackball" below).
- **Typed text and typed setting values are never translated** (`setRaw` in `app_ui_lv.cpp`; a lone "E" showed
  as "Ø" = east in Danish). UI texts go through `setText`/`i18n::tr`.
- **Touch** (GT911): orientation per LilyGo (swap XY, mirrored Y), adjustable with
  `touch_swap_xy/invert_x/invert_y`; not calibrated against reality. A tap fires on release; a drag scrolls:
  the chat, the Channel/Contact lists and Settings move with the finger (one row per 20 px, `scrollY`, a drag
  never changes a setting's value), in subscreens and the gear menu the selection bar follows the finger; the
  map pans (not under an open subscreen).
- **Navigation in three layers (wish 22 Nov 2026, approved; `AppUi::tab_focus_`, `chat_parent_`, `goBack`):**
  Chat is a subpage of Contact and Channel. The tab bar has a cursor (the active tab inverted): left/right
  selects a tab, down/click/Enter goes into the list. In a list, only up above the top row (Channel: above the
  filter; Settings: above the first header) goes to the tab bar; in Settings left folds the open group
  (`SettingsUi::collapse`). Right/click/Enter goes in. Tab order Channel | Contact | Map | Settings
  (`kFirstTab`); the Channel list is the start screen. In the chat, left or Backspace in an empty field goes back
  to the list (Channel keeps the cursor on the channel); left with typed text saves a **draft per conversation**
  (6 in RAM, `draftSave/draftLoad`; also on a conversation change and a tab tap). A tap on a tab goes into its
  list. **Held Backspace** repeats (450 ms, then every 60 ms) with `Keyboard::kBackspaceRepeat`, which only
  deletes text and never confirms a delete or goes back; not in the subscreens.
- **Tab bar:** the tabs with `*` for unread (the name translated first, then the mark), and at the right end a
  battery icon with the level in % inside ("USB" on external power, red at 15 % or less; a tap opens Status;
  read every 20 s and at once when the power source changes).
- **Gear menus** (`AppUi::openUserMenu/openChanMenu/menuRun`, drawn in `lvDrawMenu`; approved 22 Nov 2026): a gear
  right of others' bubbles in a channel (Mention @, Write DM; a Meshtastic node also Traceroute and requests for
  position/telemetry/NodeInfo, answered into the DM, `MtNode::requestInfo`) and in front of the chat title
  (always shown, also while a short message is in the title). The title menu starts with the quick replies
  ("» OK", "» On my way", "» Where?"; Settings > Messages > Quick reply 1-3, empty = the default in the UI
  language, `-` = hidden; sent at once, typed text stays), then channel: Show key, Share my position, Test
  message, Clear the chat; DM: the node requests, a MeshCore DM "Send advert", Share my position, Test message,
  Clear the conversation. Clear needs two clicks; only usable items are shown. Trackball: a click in Chat at the
  newest messages opens it (the first click jumps there).
- **Screen text:** proportional Montserrat (14 px, secondary 12 px); long texts are cut with "…", so keep
  labels short and use `%.Ns` on names. Screen texts may use æøå.
- **Screen off (wish 15 Nov 2026, approved):** on battery off (DISPOFF + backlight GPIO42) after
  `screen_timeout_s` (default 20, 0 = never), dimmed to step 2 of 16 for the last 5 s; a key, trackball, touch, a
  received message/DM or USB to a PC wakes it, and the waking input is only used to wake. With USB to a PC it
  stays on (`screen_timeout_usb=1` changes that). USB to a PC = the USB SOF frame counter moves; a charger =
  > 4.35 V twice in a row, not assumed for 60 s after a PC is unplugged; changes are logged as `[POWER] power
  source now: …`. An off screen is not drawn. Brightness `screen_brightness` 1-16 (the LED driver steps down
  per short low pulse on GPIO42; low > 2.5 ms = off).

### Settings menu (`src/ui/settings_ui.*`)

- Shows all user settings; changes apply only after **Save** (with **Cancel**). Save checks the Meshtastic
  region/preset and `meshcore_custom`, writes to SD and calls `onMenuSaved` in main.cpp: UI, keyboard, touch,
  name, sending and test message apply at once; settings marked "restart" restart after 2 s.
- **New settings** go in `SettingsUi::kDefs` (label ≤ 17 characters, value ≤ 21) **with an explanation in
  `kHelp`** (≤ 160 characters, at most 4 lines of 40 after wrapping at spaces, preferably with a concrete
  example such as "Example: 869618000,62500,8,8"; wish 15 Nov 2026). Stored values are English
  (`off/exact/approx.`, `no/yes/all/contacts`, `own channels`, `chip-id/passphrase/efuse`); old Danish values
  are converted on load (`SdStore::migrateValues`).
- **Groups (requirement 15 Nov 2026, for all future development), in this order:** Status, WiFi, Bluetooth, GPS,
  Profile, Messages, MeshCore, Meshtastic, MQTT, Map, Screen, Keyboard and trackball, System. Each group has its
  own color (header with a colored background, settings in the color) and a blank line between; groups without
  settings show "(no settings yet)"; new features can get their own group (`Group` enum + `kGroups`). A setting
  goes in the group of the thing it belongs to, also power management for one thing (the screen's off time under
  Screen, the keyboard light's time under Keyboard). Touch is under Screen. Status (top) holds the status screen
  and SOS (the same confirmation as holding the trackball; only Enter confirms).
- **Light blue (`color::Cyan`/`color::Select`) is used ONLY for the tab bar and the selection bar** in the whole UI
  (requirement 15 Nov 2026); never as a text or group color. The tab bar and list selection are bars (a box over 3
  rows and a pop-down tab card were tried and rolled back).
- Labels use each protocol's own terms (e.g. "Primary channel", "Preset"). **MeshCore always comes before
  Meshtastic** in menus, lists and on the status screen. Profile (shared by both networks): "Name/Long Name"
  (`meshcore_name`: MeshCore's name and Meshtastic's long name) and "Short Name" (`meshtastic_short_name`, at
  most 4 characters, empty = automatic). The MC/MT tags use the network colors (MeshCore light blue, Meshtastic
  green, as their Settings groups).
- **Networks on/off** (`meshcore_enabled`, `meshtastic_enabled`, restart; at least one on): a network that is off
  gets no scheduler profile (the MeshCore node is not started), its settings (+ "MeshCore app" under Bluetooth)
  are dimmed and locked (`SettingsUi::lockedBy`); with one network the radio listens constantly (RxContinuous)
  and is `Stable` at once; the Channel tab hides its channels, "+ Add" and the filter; Chat opens Meshtastic's
  primary channel when MeshCore is off.

### Messages and conversations

- **Conversations and message store (`net/msg_store.*`):** Chat shows one conversation (start: MeshCore #Public),
  chosen in the Channel or Contact tab. Each is saved on SD in `/sd/dualmesh/msgs/<id>.txt` (`mcc_<fnv32 of key>`,
  `mcd_<6 byte public key>`, `mtc_<fnv32 of name+key>`), one tab-separated line per message (unix time, kind,
  status, hops, sender, text). On opening, the latest `msgs_per_channel` / `msgs_per_dm` (default 200, 10-1000)
  are loaded; files are trimmed by count. Sent DMs are saved when the status is final. Without SD: only the ring
  buffer (100). Unread are counted in RAM: `[n]` before contacts and channels, `*` after the tab name; unread wake
  the screen. "Days per channel/DM" (0 = all) limits what Chat shows; "Clear open chat" and "Clear all channels"
  (two clicks) delete files, RAM and unread (`MsgStore::clear`, `clearPrefix`). Monitor `M` = self-test.
- **Everything you send yourself must be in Chat** (requirement 16 Nov 2026), so answers can be seen.
- **DM status:** sent, delivered, FAILED, and for Meshtastic "sent to mesh" (heard relayed, no ACK; status `Mesh`).
  A MeshCore DM without a receipt gets a hint line (the other node may not have us as a contact or has an old key)
  and the DM's gear menu has "Send advert".
- **Time:** each message shows "HH:MM" ("--:--" unknown), a centered date line above each day's first message and
  a frozen date bar for the top visible line. `McNode::noteRemoteTime` sets the clock when 3 senders agree
  within 2 min (median; before 2025 ignored; once per boot, `[CLOCK]`); until then messages are saved with ts=0.
  `wallclock`: GPS > NTP > app > mesh (a worse source never overwrites a better one; GPS at the first fix, then at
  most every 10 min). Time zone: `timezone` (POSIX, default `CET-1CEST,M3.5.0,M10.5.0/3`).
- **Test message, only in a DM or private channel** (never Public/primary, #hashtag channels or Meshtastic
  channels with the default key; `convIsPrivate`), turned on/off with the gear (`test_conv`,
  `meshcore_hourly_test`; monitor `T` toggles in the last chosen conversation; an old setup without a
  conversation is turned off at boot). Text `meshcore_test_text` (empty = "Test message from DualMesh firmware,
  is anyone receiving?", ≤ 120 characters), interval `meshcore_test_interval_min` (2-1440, default 15). **At most
  10 % airtime (requirement 15 Nov 2026):** Save rejects an interval below 10 × the message's airtime
  (`testAirtimeMs`), and sending stretches the period to at least that. The first after a restart goes after
  1 min; it stops (and saves OFF) when someone else writes in the test conversation.
- **The "Channel" tab:** row 1 = the filter ("Show: All (Enter for filter)"; click/Enter starts the choice,
  left/right switches); the list holds our MeshCore channels, our Meshtastic channels (primary + added) and "+ Add
  MeshCore/Meshtastic channel"; `[n]` = unread (yellow). "+ Add": name, then key (MC: "#name" skips the key; an
  empty key = a new random one, shown as "Key: …"; MT: empty PSK = the default AQ==, base64 of 1/16/32 bytes).
  **Delete: Backspace twice** (not Public/primary). MeshCore channels go in the first free slot with `setChannel`
  (MeshCore's `addChannel` keeps a private counter), and the list is compacted when the app deletes with an empty
  name; the messages stay on SD. Files: `/sd/dualmesh/meshcore/channels.txt` (≤ 40 incl. Public) and
  `/sd/dualmesh/meshtastic/channels.txt` (≤ 8 incl. primary), both secret. The heard-channel scanner was removed
  (17 Nov 2026); `ChannelScan` only holds our Meshtastic channels (`k` lists them).
- **Delete contact:** Backspace twice within 4 s in the Contact tab (the question in the title line). MeshCore:
  `removeContact` + contacts.txt saved at once; Meshtastic: `MtNode::removeNode`. Both come back at the next
  advert/NodeInfo; the DM history stays.
- **Contact colors** (`ui/contact_colors.*`, `ui/colors_ui.*`): 13 light colors (not green/cyan like our own)
  from the first 6 bytes of the public key; channel messages colored via the sender's name ('!' = several contacts
  with the name), DMs via the key; Settings > Messages > "Contact colors" (left/right, Backspace = automatic),
  `/sd/dualmesh/meshcore/colors.txt`.

### Networks, position and safety

- **MeshCore (phase 2):** the client receives and sends via the scheduler; contacts on SD (`contacts.txt`).
  Adverts (group MeshCore): "Local advert, min" (zero hop; 0 = off, default off), "Flood advert, h" (0 = off,
  otherwise at least 3 h; default 12), "Send local/flood advert" (one click); the first local after 1 min, the
  first flood after 10 min; position per "Share position"/SOS. Node name: monitor `N` + name + Enter saves
  `meshcore_name` and sends an advert. Transmit power per network: `meshcore_tx_power` / `meshtastic_tx_power`
  (1-22 dBm, default 22, never over the region's limit; restart; set by the HAL on a profile switch).
- **Telemetry for other nodes (as the MeshCore app):** "Telemetry reply" (no/all/contacts), "Position in telem."
  and "Env. in telem." (no/yes/contacts), all default "no" (privacy requirement), synced with the app; permission
  per contact in its flags (bit 1 T, 2 P, 3 M; bit 0 favorite) via "Telem. contacts" (`ui/perms_ui.*`) or the
  app. `McNode::onContactRequest` only answers REQ_TYPE_GET_TELEMETRY_DATA (3) via `mcTelemetry`: battery + chip
  temperature, position only with permission and a fix, at the "Share position" precision.
- **GPS:** MIA-M10Q (auto search of baud and pin; found at 38400, RX 44 / TX 43); `gps_enabled`, `gps_time`;
  Settings > GPS > "GPS status". **Share position** per network (`meshcore_share_position`,
  `meshtastic_share_position`: off/exact/approx. ≈ 1 km, default off).
- **SOS (chosen 15 Nov 2026):** hold the trackball click 5 s (also with the screen off) or Settings > Status > SOS →
  confirmation (Enter = send, another key/15 s = undo; a tap or click never confirms). Active SOS sends every
  `sos_interval_min` (default 5): MeshCore Public "SOS! Need help. <pos> at HH:MM" + an advert with an exact
  position, and on Meshtastic's primary channel a text (with BEL \a) + Position (port 3, hop_limit 7); it
  overrides "Share position", shows a red tab bar, respects `meshcore_tx`, continues after a restart
  (`sos_active`), turns the GPS on (the first round waits at most 3 min for a fix) and sends "SOS stopped" only if
  a round was sent. Stop: the same way + Enter. The screen says "Not a replacement for 112"; the texts are English.
- **WiFi** (Settings > WiFi > "WiFi networks"): status, on/off, scan, hidden network, the list (* = saved, > =
  connected; click = connect, asks for the password; click the connected one twice = disconnect; Backspace twice
  = forget). Saved networks in `/sd/dualmesh/wifi.txt` (SECRET, `WiFi.persistent(false)`). **Auto connect
  (requirement 17 Nov 2026):** the last connected network first (top of wifi.txt), then a scan + the strongest
  saved one; at most 6 attempts 10 s apart, then every minute; a network is saved only after a successful
  connection (a wrong password is never saved). The failure reason (`wifi_err_reason_t`) is shown and logged.
  SNTP: `wifi_ntp`, `ntp_server` (default pool.ntp.org). Scan timeout 500 ms per channel.
- **RAM:** WiFi takes ≈ 100 KB of internal RAM (the rest is in PSRAM via `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP`);
  there is no swap, so large data goes in PSRAM or on SD (see "Watch internal RAM" under Workflow).
- **Bluetooth / the MeshCore app:** Arduino BLE (Bluedroid), Nordic UART, PIN (default 123456, encrypted in
  `ble.txt`), name "MeshCore-<name>" (≤ 26 bytes; longer gave a bootloop), our own implementation of MeshCore's
  companion protocol (MIT): device info, contacts, DMs/channels (queue of 32 in PSRAM), channels, adverts, time,
  battery, name, share position, PIN, restart, path hash mode (61, see below), export/import of the identity key
  (23/24; import saved encrypted + restart), custom vars (40/41: "gps:0/1"), auto add (58/59), repeater
  frequencies (60: none), Rx Log (PUSH 0x88 from `McNode::logRxRaw`), own telemetry (39: battery, chip
  temperature, GPS; Cayenne LPP channel 1). Radio/power changes from the app are rejected, except the same radio
  (OK) or another one (saved + restart); flood scope (54/63/64) is accepted but not used. The version string must
  be a plain "v1.18.0". On/off needs a restart. **The app may read the WiFi password** (decided 16 Nov 2026: the
  T-Deck must be paired with a PIN first); the CLI (`bleCli`, 66) answers get/set wifi.*, set wifi.clear, get
  name/board, "reboot", "ver", "clock", otherwise "Unknown command"; passwords are never logged. BLE pairing keys
  are in the internal NVS (allowed 15 Nov 2026). App over WiFi is not supported.
- **Path hash size:** the app's mode (61) is saved as `meshcore_path_hash` = mode + 1 and used for all our floods
  (`McNode::sendFloodScoped`/`setPathHashSize`); Settings > MeshCore "Path hash size" (0 = auto = the preset's
  `path_hash_size`, else 1).
- **SD encryption** (`storage/sd_crypt.*`, `ui/crypto_ui.*`): wifi.txt, meshcore/identity.txt, meshcore/channels.txt,
  meshtastic/channels.txt (and mqtt.txt, ble.txt) with AES-256-GCM ("DMC1"); key source `sd_crypto`: off / chip-id
  (default) / passphrase (typed at boot; PBKDF2-HMAC-SHA256 30,000 rounds, `kdf=2` and salt in crypto.txt, an old
  kdf 1 is upgraded at unlocking; our own PBKDF2 is checked against mbedtls in self-test `P`; the nets start only
  after unlocking, `startNets()`; the USB monitor can only do `s`/`p`/`h` until then) / efuse (HMAC_UP key;
  burning one is IRREVERSIBLE and requires typing USE EFUSE). A change re-encrypts all files; old text files are
  encrypted at boot and read back; a file that cannot be decrypted is never overwritten. `sdcrypt::shred`
  zeroes the old version of a secret file. The BLE PIN is never logged; an old `ble_pin` in settings.ini is
  moved to ble.txt at boot.
- **Profile export/import** (`storage/profile_io.*`, `ui/profile_ui.*`): one file with the MeshCore identity,
  names, MeshCore channels and contacts, Meshtastic channels, WiFi networks and MQTT, encrypted with a password
  (≥ 6 characters; AES-256-GCM, "DMX2", PBKDF2 30,000 rounds; "DMX1" still read) in
  `/dualmesh/eksport/<name>-<date>.dmp` (the format keeps its Danish keys `navn=`, `kortnavn=`, `=== FIL`). Import
  finds *.dmp there and in the card's root, shows the contents, replaces the files and restarts. **After an
  export the old device gets a NEW profile** (requirement): it warns first, checks the file, deletes the
  identity and names (`profile_io::retireIdentity`) and restarts after 8 s; channels, contacts and WiFi stay.
  Monitor `P` = self-test (deletes nothing).
- **MQTT bridge (phase 6, `net/mqtt_bridge.*`, esp-mqtt):** Settings > MQTT: Use MQTT bridge, Broker
  (`mqtt://host:1883`, `mqtts://` with `/dualmesh/mqtt_ca.pem` or IDF's root CAs), Username, Password (ENCRYPTED
  in `/sd/dualmesh/mqtt.txt` via `SettingsUi::setSecretFn`, never in settings.ini or the log; "-" deletes), Topic
  root (empty = `dualmesh/<3 bytes of MAC>`), Allow send from MQTT (default off; at most one per 10 s + the 10 %
  duty cycle), Status interval, Position in status. Topics: `<root>/rx/<net>/chan|dm/<url-encoded>`,
  `<root>/tx/...` (text or `{"text":...}`; MC DM: name or key prefix; MT DM: `!nodeid` or name),
  `<root>/result` (English errors), `<root>/status` (retained, with `batt_v`/`batt_pct`; LWT
  `{"online":false}`). Incoming messages come via `MsgStore::setPushHook` (JSON with `rssi`/`snr`) and are kept
  until the bridge connects. Set the broker with monitor `=` + `mqtt_broker=mqtt://<ip>:1883` (reconnects at once).
  Lessons: the broker host must accept TCP 1883/8883 and the WiFi must not isolate clients; for TLS the
  certificate needs the IP also as `DNS:` (mbedtls in IDF 4.4), EC keys (P-256; RSA-2048 ran out of RAM), and
  `MqttBridge::start` redirects mbedtls allocations ≥ 2 KB to PSRAM (`mbedtls_platform_set_calloc_free`).
  Test broker: `tools/dev/mqtt/` (`broker.py` on 0.0.0.0:1883 without login, `watch.py` logs
  `dualmesh/#` to `watch.log`, `pub.py <topic> <text>`, `serial_bridge.py`).
- **SD card as a USB drive** (`storage/usb_disk.*`): Settings > System > "SD as USB drive" (two clicks) or
  monitor `U` + `STORAGE`: an RTC_NOINIT flag + restart; `setup()` then runs only the screen and SD and shows the
  card via TinyUSB MSC. Eject or a trackball click ends with an RTC watchdog reset (`rwdt_ll_*`): a plain
  `esp_restart` keeps the PHY choice and the T-Deck came back without USB. "Eject" right after copying can fail
  while Windows is still writing: try again.

### Family (follow me, child, parent; Dec 2026)

- `lib/dualmesh/src/family.*` (host test `test_family`): the MeshCore payload (GRP_DATA, `kMcDataType` = 0xFFFF
  = MeshCore's developer namespace, magic "DMF1", 26 bytes + name), distance/bearing and the parent's `Watch`
  (an "away" alarm after two reports beyond the radius plus both GPS accuracies, cleared below 90 %; "lost"
  after N min unheard; an acknowledged alarm repeats every 2 min; reports within 5 s of the last are the copy
  from the other network). A device's id is its Meshtastic node number (also carried in the MeshCore payload).
- `net/family_link.*`: sends on the family channel on both networks (Meshtastic Position, signed; MeshCore
  GRP_DATA), the interval stretched for 10 % airtime; the channel must be private (MC: not Public or #hashtag;
  MT: own key). `ui/family_ui.h` = Settings > Family > "Family status" (children, heard devices, click =
  child). `hal/speaker.*` = the I2S speaker (MAX98357A, WS 5 / BCK 7 / DOUT 6, task on core 0, low
  priority). The alarm is `AppUi::showAlert` (over everything, Enter/click/tap acknowledges, the screen stays on).
- Child mode with a PIN (`family_pin`, encrypted in `/dualmesh/family.txt`) locks the Family settings, GPS,
  networks and Reset through `SettingsUi::setLockFn`; "Unlock (PIN)" unlocks until the next restart.
- Not tried on hardware yet; the MeshCore side needs two DualMesh devices.

### Logging

- **Log on SD (wish 15 Nov 2026):** everything logged with `dm::DLOG.printf/println` (`src/storage/sd_log.*`;
  use it, not `Serial.print`) goes to USB and to `/sd/dualmesh/logs/NNNN.log` (one file per boot, a new one at
  4 MB, at most 100, the oldest deleted; uptime HH:MM:SS.mmm on every line, the boot reason first). Written every
  30 s / at 16 KB in chunks of 512 B with a tick pause between (shared SPI bus); the file is created and first
  written in `begin()`, before the radio starts; a power failure loses ≤ ~30 s.
  BROWNOUT as boot reason is normal after the power switch. `L` = write now, `D` = send all log files over USB
  (`=== DMLOG-FILE <name> <bytes> ===` … `=== DMLOG-END <n> files ===`; before 0.1.8 `DMLOG-FIL`/`DMLOG-SLUT`),
  fetched with `python tools/fetch_logs.py [port] [logs/sd]`. "Clear log" (Settings > System, two clicks within
  4 s) deletes all and starts over with 0000.log (`SdLog::clearAll`).
- Every minute (`logFieldMinute` in main.cpp, debug log): `[GPS]` (fix, satellites, HDOP, position with 5
  decimals, altitude, speed; local only), `[MEM]` (internal free, largest block, lowest; PSRAM), `[UI]` (screen,
  tab/subscreen, longest `AppUi::draw` and `lv_timer_handler`), `[NOISE]`, `[SD]`, `[MT] us: …`; received
  packets as `[RX MC]`/`[RX MT]` with RSSI/SNR (compare with `[GPS]` for range). Also
  `[STAT]`/`[POWER]`/`[DIAG]`, `[SLOW]`, `[CHANNEL]`, `[MC]`, `[MT]`, `[CLOCK]`, `[UI] screen off/on`. Log tags
  are English since 0.1.8 (old logs: KORT, SPOR, UR, KANAL, BESKED, STOEJ, TRAEG, STROEM, FEJL, RXFEJL, FREKV,
  HENT, KRYPTO, PROFIL, LISTE).
- **Battery:** GPIO4 × 2 (not calibrated against a voltmeter; with USB it shows the charging voltage);
  `batteryPercent()` uses a LiPo curve (101 = external power) for the status screen, the tab bar, MQTT and
  Meshtastic telemetry.

### LVGL UI (phase 4)

- LVGL 8.4.0 (`include/lv_conf.h`), objects and the draw buffer (320 x 40) in PSRAM, started on first use
  (`lvport::begin`). Fonts: Montserrat Medium 14/16 and SemiBold 20 from our own generator (the 8x16 font's
  character set + typographic characters); LVGL's Montserrat 14 is the fallback for `LV_SYMBOL_*`.
- **Everything is drawn with LVGL** (requirement 16 Nov 2026): AppUi keeps the logic, `app_ui_lv.cpp` draws;
  `StatusDisplay` is only init, `pushRect`, on/off and backlight. **No menus or subscreens may be a text grid**
  (requirement 22 Nov 2026).
- Settings (`SettingsUi::view`): 7 rows of 18 px in 14 px, blank rows 6 px, the group header as a colored bar,
  label left / value right, explanation and help in 12 px, Save/Cancel with round corners (approved 16 Nov
  2026). Font sizes: 14 px everywhere (tab bar 22 px), secondary text 12 px. Lesson: LVGL's theme gives flex
  containers a gap; `noStyle` resets it (`pad_gap`), otherwise the bottom is pushed off the screen.
- Channel (`ChannelsUi::view`, filter in the title line), Contact and Chat: the selected row is a light blue
  bar (not while the tab bar has the cursor); lists are only rebuilt on change. **Chat (approved 16-17 Nov
  2026):** DMs and channels as bubbles (rounded, background 0x2124, border in the contact color / green for
  mine; theirs left, mine right, time and status small below; in channels the sender's name at the top in its
  color, own name hidden); @ mentions colored (green = us, light blue = others), a tap on another's bubble = an
  @ mention. LVGL breaks lines only at spaces/punctuation (`LV_TXT_BREAK_CHARS`).
- **Subscreens** (`PanelView`/`PanelRow` in `ui/panel.h`, drawn by `AppUi::lvDrawPanel` in Settings style; chosen by
  the user 22 Nov 2026): status lines, rows Header/Item/Info/Blank, note, help or yellow input, QR to the right
  (`qrText`); taps via `tapRow`; Status scrolls (`statusView` in main.cpp). The bug report's QR page has a large
  code on the left (no LVGL color codes: they break wrapping). The SOS confirmation is a PanelView
  (`sosConfirmView`).

### Meshtastic (phase 3)

- **Receive:** `MtNode` decrypts all packets on our channels and decodes Data (portnum 1, payload 2, want_response
  3, dest 4, request_id 6, emoji 8; unknown fields skipped) and the ports text (1), Position (3), NodeInfo/User (4),
  Routing (5), Telemetry (67), Waypoint (8). Node database (200, PSRAM, `/sd/dualmesh/meshtastic/nodes.txt` every
  minute on change); names instead of !nodeid; reactions stored in the UI language; DMs with the channel key
  (`mtd_<nodenum>`) and PKI (hash 0). The Contact tab lists Meshtastic nodes after MeshCore. Self-test `X`.
- **Send:** `MtNode::sendText/sendNodeInfo/sendPosition` via `mt_tx::buildData`; a channel message is
  "delivered" when another node is heard relaying it. NodeInfo (long = the profile name, short = Short Name or
  the last 4 hex, hw_model 50, role CLIENT_MUTE unless relaying) 1 min after start, every `meshtastic_nodeinfo_h`
  hours (3) and on requests. Position only per "Share position" (exact = precision_bits 32, approx. = 15), every
  `meshtastic_position_min` (30); position requests are not answered when it is not shared. "May transmit"
  `meshtastic_tx` (default on). **Data channel** `meshtastic_data_channel` (empty = primary): regular position and
  telemetry go there (nothing if it does not exist); NodeInfo and SOS always use the primary; answers go on the
  request's channel.
- **PKI (clean room from `docs/meshtastic_protokol.md`, `net/mt_pki.*`):** own X25519 key in
  `/sd/dualmesh/meshtastic/identity.txt` (secret, encrypted, in the profile export); **node number = CRC-32 of the
  public key**. PKI DMs: SHA-256(X25519) key, AES-256-CCM (own RFC 3610, tag 8, extraNonce), want_ack, ACK/NAK via
  Routing (35 = unknown key → we send NodeInfo), 3 attempts of 20 s, then DELIVERED, "sent to mesh" (relayed, no
  ACK; the phone app gets an implicit ACK) or FAILED. XEdDSA signature (Data field 10) on our text/NodeInfo/Position;
  received signatures are checked; a new node's key is accepted only if its CRC-32 = the sender.
- **Relaying** (`meshtastic_relay`: off = CLIENT_MUTE (default) / own channels / all = CLIENT; section 9 of the
  protocol document): a wait of 2 x CWmax slots + a random window by SNR, cancelled when another node sends it,
  upgraded on more hops, cancelled on an answer to a DM between others; at most 6 queued; the 10 % applies. ACKs
  use used hops + 2 and are resent when the sender repeats. Own telemetry `meshtastic_telemetry_min` (default 0 =
  off). **Not seen:** relaying with real nodes (needs 3 nodes).
- **The Meshtastic app over BLE** (`net/mt_ble.*`, `net/mt_phone.*`): want_config in two rounds (69420 = config,
  69421 = nodes) + QueueStatus after each packet; own telemetry answered locally; nodes without NodeInfo are named
  "Meshtastic xxxx". **Not tried:** a DM from the app, admin changes.
- **GPL review (requirement):** `docs/gpl_revision.md`, `tools/gpl_compare.py`; last repeated 29 Nov 2026 with 0
  findings. Repeat after larger changes to the Meshtastic code and before a release.
- Monitor `C` = add a channel (`mc,name,key` / `mt,name,psk`; the key is not logged).

## Power save (22 Nov 2026)

`cpu_eco` (Settings > System > "Power save (CPU)", default on): CPU 80 MHz while the screen is
off, 240 MHz when it turns on (`AppUi::setPowerFn`, `[POWER] CPU … MHz` in the log). Measured with
the screen off: radio gaps unchanged, no `[SLOW]`. ESP-IDF's automatic light sleep (`CONFIG_PM_ENABLE`)
is not enabled in Arduino-ESP32 2.0.14's prebuilt libraries and requires a self-built framework. The radio
task is event-driven (DIO1 + esp_timer), loop has `delay(5)`. The current is not measured (no meter).
**GPS power save** (`gps_eco`, Settings > GPS, default on): u-blox UBX-RXM-PMREQ (backup,
woken by UART RX: 8 x 0xFF) when nothing has used the GPS for 60 s: screen off, no track,
no "Share position" (MC/MT/MQTT), no SOS, the clock set. **SOS has priority over everything** (requirement):
no GPS sleep and CPU 240 MHz during SOS. Track: the GPS stays awake; only the screen/CPU save.
`setEnabled(false)` also sends the sleep command. Measured 22 Nov 2026: 34 bytes from the module in 62 s of
sleep (awake ≈ 30,000), a fix 10.4 s after waking indoors. With USB to a PC the screen does not turn off
(unless "Off also on USB"), so the sleep is only seen on battery.

## Language (22 Nov 2026, English source since 29 Nov 2026)

**English is the source language:** the English texts in the code ARE the keys. `lang/<id>.txt`
(e.g. `da.txt`, "#name: Dansk", lines `English<TAB>translation`, `\n` = newline) is applied when the text
is drawn: `setText` in `app_ui_lv.cpp` calls `i18n::tr` (`lib/dualmesh/src/i18n.*`, test
`host/tests/test_i18n.cpp`). printf fields in the key match anything ("Sent to %.30s" /
"Sendt til %.30s"), number fields only numbers; a captured piece that is itself a key ("off") is translated too.
User content (message text, sender names) is set with `lv_label_set_text` and not translated; logs are
never translated. Status lines Meshtastic writes into a DM (`MtNode::noteInDm`, reactions) are translated
when stored. **New UI texts:** run `python tools/gen_lang.py` (finds the strings in `SOURCES`: src/ui, main.cpp and
some net/storage/map files; skips log calls, file headers and arguments to strcmp/fopen/…), merges them into
lang/*.txt with an empty translation, builds `src/ui/lang_builtin.h`), translate the empty lines (many are
identity entries like format strings and stay empty) and run it again. The setting "Language"
(`language`, System, restart, **default English**) chooses the language (`ui/lang.*`); extra languages as
`/dualmesh/lang/<id>.txt` on SD (`lang/index.txt` is the download catalog). Untranslated patterns are loaded as
themselves; Danish labels at most 17 characters, values at most ~21 (otherwise they are cut).

## Bug report (wish 17 Nov 2026: solution 1 + 2)

Users must be able to send logs to GitHub without sensitive data. There is NO token in the firmware and
no server: the user creates the issue with their own GitHub account (also for GDPR reasons).
- **Solution 1, QR code (`report_ui.h`):** Settings > System > Bug report shows this boot's
  reason and the latest saved crash; Enter/click shows a QR code (210 px, top left,
  `Panel::qrSize`) with `.../issues/new?template=bug_report.yml&version=&boot=&crash=`.
  The link has ONLY the version, boot reason and crash addresses (at most 287 characters = QR version 12 with
  3 px per module; the backtrace is trimmed from the back, today 7 frames). `x` twice deletes the saved
  crash (`esp_core_dump_image_erase`, 64 KB flash ≈ 0.5-1 s with the cache disabled).
- **Crashes:** core dump to flash is enabled in Arduino-ESP32 2.0.14's sdkconfig, and
  `default_16MB.csv` has the partition `coredump` (64 KB @ 0xFF0000). `crashinfo::logAtBoot` writes
  at boot after PANIC/INT_WDT `[CRASH]` lines (error type, task, PC, backtrace in
  exception decoder format, ELF-SHA256 + whether it is the same build). The task watchdog gives no dump.
- **Solution 2, the web page `docs/rapport/index.html`:** WebSerial (Chrome/Edge; Espressif VID
  0x303a) sends `I` every 3 s until the `=== DMREPORT ===` block comes (keys `version`, `board`, `boot`,
  `uptime`, `crash`; opening the port restarts the T-Deck), then `d` (the 3 newest log files in the DMLOG
  format). Alternatively files from the SD card are chosen; then version/boot/crash are found in
  `[LOG] DualMesh …`, `[LOG] logging to SD … (boot: …)` and `[CRASH]`. The page also reads the Danish
  block/lines from firmware before 0.1.8 (`DMRAPPORT`, `opstart`, `logger til SD`). The scrubbing happens in
  the browser; the user reviews it (marks `‹…›`), can edit, downloads the .txt and opens a prefilled issue,
  where the file is dragged in. The report text is always English.
- **The scrubbing (`scrub.js`):** only words the firmware writes itself survive (`vocab.js`, from
  DLOG formats + literals ≤ 40 characters; names from the help texts' examples are blocked in
  `DENY`). Before the word check: message texts (the whole text + channel/person name, except public
  default channels), quoted values, positions, IP/MAC/e-mail/URL hosts, PIN/psk/pass=,
  base64 keys, long hex, long numbers (not counters `x=…`); node, conversation and packet ids get
  fixed aliases (`!‹node1›`). Message rules exist for both English and the old Danish log lines.
  **New log lines:** run `python tools/gen_scrub_vocab.py` and the test
  (`node docs/rapport/scrub_test.js` or open `docs/rapport/test.html`); the corpus fills all
  `%s` with canaries and requires that none survive. New lines with message text must have a
  rule in `MESSAGE_RULES`. Never log secrets (passwords, keys) – the scrubbing is a
  safety net, not a permission. Old Danish logs are scrubbed harder now (their words are no longer in the
  vocabulary) – the safe side.
- GitHub Pages and the label `bug report` are on (the repo is public). The template is `bug_report.yml`
  (English; field ids `version`, `boot`, `crash`, `description`, `log`, `privacy`).
- **Tried 22 Nov 2026:** builds, `I`/`d` in the monitor work, and a temporary `abort()`
  gave `[CRASH]` lines at the next boot (PANIC, backtrace with the same PCs, "same build") and
  the crash in the report header. The menu item and the QR code seen and approved the same day: the GitHub app
  shows the template choice, and "Bug report" opens the browser with version, boot and crash filled in.

## Releases and downloads from GitHub (23 Nov 2026)

- **Builds for users (requirement: nobody should have to build):** tag `v<version>` (= `DM_FW_VERSION` in
  `src/version.h`) → `.github/workflows/release.yml` builds on GitHub Actions, `tools/release.py`
  packages (`dualmesh-tdeck_plus.bin` = app for OTA/launcher, bootloader/partitions/boot_app0,
  `version.txt` with size+sha256, `manifest.json`, `notes.md`, `dualmesh-licenses.zip`) and makes the release;
  then `pages.yml` on main is started (the Pages environment only allows main), which puts `docs/` + the latest
  release on GitHub Pages (build_type = workflow). No combined image from 0x0: it would overwrite NVS.
  The release history is in `CHANGELOG.md`; 0.1.9 was the first release built on the self-hosted runner.
- **Self-hosted release builds (30 Nov 2026, the user's choice):** `release.yml` takes `runs-on` from the
  repo variable `BUILD_RUNNER` (now `["self-hosted","dm-build"]`, the user's build server; `gh variable
  delete BUILD_RUNNER` = back to `ubuntu-latest`). ONLY the release workflow may use it: the repo is
  public, so `pull_request` workflows (Semgrep) stay on GitHub-hosted runners, and fork PR workflows need
  the maintainer's approval for all external contributors (repo setting; never approve a fork PR that
  touches `.github/workflows`). Actions > Release > Run workflow = a dry run (build + package, no release,
  no issues closed, no Pages). Job timeout 90 min: a stalled PlatformIO download never ends by itself
  (seen on the first run). Server details stay off GitHub (local notes only).
- **Actions pinned to SHAs (30 Nov 2026, Semgrep):** every `uses:` is a full commit SHA with the version
  in a comment; Dependabot (`.github/dependabot.yml`, monthly, 7-day cooldown) proposes updates.
  `dm::appendf` (`src/util/appendf.h`) is the way to build a string in parts (never `n += snprintf`).
- **The flash page** `docs/flash/` (https://geekgarage.github.io/dualmesh/flash/): ESP Web Tools 10
  from unpkg (Apache-2.0), English/Danish; flashing a T-Deck from it tried and works (5 Dec 2026).
- **`net/dl.*`:** one HTTPS download at a time in its own task (follows redirects itself,
  `buffer_size_tx` 2048 for GitHub's long signed addresses, Range resume to `<path>.part`,
  fsync every MB, free space via `f_getfree` on `sdfw::pdrv()`), to memory (catalog, 64 KB),
  SD or OTA (`OTA_WITH_SEQUENTIAL_WRITES`, SHA-256 must match before `esp_ota_set_boot_partition`).
- **`ui/downloads_ui.h`:** catalogs in the repo (`keyboards/index.txt`, `lang/index.txt` from
  `gen_lang.py`, `maps/catalog.txt`), Settings > Keyboard "Get layouts", System "Get languages",
  Map "Get map packs"; `installed.txt` per folder; a downloaded layout is added to `keyboard_extra`
  ("Extra characters") unless it is the screen language's own.
- **`ui/ota_ui.h`:** System > "Update firmware" (`releases/latest/download/version.txt`); under
  a launcher (`nvstool::launcher().found`) the .bin is saved in `/dualmesh/firmware/` instead. `[OTA]
  running from <partition>` at boot. **Update check (wish 24 Nov 2026, `updateCheckTick`
  in main.cpp):** 15 s after WiFi connects version.txt is fetched; a newer version = a popup over everything
  (`AppUi::showUpdateNotice`, "Update now" opens Update firmware / "Later"), otherwise nothing. Once
  per boot + every 24 hours, an error = a new attempt in 10 min. Seen and approved 24 Nov 2026.
- **Map packs:** releases `kort-2`, `kort-3` … (`--latest=false`, otherwise OTA does not find the firmware),
  uploaded automatically from a build server (its setup is never put on GitHub; only the map files).
  **File and catalog names are English** (Denmark, Iceland, Faroe-Islands, Greenland-…, Svalbard-NN, Nordics-NN;
  requirement: English by default). The T-Deck shows the file name with '-' as a space (`PmTiles::probe`);
  the metadata's `"name"` is not used. Never publish packs with the user's home area.
  **The whole world (wish 23 Nov 2026):** jobs per country (server-side job generation; `tools/maps/world_jobs.py`
  is the older version), nearest to Copenhagen first, Antarctica only zoom 0-10. The build server makes them in a
  queue, uploads each pack (kort-N; a new release at 950 files) and **deletes it locally afterwards**; the source
  data is deleted after each country. `build_regions.py` exits with an error if zoom 12 or a part fails, so the
  queue does not mark a country as done (a DNS outage once gave 198 empty countries).
  **Memory (30 Nov 2026):** the cache's `index.pkl` grows with every part of a country, and every worker
  loaded all of it (Canada: 46 M entries = 7.9 GB per worker, x56 workers -> OOM kills, BrokenProcessPool on
  parts 56-58). Now `make_map.py` gives the workers an index with only the area's own tiles (`part_index`)
  and picks the worker count from the memory limit (`auto_jobs`: the container's cgroup limit or
  `--max-ram-gb`, 85 % of it, 1 GB + 200 B per index entry per worker, measured; at most one per core).
  The maps container's limit is 80 GB (the user's choice). The build server runs its own copy of
  `tools/maps/` (copy the file there after a change). The catalog is layered
  (firmware 0.1.5+, `DownloadsUi`): `maps/catalog.txt` ("> europe.txt Europe") > `maps/<continent>.txt`
  ("> c/germany.txt Germany") > `maps/c/<country>.txt` (pack lines `<file> <bytes> <zoom> <url> <name>`); the server
  writes them in one commit per pack (Git Data API). The old flat catalog `maps/index.txt` (firmware before 0.1.5)
  was deleted on 26 Nov 2026. Partially downloaded packs can be deleted (click in Get map packs,
  and `.part` files are at the bottom of Map packs on the map); tried and approved 23 Nov 2026.
  **Launcher (bmorcelli):** installation from SD always makes a new app partition as long as there is
  room (`dualme`, `dualm1` …); only when the flash is full is an existing one offered. That is the Launcher's
  design; the firmware must not write in the launcher's partitions (the user's requirement).
  **Launcher#492 implemented (27 Nov 2026, Launcher beta, branch `update_exist_firm`; check at the next
  update):** when the .bin's label base (`launcherPartitionSanitizedAppLabelBase()` of the file name) matches
  an installed app, Install from SD offers "Update <app name>" above "Install" (LauncherHub OTA: New
  Install / Update / Cancel). Update flashes in place if it fits, otherwise recreates the app in free space,
  and as a last resort compacts the flash (moves other apps and their data; never the Launcher, NVS,
  otadata or system partitions); the label and registry entry are kept. So **keep every firmware file name
  starting with `dualmesh`** (release asset `dualmesh-tdeck_plus.bin`, the OTA copy in `/dualmesh/firmware/`
  and test builds such as `dualmesh-0.1.8-test.bin` all give the base `dualme`). Not covered yet: WebUI and
  link favorites (still a new copy). Do not cut power during "Optimizing flash". Our SD data is unaffected
  (it is not a Launcher backup). Feedback from T-Deck Plus testing (especially an update that needs
  compaction) is welcome on the issue (replies only after the user's approval).
  **The test T-Deck runs that Launcher build (29 Nov 2026, the user's request):** the T-Deck Plus artifact of
  run 46000291925 (`update_exist_firm` 3cb5e29; the "beta" release is built from main and does NOT have
  Update), app extracted from the merged image at 0x10000 and written with esptool to `app0` (0x10000)
  only; bootloader and partition table untouched (table: nvs, otadata, app0 test 1536K, coredump,
  dualme ota_0 3648K @ 0x1a0000). Launcher and DualMesh both start. "Update DualMesh" from SD tried by the user the same day:
  flashed in place (one `dualme`, same offset/size, no `dualm1`); feedback posted on #492. Not tried: an
  update that needs flash compaction.
  Lesson: esptool `read_flash` of 1.5 MB over the T-Deck's USB broke off with "Corrupt data" at 41 %;
  reads of 512 KB worked (~30 kbit/s).
  **Name consistency (requirement 29 Nov 2026):** the product name is "DualMesh" everywhere; every
  firmware file name starts with `dualmesh` (lower case, no other prefix), the release asset stays
  `dualmesh-tdeck_plus.bin` (LauncherHub's `asset_contains` and `fid_prefix` "DualMesh" depend on it; the
  catalog entry is "DualMesh (Plus)" in bmorcelli/M5Stack-json-fw `3rd/`), and the app description in the
  .bin says project "DualMesh" + `DM_FW_VERSION` (`tools/app_desc.py`, a PlatformIO post script that
  patches `.flash.appdesc` in firmware.elf before elf2image; checked with `esptool image_info --version 2`).
  The 6-character label base `dualme` is not unique (any "DualMe…" file matches), so a stronger check in the
  Launcher (compare the project name in the .bin) was suggested on Launcher#492 (29 Nov 2026). The Launcher only starts at power-on and after deep sleep; an
  `esp_restart` goes back to DualMesh. Therefore "Restart now" after a firmware saved on SD goes into deep
  sleep for 0.5 s (`g_restart_launcher` in main.cpp); tried and approved 24 Nov 2026.
- **Tried 23 Nov 2026:** OTA (0.1.0 written in app1, SHA-256 OK, restart), the flash page in the
  browser (v0.1.1) and OTA again to v0.1.1; monitor `G` fetches the catalog + version.txt.
  **Lesson:** IDF 4.4's certificate bundle fails on Let's Encrypt's cross-signed chain ("PK verify
  failed") → own roots (`src/net/gh_roots.h`, `tools/gen_gh_roots.py`); the roots parsed in internal
  RAM emptied it (lowest 1 KB, "ctr_drbg_seed -1", a crash in the radio task) → all mbedtls blocks and
  HTTP buffers (> 4 KB, `SPIRAM_MALLOC_ALWAYSINTERNAL` = 4096) in PSRAM, a start requires 24 KB free.
- **Later (wish):** DualMesh in the T-Deck Launcher's firmware catalog (LauncherHub, bmorcelli/M5Stack-json-fw)
  via an issue on bmorcelli/Launcher ("Add new app to the Catalog"): category `t-deck`, the app image
  `dualmesh-tdeck_plus.bin` from releases.
- **Under bmorcelli's Launcher (tried 23 Nov 2026):** Launcher is in `app0` (subtype
  **test**, 1.5 MB), DualMesh in `dualme` (ota_0, the size fitted to the app), `coredump` exists. DualMesh runs,
  finds the SD data and the map pack. The Launcher is detected (`nvstool::launcher`: factory/test partition or
  running from a partition ≠ app0/app1; the project name is "arduino-lib-builder" for all Arduino apps and cannot be
  used). **Lesson:** after the Launcher's USB drive mode the app starts without serial USB (the PHY choice survives a
  software restart) – the reset button helps. Development under the Launcher: `esptool write_flash
  0x1a0000 firmware.bin` keeps the layout (check that the app fits in the partition).

## Phase plan

1. Radio on hardware: measure the switch time, fine-tune CAD, solve SPI sharing with the screen. Criterion: the measured
   loss resembles the simulation. (Missing: a loss measurement with the Heltec as the peer.)
2. The MeshCore library connected to the scheduler: channels, DMs, contacts, simple UI.
   (Brought forward 15 Nov 2026: WiFi, GPS, SOS and the MeshCore app over BLE, see above.)
3. Meshtastic: receive/send LongFast and own channels, NodeInfo, Position, PKI DMs. **Done
   22 Nov 2026** (tried against the Heltec, GPL review repeated); only relaying with 3 nodes is missing.
4. Shared UI (LVGL) and message store for both networks, incl. trackball settings. **Done 22 Nov
   2026:** everything is drawn with LVGL, no text grid.
5. Bluetooth: the MeshCore companion protocol first, then the Meshtastic phone API. **Done.**
6. MQTT bridge (topics `<root>/rx|tx/<net>/chan|dm/...`, see the spec). **Done.**
7. Map with GPS and offline download of tiles to SD (not from OSM's own server). ← **in progress**
   (22 Nov 2026): `tools/maps/make_map.py` (mapvenv: pmtiles, mapbox-vector-tile, Pillow) fetches
   OSM vector data for an area from the newest Protomaps build (HTTP range only) and draws
   raster tiles in our own style itself (4x4 metatiles, so names are not cut; PNG with 32 colors; all
   CPU cores) into one PMTiles v3 file. `--cache <folder>` first fetches the area's source data in large
   merged chunks (Denmark z0-15: 1 GB in ~4 min) and reuses them; pure sea is not drawn.
   License: map data ODbL, the tiles are a "produced work" and may be shared (e.g. as a GitHub release,
   ≤ 2 GiB per file; the T-Deck's `fseek` is 32-bit, so keep packs under 2 GB) with
   "© OpenStreetMap contributors" at the map; never from OSM's own tile servers. Protomaps'
   `landcover` layer (z0-7) is ESA WorldCover under CC-BY 4.0 (their LICENSE_DATA.md) and is NOT drawn
   (checked 22 Nov 2026), so the packs are only OSM (ODbL) + Natural Earth (public domain). T-Deck: the tab **Map**
   (Channel | Contact | Map | Settings), `src/map/` (PMTiles reader, PNG decoder to byte-swapped RGB565, ROM inflate
   with the decompressor on the heap, 20 tiles in PSRAM, one loaded per draw). Packs in `/dualmesh/maps/*.pmtiles`
   (put on with the USB drive or downloaded). **Many packs as one map (29 Nov 2026):** `MapView` knows up to 4096
   packs (header only, `PmTiles::probe`, objects in PSRAM) and opens at most `kOpen` = 4 at a time
   (`ensureOpen`, LRU), only those whose area covers the tile to be drawn. SD `max_files` = 10
   (with 4 only 2-3 packs were opened). No physical merging of files (FAT32 4 GB, 32-bit
   fseek 2 GB, the SPI bus). Two packs as one map tried and approved 5 Dec 2026 (Malta test packs).
   Internal RAM 44 KB free with BLE (before 53). The trackball pans, click/`c` centers and follows the GPS, `+`/`o`
   zoom in and `-`/`i` out (the keys' printing), dragging with a finger pans, the buttons +/-/GPS/menu on the
   right, Backspace = the tab bar; a thin red crosshair shows the point when the map does not follow the
   GPS (the coordinates in the info line). **Shared locations (22 Nov 2026):** Enter/`m`/the menu button =
   the map's menu: "Share in a conversation", "Share and save on the map", "Save on the map", "Remove point" (a point
   ≤ 15 px from the crosshair), "Clear all saved points" (two clicks). Share: choose a conversation in
   Channel/Contact, the text "📍 latitude, longitude" (`lib/dualmesh/src/geo_text.h`, works on both networks and in
   apps) is put in the input; "save" saves the point with the conversation's name when it is sent. The chat's gear
   menu has "Share my position" (GPS). Received ones are saved only when you choose so: a tap on a bubble with a
   location = "Show on the map"/"Save on the map" (touch only). Points: orange squares with a label,
   `/sd/dualmesh/maps/points.txt` (`map/map_points.*`, at most 64). **Tracks (22 Nov 2026,
   `map/track.*`, `ui/tracks_ui.h`):** the map's menu "Start track"/"Stop and save track"/"Hide shown
   track"; a GPS point every `track_interval_s` (5) s when you have moved `track_min_m` (10) m;
   written in chunks every 30 s to `/sd/dualmesh/tracks/<YYYYMMDD-HHMMSS>.csv` (latitude,longitude,
   unixtime,altitude), on stop also `.gpx`. The recording continues after a restart (`track_rec` in
   settings.ini). The map's menu > "Saved tracks" (a panel over the map; panels can be opened on Settings and Map,
   `AppUi::panelOn`): click = show on the map (violet; the recording is red),
   Backspace 2x = delete. The points are kept as Mercator 0..1 (float) in PSRAM (at most 20,000, thinned
   out), drawn as lv_line segments (6 of 160 points). Shortcut on the map: `s`.
   **Geocaching (22 Nov 2026, `map/caches.*`, `ui/caches_ui.h`), source 1 of 2:** GPX files in
   `/sd/dualmesh/caches/*.gpx` (a Pocket Query from geocaching.com, a download from opencaching.de;
   the Groundspeak extension; our own streaming parser, extra waypoints without difficulty/terrain are skipped;
   at most 3000 caches + 512 KB of hints in PSRAM). The map's menu/`g` = "Geocaches": the nearest 30
   (from GPS, otherwise the map's center), left/right = all/not found; details with type,
   size, D/T, distance/bearing, hint (click/h), Navigate here, Show on the map, Found/Not found
   and "Remove from the list" (two clicks; hides the cache in the list and on the map; the filter "removed" can
   restore it) (`/sd/dualmesh/caches/found.txt` with F/N/H, the newest line wins; `<sym>Geocache Found</sym>` in GPX
   counts too). The map (from zoom 10): squares in the type's color (found ones gray), the code from zoom 14,
   an orange dashed line to the target and "-> CODE distance direction" in the info line. Geocaching.com's API
   requires a partner agreement and their terms forbid automatic downloading: only use GPX that the user
   fetches. **Source 2: Opencaching over WiFi** (`net/okapi.*`): Settings > Map
   `okapi_site` (default www.opencaching.de), `okapi_key` (the user's free consumer key from
   `/okapi/signup.html`, never logged), `okapi_radius_km` (10), "Fetch caches now"; or `o` in
   the Geocaches list. OKAPI `services/caches/shortcuts/search_and_retrieve` (nearest, at most 500,
   fields code|name|location|type|size2|difficulty|terrain|hint2) in its own task over HTTPS
   (esp_http_client + IDF's root CAs, mbedtls blocks in PSRAM); the answer (our own small JSON reader)
   is saved as `/sd/dualmesh/caches/opencaching.gpx` and loaded with the GPX reader (works offline
   afterwards). Not tried with a real key on the T-Deck. Denmark z0-15 = 1.65 GB, 477,637
   tiles, drawn in 16 min; the first opening starts at the own position. Dots: own
   (blue) and nodes from both networks with a position (contact color + name). Seen and works 22 Nov 2026
   (two different areas). **The map done 22 Nov 2026:** a blue arrow in the direction of travel on the own
   dot (GPS heading above 2 km/h, `MapMarker::heading`), the map's menu/`k` = "Map packs"
   (`ui/maps_ui.h`: name, zoom, MB; Go to / Delete the pack with two clicks, `MapView::goToPack/
   removePack`), Settings > Map > "Map sensitivity" (`map_sensitivity` 1-10, 4·n+4 px per step,
   default 5 = 24 px). The map menu scrolls with many items (`kMenuMax` 12).
   **Meshtastic waypoints (22 Nov 2026, port 8, section 13 of the protocol document):** received ones on
   our channels become magenta dots (`MapPoint::kind` 1, the same id = an update, expired =
   deleted; `MtNode::setWaypointFn`); the map menu "Send as waypoint (<Data channel>)" sends
   the crosshair's point (name = a saved point under the crosshair, otherwise "DualMesh HH:MM"), signed.
   Tried both ways against the Heltec (2.8.2): reception (id, name, position), sending on
   DMtest (all fields decoded by the Meshtastic library) and deletion both ways (expire 1).
   Monitor `W`/`w` = send/delete a test waypoint, ONLY on DMtest. **Lesson:** an empty "Data channel" =
   primary (LongFast): a test waypoint once went out publicly by mistake and was deleted again; always test
   with an explicit private channel. **Field notes:** `e` in the Geocaches list writes
   `/dualmesh/caches/geocache_visits.txt` (UTF-16LE, "CODE,YYYY-MM-DDTHH:MMZ,Found it,\"\"") from
   found.txt (only the newest status per cache); upload on geocaching.com/Opencaching.

Trackball (made 15 Nov 2026): axis lock – a step on one axis blocks the other for 0.5 s, and
scattered side pulses are forgotten after 0.4 s, so scrolling does not jump sideways; a tab change requires
`trackball_deadzone` (1–10, default 3) steps sideways. Tried and approved 15 Nov 2026 ("works perfectly").
Spec: trackball sensitivity 1–10 (default 5), acceleration, a separate map sensitivity, dead zone,
click delay 150 ms, invert axes; saved and take effect at once. See the spec.

## Open decisions (ask the user, do not guess)

None open. (Decided earlier and described above: the MeshCore app before the Meshtastic app, map packs made
by us from OSM data, relaying that can be turned on (default off), keyboard layouts in the repo.)

## Workflow

- Git (rule 15 Nov 2026): **always commit after changes** (small, coherent commits
  with an English message since 29 Nov 2026), and **push for larger changes** such as new features, without asking.
  Never commit non-working code without saying so in the message. `logs/` is not committed.
- Make small, testable steps: build → flash → read the log → adjust.
- **Release notes (requirement 23 Nov 2026):** every firmware release must say what is added,
  changed and fixed. Write it continuously in `CHANGELOG.md` (English, `## [x.y.z] - unreleased` with
  `### Added/Changed/Fixed`) for every change the user can notice; at release the date is set.
  `tools/release.py check` rejects a tag without a section (or with "unreleased"), and `package`
  puts the section into the release notes. Does not apply to map pack releases (kort-N).
- **Bug reports (28 Nov 2026):** when an issue is fixed in the code, it gets the label
  `fixed in next release` (and the issue number in CHANGELOG); the release workflow closes it with a
  link to the release and removes the label. Replies on issues are in English and are only posted after
  the user's approval.
- **Public pages are in English with Danish as an option (requirement 23 Nov 2026):** `README.md` (English)
  and `README.da.md` (Danish) are kept in sync; the bug report page (`docs/rapport/index.html`) has both
  languages in `TEXT` (default English, `?lang=da` or the language button). New texts must go in both.
  The repo's description on GitHub (shown when the link is shared) is in English; homepage =
  https://geekgarage.github.io/dualmesh/ (the front page `docs/index.html`); social preview =
  `assets/social/dualmesh-github-preview.png` (`tools/social_image.py`).
- The repo is public (23 Nov 2026, new history): never commit names, node ids, positions,
  WiFi names, IPs or keys from real devices; use made-up test values. The author e-mail
  is GitHub's noreply address (the repo's git config). Nothing about the build server's setup goes on GitHub
  (only the map files).
- **Watch internal RAM (noted 29 Nov 2026):** the 0.1.8 test build logged `[MEM] internal 43 KB free
  (largest block 20 KB, lowest 15 KB)` with BLE, WiFi and the update check running; the first boot of the same
  firmware showed lowest 38 KB / largest 33 KB before the update check. The likely cause is the TLS connection of
  the update check (`updateCheckTick` → `net/dl`, ~15 s after WiFi connects), which needs ≥ 24 KB to start.
  Not a problem yet, but **if crashes, "ctr_drbg_seed -1", failed downloads/MQTT TLS or BLE trouble appear,
  check `[MEM]` lowest/largest block in the SD log first** and compare with these numbers. Since 29 Nov 2026
  `util/mem_log.h` (`memLog`) writes a `[MEM] <step>: …` line at WiFi connect, MQTT connect, app connects and at
  the start, TLS connect and end of each download (`net/dl`, `net/okapi`), so the step that takes the memory shows.
  **Measured 29 Nov 2026 (WiFi on, BLE/MQTT not connected):** update check start 44 KB free / largest block 33 KB;
  during TLS 28 KB / 19 KB (lowest 24-25 KB); after it 44 KB free again but the largest block stays at 19-20 KB
  (fragmentation, stable for 36 min: no leak). So one TLS download costs ~16 KB of internal RAM while it runs.
  Risk: a second TLS session at the same time (MQTT over TLS, Opencaching) or the phone app connecting during a
  download; a later single download still works (the start requires 24 KB free in total). Possible remedies:
  move more buffers to PSRAM, delay the update check until BLE is idle, or free LVGL/WiFi memory.
- **Log level (requirement 29 Nov 2026):** the release runs a minimal log (`debug_log=0`, default):
  boot info, events, errors and one `[STAT] …` status line every 10 min. Settings > System > "Debug log"
  (`debug_log=1`, applies at once, monitor `=debug_log=1`) adds the detailed lines: use `DLOG.dbg()` /
  `DLOG.dbgln()` for anything frequent (statistics every 10 s, every packet), any message text and any
  position; plain `DLOG.printf` only for events and errors. With the debug log on, `[SETTINGS]` lines list
  all settings at boot, when it is turned on and after each Save; private values (names, channel names,
  servers, users, passwords, PINs, keys, texts, conversation ids, file names; `settingIsPrivate` in main.cpp,
  also by key suffix `_pass/_pin/_key/_user/_token` and `name`/`ssid`) only show as "(set)"/"(empty)".
  Monitor `s`/`p` print even with the debug log off. `tools/gen_scrub_vocab.py` reads `dbg`/`dbgln` too.
- **One TLS connection at a time (29 Nov 2026, `net/tls_gate.h`):** downloads (`net/dl`) and the
  Opencaching fetch wait (fail with "Busy right now…") while another one runs, MQTT is in a TLS handshake
  (`MqttBridge::tlsHandshake`, ≤ 20 s) or a phone app connected in the last 15 s; the update check simply
  waits for the next loop. The check function is `tlsBusyReason()` in main.cpp.
- **Unused code (wish 29 Nov 2026):** we want to clean up and turn off unused code, functions and
  libraries (e.g. LVGL widgets the UI does not use, the unused fonts `dm_mono_13`/`dm_font_16`, old
  text-grid leftovers), but keep a list of what was turned off and how to turn it on again, so it can be
  enabled when the firmware is expanded. **The list is `docs/disabled_features.md`** (add a line for
  everything turned off). Done 29 Nov 2026: 27 unused LVGL widgets, the grid layout and the basic/mono
  themes off in `include/lv_conf.h` (canvas stays: qrcode needs it), the fonts `dm_font_16`/`dm_mono_13`
  out of the build (`build_src_filter` in platformio.ini). Build 3,742,304 → 3,673,376 bytes (−68.9 KB),
  62 KB below the Launcher's `dualme` partition (3,735,552 bytes). Our own dead functions cost no flash
  (gc-sections); no text-grid leftovers were found.
- Files with invisible characters (e.g. the private use placeholders in `docs/rapport/scrub.js`): edit
  them with Edit, never rewrite them with Write (the characters are lost).
