// SPDX-License-Identifier: MIT
// DualMesh – "Map packs" (the map's menu, shortcut k): the packs in /dualmesh/maps/ with name, zoom
// and size. Clicking a pack = the choices "Go to" and "Delete the pack" (two clicks). Backspace =
// back. New packs are added with the USB drive (Settings > System > SD as USB drive).
// Partially downloaded packs (<file>.part from "Download map packs") are at the bottom and can be deleted (two clicks).
#pragma once
#include <Arduino.h>

#include <dirent.h>
#include <sys/stat.h>

#include <cstdio>
#include <cstring>

#include "map/map_view.h"
#include "map/pmtiles.h"
#include "net/dl.h"
#include "ui/panel.h"

namespace dm {

class MapsUi : public Panel {
 public:
  using GoFn = void (*)(int pack);  // show the pack on the map
  void begin(MapView* m, GoFn go) {
    m_ = m;
    go_ = go;
  }
  const char* title() const override { return "Map packs"; }
  void onOpen() override {
    sel_ = top_ = 0;
    act_ = -1;
    armed_ = false;
    scanParts();
  }
  void view(PanelView& v, int rows) override {
    v.clear();
    const int n = m_ ? m_->packCount() : 0;
    if (act_ >= n && act_ < n + nparts_) {  // partially downloaded file
      const Part& pt = parts_[act_ - n];
      snprintf(v.status, sizeof(v.status), "%.60s", pt.name);
      snprintf(v.status2, sizeof(v.status2), "partial, %lu MB", (unsigned long)(pt.bytes >> 20));
      if (dl::busy()) {
        v.add(PanelRow::Info, color::Gray, "Stop the download first");
      } else {
        PanelRow* b = v.add(PanelRow::Item, color::Red, armed_ ? "Confirm: delete file" : "Delete partial file");
        if (b) {
          b->sel = true;
          b->confirm = armed_;
        }
      }
      snprintf(v.hint, sizeof(v.hint), "Click: choose   Backspace: back");
      return;
    }
    if (act_ >= 0 && act_ < n) {
      const PmTiles* p = m_->pack(act_);
      snprintf(v.status, sizeof(v.status), "%.60s", p->name());
      snprintf(v.status2, sizeof(v.status2), "zoom %u-%u, %lu MB", p->minZoom(), p->maxZoom(),
               (unsigned long)(p->fileSize() / 1048576u));
      PanelRow* a = v.add(PanelRow::Item, color::White, "Go to");
      if (a) a->sel = asel_ == 0;
      PanelRow* b = v.add(PanelRow::Item, color::Red, armed_ ? "Confirm: delete the pack" : "Delete the pack");
      if (b) {
        b->sel = asel_ == 1;
        b->confirm = armed_;
      }
      snprintf(v.hint, sizeof(v.hint), "Click: choose   Backspace: back");
      return;
    }
    snprintf(v.status, sizeof(v.status), "%d map pack(s) in /dualmesh/maps/", n);
    if (!n && !nparts_) {
      v.add(PanelRow::Info, color::Gray, "No map packs.");
      v.add(PanelRow::Info, color::Gray, "Add .pmtiles files via the USB drive");
    }
    if (rows > PanelView::kMaxRows) rows = PanelView::kMaxRows;
    if (sel_ < top_) top_ = sel_;
    if (sel_ >= top_ + rows) top_ = sel_ - rows + 1;
    v.scroll_up = top_ > 0;
    v.scroll_down = top_ + rows < n + nparts_;
    for (int r = 0; r < rows && top_ + r < n + nparts_; ++r) {
      const int i = top_ + r;
      PanelRow* w;
      if (i < n) {
        const PmTiles* p = m_->pack(i);
        w = v.add(PanelRow::Item, color::White, p->name(), color::Gray, "z%u-%u  %lu MB", p->minZoom(),
                  p->maxZoom(), (unsigned long)((p->fileSize() + 524288u) / 1048576u));
      } else {
        const Part& pt = parts_[i - n];
        w = v.add(PanelRow::Item, color::White, pt.name, color::Yellow, "partial, %lu MB",
                  (unsigned long)(pt.bytes >> 20));
      }
      if (w) w->sel = i == sel_;
    }
    snprintf(v.note, sizeof(v.note), "© OpenStreetMap contributors");
    snprintf(v.hint, sizeof(v.hint), "Click: go to or delete   Backspace: back");
  }
  void tapRow(int i) override {
    if (act_ >= 0) {
      if (i == 0 || i == 1) {
        asel_ = i;
        click();
      }
      return;
    }
    if (!m_ || top_ + i >= m_->packCount() + nparts_ || i < 0) return;
    sel_ = top_ + i;
    click();
  }
  void key(char c) override {
    if (c == '\r' || c == '\n') {
      click();
    } else if (c == 0x08 || c == 0x7F || c == 0x1B) {
      if (act_ >= 0) act_ = -1;
      else requestClose();
      armed_ = false;
    }
  }
  void stepY(int dir) override {
    armed_ = false;
    if (act_ >= 0) {
      asel_ = dir > 0 ? 1 : 0;
      return;
    }
    const int n = (m_ ? m_->packCount() : 0) + nparts_;
    sel_ += dir;
    if (sel_ < 0) sel_ = 0;
    if (sel_ >= n) sel_ = n ? n - 1 : 0;
  }
  void click() override {
    if (!m_) return;
    const int n = m_->packCount();
    if (act_ >= n) {  // partially downloaded: delete with two clicks
      if (dl::busy()) return;
      if (!armed_) {
        armed_ = true;
        return;
      }
      if (act_ - n < nparts_) ::remove(parts_[act_ - n].path);
      act_ = -1;
      armed_ = false;
      sel_ = top_ = 0;
      scanParts();
      return;
    }
    if (act_ < 0) {
      if (sel_ < n + nparts_) {
        act_ = sel_;
        asel_ = 0;
        armed_ = false;
      }
      return;
    }
    if (asel_ == 0) {
      if (go_) go_(act_);
    } else if (!armed_) {
      armed_ = true;
    } else {
      m_->removePack(act_);
      act_ = -1;
      armed_ = false;
      sel_ = top_ = 0;
    }
  }
  bool needsRedraw() const override { return true; }

 private:
  struct Part {
    char path[96];
    char name[48];
    uint64_t bytes;
  };
  static constexpr int kParts = 16;

  void scanParts() {
    nparts_ = 0;
    DIR* d = opendir("/sd/dualmesh/maps");
    if (!d) return;
    while (struct dirent* e = readdir(d)) {
      const size_t len = std::strlen(e->d_name);
      if (len < 6 || std::strcmp(e->d_name + len - 5, ".part") != 0 || nparts_ >= kParts) continue;
      Part& p = parts_[nparts_];
      snprintf(p.path, sizeof(p.path), "/sd/dualmesh/maps/%s", e->d_name);
      struct stat st;
      if (stat(p.path, &st) != 0) continue;
      p.bytes = uint64_t(st.st_size);
      snprintf(p.name, sizeof(p.name), "%.*s", int(len - 5), e->d_name);  // without .part
      if (char* dot = std::strstr(p.name, ".pmtiles")) *dot = 0;
      for (char* c = p.name; *c; ++c)
        if (*c == '-' || *c == '_') *c = ' ';
      ++nparts_;
    }
    closedir(d);
  }

  Part parts_[kParts] = {};
  int nparts_ = 0;
  MapView* m_ = nullptr;
  GoFn go_ = nullptr;
  int sel_ = 0, top_ = 0, act_ = -1, asel_ = 0;
  bool armed_ = false;
};

}  // namespace dm
