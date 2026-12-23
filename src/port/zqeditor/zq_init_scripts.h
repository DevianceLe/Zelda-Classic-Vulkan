// The parts of init data 2.55 and 3.0 keep in containers of their own (zq_init_scripts.cpp), as the
// init data editor shows them: what each generic script starts with, the InitD and exported
// variables of the global and Hero scripts, and the levels' switch states.

#ifndef ZQ_INIT_SCRIPTS_H
#define ZQ_INIT_SCRIPTS_H

#include <map>
#include <vector>

#include "zq_tape.h"

// What init data holds for one generic script.
struct ZqGenericStart
{
    bool run;                               // runs when a game starts
    unsigned exit, reload, events;          // upstream's GEN_EXSTATE_ and GENSCR_EVENT_ bits
    int32_t initd[8];
    unsigned data_size;                     // its Data array, and the values in it that aren't 0
    std::map<unsigned, int32_t> data;
    std::vector<byte> inst;                 // its exported variables' values (zq_inst_vars.h)

    ZqGenericStart();
    bool operator==(const ZqGenericStart &o) const;
};

typedef std::map<int, ZqGenericStart> ZqGenericStarts;

// An init data tape's generic scripts, by slot (only those with something set), and back: only the
// containers whose contents differ are written again. False: the tape keeps none.
bool zq_generic_starts(const Tape &t, ZqGenericStarts &out);
bool zq_put_generic_starts(Tape &t, const ZqGenericStarts &now);

// The levels' switch states (32 each), only those that aren't 0.
bool zq_level_states(const Tape &t, std::map<int, unsigned> &out);
void zq_put_level_states(Tape &t, const std::map<int, unsigned> &now);

// One global or Hero script's setup: its InitD, and its exported variables' values.
struct ZqScriptStart
{
    std::vector<int32_t> args;
    std::vector<byte> inst;
};

bool zq_script_starts(const Tape &t, bool hero, std::vector<ZqScriptStart> &out);
void zq_put_script_starts(Tape &t, bool hero, const std::vector<ZqScriptStart> &now);

// The init data editor's tabs for them (ImGui), and whether a tape has them. picked: the generic
// script shown.
bool zq_has_generic_tab(const Tape &t);
void zq_generic_tab(Tape &t, int &picked);
bool zq_has_global_tab(const Tape &t);
void zq_global_tab(Tape &t);
bool zq_has_level_states(const Tape &t);
// a level's button (in the Levels tab's table) and the 32 states it opens
void zq_level_states_button(Tape &t, int level);

#endif
