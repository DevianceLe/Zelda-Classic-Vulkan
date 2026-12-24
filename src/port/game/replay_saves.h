// replay_saves.h - between session_replay.cpp and title.cpp: a saved game as bytes, and a slot lent to a replay.

#ifndef ZC_REPLAY_SAVES_H
#define ZC_REPLAY_SAVES_H

#include <vector>

bool zc_save_slot_write(int slot, std::vector<unsigned char> &to);          // as the save file has it
// The slot holds this saved game (its quest elsewhere if 'quest' isn't empty) and is the current one, until
// the player's own comes back.
bool zc_save_slot_borrow(int slot, const std::vector<unsigned char> &from, const char *quest);
void zc_save_slot_return();

void zc_session_take_over();                                                // session_replay.cpp

#endif
