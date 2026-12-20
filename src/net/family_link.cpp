// SPDX-License-Identifier: MIT
#include "net/family_link.h"

#include <Arduino.h>

#include <cstdio>
#include <cstring>

#include "storage/sd_log.h"
#include "util/wall_clock.h"

namespace dm {

using family::Mode;
using family::Report;
using family::Role;

void FamilyLink::configure(const Config& c) {
  const bool follow_started = c.mode == Mode::Follow && cfg_.mode != Mode::Follow;
  cfg_ = c;
  family::Watch::Config wc;
  wc.radius_m = c.radius_m;
  wc.lost_ms = c.lost_min * 60000u;
  watch_.setConfig(wc);
  watch_.setChildren(c.mode == Mode::Parent ? c.children : nullptr, c.mode == Mode::Parent ? c.n_children : 0,
                     millis());
  if (follow_started) follow_end_ms_ = (millis() + c.follow_min * 60000u) | 1;
  if (c.mode != Mode::Follow) follow_end_ms_ = 0;
  next_ms_ = millis() + 5000;  // the first report soon after a change
  resolve();
  DLOG.printf("[FAMILY] mode %s, channel %s, every %lu s%s\n",
              c.mode == Mode::Off ? "off" : c.mode == Mode::Follow ? "follow me" : c.mode == Mode::Child ? "child" : "parent",
              c.channel[0] ? "set" : "not set", (unsigned long)c.interval_s, problem_[0] ? " - " : "");
  if (problem_[0]) DLOG.printf("[FAMILY] %s\n", problem_);
}

// Finds the family channel on both networks; at least one must have it.
void FamilyLink::resolve() {
  mc_idx_ = cfg_.channel[0] && h_.mc_channel ? h_.mc_channel(cfg_.channel) : -1;
  mt_idx_ = cfg_.channel[0] && h_.mt_channel ? h_.mt_channel(cfg_.channel) : -1;
  if (cfg_.mode == Mode::Off) problem_ = "";
  else if (!cfg_.channel[0]) problem_ = "No family channel set";
  else if (mc_idx_ < 0 && mt_idx_ < 0) problem_ = "The family channel is not a private channel on either network";
  else problem_ = "";
}

bool FamilyLink::sending() const {
  return (cfg_.mode == Mode::Follow || cfg_.mode == Mode::Child) && (mc_idx_ >= 0 || mt_idx_ >= 0);
}

uint32_t FamilyLink::followLeftS() const {
  if (cfg_.mode != Mode::Follow || !follow_end_ms_) return 0;
  const int32_t left = int32_t(follow_end_ms_ - millis());
  return left > 0 ? uint32_t(left) / 1000 : 0;
}

void FamilyLink::tick(uint32_t now) {
  if (cfg_.mode == Mode::Off) return;
  if (cfg_.mode == Mode::Follow && follow_end_ms_ && int32_t(now - follow_end_ms_) >= 0) {
    DLOG.println("[FAMILY] follow me ended");
    follow_end_ms_ = 0;
    if (h_.follow_ended) h_.follow_ended();
    return;
  }
  if (cfg_.mode == Mode::Parent) {
    int32_t la, lo, alt;
    uint16_t acc;
    const bool ok = h_.own_pos && h_.own_pos(la, lo, alt, acc);
    watch_.setOwn(ok, la, lo, acc);
    const int a = watch_.tick(now);
    if (a >= 0 && h_.alarm) h_.alarm(a);
    return;
  }
  if (!sending() || int32_t(now - next_ms_) < 0) return;
  sendNow(now);
}

void FamilyLink::sendNow(uint32_t now) {
  // The interval, stretched to keep one report under 10 % airtime on the networks it uses.
  uint32_t air = 0;
  if (mc_idx_ >= 0 && h_.mc_airtime_ms) air += h_.mc_airtime_ms();
  if (mt_idx_ >= 0 && h_.mt_airtime_ms) air += h_.mt_airtime_ms();
  eff_interval_s_ = cfg_.interval_s;
  if (air * 10 / 1000 + 1 > eff_interval_s_) eff_interval_s_ = air * 10 / 1000 + 1;
  next_ms_ = now + eff_interval_s_ * 1000u;
  int32_t la, lo, alt;
  uint16_t acc;
  if (!h_.own_pos || !h_.own_pos(la, lo, alt, acc)) {
    DLOG.dbgln("[FAMILY] no GPS fix - nothing sent");
    next_ms_ = now + 10000;  // try again soon
    return;
  }
  Report r;
  r.role = cfg_.mode == Mode::Child ? Role::Child : Role::Follow;
  r.lat_e7 = la;
  r.lon_e7 = lo;
  r.acc_m = acc;
  const int b = h_.battery ? h_.battery() : -1;
  r.batt = b < 0 ? 0xFF : uint8_t(b);
  r.seq = ++seq_ ? seq_ : ++seq_;
  r.ts = wallclock::now();
  if (h_.name) h_.name(r.name, sizeof(r.name));
  r.node = h_.own_node ? h_.own_node() : 0;
  if (!r.node) return;
  bool mc_ok = false, mt_ok = false;
  if (mc_idx_ >= 0 && h_.mc_send) {
    uint8_t buf[family::kMcPayloadMax];
    const size_t n = family::encodeMc(r, buf, sizeof(buf));
    mc_ok = n && h_.mc_send(mc_idx_, buf, int(n));
  }
  if (mt_idx_ >= 0 && h_.mt_send) mt_ok = h_.mt_send(mt_idx_, la, lo, alt);
  ++sent_;
  DLOG.dbg("[FAMILY] position sent (MC %s, MT %s), next in %lu s\n", mc_idx_ < 0 ? "-" : mc_ok ? "OK" : "ERROR",
           mt_idx_ < 0 ? "-" : mt_ok ? "OK" : "ERROR", (unsigned long)eff_interval_s_);
}

void FamilyLink::addHeard(const Report& r, uint32_t now) {
  int slot = -1, oldest = 0;
  for (int i = 0; i < n_heard_; ++i) {
    if (heard_[i].node == r.node) slot = i;
    if (heard_[i].heard_ms < heard_[oldest].heard_ms) oldest = i;
  }
  if (slot < 0) slot = n_heard_ < kHeard ? n_heard_++ : oldest;
  Heard& h = heard_[slot];
  h.node = r.node;
  if (r.name[0]) snprintf(h.name, sizeof(h.name), "%s", r.name);
  h.lat_e7 = r.lat_e7;
  h.lon_e7 = r.lon_e7;
  h.heard_ms = now ? now : 1;
  h.role = r.role;
}

void FamilyLink::onMcData(int idx, uint16_t type, const uint8_t* data, size_t len) {
  if (cfg_.mode == Mode::Off || idx < 0 || idx != mc_idx_ || type != family::kMcDataType) return;
  Report r;
  if (!family::decodeMc(data, len, r)) return;
  const uint32_t now = millis();
  addHeard(r, now);
  const bool child = watch_.report(r, now);
  DLOG.dbg("[FAMILY] MC report from !%08lx (%s)%s\n", (unsigned long)r.node,
           r.role == Role::Child ? "child" : r.role == Role::Parent ? "parent" : "follow me", child ? " - child" : "");
}

void FamilyLink::onMtPosition(uint32_t from, int chan, int32_t la, int32_t lo, const char* name) {
  if (cfg_.mode == Mode::Off || chan < 0 || chan != mt_idx_) return;
  Report r;
  r.node = from;
  r.lat_e7 = la;
  r.lon_e7 = lo;
  r.batt = 0xFF;
  r.seq = 0;  // a Meshtastic Position carries no family seq: always taken
  if (name) snprintf(r.name, sizeof(r.name), "%s", name);
  r.role = watch_.isChild(from) ? Role::Child : Role::Follow;
  const uint32_t now = millis();
  addHeard(r, now);
  const bool child = watch_.report(r, now);
  DLOG.dbg("[FAMILY] MT position from !%08lx%s\n", (unsigned long)from, child ? " - child" : "");
}

}  // namespace dm
