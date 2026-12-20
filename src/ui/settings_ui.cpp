// SPDX-License-Identifier: MIT
#include "ui/settings_ui.h"

#include <Arduino.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>

#include "esp_heap_caps.h"
#include "presets_meshcore.h"
#include "presets_meshtastic.h"
#include "storage/sd_log.h"
#include "storage/sd_store.h"
#include "i18n.h"
#include "ui/lang.h"
#include "ui/status_display.h"

namespace dm {

// Secret settings: saved encrypted via on_secret_ (never in settings.ini/the log).
static bool isSecretKey(const char* k) {
  return !std::strcmp(k, "mqtt_pass") || !std::strcmp(k, "ble_pin") || !std::strcmp(k, "family_pin") ||
         !std::strcmp(k, "family_unlock");
}

namespace {
enum : uint8_t { kOptMtRegion, kOptMtPreset, kOptMcPreset, kOptPosShare, kOptTelemReq, kOptTelemData, kOptMtRelay, kOptBleApp, kOptLang, kOptFamily };
// Telemetry (as the MeshCore app): answer to no/all/contacts with permission; position and
// environment in the answer: no/yes/contacts with permission.
const char* const kTelemReq[] = {"no", "all", "contacts"};
const char* const kTelemData[] = {"no", "yes", "contacts"};
// Sharing of own position: off (default), exact or approx. (about 1 km).
const char* const kPosShare[] = {"off", "exact", "approx."};
const char* const kMtRelay[] = {"off", "own channels", "all"};
const char* const kBleApp[] = {"MeshCore", "Meshtastic"};
const char* const kFamilyMode[] = {"off", "follow me", "child", "parent"};

// Copies at most `cols` characters (UTF-8 characters, not bytes) and pads with spaces.
void padCols(char* out, size_t cap, const char* s, int cols) {
  size_t o = 0;
  int n = 0;
  for (const char* p = s; *p && o + 4 < cap;) {
    const unsigned char c = (unsigned char)*p;
    const int len = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : 4;
    if (n == cols) break;
    for (int k = 0; k < len && p[k]; ++k) out[o++] = p[k];
    p += len;
    ++n;
  }
  while (n < cols && o + 1 < cap) {
    out[o++] = ' ';
    ++n;
  }
  out[o] = 0;
}
}  // namespace

// Explanation per setting (shown under the list; at most 160 characters = 4 lines,
// preferably with a concrete example of a value).
struct HelpText {
  const char* key;
  const char* text;
};
const HelpText kHelp[] = {
    {">sos", "Starts or stops SOS, as holding the trackball click for 5 s: asks first, only Enter confirms. Not a replacement for 112."},
    {">status", "Shows radio, networks, time, WiFi, GPS, battery and received packets. Click to open; click again to go back."},
    {"meshcore_name", "Your name on the network: MeshCore's name and Meshtastic's long name. Example: DualMesh_Anna. Empty = DualMesh-XXXX."},
    {"meshtastic_short_name", "Meshtastic's short name, at most 4 chars, shown in lists and on maps. Example: GEEK. Empty = automatic."},
    {">profile_export", "Saves identity, names, channels, contacts and WiFi in one password-protected file. Afterwards this T-Deck gets a new profile."},
    {">profile_import", "Loads an exported profile (.dmp) from /dualmesh/eksport/ or the SD card root and replaces the current one."},
    {"meshcore_enabled", "Listen and send on MeshCore. Off: the radio only uses Meshtastic, and MeshCore's settings are locked. Needs restart."},
    {"meshcore_preset", "MeshCore's radio (frequency, bandwidth, SF), as in the MeshCore app. Scroll to choose. Denmark: EU/UK (Narrow)."},
    {"meshcore_custom", "Own radio values instead of a preset: frequency Hz, bandwidth Hz, SF, CR separated by commas. Example: 869618000,62500,8,8. Empty = preset."},
    {"meshcore_tx", "May the T-Deck send on MeshCore? Off = listen only, e.g. if the antenna is removed. SOS respects this too."},
    {"meshcore_share_position", "Your position in adverts: off, exact or approx. (rounded to about 1 km). Scroll to choose. SOS always sends the exact position."},
    {"meshcore_advert_local_min", "Advert to direct neighbours (zero hop, not forwarded) every N minutes. Example: 30. 0 = off."},
    {"meshcore_advert_flood_h", "Advert to the whole network via repeaters every N hours. Example: 12. 0 = off, otherwise at least 3 to spare the network."},
    {"meshcore_telemetry", "May others fetch your telemetry (battery, temperature)? no, all, or only contacts with permission (Telem. contacts). Scroll to choose."},
    {"meshcore_telemetry_pos", "Your GPS position in telemetry: no, yes or only contacts with permission. Precision as Share position (approx. = about 1 km)."},
    {"meshcore_telemetry_env", "Environment data in telemetry: no, yes or only contacts with permission. The T-Deck has no environment sensors yet."},
    {">telem_contacts", "Allow individual contacts telemetry (T), position (P) and environment (M). Used with the choice \"contacts\" above."},
    {">advert_local", "Send an advert to direct neighbours now so they can see you as a contact. Does not load the network."},
    {">advert_flood", "Send an advert to the whole network now. All repeaters forward it, so use it rarely."},
    {"meshcore_path_hash", "Bytes per repeater in the path of what we flood: 1-3. auto = the preset's value, otherwise 1. Larger = fewer clashes in big meshes. Example: 2."},
    {"meshcore_tx_power", "Transmit power on MeshCore in dBm, 1-22 (never above the region's limit). Example: 22. Lower = shorter range but less power."},
    {"meshcore_test_text", "The test message is turned on with the gear in a DM or private channel. At most 120 chars. Empty = default text."},
    {"meshcore_test_interval_min", "Minutes between test messages, 2-1440. Example: 15. Never below 10 x the airtime (at most 10 % airtime)."},
    {"meshtastic_enabled", "Listen and send on Meshtastic. Off: the radio only uses MeshCore, and Meshtastic's settings are locked. Needs restart."},
    {"meshtastic_region", "Your country's band plan (frequencies and max power). Scroll to choose. Denmark: EU_868."},
    {"meshtastic_preset", "Modem preset, must match the network around you. Scroll to choose. Most used: LONG_FAST."},
    {"meshtastic_channel", "Name of the primary channel, at most 11 chars. Example: LongFast. Empty = the preset name."},
    {"meshtastic_slot", "Frequency slot in the band. 0 = computed from the channel name, as Meshtastic does. Only change it if the network uses a fixed slot."},
    {"meshtastic_share_position", "Your position for Meshtastic: off, exact or approx. (about 1 km). Scroll to choose."},
    {"meshtastic_tx", "Send on Meshtastic: text, NodeInfo and (if shared) position. Off: listen only."},
    {"meshtastic_tx_power", "Transmit power on Meshtastic in dBm, 1-22 (never above the region's limit). Example: 22. Lower = shorter range but less power."},
    {"meshtastic_position_min", "How often your position is sent when Share position is on. Example: 30. 0 = never."},
    {"meshtastic_nodeinfo_h", "How often your name (NodeInfo) is sent so others can see you. Example: 3. 0 = only at start and when someone asks."},
    {"meshtastic_relay", "Forward other nodes' packets (role CLIENT). own channels: only those you can read. all: also foreign channels. Off = CLIENT_MUTE."},
    {"meshtastic_telemetry_min", "Send battery, voltage and uptime (no position) every N minutes, and reply when someone asks. Example: 30. 0 = off."},
    {"meshtastic_data_channel", "Channel for position and telemetry (name, e.g. DMtest). Empty = primary. If it does not exist, nothing is sent. NodeInfo and SOS always use the primary."},
    {"msgs_per_channel", "How many messages per channel are kept on SD and shown in Chat, 10-1000. Example: 200."},
    {"msgs_per_dm", "How many messages per DM are kept on SD and shown in Chat, 10-1000. Example: 200."},
    {"msgs_days_channel", "Only show channel messages from the last N days. Example: 7. 0 = all. Count or days: whichever comes first."},
    {"quick_reply_1", "A reply sent at once from the top of the chat's gear menu. Empty = the default text, - = not shown. Example: On my way"},
    {"quick_reply_2", "A reply sent at once from the top of the chat's gear menu. Empty = the default text, - = not shown. Example: On my way"},
    {"quick_reply_3", "A reply sent at once from the top of the chat's gear menu. Empty = the default text, - = not shown. Example: On my way"},
    {"msgs_days_dm", "Only show DMs from the last N days. Example: 30. 0 = all. Count or days: whichever comes first."},
    {">colors", "Choose a color for each contact in Chat. The color follows the contact's key, so a new identity gets a new color."},
    {">about", "Firmware version, who is behind it, licenses and a QR code to the project on GitHub."},
    {">report", "Latest crash and a QR code for a filled-in GitHub issue. Full log: connect USB and open the page shown."},
    {"!clear_chat", "Deletes the conversation open in Chat: file on SD, memory and unread. Click twice."},
    {"!clear_channels", "Deletes all channel chats for both networks. DMs are kept. Click twice."},
    {"sos_interval_min", "Minutes between SOS broadcasts while SOS is active, 2-60. Example: 5. SOS is started by holding the trackball for 5 s."},
    {"track_interval_s", "Seconds between points while a track is recorded. Example: 5. Shorter = more precise track, bigger file."},
    {"track_min_m", "A point is only saved when you have moved this many metres. Example: 10. Saves space when standing still."},
    {"map_sensitivity", "How far the map moves per trackball nudge, 1-10. Higher = faster panning. Example: 5."},
    {"okapi_site", "Address of the Opencaching site. Example: www.opencaching.de (also .pl, .nl, .ro, .us, opencache.uk). Empty = www.opencaching.de."},
    {"okapi_key", "Your free API key (consumer key) from the site's /okapi/signup.html. Each Opencaching site has its own key."},
    {"okapi_radius_km", "Caches within this many km of your position (or the map centre) are fetched. Example: 10. At most 500 caches."},
    {"!okapi_fetch", "Fetches caches from Opencaching over WiFi and saves them on SD (opencaching.gpx), so they also work offline."},
    {">family_status", "Shows the mode and the devices heard on the family channel; a click makes one a child (parent mode) or not."},
    {"family_mode", "Follow me: share your position on the family channel for a while. Child: send it all the time (PIN-locked). Parent: watch the children."},
    {"family_channel", "Private channel for family positions; must exist on both networks (same name). Example: Family"},
    {"family_interval_s", "How often a position is sent (s). Shorter = more live, more airtime. Example: 30"},
    {"family_follow_min", "Follow me turns itself off after this many minutes. Example: 60"},
    {"family_radius_m", "Parent: alarm when a child is further away than this (metres). Example: 100"},
    {"family_lost_min", "Parent: alarm when a child has not been heard for this many minutes. Example: 3"},
    {"family_children", "Parent: the children to watch, as Meshtastic node ids. Example: !1a2b3c4d,!5e6f7a8b"},
    {">family_test", "Shows the alarm screen and plays the alarm sound at the saved volume. Enter, click or tap stops it."},
    {"family_volume", "Alarm sound volume: 0 = silent, 10 = loudest. Example: 7"},
    {"family_pin", "Child mode: a PIN is needed to change Family settings, GPS or the networks. - = no PIN. Example: 2468"},
    {"family_unlock", "Type the Family PIN and Save to unlock the locked settings until the next restart."},
    {"gps_eco", "The GPS sleeps when nothing has used it for 1 min (screen off, no track, no sharing or SOS). New fix within seconds."},
    {"cpu_eco", "The CPU runs slower (80 MHz) while the screen is off. Saves power; radio and networks work as before."},
    {"debug_log", "Detailed log for troubleshooting: statistics every 10 s, every packet, message texts and positions. Off: events and errors only."},
    {"language", "Language of the user interface. Scroll to choose. More languages: /dualmesh/lang/<id>.txt on SD. Needs restart."},
    {"screen_brightness", "Screen brightness from 1 (dim) to 16 (full). Lower saves power."},
    {"screen_timeout_s", "The screen dims and turns off after this many seconds without input. Example: 20. 0 = never."},
    {"screen_timeout_usb", "Also turn off the screen when the T-Deck is on USB. Off: the screen stays on with USB."},
    {"touch_swap_xy", "Touch: swap X and Y if a tap lands somewhere else entirely than your finger."},
    {"touch_invert_x", "Touch: mirror horizontally if taps on the left land on the right."},
    {"touch_invert_y", "Touch: mirror vertically if taps at the top land at the bottom."},
    {"keyboard_backlight", "Keyboard light strength on key press, 0-255. Example: 127. 0 = never on."},
    {"keyboard_backlight_timeout_s", "Seconds before the keyboard light turns off after the last press. Example: 10."},
    {"keyboard_extra", "Letter variants follow the screen language. Add another language here, e.g. de or latin (all). Alt+letter symbols always work."},
    {">dl_keyboards", "Gets new keyboard layouts from GitHub over WiFi. A downloaded layout is used right away."},
    {">dl_maps", "Gets map packs from GitHub over WiFi (large files: use WiFi, not mobile data). An interrupted download resumes."},
    {">dl_lang", "Gets more languages from GitHub over WiFi. Choose them afterwards under Language."},
    {">ota", "Finds the newest firmware on GitHub and installs it over WiFi. With a launcher it is saved to the SD card."},
    {"keyboard_raw_mode", "Read the keyboard directly so all keys work. Only turn off with old keyboard firmware. Needs restart."},
    {"trackball_sensitivity", "How sensitive the trackball is, 1-10. 10 = a small nudge moves, 1 = needs a lot of rolling. Example: 5."},
    {"trackball_invert_x", "Reverse the trackball's horizontal direction."},
    {"trackball_invert_y", "Reverse the trackball's vertical direction."},
    {"trackball_deadzone", "How clear a sideways nudge must be to switch tab, 1-10. Higher = no sideways jumps when scrolling. Example: 3."},
    {"trackball_click_delay_ms", "Pause before a new click counts, so one press does not become two. Example: 150."},
    {">wifi", "Status, scan, connect (also hidden networks) and forget saved networks. Passwords are stored encrypted on SD."},
    {"wifi_enabled", "WiFi on/off. On: connects by itself to the strongest saved network (at most 6 tries 10 s apart)."},
    {"wifi_ntp", "Get the time from the internet (NTP) when WiFi is connected. GPS time takes precedence."},
    {">mqtt", "Shows the bridge state, topic root and the topics. MQTT sends received messages to your broker and can send from it."},
    {"mqtt_enabled", "Sends received messages to an MQTT broker when WiFi is connected, and can send from it. Needs Broker."},
    {"mqtt_broker", "Broker address. Example: mqtt://my-pc.lan:1883 or mqtts://host:8883 (TLS; own CA in /dualmesh/mqtt_ca.pem)."},
    {"mqtt_user", "User name for the broker. Empty = no login. Example: dualmesh"},
    {"mqtt_pass", "Password for the broker; stored encrypted, not in settings.ini. Empty = keep the saved one. Type - to delete it."},
    {"mqtt_root", "The start of all topics. Example: dualmesh/tdeck gives dualmesh/tdeck/rx/meshcore/chan/Public. Empty = dualmesh/<id>."},
    {"mqtt_tx", "Allow sending on LoRa from MQTT (<root>/tx/...). At most one per 10 s and within the 10 % limit. Default off."},
    {"mqtt_status_min", "How often status (battery, GPS fix, networks) is sent to <root>/status. 0 = only on connect. Example: 5"},
    {"mqtt_share_position", "Own position in MQTT status: off, exact or approx. (about 1 km). Needs a GPS fix. Default off."},
    {"ntp_server", "Time server for NTP. Example: dk.pool.ntp.org. Empty = pool.ntp.org."},
    {">ble", "Shows the Bluetooth name, the PIN and whether the MeshCore app is connected."},
    {"ble_enabled", "Let an app on the phone use the T-Deck over Bluetooth (see App). Needs restart."},
    {"ble_app", "Which app Bluetooth talks to: the MeshCore app or the Meshtastic app (one at a time). Needs restart."},
    {"ble_pin", "Six digits for pairing, e.g. 482913. Stored encrypted; shown under Bluetooth status. Empty = keep, - = default 123456. Needs restart."},
    {">gps", "Shows fix, satellites, position, altitude, speed and clock from the GPS. Click in the screen turns GPS on/off."},
    {"gps_enabled", "GPS on/off. Off saves power. SOS turns it on when needed."},
    {"gps_time", "Set the clock from GPS. It is the most precise source and takes precedence over NTP and mesh."},
    {">nvs", "The chip's internal storage, shared with the launcher and other firmwares. See usage and clear Bluetooth/WiFi data."},
    {">crypto", "Encryption of passwords and keys on SD: off, chip ID, password at start or eFuse (key in the chip)."},
    {">reset", "Deletes all DualMesh data on SD. Exported profiles and map packs are kept; you can export first."},
    {"!clear_log", "Deletes all log files on the SD card and starts a new log. Click twice."},
    {"!usb_disk", "Restarts so the SD card shows up as a drive on the PC (the radio is off meanwhile). Eject the drive to return."},
};

const char* helpFor(const char* key) {
  for (const HelpText& h : kHelp)
    if (!std::strcmp(h.key, key)) return h.text;
  return "";
}

// Groups: name and color (the header has the color as background, the settings
// as text color). Order = display.
struct GroupInfo {
  const char* name;
  uint16_t color;
};
const GroupInfo kGroups[] = {  // same order as Group (MeshCore before Meshtastic)
    {"Status", color::Gold},
    {"WiFi", color::Salmon},  // (Cyan is reserved for the tab and selection bars)
    {"Bluetooth", color::Violet},
    {"GPS", color::Lime},
    {"Family", color::Salmon},
    {"Map", color::Peach},
    {"Profile", color::Yellow},
    {"Messages", color::White},
    {"MeshCore", color::LightBlue},
    {"Meshtastic", color::Green},
    {"MQTT", color::Pink},
    {"Screen", color::Magenta},
    {"Keyboard and trackball", color::Orange},
    {"System", color::Gray},
};

// Sorted by group (= display). Labels at most 17 characters. Use each protocol's
// own terms (Meshtastic: primary channel, preset; MeshCore: Public, advert ...).
// Power management for one thing is in its group (e.g. the screen's off time under Screen).
const SettingsUi::Def SettingsUi::kDefs[] = {
    // Profile: shared by both networks. Name = MeshCore's name and Meshtastic's long name
    // (the key is called meshcore_name for the sake of existing settings.ini files).
    {">status", "Status", Type::Action, 0, 0, 0, 0, false, "(radio, nets, power)", GStatus},
    {">sos", "SOS", Type::Action, 0, 0, 0, 0, false, "(asks first)", GStatus},
    {"meshcore_name", "Name/Long Name", Type::Text, 0, 31, 0, 0, false, "(DualMesh-XXXX)", GProfile},
    {"meshtastic_short_name", "Short Name", Type::Text, 0, 4, 0, 0, false, "(auto)", GProfile},
    {">profile_export", "Export profile", Type::Action, 0, 0, 0, 0, false, "(to file on SD)", GProfile},
    {">profile_import", "Import profile", Type::Action, 0, 0, 0, 0, false, "(from file on SD)", GProfile},
    {"meshcore_enabled", "Use MeshCore", Type::Bool, 0, 1, 1, 0, true, nullptr, GMeshCore},
    {"meshcore_preset", "Radio-preset", Type::Enum, 0, 0, 0, kOptMcPreset, true, nullptr, GMeshCore},
    {"meshcore_custom", "Own radio values", Type::Text, 0, 40, 0, 0, true, "(off)", GMeshCore},
    {"meshcore_tx", "Allow send", Type::Bool, 0, 1, 1, 0, false, nullptr, GMeshCore},
    {"meshcore_share_position", "Share position", Type::Enum, 0, 0, 0, kOptPosShare, false, nullptr, GMeshCore},
    {"meshcore_telemetry", "Telemetry replies", Type::Enum, 0, 0, 0, kOptTelemReq, false, nullptr, GMeshCore},
    {"meshcore_telemetry_pos", "Pos. in telem.", Type::Enum, 0, 0, 0, kOptTelemData, false, nullptr, GMeshCore},
    {"meshcore_telemetry_env", "Env. in telem.", Type::Enum, 0, 0, 0, kOptTelemData, false, nullptr, GMeshCore},
    {">telem_contacts", "Telem. contacts", Type::Action, 0, 0, 0, 0, false, "(click to choose)", GMeshCore},
    {"meshcore_advert_local_min", "Local advert, min", Type::Int, 0, 1440, 10, 0, false, "off", GMeshCore},
    {"meshcore_advert_flood_h", "Flood advert, h", Type::Int, 0, 168, 1, 0, false, "off", GMeshCore},
    {">advert_local", "Send local advert", Type::Action, 0, 0, 0, 0, false, "(click: send now)", GMeshCore},
    {">advert_flood", "Send flood advert", Type::Action, 0, 0, 0, 0, false, "(click: send now)", GMeshCore},
    {"meshcore_tx_power", "TX power, dBm", Type::Int, 1, 22, 1, 0, true, nullptr, GMeshCore},
    {"meshcore_path_hash", "Path hash size", Type::Int, 0, 3, 1, 0, false, "auto", GMeshCore},
    {"meshtastic_enabled", "Use Meshtastic", Type::Bool, 0, 1, 1, 0, true, nullptr, GMeshtastic},
    {"meshtastic_region", "Region", Type::Enum, 0, 0, 0, kOptMtRegion, true, nullptr, GMeshtastic},
    {"meshtastic_preset", "Preset", Type::Enum, 0, 0, 0, kOptMtPreset, true, nullptr, GMeshtastic},
    {"meshtastic_channel", "Primary channel", Type::Text, 0, 11, 0, 0, true, "(preset name)", GMeshtastic},
    {"meshtastic_slot", "Frequency slot", Type::Int, 0, 200, 1, 0, true, "auto", GMeshtastic},
    {"meshtastic_tx", "Allow send", Type::Bool, 0, 1, 1, 0, false, nullptr, GMeshtastic},
    {"meshtastic_tx_power", "TX power, dBm", Type::Int, 1, 22, 1, 0, true, nullptr, GMeshtastic},
    {"meshtastic_share_position", "Share position", Type::Enum, 0, 0, 0, kOptPosShare, false, nullptr, GMeshtastic},
    {"meshtastic_position_min", "Position, min", Type::Int, 0, 1440, 5, 0, false, "never", GMeshtastic},
    {"meshtastic_nodeinfo_h", "NodeInfo, h", Type::Int, 0, 24, 1, 0, false, "only at start", GMeshtastic},
    {"meshtastic_relay", "Forward", Type::Enum, 0, 0, 0, kOptMtRelay, false, nullptr, GMeshtastic},
    {"meshtastic_telemetry_min", "Telemetry, min", Type::Int, 0, 1440, 5, 0, false, "off", GMeshtastic},
    {"meshtastic_data_channel", "Channel for data", Type::Text, 0, 11, 0, 0, false, "(primary)", GMeshtastic},
    {"msgs_per_channel", "Count per channel", Type::Int, 10, 1000, 10, 0, false, nullptr, GMessages},
    {"msgs_per_dm", "Count per DM", Type::Int, 10, 1000, 10, 0, false, nullptr, GMessages},
    {"msgs_days_channel", "Days per channel", Type::Int, 0, 365, 1, 0, false, "all", GMessages},
    {"msgs_days_dm", "Days per DM", Type::Int, 0, 365, 1, 0, false, "all", GMessages},
    {"quick_reply_1", "Quick reply 1", Type::Text, 0, 40, 0, 0, false, "(OK)", GMessages},
    {"quick_reply_2", "Quick reply 2", Type::Text, 0, 40, 0, 0, false, "(On my way)", GMessages},
    {"quick_reply_3", "Quick reply 3", Type::Text, 0, 40, 0, 0, false, "(Where?)", GMessages},
    {">colors", "Contact colors", Type::Action, 0, 0, 0, 0, false, "(click to choose)", GMessages},
    {"meshcore_test_text", "Test message text", Type::Text, 0, 120, 0, 0, false, "(default text)", GMessages},
    {"meshcore_test_interval_min", "Test message, min", Type::Int, 2, 1440, 1, 0, false, nullptr, GMessages},
    {"!clear_chat", "Clear open chat", Type::Action, 0, 0, 0, 0, false, "(click twice)", GMessages},
    {"!clear_channels", "Clear chan. chats", Type::Action, 0, 0, 0, 0, false, "(click twice)", GMessages},
    {"sos_interval_min", "SOS interval, min", Type::Int, 2, 60, 1, 0, false, nullptr, GMessages},
    {"screen_brightness", "Brightness", Type::Int, 1, 16, 1, 0, false, nullptr, GScreen},
    {"screen_timeout_s", "Off after, sec", Type::Int, 0, 600, 5, 0, false, "never", GScreen},
    {"screen_timeout_usb", "Off on USB too", Type::Bool, 0, 1, 1, 0, false, nullptr, GScreen},
    {"touch_swap_xy", "Touch swap X/Y", Type::Bool, 0, 1, 1, 0, false, nullptr, GScreen},
    {"touch_invert_x", "Touch flip X", Type::Bool, 0, 1, 1, 0, false, nullptr, GScreen},
    {"touch_invert_y", "Touch flip Y", Type::Bool, 0, 1, 1, 0, false, nullptr, GScreen},
    {"keyboard_backlight", "Keyboard light", Type::Int, 0, 255, 16, 0, false, "off", GInput},
    {"keyboard_backlight_timeout_s", "Kbd light, sec", Type::Int, 1, 120, 1, 0, false, nullptr, GInput},
    {"keyboard_extra", "Extra characters", Type::Text, 0, 40, 0, 0, false, "(none)", GInput},
    {">dl_keyboards", "Get layouts", Type::Action, 0, 0, 0, 0, false, "(from GitHub)", GInput},
    {"keyboard_raw_mode", "Raw keyboard", Type::Bool, 0, 1, 1, 0, true, nullptr, GInput},
    {"trackball_sensitivity", "Trackball sens.", Type::Int, 1, 10, 1, 0, false, nullptr, GInput},
    {"trackball_invert_x", "Trackball flip X", Type::Bool, 0, 1, 1, 0, false, nullptr, GInput},
    {"trackball_invert_y", "Trackball flip Y", Type::Bool, 0, 1, 1, 0, false, nullptr, GInput},
    {"trackball_deadzone", "Ball deadzone", Type::Int, 1, 10, 1, 0, false, nullptr, GInput},
    {"trackball_click_delay_ms", "Click pause, ms", Type::Int, 50, 1000, 50, 0, false, nullptr, GInput},
    {">wifi", "WiFi networks", Type::Action, 0, 0, 0, 0, false, "(click: status/scan)", GWifi},
    {"wifi_enabled", "Use WiFi", Type::Bool, 0, 1, 1, 0, false, nullptr, GWifi},
    {"wifi_ntp", "Time from NTP", Type::Bool, 0, 1, 1, 0, false, nullptr, GWifi},
    {"ntp_server", "NTP-server", Type::Text, 0, 40, 0, 0, false, "(pool.ntp.org)", GWifi},
    {">mqtt", "MQTT-status", Type::Action, 0, 0, 0, 0, false, "(click to view)", GMqtt},
    {"mqtt_enabled", "Use MQTT bridge", Type::Bool, 0, 1, 1, 0, false, nullptr, GMqtt},
    {"mqtt_broker", "Broker", Type::Text, 0, 100, 0, 0, false, "(none)", GMqtt},
    {"mqtt_user", "User name", Type::Text, 0, 60, 0, 0, false, "(no login)", GMqtt},
    {"mqtt_pass", "Password", Type::Text, 0, 100, 0, 0, false, "(hidden)", GMqtt},
    {"mqtt_root", "Topic root", Type::Text, 0, 60, 0, 0, false, "(dualmesh/<id>)", GMqtt},
    {"mqtt_tx", "Send from MQTT", Type::Bool, 0, 1, 1, 0, false, nullptr, GMqtt},
    {"mqtt_status_min", "Status, min", Type::Int, 0, 1440, 1, 0, false, "only at start", GMqtt},
    {"mqtt_share_position", "Pos. in status", Type::Enum, 0, 0, 0, kOptPosShare, false, nullptr, GMqtt},
    {">ble", "Bluetooth-status", Type::Action, 0, 0, 0, 0, false, "(click to view)", GBluetooth},
    {"ble_enabled", "Bluetooth for app", Type::Bool, 0, 1, 1, 0, true, nullptr, GBluetooth},
    {"ble_app", "App", Type::Enum, 0, 0, 0, kOptBleApp, true, nullptr, GBluetooth},
    {"ble_pin", "Bluetooth PIN", Type::Text, 0, 6, 0, 0, true, "(hidden)", GBluetooth},
    {">gps", "GPS-status", Type::Action, 0, 0, 0, 0, false, "(click to view)", GGps},
    {"gps_enabled", "Use GPS", Type::Bool, 0, 1, 1, 0, false, nullptr, GGps},
    {"gps_time", "Time from GPS", Type::Bool, 0, 1, 1, 0, false, nullptr, GGps},
    {"gps_eco", "GPS power save", Type::Bool, 0, 1, 1, 0, false, nullptr, GGps},
    {">family_status", "Family status", Type::Action, 0, 0, 0, 0, false, "(children, heard)", GFamily},
    {"family_mode", "Mode", Type::Enum, 0, 0, 0, kOptFamily, false, nullptr, GFamily},
    {"family_channel", "Family channel", Type::Text, 0, 11, 0, 0, false, "(not set)", GFamily},
    {"family_interval_s", "Send every, s", Type::Int, 15, 300, 15, 0, false, nullptr, GFamily},
    {"family_follow_min", "Follow me, min", Type::Int, 10, 240, 10, 0, false, nullptr, GFamily},
    {"family_radius_m", "Max distance, m", Type::Int, 20, 2000, 10, 0, false, nullptr, GFamily},
    {"family_lost_min", "Not heard, min", Type::Int, 1, 30, 1, 0, false, nullptr, GFamily},
    {"family_children", "Children", Type::Text, 0, 80, 0, 0, false, "(none)", GFamily},
    {"family_volume", "Alarm volume", Type::Int, 0, 10, 1, 0, false, nullptr, GFamily},
    {">family_test", "Test alarm", Type::Action, 0, 0, 0, 0, false, "(sound + screen)", GFamily},
    {"family_pin", "Child PIN", Type::Text, 0, 12, 0, 0, false, "(none)", GFamily},
    {"family_unlock", "Unlock (PIN)", Type::Text, 0, 12, 0, 0, false, "", GFamily},
    {"map_sensitivity", "Map sensitivity", Type::Int, 1, 10, 1, 0, false, nullptr, GMap},
    {"track_interval_s", "Track interval, s", Type::Int, 1, 60, 1, 0, false, nullptr, GMap},
    {"track_min_m", "Track distance, m", Type::Int, 1, 100, 1, 0, false, nullptr, GMap},
    {"okapi_site", "Opencaching site", Type::Text, 0, 40, 0, 0, false, "(opencaching.de)", GMap},
    {"okapi_key", "Opencaching key", Type::Text, 0, 40, 0, 0, false, "(none)", GMap},
    {"okapi_radius_km", "Fetch radius, km", Type::Int, 1, 50, 1, 0, false, nullptr, GMap},
    {"!okapi_fetch", "Fetch caches now", Type::Action, 0, 0, 0, 0, false, "(needs WiFi)", GMap},
    {">dl_maps", "Get map packs", Type::Action, 0, 0, 0, 0, false, "(from GitHub)", GMap},
    {"language", "Language", Type::Enum, 0, 0, 0, kOptLang, true, nullptr, GSystem},
    {">dl_lang", "Get languages", Type::Action, 0, 0, 0, 0, false, "(from GitHub)", GSystem},
    {">ota", "Update firmware", Type::Action, 0, 0, 0, 0, false, "(from GitHub)", GSystem},
    {"cpu_eco", "Power save (CPU)", Type::Bool, 0, 1, 1, 0, false, nullptr, GSystem},
    {"debug_log", "Debug log", Type::Bool, 0, 1, 1, 0, false, nullptr, GSystem},
    {">nvs", "Internal NVS", Type::Action, 0, 0, 0, 0, false, "(view / clear)", GSystem},
    {">crypto", "SD encryption", Type::Action, 0, 0, 0, 0, false, "(click to view)", GSystem},
    {">reset", "Reset DualMesh", Type::Action, 0, 0, 0, 0, false, "(Reset all)", GSystem},
    {"!clear_log", "Clear log", Type::Action, 0, 0, 0, 0, false, "(click twice)", GSystem},
    {"!usb_disk", "SD as USB drive", Type::Action, 0, 0, 0, 0, false, "(click twice)", GSystem},
    {">report", "Error report", Type::Action, 0, 0, 0, 0, false, "(crash, QR)", GSystem},
    {">about", "About DualMesh", Type::Action, 0, 0, 0, 0, false, "(version, license)", GSystem},
};
const int SettingsUi::kCount = int(sizeof(kDefs) / sizeof(kDefs[0]));

void SettingsUi::begin(SdStore* store, SavedFn on_saved, ActionFn on_action, CheckFn on_check) {
  store_ = store;
  on_saved_ = on_saved;
  on_action_ = on_action;
  on_check_ = on_check;
  const size_t bytes = size_t(kCount) * kVal;
  buildRows();
  val_ = static_cast<char(*)[kVal]>(heap_caps_calloc(1, bytes, MALLOC_CAP_SPIRAM));
  orig_ = static_cast<char(*)[kVal]>(heap_caps_calloc(1, bytes, MALLOC_CAP_SPIRAM));
  load();
}

void SettingsUi::load() {
  if (!val_ || !orig_) return;
  for (int i = 0; i < kCount; ++i) {
    const char* v =
        (store_ && kDefs[i].type != Type::Action) ? store_->get(kDefs[i].key) : nullptr;
    snprintf(orig_[i], kVal, "%s", v ? v : "");
    std::memcpy(val_[i], orig_[i], kVal);
  }
  editing_ = false;
}

// Rows: for each group a header, its settings (or "none yet")
// and an empty line before the next group.
void SettingsUi::buildRows() {
  static_assert(sizeof(kDefs) / sizeof(kDefs[0]) + 2 * GCount <= kMaxRows,
                "kMaxRows is too small: the groups at the bottom of Settings would be cut off");
  n_rows_ = 0;
  for (int g = 0; g < GCount && n_rows_ < kMaxRows - 3; ++g) {
    if (g && open_[g - 1]) rows_[n_rows_++] = {Row::Blank, uint8_t(g), -1};  // space after an open group
    rows_[n_rows_++] = {Row::Header, uint8_t(g), -1};
    if (!open_[g]) continue;  // folded: only the header
    bool any = false;
    for (int i = 0; i < kCount && n_rows_ < kMaxRows; ++i)
      if (kDefs[i].group == g) {
        rows_[n_rows_++] = {Row::Item, uint8_t(g), int16_t(i)};
        any = true;
      }
    if (!any && n_rows_ < kMaxRows) rows_[n_rows_++] = {Row::Empty, uint8_t(g), -1};
  }
}

int SettingsUi::rowOf(int def) const {
  for (int r = 0; r < n_rows_; ++r)
    if (rows_[r].kind == Row::Item && rows_[r].def == def) return r;
  return 0;
}

int SettingsUi::selRow() const {
  if (onHeader()) {
    for (int r = 0; r < n_rows_; ++r)
      if (rows_[r].kind == Row::Header && rows_[r].group == headerGroup()) return r;
    return 0;
  }
  return rowOf(sel_);
}

// Make sure the selected setting (and the group's header right above) is visible.
void SettingsUi::scrollTo(int def) {
  if (def >= kCount) {  // the buttons: show the end of the list
    top_ = n_rows_ > view_rows_ ? n_rows_ - view_rows_ : 0;
    return;
  }
  const int r = def < 0 ? selRow() : rowOf(def);
  int want_top = r;
  if (r > 0 && rows_[r - 1].kind == Row::Header) want_top = r - 1;
  if (r > 1 && rows_[r - 1].kind == Row::Header && rows_[r - 2].kind == Row::Blank) want_top = r - 2;
  if (want_top < top_) top_ = want_top;
  if (r >= top_ + view_rows_) top_ = r - view_rows_ + 1;
  if (top_ < 0) top_ = 0;
}

const char* SettingsUi::edited(const char* key) const {
  if (!val_) return "";
  for (int i = 0; i < kCount; ++i)
    if (std::strcmp(kDefs[i].key, key) == 0) return val_[i];
  return "";
}

// Settings for a network that is turned off are locked (the user's wish 15 Nov 2026).
// Decided by the edited value, so they lock/unlock as soon as the network is turned on/off.
const char* SettingsUi::lockedBy(int i) const {
  const Def& d = kDefs[i];
  if (on_lock_)
    if (const char* why = on_lock_(d.key)) return why;
  const char* dep = nullptr;
  if (d.group == GMeshCore && std::strcmp(d.key, "meshcore_enabled") != 0) dep = "meshcore_enabled";
  else if (d.group == GMeshtastic && std::strcmp(d.key, "meshtastic_enabled") != 0) dep = "meshtastic_enabled";
  // (ble_enabled is not locked by a network: it is used by either the MeshCore or the Meshtastic app)
  if (!dep) return nullptr;
  const char* v = edited(dep);
  if (!v || !*v || std::atoi(v) != 0) return nullptr;
  return dep[5] == 'o' ? "MeshCore is turned off" : "Meshtastic is turned off";
}

bool SettingsUi::isChanged(int i) const { return std::strcmp(val_[i], orig_[i]) != 0; }

bool SettingsUi::changed() const {
  if (!val_) return false;
  for (int i = 0; i < kCount; ++i)
    if (isChanged(i)) return true;
  return false;
}

int SettingsUi::optCount(uint8_t list) const {
  int n = 0;
  if (list == kOptMtRegion) {
    for (size_t i = 0; i < mt::regionCount(); ++i) n += mt::regionAt(i).listed ? 1 : 0;
  } else if (list == kOptMtPreset) {
    for (uint8_t i = 0; i < mt::kPresetCount; ++i) {
      const mt::PresetInfo* p = mt::preset(mt::Preset(i));
      n += (p && !p->deprecated) ? 1 : 0;
    }
  } else if (list == kOptPosShare) {
    n = int(sizeof(kPosShare) / sizeof(kPosShare[0]));
  } else if (list == kOptTelemReq || list == kOptTelemData || list == kOptMtRelay) {
    n = 3;
  } else if (list == kOptBleApp) {
    n = 2;
  } else if (list == kOptFamily) {
    n = 4;
  } else if (list == kOptLang) {
    n = lang::count();
  } else {
    n = int(mc::presetCount());
  }
  return n;
}

const char* SettingsUi::opt(uint8_t list, int idx) const {
  int n = 0;
  if (list == kOptMtRegion) {
    for (size_t i = 0; i < mt::regionCount(); ++i)
      if (mt::regionAt(i).listed && n++ == idx) return mt::regionAt(i).name;
  } else if (list == kOptMtPreset) {
    for (uint8_t i = 0; i < mt::kPresetCount; ++i) {
      const mt::PresetInfo* p = mt::preset(mt::Preset(i));
      if (p && !p->deprecated && n++ == idx) return mt::presetEnumName(p->id);
    }
  } else if (list == kOptPosShare) {
    if (idx >= 0 && idx < int(sizeof(kPosShare) / sizeof(kPosShare[0]))) return kPosShare[idx];
  } else if (list == kOptTelemReq || list == kOptTelemData) {
    if (idx >= 0 && idx < 3) return list == kOptTelemReq ? kTelemReq[idx] : kTelemData[idx];
  } else if (list == kOptMtRelay) {
    if (idx >= 0 && idx < 3) return kMtRelay[idx];
  } else if (list == kOptBleApp) {
    if (idx >= 0 && idx < 2) return kBleApp[idx];
  } else if (list == kOptFamily) {
    if (idx >= 0 && idx < 4) return kFamilyMode[idx];
  } else if (list == kOptLang) {
    return lang::nameAt(idx);
  } else if (idx >= 0 && idx < int(mc::presetCount())) {
    return mc::presetAt(size_t(idx)).title;
  }
  return "";
}

void SettingsUi::change(int i, int dir) {
  const Def& d = kDefs[i];
  if (d.type == Type::Bool) {
    snprintf(val_[i], kVal, "%d", std::atoi(val_[i]) ? 0 : 1);
  } else if (d.type == Type::Int) {
    long v = std::strtol(val_[i], nullptr, 10) + long(dir) * d.step;
    if (v < d.min) v = d.min;
    if (v > d.max) v = d.max;
    snprintf(val_[i], kVal, "%ld", v);
  } else if (d.type == Type::Enum) {
    const int n = optCount(d.opts);
    int cur = -1;
    for (int k = 0; k < n; ++k)
      if (strcasecmp(opt(d.opts, k), val_[i]) == 0) cur = k;
    cur = cur < 0 ? 0 : (cur + dir + n) % n;
    snprintf(val_[i], kVal, "%s", opt(d.opts, cur));
  }
}

void SettingsUi::note(const char* text) {
  snprintf(note_, sizeof(note_), "%s", text);
  note_ms_ = millis();
}

void SettingsUi::save() {
  editing_ = false;
  if (!changed()) {
    note("No changes to save");
    return;
  }
  // Check the Meshtastic combination before anything is saved.
  int ir = -1, ip = -1, ic = -1;
  for (int i = 0; i < kCount; ++i) {
    if (!std::strcmp(kDefs[i].key, "meshtastic_region")) ir = i;
    if (!std::strcmp(kDefs[i].key, "meshtastic_preset")) ip = i;
    if (!std::strcmp(kDefs[i].key, "meshcore_custom")) ic = i;
  }
  const mt::RegionInfo* r = mt::regionByName(val_[ir][0] ? val_[ir] : "EU_868");
  const mt::PresetInfo* p = val_[ip][0] ? mt::presetByName(val_[ip]) : nullptr;
  if (!r || !r->listed) {
    note("The MT region does not exist");
    return;
  }
  if (p && (!mt::regionAllowsPreset(r->id, p->id) || !mt::sx1262Supports(r->id, p->id))) {
    note("The MT preset does not work in the region");
    return;
  }
  if (val_[ic][0]) {
    unsigned long f, bw;
    unsigned sf, cr;
    if (sscanf(val_[ic], "%lu,%lu,%u,%u", &f, &bw, &sf, &cr) != 4) {
      note("MC own radio: Hz,bw,sf,cr");
      return;
    }
  }
  if (on_check_)
    if (const char* err = on_check_(*this)) {
      note(err);
      return;
    }
  bool restart = false;
  for (int i = 0; i < kCount; ++i) {
    if (!isChanged(i)) continue;
    if (isSecretKey(kDefs[i].key)) {  // secret: never in settings.ini or the log
      DLOG.printf("[MENU] %s: (hidden)\n", kDefs[i].key);
      if (on_secret_) on_secret_(kDefs[i].key, val_[i]);
      val_[i][0] = 0;
      restart |= kDefs[i].restart;
      continue;
    }
    if (!std::strcmp(kDefs[i].key, "okapi_key"))  // API key: saved, but not logged
      DLOG.printf("[MENU] %s: (changed, not shown)\n", kDefs[i].key);
    else
      DLOG.printf("[MENU] %s: '%s' -> '%s'\n", kDefs[i].key, orig_[i], val_[i]);
    store_->set(kDefs[i].key, val_[i]);
    restart |= kDefs[i].restart;
  }
  const bool sd = store_->mounted() && store_->save();
  for (int i = 0; i < kCount; ++i) std::memcpy(orig_[i], val_[i], kVal);
  if (!sd) note(restart ? "NOT saved (no SD) - radio unchanged" : "Applies until restart (no SD)");
  else note(restart ? "Saved - restarting the radio..." : "Saved");
  if (on_saved_) on_saved_(restart && sd);
}

void SettingsUi::cancel() {
  const bool had = changed();
  load();
  note(had ? "Changes cancelled" : "No changes");
}

// Free text where special characters make sense (names and messages). Technical values
// (frequencies, server, time zone, PIN, layouts, Meshtastic channel name) are kept ASCII.
static bool allowsSpecial(const char* key) {
  return !std::strcmp(key, "meshcore_name") || !std::strcmp(key, "meshtastic_short_name") ||
         !std::strcmp(key, "meshcore_test_text") || !std::strncmp(key, "quick_reply_", 12);
}

bool SettingsUi::textField(char*& buf, size_t& cap) {
  if (!editing_ || !onItem()) return false;
  const Def& d = kDefs[sel_];
  if (d.type != Type::Text || !allowsSpecial(d.key)) return false;
  buf = val_[sel_];
  cap = size_t(d.max + 1) < size_t(kVal) ? size_t(d.max + 1) : size_t(kVal);
  return true;
}

void SettingsUi::key(char c) {
  if (!onItem()) {  // the buttons or a group header
    if (c == '\r' || c == '\n') click();
    return;
  }
  const Def& d = kDefs[sel_];
  if (editing_ && d.type == Type::Text) {
    size_t n = std::strlen(val_[sel_]);
    if (c == '\r' || c == '\n') {
      editing_ = false;
    } else if (c == 0x08 || c == 0x7F) {  // delete the whole character (UTF-8)
      while (n && (uint8_t(val_[sel_][n - 1]) & 0xC0) == 0x80) --n;
      if (n) val_[sel_][n - 1] = 0;
    } else if (c >= 0x20 && c < 0x7F && int(n) < d.max && n + 1 < size_t(kVal)) {
      val_[sel_][n] = c;
      val_[sel_][n + 1] = 0;
    }
    return;
  }
  if (c == '\r' || c == '\n') {
    click();
  } else if (d.type == Type::Text && c >= 0x20 && c < 0x7F && !lockedBy(sel_)) {
    editing_ = true;  // start typing directly (replaces the value)
    val_[sel_][0] = c;
    val_[sel_][1] = 0;
  }
}

void SettingsUi::scrollY(int dir) {
  if (editing_ || n_rows_ <= view_rows_) return;  // never changes a value
  int t = top_ + dir;
  const int max_top = n_rows_ - view_rows_;
  if (t < 0) t = 0;
  if (t > max_top) t = max_top;
  if (t == top_) return;
  top_ = t;
  if (sel_ >= kCount) return;  // Save/Cancel stay selected
  const int r = selRow();
  if (r >= top_ && r < top_ + view_rows_) return;
  // The selection left the window: the nearest selectable row inside it.
  auto selectable = [&](int k) { return rows_[k].kind == Row::Item || rows_[k].kind == Row::Header; };
  auto selOf = [&](int k) { return rows_[k].kind == Row::Header ? -1 - int(rows_[k].group) : int(rows_[k].def); };
  if (r < top_) {
    for (int k = top_; k < top_ + view_rows_ && k < n_rows_; ++k)
      if (selectable(k)) return void(sel_ = selOf(k));
  } else {
    for (int k = top_ + view_rows_ - 1; k >= top_; --k)
      if (k < n_rows_ && selectable(k)) return void(sel_ = selOf(k));
  }
}

void SettingsUi::stepY(int dir) {
  if (editing_ && onItem() && kDefs[sel_].type != Type::Text) {
    change(sel_, -dir);  // up = larger
    return;
  }
  if (editing_) return;
  // Up/down follows the shown rows: group headers and (in open groups) settings.
  // After the last row come Save and then Cancel.
  auto selectable = [&](int r) { return rows_[r].kind == Row::Item || rows_[r].kind == Row::Header; };
  auto selOf = [&](int r) { return rows_[r].kind == Row::Header ? -1 - int(rows_[r].group) : int(rows_[r].def); };
  int last = -1;
  for (int r = 0; r < n_rows_; ++r)
    if (selectable(r)) last = r;
  if (last < 0) return;
  if (sel_ >= kCount) {  // on the buttons
    if (dir > 0) sel_ = kCount + 1;
    else if (sel_ == kCount + 1) sel_ = kCount;
    else sel_ = selOf(last);
  } else {
    int r = selRow();
    do {
      r += dir;
    } while (r >= 0 && r < n_rows_ && !selectable(r));
    if (r < 0) sel_ = -1;  // top header
    else if (r >= n_rows_) sel_ = kCount;
    else sel_ = selOf(r);
  }
  scrollTo(sel_);
}

bool SettingsUi::wantsX() const { return editing_ || sel_ >= kCount; }

bool SettingsUi::atTop() const { return !editing_ && sel_ == -1; }

void SettingsUi::collapse() {
  if (editing_) return;
  int g = -1;
  if (onHeader()) g = headerGroup();
  else if (onItem()) g = int(kDefs[sel_].group);
  if (g < 0 || g >= int(GCount) || !open_[g]) return;
  open_[g] = false;
  sel_ = -1 - g;  // the cursor on the group's header
  buildRows();
  scrollTo(sel_);
}

size_t SettingsUi::textLen() const {
  if (!editing_ || sel_ < 0 || sel_ >= kCount || kDefs[sel_].type != Type::Text) return 0;
  return std::strlen(val_[sel_]);
}

void SettingsUi::stepX(int dir) {
  if (sel_ >= kCount) {
    sel_ = dir > 0 ? kCount + 1 : kCount;  // Gem <-> Annuller
  } else if (editing_ && kDefs[sel_].type != Type::Text) {
    change(sel_, dir);
  }
}

void SettingsUi::click() {
  if (sel_ == kCount) return save();
  if (sel_ == kCount + 1) return cancel();
  if (onHeader()) {  // open/close the group; the cursor stays on the header
    open_[headerGroup()] = !open_[headerGroup()];
    editing_ = false;
    buildRows();
    // Opened: show as much of the group as possible below the header.
    const int r = selRow();
    if (open_[headerGroup()]) {
      top_ = r > 0 && rows_[r - 1].kind == Row::Blank ? r - 1 : r;
      if (top_ > n_rows_ - view_rows_) top_ = n_rows_ > view_rows_ ? n_rows_ - view_rows_ : 0;
    }
    scrollTo(sel_);
    return;
  }
  if (const char* why = lockedBy(sel_)) {
    note(why);
    return;
  }
  if (kDefs[sel_].type == Type::Action && kDefs[sel_].key[0] == '>') {  // open a subscreen
    const char* r = on_action_ ? on_action_(kDefs[sel_].key) : "Not possible";
    if (r && *r) note(r);
    return;
  }
  if (kDefs[sel_].type == Type::Action) {
    if (armed_ == sel_ && millis() - armed_ms_ < 4000) {
      armed_ = -1;
      note(on_action_ ? on_action_(kDefs[sel_].key) : "Not possible");
    } else {
      armed_ = sel_;
      armed_ms_ = millis();
      note("Click again within 4 s to run");
    }
    return;
  }
  if (kDefs[sel_].type == Type::Bool) {
    change(sel_, 1);
    return;
  }
  editing_ = !editing_;
}

void SettingsUi::tapRow(int r) {
  const int ri = top_ + r;
  if (r < 0 || r >= view_rows_ || ri >= n_rows_) return;
  if (rows_[ri].kind == Row::Header) {  // tap on a header: open/close the group
    editing_ = false;
    sel_ = -1 - int(rows_[ri].group);
    click();
    return;
  }
  if (rows_[ri].kind != Row::Item) return;
  const int i = rows_[ri].def;
  if (i != sel_) {
    editing_ = false;
    sel_ = i;
  }
  click();
}

void SettingsUi::tapButton(int b) {
  sel_ = b == 0 ? kCount : kCount + 1;
  click();
}

// The data model: the visible rows, the explanation and the help line.
void SettingsUi::view(View& v, int rows) {
  if (rows > kViewRows) rows = kViewRows;
  if (rows != view_rows_) {
    view_rows_ = rows;
    scrollTo(sel_);
  }
  v.nrows = 0;
  for (int r = 0; r < rows; ++r) {
    const int ri = top_ + r;
    if (ri >= n_rows_) break;
    ViewRow& w = v.rows[v.nrows++];
    w = ViewRow{};
    const GroupInfo& gi = kGroups[rows_[ri].group];
    w.color = gi.color;
    w.kind = ViewRow::Kind(rows_[ri].kind);
    if (rows_[ri].kind == Row::Header) {
      const int g = rows_[ri].group;
      bool ch = false;  // unsaved changes in the group
      for (int i = 0; i < kCount && !ch; ++i) ch = kDefs[i].group == g && isChanged(i);
      char gn[40];  // the group name is translated here (the header is combined with +/-)
      snprintf(w.label, sizeof(w.label), "%s %s%s", open_[g] ? "-" : "+", i18n::tr(gi.name, gn, sizeof(gn)),
               ch ? " *" : "");
      w.sel = sel_ == -1 - g;
      continue;
    }
    if (rows_[ri].kind != Row::Item) {
      if (rows_[ri].kind == Row::Empty) snprintf(w.label, sizeof(w.label), "(no settings yet)");
      continue;
    }
    const int i = rows_[ri].def;
    const Def& df = kDefs[i];
    const char* val = val_[i];
    if (df.type == Type::Action) {
      val = (armed_ == i && millis() - armed_ms_ < 4000) ? "click again = run" : df.zero;
    } else if (df.type == Type::Bool) {
      val = std::atoi(val) ? "on" : "off";
    } else if (df.type == Type::Int && df.zero && std::atoi(val) == 0) {
      val = df.zero;
    } else if (df.type == Type::Text && !*val && !(editing_ && i == sel_)) {
      val = df.zero ? df.zero : "";  // a placeholder like "(none)": translated
    } else if (df.type == Type::Enum && !*val) {
      val = "(default)";
    }
    char mask[40];
    if (isSecretKey(df.key) && *val && val != df.zero) {  // show only stars
      size_t k = 0;
      for (const char* q = val; *q && k + 1 < sizeof(mask); ++q)
        if ((uint8_t(*q) & 0xC0) != 0x80) mask[k++] = '*';
      mask[k] = 0;
      val = mask;
    }
    if (editing_ && i == sel_ && df.type == Type::Text) {
      const size_t n = std::strlen(val);
      const char* tail = n > 40 ? val + (n - 40) : val;
      while (tail > val && (uint8_t(*tail) & 0xC0) == 0x80) ++tail;
      snprintf(w.value, sizeof(w.value), "%s_", tail);
    } else {
      snprintf(w.value, sizeof(w.value), "%s", val ? val : "");
    }
    snprintf(w.label, sizeof(w.label), "%s", df.label);
    w.changed = isChanged(i);
    w.locked = lockedBy(i) != nullptr;
    w.sel = i == sel_;
    w.raw = df.type == Type::Text && val != df.zero;
  }
  snprintf(v.help, sizeof(v.help), "%s", onItem() ? helpFor(kDefs[sel_].key) : "");
  v.help_dim = onItem() && lockedBy(sel_);
  v.editing = editing_;
  v.changed = changed();
  v.save_sel = sel_ == kCount;
  v.cancel_sel = sel_ == kCount + 1;
  const uint32_t now = millis();
  v.hint_fg = color::Gray;
  if (note_[0] && now - note_ms_ < 5000) {
    v.hint_fg = color::Green;
    snprintf(v.hint, sizeof(v.hint), "%s", note_);
  } else if (onHeader()) {
    snprintf(v.hint, sizeof(v.hint), "%s", open_[headerGroup()] ? "Click: close the group" : "Click: open the group");
  } else if (sel_ >= kCount) {
    v.hint_fg = changed() ? color::Yellow : color::Gray;
    snprintf(v.hint, sizeof(v.hint), "%s", changed() ? "Changes are not saved" : "No changes");
  } else {
    const Def& df = kDefs[sel_];
    const char* h = "Click to change";
    if (editing_) h = df.type == Type::Text ? "Type. Enter/click = done" : "Scroll to change, click = done";
    else if (df.type == Type::Bool) h = "Click toggles on/off";
    else if (df.type == Type::Action && df.key[0] == '>') h = "Click to open";
    else if (df.type == Type::Action) h = "Click twice: runs immediately";
    snprintf(v.hint, sizeof(v.hint), "%s%s", h, df.restart && !editing_ ? " (restart)" : "");
  }
}

}  // namespace dm
