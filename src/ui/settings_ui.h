// SPDX-License-Identifier: MIT
// DualMesh – the settings menu (the "Settings" tab).
//
// Shows all user settings from settings.ini as a list,
// an explanation, a help line and the buttons Save / Cancel.
// The settings are grouped (Status, WiFi, Bluetooth, GPS, Profile, Messages, MeshCore, Meshtastic,
// MQTT, Map, Screen, Keyboard and trackball, System – the user's order); each group has its color and an
// empty line in between. PRINCIPLE (the user's requirement): a new setting goes in the group
// for the thing it belongs to – also power management that only applies to one thing (e.g.
// the screen's off time is under Screen). The group "Power management" was removed (the user's
// wish 15 Nov 2026); if general power settings come along, the group is agreed again.
// PRINCIPLE: MeshCore always comes before Meshtastic in menus and lists.
//   Trackball up/down: select.  Click: on/off (yes/no) or start changing.
//   While changing: trackball left/right (or up/down) changes the value,
//   text is typed on the keyboard; click or Enter = done.
//   Save writes the changed values to SD and applies them (radio settings
//   require a restart, which main.cpp then does). Cancel undoes all changes.
// Changes apply only after Save.
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {

class SdStore;
class StatusDisplay;

class SettingsUi {
 public:
  // Called after Save. restart = a radio setting has changed.
  using SavedFn = void (*)(bool restart);
  // Action (e.g. "Clear log"): run right after two clicks; returns a short note.
  // Keys starting with '>' open a subscreen and run after one click.
  using ActionFn = const char* (*)(const char* key);
  // Extra check before Save (e.g. airtime); returns an error note or nullptr.
  using CheckFn = const char* (*)(const SettingsUi& ui);
  // Secret values (mqtt_pass) are not saved in settings.ini but given to this one
  // (encrypted file); the field is empty afterwards. Set after begin().
  using SecretFn = void (*)(const char* key, const char* value);
  void setSecretFn(SecretFn f) { on_secret_ = f; }
  // An extra lock on a setting (e.g. child mode's PIN): returns the reason, or nullptr = not locked.
  using LockFn = const char* (*)(const char* key);
  void setLockFn(LockFn f) { on_lock_ = f; }

  void begin(SdStore* store, SavedFn on_saved, ActionFn on_action = nullptr,
             CheckFn on_check = nullptr);
  // The edited (not yet saved) value; "" if the key does not exist.
  const char* edited(const char* key) const;
  void load();  // loads the values from SdStore (undoes changes)

  // What to show (for LVGL). rows = visible rows.
  static constexpr int kViewRows = 10;
  struct ViewRow {
    enum Kind : uint8_t { Header, Item, Empty, Blank } kind;
    char label[48];
    char value[96];
    uint16_t color;     // gruppens farve
    bool changed, locked, sel;
    bool raw;           // the value is the user's own text: shown untranslated
  };
  struct View {
    int nrows;
    ViewRow rows[kViewRows];
    char help[200];
    bool help_dim;
    char hint[64];
    uint16_t hint_fg;
    bool save_sel, cancel_sel, changed, editing;
  };
  void view(View& v, int rows);
  // Tap from LVGL: row no. r of the visible ones, or button 0 = Save, 1 = Cancel.
  void tapRow(int r);
  void tapButton(int b);

  void key(char c);       // tastatur
  // The text field being edited now, if it may have special characters (æøå ...); otherwise false.
  bool textField(char*& buf, size_t& cap);
  void stepY(int dir);    // trackball up/down
  void scrollY(int dir);  // finger drag: the window moves one row; the selection follows only at the edge
  bool atTop() const;     // top row and nothing being edited: up goes to the tab bar
  void collapse();        // trackball left: fold the open group (the cursor on the header)
  size_t textLen() const; // the length of the text field being edited (0 = none)
  bool wantsX() const;    // true: left/right is used here (otherwise the tab changes)
  void stepX(int dir);    // trackball left/right
  void click();
  bool changed() const;   // changes that are not saved

 private:
  enum class Type : uint8_t { Bool, Int, Enum, Text, Action };
  enum Group : uint8_t {
    GStatus, GWifi, GBluetooth, GGps, GFamily, GMap, GProfile, GMessages, GMeshCore, GMeshtastic, GMqtt, GScreen, GInput,
    GSystem,
    GCount
  };
  struct Def {
    const char* key;
    const char* label;
    Type type;
    int min, max, step;   // Int; Text: max = length
    uint8_t opts;         // Enum: which list
    bool restart;         // requires a restart (radio)
    const char* zero;     // Int: text for 0 / Text: text for an empty value
    Group group;
  };
  // View rows: group header, setting, "none yet" or empty line.
  struct Row {
    enum Kind : uint8_t { Header, Item, Empty, Blank } kind;
    uint8_t group;
    int16_t def;  // Item: indeks i kDefs
  };
  static constexpr int kMaxRows = 160;  // settings + 2 per group (header, empty line); see static_assert in .cpp
  void buildRows();
  int rowOf(int def) const;
  void scrollTo(int def);
  static const Def kDefs[];
  static const int kCount;
  // List in rows 1-8, explanation in 9-12, help in 13, Save/Cancel in 14.
  static constexpr int kVal = 128, kListRows = 8, kFirstRow = 1, kHelpRows = 4;

  int optCount(uint8_t list) const;
  const char* opt(uint8_t list, int i) const;
  void change(int i, int dir);
  void save();
  void cancel();
  void note(const char* text);
  bool isChanged(int i) const;
  // The network is turned off (MeshCore/Meshtastic): the setting is dimmed and locked.
  // Returns an explanation or nullptr.
  const char* lockedBy(int i) const;

  SdStore* store_ = nullptr;
  SavedFn on_saved_ = nullptr;
  ActionFn on_action_ = nullptr;
  CheckFn on_check_ = nullptr;
  SecretFn on_secret_ = nullptr;
  LockFn on_lock_ = nullptr;
  int armed_ = -1;          // action waiting for a second click
  uint32_t armed_ms_ = 0;
  char (*val_)[kVal] = nullptr;   // PSRAM: edited values
  char (*orig_)[kVal] = nullptr;  // the values in settings.ini
  // sel_: setting no.; kCount = Save, kCount + 1 = Cancel; negative = group header
  // (-1 - group). top_ = top shown row.
  int sel_ = -1, top_ = 0;
  // The groups are folded from boot (the user's wish 17 Nov 2026); a click opens/closes.
  bool open_[GCount] = {};
  bool onHeader() const { return sel_ < 0; }
  int headerGroup() const { return -1 - sel_; }
  bool onItem() const { return sel_ >= 0 && sel_ < kCount; }
  int selRow() const;  // the row for sel_ (header or setting)
  int view_rows_ = kListRows;     // visible rows in the current view
  Row rows_[kMaxRows] = {};
  int n_rows_ = 0;
  bool editing_ = false;
  char note_[48] = "";
  uint32_t note_ms_ = 0;
};

}  // namespace dm
