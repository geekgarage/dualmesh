// SPDX-License-Identifier: MIT
// Tests for the translation (lib/dualmesh/src/i18n.*) and the location text (geo_text.h).
#include <cstdio>
#include <cstring>

#include "geo_text.h"
#include "i18n.h"

static int fails = 0;

static void expect(const char* src, const char* want, const dm::i18n::Catalog& c) {
  char out[256];
  dm::i18n::setActive(&c);
  const char* got = dm::i18n::tr(src, out, sizeof(out));
  if (std::strcmp(got, want) != 0) {
    std::printf("FAIL: \"%s\" -> \"%s\" (expected \"%s\")\n", src, got, want);
    ++fails;
  }
}

int main() {
  const char* lang =
      "#name: Dansk\n"
      "# comment\n"
      "Channel\tKanal\n"
      "off\tfra\n"
      "on\ttil\n"
      "Sent to %.30s\tSendt til %.30s\n"
      "DM sent to %.26s\tDM sendt til %.26s\n"
      "Zoom %d  %.5f, %.5f%s\tZoom %d  %.5f, %.5f%s\n"
      "  (following)\t  (følger)\n"
      "Share position: %s\tDel position: %s\n"
      "100 %% safe\t100 %% sikkert\n"
      "Two\\nlines\tTo\\nlinjer\n"
      "Clear all saved points (%d)\tRyd alle gemte prikker (%d)\n";
  dm::i18n::Catalog c;
  const int n = c.load(lang, std::strlen(lang));
  if (n != 11 || std::strcmp(c.name(), "Dansk") != 0) {
    std::printf("FAIL: %d entries, name \"%s\"\n", n, c.name());
    ++fails;
  }
  expect("Channel", "Kanal", c);
  expect("Unknown text", "Unknown text", c);
  expect("Sent to Public", "Sendt til Public", c);
  expect("DM sent to Heltec", "DM sendt til Heltec", c);  // more specific than "Sent to"
  expect("Share position: off", "Del position: fra", c);  // the piece is a key itself
  expect("Zoom 12  55.67567, 12.56756  (following)", "Zoom 12  55.67567, 12.56756  (følger)", c);
  expect("100 % safe", "100 % sikkert", c);
  expect("Two\nlines", "To\nlinjer", c);
  expect("Clear all saved points (7)", "Ryd alle gemte prikker (7)", c);
  dm::i18n::setActive(nullptr);
  char out[64];
  if (std::strcmp(dm::i18n::tr("Channel", out, sizeof(out)), "Channel") != 0) {
    std::printf("FAIL: English must be unchanged\n");
    ++fails;
  }

  // The built-in Danish text from src/ui/lang_builtin.h (as the firmware uses it), if the test is
  // run from the repository root or build/.
  const char* const paths[] = {"src/ui/lang_builtin.h", "../src/ui/lang_builtin.h"};
  for (const char* path : paths) {
    FILE* f = std::fopen(path, "rb");
    if (!f) continue;
    static char buf[300000];
    const size_t n = std::fread(buf, 1, sizeof(buf) - 1, f);
    std::fclose(f);
    buf[n] = 0;
    char* s = std::strstr(buf, "kText_da[] = R\"DMLANG(");
    char* e = s ? std::strstr(s, ")DMLANG\"") : nullptr;
    if (!s || !e) {
      std::printf("FAIL: kText_da not found in %s\n", path);
      ++fails;
      break;
    }
    s += std::strlen("kText_da[] = R\"DMLANG(");
    dm::i18n::Catalog da;
    da.load(s, size_t(e - s));
    expect("Zoom 12  55.67567, 12.56756  (following)", "Zoom 12  55.67567, 12.56756  (følger)", da);
    expect("Messages", "Beskeder", da);
    expect("Use MeshCore", "Brug MeshCore", da);
    expect("Sent to Public", "Sendt til Public", da);
    // The USB drive screen: numbers are inserted before the translation.
    expect("The card (3781 MB) shows up as a drive on the PC. Radio and networks are off meanwhile.",
           "Kortet (3781 MB) vises som et drev på PC'en. Radio og net er slukket imens.", da);
    expect("Read 565 KB, written 0 KB", "Læst 565 KB, skrevet 0 KB", da);
    expect(", ERROR reading/writing", ", FEJL ved læsning/skrivning", da);
    expect("RESET", "NULSTIL", da);
    break;
  }

  // Location in text.
  double la, lo;
  char t[64];
  dm::geo::formatLoc(t, sizeof(t), 55.675671, 12.567561);
  if (!dm::geo::parseLoc(t, la, lo) || la < 55.6756 || la > 55.6757 || lo < 12.5675 || lo > 12.5676) {
    std::printf("FAIL: formatLoc/parseLoc \"%s\"\n", t);
    ++fails;
  }
  if (!dm::geo::parseLoc("Meet me here: -33.86880,151.20930 ok", la, lo) || la > -33.8 || lo < 151.2) {
    std::printf("FAIL: parseLoc negative\n");
    ++fails;
  }
  if (dm::geo::parseLoc("Version 1.18.0, build 2.7.14", la, lo) || dm::geo::parseLoc("at 12.30, 14.45", la, lo)) {
    std::printf("FAIL: parseLoc found a location that is not there\n");
    ++fails;
  }
  std::printf(fails ? "test_i18n: %d FAILED\n" : "test_i18n: OK\n", fails);
  return fails ? 1 : 0;
}
