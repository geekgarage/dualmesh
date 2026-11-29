// SPDX-License-Identifier: MIT
#include "storage/nvs_tool.h"

#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <nvs.h>
#include <nvs_flash.h>

#include <cstdio>
#include <cctype>
#include <cstring>

#include "storage/sd_log.h"

namespace dm {
namespace nvstool {

namespace {
Kind kindOf(const char* ns) {
  if (!strcmp(ns, "bt_config.conf") || !strcmp(ns, "nimble_bond")) return Bluetooth;
  if (!strcmp(ns, "nvs.net80211")) return Wifi;
  if (!strcmp(ns, "phy")) return Phy;
  return Other;
}
}  // namespace

bool stats(Stats& out) {
  nvs_stats_t st;
  if (nvs_get_stats(nullptr, &st) != ESP_OK) return false;
  out.used = st.used_entries;
  out.free = st.free_entries;
  out.total = st.total_entries;
  out.namespaces = st.namespace_count;
  return true;
}

int list(Ns* out, int max) {
  int n = 0;
  nvs_iterator_t it = nvs_entry_find(NVS_DEFAULT_PART_NAME, nullptr, NVS_TYPE_ANY);
  while (it) {
    nvs_entry_info_t info;
    nvs_entry_info(it, &info);
    int k = 0;
    while (k < n && strcmp(out[k].name, info.namespace_name) != 0) ++k;
    if (k == n && n < max) {
      snprintf(out[n].name, sizeof(out[n].name), "%s", info.namespace_name);
      out[n].entries = 0;
      out[n].kind = kindOf(info.namespace_name);
      ++n;
    }
    if (k < n) ++out[k].entries;
    it = nvs_entry_next(it);
  }
  return n;
}

const char* kindText(Kind k) {
  switch (k) {
    case Bluetooth: return "Bluetooth";
    case Wifi: return "WiFi";
    case Phy: return "radio-kal.";
    default: return "other fw";
  }
}

bool eraseNamespace(const char* ns) {
  nvs_handle_t h;
  if (nvs_open(ns, NVS_READWRITE, &h) != ESP_OK) return false;
  const bool ok = nvs_erase_all(h) == ESP_OK && nvs_commit(h) == ESP_OK;
  nvs_close(h);
  DLOG.printf("[NVS] namespace \"%s\" cleared by the user: %s\n", ns, ok ? "OK" : "ERROR");
  return ok;
}

bool eraseAll() {
  nvs_flash_deinit();
  const esp_err_t e = nvs_flash_erase();
  nvs_flash_init();
  DLOG.printf("[NVS] ALL of the internal NVS cleared by the user: %s\n", e == ESP_OK ? "OK" : esp_err_to_name(e));
  return e == ESP_OK;
}

const Launcher& launcher() {
  static Launcher l;
  static bool done = false;
  if (done) return l;
  done = true;
  const esp_partition_t* run = esp_ota_get_running_partition();
  if (run) snprintf(l.running, sizeof(l.running), "%s", run->label);
  esp_app_desc_t self{};
  if (run) esp_ota_get_partition_description(run, &self);
  // Another app in a factory or test partition (bmorcelli's Launcher is in app0 with
  // subtype test, measured 23 Nov 2026), or an app with "launch" in its name in another app
  // partition, counts as a launcher. The project name cannot be used to tell them apart: all
  // Arduino-built apps (also Launcher, and DualMesh before 0.1.9) are called "arduino-lib-builder";
  // since 0.1.9 DualMesh writes its own name (tools/app_desc.py). An old DualMesh in the other OTA
  // partition (app0/app1) does not count.
  esp_partition_iterator_t it = esp_partition_find(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, nullptr);
  for (; it && !l.found; it = esp_partition_next(it)) {
    const esp_partition_t* p = esp_partition_get(it);
    esp_app_desc_t d{};
    if (p == run || esp_ota_get_partition_description(p, &d) != ESP_OK) continue;
    char low[33];
    snprintf(low, sizeof(low), "%s", d.project_name);
    for (char* c = low; *c; ++c) *c = char(tolower(*c));
    const bool special = p->subtype == ESP_PARTITION_SUBTYPE_APP_FACTORY || p->subtype == ESP_PARTITION_SUBTYPE_APP_TEST;
    if (special || strstr(low, "launch")) {
      l.found = true;
      const bool generic = !strcmp(d.project_name, self.project_name) || strstr(low, "arduino");
      snprintf(l.name, sizeof(l.name), "%s", generic ? p->label : d.project_name);
    }
  }
  if (it) esp_partition_iterator_release(it);
  // If we run from a partition that is not our own table's app0/app1 (e.g. "dualme", as
  // Launcher calls it), a launcher has put us there.
  if (!l.found && run && strcmp(run->label, "app0") && strcmp(run->label, "app1")) {
    l.found = true;
    snprintf(l.name, sizeof(l.name), "launcher");
  }
  return l;
}

}  // namespace nvstool
}  // namespace dm
