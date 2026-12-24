// The sounds and MIDIs of a 2.55 or 3.0 quest in ZQuest (zq_sounds.cpp): 3.0's quests hold up to 1023 sounds, WAV
// and OGG, and 512 MIDIs, with names of any length. Their numbers start at 1. The windows to edit one, too.

#ifndef ZQ_SOUNDS_H
#define ZQ_SOUNDS_H

#include <stdint.h>
#include <string>

class zctune;

// ---- sounds ----

// Whether the open quest says how many sounds it has (sound format 9 on): they can be added, deleted and moved.
bool zq_sounds_counted();

int zq_sound_count();                   // numbers 1 to this
int zq_sound_limit();                   // how many there can be

std::string zq_sound_name(int id);      // as shown; "" when it has none
std::string zq_sound_own_name(int id);  // as the newer files hold it: "" when only ZQuest's own name for it is shown
void zq_set_sound_name(int id, const std::string &name);

bool zq_sound_empty(int id);
std::string zq_sound_about(int id);     // what matters about it, a line each

// These change the quest (and mark it as changed). 'to' and 'id' can be the number after the last one, for a new one.
bool zq_sound_copy(int to, int from);
bool zq_sound_clear(int id);
bool zq_sound_remove(int id);           // those after it move down
bool zq_sound_swap(int a, int b);
int zq_sounds_clean_up();               // the empty ones deleted; how many there were
bool zq_sounds_default();               // ZQuest's own sounds in place of all. False: this quest's format has 2.53's way
bool zq_sound_load(int id, const char *path, std::string &why);
bool zq_sound_save(int id, const char *path, std::string &why);

// Whether 'id' has the newer window, and that window. True: changed.
bool zq_sound_window_shown();
bool zq_sound_edit(int id);
bool zq_sound_one_file(int id, bool saving);    // asks for the file
uint64_t zq_sound_hash(int id);         // of its samples or its OGG file

// ---- MIDIs ----

int zq_tune_limit();                    // 252, or 512 from MIDI format 5 on
zctune *zq_tune(int i, bool make = false);      // NULL: there is none (make: an empty one, then)
std::string zq_tune_title(int i);
void zq_set_tune_title(int i, const std::string &title);
bool zq_tune_copy(int to, int from);
bool zq_tune_clear(int i);
bool zq_tune_window_shown();
bool zq_tune_edit(int i);
uint64_t zq_tune_hash(int i);

#endif
