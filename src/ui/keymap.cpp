// SPDX-License-Identifier: MIT
#include "ui/keymap.h"

#include <cstdio>
#include <cstring>

#include "ui/keyboards_builtin.h"

namespace dm {

// Read buffer for layouts from SD (one at a time; shared by begin and loadSymbols).
static char g_buf[4096];

bool KeyMap::readSd(const char* id, char* buf, int size) {
  char path[96];
  snprintf(path, sizeof(path), "/sd/dualmesh/keyboards/%s.kbd", id);
  FILE* f = fopen(path, "r");
  if (!f) return false;
  const size_t n = fread(buf, 1, size_t(size - 1), f);
  fclose(f);
  buf[n] = 0;
  return n > 0;
}

// Calls add(key, variant, length) for every variant on the "<key>=<variants>" lines of a layout.
template <typename F>
static bool parseLayout(const char* text, F add) {
  const char* p = text;
  bool any = false;
  while (*p) {
    const char* eol = strchr(p, '\n');
    const size_t len = eol ? size_t(eol - p) : strlen(p);
    // "<key>=<variants>": the key is exactly one ASCII character.
    if (len >= 3 && p[1] == '=' && p[0] != '#' && uint8_t(p[0]) >= 32 && uint8_t(p[0]) < 127) {
      const char* v = p + 2;
      const char* end = p + len;
      while (v < end) {
        while (v < end && (*v == ' ' || *v == '\r' || *v == '\t')) ++v;
        const char* s = v;
        while (v < end && *v != ' ' && *v != '\r' && *v != '\t') ++v;
        const size_t n = size_t(v - s);
        if (n == 0 || n > 4) continue;
        any |= add(p[0], s, n);
      }
    }
    p += len + (eol ? 1 : 0);
  }
  return any;
}

// Adds a variant to a list unless it is already there or the list is full.
static bool addVariant(char (*list)[5], uint8_t& count, int max, const char* s, size_t n) {
  for (int i = 0; i < count; ++i)
    if (strlen(list[i]) == n && !memcmp(list[i], s, n)) return false;
  if (count >= max) return false;
  memcpy(list[count], s, n);
  list[count][n] = 0;
  ++count;
  return true;
}

bool KeyMap::loadText(const char* text) {
  return parseLayout(text, [this](char key, const char* s, size_t n) {
    const int k = key - 32;
    return addVariant(var_[k], count_[k], kMaxVariants, s, n);
  });
}

void KeyMap::loadSymbols(bool sd_ok) {
  memset(sym_n_, 0, sizeof(sym_n_));
  const char* text = nullptr;
  if (sd_ok && readSd("symbols", g_buf, sizeof(g_buf))) text = g_buf;
  for (int i = 0; !text && i < kbd::kBuiltinCount; ++i)
    if (!strcmp(kbd::kBuiltin[i].id, "symbols")) text = kbd::kBuiltin[i].text;
  if (!text) return;
  parseLayout(text, [this](char key, const char* s, size_t n) {
    if (key < 'a' || key > 'z') return false;
    const int k = key - 'a';
    return addVariant(sym_[k], sym_n_[k], kMaxSymbols, s, n);
  });
}

int KeyMap::begin(const char* active_csv, bool sd_ok) {
  memset(count_, 0, sizeof(count_));
  summary_[0] = 0;
  loadSymbols(sd_ok);
  int found = 0;
  char ids[96];
  snprintf(ids, sizeof(ids), "%s", active_csv ? active_csv : "");
  char* buf = g_buf;
  for (char* id = strtok(ids, ", "); id; id = strtok(nullptr, ", ")) {
    bool ok = false;
    const char* src = "";
    if (sd_ok && readSd(id, buf, sizeof(g_buf))) {
      ok = loadText(buf);
      src = "SD";
    } else {
      for (int i = 0; i < kbd::kBuiltinCount; ++i)
        if (!strcmp(kbd::kBuiltin[i].id, id)) {
          ok = loadText(kbd::kBuiltin[i].text);
          src = "built-in";
        }
    }
    const size_t n = strlen(summary_);
    snprintf(summary_ + n, sizeof(summary_) - n, "%s%s(%s)", n ? " " : "", id, ok ? src : "MISSING");
    found += ok;
  }
  return found;
}

bool KeyMap::hasBuiltin(const char* id) {
  for (int i = 0; i < kbd::kBuiltinCount; ++i)
    if (!strcmp(kbd::kBuiltin[i].id, id)) return true;
  return false;
}

int KeyMap::variants(char key, const char* out[], int max, bool with_symbols) const {
  if (uint8_t(key) < 32 || uint8_t(key) >= 127) return 0;
  const int k = key - 32;
  int n = 0;
  for (; n < count_[k] && n < max; ++n) out[n] = var_[k][n];
  if (with_symbols && key >= 'a' && key <= 'z')
    for (int i = 0; i < sym_n_[key - 'a'] && n < max; ++i) {
      bool dup = false;
      for (int j = 0; j < n; ++j) dup |= !strcmp(out[j], sym_[key - 'a'][i]);
      if (!dup) out[n++] = sym_[key - 'a'][i];
    }
  return n;
}

int KeyMap::symbols(char letter, const char* out[], int max) const {
  if (letter < 'a' || letter > 'z') return 0;
  const int k = letter - 'a';
  int n = 0;
  for (; n < sym_n_[k] && n < max; ++n) out[n] = sym_[k][n];
  return n;
}

}  // namespace dm
