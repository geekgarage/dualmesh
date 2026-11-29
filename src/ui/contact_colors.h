// SPDX-License-Identifier: MIT
// DualMesh – a color per contact (the user's wish 15 Nov 2026), so senders are easy
// to tell apart in Chat, and so a new identity shows: the color is derived from the contact's public
// key (first 6 bytes), not from the name. The user can choose another color per contact
// (Settings > Messages > Contact colors); the choice is saved in /sd/dualmesh/meshcore/colors.txt
// ("key-hex<TAB>color" per line).
// Channel messages only have the sender's name: the color is found via the contact with that name.
// If several contacts have the same name (e.g. after a new identity), the sender is marked with '!'.
#pragma once
#include <cstdint>

namespace dm {

class McNode;

namespace ccolor {

constexpr int kCount = 13;
uint16_t rgb(int idx);
const char* name(int idx);

void load(bool sd);
// Color for a key (6 bytes is enough): the user's choice or automatic.
int forKey(const uint8_t* pub6);
int autoFor(const uint8_t* pub6);
bool custom(const uint8_t* pub6);
void set(const uint8_t* pub6, int idx);  // -1 = automatic again
// Color from a name (channel messages). dup = several contacts with that name; known = found.
int forName(const char* name, bool* dup, bool* known);
// The name lookup is built from the contacts (call regularly, e.g. every 10 s).
void refresh(McNode* node);
// Counter that increases when a color may have changed (new name lookup or choice).
uint32_t generation();

}  // namespace ccolor
}  // namespace dm
