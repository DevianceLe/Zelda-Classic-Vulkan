// The parts of the 2.55/3.0 editors that set up a placed script (zq_inst_vars.cpp): its InitD
// values under the names the script gives them, and the values of its exported variables.

#ifndef ZQ_INST_VARS_H
#define ZQ_INST_VARS_H

#include <stdint.h>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zq_compile.h"

// An editor is opening: nothing is remembered of the scripts and values shown before.
void zq_inst_vars_begin();

// What the script in a slot says about itself, read once per opening. NULL: no script there.
const ZqSlotInfo *zq_slot_info_kept(int type, int slot);

// A ZScript number typed the way btn says (ZqExport::btn). True when it changed.
bool zq_script_number(const char *label, int32_t &v, int btn);

// An InitD value of the script in a slot: its field, label and help. what: the label's words before the name the
// script gives it (NULL: "InitD[0]").
bool zq_initd_field(const char *id, int type, int slot, int q, int32_t &v, const char *what = NULL);

// The labels and help the script in a slot gives attributes (24 or 10 of them) and flags take the place of those here;
// one it has no word for stays.
void zq_script_labels(int type, int slot, std::string *attr, std::string *attr_help, int attrs, std::string *flag, std::string *flag_help);

// One of the quest's weapon sprites, sounds, items, enemies and so on, picked by name (typing finds one, by its number too).
// lo, hi: the numbers offered. A number that isn't in the list stays until another is picked. True when it changed.
// ZQN_ITEM_OR_0: items, where 0 means none.
enum ZqNamedList
{
    ZQN_SPRITE, ZQN_SOUND, ZQN_ITEM, ZQN_ENEMY, ZQN_ITEM_OR_0, ZQN_DROPSET, ZQN_COUNTER, ZQN_STRING, ZQN_WEAPON, ZQN_SAVE_MENU,
    ZQN_COMBO_TYPE, ZQN_COMBO_FLAG, ZQN_ITEM_CLASS, ZQN_ENEMY_CLASS, ZQN_MIDI, ZQN_MUSIC, ZQN_BOTTLE
};
bool zq_named_field(const char *label, int list, int &n, int lo, int hi, float width = 0);

// A script's slot, picked by name from those of its type. A slot without a script stays as it is until another is
// picked. True when it changed.
bool zq_script_field(const char *label, int type, int &slot);

// The exported variables of the script in a slot: 'pairs' holds the values set for this placed
// script, six bytes each (a word, the variable's id, and an int), as the records keep them. A
// variable without one has the script's own value. id: tells the placed scripts of an editor
// apart; when its slot changes, the values set for the script that was there are put away (and
// come back with it). True when pairs changed.
bool zq_inst_vars_field(const char *id, int type, int slot, std::vector<byte> &pairs);

// Whether zq_inst_vars_field would show anything.
bool zq_inst_vars_shown(int type, int slot, const std::vector<byte> &pairs);

#endif
