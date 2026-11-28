// SPDX-License-Identifier: MIT
// DualMesh – translation of the user interface. English is the source language: the English texts in
// the code are the keys, and a language file (one per language) has lines "English<TAB>translation".
// Translation happens when the text is drawn, so the code does not change for each new language.
//
// Placeholders: printf fields in the key (%s, %d, %.30s, %lu, ...) match anything, and the same
// fields in the translation (in the same order) get the captured text inserted. "Sent to %.30s" /
// "Sendt til %s" thus translates "Sent to Public" to "Sendt til Public". A captured piece that is
// a whole key itself (e.g. "off") is translated too. Without a match the English text is shown.
//
// File format: UTF-8, one entry per line, TAB between English and the translation, "\n" = newline,
// "\t" = tab, lines starting with '#' are comments. The first line may be
// "#name: Dansk" (the name in the language menu). Hardware-independent (tested on a PC).
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {
namespace i18n {

class Catalog {
 public:
  ~Catalog() { reset(); }
  // Loads a language file (the text is copied). Returns the number of entries.
  int load(const char* text, size_t len);
  void reset();
  int size() const { return n_; }
  const char* name() const { return name_; }
  // Translates src into out. false = no translation (out = src).
  bool translate(const char* src, char* out, size_t n) const;

 private:
  struct Entry {
    const char* key;   // English (with printf fields)
    const char* val;   // translation
    uint32_t hash;     // only for keys without fields
    uint16_t lit;      // number of fixed characters in the key (more = more specific)
    bool pattern;      // har printf-felter
  };
  const Entry* exact(const char* s) const;
  bool matchEntry(const Entry& e, const char* s, const char** cap, size_t* caplen, int& ncap) const;
  char* buf_ = nullptr;
  Entry* e_ = nullptr;
  int n_ = 0;
  uint32_t* idx_ = nullptr;  // open hash table of keys without fields (index + 1)
  int idx_cap_ = 0;
  char name_[32] = "";
};

// The active language (nullptr = English). tr() is used by the drawing code.
void setActive(const Catalog* c);
const Catalog* active();
// Translates into out (at most n bytes incl. 0) and returns out, or src itself if English/unknown.
const char* tr(const char* src, char* out, size_t n);

}  // namespace i18n
}  // namespace dm
