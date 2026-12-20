// SPDX-License-Identifier: MIT
// DualMesh - Settings > Family > "Family status": the parent's overview and the choice of children.
// Lists the children (state, distance, last heard) and the other devices heard on the family channel;
// a click on a row makes it a child or not (saved as family_children).
//   Up/down: select.  Click/Enter: child yes/no.  Backspace/left: back.
#pragma once
#include <Arduino.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "net/family_link.h"
#include "ui/panel.h"
#include "ui/status_display.h"

namespace dm {

class FamilyUi : public Panel {
 public:
  using NameFn = void (*)(uint32_t node, char* out, size_t n);
  using ChildrenFn = void (*)(const uint32_t* nodes, int n);  // saves the new list
  void begin(FamilyLink* fam, NameFn name, ChildrenFn save) { fam_ = fam, name_ = name, save_ = save; }
  const char* title() const override { return "Family status"; }
  void onOpen() override { sel_ = 0, top_ = 0; }
  bool needsRedraw() const override { return millis() - last_ms_ >= 1000; }

  void view(PanelView& v, int rows) override {
    last_ms_ = millis();
    collect();
    v.clear();
    const FamilyLink::Config& c = fam_->config();
    static const char* const kMode[] = {"off", "follow me", "child", "parent"};
    snprintf(v.status, sizeof(v.status), "Mode: %s", kMode[int(c.mode)]);
    if (fam_->problem()[0]) {
      snprintf(v.status2, sizeof(v.status2), "%s", fam_->problem());
      v.status_fg = color::Yellow;
    } else if (fam_->sending()) {
      const uint32_t left = fam_->followLeftS();
      if (left) snprintf(v.status2, sizeof(v.status2), "Sending every %lu s, %lu min left",
                         (unsigned long)fam_->effectiveIntervalS(), (unsigned long)(left / 60 + 1));
      else snprintf(v.status2, sizeof(v.status2), "Sending every %lu s (%lu sent)",
                    (unsigned long)fam_->effectiveIntervalS(), (unsigned long)fam_->sentCount());
    } else if (c.mode == family::Mode::Parent) {
      snprintf(v.status2, sizeof(v.status2), "Max %lu m, alarm after %lu min unheard",
               (unsigned long)c.radius_m, (unsigned long)c.lost_min);
      if (!fam_->watch().ownOk()) snprintf(v.status3, sizeof(v.status3), "No own GPS fix");
    }
    if (!n_) {
      v.add(PanelRow::Info, color::Gray, "No devices heard on the family channel yet");
      snprintf(v.hint, sizeof(v.hint), "Backspace: back");
      return;
    }
    if (sel_ >= n_) sel_ = n_ - 1;
    if (sel_ < top_) top_ = sel_;
    if (sel_ >= top_ + rows) top_ = sel_ - rows + 1;
    const uint32_t now = millis();
    for (int k = top_; k < n_ && k < top_ + rows; ++k) {
      const Item& it = items_[k];
      char nm[24];
      name_(it.node, nm, sizeof(nm));
      char label[40];
      snprintf(label, sizeof(label), "%s %.20s", it.child ? "[x]" : "[ ]", nm);
      char val[40] = "";
      uint16_t fg = color::White;
      if (it.child && it.watch < 0) {
        snprintf(val, sizeof(val), "child (parent mode off)");
        fg = color::Gray;
      } else if (it.child) {
        using St = family::Watch::State;
        const family::Watch::Child& ch = fam_->watch().at(it.watch);
        const uint32_t age = ch.heard ? (now - ch.heard_ms) / 1000 : 0;
        if (!ch.heard) snprintf(val, sizeof(val), "not heard yet");
        else if (ch.dist_m >= 0) snprintf(val, sizeof(val), "%.0f m  %lus", ch.dist_m, (unsigned long)age);
        else snprintf(val, sizeof(val), "%lus ago", (unsigned long)age);
        fg = ch.state == St::Ok ? color::Green : color::Red;
      } else if (it.heard_ms) {
        snprintf(val, sizeof(val), "%lus ago", (unsigned long)((now - it.heard_ms) / 1000));
        fg = color::Gray;
      }
      PanelRow* r = v.add(PanelRow::Item, fg, label, fg);
      if (r) {
        snprintf(r->value, sizeof(r->value), "%s", val);
        r->sel = k == sel_;
      }
    }
    snprintf(v.hint, sizeof(v.hint), "Click: child yes/no   Backspace: back");
  }

  void tapRow(int i) override {
    sel_ = top_ + i;
    toggle();
  }
  void key(char c) override {
    if (c == '\r' || c == '\n') toggle();
    else if (c == 0x08 || c == 0x7F || c == 0x1B) requestClose();
  }
  void stepY(int dir) override {
    sel_ += dir;
    if (sel_ < 0) sel_ = 0;
    if (sel_ >= n_) sel_ = n_ > 0 ? n_ - 1 : 0;
  }
  void click() override { toggle(); }

 private:
  struct Item {
    uint32_t node;
    bool child;
    int watch;          // index in the watch (children)
    uint32_t heard_ms;  // heard on the channel (others)
  };
  void collect() {
    n_ = 0;
    family::Watch& w = fam_->watch();
    for (int i = 0; i < fam_->config().n_children && n_ < kMax; ++i) {
      const uint32_t node = fam_->config().children[i];
      int wi = -1;
      for (int j = 0; j < w.count(); ++j)
        if (w.at(j).node == node) wi = j;
      items_[n_++] = Item{node, true, wi, 0};  // watch = -1 when parent mode is off (listed, not watched)
    }
    for (int i = 0; i < fam_->heardCount() && n_ < kMax; ++i) {
      const FamilyLink::Heard& h = fam_->heardAt(i);
      bool known = false;
      for (int k = 0; k < n_; ++k) known |= items_[k].node == h.node;
      if (!known) items_[n_++] = Item{h.node, false, -1, h.heard_ms};
    }
  }
  void toggle() {
    collect();
    if (sel_ < 0 || sel_ >= n_) return;
    uint32_t list[family::kMaxChildren];
    int n = 0;
    const uint32_t node = items_[sel_].node;
    const bool was = items_[sel_].child;
    for (int i = 0; i < fam_->config().n_children; ++i)
      if (fam_->config().children[i] != node && n < family::kMaxChildren) list[n++] = fam_->config().children[i];
    if (!was && n < family::kMaxChildren) list[n++] = node;
    save_(list, n);
  }

  static constexpr int kMax = family::kMaxChildren + FamilyLink::kHeard;
  FamilyLink* fam_ = nullptr;
  NameFn name_ = nullptr;
  ChildrenFn save_ = nullptr;
  Item items_[kMax] = {};
  int n_ = 0, sel_ = 0, top_ = 0;
  uint32_t last_ms_ = 0;
};

}  // namespace dm
