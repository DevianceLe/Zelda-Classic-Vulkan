// A combo trigger in words (zq_trigger_text.h): for the combo editor's Summary and Warnings and for the
// Combo Triggers window. What each setting does is 3.0's (its combo.cpp and combo trigger editor); the
// clipboard form is the JSON its editor copies: an object with the fields that differ from a new
// trigger's, flags as hex digits (the low digit of a byte first), decimal numbers as text.

#include "precompiled.h" //always first

#include <allegro.h>

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_misc.h"
#include "q30_triggers.h"
#include "zq_combo_names.h"
#include "zq_compile.h"
#include "zq_item_names.h"
#include "zq_q255.h"
#include "zq_q255_store.h"
#include "zq_sounds.h"
#include "zq_trigger_text.h"

bool zq255_has_music_objects();
std::string zq_music_label(int n);

const int ZQ_TRIGGER_FIRST_COUNTER = -17;

namespace
{

const char MARK_NAME = '\x01', MARK_NUMBER = '\x03', MARK_END = '\x02', MARK_INTO = '\x04';

std::string num(int n)
{
    char b[24];
    snprintf(b, sizeof(b), "%d", n);
    return b;
}

// (up to 32 bits without a sign; lp64.h makes 'long' an int, so no printf here)
std::string wide(int64_t n)
{
    std::string s;
    uint64_t a = n < 0 ? 0 - (uint64_t)n : (uint64_t)n;

    do
        s.insert(s.begin(), (char)('0' + a % 10));
    while(a /= 10);

    return n < 0 ? "-" + s : s;
}

std::string hex2(int n)
{
    char b[24];
    snprintf(b, sizeof(b), "0x%02X", (unsigned)n);
    return b;
}

// A script number (10000 = 1) without needless digits.
std::string decimal(int n)
{
    char b[40];
    const unsigned a = n < 0 ? 0u - (unsigned)n : (unsigned)n;
    snprintf(b, sizeof(b), "%s%u.%04u", n < 0 ? "-" : "", a / 10000, a % 10000);
    std::string s = b;

    while(s[s.size() - 1] == '0')
        s.resize(s.size() - 1);

    if(s[s.size() - 1] == '.')
        s.resize(s.size() - 1);

    return s;
}

std::string join(const std::vector<std::string> &v, const char *between = ", ")
{
    std::string s;

    for(size_t i = 0; i < v.size(); ++i)
        s += (i ? between : "") + v[i];

    return s;
}

const char *dir_name(int d)
{
    static const char *const names[8] = { "up", "down", "left", "right", "up-left", "up-right", "down-left", "down-right" };
    return d >= 0 && d < 8 ? names[d] : "?";
}

struct FlagName
{
    int flag;
    const char *name;
};

const FlagName g_player_weapons[] =
{
    { Q30TF_SWORD, "sword" }, { Q30TF_SWORDBEAM, "sword beam" }, { Q30TF_BRANG, "boomerang" }, { Q30TF_BOMB, "bomb blast" },
    { Q30TF_SBOMB, "super bomb blast" }, { Q30TF_LITBOMB, "placed bomb" }, { Q30TF_LITSBOMB, "placed super bomb" },
    { Q30TF_ARROW, "arrow" }, { Q30TF_FIRE, "fire" }, { Q30TF_WHISTLE, "whistle" }, { Q30TF_BAIT, "bait" },
    { Q30TF_WAND, "wand" }, { Q30TF_MAGIC, "magic" }, { Q30TF_WIND, "wind" }, { Q30TF_REFMAGIC, "reflected magic" },
    { Q30TF_REFFIREBALL, "reflected fireball" }, { Q30TF_REFROCK, "reflected rock" }, { Q30TF_LWREFARROW, "reflected arrow" },
    { Q30TF_LWREFFIRE, "reflected fire" }, { Q30TF_LWREFFIRE2, "reflected fire 2" }, { Q30TF_HAMMER, "hammer" },
    { Q30TF_HOOKSHOT, "hookshot" }, { Q30TF_SPARKLE, "sparkle" }, { Q30TF_BYRNA, "Cane of Byrna" },
    { Q30TF_REFBEAM, "reflected sword beam" }, { Q30TF_STOMP, "stomp boots" }, { Q30TF_THROWN, "thrown object" },
    { Q30TF_QUAKESTUN, "quake hammer" }, { Q30TF_SQUAKESTUN, "super quake hammer" }, { Q30TF_SCRIPT01, "custom weapon 1" },
    { Q30TF_SCRIPT02, "custom weapon 2" }, { Q30TF_SCRIPT03, "custom weapon 3" }, { Q30TF_SCRIPT04, "custom weapon 4" },
    { Q30TF_SCRIPT05, "custom weapon 5" }, { Q30TF_SCRIPT06, "custom weapon 6" }, { Q30TF_SCRIPT07, "custom weapon 7" },
    { Q30TF_SCRIPT08, "custom weapon 8" }, { Q30TF_SCRIPT09, "custom weapon 9" }, { Q30TF_SCRIPT10, "custom weapon 10" }
};

const FlagName g_enemy_weapons[] =
{
    { Q30TF_EWFIREBALL, "fireball" }, { Q30TF_EWARROW, "arrow" }, { Q30TF_EWBRANG, "boomerang" }, { Q30TF_EWSWORD, "sword" },
    { Q30TF_EWROCK, "rock" }, { Q30TF_EWMAGIC, "magic" }, { Q30TF_EWBBLAST, "bomb blast" }, { Q30TF_EWSBBLAST, "super bomb blast" },
    { Q30TF_EWLITBOMB, "bomb" }, { Q30TF_EWLITSBOMB, "super bomb" }, { Q30TF_EWFIRETRAIL, "fire trail" },
    { Q30TF_EWFLAME, "flame" }, { Q30TF_EWWIND, "wind" }, { Q30TF_EWFLAME2, "flame 2" }, { Q30TF_EWSCRIPT01, "custom weapon 1" },
    { Q30TF_EWSCRIPT02, "custom weapon 2" }, { Q30TF_EWSCRIPT03, "custom weapon 3" }, { Q30TF_EWSCRIPT04, "custom weapon 4" },
    { Q30TF_EWSCRIPT05, "custom weapon 5" }, { Q30TF_EWSCRIPT06, "custom weapon 6" }, { Q30TF_EWSCRIPT07, "custom weapon 7" },
    { Q30TF_EWSCRIPT08, "custom weapon 8" }, { Q30TF_EWSCRIPT09, "custom weapon 9" }, { Q30TF_EWSCRIPT10, "custom weapon 10" }
};

const FlagName g_burning[] =
{
    { Q30TF_ANYFIRE, "normal fire" }, { Q30TF_STRONGFIRE, "strong fire" }, { Q30TF_MAGICFIRE, "magic fire" },
    { Q30TF_DIVINEFIRE, "divine fire" }
};

// Causes that fire the trigger every frame for as long as they hold.
const FlagName g_every_frame[] =
{
    { Q30TF_AUTOMATIC, "Always" }, { Q30TF_STEP, "Stepped on" }, { Q30TF_STEPSENS, "Stepped on (by any part)" },
    { Q30TF_SWIMTRIG, "Swum over" }, { Q30TF_SWIMSENSTRIG, "Swum over (by any part)" }, { Q30TF_DIVETRIG, "Dived on" },
    { Q30TF_DIVESENSTRIG, "Dived on (by any part)" }, { Q30TF_ENEMIESKILLED, "All enemies are gone" },
    { Q30TF_TGROUP_LESS, "Trigger group less" }, { Q30TF_TGROUP_GREATER, "Trigger group greater" },
    { Q30TF_LIGHTON, "Lit by a beam" }, { Q30TF_LIGHTOFF, "Not lit by a beam" }, { Q30TF_LENSON, "The lens is on" },
    { Q30TF_LENSOFF, "The lens is off" }
};

template<size_t N> int count_of(const FlagName (&)[N]) { return (int)N; }

std::vector<std::string> set_names(const Q30Bits &f, const FlagName *list, int n)
{
    std::vector<std::string> v;

    for(int i = 0; i < n; ++i)
        if(f.get(list[i].flag))
            v.push_back(list[i].name);

    return v;
}

bool any_of(const Q30Bits &f, const FlagName *list, int n)
{
    for(int i = 0; i < n; ++i)
        if(f.get(list[i].flag))
            return true;

    return false;
}

bool weapon_cause(const Q30Bits &f)
{
    return any_of(f, g_player_weapons, count_of(g_player_weapons)) || any_of(f, g_enemy_weapons, count_of(g_enemy_weapons)) ||
           any_of(f, g_burning, count_of(g_burning));
}

void unset(Q30Bits &f, int bit)
{
    if((size_t)bit / 8 < f.v.size())
        f.v[bit / 8] &= (byte)~(1 << (bit % 8));
}

// "Player X is at least 16", from the flags for >= and <= ("" when neither is set).
std::string compared(const Q30Bits &f, int ge, int le, const char *what, int value, bool relative)
{
    const bool g = f.get(ge), l = f.get(le);

    if(!g && !l)
        return "";

    return std::string(what) + (g && l ? " is " : g ? " is at least " : " is at most ") + decimal(value) +
           (relative ? " (from this combo)" : "");
}

// What 'ComboType Effects' does for a combo of this type; NULL: nothing.
const char *type_effect(const Q30Combo &c)
{
    switch(c.type)
    {
    case cSCRIPT1: case cSCRIPT2: case cSCRIPT3: case cSCRIPT4: case cSCRIPT5:
    case Q30C_SCRIPT6: case Q30C_SCRIPT7: case Q30C_SCRIPT8: case Q30C_SCRIPT9: case Q30C_SCRIPT10:
    case Q30C_TRIGGERGENERIC: return "Do what the combo's own flags and attributes say";
    case Q30C_STEPSFX: return "Play the step sound and make its weapon";
    case Q30C_CUTSCENEEFFECT:
        return c.attributes[8] / 10000 == 1 ? "Walk the player" : c.attributes[8] / 10000 == 2 ? "Move the camera" : NULL;
    case Q30C_CUTSCENETRIG: return (c.usrflags & 1) ? "End cutscene mode" : "Start cutscene mode";
    case Q30C_CSWITCH: return "Toggle the switch";
    case Q30C_CSWITCHBLOCK: return "Toggle the switch block";
    case Q30C_SIGNPOST: return "Show the sign's string";
    case cSLASH: case cSLASHITEM: case cBUSH: case cFLOWERS: case cTALLGRASS: case cTALLGRASSNEXT: case cSLASHNEXT:
    case cSLASHNEXTITEM: case cBUSHNEXT: case cSLASHTOUCHY: case cSLASHITEMTOUCHY: case cBUSHTOUCHY: case cFLOWERSTOUCHY:
    case cTALLGRASSTOUCHY: case cSLASHNEXTTOUCHY: case cSLASHNEXTITEMTOUCHY: case cBUSHNEXTTOUCHY: return "Cut the combo";
    case cSTEP: case cSTEPSAME: case cSTEPALL: return "Act as when stepped on";
    case cSTAIR: case cSTAIRB: case cSTAIRC: case cSTAIRD: case cSTAIRR: case cSWIMWARP: case cSWIMWARPB: case cSWIMWARPC:
    case cSWIMWARPD: case cDIVEWARP: case cDIVEWARPB: case cDIVEWARPC: case cDIVEWARPD: case cPIT: case cPITB: case cPITC:
    case cPITD: case cPITR: case cAWARPA: case cAWARPB: case cAWARPC: case cAWARPD: case cAWARPR: case cSWARPA: case cSWARPB:
    case cSWARPC: case cSWARPD: case cSWARPR: return "Warp the player";
    case cCHEST: return "Open the chest";
    case cLOCKEDCHEST: case cBOSSCHEST: return "Open the chest, if there's a key for it";
    case cLOCKBLOCK: case cBOSSLOCKBLOCK: return "Open the block, if there's a key for it";
    case cARMOS: return "Wake the statue";
    case cBSGRAVE: case cGRAVE: return "Bring out the grave's enemy";
    case cDAMAGE1: case cDAMAGE2: case cDAMAGE3: case cDAMAGE4: case cDAMAGE5: case cDAMAGE6: case cDAMAGE7:
        return "Hurt the player";
    case Q30C_SWITCHHOOK: return "Trade places with the player";
    case Q30C_SHOOTER: return "Fire a shot";
    case cSAVE: case cSAVE2: return "Bring up the save menu";
    case cSPINTILE1: return "Set the spinning tile flying";
    }

    return NULL;
}

// A generic combo's effects, or a script combo's with its Engine flag.
bool generic_effects(const Q30Combo &c)
{
    if(c.type == Q30C_TRIGGERGENERIC)
        return true;

    return ((c.type >= cSCRIPT1 && c.type <= cSCRIPT5) || (c.type >= Q30C_SCRIPT6 && c.type <= Q30C_SCRIPT10)) &&
           (c.usrflags & 0x100);
}

struct Writer
{
    ZqTriggerText &o;
    explicit Writer(ZqTriggerText &out) : o(out) {}

    // Notes a use and gives its number.
    int use(int kind, int id, bool writes, bool reads)
    {
        for(size_t i = 0; i < o.uses.size(); ++i)
            if(o.uses[i].kind == kind && o.uses[i].id == id)
            {
                o.uses[i].writes |= writes;
                o.uses[i].reads |= reads;
                return (int)i;
            }

        ZqTriggerUse u;
        u.kind = kind;
        u.id = id;
        u.writes = writes;
        u.reads = reads;
        o.uses.push_back(u);
        return (int)o.uses.size() - 1;
    }

    static std::string named(int u) { return std::string(1, MARK_NAME) + num(u) + MARK_END; }
    static std::string numbered(int u) { return std::string(1, MARK_NUMBER) + num(u) + MARK_END; }

    // "Level states 1, 4 are set", each a use when it's this screen's or level's own.
    void states(const Q30Bits &bits, int n, int kind, int base, bool here, const char *one, const char *many, bool set,
                const std::string &where)
    {
        std::vector<std::string> v;

        for(int q = 0; q < n; ++q)
            if(bits.get(q))
                v.push_back(here ? numbered(use(kind, base + q, false, true)) : num(q));

        if(!v.empty())
            o.conditions.push_back(std::string(v.size() > 1 ? many : one) + " " + join(v) + (v.size() > 1 ? " are " : " is ") +
                                   (set ? "set" : "not set") + where);
    }
};

void bits_of(dword v, Q30Bits &b)
{
    for(int q = 0; q < 32; ++q)
        if(v & (1u << q))
            b.set(q);
}

std::string prompt_line(int combo, int cs, int x, int y)
{
    return "Show combo " + zq_trigger_combo(combo) + " (CSet " + num(cs) + ") at " + num(x) + ", " + num(y) +
           " from the player while in reach";
}

} // namespace

// ---- names --------------------------------------------------------------------------------------

std::string zq_trigger_counter(int counter)
{
    static const char *const special[16] =
    {
        "Button A's cost (1)", "Button B's cost (1)", "Button X's cost (1)", "Button Y's cost (1)", "Button A's cost (0)",
        "Button B's cost (0)", "Button X's cost (0)", "Button Y's cost (0)", "Keys, or the magic key", "Keys",
        "Level keys, or the magic key", "Level keys", "Any keys, or the magic key", "Any keys", "Max life", "Max magic"
    };

    if(counter < -1)
        return counter >= ZQ_TRIGGER_FIRST_COUNTER ? special[counter - ZQ_TRIGGER_FIRST_COUNTER] : "?";

    const char *n = counter < q30_counter_count() ? q30_counter_name(counter) : "";
    return n && n[0] ? n : "?";
}

std::string zq_trigger_level_item(int q)
{
    static const char *const names[5] = { "McGuffin", "Map", "Compass", "Boss killed", "Boss key" };

    if(const char *own = zq_zinfo_name(ZQZ_LEVELITEM, q))
        return own;

    return q >= 0 && q < 5 ? names[q] : "Custom " + num(q - 4);
}

const char *zq_trigger_screen_state(int q)
{
    static const char *const names[17] =
    {
        "Door up", "Door down", "Door left", "Door right", "Item", "Special item", "Enemies never return",
        "Enemies don't return for now", "Lock block", "Boss lock block", "Chest", "Locked chest", "Boss chest", "Secrets",
        "Visited", "Light beams", "No enemies return"
    };
    return q >= 0 && q < 17 ? names[q] : NULL;
}

const char *zq_trigger_button(int q)
{
    static const char *const names[8] = { "A", "B", "L", "R", "Ex1", "Ex2", "Ex3", "Ex4" };
    return q >= 0 && q < 8 ? names[q] : NULL;
}

std::string zq_trigger_combo(int combo)
{
    if(combo >= 0 && combo < MAXCOMBOS && zq255.combos[combo] && !zq255.combos[combo]->label.empty())
        return zq255.combos[combo]->label + " (" + num(combo) + ")";

    return num(combo);
}

std::string zq_trigger_item(int item)
{
    std::map<int, Zq255Store::HighItem>::const_iterator h = zq255.high_items.find(item);

    if(h != zq255.high_items.end())
        return h->second.name;

    return item >= 0 && item < ITEMCNT && item_string[item] ? item_string[item] : "?";
}

std::string zq_trigger_enemy(int enemy)
{
    return enemy >= 0 && enemy < eMAXGUYS && guy_string[enemy] ? guy_string[enemy] : "?";
}

std::string zq_trigger_sound(int sfx)
{
    const std::string s = zq_sound_name(sfx);
    return s.empty() ? "?" : s;
}

std::string zq_trigger_script(int slot)
{
    const std::map<int, std::string> &names = zq_slot_names(ZQS_GENERIC);
    std::map<int, std::string>::const_iterator it = names.find(slot - 1);       // (slots count from 1)
    return it == names.end() || it->second.empty() ? "?" : it->second;
}

std::string zq_trigger_shared_number(int kind, const std::vector<int> &ids)
{
    std::string s;

    if(kind == ZQU_EXDOOR)
    {
        for(size_t i = 0; i < ids.size(); ++i)
            s += (i ? ", " : "") + num(ids[i] % 256) + " " + dir_name(ids[i] / 256);

        return s;
    }

    // "1-8", "1, 3-5, 9"
    for(size_t i = 0; i < ids.size();)
    {
        size_t j = i;

        while(j + 1 < ids.size() && ids[j + 1] == ids[j] + 1)
            ++j;

        s += (s.empty() ? "" : ", ") + num(ids[i]);

        if(j == i + 1)
            s += ", " + num(ids[j]);
        else if(j > i)
            s += "-" + num(ids[j]);

        i = j + 1;
    }

    return s;
}

std::string zq_trigger_shared_name(int kind, const std::vector<int> &ids)
{
    static const char *const one[ZQU_COUNT] =
    {
        "Copycat", "Trigger group", "ExState", "ExDoor", "Level state", "Global state", "Secrets"
    };
    static const char *const many[ZQU_COUNT] =
    {
        "Copycats", "Trigger groups", "ExStates", "ExDoors", "Level states", "Global states", "Secrets"
    };

    if(kind < 0 || kind >= ZQU_COUNT)
        return "?";

    if(kind == ZQU_SECRETS)
        return one[kind];

    return std::string(ids.size() > 1 ? many[kind] : one[kind]) + " " + zq_trigger_shared_number(kind, ids);
}

std::string zq_trigger_line(const std::string &line, const std::vector<std::string> &names,
                            const std::vector<std::string> &numbers, const std::string &into)
{
    std::string s;

    for(size_t i = 0; i < line.size(); ++i)
    {
        if(line[i] == MARK_INTO)
        {
            if(!into.empty())
                s += ", into " + into;

            continue;
        }

        if(line[i] != MARK_NAME && line[i] != MARK_NUMBER)
        {
            s += line[i];
            continue;
        }

        const std::vector<std::string> &from = line[i] == MARK_NAME ? names : numbers;
        const size_t end = line.find(MARK_END, i);
        const size_t u = (size_t)atoi(line.c_str() + i + 1);
        s += u < from.size() ? from[u] : "?";

        if(end == std::string::npos)
            break;

        i = end;
    }

    return s;
}

bool zq_trigger_line_names(const std::string &line, int use)
{
    for(size_t i = 0; i < line.size(); ++i)
        if((line[i] == MARK_NAME || line[i] == MARK_NUMBER) && atoi(line.c_str() + i + 1) == use)
            return true;

    return false;
}

bool zq_trigger_line_changes(const std::string &line)
{
    return line.find(MARK_INTO) != std::string::npos;
}

std::string zq_trigger_own_line(const ZqTriggerText &t, const std::string &line)
{
    std::vector<std::string> names, numbers;

    for(size_t i = 0; i < t.uses.size(); ++i)
    {
        const std::vector<int> one(1, t.uses[i].id);
        names.push_back(zq_trigger_shared_name(t.uses[i].kind, one));
        numbers.push_back(zq_trigger_shared_number(t.uses[i].kind, one));
    }

    return zq_trigger_line(line, names, numbers, t.into_name);
}

// ---- the text -----------------------------------------------------------------------------------

bool zq_trigger_type_causes(const Q30Combo &c)
{
    return c.type == cWATER || c.type == Q30C_PITFALL || c.type == Q30C_CUTSCENEEFFECT;
}

bool zq_trigger_type_effects(const Q30Combo &c)
{
    return c.type == Q30C_CUTSCENEEFFECT || type_effect(c) != NULL;
}

const char *zq_trigger_type_effect(const Q30Combo &c)
{
    return type_effect(c);
}

void zq_trigger_text(const Q30Combo &c, const Q30Trigger &t, int combo, ZqTriggerText &out)
{
    out = ZqTriggerText();
    Writer w(out);
    const Q30Bits &f = t.flags;
    std::vector<std::string> wc, we;        // the weapons' causes and effects, put together at the end
    std::vector<std::string> v;

    // --- weapons ---
    v = set_names(f, g_player_weapons, count_of(g_player_weapons));

    if(!v.empty())
    {
        const int level = t.triggerlevel < 1 ? 1 : t.triggerlevel;
        std::string s = "The player's weapons";

        if(f.get(Q30TF_INVERTMINMAX))
            s += " (level " + num(level) + " or less)";
        else if(level > 1)
            s += " (level " + num(level) + " or more)";

        wc.push_back(s + ": " + join(v));
    }

    v = set_names(f, g_enemy_weapons, count_of(g_enemy_weapons));

    if(!v.empty())
        wc.push_back("Enemies' weapons: " + join(v));

    v = set_names(f, g_burning, count_of(g_burning));

    if(!v.empty())
        wc.push_back("Any weapon burning with " + join(v));

    if(!wc.empty() && f.get(Q30TF_ONLY_GROUND_WPN))
        wc.push_back("(only weapons on the ground)");

    if(f.get(Q30TF_KILLWPN))
        we.push_back("Destroy the weapon");

    if(f.get(Q30TF_ONCE_PER_WEAPON) && !wc.empty())     // (new triggers have it on)
        we.push_back("Once for each weapon");

    v.clear();

    if(f.get(Q30TF_IGNITE_ANYFIRE)) v.push_back("normal fire");
    if(f.get(Q30TF_IGNITE_STRONGFIRE)) v.push_back("strong fire");
    if(f.get(Q30TF_IGNITE_MAGICFIRE)) v.push_back("magic fire");
    if(f.get(Q30TF_IGNITE_DIVINEFIRE)) v.push_back("divine fire");

    if(!v.empty())
        we.push_back((f.get(Q30TF_UNIGNITE_WEAPONS) ? "Put out the weapon's " : "Set the weapon alight with ") + join(v));

    // --- the other causes ---
    v.clear();

    if(t.exstate > -1 && !f.get(Q30TF_UNSETEXSTATE))
        v.push_back(w.named(w.use(ZQU_EXSTATE, t.exstate, true, true)));

    if(t.exdoor_dir > -1 && !f.get(Q30TF_UNSETEXDOOR))
        v.push_back(w.named(w.use(ZQU_EXDOOR, t.exdoor_dir * 256 + t.exdoor_ind, true, true)));

    if(f.get(Q30TF_COMBOPOSSTATE_CAUSE))
        v.push_back("Position state " + num(t.combopos_state));

    if(!v.empty())
        out.causes.push_back(join(v) + (v.size() > 1 ? " are" : " is") +
                             " set already (then only the combo and CSet change, and nothing else fires it)");

    if(f.get(Q30TF_CMBTYPECAUSES))
    {
        if(c.type == cWATER)
            out.causes.push_back("The player drowns here");
        else if(c.type == Q30C_PITFALL)
            out.causes.push_back("The player falls in here");
        else if(c.type == Q30C_CUTSCENEEFFECT && c.attributes[8] / 10000 == 1)
            out.causes.push_back("The player's walk is over");
        else if(c.type == Q30C_CUTSCENEEFFECT && c.attributes[8] / 10000 == 2)
            out.causes.push_back("The camera has arrived");
    }

    bool buttons = false;
    {
        std::vector<std::string> sides, keys;

        if(f.get(Q30TF_BTN_TOP)) sides.push_back("top");
        if(f.get(Q30TF_BTN_BOTTOM)) sides.push_back("bottom");
        if(f.get(Q30TF_BTN_LEFT)) sides.push_back("left");
        if(f.get(Q30TF_BTN_RIGHT)) sides.push_back("right");

        for(int q = 0; q < 8; ++q)
            if(t.triggerbtn & (1 << q))
                keys.push_back(zq_trigger_button(q));

        if(!sides.empty() && !keys.empty())
        {
            buttons = true;
            out.causes.push_back("Press " + join(keys, " or ") +
                                 (sides.size() == 4 ? std::string(" from any side") : " from the " + join(sides, " or ")));
        }
    }

    if(t.trigcopycat)
    {
        const int u = w.use(ZQU_COPYCAT, t.trigcopycat, false, !f.get(Q30TF_NO_COPYCAT_CAUSE));

        if(!f.get(Q30TF_NO_COPYCAT_CAUSE))
            out.causes.push_back(w.named(u));
    }

    if(f.get(Q30TF_TRIGGERED_BY_LARGE_COMBO_COPYCAT))
        out.causes.push_back("Large combo copycat " + num(t.large_combo_copycat));

    if(f.get(Q30TF_TGROUP_LESS))
        out.causes.push_back(w.named(w.use(ZQU_GROUP, t.trig_group, false, true)) + " has fewer than " + num(t.trig_group_val));

    if(f.get(Q30TF_TGROUP_GREATER))
        out.causes.push_back(w.named(w.use(ZQU_GROUP, t.trig_group, false, true)) + " has more than " + num(t.trig_group_val));

    if(f.get(Q30TF_TGROUP_CONTRIB))
        out.notes.push_back("Counts toward " + w.named(w.use(ZQU_GROUP, t.trig_group, true, false)));

    if(f.get(Q30TF_TRIGLEVELSTATE))
        out.causes.push_back(w.named(w.use(ZQU_LEVELSTATE, t.trig_lstate, false, true)) + " toggles");

    if(f.get(Q30TF_TRIGGLOBALSTATE))
        out.causes.push_back(w.named(w.use(ZQU_GLOBALSTATE, t.trig_gstate, false, true)) + " toggles");

    if(f.get(Q30TF_SECRETSTR))
        out.causes.push_back(w.named(w.use(ZQU_SECRETS, 0, false, true)) + " open");

    if(t.trigtimer)
        out.causes.push_back("Every " + num(t.trigtimer) + " frames");

    const std::string beam = t.triglbeam ? "light beam " + num(t.triglbeam) : std::string("a light beam");
    struct { int flag; std::string text; } const plain[] =
    {
        { Q30TF_STEP, "Stepped on" }, { Q30TF_STEPSENS, "Stepped on (by any part)" }, { Q30TF_LIGHTON, "Lit by " + beam },
        { Q30TF_LIGHTOFF, "Not lit by " + beam }, { Q30TF_LENSON, "The lens is on" }, { Q30TF_LENSOFF, "The lens is off" },
        { Q30TF_PUSH, "Pushed against for " + num(t.trig_pushtime) + " frames" }, { Q30TF_PUSHEDTRIG, "Moved as a push block" },
        { Q30TF_DIVETRIG, "Dived on" }, { Q30TF_DIVESENSTRIG, "Dived on (by any part)" }, { Q30TF_SWIMTRIG, "Swum over" },
        { Q30TF_SWIMSENSTRIG, "Swum over (by any part)" }, { Q30TF_SCREENLOAD, "The screen loads" },
        { Q30TF_SCREENUNLOAD, "The screen unloads" }, { Q30TF_AUTOMATIC, "Always" },
        { Q30TF_ENEMIESKILLED, "All enemies are gone" }, { Q30TF_SHUTTER, "The shutters open" },
        { Q30TF_PLAYERLANDHERE, "The player lands here" }, { Q30TF_PLAYERLANDANYWHERE, "The player lands anywhere" },
        { Q30TF_BLOCK_TRIGGER_SAME_LAYER, "A push block settles here (this layer)" },
        { Q30TF_BLOCK_TRIGGER_ANY_LAYER, "A push block settles here (any layer)" }
    };

    for(size_t i = 0; i < sizeof(plain) / sizeof(plain[0]); ++i)
        if(f.get(plain[i].flag))
            out.causes.push_back(plain[i].text);

    // --- conditions ---
    const std::string level = t.trigdmlevel < 0 ? std::string() : " in level " + num(t.trigdmlevel);
    const std::string where = t.trigstatemap <= 0 ? std::string() : " on map " + num(t.trigstatemap) + ", screen " + hex2(t.trigstatescreen);

    if(t.trigcooldown)
        out.conditions.push_back("Not again for " + num(t.trigcooldown) + " frames");

    if(t.triggeritem)
        out.conditions.push_back(std::string("The player ") + (f.get(Q30TF_INVERTITEM) ? "doesn't have" : "has") + " item " +
                                 num(t.triggeritem) + " (" + zq_trigger_item(t.triggeritem) + ")");

    if(t.trigprox)
        out.conditions.push_back(std::string("The player is ") + (f.get(Q30TF_INVERTPROX) ? "farther away than " : "within ") +
                                 num(t.trigprox) + " pixels" + (f.get(Q30TF_PROX_USE_SQUARE) ? " (a square)" : "") +
                                 (f.get(Q30TF_PROX_USE_SOL_HITBOX) ? " (measured at the feet)" : ""));

    if((t.req_player_dir & 15) && (t.req_player_dir & 15) != 15)
    {
        v.clear();

        for(int q = 0; q < 4; ++q)
            if(t.req_player_dir & (1 << q))
                v.push_back(dir_name(q));

        out.conditions.push_back("The player faces " + join(v, " or "));
    }

    if(f.get(Q30TF_PLAYER_STANDING)) out.conditions.push_back("The player stands on the ground");
    if(f.get(Q30TF_PLAYER_NOTSTANDING)) out.conditions.push_back("The player is off the ground");

    v.clear();
    v.push_back(compared(f, Q30TF_REQ_X_GE, Q30TF_REQ_X_LE, "The player's X", t.req_player_x, f.get(Q30TF_REQ_X_REL)));
    v.push_back(compared(f, Q30TF_REQ_Y_GE, Q30TF_REQ_Y_LE, "The player's Y", t.req_player_y, f.get(Q30TF_REQ_Y_REL)));

    if(f.get(Q30TF_INVERT_PLAYER_Z))
        v.push_back("The player's Z is below " + decimal(t.req_player_z));
    else if(t.req_player_z)
        v.push_back("The player's Z is at least " + decimal(t.req_player_z));

    v.push_back(compared(f, Q30TF_REQ_JUMP_GE, Q30TF_REQ_JUMP_LE, "The player's jump", t.req_player_jump, false));

    for(size_t i = 0; i < v.size(); ++i)
        if(!v[i].empty())
            out.conditions.push_back(v[i]);

    const std::string margin = t.viewport_cond_range ? " (" + num(t.viewport_cond_range) + " pixels past its edges)" : std::string();

    if(f.get(Q30TF_VIEWPORT_REQ_ONSCREEN)) out.conditions.push_back("The combo is in view" + margin);
    if(f.get(Q30TF_VIEWPORT_REQ_OFFSCREEN)) out.conditions.push_back("The combo is out of view" + margin);
    if(f.get(Q30TF_COND_DARK)) out.conditions.push_back("The room is dark");
    if(f.get(Q30TF_COND_NODARK)) out.conditions.push_back("The room isn't dark");
    if(f.get(Q30TF_MAPVIEW_ONLY)) out.conditions.push_back("Only while the big map is shown");
    if(f.get(Q30TF_MAPVIEW_NEVER)) out.conditions.push_back("Not while the big map is shown");

    v.clear();

    for(int q = 0; q < 16; ++q)
        if(t.trig_levelitems & (1 << q))
            v.push_back(zq_trigger_level_item(q));

    const std::string litems = join(v);

    if(!litems.empty() && f.get(Q30TF_LITEM_COND)) out.conditions.push_back("The player has: " + litems + level);
    if(!litems.empty() && f.get(Q30TF_LITEM_REVCOND)) out.conditions.push_back("The player lacks one of: " + litems + level);

    Q30Bits ls, uls;
    bits_of(t.req_level_state, ls);
    bits_of(t.unreq_level_state, uls);
    w.states(ls, 32, ZQU_LEVELSTATE, 0, t.trigdmlevel < 0, "Level state", "Level states", true, level);
    w.states(uls, 32, ZQU_LEVELSTATE, 0, t.trigdmlevel < 0, "Level state", "Level states", false, level);
    w.states(t.req_global_state, 256, ZQU_GLOBALSTATE, 0, true, "Global state", "Global states", true, "");
    w.states(t.unreq_global_state, 256, ZQU_GLOBALSTATE, 0, true, "Global state", "Global states", false, "");

    for(int k = 0; k < 2; ++k)
    {
        const Q30Bits &b = k ? t.unreq_screen_state : t.req_screen_state;
        v.clear();

        for(int q = 0; q < 32; ++q)
            if(b.get(q))
                v.push_back(zq_trigger_screen_state(q) ? zq_trigger_screen_state(q) : num(q));

        if(!v.empty())
            out.conditions.push_back((v.size() > 1 ? "Screen states " : "Screen state ") + join(v) + (v.size() > 1 ? " are " : " is ") +
                                     (k ? "not set" : "set") + where);
    }

    w.states(t.req_screen_ex_state, 32, ZQU_EXSTATE, 0, t.trigstatemap <= 0, "ExState", "ExStates", true, where);
    w.states(t.unreq_screen_ex_state, 32, ZQU_EXSTATE, 0, t.trigstatemap <= 0, "ExState", "ExStates", false, where);

    for(int d = 0; d < 4; ++d)
    {
        // (as a use, an ExDoor's number already says its side)
        const std::string side = t.trigstatemap <= 0 ? where : " (" + std::string(dir_name(d)) + ")" + where;
        w.states(t.req_screen_ex_door[d], 8, ZQU_EXDOOR, d * 256, t.trigstatemap <= 0, "ExDoor", "ExDoors", true, side);
        w.states(t.unreq_screen_ex_door[d], 8, ZQU_EXDOOR, d * 256, t.trigstatemap <= 0, "ExDoor", "ExDoors", false, side);
    }

    if(f.get(Q30TF_COMBOPOSSTATE_REQ)) out.conditions.push_back("Position state " + num(t.combopos_state) + " is set");
    if(f.get(Q30TF_COMBOPOSSTATE_UNREQ)) out.conditions.push_back("Position state " + num(t.combopos_state) + " is not set");

    std::string amount;

    if(t.trigctramnt)
    {
        const int a = abs((int)t.trigctramnt);
        amount = num(a) + (f.get(Q30TF_COUNTER_PERCENT) ? "% of the most " : " ") + zq_trigger_counter(t.trigctr);

        if(f.get(Q30TF_COUNTERDISCOUNT) && t.trigctramnt > 0)
            amount += " (less a wealth medal's discount)";

        if(f.get(Q30TF_COUNTERGE)) out.conditions.push_back("The player has at least " + (t.trigctramnt < 0 ? "-" + amount : amount));
        if(f.get(Q30TF_COUNTERLT)) out.conditions.push_back("The player has less than " + (t.trigctramnt < 0 ? "-" + amount : amount));
    }

    if(t.chance_numerator < t.chance_denominator)
        out.conditions.push_back(num(t.chance_numerator) + " time" + (t.chance_numerator == 1 ? "" : "s") + " in " +
                                 num(t.chance_denominator) + ", by chance");

    // --- effects ---
    std::vector<std::string> &e = out.effects;
    const bool item_sets = t.spawnitem && f.get(Q30TF_EXSTITEM), enemy_sets = t.spawnenemy && f.get(Q30TF_EXSTENEMY);

    if(f.get(Q30TF_CMBTYPEFX))
        if(const char *x = type_effect(c))
            e.push_back(x);

    if(f.get(Q30TF_SECRETS))
        e.push_back("Open " + w.named(w.use(ZQU_SECRETS, 0, true, false)));

    if(t.trigchange)
    {
        const int to = f.get(Q30TF_CMB_CHANGE_ABSOLUTE) ? (int)t.trigchange : combo < 0 ? -1 : combo + (int)t.trigchange;
        out.into = to > 0 && to < MAXCOMBOS ? to : -1;

        if(out.into >= 0 && zq255.combos[to] && !zq255.combos[to]->label.empty())
            out.into_name = zq_trigger_combo(to);

        if(f.get(Q30TF_CMB_CHANGE_ABSOLUTE))
            e.push_back("Change to combo " + num(t.trigchange) + MARK_INTO);
        else
            e.push_back("Change the combo by " + num(t.trigchange) + MARK_INTO);
    }
    else if(f.get(Q30TF_CMB_CHANGE_ABSOLUTE))
        e.push_back("Change to combo 0");

    if(f.get(Q30TF_CSET_CHANGE_ABSOLUTE))
        e.push_back("Change to CSet " + num(t.trigcschange));
    else if(t.trigcschange)
        e.push_back("Change the CSet by " + num(t.trigcschange));

    if(f.get(Q30TF_RESETANIM)) e.push_back("Start its animation over");

    if(t.trigcopycat)
        w.use(ZQU_COPYCAT, t.trigcopycat, false, false);        // (written, if anything else fires it: below)

    if(f.get(Q30TF_TRIGGER_LARGE_COMBO_COPYCAT))
        e.push_back("Fire large combo copycat " + num(t.large_combo_copycat));

    if(t.trigsfx)
    {
        std::string s = (f.get(Q30TF_SFX_KILL) ? "Stop sound " : "Play sound ") + num(t.trigsfx) + " (" + zq_trigger_sound(t.trigsfx) + ")";

        if(!f.get(Q30TF_SFX_KILL))
        {
            if(t.sfx_pan > -1) s += ", pan " + num(t.sfx_pan);
            if(t.sfx_volume != 100) s += ", volume " + num(t.sfx_volume) + "%";
            if(t.sfx_frequency > -1) s += ", " + num(t.sfx_frequency) + " Hz";
            if(f.get(Q30TF_SFX_LOOP)) s += ", looped";
            if(f.get(Q30TF_SFX_NO_RESTART)) s += ", not over again while it plays";
        }

        e.push_back(s);
    }

    if(t.play_music == -1)
        e.push_back("Play the screen's or DMap's music");
    else if(t.play_music == 0)
        e.push_back("Stop the music");
    else if(t.play_music > 0)
        e.push_back("Play music " + (zq255_has_music_objects() ? zq_music_label((int)t.play_music) : num(t.play_music)));

    if(t.set_music_refresh > -1)
    {
        static const char *const when[5] = { "each screen", "each DMap", "each level", "never", "each region" };
        e.push_back(std::string("The music starts anew: ") + (t.set_music_refresh < 5 ? when[(int)t.set_music_refresh] : "?"));
    }

    if(t.trig_msgstr)
        e.push_back("Show string " + num(t.trig_msgstr / 10000));

    if(t.trig_genscr)
        e.push_back("Run generic script " + num(t.trig_genscr) + " (" + zq_trigger_script(t.trig_genscr) + ") with the game frozen");

    if(t.spawnenemy)
        e.push_back("Bring in enemy " + num(t.spawnenemy) + " (" + zq_trigger_enemy(t.spawnenemy) + ")");

    if(t.spawnitem)
    {
        std::string s;

        if(t.spawnitem > 0)
            s = "Bring in item " + num(t.spawnitem) + " (" + zq_trigger_item((int)t.spawnitem) + ")";
        else
            s = "Bring in an item of drop set " + num(-t.spawnitem) + " (" +
                (-t.spawnitem < MAXITEMDROPSETS ? item_drop_sets[-t.spawnitem].name : "?") + ")";

        if(f.get(Q30TF_SPCITEM)) s += ", as the room's special item";
        if(f.get(Q30TF_AUTOGRABITEM)) s += ", picked up at once";
        v.clear();

        if(t.spawnip & 2) v.push_back("held up");
        if(t.spawnip & 0x100) v.push_back("disappears");
        if(t.spawnip & 0x1000) v.push_back("opens secrets");
        if(t.spawnip & 0x2000) v.push_back("weapons can grab it");

        if(!v.empty())
            s += " (" + join(v) + ")";

        e.push_back(s);
    }

    if(t.exstate > -1)
    {
        const int u = w.use(ZQU_EXSTATE, t.exstate, true, !f.get(Q30TF_UNSETEXSTATE));

        if(enemy_sets) e.push_back("Set " + w.named(u) + " when that enemy dies");
        if(item_sets) e.push_back("Set " + w.named(u) + " when that item is taken");

        if(f.get(Q30TF_UNSETEXSTATE))
            e.push_back("Clear " + w.named(u));
        else if(!enemy_sets && !item_sets)
            e.push_back("Set " + w.named(u));
    }

    if(t.exdoor_dir > -1)
        e.push_back((f.get(Q30TF_UNSETEXDOOR) ? "Clear " : "Set ") +
                    w.named(w.use(ZQU_EXDOOR, t.exdoor_dir * 256 + t.exdoor_ind, true, !f.get(Q30TF_UNSETEXDOOR))));

    {
        const bool s = f.get(Q30TF_COMBOPOSSTATE_SET), u = f.get(Q30TF_COMBOPOSSTATE_UNSET);

        if(s || u)
            e.push_back(std::string(s && u ? "Toggle" : s ? "Set" : "Clear") + " position state " + num(t.combopos_state));
    }

    if(f.get(Q30TF_LEVELSTATE))
        e.push_back("Toggle " + w.named(w.use(ZQU_LEVELSTATE, t.trig_lstate, true, false)));

    if(f.get(Q30TF_GLOBALSTATE))
    {
        const int u = w.use(ZQU_GLOBALSTATE, t.trig_gstate, true, false);
        e.push_back(t.trig_statetime > 0 ? "Set " + w.named(u) + " for " + num(t.trig_statetime) + " frames" : "Toggle " + w.named(u));
    }

    if(!litems.empty())
    {
        const bool s = f.get(Q30TF_LITEM_SET), u = f.get(Q30TF_LITEM_UNSET);

        if(s || u)
            e.push_back(std::string(s && u ? "Toggle" : s ? "Give" : "Take away") + ": " + litems + level);
    }

    if(t.triggeritem && f.get(Q30TF_CONSUMEITEM))
        e.push_back("Take item " + num(t.triggeritem) + " (" + zq_trigger_item(t.triggeritem) + ") away");

    const std::string pay = !amount.empty() && f.get(Q30TF_COUNTEREAT) ?
                            (t.trigctramnt < 0 ? "Give " : "Take ") + amount + (f.get(Q30TF_COUNTER_GRADUAL) ? ", bit by bit" : "") : std::string();

    if(!pay.empty())
        e.push_back(pay + (t.trigctramnt < 0 ? "" : f.get(Q30TF_COUNTER_PARTIAL_CONSUME) ? ", or all there is" : ", if there's enough"));

    struct { int flag; const char *text; } const simple[] =
    {
        { Q30TF_KILLENEMIES, "Kill all enemies" }, { Q30TF_CLEARENEMIES, "Remove all enemies" },
        { Q30TF_CLEARLWEAPONS, "Remove all the player's weapons" }, { Q30TF_CLEAREWEAPONS, "Remove all enemies' weapons" },
        { Q30TF_TOGGLEDARK, "Toggle the darkness" }
    };

    for(size_t i = 0; i < sizeof(simple) / sizeof(simple[0]); ++i)
        if(f.get(simple[i].flag))
            e.push_back(simple[i].text);

    struct { int time; const char *name; } const status[] =
    {
        { t.trig_swjinxtime, "sword jinx" }, { t.trig_itmjinxtime, "item jinx" }, { t.trig_shieldjinxtime, "shield jinx" },
        { t.trig_stuntime, "stun" }, { t.trig_bunnytime, "bunny form" }
    };

    for(size_t i = 0; i < sizeof(status) / sizeof(status[0]); ++i)
        if(status[i].time > -2)
            e.push_back(status[i].time == 0 ? std::string("End the ") + status[i].name :
                        status[i].time < 0 ? std::string("Give the player ") + status[i].name + ", until it's cured" :
                        std::string("Give the player ") + status[i].name + " for " + num(status[i].time) + " frames");

    struct { int abs, rel; int v; const char *axis; } const dest[] =
    {
        { Q30TF_SETPLAYER_X_ABS, Q30TF_SETPLAYER_X_REL_CMB, (int)t.dest_player_x, "X" },
        { Q30TF_SETPLAYER_Y_ABS, Q30TF_SETPLAYER_Y_REL_CMB, (int)t.dest_player_y, "Y" },
        { Q30TF_SETPLAYER_Z_ABS, -1, (int)t.dest_player_z, "Z" }
    };

    for(size_t i = 0; i < 3; ++i)
        if(f.get(dest[i].abs))
            e.push_back(std::string("Put the player at ") + dest[i].axis + " " + decimal(dest[i].v));
        else if(dest[i].rel >= 0 && f.get(dest[i].rel))
            e.push_back(std::string("Put the player at ") + dest[i].axis + " " + decimal(dest[i].v) + " from this combo");
        else if(dest[i].v)
            e.push_back(std::string("Move the player's ") + dest[i].axis + " by " + decimal(dest[i].v));

    if(t.dest_player_dir > -1) e.push_back(std::string("Turn the player ") + dir_name(t.dest_player_dir));
    if(t.player_bounce) e.push_back("Make the player jump with force " + decimal(t.player_bounce));

    if(f.get(Q30TF_RESPAWN_HERE))
        e.push_back(f.get(Q30TF_RESET_RESPAWN) ? "Pits and water put the player back here, until the next safe ground"
                                               : "Pits and water put the player back here from now on");
    else if(f.get(Q30TF_RESET_RESPAWN))
        e.push_back("Pits and water put the player back on safe ground again");

    if(t.force_ice_combo > -1)
        e.push_back(t.force_ice_combo ? "The player slides as on combo " + zq_trigger_combo((int)t.force_ice_combo)
                                      : std::string("The player no longer slides everywhere"));

    if(f.get(Q30TF_FORCE_ICE_VX)) e.push_back("Set the player's sliding speed X to " + decimal(t.force_ice_vx));
    if(f.get(Q30TF_FORCE_ICE_VY)) e.push_back("Set the player's sliding speed Y to " + decimal(t.force_ice_vy));

    if(f.get(Q30TF_REVERT_GRAVITY))
        e.push_back("Give the screen its own gravity back");
    else if(f.get(Q30TF_SET_GRAVITY))
        e.push_back("Set the screen's gravity to " + decimal(t.trig_gravity) + ", falling speed at most " + decimal(t.trig_terminal_v));

    const bool untint = f.get(Q30TF_TINT_CLEAR);

    if(t.trigtint[0] || t.trigtint[1] || t.trigtint[2])
        e.push_back((untint ? "Tint the colors by " : "Add to the colors' tint: ") + num(t.trigtint[0]) + ", " + num(t.trigtint[1]) + ", " +
                    num(t.trigtint[2]));
    else if(untint)
        e.push_back("Take the colors' tint away");

    if(t.triglvlpalette == -2)
        e.push_back("Load the screen's own level palette");
    else if(t.triglvlpalette != -1)
        e.push_back("Load level palette " + hex2(t.triglvlpalette));

    if(t.trigbosspalette > -1) e.push_back("Load boss palette " + num(t.trigbosspalette));
    if(t.trigquaketime > -1) e.push_back("Quake for " + num(t.trigquaketime) + " frames");
    if(t.trigwavytime > -1) e.push_back("Make waves for " + num(t.trigwavytime) + " frames");
    if(buttons && t.prompt_cid) e.push_back(prompt_line(t.prompt_cid, t.prompt_cs, t.prompt_x, t.prompt_y));
    if(f.get(Q30TF_CANCEL_TRIGGER)) e.push_back("Skip the combo's triggers below this one");

    // --- what a failed condition does ---
    if(!out.conditions.empty())
    {
        if(buttons && t.fail_prompt_cid)
            out.fail_effects.push_back(prompt_line(t.fail_prompt_cid, t.fail_prompt_cs, t.prompt_x, t.prompt_y));

        if(t.fail_msgstr)
            out.fail_effects.push_back("Show string " + num(t.fail_msgstr / 10000));

        if(!pay.empty() && f.get(Q30TF_CTRNONLYTRIG))
            out.fail_effects.push_back(pay);
    }

    // A trigger sets its copycat off when something else fired it.
    if(t.trigcopycat)
    {
        const size_t own = f.get(Q30TF_NO_COPYCAT_CAUSE) ? 0 : 1;

        if(out.causes.size() > own || !wc.empty())
            w.use(ZQU_COPYCAT, t.trigcopycat, true, false);

        e.push_back("Fire " + w.named(w.use(ZQU_COPYCAT, t.trigcopycat, false, false)));
    }

    // --- weapons apart, or with the rest ---
    out.apart = f.get(Q30TF_SEPARATEWEAPON) && (!wc.empty() || !we.empty()) && (!out.causes.empty() || !e.empty());

    if(out.apart)
    {
        out.weapon_causes = wc;
        out.weapon_effects = we;
    }
    else
    {
        out.causes.insert(out.causes.begin(), wc.begin(), wc.end());
        e.insert(e.begin(), we.begin(), we.end());
    }

    out.keeps_firing = t.trigtimer != 0 || f.get(Q30TF_PUSH) || any_of(f, g_every_frame, count_of(g_every_frame));
}

std::string zq_trigger_summary(const Q30Combo &c, const Q30Trigger &t, int combo)
{
    ZqTriggerText x;
    zq_trigger_text(c, t, combo, x);
    std::string s;

    if(!t.label.empty())
        s = t.label + "\n";

    struct { const char *head; const std::vector<std::string> *lines; } const parts[] =
    {
        { NULL, &x.notes },
        { x.apart ? "Weapons that fire it" : NULL, &x.weapon_causes },
        { x.apart ? "What weapons do" : NULL, &x.weapon_effects },
        { x.apart ? "What else fires it" : "What fires it", &x.causes },
        { "Only if", &x.conditions },
        { x.apart ? "What it does, but not for weapons" : "What it does", &x.effects },
        { "If a condition fails", &x.fail_effects }
    };

    for(size_t p = 0; p < sizeof(parts) / sizeof(parts[0]); ++p)
    {
        if(parts[p].lines->empty())
            continue;

        if(!s.empty())
            s += "\n";

        if(parts[p].head)
            s += std::string(parts[p].head) + ":\n";

        for(size_t i = 0; i < parts[p].lines->size(); ++i)
            s += (parts[p].head ? "   " : "") + zq_trigger_own_line(x, (*parts[p].lines)[i]) + "\n";
    }

    return s.empty() ? "This trigger has nothing set.\n" : s;
}

// ---- warnings -----------------------------------------------------------------------------------

namespace
{

// The effects that are a nuisance when they come every frame. for_weapon: not those that keep a weapon from
// firing the combo again anyway.
std::vector<std::string> repeating(const Q30Trigger &t, bool for_weapon)
{
    std::vector<std::string> v;

    if(t.trigsfx && !t.flags.get(Q30TF_SFX_NO_RESTART) && !t.flags.get(Q30TF_SFX_KILL)) v.push_back("its sound");
    if(t.spawnitem) v.push_back("the item");
    if(t.spawnenemy) v.push_back("the enemy");
    if(t.flags.get(Q30TF_COUNTEREAT) && t.trigctramnt) v.push_back("the counter's change");

    if(!for_weapon)
    {
        if(t.flags.get(Q30TF_SECRETS)) v.push_back("opening the secrets");
        if(t.flags.get(Q30TF_LEVELSTATE)) v.push_back("the level state");
        if(t.flags.get(Q30TF_GLOBALSTATE) && !t.trig_statetime) v.push_back("the global state");
    }

    return v;
}

// A trigger of the combo answers to a state: once that's set, the combo only changes again.
bool answers_state(const Q30Combo &c)
{
    for(size_t i = 0; i < c.triggers.size(); ++i)
    {
        const Q30Trigger &t = c.triggers[i];

        if((t.exstate > -1 && !t.flags.get(Q30TF_UNSETEXSTATE)) || (t.exdoor_dir > -1 && !t.flags.get(Q30TF_UNSETEXDOOR)) ||
           t.flags.get(Q30TF_COMBOPOSSTATE_CAUSE))
            return true;
    }

    return false;
}

bool type_marks(const Q30Combo &c)
{
    if(c.type == Q30C_CUTSCENEEFFECT)
        return true;

    // (scripts and generic combos count by what their flags do)
    return type_effect(c) && c.type != Q30C_TRIGGERGENERIC && !(c.type >= cSCRIPT1 && c.type <= cSCRIPT5) &&
           !(c.type >= Q30C_SCRIPT6 && c.type <= Q30C_SCRIPT10);
}

// Something can keep the trigger from firing on and on.
bool can_end(const Q30Combo &c, const Q30Trigger &t)
{
    const Q30Bits &f = t.flags;

    if(t.req_player_z || f.get(Q30TF_PLAYER_STANDING) || f.get(Q30TF_PLAYER_NOTSTANDING) || f.get(Q30TF_REQ_JUMP_GE) ||
       f.get(Q30TF_REQ_JUMP_LE))
        for(size_t i = 0; i < c.triggers.size(); ++i)
            if(c.triggers[i].player_bounce || c.triggers[i].dest_player_z || c.triggers[i].flags.get(Q30TF_SETPLAYER_Z_ABS))
                return true;

    if(t.trigcooldown || t.trigchange || f.get(Q30TF_CMB_CHANGE_ABSOLUTE) || answers_state(c))
        return true;

    if(f.get(Q30TF_CMBTYPEFX) && (type_marks(c) || (generic_effects(c) && (c.usrflags & (0x08 | 0x40)))))
        return true;

    if(t.req_level_state || t.unreq_level_state || !t.req_global_state.empty() || !t.unreq_global_state.empty() ||
       !t.req_screen_state.empty() || !t.unreq_screen_state.empty() || !t.req_screen_ex_state.empty() ||
       !t.unreq_screen_ex_state.empty())
        return true;

    for(int d = 0; d < 4; ++d)
        if(!t.req_screen_ex_door[d].empty() || !t.unreq_screen_ex_door[d].empty())
            return true;

    return f.get(Q30TF_COMBOPOSSTATE_REQ) || f.get(Q30TF_COMBOPOSSTATE_UNREQ) || f.get(Q30TF_COUNTERGE) || f.get(Q30TF_COUNTERLT) ||
           f.get(Q30TF_LITEM_COND) || f.get(Q30TF_LITEM_REVCOND) || (t.triggeritem && f.get(Q30TF_CONSUMEITEM));
}

bool has_spotlight(const Q30Combo &c)
{
    if(c.type == Q30C_SPOTLIGHT)
        return true;

    for(int i = 0; i < MAXCOMBOS; ++i)
        if(zq255.combos[i] && zq255.combos[i]->type == Q30C_SPOTLIGHT)
            return true;

    return false;
}

} // namespace

void zq_trigger_warnings(const Q30Combo &c, const Q30Trigger &t, std::vector<std::string> &out)
{
    out.clear();
    const Q30Bits &f = t.flags;
    ZqTriggerText x, once;
    zq_trigger_text(c, t, -1, x);
    Q30Trigger no_once = t;                 // 'Once Per Weapon' alone is no effect
    unset(no_once.flags, Q30TF_ONCE_PER_WEAPON);
    zq_trigger_text(c, no_once, -1, once);
    const bool cause = !x.causes.empty() || !x.weapon_causes.empty();
    const bool effect = !once.effects.empty() || !once.weapon_effects.empty() || !once.fail_effects.empty();

    if(!f.get(Q30TF_TGROUP_CONTRIB) || cause != effect)
    {
        if(!cause) out.push_back("Nothing fires it: it has no cause.");
        if(!effect) out.push_back("It does nothing: it has no effect.");
    }

    const bool ignites = f.get(Q30TF_IGNITE_ANYFIRE) || f.get(Q30TF_IGNITE_STRONGFIRE) || f.get(Q30TF_IGNITE_MAGICFIRE) ||
                         f.get(Q30TF_IGNITE_DIVINEFIRE);

    if((ignites || f.get(Q30TF_KILLWPN) || f.get(Q30TF_SEPARATEWEAPON)) && !weapon_cause(f))
        out.push_back("It has effects for weapons, but no weapon fires it.");

    if(f.get(Q30TF_UNIGNITE_WEAPONS) && !ignites)
        out.push_back("'...Unignite Instead' is on, but none of the 'Ignite Weapon' boxes.");

    if(f.get(Q30TF_SET_GRAVITY) && f.get(Q30TF_REVERT_GRAVITY))
        out.push_back("'Set Gravity' does nothing while 'Revert Gravity' is on too.");

    if(f.get(Q30TF_UNSETEXSTATE) && t.exstate < 0) out.push_back("It clears an ExState, but none is given (-1).");
    if(f.get(Q30TF_UNSETEXDOOR) && t.exdoor_dir < 0) out.push_back("It clears an ExDoor, but its side isn't given.");

    if(f.get(Q30TF_VIEWPORT_REQ_ONSCREEN) && f.get(Q30TF_VIEWPORT_REQ_OFFSCREEN))
        out.push_back("The combo can't be in view and out of view at once.");

    if(f.get(Q30TF_COND_DARK) && f.get(Q30TF_COND_NODARK))
        out.push_back("The room can't be dark and not dark at once.");

    if(f.get(Q30TF_PLAYER_STANDING) && f.get(Q30TF_PLAYER_NOTSTANDING))
        out.push_back("The player can't stand on the ground and be off it at once.");

    if(t.chance_numerator > t.chance_denominator)
        out.push_back("A chance of " + num(t.chance_numerator) + " in " + num(t.chance_denominator) + " is always met.");

    if(t.sfx_pan > -1 || t.sfx_volume != 100 || t.sfx_frequency > -1 || f.get(Q30TF_SFX_LOOP) || f.get(Q30TF_SFX_NO_RESTART))
    {
        if(!t.trigsfx)
            out.push_back("No sound is given, so its pan, volume, frequency and flags do nothing.");
        else if(f.get(Q30TF_SFX_KILL))
            out.push_back("The sound is stopped, so its pan, volume, frequency and flags do nothing.");
    }
    else if(f.get(Q30TF_SFX_KILL) && !t.trigsfx)
        out.push_back("It stops a sound, but none is given.");

    if(f.get(Q30TF_CMB_CHANGE_ABSOLUTE) && t.trigchange < 0) out.push_back("There is no combo with a number below 0 to change to.");
    if(f.get(Q30TF_CSET_CHANGE_ABSOLUTE) && t.trigcschange < 0) out.push_back("There is no CSet with a number below 0 to change to.");

    if(!can_end(c, t))
        for(int i = 0; i < count_of(g_every_frame); ++i)
            if(f.get(g_every_frame[i].flag))
            {
                const std::vector<std::string> r = repeating(t, false);

                if(!r.empty())
                    out.push_back(std::string("'") + g_every_frame[i].name + "' fires it every frame for as long as that holds, so " +
                                  join(r) + " will come every frame. A cooldown, a combo change or a condition that it ends itself stops that.");

                break;
            }

    // Weapons fire a trigger every frame they touch the combo, unless something stops them. The quake hammers
    // aren't weapons there, nor is burning with the rule "Fire Level Triggers Aren't Weapons" (which only the
    // quest's own rules say; without them, as when it's off).
    bool weapon = false;
    Q30Trigger others = t, plain = t;

    for(int k = 0; k < 3; ++k)
    {
        const FlagName *list = k == 0 ? g_player_weapons : k == 1 ? g_enemy_weapons : g_burning;
        const int n = k == 0 ? count_of(g_player_weapons) : k == 1 ? count_of(g_enemy_weapons) : count_of(g_burning);

        for(int i = 0; i < n; ++i)
            if(list[i].flag != Q30TF_QUAKESTUN && list[i].flag != Q30TF_SQUAKESTUN)
            {
                weapon |= f.get(list[i].flag);
                unset(others.flags, list[i].flag);
            }
    }

    static const int weapon_fx[8] =
    {
        Q30TF_KILLWPN, Q30TF_IGNITE_ANYFIRE, Q30TF_IGNITE_STRONGFIRE, Q30TF_IGNITE_MAGICFIRE, Q30TF_IGNITE_DIVINEFIRE,
        Q30TF_UNIGNITE_WEAPONS, Q30TF_ONCE_PER_WEAPON, Q30TF_SEPARATEWEAPON
    };

    for(int i = 0; i < 8; ++i)
        unset(plain.flags, weapon_fx[i]);

    const bool kills = (f.get(Q30TF_KILLWPN) || c.type == Q30C_CUSTOMBLOCK) && !f.get(Q30TF_SWORD) && !f.get(Q30TF_HAMMER);
    const bool marks = f.get(Q30TF_CMBTYPEFX) && (type_marks(c) || generic_effects(c));

    if(weapon && !f.get(Q30TF_SEPARATEWEAPON) && !t.trigcooldown && !kills && !marks && !answers_state(c) &&
       !f.get(Q30TF_ONCE_PER_WEAPON) && !f.get(Q30TF_SECRETS) && !f.get(Q30TF_LEVELSTATE) && !f.get(Q30TF_GLOBALSTATE) &&
       !f.get(Q30TF_CMB_CHANGE_ABSOLUTE) && !f.get(Q30TF_CSET_CHANGE_ABSOLUTE) && !f.get(Q30TF_TRIGGER_LARGE_COMBO_COPYCAT) &&
       !t.trigchange && !t.trigcschange && !t.trigcopycat)
    {
        const std::vector<std::string> r = repeating(t, true);

        if(!r.empty())
            out.push_back("A weapon fires it every frame it touches the combo, so " + join(r) +
                          " will come every frame. 'Once Per Weapon' stops that.");
    }

    if((f.get(Q30TF_LIGHTON) || f.get(Q30TF_LIGHTOFF)) && !has_spotlight(c))
        out.push_back("No combo of the quest is a Spotlight, so nothing is ever lit: 'Light On->' never fires, and 'Light Off->' always does.");

    if(f.get(Q30TF_SEPARATEWEAPON) && weapon)
    {
        ZqTriggerText a, b;
        zq_trigger_text(c, others, -1, a);
        zq_trigger_text(c, plain, -1, b);

        if(a.causes.empty() && a.weapon_causes.empty() && (!b.effects.empty() || !b.fail_effects.empty()))
            out.push_back("With 'Weapon Separate Triggers', weapons only run the weapon effects, and nothing else fires it: its other effects never come.");
    }
}

// ---- the clipboard ------------------------------------------------------------------------------

namespace
{

enum Kind { K_TEXT, K_BITS, K_NUM, K_FIX, K_BITS4, K_NUM3 };

// Every field by the name 3.0 gives it.
struct Field
{
    const char *name;
    Kind kind;
    int64_t (*get)(const Q30Trigger &);
    void (*set)(Q30Trigger &, int64_t);
    int64_t lo, hi;
};

#define F(name, ...) { #name, K_NUM, [](const Q30Trigger &t) -> int64_t { return (int64_t)t.name; }, \
                       [](Q30Trigger &t, int64_t v) { t.name = (decltype(t.name))v; }, __VA_ARGS__ }
#define Z(name) { #name, K_FIX, [](const Q30Trigger &t) -> int64_t { return (int64_t)t.name; }, \
                  [](Q30Trigger &t, int64_t v) { t.name = (decltype(t.name))v; }, INT32_MIN, INT32_MAX }
#define S32 INT32_MIN, INT32_MAX
#define S16 -32768, 32767
#define S8 -128, 127
#define U8 0, 255
#define U16 0, 65535

const Field g_fields[] =
{
    F(triggerlevel, S32), F(triggerbtn, U8), F(triggeritem, U16), F(trigtimer, U16), F(trigsfx, U16), F(trigchange, S32),
    F(trigprox, U16), F(trigctr, S16), F(trigctramnt, S32), F(triglbeam, U8), F(trigcschange, S8), F(spawnitem, S32),
    F(spawnenemy, S16), F(exstate, S8), F(exdoor_dir, S8), F(exdoor_ind, U8), F(combopos_state, U8), F(spawnip, S32),
    F(trigcopycat, U8), F(trigcooldown, U8), F(trig_lstate, U8), F(trig_gstate, U8), F(trig_statetime, S32),
    F(trig_genscr, U16), F(trig_group, U8), F(trig_group_val, U16), F(trig_levelitems, U16),
    F(req_level_state, 0, UINT32_MAX), F(unreq_level_state, 0, UINT32_MAX), F(trigdmlevel, S16), F(trigstatemap, U8),
    F(trigstatescreen, U8), F(triglvlpalette, S16), F(trigbosspalette, S16), F(trigquaketime, S16), F(trigwavytime, S16),
    F(trig_swjinxtime, S16), F(trig_itmjinxtime, S16), F(trig_shieldjinxtime, S16), F(trig_stuntime, S16),
    F(trig_bunnytime, S16), F(trig_pushtime, U8), F(prompt_cid, U16), F(fail_prompt_cid, U16), F(prompt_cs, U8),
    F(fail_prompt_cs, U8), F(prompt_x, S16), F(prompt_y, S16), F(trig_msgstr, S32), F(fail_msgstr, S32),
    Z(req_player_x), Z(req_player_y), Z(req_player_z), Z(req_player_jump), Z(dest_player_x), Z(dest_player_y),
    Z(dest_player_z), Z(player_bounce), F(req_player_dir, U8), F(dest_player_dir, S8), F(force_ice_combo, S32),
    Z(force_ice_vx), Z(force_ice_vy), Z(trig_gravity), Z(trig_terminal_v), F(play_music, S32), F(set_music_refresh, S8),
    F(viewport_cond_range, S16), F(chance_numerator, S32), F(chance_denominator, S32), F(sfx_pan, S16), F(sfx_volume, U8),
    F(sfx_frequency, S32), F(large_combo_copycat, U8)
};

#undef F
#undef Z
#undef S32
#undef S16
#undef S8
#undef U8
#undef U16

struct BitsField
{
    const char *name;
    Q30Bits *(*at)(Q30Trigger &);
};

const BitsField g_bits[] =
{
    { "trigger_flags", [](Q30Trigger &t) { return &t.flags; } },
    { "req_global_state", [](Q30Trigger &t) { return &t.req_global_state; } },
    { "unreq_global_state", [](Q30Trigger &t) { return &t.unreq_global_state; } },
    { "req_screen_state", [](Q30Trigger &t) { return &t.req_screen_state; } },
    { "unreq_screen_state", [](Q30Trigger &t) { return &t.unreq_screen_state; } },
    { "req_screen_ex_state", [](Q30Trigger &t) { return &t.req_screen_ex_state; } },
    { "unreq_screen_ex_state", [](Q30Trigger &t) { return &t.unreq_screen_ex_state; } }
};

std::string bits_text(const Q30Bits &b)
{
    static const char digits[] = "0123456789ABCDEF";
    size_t n = b.v.size();

    while(n > 0 && !b.v[n - 1])
        --n;

    std::string s;

    for(size_t i = 0; i < n; ++i)
    {
        s += digits[b.v[i] & 15];
        s += digits[b.v[i] >> 4];
    }

    return s;
}

bool text_bits(const std::string &s, Q30Bits &b)
{
    b.v.assign((s.size() + 1) / 2, 0);

    for(size_t i = 0; i < s.size(); ++i)
    {
        if(!isxdigit((unsigned char)s[i]))
            return false;

        const int d = isdigit((unsigned char)s[i]) ? s[i] - '0' : tolower((unsigned char)s[i]) - 'a' + 10;
        b.v[i / 2] |= (byte)(d << (i % 2 ? 4 : 0));
    }

    return true;
}

std::string quoted(const std::string &s)
{
    std::string o = "\"";

    for(size_t i = 0; i < s.size(); ++i)
    {
        const unsigned char c = (unsigned char)s[i];

        if(c == '"' || c == '\\')
        {
            o += '\\';
            o += (char)c;
        }
        else if(c < 0x20 || c > 0x7E)
        {
            char b[8];
            snprintf(b, sizeof(b), "\\u%04x", c);       // (3.0 has these as Latin-1 letters too)
            o += b;
        }
        else
            o += (char)c;
    }

    return o + "\"";
}

// A script number's text as 3.0 reads one: "-1.5"
int64_t text_fix(const std::string &s)
{
    const double d = atof(s.c_str()) * 10000.0;
    return (int64_t)(d < 0 ? d - 0.5 : d + 0.5);
}

// Just enough JSON: one object of texts, numbers, truths and lists of those.
struct Json
{
    struct Value
    {
        enum { NONE, TEXT, NUMBER, LIST } kind;
        std::string text;
        double number;
        std::vector<Value> list;

        Value() : kind(NONE), number(0) {}
    };

    const std::string &s;
    size_t at;
    std::string why;
    explicit Json(const std::string &text) : s(text), at(0) {}

    void blank()
    {
        while(at < s.size() && isspace((unsigned char)s[at]))
            ++at;
    }

    bool fail(const char *what)
    {
        char b[160];
        snprintf(b, sizeof(b), "%s (character %d)", what, (int)at + 1);
        why = b;
        return false;
    }

    bool take(char c)
    {
        blank();

        if(at >= s.size() || s[at] != c)
            return false;

        ++at;
        return true;
    }

    bool text(std::string &out)
    {
        out.clear();

        if(!take('"'))
            return fail("a text was expected");

        while(at < s.size() && s[at] != '"')
        {
            char c = s[at++];

            if(c == '\\' && at < s.size())
            {
                c = s[at++];

                switch(c)
                {
                case 'n': c = '\n'; break;
                case 't': c = '\t'; break;
                case 'r': c = '\r'; break;
                case 'b': c = '\b'; break;
                case 'f': c = '\f'; break;
                case 'u':
                    if(at + 4 > s.size())
                        return fail("the text ends too soon");

                    c = (char)strtol(s.substr(at, 4).c_str(), NULL, 16);
                    at += 4;
                    break;
                }
            }

            out += c;
        }

        if(at >= s.size())
            return fail("the text ends too soon");

        ++at;
        return true;
    }

    bool value(Value &v, int depth = 0)
    {
        v = Value();
        blank();

        if(at >= s.size())
            return fail("the text ends too soon");

        const char c = s[at];

        if(c == '"')
        {
            v.kind = Value::TEXT;
            return text(v.text);
        }

        if(c == '[' && depth < 4)
        {
            ++at;
            v.kind = Value::LIST;

            if(take(']'))
                return true;

            do
            {
                v.list.push_back(Value());

                if(!value(v.list.back(), depth + 1))
                    return false;
            }
            while(take(','));

            return take(']') || fail("a list isn't closed");
        }

        if(s.compare(at, 4, "true") == 0 || s.compare(at, 4, "null") == 0)
        {
            v.kind = c == 't' ? Value::NUMBER : Value::NONE;
            v.number = 1;
            at += 4;
            return true;
        }

        if(s.compare(at, 5, "false") == 0)
        {
            v.kind = Value::NUMBER;
            at += 5;
            return true;
        }

        char *end = NULL;
        v.number = strtod(s.c_str() + at, &end);

        if(end == s.c_str() + at)
            return fail("a value was expected");

        v.kind = Value::NUMBER;
        at = end - s.c_str();
        return true;
    }
};

} // namespace

std::string zq_trigger_copy(const Q30Trigger &t)
{
    static const Q30Trigger none;
    std::vector<std::string> v;
    Q30Trigger x = t, d = none;

    if(!t.label.empty())
        v.push_back("\"label\":" + quoted(t.label));

    for(size_t i = 0; i < sizeof(g_bits) / sizeof(g_bits[0]); ++i)
    {
        const std::string s = bits_text(*g_bits[i].at(x));

        if(!s.empty())
            v.push_back(quoted(g_bits[i].name) + ":" + quoted(s));
    }

    for(size_t i = 0; i < sizeof(g_fields) / sizeof(g_fields[0]); ++i)
    {
        const Field &f = g_fields[i];
        const int64_t n = f.get(t);

        if(n == f.get(d))
            continue;

        v.push_back(quoted(f.name) + ":" + (f.kind == K_FIX ? quoted(decimal((int)n)) : wide(n)));
    }

    for(int k = 0; k < 2; ++k)
    {
        std::vector<std::string> doors;
        bool any = false;

        for(int q = 0; q < 4; ++q)
        {
            const std::string s = bits_text(k ? t.unreq_screen_ex_door[q] : t.req_screen_ex_door[q]);
            any |= !s.empty();
            doors.push_back(quoted(s));
        }

        if(any)
            v.push_back(quoted(k ? "unreq_screen_ex_door" : "req_screen_ex_door") + ":[" + join(doors, ",") + "]");
    }

    if(t.trigtint[0] || t.trigtint[1] || t.trigtint[2])
        v.push_back("\"trigtint\":[" + num(t.trigtint[0]) + "," + num(t.trigtint[1]) + "," + num(t.trigtint[2]) + "]");

    return "{" + join(v, ",") + "}";
}

bool zq_trigger_paste(const std::string &text, Q30Trigger &out, std::string &why)
{
    Q30Trigger t;
    Json j(text);
    bool any = false;

    if(!j.take('{'))
    {
        why = "The clipboard holds no trigger. Copy one first, here or in 3.0's ZQuest.";
        return false;
    }

    if(!j.take('}'))
    {
        do
        {
            std::string key;
            Json::Value v;

            if(!j.text(key) || (!j.take(':') && !j.fail("':' was expected")) || !j.value(v))
            {
                why = "The clipboard's text couldn't be read: " + j.why + ".";
                return false;
            }

            bool known = false, good = false;

            if(key == "label")
            {
                known = true;
                good = v.kind == Json::Value::TEXT;
                t.label = v.text;
            }

            for(size_t i = 0; i < sizeof(g_bits) / sizeof(g_bits[0]) && !known; ++i)
                if(key == g_bits[i].name)
                {
                    known = true;
                    good = v.kind == Json::Value::TEXT && text_bits(v.text, *g_bits[i].at(t));
                }

            for(size_t i = 0; i < sizeof(g_fields) / sizeof(g_fields[0]) && !known; ++i)
                if(key == g_fields[i].name)
                {
                    const Field &f = g_fields[i];
                    known = true;
                    good = v.kind == Json::Value::NUMBER || (v.kind == Json::Value::TEXT && f.kind == K_FIX);
                    const double n = v.kind == Json::Value::TEXT ? (double)text_fix(v.text) : f.kind == K_FIX ? v.number * 10000 : v.number;

                    if(good && (n < (double)f.lo || n > (double)f.hi))
                        good = false;

                    if(good)
                        f.set(t, (int64_t)n);
                }

            if(key == "req_screen_ex_door" || key == "unreq_screen_ex_door")
            {
                known = true;
                good = v.kind == Json::Value::LIST && v.list.size() <= 4;

                for(size_t q = 0; good && q < v.list.size(); ++q)
                    good = v.list[q].kind == Json::Value::TEXT &&
                           text_bits(v.list[q].text, key[0] == 'u' ? t.unreq_screen_ex_door[q] : t.req_screen_ex_door[q]);
            }

            if(key == "trigtint")
            {
                known = true;
                good = v.kind == Json::Value::LIST && v.list.size() <= 3;

                for(size_t q = 0; good && q < v.list.size(); ++q)
                {
                    good = v.list[q].kind == Json::Value::NUMBER && fabs(v.list[q].number) < 32768;

                    if(good)
                        t.trigtint[q] = (short)v.list[q].number;
                }
            }

            if(known && !good)
            {
                why = "The clipboard's trigger has a value for '" + key + "' that can't be.";
                return false;
            }

            any |= known;       // (what a newer build added is left out)
        }
        while(j.take(','));

        if(!j.take('}'))
        {
            why = "The clipboard's text couldn't be read: its last '}' is missing.";
            return false;
        }

        if(!any)
        {
            why = "The clipboard's text is no trigger.";
            return false;
        }
    }

    out = t;
    return true;
}
