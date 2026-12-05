// SPDX-License-Identifier: MIT
// DualMesh – the user interface language (the "language" setting under System). English is the
// source language; the other languages are built in (lang/*.txt -> src/ui/lang_builtin.h,
// tools/gen_lang.py) or put on the SD card as /dualmesh/lang/<id>.txt (same format; takes
// precedence over a built-in one with the same id).
#pragma once

namespace dm {
namespace lang {

void begin(bool sd_mounted);     // finds the languages (built-in + SD)
int count();                     // 0 = English
const char* nameAt(int i);       // display name ("English", "Dansk", ...)
// Selects the language by name or id (empty/unknown = English). Applies to all drawing from now on.
void apply(const char* name_or_id);
// Is the language built into the firmware (English or lang/<id>.txt at build time)?
bool hasBuiltin(const char* id);
// The active language's id ("da", ...); "" for English. Chooses the keyboard's special characters.
const char* activeId();

}  // namespace lang
}  // namespace dm
