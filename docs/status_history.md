# DualMesh status history

The dated test reports, measurements and lessons moved out of `DEVELOPMENT.md` on 14 Dec 2026, word for word.
`DEVELOPMENT.md` keeps the current rules and state (section "Current state"); this file is the history behind them.
Read it when a topic's history, a measurement or an earlier test matters. New entries go in `CHANGELOG.md`
(user-visible changes) or in `DEVELOPMENT.md` (rules); this file is not extended.

## Status (phase 1: radio on hardware)

Measured on the T-Deck Plus 14 Nov 2026:
- SPI, screen and the sync register work for both profiles. Profile switch ≈ 270 µs from STDBY_XOSC.
- The scheduler runs stably (watchdog=0). Early abort on false CAD hits is turned on;
  noise hits are about 0–4 %.
- **First packet received:** `[RX MC] TRANSPORT_FLOOD RESPONSE len=36 rssi=-103 snr=-12.8`.
  So there is MeshCore traffic within range. There is also a Heltec LoRa32 v3.1 (missing a LoRa
  antenna pigtail) that can be used as a peer.
- Gap statistics: `maxgap` = clean gaps (only CAD/idle in between, must be ≤ the allowed gap),
  `late` = number of clean gaps over the allowed gap in the window, `maxgap-rx` = gaps with RX/TX in between
  (expected to be large: an RX window after a preamble is ≈ 150 ms). The `[DIAG]` line shows the chip's
  state after CAD, the profile switch time, the BUSY wait and TCXO errors. (Before 0.1.8 the log said
  `maxhul`, `sene`, `maxhul-rx`.)
- **TCXO finding:** a CAD always ends in STDBY_RC (measured 100 %), so the TCXO turns off after every CAD
  and must start again before the next operation. With the old startup time of 5 ms that cost ~17 % of
  the time, and MeshCore had ~50 % late gaps (maxgap 53 ms). The startup time is now 1000 µs
  (`Sx1262Pins::tcxo_delay_us`, can be set with `-DDM_TCXO_DELAY_US=`); 250–5000 µs are tested without
  `XOSC_START_ERR`. The TCXO time is added to `cad_fixed_us` in the plan.
- **Self-calibration** (`SchedulerConfig::calibrate`): the first ~128 CADs and profile switches per network
  are measured; then the plan is made again with the p98 values (profile switch R, CAD overhead O beyond N
  symbols, separately with/without a preceding switch). Measured: an SX1262 CAD takes ≈ (N+0.9)·Tsym, not
  N+0.5; switch p98 ≈ 2.0 ms (average 1.35 ms incl. TCXO). With the real numbers the plan shortens
  the Meshtastic CAD to 1 symbol, *if* it may (see the next point).
- **Choice: never below 2 CAD symbols, unless the gap is otherwise > 15 % too long**
  (`min_cad_syms`, `late_tolerance`). Reason: a 1-symbol CAD on Meshtastic SF11 gave 3–8× more
  false alarms and required `det_peak` 30 instead of 25, so weak real packets are missed.
  The simulator: if a 1-symbol CAD only catches 90 %, the MT loss rises from 6 % to 16 %, while 2 symbols
  only cost MeshCore ~0.6–0.9 percentage points (only nodes with a 16-symbol preamble). T-Deck/SF8
  is ~9 % over → keeps 2/2 symbols; the SF7 preset is 39 % over → still shortens.
  Measured: MeshCore planned gap ≈ 40 ms against allowed ≈ 36.7 ms (`late` ≈ 160/10 s is therefore expected
  with this plan and explained in `[PLAN]`), Meshtastic 63 ms against 75 ms, MT noise 0–3 %.
- The screen now sends in chunks of 512 B (before 2048), which took the top off the switch time (3.7 → 2.2 ms).
- The learned CAD threshold is saved on SD (`settings.ini`, key `cad_peak_<frequency>_sf<SF>_bw<BW>`) and
  loaded at boot (the first time after 3 min, then at most every 10 min, only on change).
  Tried 15 Nov 2026 on the SD card (≈ 4 GB, before FAT32 from `mkdosfs` with too few clusters,
  formatted with permission via `F` + `FORMAT`: 2.7 s). Save: 22 ms. After a restart
  the thresholds are loaded (MT 27, MC 22), and the state is `stable` after ~20 s instead of 1–2 min.
  `R` + `YES` deletes `/dualmesh/` (185 ms); the next boot starts with default values.
  During the formatting the MeshCore CADs dropped ~20 % in the 10 s window (expected).
- `settleState()` is fixed to only describe the boot (`settled` is set at the first quiet
  noise window and not reset); before, it kept switching between stable and "adapting CAD".
- The simulator has a T-Deck timing model (`SimParams::tcxo_us`, `cad_extra_syms`, `p_detect_1sym`)
  and a section comparing calibration and the symbol floor. `sim_results.txt` was regenerated
  14 Nov 2026 (GCC 14); the output is English since 29 Nov 2026 (numbers unchanged).

## Status (phase 2: MeshCore)

- Steps 1+2 (15 Nov 2026): the MeshCore client receives and sends via the scheduler. One advert without
  position sent (1166 ms airtime). Raw MeshCore packets received (2 DMs between others in 30 min).
- Step 3 (15 Nov 2026): text UI with keyboard and trackball. Trackball left/right changes
  screen, up/down scrolls/selects, a click on a contact = DM; you just type, Enter
  sends, empty Enter undoes. Trackball settings in settings.ini (`trackball_sensitivity` 1–10,
  `trackball_invert_x/y`, `trackball_click_delay_ms`). Contacts are saved on SD (`contacts.txt`).
  ESP-IDF logs one harmless line "GPIO isr service already installed" at boot.
- **Keyboard with special characters (wish 15 Nov 2026):** if you type a key with variants,
  they are shown in a bar above the input (e.g. a → å æ á à ä …; the selected character grows enlarged);
  the trackball browses (the character changes at once),
  a tap on the screen selects, the next key/click confirms. Layouts are files in `keyboards/`
  (`<key>=<variants>`), built in with `tools/gen_keyboards.py` (checks that the LVGL fonts have the characters);
  **the active layout follows the screen language** (`lang::activeId()`: Danish = `da`, English = none) plus
  `keyboard_extra` ("Extra characters", default empty, e.g. `de,latin`); the old `keyboard_layouts` is ignored
  (wish 5 Dec 2026: English users were confused by the Danish bar). **Alt + letter** (raw mode only,
  `Keyboard::kAltFlag`) types the first symbol of the built-in `keyboards/symbols.kbd` (not in the download
  catalog) and shows the rest in the bar (`AppUi::handleAlt`, `ov_alt_`); a keyboard in character mode (no Alt)
  gets the symbols in the letter's bar instead (`KeyMap::variants(..., with_symbols)`, the user's wish); tried and
  approved on the T-Deck 5 Dec 2026 (Danish/English, Alt symbols, character mode). Typed text and typed setting
  values are drawn with `setRaw` (never translated: a lone "E" showed as "Ø" = east in Danish). Installed layouts are in
  `/sd/dualmesh/keyboards/<id>.kbd` and take precedence over built-in ones. The overlay also works in Settings
  (Name/Long Name, Short Name, test message text) and in the channel name under "+ Add"
  (`SettingsUi::textField`, `ChannelsUi::textField`); technical fields stay ASCII.
  Layouts can be downloaded in Settings > Keyboard > "Get layouts" (catalog `keyboards/index.txt`).
- Touch (GT911) found; orientation per LilyGo (swap XY, mirrored Y), can be fixed with
  `touch_swap_xy/invert_x/invert_y`. Tapping the tabs changes the screen. Not calibrated against reality.
- **Keyboard (tried 16 Nov 2026):** raw mode (5x7 matrix, LilyGo command 0x03);
  we translate keys to characters ourselves with LilyGo's tables (Sym = digits/symbols, Shift = upper case).
  All keys incl. Shift/Alt/Sym/Mic, trackball and touch turn on the keyboard backlight; off after 10 s
  (`keyboard_backlight`, `keyboard_backlight_timeout_s`). Older keyboard firmware without raw mode
  is detected (0xFF answer) and falls back to character mode; `keyboard_raw_mode=0` forces it.
  Keyboard firmware that answers raw mode with the character code in every byte (issue #1/#3) is detected
  on the first key press (6+ keys in 4+ columns) and also switched to character mode (v0.1.7).
  Lesson: read the clock FRESH after I²C input before comparing times (uint32 overflow gave "blinking").
- **Screen text:** everything uses proportional Montserrat (14 px, secondary 12 px); long texts
  are cut with "…", so keep labels short and use `%.Ns` on names. Screen texts may use æøå.
- Test message at a fixed interval, **only in a DM or private channel** (17 Nov 2026; never
  Public/primary, #hashtag channels or Meshtastic channels with the default key; `convIsPrivate`).
  Turned on/off with the gear in the conversation (the conversation in `test_conv`, on/off in `meshcore_hourly_test`);
  `T` in the monitor toggles in the last chosen conversation; an old setup without a conversation is turned off at
  boot. Saved in the conversation (requirement 16 Nov 2026: everything you
  send yourself must be in Chat, otherwise you cannot see what is answered). Text and interval
  are under Messages: text `meshcore_test_text` (empty = "Test message from DualMesh firmware, is anyone
  receiving?", at most 120 characters) and interval
  `meshcore_test_interval_min` (2–1440 in steps of 1, default 15; minimum 2). **At most 10 % airtime (requirement 15
  Nov 2026):** Save is rejected if the interval is below 10 × the message's airtime with the current
  MeshCore radio (`testAirtimeMs`: header, path, hash, MAC and AES blocks; computed 1034 ms against
  measured 1035 ms), and when sending, the period is extended to at least 10 × airtime. The scheduler's
  shared 10 % duty cycle also applies to all sending. The first after a restart is sent after
  1 min. Stops (and saves OFF) when someone else writes in the test conversation.
- **Navigation in three layers (wish 22 Nov 2026, `AppUi::tab_focus_`, `chat_parent_`, `goBack`):**
  Chat is no longer a tab, but a subpage of Contact and Channel. The tab bar has a cursor
  (the active tab inverted: black with the tab bar's color): left/right selects a tab, down/click/Enter goes
  into the list. In the list: only up above the top row (Channel: above the filter; Settings: above the first
  header) goes to the tab bar - left does not jump there by itself; in Settings left folds the
  open group (`SettingsUi::collapse`, the cursor on the header). Right/click/Enter goes in
  (Channel/Contact: the chat; Settings: as a click). Tab order Channel | Contact | Map | Settings (`kFirstTab`).
  In the chat: left or Backspace in an empty field = back to the list (Channel:
  the cursor stays on the channel); the tab the chat came from is shown as active. Left with typed text
  saves it as a **draft per conversation** (6 in RAM, `draftSave/draftLoad`; also on a conversation change
  and a tap on a tab) and loads it when the conversation is opened again. Touch: a tap on a tab = into
  its list. **Held Backspace** repeats (450 ms, then every 60 ms) with its own code
  (`Keyboard::kBackspaceRepeat`), which only deletes text (chat, text fields in Settings, channel name/
  key) and never confirms delete contact/channel or goes back; not in the subscreens.
  Seen and approved 22 Nov 2026, also folding with left and the tab order.
- **Gear menus (17-22 Nov 2026, `AppUi::openUserMenu/openChanMenu/menuRun`, drawn in
  `lvDrawMenu`):** a gear to the right of others' bubbles in a channel (the sender: Mention @, Write DM;
  a Meshtastic node also Traceroute and Ask for position/telemetry/NodeInfo - the answer is written in the DM,
  `MtNode::requestInfo`) and in front of the title (channel: Show key, Test message, Clear the chat; DM: the same
  node requests, Test message, Clear the conversation; Clear requires two clicks). Only items that can be used
  are shown. Touch: tap on the gear/title; trackball: click in Chat when you are at the newest
  messages (the first click jumps there), up/down selects, click/Enter runs, sideways/Backspace closes.
  Seen and approved on the screen 22 Nov 2026. **Tried against the Heltec (Meshtastic 2.8.2) 22 Nov
  2026:** telemetry answered (after a fix: the buffer for `encodeData` was too small), position
  correctly refused (NAK 8), NodeInfo not answered (the Heltec had just sent its own); test message in a
  DM sent, acknowledged and stopped on an answer; SOS with 1 dBm received on Meshtastic (text with BEL,
  position, stop). The Heltec's 3 telemetry answers (fixed 22 Nov 2026): next-hop answers must be acknowledged
  with an ACK with hop_limit 0, and 2.8 drops packets with hop_start 0 without `Data.bitfield`; we
  now always send bitfield. (DMtest was missing on the T-Deck and was added again with `C`.)
  **The MeshCore side (22 Nov 2026, Heltec with MeshCore companion 1.18.0):** the test message in the private
  channel MCtest received, the SOS advert with an exact position received (the SOS text on Public not seen).
  Stop on answer not tried: the Heltec's MeshCore packets reach the T-Deck with RSSI −77, SNR −15 and
  CRC errors regardless of its power (2/10/22 dBm), CR and ±10 kHz, while T-Deck→Heltec gives SNR +12 and
  Meshtastic on the same Heltec −36 dBm. `[RXERR]` in the log shows header/CRC errors with RSSI/SNR/frequency.
  **Cause found 23 Nov 2026 (the Heltec's transmitter drifts during long packets):** the SX1262's
  FreqError register (`Sx1262Hal::freqErrorHz`, `[FREQ]` for good packets, `freq_error=` in
  `[RXERR]`) shows +560-610 Hz at both 250 and 62.5 kHz, so no fixed offset. At
  62.5 kHz short DMs (22 bytes, ~0.4 s) arrive error-free (RSSI -42, SNR +12), while adverts
  (112 bytes, 1.1 s) get RSSI -77/SNR -15 and CRC errors: the frequency drifts out of the narrow filter
  during the packet. At 250 kHz there is room enough (advert RSSI -42, SNR +12). The same error with MeshCore
  1.17.1 and 1.18.0, and also with Meshtastic turned off (not the time sharing). T-Deck→Heltec works
  (also long packets). Not our error; test MeshCore against the Heltec with short messages or
  250 kHz.
  **App and MQTT test at 250 kHz (23 Nov 2026, the MeshCore app over BLE via Phone Link):**
  channel (private MCtest2) and DM from the app received by the Heltec ("Delivered"), telemetry
  request (the Heltec must have `telemetry_mode_base 2`), favorite, adverts (zero hop/flood),
  Discover (no repeaters = 0), MeshCore rx over MQTT (DM + channel). **Rx Log** in the app works
  (`McNode::logRxRaw` -> `McCompanion::onRxRaw`, PUSH 0x88: SNR x 4, RSSI, raw packet). **Noise floor
  (23 Nov 2026, `Sx1262Hal::noiseFloorDbm`):** at a CAD hit (CAD_RX, the chip listens) GetRssiInst (0x15)
  is read; if no preamble comes, the hit was noise, and the sample counts (as MeshCore:
  only below floor + 14 dB, average of 32, at least -120, reset after 64 rejected in a row). Per
  frequency; about one round per minute; `[NOISE]` every minute in the log; the app's Noise Floor shows
  MeshCore's. Measured at the desk: MeshCore -105 dBm (62.5 kHz), Meshtastic -100 dBm (250 kHz),
  radio gaps unchanged. The samples come from false alarms and may be a little high; with only
  one network (RxContinuous, no CAD) nothing is measured (0). Loss measurement 35/40 at 250 kHz
  (the plan itself says "NOT GUARANTEED": allowed gap 8.1 ms against planned 27 ms), not
  representative of EU/UK (Narrow), which the Heltec cannot send stably. A message right before
  MQTT is connected is lost (no queue) – fixed later: the bridge keeps the latest messages until it connects.
- **Log on SD (wish 15 Nov 2026, so the T-Deck can be taken along without a PC):** everything
  logged with `dm::DLOG.printf/println` (`src/storage/sd_log.*`; use it, not `Serial.print`)
  goes both to USB and to `/sd/dualmesh/logs/NNNN.log` (one file per boot, a new one at 4 MB, at most
  100 files, the oldest deleted; every line has the uptime HH:MM:SS.mmm and the first lines have
  the boot reason). Written every 30 s / at 16 KB in chunks of 512 B with 1 tick pause in between,
  so the radio gets its turn (shared SPI bus); the file is created and the first data written in `begin()`, before
  the radio starts. Measured 15 Nov 2026: the first write to a new file 30 s after boot took
  37–149 ms in one stretch and gave profile switches of 122 ms and radio gaps of 164 ms; after the fix
  at most 8.5 ms switches and a 68 ms MT gap (allowed 75) in 3½ min;
  a power failure loses at most ~30 s. Boot reason BROWNOUT is seen when the T-Deck is turned off and on with
  the switch (the voltage drops slowly; confirmed 15 Nov 2026) – not an error in itself. `L` = write now,
  `D` = send all log files over USB (markers `=== DMLOG-FILE <name> <bytes> ===` … `=== DMLOG-END <n> files ===`;
  before 0.1.8 `DMLOG-FIL`/`DMLOG-SLUT`). Fetch them with
  `python tools/fetch_logs.py [COM5] [logs/sd]` (restarts the T-Deck; fetched files are skipped).
  About 250 KB per hour. `[POWER]` in every statistic and row 1 on the screen show the battery voltage
  (GPIO4 ×2) and USB/battery; with USB measured 4.54 V (not calibrated against a voltmeter).
- **Screen off (wish 15 Nov 2026):** on battery the screen turns off (DISPOFF +
  backlight GPIO42) after `screen_timeout_s` (default 20, 0 = never) without input. A key,
  trackball, touch, a received channel message/DM or USB to a PC turns it on. USB is recognized by the USB
  controller's SOF frame counter (counts every ms when a host is connected, also without an open terminal;
  `bool(Serial)` got stuck in the boot state), a plain charger by a voltage > 4.35 V; changes are logged as
  `[POWER] power source now: …`. When USB is unplugged, the countdown starts over (dim after 15 s, off after
  20 s); "charging" requires two high measurements in a row and is not assumed for the first 60 s after a PC
  is disconnected (tried and approved 15 Nov 2026). The waking input
  is only used to turn on (nothing is selected blindly). With USB it does not turn off
  (`screen_timeout_usb=1` changes that). A screen that is off is not drawn (saves SPI time).
  `[UI] screen off/on` is in the log.
  5 s before it turns off, it is dimmed to step 2 of 16 (`StatusDisplay::setDimmed`); input brightens
  it again (dimming, turning off and waking tried and approved 15 Nov 2026).
  Brightness `screen_brightness` 1–16: the backlight's LED driver counts one step down
  per short low pulse on GPIO42 (from 1 around to 16), low > 2.5 ms = off.
- **Settings menu (the "Settings" tab, wish 15 Nov 2026):** `src/ui/settings_ui.*`.
  Shows all user settings; changes apply only after **Save** (together with
  **Cancel**). Save checks the Meshtastic region/preset and `meshcore_custom`, writes to SD and
  calls `onMenuSaved` in main.cpp: UI/keyboard/touch/name/sending/test message are applied at
  once; radio settings (marked "restart") give a restart after 2 s. New settings
  must be added to `SettingsUi::kDefs` (label ≤ 17 characters, value ≤ 21 characters) **and have an
  explanation in `kHelp` (≤ 160 characters and at most 4 lines of 40 after wrapping at spaces, shown below
  the list; preferably with a concrete example such as "Example: 869618000,62500,8,8"; wish
  15 Nov 2026)**. Stored values are English (`off/exact/approx.`, `no/yes/all/contacts`, `own channels`,
  `chip-id/passphrase/efuse`); old Danish values are converted on load (`SdStore::migrateValues`).
  **Groups (requirement 15 Nov 2026, applies to all future development), in this order:**
  Status (the status screen, earlier a tab), WiFi, Bluetooth, GPS, Profile, Messages, MeshCore,
  Meshtastic, MQTT, Map, Screen, Keyboard and trackball, System ("Power management" removed at
  the user's wish; Messages moved above MeshCore and MQTT below Meshtastic 16 Nov 2026).
  **Light blue (`color::Cyan`/`color::Select`) is used ONLY for the tab bar and the selection bar** in the whole
  UI (requirement 15 Nov 2026); never as a text or group color.
  **Card (wish 16 Nov 2026):** in the special character bar the
  selected character grows into an enlarged card (approved); the base key is not shown in
  the bar. Tried and rolled back: list selection as a box over 3 rows (hid the neighbor rows) and
  the active tab as a card that pops down ("looks silly"). The tab bar and list selection are bars. The tabs are
  Channel | Contact | Map | Settings (the Channel list is the start screen); Status opens as a subscreen from the
  top of Settings – each group with its own color (header with a colored background, settings in the color) and an
  empty line in between. A new setting goes in the group for the thing it belongs to, also power
  management that only applies to one thing (the screen's off time under Screen, the keyboard backlight's time
  under Keyboard). Touch is under Screen. Groups without settings
  show "(no settings yet)". New features can get their own group (`Group` enum +
  `kGroups`). Labels use each protocol's own terms (e.g. "Primary channel", "Preset"). Seen and approved
  15 Nov 2026. **MeshCore always comes before Meshtastic** in menus, lists and on
  the status screen (principle). Profile (shared by both networks): "Name/Long Name" (key
  `meshcore_name`: MeshCore's name and Meshtastic's long name) and "Short Name"
  (`meshtastic_short_name`, at most 4 characters, empty = automatic).
- **Slow pauses (`[SLOW]`, before 0.1.8 `[TRAEG]`):** every statistic has per 10 s window
  `window: maxgap=… at HH:MM:SS.mmm` (per network) and `window-max` for profile switches; on a clean gap
  > 1.5 × allowed or a switch > 10 ms one `[SLOW]` line is written with the times of the gap, the switch and
  the longest SD step, so the cause can be matched with other lines in the log. `maxgap` (since boot) is unchanged.
- **Nearby channels: REMOVED 17 Nov 2026 (wish).** The scanner (heard channels from
  packets, a word list with name guesses, `channel_names.txt`, monitor `K`) is gone: neither MeshCore nor
  Meshtastic has it officially; there is Public/primary and the channels you add yourself.
  `ChannelScan` (the name kept) only holds our Meshtastic channels; `k` lists them.
- **The "Channel" tab (wishes 15 Nov 2026):** row 1 = filter; when the tab is selected,
  the cursor is on the first channel (not the filter); left/right follow the navigation in three
  layers. The filter shows "Show: All (Enter for filter)"; click/Enter starts the choice ("< All >", left/right
  switches), click/Enter finishes. The list: our MeshCore channels, our Meshtastic channels
  (primary + added) and "+ Add MeshCore/Meshtastic channel". `[n]` = unread,
  yellow. Click on our channel = open in Chat; "+ Add": name, then key (MC: "#name" skips the key; an empty
  key = a new random one, shown as "Key: …" so it can be shared. MT: an empty PSK = the default AQ==;
  base64 of 1/16/32 bytes). Empty Backspace goes back/undoes. **Delete (17 Nov 2026): Backspace twice**
  on a channel (not Public/primary); Chat switches to Public/primary if the deleted one
  was open, and otherwise fixes its channel index. MeshCore channels are put with `setChannel` in the first
  free slot (MeshCore's `addChannel` has a private counter that does not know about deletions), and
  the list is compacted when the app deletes with an empty name. The messages stay on SD. MeshCore channels:
  `/sd/dualmesh/meshcore/channels.txt` (at most 40 incl. Public); Meshtastic: `/sd/dualmesh/meshtastic/channels.txt`
  (at most 8 incl. primary). Both files are secret (keys). Meshtastic messages are decoded by `MtNode`.
- **Delete contact (17 Nov 2026):** Backspace twice (within 4 s) in the Contact tab; the question
  is in the title line. MeshCore: `removeContact` + contacts.txt saved at once; Meshtastic:
  `MtNode::removeNode`. Both come back at the next advert/NodeInfo. The DM history stays.
  Deleting channels and contacts tried and approved 17 Nov 2026.
- **Conversations and message store (wish 15 Nov 2026):** Chat shows one conversation (start:
  MeshCore #Public); it is chosen in the Channel or Contact tab (click/Enter on a contact opens
  the DM), and typed text is sent there. Each conversation is saved on SD in
  `/sd/dualmesh/msgs/<id>.txt` (`mcc_<fnv32 of key>`, `mcd_<6 byte public key>`,
  `mtc_<fnv32 of name+key>`), one tab-separated line per message (unix time, kind, status, hops,
  sender, text). On a switch the latest `msgs_per_channel` / `msgs_per_dm` (default
  200, 10–1000, in the menu) are loaded; the file is trimmed on opening and when it gets too large. Sent DMs
  are saved when the status is final (delivered/error). Without SD: only the ring buffer (100). Unread are counted
  in RAM (reset at restart): `[n]` in front of contacts and channels, `*` after the tab name; unread
  wake the screen (also Meshtastic). Monitor `M` = self-test (605
  messages written, 200 shown, the file trimmed, unread reset; passed 15 Nov 2026; the burst
  write gave a radio gap of 89 ms, normal use is one write per message).
- **Clock and message times (wish 15 Nov 2026):** Chat shows the time ("HH:MM", "--:--"
  unknown) first on each line. As in Messenger a centered date line ("Today, 15 November",
  "Yesterday, …", "Saturday 8 November", the year if not this year) is above the day's first message, and row 1
  is a frozen date bar with the day of the top visible line (changes on scroll).
  `McNode::noteRemoteTime` collects sender times from adverts, DMs and channel messages and sets the clock
  when 3 different senders agree within 2 min (median; times before 2025 are ignored; once
  per boot, logged as `[CLOCK]`). Until then messages are saved with ts=0 and shown from the uptime
  when the clock is set. Time zone: `timezone` in settings.ini (POSIX, default
  `CET-1CEST,M3.5.0,M10.5.0/3`).
- **WiFi (wish 15 Nov 2026):** Settings > WiFi > "WiFi networks" opens a screen with
  status, on/off, scan, "hidden network" and the list (* = saved, > = connected; click = connect,
  the password is asked for; clicking the connected one twice = disconnect; Backspace twice = forget).
  Saved networks are in `/sd/dualmesh/wifi.txt` (SECRET), `WiFi.persistent(false)`. With WiFi on
  it connects automatically to the strongest saved network (hidden ones are tried directly), a new attempt every
  minute. Time is fetched with SNTP (`wifi_ntp`, `ntp_server`, default pool.ntp.org). The scan takes
  ≈ 6.8 s here; Arduino's timeout is 20 × ms per channel, so we use 500 ms (300 always gave -2).
  Tried 15 Nov 2026: connects to a known network, NTP ok, radio gaps unchanged.
  **Beacon time:** a beacon only has the router's uptime (TSF), not the time of day;
  time without a connection cannot be had from WiFi.
- **Clock:** `wallclock` (GPS > NTP > app > mesh; a worse source never overwrites a better one).
  GPS sets the time at the first fix and then at most every 10 min.
- **GPS (phase 7 brought forward, 15 Nov 2026):** MIA-M10Q found at 38400 baud, RX 44 / TX 43 (auto
  search of baud and pin direction). Got a fix and time indoors. Settings > GPS > "GPS status".
  `gps_enabled`, `gps_time`. **Share position** per network (`meshcore_share_position`,
  `meshtastic_share_position`: off/exact/approx. ≈ 1 km, default off) is used in MeshCore
  adverts (`McNode::setPositionFn`) and Meshtastic Position.
- **SOS (chosen 15 Nov 2026):** hold the trackball click 5 s (also with the screen off) →
  confirmation screen (Enter = send, another key/15 s = undo). An active SOS sends every
  `sos_interval_min` (default 5): MeshCore Public "SOS! Need help. <pos> at HH:MM"
  + an advert with an exact position, and on Meshtastic's primary channel a text (with BEL \a for an alert)
  + Position (port 3, hop_limit 7). Overrides "Share position" while active. A red tab bar and
  row 4 show SOS. "SOS stopped" is only sent if at least one SOS round has been sent
  (fixed 16 Nov 2026: an SOS stopped while waiting for a GPS fix sent the stop message). Stop: hold 5 s
  again + Enter (sends "SOS stopped"). `sos_active` in settings.ini, so SOS continues after a restart.
  Respects `meshcore_tx`. The screen says "Not a replacement for 112". The SOS texts are sent in English
  since 0.1.8 (they are radio messages; before: Danish). SOS with 1 dBm tried against the Heltec 22 Nov 2026.
- **Bluetooth / MeshCore app (chosen 15 Nov 2026: the MeshCore app now, Meshtastic after
  phase 3):** Arduino BLE (Bluedroid, as MeshCore), Nordic UART service, PIN (default 123456,
  encrypted in `ble.txt`), name "MeshCore-<name>" (at most 26 bytes; a longer name gave a bootloop in
  Bluedroid, fixed in v0.1.3). The protocol is our own implementation after MeshCore's
  companion_radio (MIT): device info, contacts, DMs/channels (queue of 32 in PSRAM), channels,
  adverts, time, battery, name, share position, PIN, restart. Radio/power changes from the app
  are rejected. On/off requires a restart. McNode is in PSRAM (internal RAM free 78 → 147 KB).
  BLE stores pairing keys in the internal NVS (ESP-IDF/Bluedroid) – allowed
  15 Nov 2026. Tried with the app (meshcore-flutter) 15 Nov 2026: pairing, setup and
  name work. The app also uses: radio choice (the same = OK, another = save + restart), path hash
  mode (61: saved as `meshcore_path_hash` = mode + 1 and used for all our floods via
  `McNode::sendFloodScoped`/`setPathHashSize`, 7 Dec 2026; Settings > MeshCore "Path hash size", 0 = auto =
  the preset's `path_hash_size`, else 1) and flood scope (54/63/64) (accepted, not used yet), export/import of
  the identity key (23/24; import saved encrypted + restart), custom vars (40/41: "gps:0/1"
  = the T-Deck's GPS), auto add (58/59), repeater frequencies (60: none). The version string must
  be a plain "v1.18.0" (the app turns features off with another format). App over WiFi is not supported.
  Own telemetry (39, len 4): battery, chip temperature and GPS position (Cayenne LPP, channel 1);
  other nodes' telemetry is answered per the settings below. The app's WiFi screen uses the CLI
  (`bleCli` in main.cpp, texts as MeshCore's companion with WiFi): get/set wifi.ssid, wifi.pwd,
  wifi.enabled, get wifi.status/wifi.ip, set wifi.clear (forgets all saved networks), get name, board.
  **The app may read the WiFi password** (decided 16 Nov 2026: the T-Deck must actively be paired
  with a PIN first). "set wifi.pwd" connects and remembers the network at once (no restart).
  Passwords are never logged ("set wifi.pwd (hidden)", "the app read the WiFi password"). CLI (66): "reboot",
  "ver", "clock"; the rest answers "Unknown command" as MeshCore, and the text is logged ("[BLE] CLI from the app: …").
- **SD encryption (wish 15 Nov 2026, `storage/sd_crypt.*`, `ui/crypto_ui.*`):**
  wifi.txt, meshcore/identity.txt, meshcore/channels.txt and meshtastic/channels.txt are encrypted
  with AES-256-GCM ("DMC1" header). The key source is chosen in Settings > System >
  SD encryption (`sd_crypto`): off / chip-id (default; eFuse OPTIONAL_UNIQUE_ID + MAC) /
  passphrase (typed at boot; PBKDF2 with salt in crypto.txt; MeshCore, channels and WiFi
  start only after unlocking, `startNets()`) / efuse (HMAC_UP key; an existing one is offered
  first, otherwise a new one can be burned – IRREVERSIBLE, requires typing USE EFUSE – no special characters).
  A change re-encrypts all files. Old text files are encrypted at boot and checked by reading them back.
  A file that cannot be decrypted is never overwritten (MeshCore then runs with a temporary identity).
  Tried with chip-id 15 Nov 2026 (identity and WiFi password read from encrypted files).
  **efuse mode tried and works** (16 Nov 2026; the log shows the key burned in
  block 0 and the files encrypted). Passphrase mode tried and approved 5 Dec 2026.
- **Security review (wish 16 Nov 2026), fixed the same day:** the Bluetooth PIN
  is now encrypted in `/sd/dualmesh/ble.txt` (`blePin`/`bleSavePin`, a secret setting like
  `mqtt_pass`; an old `ble_pin` in settings.ini is moved at boot and settings.bak is overwritten);
  the PIN is no longer logged (boot, Settings, monitor `=`); `logs/` and `*.log` in .gitignore;
  `sdcrypt::shred` overwrites the old version of a secret file with zeros before deletion;
  passphrase mode and profile export use PBKDF2-HMAC-SHA256 30,000 rounds (`kdf=2` in
  crypto.txt, export "DMX2"; old "DMX1"/kdf 1 are still read, passphrase mode is upgraded at
  unlocking). Our own PBKDF2 with precomputed HMAC states (1.86 s; mbedtls used 9.9 s
  for 100,000), checked against mbedtls in the `P` self-test. The USB monitor can only do `s`/`p`/`h`
  until the passphrase is typed (passphrase mode). Passphrase mode tried 5 Dec 2026; moving the PIN from an
  old settings.ini on hardware is not tried.
- **RAM:** WiFi uses about 100 KB of internal RAM (DMA buffers; the rest is already in PSRAM via
  `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP`). With WiFi connected about 84 KB of internal RAM is free.
  The ESP32-S3 has no swap/page file on SD: code runs from flash (XIP via cache), large data
  is put in PSRAM or on SD as needed.
- **WiFi auto connect:** at boot/WiFi on/lost connection at most 6 attempts with 10 s in between.
  **17 Nov 2026 (requirement):** the last connected network is tried first (it is at the top of
  wifi.txt), then a scan + the strongest saved network. A network is saved only when the connection has
  succeeded (a wrong password is never saved, an old correct password is kept). The failure reason from
  ESP-IDF (`wifi_err_reason_t`) is shown on the WiFi screen and in the log (wrong password, network
  not found, no IP/DHCP, router full, 802.1X ...). A wrong password and switching between
  two saved networks tried and approved 5 Dec 2026.
- **SOS + GPS:** if the GPS is off, it is turned on for SOS (and off again on stop); the first
  broadcast waits for a current fix (at most 3 min, then it is sent without a current position).
- **Profile export/import (wish 15 Nov 2026, `storage/profile_io.*`, `ui/profile_ui.*`):**
  Settings > Profile > "Export profile" / "Import profile". One file with the MeshCore identity, name,
  short name, MeshCore channels and contacts, Meshtastic channels and WiFi networks, encrypted with a
  password (at least 6 characters; AES-256-GCM, "DMX2"), in `/dualmesh/eksport/<name>-<date>.dmp`
  (the file format keeps its Danish keys `navn=`, `kortnavn=`, `=== FIL`, so old exports can be imported).
  Import finds *.dmp there and in the card's root, shows the contents, replaces the files (with the current
  SD encryption) and restarts at once. Monitor `P` = self-test (export, read, wrong password rejected;
  passed 15 Nov 2026). Import tried on hardware 16 Nov 2026. "Reset DualMesh" keeps
  the export folder. **After an export the old device gets a NEW profile** (requirement): the screen
  warns first; the file is checked (read back with the password), then the identity and names are deleted
  (`profile_io::retireIdentity`), and the T-Deck restarts after 8 s with a new key pair and
  default name. Channels, contacts and WiFi stay. (The self-test `P` deletes nothing.)
- **Adverts (wish 15 Nov 2026), group MeshCore:** "Local advert, min" (zero hop =
  only direct neighbors; 0 = off, default off) and "Flood advert, h" (the whole network; 0 = off, otherwise
  at least 3 h as MeshCore's repeaters; default 12) plus "Send local advert"/"Send flood advert"
  (one click). The first local one 1 min after boot, the first flood after 10 min. Position per "Share
  position"/SOS. Meshtastic's counterpart: NodeInfo every 3 h.
- **Chat limits and clearing (Messages):** "Days per channel"/"Days per DM" (0 = all) – Chat shows
  that count (Count per channel/DM) or the time, whichever hits first; the files are only trimmed by count.
  "Clear open chat" and "Clear all channels" (two clicks) delete files, RAM and unread (`MsgStore::clear`,
  `clearPrefix`).
- **Contact colors (wish 15 Nov 2026, `ui/contact_colors.*`, `ui/colors_ui.*`):** each
  contact has a color (13 light colors, not green/cyan like our own messages), derived from the 6
  first bytes of the public key – a new identity = a new color. Chat: channel messages are colored via
  the sender's name (the newest contact with the name), '!' in front = several contacts with the same name;
  DMs via the conversation's key. The Contact tab shows the names in the color. Settings > Messages >
  "Contact colors": choose a color with left/right, Backspace = automatic;
  `/sd/dualmesh/meshcore/colors.txt`.
- **Networks on/off (wish 15 Nov 2026):** "MeshCore" and "Meshtastic" at the top of each group
  (`meshcore_enabled`, `meshtastic_enabled`, restart; at least one must be on). A network that is off
  gets no profile in the scheduler (the MeshCore node is not started), and its settings (+
  "MeshCore app" under Bluetooth) are shown dimmed (`color::Dim`) and are locked
  (`SettingsUi::lockedBy`, follows the edited value). With one network the radio listens constantly
  (RxContinuous, no CAD) and is `Stable` at once (fixed in `settleState`, simulator
  unchanged). Tried 15 Nov 2026 with only MeshCore (a temporary test build).
  The Channel tab does not show a turned-off network's channels or "+ Add"; with one network
  there is no filter. Chat opens Meshtastic's primary channel when MeshCore is off.
- **Telemetry for other nodes (wish 16 Nov 2026, as the MeshCore app):** the MeshCore group
  has "Telemetry reply" (no/all/contacts), "Position in telem." and "Env. in telem." (no/yes/
  contacts), all default "no" (the privacy requirement). Modes as MeshCore (0 no, 1 flag, 2 all)
  and synced with the app (the SELF_INFO byte and SET_OTHER_PARAMS). Permission per contact in
  the contact's flags (bit 1 T, 2 P, 3 M; bit 0 favorite) via "Telem. contacts" (`ui/perms_ui.*`) or
  the app. `McNode::onContactRequest` only answers REQ_TYPE_GET_TELEMETRY_DATA (3) via `mcTelemetry`:
  battery + chip temperature, position only with permission and a fix, precision as "Share position".
- **Clear log (Settings > System):** an action that requires two clicks within 4 s; deletes all
  log files and starts over with 0000.log (`SdLog::clearAll`).
- Node name: `N` + name + Enter in the monitor saves `meshcore_name` and sends an advert.

- **MQTT bridge (phase 6, wish 16 Nov 2026, brought forward):** `net/mqtt_bridge.*` uses
  ESP-IDF's esp-mqtt (its own task; incoming tx is queued for loop). The group "MQTT" is after
  Meshtastic in Settings: Use MQTT bridge, Broker (`mqtt://host:1883`, `mqtts://` with
  `/dualmesh/mqtt_ca.pem` or IDF's root CAs), Username, Password (saved ENCRYPTED in
  `/sd/dualmesh/mqtt.txt` via `SettingsUi::setSecretFn`, never in settings.ini/the log; "-" deletes),
  Topic root (empty = `dualmesh/<3 bytes of MAC>`), Allow send from MQTT (default off, at most one per 10 s +
  the scheduler's 10 %), Status interval, Position in status (off/exact/approx.). Topics as in
  the spec: `<root>/rx/<net>/chan|dm/<url-encoded>`, `<root>/tx/...` (text or `{"text":...}`;
  MC DM: name or hex prefix of the key; MT DM: `!nodeid` or name), `<root>/result` (English error texts),
  `<root>/status` (retained, LWT `{"online":false}`). All new incoming messages come via
  `MsgStore::setPushHook` (JSON with `rssi`/`snr`); messages before the bridge is connected are kept and sent
  when it connects. mqtt.txt is part of the SD encryption and the profile export.
  **Tried 16 Nov 2026** against a local broker on the PC (amqtt in `C:\Codex\tools\mqtt`:
  `broker.py` on 0.0.0.0:1883 without login, `watch.py` logs `dualmesh/#` to `watch.log`,
  `pub.py <topic> <text>`): connection, status every
  minute, LWT/offline at restart, rejection (tx off, unknown channel/contact/network,
  too fast) and sending on MeshCore Public and Meshtastic LongFast (both sent over the radio).
  MQTT uses about 13 KB of internal RAM (59 KB free with BLE). **rx tried 17 Nov 2026** with the Heltec
  (Meshtastic 2.8.2): channel text -> `rx/meshtastic/chan/LongFast`, PKI DM ->
  `rx/meshtastic/dm/!<nodeid>` with `"from":"!<nodeid>"` (the same id that tx uses,
  `!` is not url-encoded), and an answer via `tx/meshtastic/dm/!<nodeid>` was DELIVERED.
  **New PC (22 Nov 2026):** the test works again (status/LWT, rx with `rssi`/`snr`, tx DM delivered).
  Lesson: Windows Firewall must allow incoming TCP 1883 (Python), and the WiFi network must not have
  client isolation (guest network/hotspot: the PC does not see the T-Deck, ARP "Unreachable"). Set
  the T-Deck's broker with monitor `=` + `mqtt_broker=mqtt://<PC-IP>:1883` (reconnects at once).
  **TLS tried 22 Nov 2026** (`mqtts://<PC-IP>:8883`, own CA in `/dualmesh/mqtt_ca.pem`, put on
  with the USB drive; DM via TLS DELIVERED). Three lessons: (1) mbedtls in IDF 4.4 does not match an IP SAN, so
  the certificate must also have the IP as `DNS:`; (2) use EC keys (P-256), RSA-2048 did not get RAM;
  (3) Arduino's mbedtls only allocates in internal RAM, so `MqttBridge::start` redirects with
  `mbedtls_platform_set_calloc_free` (blocks ≥ 2 KB in PSRAM; before `ssl_setup -0x7F00`). Internal RAM
  40 KB free during TLS. Test broker: `C:\Codex\tools\mqtt\broker_tls.py` + certificates in `tls\`.
- **The SD card as a USB drive (22 Nov 2026, `storage/usb_disk.*`):** Settings > System > "SD as
  USB drive" (two clicks) or monitor `U` + `STORAGE`: an RTC_NOINIT flag + restart; `setup()` then runs
  only the screen and SD (no FatFs mount) and shows the card via TinyUSB MSC (`USB.begin()`
  switches the PHY from Serial-JTAG to OTG at runtime; no change in platformio.ini). Eject/
  trackball click ends with an RTC watchdog reset (`rwdt_ll_*`, `RESET_RTC`): an ordinary
  `esp_restart` keeps the PHY choice in the RTC domain, and the T-Deck came back WITHOUT USB (then it needs
  the reset button). Tried: drive D:, files copied, COM3 back 2 s after Eject. "Eject" right
  after copying can fail (Windows is still writing): try again.

## Status (phase 4: LVGL, started 16 Nov 2026)

- LVGL 8.4.0 (`lib_deps`, configuration in `include/lv_conf.h`): objects and the draw buffer
  (320 x 40) in PSRAM; `StatusDisplay::pushRect` sends in chunks of 512 B via an internal buffer.
  Started only when it is used (`lvport::begin`): 4 ms, internal RAM 55 KB free with BLE+MQTT.
- Fonts: Montserrat Medium 14/16 and SemiBold 20 (easy to read), the same character set as the 8x16 font
  + typographic characters. LVGL's own Montserrat 14 is the fallback for `LV_SYMBOL_*`.
  Node.js/lv_font_conv is not installed, hence our own generator.
- **Everything is drawn with LVGL** (requirement 16 Nov 2026). AppUi keeps all the logic (input, tabs,
  typing, scroll, screen off, SOS); `app_ui_lv.cpp` draws. The old 8x16 text display, the row cache,
  the card and the text grid are removed; `StatusDisplay` is only init, `pushRect`, on/off and backlight.
- **Settings:** `SettingsUi::view` is the data model; 7 rows of 18 px in 14 px font (16 px was too large:
  the explanation and buttons fell off the screen), empty rows 6 px, group header as a colored bar, label
  left/value right, explanation and help line in 12 px (dm_font_12), the buttons Save/Cancel with round corners;
  `tapRow`/`tapButton`. Seen and approved 16 Nov 2026. Font size (chosen): 14 px everywhere
  (tab bar 22 px), secondary text (time, date lines, type/hop/age, details) 12 px; Contact
  and Channel show 8 rows. **Lesson:** LVGL's theme gives flex containers a gap between
  children (`pad_row`/`pad_column`); `noStyle` resets it (`pad_gap`), otherwise lists get too
  tall, and the bottom (help, Save/Cancel) is pushed off the screen.
- **Channel:** `ChannelsUi::view` is the data model; the filter is in the title line, 7 rows, a detail line
  above the input; `tapFilter`/`tapRow`. **Contact:** 7 fixed rows filled with the visible contacts, the selected
  row = light blue bar, tap = select, tap again = DM. **Chat:** tab bar, title, messages with
  time/sender in the contact color/text and wrapping, date lines, input, the special character bar with the
  enlarged selected character. The list is only rebuilt on change (a signature over the conversation, messages,
  date and contact colors). Measured 16 Nov 2026: radio gaps unchanged (MT 62-65 ms, MC 39-47 ms,
  switch at most 4.9 ms). Chat seen and approved 16 Nov 2026 (colon after the sender, own name hidden).
  **DMs (wish):** the contact's name is only in the title line; the messages are bubbles (round corners,
  slightly lighter background 0x2124, border in the contact color / green for mine), theirs on the left, mine on the
  right, time and status small below the text. **Channels have bubbles too (wish 17 Nov 2026):** others' with the
  sender's name (contact color, 12 px) at the top of the bubble, mine on the right without a name; @ mentions are
  colored (green = us, light blue = others); a tap on another's bubble = an @ mention. DM bubbles, channel bubbles
  (with @ mentions) and touch scroll seen and approved 17 Nov 2026. LVGL breaks only at spaces/punctuation
  (`LV_TXT_BREAK_CHARS` in lv_conf.h), so names are not split.
- **Subscreens in LVGL (22 Nov 2026, the shared model chosen by the user):** `PanelView`/`PanelRow`
  in `ui/panel.h` (status 1-3, rows Header/Item/Info/Blank with label and value, note, help or
  yellow input; `add`/`info`, `clear()` instead of a copy on the stack). A panel's `view()` is drawn by
  `AppUi::lvDrawPanel` in Settings style (title bar with time, 7 rows of 18 px, selection bar light
  blue/yellow at the second click, QR to the right with `qrText`), taps via `tapRow`.
  All subscreens use it; Status scrolls (`StatusViewFn`/`statusView` in main.cpp).
  **Requirement 22 Nov 2026: no menus or subscreens may be a text grid; everything runs LVGL.**
  The bug report's QR page: a large code on the left, `side`/`note`/`hint` on the right (no LVGL color codes:
  they broke the wrapping). The SOS confirmation is a PanelView (`sosConfirmView`); a tap never confirms SOS.
  While the tab bar has the cursor, the lists show no selection. Seen and approved 22 Nov 2026.

## Status (phase 3: Meshtastic, started 17 Nov 2026)

Plan ("make the Meshtastic part that is missing"; a Heltec as the peer): step 1 receive/decode + node database,
step 2 send (channel text, NodeInfo, Position per the privacy rules), step 3 own X25519 key, node number from the
key and PKI DMs with ACK, step 4 relaying (CLIENT, can be turned on; default CLIENT_MUTE) and telemetry.
- **Step 1 (17 Nov 2026):** `MtNode` decrypts all packets on our channels and decodes Data
  (portnum 1, payload 2, want_response 3, dest 4, request_id 6, emoji 8; unknown fields are
  skipped) and the ports text (1), Position (3: lat 1, lon 2, alt 3, time 4), NodeInfo/User
  (4: id 1, long 2, short 3, hw 5, role 7, public_key 8), Routing (5: error_reason 3) and
  Telemetry (67: DeviceMetrics 2 -> battery 1, voltage 2). Node database (200, PSRAM, SD every minute on
  change), names in Chat instead of !nodeid, reactions ("reacted with 👍", stored in the UI language),
  DMs with the channel key (mtd_<nodenum>), PKI packets (hash 0). The Contact tab shows Meshtastic nodes after
  MeshCore (MC/MT in front of the info). `[MT] us: … total …` every minute in the log. Self-test `X`
  (constructed packets) passed on hardware.
- **Step 2 (17 Nov 2026):** `MtNode::sendText/sendNodeInfo/sendPosition` via `mt_tx::buildData`
  (to, want_ack, want_response 3, request_id 6). Chat and MQTT send on Meshtastic channels;
  the message becomes "delivered" when we hear another node relay it (own id ->
  `setStatus`). NodeInfo (User: id, long = the profile name, short = Short Name or the last 4 hex,
  hw_model 50 T-Deck, role 1 CLIENT_MUTE) 1 min after start, every `meshtastic_nodeinfo_h`
  hours (3) and as an answer to requests to us. Position only per "Share position" (exact =
  precision_bits 32, approx. = 15 with the middle of the cell), every `meshtastic_position_min` (30);
  position requests are not answered when it is not shared (logged). "May transmit"
  (`meshtastic_tx`, default on).
- **Step 3 (17 Nov 2026, clean room from `docs/meshtastic_protokol.md`):** `net/mt_pki.*`:
  own X25519 key in `/sd/dualmesh/meshtastic/identity.txt` (secret, encrypted, in
  the profile export); **node number = CRC-32 of the public key** (changed from the MAC at the
  first boot). PKI DMs: shared key SHA-256(X25519), AES-256-CCM (own RFC 3610, tag 8,
  extraNonce), channel hash 0; want_ack, ACK/NAK via Routing (35 = unknown key → we send
  NodeInfo), 3 attempts of 20 s, "delivered"/"ERROR" in Chat. Unknown key: Chat says "Key unknown -
  asked for NodeInfo". XEdDSA signature (Data field 10) on our text/NodeInfo/Position;
  received signatures are checked, and a new node's key is only accepted if CRC-32 = the sender.
  Chat (Contact → MT node) and MQTT (`<root>/tx/mt/dm/<!nodeid|name>`) send DMs.
  Self-test `X` (incl. CCM, tampering, XEdDSA) passed on hardware.
- **Step 4 (17 Nov 2026):** relaying (`meshtastic_relay`: off = CLIENT_MUTE (default) /
  own channels / all = CLIENT) per section 9 of the protocol document: a wait of 2 x CWmax slots +
  a random window by SNR (slot from SF/BW, LongFast ≈ 28 ms, 0.45-7.6 s), cancelled when
  another node sends the packet, upgraded on more hops, cancelled on an answer to a DM between others; at most 6
  queued; the scheduler's 10 % applies. ACKs use used hops + 2 and are sent again when the sender
  repeats (ACK lost). Own telemetry (`meshtastic_telemetry_min`, default 0 = off): battery
  (101 = USB), voltage, uptime, no position; answers to requests only when turned on.
  `[MT] … relayed/cancelled` in the per-minute line. Self-test `X` covers the queue, header and cancellation (passed).
  **Not seen:** relaying with real nodes (requires 3 nodes).
- **Tried against a real node (17 Nov 2026):** Heltec Wireless Tracker V1.1 with Meshtastic
  2.8.2. Works: NodeInfo both ways (the Heltec shows our name, T_DECK, CLIENT_MUTE and our PKI key),
  channel text both ways (ours becomes "delivered" when the Heltec relays it), PKI DM both ways with ACK
  ("DELIVERED"), XEdDSA signatures both ways (the Heltec with policy BALANCED, signed packets accepted;
  Meshtastic's default COMPATIBLE does not sign), telemetry request (PKI) answered. Found and fixed:
  the RX timeout after CAD lacked the header's 8 symbols (short packets were lost with time sharing).
- **MeshCore tried against a real node (17 Nov 2026):** Heltec Wireless Tracker with MeshCore
  companion v1.18.0 (USB, `meshcore-cli` in `C:\Codex\tools\mtvenv`), EU/UK Narrow. Works:
  adverts both ways (contacts created), DM both ways with acknowledgment (delivered / "Msg acked"),
  #Public both ways. The Heltec at 22 dBm a few cm away gave RSSI -11 dBm and CRC errors (overload); at
  2 dBm error-free. Fixed: an MQTT DM to a contact by name did not find the last 8 contacts
  (`getNumContacts()` vs. `getContactByIdx()`, MeshCore's 8 anonymous slots).
- **Transmit power per network (wish 17 Nov 2026):** `meshcore_tx_power` and
  `meshtastic_tx_power` (1-22 dBm, default 22, never over the region's limit; restart) in each
  group. `LoRaProfile::tx_power_dbm`; the HAL sets the power on a profile switch, only when it changes.
- **Data channel (wish 17 Nov 2026):** `meshtastic_data_channel` (name, empty = primary):
  the regular broadcasts of position and telemetry go on that channel; if it does not exist, nothing is sent.
  NodeInfo and SOS always use the primary one; answers to requests go on the channel the request
  came from. Position is checked every minute while it cannot be sent (sharing off/no fix), so a new
  "Share position" works at once. Tried against the Heltec 17 Nov 2026: position and telemetry on DMtest.
- **Test round 17 Nov 2026 on private channels (DMtest, both networks) against the Heltec:** MC channel both
  ways, MQTT rx, position in the advert, telemetry (refused by default / allowed with battery, temp,
  GPS), direct routing; MT channel both ways, position/telemetry on request, traceroute
  Heltec->T-Deck. Monitor `C` = add a channel (`mc,name,key` / `mt,name,psk`).
- **The Meshtastic app over BLE (17 Nov 2026, `net/mt_ble.*`, `net/mt_phone.*`):** connects and
  shows the node, firmware, radio and node list (tried). The key was want_config in two
  rounds (69420 = only configuration, 69421 = only nodes) + QueueStatus after each packet from the app.
  Own telemetry is answered locally. Nodes without NodeInfo get the name "Meshtastic xxxx". Tried:
  channel text from the app sent and heard by the Heltec, Request User Info sent, traceroute from the app
  ("Direct", 1.9 s). **Not tried:** DM from the app, admin changes.
- **GPL review (17 Nov 2026, requirement):** `docs/gpl_revision.md`, script
  `tools/gpl_compare.py` (token/structure/comment comparison against the firmware + protobufs).
  Nothing copied; only idioms, protocol constants and the mathematically bound X25519→Ed25519
  conversion. Repeated 22 Nov and 29 Nov 2026 (after the English translation: one 6-word comment
  coincidence reworded, then 0). Repeat after larger changes to the Meshtastic code and before a release.

## Field log (16 Nov 2026, before the first trip with the LVGL firmware)

Every minute in the SD log (`logFieldMinute` in main.cpp): `[GPS]` fix/satellites/HDOP/position
(5 decimals)/altitude/speed - only locally, so received packets (`[RX MC]`/`[RX MT]` with RSSI/SNR) can
be compared with the place; `[MEM]` internal RAM (free, largest block, lowest) and PSRAM; `[UI]` screen
on/off, active tab/subscreen, longest `AppUi::draw` and `lv_timer_handler` since last time.
Also: `[STAT]`/`[POWER]`/`[DIAG]` every 10 s, `[SLOW]`, `[CHANNEL]`, `[MC]` (adverts,
DMs, channel messages with text), `[MT]`, `[CLOCK]`, `[UI] screen off/on`. Fetch with
`python tools/fetch_logs.py COM5 logs/sd` (pyserial: use PlatformIO's python).
Log tags renamed to English in 0.1.8: KORT→MAP, SPOR→TRACK, UR→CLOCK, KANAL→CHANNEL, BESKED→MSG,
STOEJ→NOISE, TRAEG→SLOW, STROEM→POWER, FEJL→ERROR, RXFEJL→RXERR, FREKV→FREQ, HENT→DL, KRYPTO→CRYPTO,
PROFIL→PROFILE, LISTE→LIST (old logs have the Danish tags).

**Result of the trip 16 Nov 2026 (0006.log, 2 h 47 min on battery, driving up to 93 km/h):**
- Reception works: 104 MeshCore packets (48 TXT_MSG, 35 RESPONSE, 8 REQ, 6 GRP_TXT, 3 PATH, 2 ADVERT, 1 ACK),
  RSSI -88 to -112 (average -107), 2 repeater adverts decoded, and **others hear us**: another user answered
  the test message on #Public. Meshtastic: only 1 packet.
- MeshCore: 657 preambles, 104 ok, 27 CRC errors, 526 timeouts (~80 %). **Fixed 17 Nov 2026:** the RX
  timeout after a CAD hit lacked the LoRa header's 8 symbols (the SX1262 only stops the timer at the header,
  `StopTimerOnPre = 0`), so a CAD hit early in the preamble timed out right before the header.
- Battery 3.99 → 3.90 V in 2 h 40 min (screen mostly off). Internal RAM stable 177 KB (without
  WiFi/BLE), PSRAM stable: no leak. Drawing typically 55-65 ms, up to ~100 ms at wake-up.
- **Finding: the SD card holds the shared SPI bus.** Saving CAD thresholds took 776 ms (normally 22-37)
  → a radio gap of 477 ms; SD log writes up to 166 ms. sdspi waits for the card's "busy" with the bus locked.
  **Solved 16 Nov 2026:** `storage/sd_fastwrite.*` takes over the FatFs drive after mounting
  (`ff_diskio_register`): writing with our own commands (CMD24 + data with CRC7/CRC16) on an extra SPI device
  (manual CS 39), the bus is released at once, and the card's busy is awaited with short queries + 1 ms
  pause; reading via `sdmmc_read_sectors` after a ready check. `[SD] wrote N sectors, longest busy X ms`
  every minute in the log. Not yet seen with a slow card moment.
- **Trip logs 22-28 Nov 2026 (analyzed 29 Nov):** Meshtastic only from the user's own Heltec and echoes of
  our own NodeInfo; 0 Meshtastic preambles on the trip against 360 MeshCore packets. Possible cause: the
  1-symbol Meshtastic CAD while time-sharing with MeshCore EU/UK Narrow. Suggested test: MeshCore off on the
  next trip. The GPS sleeps in power save by design (start a track to keep it awake).
