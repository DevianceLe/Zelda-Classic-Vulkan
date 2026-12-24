// ZQuest's hotkeys under a 2.55 or 3.0 interface (zq_hotkeys.cpp): every key of the main screen is one of
// that build's commands (zq_hotkeys_data.h), with two keys each that the user can change in Etc >
// Hotkeys..., and the eight favourite commands can be any of them. Under an older interface nothing
// here is on: the keys and favourites are 2.53's.
#pragma once

#include <stdio.h>
#include <string>

// A key's name as the config file and the interface profiles write it ("Ctrl+Shift+Z", "PgUp",
// "MouseBack"): its scancode (a mouse button is KEY_MAX + 3 and up, as in 3.0) and KB_*_FLAG modifiers.
bool zq_key_parse(const char *name, int &scancode, int &mods);
std::string zq_key_text(int scancode, int mods);        // that name
std::string zq_key_shown(int scancode, int mods);       // as the windows show it ("Ctrl+Page Up")

// The interface shown is this build's (gen as zq_ui_profile::gen, order its place in the catalog).
void zq_hotkeys_show_build(int gen, const char *build, long order);
bool zq_hotkeys_on();
// A key on the main screen: what its command answered (D_O_K when the key has none).
int zq_hotkeys_key(int scancode, int mods);
// Once a pass of the main loop: the mouse's middle button and up.
void zq_hotkeys_poll();

// Favourite command number slot (0 on). false: it is 2.53's (an older interface, or none chosen yet).
bool zq_favorite_look(int slot, const char **name, int *flags);
enum { zqfavRUN, zqfavCHOOSE, zqfavCLEAR, zqfavINFO };
void zq_favorite_click(int slot, int what);
void zq_favorites_clear();
bool zq_favorite_tip(int slot, std::string &text);          // its name, what it does, its hotkey

int zq_hotkeys_test(FILE *out);         // -qst-hotkeys-test
