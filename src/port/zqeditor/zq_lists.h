// ZQuest's list windows for 2.55 and 3.0 quests (zq_lists.cpp): items, weapon sprites, enemies, DMaps, sounds and
// MIDIs, with a picture and what matters about each, copy and paste, save and load.

#ifndef ZQ_LISTS_H
#define ZQ_LISTS_H

#include <string>

enum ZqListKind { ZQL_ITEMS, ZQL_SPRITES, ZQL_ENEMIES, ZQL_DMAPS, ZQL_SOUNDS, ZQL_MIDIS, ZQL_KINDS };

// What a list window returns when "(None)" was picked, and when nothing was (Cancel).
const int ZQL_NONE = -2;
const int ZQL_CANCEL = -1;

// Whether this kind has its window: a 2.55 or 3.0 quest is open, and the interface shown is one of theirs.
bool zq_list_shown(int kind);

// The window to edit them in (Quest > Items and so on). False: 2.53's list is to be shown.
bool zq_list_edit(int kind);

// Picks one, from 'start' on (ZQL_NONE: "(None)"). most: only numbers below it are offered (0: all).
int zq_list_pick(int kind, const char *title, int start, bool with_none, int most = 0);

// An item's name, also one past 255.
std::string zq_item_name(int i);

// The window of one weapon sprite. True: changed.
bool zq_edit_sprite(int i);

#endif
