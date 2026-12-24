// The flags of a screen's squares and of combos as ZQuest offers, numbers and names them, and what a
// combo's type is called.
//
// ZQuest holds flags (mapscr's sflag and secretflag, newcombo's flag, and Flag) as the player does
// (q30_loaded_flag): 2.53's 104 numbers, and in a 2.55 or 3.0 quest all 256 of upstream's, of which only
// 104 and 105 have changed places. What people see is the open quest's own number and name.

#ifndef ZQ_FLAGS_H
#define ZQ_FLAGS_H

#include <string>

struct mapscr;

int zq_flag_number(int flag);               // as the quest's file and upstream's lists number it
int zq_flag_step(int flag, int by);         // the next flag that can be placed (by 1) or the last (-1); goes around
const char *zq_flag_name(int flag);
std::string zq_flag_text(int number);       // upstream's help for one of its flags ("" when it has none)
void zq_flag_help(int flag);                // shows a flag's help

// The flag picker's list in the interfaces of 2.55 and 3.0 and for their quests: "Name (003)", by name
// or by number (Etc > Options). 2.53's list stays as it is for 2.53's quests in 2.53's interface.
bool zq_flags_listed();
void zq_flags_make_list();
const char *zq_flags_list(int index, int *list_size);
int zq_flags_index(int flag);               // where the list has it (0 when it hasn't)
int zq_flags_at(int index);

// A combo's type: combobuf has none for the types 2.53 doesn't know, the quest's own data has.
int zq_combo_type(int combo);
const char *zq_combo_type_name(int combo);
const char *zq_combo_label(int combo);      // "" when it has none

// The tooltips of 2.55's and 3.0's map panel and combo lists.
std::string zq_tip_square(const mapscr &shown, int pos);
std::string zq_tip_ffc(const mapscr &m, int slot);
std::string zq_tip_combo(int combo);

#endif
