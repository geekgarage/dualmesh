// SPDX-License-Identifier: MIT
// DualMesh – Bluetooth status (opened from Settings > Bluetooth status). Display only.
// Backspace/Enter or trackball left: back.
#pragma once
#include <Arduino.h>

#include "net/ble_serial.h"
#include "net/mc_companion.h"
#include "net/mt_ble.h"
#include "ui/panel.h"
#include "ui/status_display.h"

namespace dm {

class BleUi : public Panel {
 public:
  void begin(BleSerial* ble, McCompanion* comp, bool enabled) {
    ble_ = ble;
    comp_ = comp;
    enabled_ = enabled;
  }
  // The Meshtastic app (Settings > Bluetooth > App = Meshtastic): the transport runs, name and PIN.
  void setMtApp(MtBle* mt, const char* name, uint32_t pin) {
    mt_ = mt;
    snprintf(mt_name_, sizeof(mt_name_), "%s", name ? name : "");
    mt_pin_ = pin;
  }
  // Bluetooth wanted in Settings, but the app's network is turned off (explained on the screen).
  void setWanted(bool wanted, const char* app) {
    wanted_ = wanted;
    snprintf(app_, sizeof(app_), "%s", app ? app : "");
  }
  const char* title() const override { return "Bluetooth"; }
  bool needsRedraw() const override { return millis() - last_ms_ > 1000; }
  void stepY(int) override {}
  void click() override { requestClose(); }
  void key(char c) override {
    if (c == 0x08 || c == 0x7F || c == '\r' || c == '\n') requestClose();
  }
  void view(PanelView& v, int) override {
    last_ms_ = millis();
    v.clear();
    if (mt_) {  // Meshtastic-appen
      const bool con = mt_->connected();
      snprintf(v.status, sizeof(v.status), "%s", con ? "Meshtastic app connected" : "Waiting for the Meshtastic app");
      v.status_fg = con ? color::Green : color::Yellow;
      v.info("Name", "%.36s", mt_name_);
      v.info("PIN", "%06lu", (unsigned long)mt_pin_);
      v.add(PanelRow::Blank, color::Gray, "");
      v.add(PanelRow::Info, color::Gray, "Pairing: choose the device in the Meshtastic");
      v.add(PanelRow::Info, color::Gray, "app and enter the PIN above.");
    } else if (!enabled_ || !ble_ || !ble_->started()) {
      snprintf(v.status, sizeof(v.status), "Bluetooth: turned off");
      v.status_fg = color::Gray;
      if (wanted_) {  // turned on, but the app's network is not running
        v.add(PanelRow::Info, color::Yellow, "Bluetooth for app is turned on, but");
        char t[48];
        snprintf(t, sizeof(t), "%s is turned off (or not started).", app_);
        v.add(PanelRow::Info, color::Yellow, t);
      } else {
        v.add(PanelRow::Info, color::White, "Turn on \"Bluetooth for app\" under");
        v.add(PanelRow::Info, color::White, "Bluetooth in Settings, choose app and Save.");
        v.add(PanelRow::Info, color::Gray, "The T-Deck then restarts.");
      }
    } else {
      const bool con = ble_->connected();
      snprintf(v.status, sizeof(v.status), "%s", con ? "MeshCore app connected" : "Waiting for the MeshCore app");
      v.status_fg = con ? color::Green : color::Yellow;
      v.info("Name", "%.36s", ble_->name());
      v.info("PIN", "%06lu", (unsigned long)ble_->pin());
      v.info("Queued for the app", "%d messages", comp_ ? comp_->queued() : 0);
      v.add(PanelRow::Blank, color::Gray, "");
      v.add(PanelRow::Info, color::Gray, "Pairing: choose the device in the MeshCore");
      v.add(PanelRow::Info, color::Gray, "app and enter the PIN above.");
    }
    snprintf(v.hint, sizeof(v.hint), "Backspace: back");
    return;
  }

 private:
  BleSerial* ble_ = nullptr;
  McCompanion* comp_ = nullptr;
  bool enabled_ = false;
  MtBle* mt_ = nullptr;
  char mt_name_[24] = "";
  uint32_t mt_pin_ = 0;
  bool wanted_ = false;
  char app_[16] = "";
  uint32_t last_ms_ = 0;
};

}  // namespace dm
