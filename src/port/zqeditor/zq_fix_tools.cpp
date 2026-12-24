// ZQuest's Tools > Fix Tools (Dear ImGui), upstream's of 2.55 and 3.0: the solidity of all liquid
// combos, the effect squares of all combos, main palette CSets copied to level palettes, the damage
// of pits and liquids, the old ways strings' margins and frames are read, and the green arrival
// squares turned into blue return squares or cleared. A port of upstream's onWaterSolidity,
// onEffectFix, onPalFix, onPitFix, onStrFix and onRemoveOldArrivalSquare (src/zq/zquest.cpp,
// dialog/palconvert.cpp, dialog/waterpit_convert.cpp).
//
// Also here: a level palette's own CSets 1, 5, 7 and 8 (2.55/3.0) in this editor.
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0, GPL; no jwin or Allegro
// code).

#include "precompiled.h" //always first

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_class.h"
#include "zq_misc.h"
#include "zsys.h"
#include "colors.h"
#include "zq_ask.h"
#include "zq_q255_store.h"
#include "zq_sections.h"
#include "zq_writers.h"

extern bool saved;
extern byte *colordata;
extern newcombo *combobuf;
extern PALETTE RAMpal;
extern FONT *lfont;
void setup_lcolors();                                       // zq_misc.cpp
void loadlvlpal(int level);
byte *q255_level_cset(int level, int k);                    // q255_media.cpp
bool zq255_q30_same(const Q30Combo &a, const Q30Combo &b);  // zqw_combos.cpp
void zq255_msg_wraps();                                     // zqw_basic.cpp: the strings' text wrapping again
int zq255_strings_version();                                // (the same) 0: no 2.55/3.0 strings

namespace
{

enum { CSET_BYTES = 48, RULE_CSET1_LEVEL = 303, RULE_OLD_MARGINS = 202, RULE_OLD_FRAME = 205 };

// ---- combos --------------------------------------------------------------------------------------

int combo_type(int i)
{
    return zq255.combos[i] ? zq255.combos[i]->type : combobuf[i].type;
}

// upstream's combo classes with the water property: Liquid, the swim warps and the dive warps
bool liquid(int type)
{
    return type == cWATER || type == cSWIMWARP || type == cDIVEWARP || (type >= cSWIMWARPB && type <= cDIVEWARPD);
}

// A combo's 2.55/3.0 data, made from its 2.53 numbers and upstream's defaults when it has none.
Q30Combo &data_of(int i)
{
    if(!zq255.combos[i])
    {
        Q30Combo *x = new Q30Combo();
        x->type = combobuf[i].type;
        x->flag = combobuf[i].flag == mfPUSHED ? (byte)104 : combobuf[i].flag;
        x->walk = (byte)(0xF0 | (combobuf[i].walk & 0x0F));
        q30_combo_store(i, x);
    }

    return *zq255.combos[i];
}

int fix_liquid(bool solid)
{
    int n = 0;

    for(int i = 0; i < MAXCOMBOS; ++i)
    {
        if(!liquid(combo_type(i)))
            continue;

        const byte was = combobuf[i].walk;
        combobuf[i].walk = (byte)((was & 0xF0) | (solid ? 0x0F : 0));

        if(zq255.combos[i])
            zq255.combos[i]->walk = (byte)((zq255.combos[i]->walk & 0xF0) | (solid ? 0x0F : 0));

        n += combobuf[i].walk != was ? 1 : 0;
    }

    return n;
}

// upstream's newcombo::is_blank(true): nothing set but, perhaps, the effect squares
bool blank(int i)
{
    const newcombo &c = combobuf[i];

    if(c.tile || c.flip || (c.walk & 0x0F) || c.type || c.csets || c.frames || c.speed || c.nextcombo || c.nextcset || c.flag ||
       c.skipanim || c.nexttimer || c.skipanimy || c.animflags)
        return false;

    if(!zq255.combos[i])
        return true;

    Q30Combo x = *zq255.combos[i], plain = Q30Combo();
    x.walk = plain.walk = 0xF0;
    return zq255_q30_same(x, plain);
}

int fix_effect(bool all)
{
    int n = 0;

    for(int i = 0; i < MAXCOMBOS; ++i)
    {
        Q30Combo *x = zq255.combos[i];      // (one with no data of its own has them all)

        if(!x || (x->walk & 0xF0) == 0xF0 || (!all && !blank(i)))
            continue;

        x->walk |= 0xF0;
        ++n;
    }

    return n;
}

enum { PIT_PITS = 1, PIT_LIQUID = 2, PIT_LAVA = 4, PIT_NONZERO = 8, PIT_WARPS = 16 };

int fix_pits(int what, int from, int to, int damage)
{
    int n = 0;

    for(int i = from; i <= to && i < MAXCOMBOS; ++i)
    {
        const int type = combo_type(i);
        const bool pit = type == 163;       // upstream's cPITFALL
        const Q30Combo *x = zq255.combos[i];
        const bool flag1 = x && (x->usrflags & 1);
        const long now = x ? x->attributes[0] : 0;

        if(!(pit && (what & PIT_PITS)) && !(type == cWATER && !flag1 && (what & PIT_LIQUID)) &&
           !(type == cWATER && flag1 && (what & PIT_LAVA)))
            continue;

        if((pit && flag1 && !(what & PIT_WARPS)) || (now != 0 && !(what & PIT_NONZERO)) || now == damage * 10000)
            continue;

        data_of(i).attributes[0] = damage * 10000;
        ++n;
    }

    return n;
}

// ---- level palettes -------------------------------------------------------------------------------

// Where CSet cset of a level's palette is (upstream's getPalPointer), NULL when it has none of its own.
byte *level_cset(int level, int cset)
{
    static const int own[4] = { 1, 5, 7, 8 };

    if(cset >= 2 && cset <= 4)
        return colordata + CSET(level * pdLEVEL + poLEVEL + cset - 2) * 3;

    if(cset == 9)
        return colordata + CSET(level * pdLEVEL + poLEVEL + 3) * 3;

    for(int k = 0; k < 4; ++k)
        if(own[k] == cset)
            return zq255_quest_is_newer() ? q255_level_cset(level, k) : NULL;

    return NULL;
}

int fix_palettes(int csets, int from, int to)
{
    int n = 0;

    for(int q = from; q <= to && q < MAXLEVELS; ++q)
        for(int c = 0; c < 12; ++c)
        {
            byte *d = (csets & (1 << c)) ? level_cset(q, c) : NULL;

            if(!d || !memcmp(d, colordata + CSET(c) * 3, CSET_BYTES))
                continue;

            memcpy(d, colordata + CSET(c) * 3, CSET_BYTES);
            ++n;
        }

    return n;
}

void hash_level_csets(uint64_t *h)
{
    if(!zq255_quest_is_newer())
        return;

    for(int q = 0; q < MAXLEVELS; ++q)
        for(int k = 0; k < 4; ++k)
            if(const byte *p = q255_level_cset(q, k))
                zq_hash_add(h, p, CSET_BYTES);
}

ZqStoreHashRegistration g_hash_level_csets(ID_CSETS, hash_level_csets);

// ---- strings --------------------------------------------------------------------------------------

bool rule_of(const ZqRuleSection &s, int bit)
{
    return bit / 8 < (int)s.total && ((s.rules[bit / 8] >> (bit & 7)) & 1);
}

bool rule_off(int bit, std::string &why)
{
    ZqRuleSection s;

    if(!zq255_rules_get(s))
    {
        why = "this quest's rules can't be edited this way";
        return false;
    }

    s.rules[bit / 8] &= (byte)~(1 << (bit & 7));
    return zq255_rules_put(s, why);
}

// which: 1 the margins, 2 the frames. "" when done.
std::string fix_strings(int which)
{
    std::string why;

    if((which & 1) && !rule_off(RULE_OLD_MARGINS, why))
        return why;

    if(which & 2)
    {
        if(!rule_off(RULE_OLD_FRAME, why))
            return why;

        zq255.string_frames_fixed = true;   // the save makes each frame 16 pixels wider and higher
    }

    zq255_msg_wraps();
    return "";
}

// ---- arrival squares ------------------------------------------------------------------------------

enum { ARR_OVERWRITE, ARR_IGNORE, ARR_FIND_IGNORE, ARR_FIND_OVERWRITE, ARR_NONE };

bool has_arrival(const mapscr &s)
{
    return (s.valid & mVALID) && (s.warparrivalx || s.warparrivaly);
}

bool arrival_conflicts()
{
    for(size_t i = 0; i < TheMaps.size(); ++i)
        if(has_arrival(TheMaps[i]) && (TheMaps[i].warpreturnx[0] || TheMaps[i].warpreturny[0]))
            return true;

    return false;
}

int clear_arrivals()
{
    int n = 0;

    for(size_t i = 0; i < TheMaps.size(); ++i)
        if(has_arrival(TheMaps[i]))
        {
            TheMaps[i].warparrivalx = TheMaps[i].warparrivaly = 0;
            ++n;
        }

    set_bit(quest_rules, qr_NOARRIVALPOINT, 1);
    return n;
}

int replace_arrivals(int mode)
{
    int n = 0;

    for(size_t i = 0; i < TheMaps.size(); ++i)
    {
        mapscr &s = TheMaps[i];

        if(!has_arrival(s))
            continue;

        int at = 0;

        if(s.warpreturnx[0] || s.warpreturny[0])
        {
            if(mode == ARR_IGNORE)
                continue;

            if(mode != ARR_OVERWRITE)
            {
                for(int q = 1; q < 4 && !at; ++q)
                    if(!s.warpreturnx[q] && !s.warpreturny[q])
                        at = q;

                if(!at && mode == ARR_FIND_IGNORE)
                    continue;
            }
        }

        s.warpreturnx[at] = s.warparrivalx;
        s.warpreturny[at] = s.warparrivaly;
        s.warparrivalx = s.warparrivaly = 0;
        ++n;
    }

    set_bit(quest_rules, qr_NOARRIVALPOINT, 1);
    return n;
}

void changed(const char *title, int n, const char *what)
{
    char b[160];

    if(n)
        saved = false;

    snprintf(b, sizeof(b), "%d %s changed.", n, what);
    zq_tell(title, b);
}

} // namespace

// ---- a level's own CSets in the editor --------------------------------------------------------------

// The quest's levels have CSets 1, 5, 7 and 8 of their own, and a rule uses at least one of them.
bool zq255_level_csets_used()
{
    if(!zq255_quest_is_newer() || !q255_level_cset(0, 0))
        return false;

    for(int k = 0; k < 4; ++k)
        if((RULE_CSET1_LEVEL + k) / 8 < (int)zq255.rules.size() && get_bit(&zq255.rules[0], RULE_CSET1_LEVEL + k))
            return true;

    return false;
}

// loadlvlpal (zq_misc.cpp): those the rules use, over the main palette's.
void zq255_load_level_csets(int level)
{
    static const int own[4] = { 1, 5, 7, 8 };

    if(!zq255_level_csets_used())
        return;

    for(int k = 0; k < 4; ++k)
    {
        byte *si = get_bit(&zq255.rules[0], RULE_CSET1_LEVEL + k) ? q255_level_cset(level, k) : NULL;

        for(int i = 0; si && i < 16; ++i, si += 3)
            RAMpal[CSET(own[k]) + i] = _RGB(si);
    }
}

// The palette editor's (zq_cset.cpp): those four to a place of their own past the palettes
// (out false), or back from there.
void zq255_edit_level_csets(int level, bool back)
{
    for(int k = 0; k < 4; ++k)
        if(byte *p = q255_level_cset(level, k))
        {
            byte *room = colordata + (newerpdTOTAL + k) * CSET_BYTES;
            memcpy(back ? p : room, back ? room : p, CSET_BYTES);
        }
}

void zq255_copy_level_csets(int from, int to)
{
    if(!zq255_quest_is_newer())
        return;

    for(int k = 0; k < 4; ++k)
        if(q255_level_cset(from, k) && q255_level_cset(to, k))
            memcpy(q255_level_cset(to, k), q255_level_cset(from, k), CSET_BYTES);
}

// ---- the menu's entries ---------------------------------------------------------------------------

int onWaterSolidity()
{
    restore_mouse();
    ZqAsk a;
    a.title = "Water Conversion";
    a.text = "Forcibly set the solidity of all 'Liquid' combos in the quest?";
    a.buttons = { "Solid", "Non-Solid", "Cancel" };
    const int r = zq_ask(a);

    if(r < 2)
        changed("Water Conversion", fix_liquid(r == 0), "combos");

    return D_O_K;
}

int onEffectFix()
{
    restore_mouse();

    if(!zq255_quest_is_newer())
        return D_O_K;

    ZqAsk a;
    a.title = "Effect Square Conversion";
    a.text = "Forcibly fill the green effect square of all combos in the quest?";
    a.buttons = { "All", "Blank Only", "Cancel" };
    const int r = zq_ask(a);

    if(r < 2)
        changed("Effect Square Conversion", fix_effect(r == 0), "combos");

    return D_O_K;
}

int onPalFix()
{
    static int csets = 0, from = 0, to = MAXLEVELS - 1;     // as last set
    static const int order[8] = { 1, 2, 3, 4, 5, 7, 8, 9 };
    static const char *names[8] = { "CSet 1", "CSet 2", "CSet 3", "CSet 4", "CSet 5", "CSet 7", "CSet 8", "CSet 9" };
    restore_mouse();
    ZqAsk a;
    a.title = "Convert Palette";
    a.text = "Please tick all the csets you wish to port to level palettes, as well as a range of level palettes to port to.";
    std::vector<int> cs;

    for(int k = 0; k < 8; ++k)
        if(level_cset(0, order[k]))
        {
            ZqAskCheck c = { names[k], (csets & (1 << order[k])) != 0 };
            a.checks.push_back(c);
            cs.push_back(order[k]);
        }

    ZqAskNum f = { "From", from, 0, MAXLEVELS - 1, true }, t = { "To", to, 0, MAXLEVELS - 1, true };
    a.nums.push_back(f);
    a.nums.push_back(t);
    a.buttons = { "OK", "Cancel" };

    if(zq_ask(a) != 0)
        return D_O_K;

    csets = 0;

    for(size_t k = 0; k < cs.size(); ++k)
        csets |= a.checks[k].on ? 1 << cs[k] : 0;

    from = zc_min(a.nums[0].value, a.nums[1].value);
    to = zc_max(a.nums[0].value, a.nums[1].value);
    const int n = fix_palettes(csets, from, to);
    setup_lcolors();
    loadlvlpal(Color);
    refresh(rALL);
    changed("Convert Palette", n, "CSets");
    return D_O_K;
}

int onPitFix()
{
    static int what = 0, from = 0, to = MAXCOMBOS - 1, damage = 4;      // as last set
    static const char *names[5] = { "Pitfall", "Liquid (Non-Lava)", "Liquid (Lava)", "Includes Non-Zero Damage Combos",
                                    "Includes Warp Pitfalls" };
    restore_mouse();

    if(!zq255_quest_is_newer())
        return D_O_K;

    ZqAsk a;
    a.title = "Combo Damage Convert";
    a.text = "Please tick the combo types you wish to set the damage of, as well as a range of combos to port to and the damage "
             "you wish to set.";

    for(int k = 0; k < 5; ++k)
    {
        ZqAskCheck c = { names[k], (what & (1 << k)) != 0 };
        a.checks.push_back(c);
    }

    ZqAskNum d = { "Damage", damage, 0, 65535, false }, f = { "From", from, 0, MAXCOMBOS - 1, false },
           t = { "To", to, 0, MAXCOMBOS - 1, false };
    a.nums.push_back(d);
    a.nums.push_back(f);
    a.nums.push_back(t);
    a.buttons = { "OK", "Cancel" };

    if(zq_ask(a) != 0)
        return D_O_K;

    what = 0;

    for(int k = 0; k < 5; ++k)
        what |= a.checks[k].on ? 1 << k : 0;

    damage = a.nums[0].value;
    from = zc_min(a.nums[1].value, a.nums[2].value);
    to = zc_max(a.nums[1].value, a.nums[2].value);
    changed("Combo Damage Convert", fix_pits(what, from, to, damage), "combos");
    return D_O_K;
}

int onStrFix()
{
    restore_mouse();
    ZqRuleSection s;

    if(!zq255_quest_is_newer() || !zq255_rules_get(s))
        return D_O_K;

    // what the quest's own versions switch on whatever its rules say
    const int v = zq255_strings_version();
    const bool margins_kept = v > 0 && v < 7, frame_kept = zq_quest_file.build < 50;
    const bool margins = rule_of(s, RULE_OLD_MARGINS), frame = rule_of(s, RULE_OLD_FRAME);
    int which = 0;

    if(margins && !margins_kept)
    {
        ZqAsk a;
        a.title = "Fix: Old Margins";
        a.text = "Fixing margins may cause strings that used to spill outside the textbox to instead be cut off. Are you sure?";
        a.buttons = { "Yes", "No" };
        which |= zq_ask(a) == 0 ? 1 : 0;
    }

    if(frame && !frame_kept)
    {
        ZqAsk a;
        a.title = "Fix: Old Frame Size";
        a.text = "This will fix the frame size of all strings. No visual changes should occur, as the string width/height will be "
                 "fixed, but the compat QR will also be unchecked.";
        a.buttons = { "Yes", "No" };
        which |= zq_ask(a) == 0 ? 2 : 0;
    }

    if(which)
    {
        const std::string why = fix_strings(which);
        saved = false;

        if(!why.empty())
            zq_tell("Old Strings Fix", "Not done: " + why + ".");
    }
    else if(margins_kept || frame_kept)
        zq_tell("Old Strings Fix", "This quest's version always reads its strings the old way. Save it for a newer version first.");
    else if(!margins && !frame)
        zq_tell("Old Strings Fix", "The strings are up to date.");

    return D_O_K;
}

int onRemoveOldArrivalSquare()
{
    restore_mouse();
    ZqAsk a;
    a.title = "Arrival Square Removal";
    a.text = "Clear the old green 'Arrival' squares for the whole quest?\n(There will be no further confirmation, and this operation "
             "cannot be undone)";
    a.buttons = { "Replace With Blue Return Square", "Clear Completely", "Cancel" };
    const int r = zq_ask(a);
    int n = 0, mode = ARR_OVERWRITE;

    if(r == 2)
        return D_O_K;

    if(r == 1)
        n = clear_arrivals();
    else
    {
        if(arrival_conflicts())
        {
            ZqAsk c;
            c.title = "Handle Conflicts";
            c.text = "Warp Square A is not available for all screens that have arrival squares. How should this be handled?";
            c.help = "Overwrite A: Replace the existing warp return square A with the position of the green arrival square\n"
                     "Ignore: Do nothing if warp return square A exists\n"
                     "Find Space or Ignore: Choose another, unused, square to set to the position of the green arrival square. If none "
                     "are unused, 'Ignore' instead.\n"
                     "Find Space or Overwrite: Choose another, unused square to set to the position of the green arrival square. If "
                     "none are unused, 'Overwrite A' instead.\n"
                     "Cancel: Don't do anything";
            c.buttons = { "Overwrite A", "Ignore", "Find Space or Ignore", "Find Space or Overwrite A", "Cancel" };
            mode = zq_ask(c);

            if(mode == ARR_NONE)
                return D_O_K;
        }

        n = replace_arrivals(mode);
    }

    saved = false;      // (the rule too)
    refresh(rALL);
    changed("Arrival Square Removal", n, "screens");
    return D_O_K;
}

// ---- the test switch (-qst-fix-test, zquest.cpp) ----------------------------------------------------

// Every fix on the open quest, each with what it changed. 0 when all did.
int zq_fix_tools_test(FILE *f)
{
    int bad = 0;
    const bool newer = zq255_quest_is_newer();
    fprintf(f, "newer %d, level CSets %d, used %d\n", newer ? 1 : 0, newer && q255_level_cset(0, 0) ? 1 : 0,
            zq255_level_csets_used() ? 1 : 0);
    int n = fix_liquid(true), m = fix_liquid(false);
    fprintf(f, "liquid: solid %d, then non-solid %d, again %d\n", n, m, fix_liquid(false));

    for(int i = 0; i < MAXCOMBOS; ++i)
        if(liquid(combo_type(i)) && ((combobuf[i].walk & 0x0F) || (zq255.combos[i] && (zq255.combos[i]->walk & 0x0F))))
            ++bad;

    if(newer)
    {
        n = fix_effect(false);
        m = fix_effect(true);
        fprintf(f, "effect squares: blank ones %d, the rest %d, again %d\n", n, m, fix_effect(true));
        n = fix_pits(PIT_PITS | PIT_LIQUID | PIT_LAVA, 0, MAXCOMBOS - 1, 4);
        m = fix_pits(PIT_PITS | PIT_LIQUID | PIT_LAVA | PIT_NONZERO | PIT_WARPS, 0, MAXCOMBOS - 1, 6);
        fprintf(f, "pits and liquids: damage 4 for %d without, then 6 for all %d\n", n, m);

        for(int i = 0; i < MAXCOMBOS; ++i)
            if((combo_type(i) == 163 || combo_type(i) == cWATER) && data_of(i).attributes[0] != 60000)
                ++bad;
    }

    n = fix_palettes(0x3BE, 3, 5);
    fprintf(f, "palettes 3 to 5: %d CSets, again %d\n", n, fix_palettes(0x3BE, 3, 5));

    if(newer)
    {
        ZqRuleSection s;

        if(zq255_rules_get(s))
        {
            const int v = zq255_strings_version();
            const int which = (rule_of(s, RULE_OLD_MARGINS) && v >= 7 ? 1 : 0) | (rule_of(s, RULE_OLD_FRAME) && zq_quest_file.build >= 50 ? 2 : 0);
            const std::string why = which ? fix_strings(which) : std::string();
            fprintf(f, "strings (version %d, build %d): margins %d, frames %d %s; first frames %dx%d %dx%d\n", v, (int)zq_quest_file.build,
                    which & 1, which >> 1, why.c_str(), (int)MsgStrings[1].w, (int)MsgStrings[1].h, (int)MsgStrings[2].w, (int)MsgStrings[2].h);
            bad += why.empty() ? 0 : 1;
        }
    }

    int had = 0, left = 0;

    for(size_t i = 0; i < TheMaps.size(); ++i)
        had += has_arrival(TheMaps[i]) ? 1 : 0;

    const bool conflicts = arrival_conflicts();
    n = replace_arrivals(ARR_FIND_IGNORE);

    for(size_t i = 0; i < TheMaps.size(); ++i)
        left += has_arrival(TheMaps[i]) ? 1 : 0;

    fprintf(f, "arrival squares: %d, conflicts %d, moved %d, left %d, cleared %d\n", had, conflicts ? 1 : 0, n, left, clear_arrivals());
    bad += had != n + left ? 1 : 0;
    fprintf(f, "wrong: %d\n", bad);
    return bad;
}
