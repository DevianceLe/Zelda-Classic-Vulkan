// 3.0 combo triggers and combo extras. See q30_triggers.h.

#include "precompiled.h" //always first
#include "zc_rng.h"       // the game's random numbers (2.55/3.0: upstream's generators)
#include "q30_math.h"     // upstream's deterministic trig (2.55/3.0)

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include <algorithm>
#include <map>
#include <set>

#include "zelda.h"
#include "link.h"
#include "maps.h"
#include "guys.h"
#include "items.h"
#include "weapons.h"
#include "decorations.h"
#include "sfx.h"
#include "tiles.h"
#include "zc_sys.h"
#include "pal.h"
#include "q30.h"
#include "q30_triggers.h"
#include "q30_scripts.h"
#include "q30_regions.h"
#include "q30_show.h"
#include "q30_screen_gravity.h"
#include "q30_inst_over.h"
#include "zscriptversion.h"

const Q30GuyData *q30_guy_data(int guy);    // q30_scripts_data.h

extern word quest_header_zelda_version;
extern int q255_header_build;           // q255_basic.cpp
extern newcombo *combobuf;
extern LinkClass Link;
extern sprite_list guys, Lwpns, Ewpns, items, decorations;
extern std::vector<mapscr> TheMaps;
extern word map_count;
void playLevelMusic();
bool usekey();
extern word msg_count;
extern bool darkroom, naturaldark;
extern int directWpn;               // link.cpp: the item Link attacks with directly (-1: none)
extern int q30_shooter_sprite;      // weapons.cpp
extern bool q30_shooter_sprite_used;

// (a string that has finished printing doesn't, though it's still on the screen: upstream's msgstr::active)
static bool msgstr_blocking_step()
{
    return msg_active && get_bit(quest_rules, qr_MSGFREEZE);
}

// A save point combo's own save menu (q30_scripts_sys.h): false when it names none
bool q30_savemenu_save_point(int menu, bool continue_point);
bool save_game(bool savepoint, int type);   // title.cpp

// 2.55/3.0 scripts' saved portals (q30_scripts_sys.h): kept in the state array below as kind 9
void q30_saved_portals_store(std::vector<long> &out);
void q30_saved_portals_load(const std::vector<long> &kv);

// ---- data ----------------------------------------------------------------------------


extern int (*zc_cs2_cset)(int cset, int cofs);     // tiles.cpp
extern bool (*zc_tiles_rule)(int id);               // tiles.cpp: upstream's combo animation and
extern int (*zc_combo_delay)(int cid);              // CSet 2 flash for 2.55/3.0 quests
extern int (*zc_combo_cs2_flash)(int cid);
extern int (*zc_global_frame)();
extern int q30_game_frame_base;                     // zelda.cpp

int q30_weapon_data_burn(long uid);         // q30_weapon_fx.h: the levels a weapon's flags burn with
int q30_weapon_imitates(weapon *w);         // q30_weapon_fx.h: the weapon type it acts as (0 none)
bool q30_weapon_no_collision(weapon *w);    // q30_weapon_fx.h: a still weapon that touches nothing
void q30_combo_sprite_at(int x, int y, int spr);   // below: upstream's comboSprite, or clippings (-2 to -4)
int q30_wpn_trigger_burn(long uid);         // below: the levels combo triggers lit it with
bool q30_using_active_shield(int itm);      // link.cpp: an active shield raised
int q30_current_shield(bool require_active);    // link.cpp: upstream's getCurrentShield
int q30_weapon_lift_data(weapon *w, int *time, long *height);  // q30_weapon_fx.h: its LiftLevel, LiftTime, LiftHeight
extern bool q30_weapon_still_hits;  // q30_weapon_fx.h: WFLAG_NO_COLL_WHEN_STILL is ignored while set

namespace
{

Q30Combo *g_combos[MAXCOMBOS];
byte g_rules[256];
bool g_rules_known = false;
bool g_scripts_pending = false;     // q30_clear_tables runs after the combo section is read

} // namespace

void q30_combos_clear()
{
    q30_cutscene_clear();
    q30_lift_reset();

for(int i = 0; i < MAXCOMBOS; ++i)
    {
        delete g_combos[i];
        g_combos[i] = NULL;
    }
}

void q30_combo_store(int id, Q30Combo *data)
{
    if(id < 0 || id >= MAXCOMBOS)
    {
        delete data;
        return;
    }

    delete g_combos[id];
    g_combos[id] = data;
    g_scripts_pending = true;
}

// For tiles.cpp's combo animation and drawing (2.55/3.0): 3.0's delay before a combo's first frame
// and its CSet 2 flash duration (0 without them), and upstream's global_frame (it runs one behind
// our frame counter and starts over with the game, as the wavy rooms count it in zc_sys.cpp).
static int q30_combo_delay(int cid)
{
    const Q30Combo *c = q30_combo(cid);
    return c ? c->delay : 0;
}

static int q30_combo_cs2_flash(int cid)
{
    const Q30Combo *c = q30_combo(cid);
    return c ? c->cs2_flash_duration : 0;
}

static int q30_global_frame()
{
    return frame - q30_game_frame_base;     // (both step at the end of the frame; combos draw before that)
}

// upstream's WRAP_CS2 for a 2.55/3.0 quest's combo cset 2 offset (tiles.cpp): signed, the cset
// wrapping at 14, or at 16 under qr_OLDCS2; 2.53 quests: the plain sum
static int q30_cs2_cset(int cset, int cofs)
{
    if(quest_header_zelda_version < 0x255 || !g_rules_known)
        return cset + cofs;

    if(cofs & 8)
        cofs -= 16;

    return get_bit(g_rules, 241) ? (cset + cofs + 16) % 16 : (cset + cofs + 14) % 14;
}

static void q30_set_version_rules();    // by what the quest was saved in (with q30_version_rule)

void q30_set_quest_rules(const byte *rules, size_t bytes)
{
    memset(g_rules, 0, sizeof(g_rules));
    memcpy(g_rules, rules, zc_min(bytes, sizeof(g_rules)));
    g_rules_known = true;
    q30_set_version_rules();
    zc_cs2_cset = q30_cs2_cset;
    zc_tiles_rule = q30_quest_rule;
    zc_combo_delay = q30_combo_delay;
    zc_combo_cs2_flash = q30_combo_cs2_flash;
    zc_global_frame = q30_global_frame;

    if(getenv("ZC_Q30_TRACE"))     // diagnostics: the upstream rule numbers the quest sets
    {
        std::string on;
        char num[16];

        for(int i = 0; i < (int)sizeof(g_rules) * 8; ++i)
            if(get_bit(g_rules, i))
            {
                sprintf(num, " %d", i);
                on += num;
            }

        al_trace("q30: quest rules set:%s\n", on.c_str());
    }
}

const Q30Combo *q30_combo(int id)
{
    if(quest_header_zelda_version < 0x255 || id < 0 || id >= MAXCOMBOS)
        return NULL;

    return g_combos[id];
}

// For a script's write to a combo's 3.0 fields: its entry, made now if the quest gave it none
// (holding what the fallbacks for a combo without one give).
Q30Combo *q30_combo_for_write(int id)
{
    if(quest_header_zelda_version < 0x255 || id < 0 || id >= MAXCOMBOS)
        return NULL;

    if(!g_combos[id])
    {
        g_combos[id] = new Q30Combo;
        g_combos[id]->type = combobuf[id].type;
        g_combos[id]->flag = (byte)q30_flag_number(combobuf[id].flag);
        g_combos[id]->walk = combobuf[id].walk | 0xF0;
    }

    return g_combos[id];
}

// A script's view of a combo's type, inherent flag and solid and effect squares (combodata->Type,
// Flag, Walk, Effect and the Screen->Combo?[] arrays; `what` 0..3 in that order), in upstream's
// numbers. 2.53's combobuf holds the type and flag only where 2.53 has them (else none) and the
// solid squares; a 3.0 combo's own type and flag and its effect squares are in its entry, which the
// 3.0 code reads when there is one. A write keeps the two alike.
int q30_script_combo_get(int id, int what)
{
    if(id < 0 || id >= MAXCOMBOS)
        return 0;

    const Q30Combo *c = q30_combo(id);

    switch(what)
    {
    case 0:  return c ? c->type : combobuf[id].type;
    case 1:  return c ? c->flag : q30_flag_number(combobuf[id].flag);
    case 2:  return (c ? c->walk : combobuf[id].walk) & 0x0F;
    default: return c ? (c->walk >> 4) : 0x0F;
    }
}

void q30_script_combo_set(int id, int what, int value)
{
    if(quest_header_zelda_version < 0x255 || id < 0 || id >= MAXCOMBOS)
        return;

    Q30Combo *c = g_combos[id];

    switch(what)
    {
    case 0:
        value = vbound(value, 0, 255);

        if(c || value >= cMAX)
            q30_combo_for_write(id)->type = (byte)value;

        combobuf[id].type = value >= cMAX ? cNONE : value;
        break;

    case 1:
        value &= 0xFF;

        if(c || value >= mfMAX)
            q30_combo_for_write(id)->flag = (byte)value;

        combobuf[id].flag = (byte)q30_flag_number(value);
        break;

    case 2:
        combobuf[id].walk = (combobuf[id].walk & ~0x0F) | (value & 0x0F);

        if(c)
            c->walk = (c->walk & 0xF0) | (value & 0x0F);
        break;

    default:
        c = q30_combo_for_write(id);
        c->walk = (c->walk & 0x0F) | ((value & 0x0F) << 4);
        break;
    }
}

int q30_combo_type(int id)
{
    const Q30Combo *c = q30_combo(id);
    return c ? c->type : combobuf[id].type;
}

int q30_combo_flag(int id)
{
    const Q30Combo *c = q30_combo(id);
    return c ? c->flag : q30_flag_number(combobuf[id].flag);
}

bool q30_only_gentrig(int id)
{
    const Q30Combo *c = q30_active() ? q30_combo(id) : NULL;
    return c && c->only_gentrig;
}

// A histogram of what the quest uses, for ZC_Q30_TRIGSTATS=1.
// ZC_Q255_DUMP_USE: where the quest's slopes and standing combos are placed
void q30_slope_audit()
{
    int standing = 0, withz = 0, dive = 0, swblock = 0, shown = 0;

    for(size_t n = 0; n < TheMaps.size(); ++n)
    {
        const mapscr &m = TheMaps[n];

        if(!(m.valid & mVALID))
            continue;

        for(int layer = -1; layer < 6; ++layer)
        {
            const mapscr *s = &m;

            if(layer >= 0)
            {
                if(m.layermap[layer] <= 0)
                    continue;

                size_t at = (m.layermap[layer] - 1) * MAPSCRS + m.layerscreen[layer];

                if(at >= TheMaps.size())
                    continue;

                s = &TheMaps[at];
            }

            for(size_t p = 0; p < s->data.size(); ++p)
            {
                int cid = s->data[p];
                const Q30Combo *c = q30_combo(cid);

                if(!c)
                    continue;

                if(c->type == Q30C_SLOPE)
                    al_trace("slope map %d scr %d layer %d pos %d cid %d (%d,%d)-(%d,%d) slip %d usr %x side %d\n", (int)(n / MAPSCRS), (int)(n % MAPSCRS), layer, (int)p, cid,
                             (int)(c->attributes[16] / 10000), (int)(c->attributes[17] / 10000), (int)(c->attributes[18] / 10000), (int)(c->attributes[19] / 10000),
                             (int)c->attributes[0], (unsigned)c->usrflags, (m.flags7 & fSIDEVIEW) ? 1 : 0);

                if(c->genflags & 4)
                    ++standing;

                if(c->z_height || c->z_step_height)
                    ++withz;

                if(c->type == Q30C_CSWITCHBLOCK && (c->usrflags & 0x100))
                    ++swblock;

                if(((c->genflags & 4) || (c->type == Q30C_CSWITCHBLOCK && (c->usrflags & 0x100))) && shown < 12 && (p == 0 || s->data[p - 1] != cid))
                {
                    ++shown;
                    al_trace("zheight audit place: map %d scr %d layer %d pos %d cid %d type %d walk %x gen %x usr %x z %ld step %ld a2 %ld a3 %ld\n", (int)(n / MAPSCRS), (int)(n % MAPSCRS),
                             layer, (int)p, cid, (int)c->type, (unsigned)c->walk, (unsigned)c->genflags, (unsigned)c->usrflags, (long)c->z_height, (long)c->z_step_height,
                             (long)c->attributes[2], (long)c->attributes[3]);
                }

                if(c->dive_under_level)
                    ++dive;
            }
        }

        for(int i = 0; i < m.ffc_count(); ++i)
            if(m.ffdata[i] && q30_combo_type(m.ffdata[i]) == Q30C_SLOPE)
                al_trace("slope ffc map %d scr %d ffc %d cid %d flags %x side %d\n", (int)(n / MAPSCRS), (int)(n % MAPSCRS), i, m.ffdata[i], (unsigned)m.ffflags[i], (m.flags7 & fSIDEVIEW) ? 1 : 0);
    }

    int t_stand = 0, t_z = 0, t_swb = 0, t_dive = 0;

    for(int i = 0; i < MAXCOMBOS; ++i)
        if(const Q30Combo *c = q30_combo(i))
        {
            if(c->genflags & 4) ++t_stand;
            if(c->z_height || c->z_step_height) ++t_z;
            if(c->type == Q30C_CSWITCHBLOCK && (c->usrflags & 0x100)) ++t_swb;
            if(c->dive_under_level) ++t_dive;
        }

    al_trace("standing audit: standing %d withz %d dive %d swblock %d | table: standing %d withz %d swblock %d dive %d\n", standing, withz, dive, swblock, t_stand, t_z, t_swb, t_dive);

    // ZC_Q30_STAND_MAP=map,screen: that screen's solidity (layers 0-2) as a grid, to plan test runs.
    // '.' open, '#' solid, '+' partly solid, 'B' a raised combo that can be stood on, 'b' one not solid
    if(const char *spec = getenv("ZC_Q30_STAND_MAP"))
    {
        int mp = 0, sc = 0;
        sscanf(spec, "%d,%d", &mp, &sc);
        const size_t at = (size_t)mp * MAPSCRS + sc;

        for(int dm = 0; dm < MAXDMAPS; ++dm)
            if(DMaps[dm].map == mp && (dm == 0 || DMaps[dm - 1].map != mp))
                al_trace("stand map: dmap %d uses map %d (xoff %d, type %d)\n", dm, mp, (int)DMaps[dm].xoff, (int)(DMaps[dm].type & dmfTYPE));

        if(at < TheMaps.size())
        {
            const mapscr &m = TheMaps[at];

            for(int row = 0; row < 11; ++row)
            {
                char line[40];

                for(int col = 0; col < 16; ++col)
                {
                    const int p2 = row * 16 + col;
                    int solid = 0;
                    char ch = 0;

                    for(int layer = -1; layer < 2; ++layer)
                    {
                        const mapscr *ls = &m;

                        if(layer >= 0)
                        {
                            if(m.layermap[layer] <= 0)
                                continue;

                            const size_t lat = (size_t)(m.layermap[layer] - 1) * MAPSCRS + m.layerscreen[layer];

                            if(lat >= TheMaps.size() || TheMaps[lat].data.size() <= (size_t)p2)
                                continue;

                            ls = &TheMaps[lat];
                        }

                        if(ls->data.size() <= (size_t)p2)
                            continue;

                        const int cid = ls->data[p2];
                        const Q30Combo *c = q30_combo(cid);
                        const int w = c ? c->walk : combobuf[cid].walk;
                        solid |= w & 15;

                        if(c && ((c->genflags & 4) || (c->type == Q30C_CSWITCHBLOCK && (c->usrflags & 0x100))))
                            ch = (w & 0xFF) == 0xFF ? 'B' : 'b';
                    }

                    line[col] = ch ? ch : solid == 0 ? '.' : solid == 15 ? '#' : '+';
                }

                line[16] = 0;
                char ids[120];
                ids[0] = 0;

                for(int col = 0; col < 16 && m.data.size() >= 176; ++col)
                    sprintf(ids + strlen(ids), " %5d", (int)m.data[row * 16 + col]);

                al_trace("stand map %d,%d row %2d: %s %s\n", mp, sc, row, line, ids);
            }
        }
    }

    // screens with switch-hook targets, pits and push blocks, to find test screens
    for(size_t n = 0; n < TheMaps.size(); ++n)
    {
        const mapscr &m = TheMaps[n];

        if(!(m.valid & mVALID))
            continue;

        int sw = 0, sw_push = 0, push = 0, pits = 0, holes = 0, trigs = 0;

        for(int layer = -1; layer < 6; ++layer)
        {
            const mapscr *s = &m;

            if(layer >= 0)
            {
                if(m.layermap[layer] <= 0)
                    continue;

                size_t at = (m.layermap[layer] - 1) * MAPSCRS + m.layerscreen[layer];

                if(at >= TheMaps.size())
                    continue;

                s = &TheMaps[at];
            }

            for(size_t p = 0; p < s->data.size() && p < 176; ++p)
            {
                int cid = s->data[p];
                const Q30Combo *c = q30_combo(cid);
                int f1 = s->sflag[p], f2 = combobuf[cid].flag;
                bool is_push = false;

                for(int k = 0; k < 2; ++k)
                {
                    int f = k ? f2 : f1;
                    is_push = is_push || (f >= mfPUSHUD && f <= mfPUSH4) || (f >= mfPUSHLR && f <= mfPUSHR) || (f >= mfPUSHUDNS && f <= mfPUSHRINS);
                }

                is_push = is_push || (c && c->type == Q30C_PUSHBLOCK);

                if(is_push && layer < 2)
                    ++push;

                if(c && c->type == Q30C_PITFALL)
                    ++pits;

                if(f1 == mfBLOCKHOLE || f2 == mfBLOCKHOLE)
                    ++holes;

                if(f1 == mfBLOCKTRIGGER || f2 == mfBLOCKTRIGGER)
                    ++trigs;

                if(c && (c->type == Q30C_SWITCHHOOK || (c->genflags & 2)))
                {
                    ++sw;

                    if(is_push || (c->usrflags & 0x40))
                        ++sw_push;

                    al_trace("swhook map %d scr %d layer %d pos %d cid %d type %d usr %x lvl %d sflag %d\n", (int)(n / MAPSCRS), (int)(n % MAPSCRS),
                             layer + 1, (int)p, cid, c->type, (unsigned)c->usrflags, (int)(c->attributes[8] / 10000), f1);
                }
            }
        }

        if(sw || (pits && push))
            al_trace("swaudit map %d scr %d: switch %d (push %d) push %d pits %d holes %d triggers %d\n", (int)(n / MAPSCRS), (int)(n % MAPSCRS),
                     sw, sw_push, push, pits, holes, trigs);

        // a layer-0 push block next to a pit it may be pushed into (no "no push blocks" flag)
        for(int p = 0; pits && push && p < 176 && p < (int)m.data.size(); ++p)
        {
            int fl[2] = { m.sflag[p], combobuf[m.data[p]].flag };

            for(int d = 0; d < 4; ++d)
            {
                bool ok = false;

                for(int k = 0; k < 2; ++k)
                {
                    int f = fl[k];
                    ok = ok || f == mfPUSH4 || f == mfPUSH4NS || f == mfPUSH4INS
                         || (d <= down && (f == mfPUSHUD || f == mfPUSHUDNS || f == mfPUSHUDINS))
                         || (d >= left && (f == mfPUSHLR || f == mfPUSHLRNS || f == mfPUSHLRINS))
                         || (d == up && (f == mfPUSHU || f == mfPUSHUNS || f == mfPUSHUINS))
                         || (d == down && (f == mfPUSHD || f == mfPUSHDNS || f == mfPUSHDINS))
                         || (d == left && (f == mfPUSHL || f == mfPUSHLNS || f == mfPUSHLINS))
                         || (d == right && (f == mfPUSHR || f == mfPUSHRNS || f == mfPUSHRINS));
                }

                int to = d == up ? p - 16 : d == down ? p + 16 : d == left ? ((p & 15) ? p - 1 : -1) : ((p & 15) < 15 ? p + 1 : -1);

                if(!ok || to < 0 || to > 175)
                    continue;

                const Q30Combo *tc = q30_combo(m.data[to]);

                if(tc && tc->type == Q30C_PITFALL && m.sflag[to] != mfNOBLOCKS && combobuf[m.data[to]].flag != mfNOBLOCKS)
                    al_trace("swpit map %d scr %d block %d dir %d pit %d\n", (int)(n / MAPSCRS), (int)(n % MAPSCRS), p, d, to);
            }
        }
    }

    {
        extern int q255_header_version[3];
        extern int q255_header_build;
        extern int q255_combo_section_version;
        int poof = q30_misc_sprite(3) & (Q30_SPRITES - 1);
        al_trace("swaudit misc sprites fall %d poof %d (tile %d frames %d speed %d); slash ->Next mode %d; saved by %d.%d.%d build %d, combos v%d\n",
                 q30_misc_sprite(0), q30_misc_sprite(3), (int)wpnsbuf[poof].tile, wpnsbuf[poof].frames, wpnsbuf[poof].speed, q30_slash_next_skip(cSLASHNEXT),
                 q255_header_version[0], q255_header_version[1], q255_header_version[2], q255_header_build, q255_combo_section_version);
    }

    for(int i = 0; i < MAXDMAPS; ++i)
        if(DMaps[i].map || DMaps[i].xoff || DMaps[i].level)
            al_trace("swaudit dmap %d map %d xoff %d level %d flags %x\n", i, (int)DMaps[i].map, (int)DMaps[i].xoff, (int)DMaps[i].level, (unsigned)DMaps[i].flags);

    for(int i = 0; i < MAXITEMS; ++i)
    {
        int fam = (int)q30_item_family(i);

        if(fam == 274 || fam == 269 || fam == 273)
            al_trace("swaudit item %d family %d level %d misc5 %d flags %x magic %d\n", i, fam, itemsbuf[i].fam_type, (int)itemsbuf[i].misc5,
                     (unsigned)itemsbuf[i].flags, itemsbuf[i].magic);
    }

    static const int rules[] = { 80, 180, 181, 183, 184, 199, 200, 352, 406, 563, 584, 597, 644, 648, 649, 650, 681 };
    char line[256];
    line[0] = 0;
    for(size_t i = 0; i < sizeof(rules) / sizeof(rules[0]); ++i)
        if(q30_quest_rule(rules[i]))
            sprintf(line + strlen(line), " %d", rules[i]);
    al_trace("rules audit:%s\n", line);

    // which sprite drawing registers the quest's scripts name (rotation, scale, script flip, shadows)
    static const int regs[] = { 0x1332, 0x1334, 0x1336, 0x1363, 0x1285, 0x133F, 0x1340, 0x1341, 0x1342, 0x1343, 0x1344, 0x1345,
                                0x1346, 0x1347, 0x1348, 0x13EF, 0x13F0, 0x13F1, 0x13F2, 0x13F5, 0x1441, 0x1442, 0x1443, 0x1444,
                                0x1445, 0x1446, 0x1447, 0x1448, 0x1449, 0x144A, 0x15C9, 0x15D0, 0x15D6, 0x15E4, 0x15E8, 0x16E7 };
    const int nregs = sizeof(regs) / sizeof(regs[0]);
    int hits[sizeof(regs) / sizeof(regs[0])];
    memset(hits, 0, sizeof(hits));
    extern ffscript *zasm30_stream;
    std::vector<ffscript *> all;
    all.push_back(zasm30_stream);
    for(int i = 0; i < 512; ++i) all.push_back(ffscripts[i]);
    for(int i = 0; i < 256; ++i) { all.push_back(itemscripts[i]); all.push_back(guyscripts[i]); all.push_back(wpnscripts[i]); all.push_back(screenscripts[i]); }
    for(int i = 0; i < NUMSCRIPTGLOBAL; ++i) all.push_back(globalscripts[i]);
    for(int i = 0; i < 3; ++i) all.push_back(linkscripts[i]);
    for(int i = 0; i < Q30_GLOBAL_SLOTS; ++i) all.push_back(q30_global_scripts[i]);
    for(int i = 0; i < Q30_HERO_SLOTS; ++i) all.push_back(q30_hero_scripts[i]);
    for(int i = 0; i < 256; ++i)
    {
        all.push_back(q30_lwpn_scripts[i]); all.push_back(q30_ewpn_scripts[i]); all.push_back(q30_dmap_scripts[i]);
        all.push_back(q30_itemsprite_scripts[i]); all.push_back(q30_subscreen_scripts[i]);
    }
    for(int i = 0; i < 512; ++i) { all.push_back(q30_combo_scripts[i]); all.push_back(q30_generic_scripts[i]); }

    // counted only where the command names a register: writes by SETV/SETR/POP (arg1); reads by
    // SETR (arg2) and PUSHR are left out, since a read alone changes no drawing
    for(size_t s = 0; s < all.size(); ++s)
        for(int pc = 0; all[s] && pc < 20000000 && all[s][pc].command != 0xFFFF; ++pc)
        {
            word c = all[s][pc].command;

            if(c != 0 && c != 1 && c != 68)    // SETV, SETR, POP
                continue;

            for(int r = 0; r < nregs; ++r)
                if(all[s][pc].arg1 == regs[r])
                    ++hits[r];
        }

    line[0] = 0;
    for(int r = 0; r < nregs; ++r)
        if(hits[r])
            sprintf(line + strlen(line), " %x:%d", regs[r], hits[r]);
    al_trace("sprite audit:%s\n", line);

    for(int i = 0; i < MAXITEMS; ++i)
    {
        int fam = (int)q30_item_family(i);

        if(fam == 270 || fam == 271)
            al_trace("bottle audit: item %d family %d name %s misc1 %d misc4 %d tile %d frames %d\n", i, fam, item_string[i],
                     (int)itemsbuf[i].misc1, (int)itemsbuf[i].misc4, (int)itemsbuf[i].tile, (int)itemsbuf[i].frames);
    }

    void q30_bottle_audit();
    q30_bottle_audit();
}

// ---- sprite drawing extras -------------------------------------------------------------
// What upstream's sprite::draw adds for newer quests: a script's Rotation (degrees) and Scale
// (percent), ScriptFlip 4-7 (the tile turned a quarter clockwise, then flipped), and the
// shadow's own sprite and offsets. The script engine owns the values and gives them through
// q30_sprite_values (q30_scripts_regs.h) as { rotation, scale, flip (-1 none), shadow sprite
// (0 none), shadow x offset, shadow y offset }.

void q30_sprite_values(sprite *s, int *v);
void q30_weapon_autorotate(sprite *s);      // (q30_scripts_live.h)
const Q30GuyData *q30_guy_data(int guy);    // (q30_scripts_data.h)
extern bool (*q30_sprite_draw_hook)(sprite *, BITMAP *, int, int);
extern void (*q30_sprite_shadow_hook)(sprite *, int *, int *, int *, int *, int *);

static bool sprite_values(sprite *s, int *v)
{
    v[0] = 0;
    v[1] = 0;
    v[2] = -1;
    v[3] = v[4] = v[5] = 0;

    if(!q30_active())
        return false;

    q30_sprite_values(s, v);
    return true;
}

// upstream's draw_cloaked_sprite (past the right edge only its first 16 columns, all from the same two, as there)
static void sprite_blit_cloaked(BITMAP *dest, BITMAP *src, int x, int y)
{
    const int w = src->w, h = src->h;

    if(x + w < 0 || y + h < 0 || y > dest->h || (y == dest->h && x > dest->w))
        return;

    const bool inside = x + w - 1 < dest->w;
    int c = 0, r = y < 0 ? -y : 0;

    for(int dy = r; dy < h && dy + y < dest->h; ++dy)
    {
        if(inside && x < 0)
            c = -x;

        for(int i = inside ? (x < 0 ? -x : 0) : 0; i < (inside ? w : 16); ++i)
        {
            const int px = x + i, bx = inside ? (px ^ 1) : (x ^ 1), by = (y + dy) ^ 1;

            if(px >= 0 && px < dest->w && r < h && src->line[r][c] && bx >= 0 && bx < dest->w && by < dest->h)
                dest->line[y + dy][px] = dest->line[by][bx];

            if(++c >= w)
            {
                c = 0;
                ++r;
            }
        }
    }
}

// upstream's doSpriteDraw
static void sprite_blit(int drawstyle, BITMAP *dest, BITMAP *src, int x, int y)
{
    if(drawstyle == 1)
    {
        color_map = &trans_table2;
        draw_trans_sprite(dest, src, x, y);
        color_map = &trans_table;
    }
    else if(drawstyle == 2)
        sprite_blit_cloaked(dest, src, x, y);
    else
        draw_sprite(dest, src, x, y);
}

static void sprite_tile(int drawstyle, BITMAP *dest, int tile, int x, int y, int cs, int flip)
{
    if(drawstyle == 1)
        overtiletranslucent16(dest, tile, x, y, cs, flip, 128);
    else if(drawstyle == 2)
        overtilecloaked16(dest, tile, x, y, flip);
    else
        overtile16(dest, tile, x, y, cs, flip);
}

// upstream's sprdrawflagALWAYSOLDDRAWS: the enemy editor's ENEMY_FLAG12
static bool sprite_flag12(sprite *s)
{
    enemy *e = dynamic_cast<enemy *>(s);
    const Q30GuyData *g = e ? q30_guy_data(e->id & 0xFFF) : NULL;
    return g && (g->editorflags & 0x800);
}

extern int q30_draw_base_flip;      // sprite.cpp: the sprite's own flip, whatever a script's ScriptFlip says

// a sprite of more tiles: the tile that goes to column j, row i
static int sprite_block_tile(int t, int i, int j, int rows)
{
    const int td = t + i * TILES_PER_ROW + j;
    return td % TILES_PER_ROW < j ? td + TILES_PER_ROW * (rows - 1) : td;
}

// upstream's old way (drawzcboss) where it isn't sprite::draw's: a script's flip turns each tile where
// it is, the sprite's own places them (4-7 none), and the first tile is drawn over them once more
static void q30_sprite_draw_old(sprite *s, BITMAP *dest, int sx, int sy, int e, int fl)
{
    const int st = s->drawstyle, t = s->tile, cs = s->cs, d = fl ? -1 : 1;

    if(e == 1)
    {
        sprite_tile(st, dest, t - TILES_PER_ROW, sx, sy - 16, cs, fl);
        sprite_tile(st, dest, t, sx, sy, cs, fl);
        return;
    }

    if(e == 2)
    {
        BITMAP *tmp = create_bitmap_ex(8, 48, 32);
        clear_bitmap(tmp);
        blit(dest, tmp, sx - 16, sy - 16, 0, 0, 48, 32);

        for(int r = 0; r < 2; ++r)
        {
            sprite_tile(st, tmp, t - (r ? 0 : TILES_PER_ROW), 16, r * 16, cs, fl);
            sprite_tile(st, tmp, t - (r ? 0 : TILES_PER_ROW) - d, 0, r * 16, cs, fl);
            sprite_tile(st, tmp, t - (r ? 0 : TILES_PER_ROW) + d, 32, r * 16, cs, fl);
        }

        masked_blit(tmp, dest, 8, 0, sx - 8, sy - 16, 32, 32);
        destroy_bitmap(tmp);
        return;
    }

    if(e == 3 && q30_draw_base_flip >= 0 && q30_draw_base_flip < 4)
        for(int i = 0; i < s->tysz; ++i)
            for(int j = 0; j < s->txsz; ++j)
                sprite_tile(st, dest, sprite_block_tile(t, i, j, s->tysz), sx + ((q30_draw_base_flip & 1) ? s->txsz - j - 1 : j) * 16,
                            sy + ((q30_draw_base_flip & 2) ? s->tysz - i - 1 : i) * 16, cs, fl);

    sprite_tile(st, dest, t, sx, sy, cs, fl);
}

static bool q30_sprite_draw(sprite *s, BITMAP *dest, int sx, int sy)
{
    int v[6];

    if(!sprite_values(s, v))
        return false;

    const int rot = v[0] % 360, scale = v[1], e = s->extend >= 3 ? 3 : s->extend;
    const int fl = v[2] > -1 ? v[2] : s->flip;      // (upstream's scriptflip > -1 ? scriptflip : flip)
    const bool scaled = scale != 0 && scale != 100, turned = v[2] >= 4;

    // upstream's sprite::draw: quests before 2.55 build 42, those with qr_OLDSPRITEDRAWS and enemies
    // with the editor's flag 12 draw sprites the old way (drawzcboss), never turned or scaled
    if(quest_header_zelda_version < 0x255 || (quest_header_zelda_version == 0x255 && q255_header_build < 42) || q30_quest_rule(648) || sprite_flag12(s))
    {
        if(!turned && !(e == 3 && fl != q30_draw_base_flip))
            return false;

        q30_sprite_draw_old(s, dest, sx, sy, e, fl);
        return true;
    }

    // (a translucent sprite goes on from here even when it isn't turned: upstream blends it with
    // draw_trans_sprite, which can choose another colour than overtiletranslucent16; and one of more
    // tiles does when it's flipped or cloaked: the old way draws its first tile twice)
    if(!rot && !scaled && !turned && s->drawstyle != 1 && !(e == 3 && (fl || s->drawstyle == 2)))
        return false;

    static int trace_left = getenv("ZC_Q30_TRACE_SPRITES") ? 40 : 0;   // diagnostics: which sprites draw turned

    if(trace_left > 0)
    {
        --trace_left;
        al_trace("q30 sprite draw frame %d uid %d id %d rot %d scale %d flip %d at %d,%d\n", frame, (int)s->getUID(), s->id, rot, scale, fl, sx, sy);
    }

    if(e == 3 && (fl < 0 || fl > 3))    // (upstream has no way to place the tiles then, and draws nothing)
        return true;

    const int w = e == 1 ? 16 : e == 2 ? 48 : zc_max(1, s->txsz) * 16, h = e == 1 || e == 2 ? 32 : zc_max(1, s->tysz) * 16;
    const int t = s->tile, cs = s->cs, d = fl ? -1 : 1;

    if(w > 256 || h > 256)
        return false;

    BITMAP *tmp = create_bitmap_ex(8, w, h);
    clear_bitmap(tmp);

    switch(e)
    {
    case 1:     // (these two are drawn over what is behind them, which goes along)
        blit(dest, tmp, sx, sy - 16, 0, 0, 16, 32);
        overtile16(tmp, t - TILES_PER_ROW, 0, 0, cs, fl);
        overtile16(tmp, t, 0, 16, cs, fl);
        break;

    case 2:
        blit(dest, tmp, sx - 16, sy - 16, 0, 0, 48, 32);
        overtile16(tmp, t - TILES_PER_ROW, 16, 0, cs, fl);
        overtile16(tmp, t - TILES_PER_ROW - d, 0, 0, cs, fl);
        overtile16(tmp, t - TILES_PER_ROW + d, 32, 0, cs, fl);
        overtile16(tmp, t, 16, 16, cs, fl);
        overtile16(tmp, t - d, 0, 16, cs, fl);
        overtile16(tmp, t + d, 32, 16, cs, fl);
        break;

    case 3:
        for(int i = 0; i < h / 16; ++i)
            for(int j = 0; j < w / 16; ++j)
                overtile16(tmp, sprite_block_tile(t, i, j, h / 16), ((fl & 1) ? w / 16 - j - 1 : j) * 16, ((fl & 2) ? h / 16 - i - 1 : i) * 16, cs, fl);
        break;

    default:
        overtile16(tmp, t, 0, 0, cs, fl);
        break;
    }

    if(rot || scaled)
    {
        // as upstream: turned into a scratch bitmap at 0,0, which is then drawn at the sprite (the
        // taller ones 16 pixels lower than when they aren't turned)
        static BITMAP *scratch = NULL;

        if(!scratch)
            scratch = create_bitmap_ex(8, 256, 256);

        clear_bitmap(scratch);
        rotate_scaled_sprite(scratch, tmp, 0, 0, ftofix(rot * 0.7111111111111), ftofix(scaled ? scale / 100.0 : 1.0));
        sprite_blit(s->drawstyle, dest, scratch, sx, sy);
    }
    else if(e == 2)
    {
        // (only the middle 32 columns, as the old way does)
        BITMAP *mid = create_bitmap_ex(8, 32, 32);
        blit(tmp, mid, 8, 0, 0, 0, 32, 32);
        sprite_blit(s->drawstyle, dest, mid, sx - 8, sy - 16);
        destroy_bitmap(mid);
    }
    else
        sprite_blit(s->drawstyle, dest, tmp, sx, e == 1 ? sy - 16 : sy);

    destroy_bitmap(tmp);
    return true;
}

static void q30_sprite_shadow(sprite *s, int *tile, int *cs, int *flip, int *sx, int *sy)
{
    int v[6];

    if(!sprite_values(s, v))
        return;

    if(v[3] > 0 && v[3] < Q30_SPRITES && v[3] != iwShadow)
    {
        int frame_ofs = *tile - wpnsbuf[iwShadow].tile;

        if(frame_ofs < 0 || frame_ofs >= 16)
            frame_ofs = 0;

        *tile = wpnsbuf[v[3]].tile + frame_ofs;
        *cs = wpnsbuf[v[3]].csets & 0xFFFF;
        *flip = wpnsbuf[v[3]].misc & 0xFF;
    }

    *sx += v[4];
    *sy += v[5];
}

extern int (*q30_bottle_tile_hook)(int item, int frames);   // items.cpp
static int bottle_tile(int item, int frames)
{
    return q30_is_bottle(item) ? q30_bottle_tile_offset(item, frames) : -1;
}

namespace
{
struct InstallSpriteHooks
{
    InstallSpriteHooks()
    {
        q30_sprite_draw_hook = q30_sprite_draw;
        q30_sprite_shadow_hook = q30_sprite_shadow;
        q30_bottle_tile_hook = bottle_tile;
    }
} install_sprite_hooks;
}

// ---- slopes ----------------------------------------------------------------------------
// Upstream's slopes.cpp. Every value is a zfix's raw value (1/10000 pixel) and the
// arithmetic truncates the way zfix does, so a slope pushes the way it does upstream.

namespace
{
typedef int zr;

const double Q30_PI = 3.14159265358979323846;
const int SLOPE_SLOTS = 7 * 176 + Q30_MAXFFCS;  // a combo position on each layer, then the FFCs

inline zr zmul(zr a, zr b) { return (zr)((int64_t)a * b / 10000); }
inline zr zdiv(zr a, zr b) { return b ? (zr)((int64_t)a * 10000 / b) : 0; }   // zfix's divide by 0 gives 0
inline zr zfromd(double v) { return (zr)(v * 10000L); }
inline zr zfromf(float v) { return (zr)(v * 10000L); }
inline double ztod(zr v) { return v / 10000.0; }
inline float ztof(zr v) { return (float)(v / 10000.0); }

zr zbound(zr v, zr lo, zr hi)
{
    if(lo > hi)
        std::swap(lo, hi);
    return v < lo ? lo : v > hi ? hi : v;
}

zr zlerp(zr a, zr b, zr t)
{
    float fa = ztof(a), fb = ztof(b), ft = ztof(t);
    volatile float d = (fb - fa) * ft;
    return zfromf(fa + d);
}

struct SlopeInfo
{
    zr x1, y1, x2, y2;
    const Q30Combo *c;

    SlopeInfo() : x1(0), y1(0), x2(0), y2(0), c(NULL) {}

    zr slope() const { return zdiv(y2 - y1, x2 - x1); }
    zr slipperiness() const { return c ? (zr)c->attributes[0] : 0; }
    bool stairs() const { return c && (c->usrflags & 0x01); }
    bool ignorebottom() const { return c && (c->usrflags & 0x02); }
    bool ignoretop() const { return c && (c->usrflags & 0x04); }
    bool ignoreleft() const { return c && (c->usrflags & 0x08); }
    bool ignoreright() const { return c && (c->usrflags & 0x10); }
    bool falldown() const { return c && (c->usrflags & 0x20); }

    bool ignore(zr sinangle, zr cosangle, bool canfall, bool onplatform) const
    {
        if(!c)
            return true;
        if(sinangle <= 0 && ((onplatform && stairs()) || ignoretop() || (canfall && falldown())))
            return true;
        if(sinangle >= 0 && (ignorebottom() || stairs()))
            return true;
        if(cosangle <= 0 && ignoreleft())
            return true;
        if(cosangle >= 0 && ignoreright())
            return true;
        return false;
    }

    zr getX(zr y) const
    {
        zr b = y1 - zmul(slope(), x1);
        return zdiv(y - b, slope());
    }
};

struct SlopeOld
{
    zr x1, y1, x2, y2;
};

SlopeOld g_slope_old[SLOPE_SLOTS];
std::vector<int> g_slopes;   // slots that held a slope at the last update

// What the slot holds now; c stays NULL if that isn't a slope.
SlopeInfo slot_info(int slot)
{
    SlopeInfo s;
    int cid = 0;
    zr xo = 0, yo = 0;

    if(slot < 7 * 176)
    {
        int layer = slot / 176, pos = slot % 176;
        const mapscr *m = layer ? &tmpscr2[layer - 1] : &tmpscr[0];

        if(layer && tmpscr[0].layermap[layer - 1] <= 0)
            return s;

        if((size_t)pos >= m->data.size())
            return s;

        cid = m->data[pos];
        xo = (pos % 16) * 16 * 10000;
        yo = (pos / 16) * 16 * 10000;
    }
    else
    {
        int i = slot - 7 * 176;

        if(!tmpscr[0].ffdata[i] || (tmpscr[0].ffflags[i] & ffCHANGER))
            return s;

        cid = tmpscr[0].ffdata[i];
        xo = (zr)tmpscr[0].ffx[i];
        yo = (zr)tmpscr[0].ffy[i];
    }

    const Q30Combo *c = q30_combo(cid);

    if(!c || c->type != Q30C_SLOPE)
        return s;

    s.c = c;
    s.x1 = xo + (zr)c->attributes[16];
    s.y1 = yo + (zr)c->attributes[17];
    s.x2 = xo + (zr)c->attributes[18];
    s.y2 = yo + (zr)c->attributes[19];

    if(s.x1 > s.x2)
    {
        std::swap(s.x1, s.x2);
        std::swap(s.y1, s.y2);
    }

    if(s.x2 != s.x1)
        s.x2 += 9999;

    if(s.y1 > s.y2)
        s.y1 += 9999;
    else if(s.y1 < s.y2)
        s.y2 += 9999;

    return s;
}

// upstream's lineLineColl: the products are zfix ones, the rest is float
bool line_line(zr x1, zr y1, zr x2, zr y2, zr x3, zr y3, zr x4, zr y4)
{
    float den = ztof(zmul(x2 - x1, y4 - y3) - zmul(y2 - y1, x4 - x3));
    float n1 = ztof(zmul(y1 - y3, x4 - x3) - zmul(x1 - x3, y4 - y3));
    float n2 = ztof(zmul(y1 - y3, x2 - x1) - zmul(x1 - x3, y2 - y1));

    if(den == 0)
    {
        if((x3 >= x1 && x3 <= x2) || (x3 <= x1 && x3 >= x2) || (x4 >= x1 && x4 <= x2) || (x4 <= x1 && x4 >= x2))
            return n1 == 0 && n2 == 0;
        return false;
    }

    float r = n1 / den, q = n2 / den;
    return r >= 0 && r <= 1 && q >= 0 && q <= 1;
}

bool line_box(zr lx1, zr ly1, zr lx2, zr ly2, zr bx, zr by, zr bw, zr bh)
{
    return line_line(lx1, ly1, lx2, ly2, bx, by, bx + bw - 1, by)
        || line_line(lx1, ly1, lx2, ly2, bx, by, bx, by + bh - 1)
        || line_line(lx1, ly1, lx2, ly2, bx + bw - 1, by, bx + bw - 1, by + bh - 1)
        || line_line(lx1, ly1, lx2, ly2, bx, by + bh - 1, bx + bw - 1, by + bh - 1);
}

bool slope_box(const SlopeInfo &s, zr bx, zr by, zr bw, zr bh)
{
    return line_box(s.x1, s.y1, s.x2, s.y2, bx, by, bw, bh);
}

bool old_slope_box(int slot, zr bx, zr by, zr bw, zr bh)
{
    const SlopeOld &o = g_slope_old[slot];
    return line_box(o.x1, o.y1, o.x2, o.y2, bx, by, bw, bh);
}

double compare_point_line(double x, double y, double x1, double y1, double x2, double y2)
{
    if(x1 == x2)
        return y1 < y2 ? x1 - x : x - x1;

    if(y1 == y2)
        return x1 < x2 ? y - y1 : y1 - y;

    double sl = (y2 - y1) / (x2 - x1);
    double b = y1 - (sl * x1);
    return y - (sl * x + b);
}

// The side of the line the box's centre is on, as upstream works it out everywhere.
double slope_normal(const SlopeInfo &s, zr tx, zr ty, zr tw, zr th, zr &sinangle, zr &cosangle)
{
    zr cx = tx + tw / 2 - 10000, cy = ty + th / 2 - 10000;
    double angle = zc_atan2(ztod(s.y2 - s.y1), ztod(s.x2 - s.x1));

    if(compare_point_line(ztod(cx), ztod(cy), ztod(s.x1), ztod(s.y1), ztod(s.x2), ztod(s.y2)) < 0)
        angle -= Q30_PI / 2;
    else
        angle += Q30_PI / 2;

    sinangle = zfromd(zc_sin(angle));
    cosangle = zfromd(zc_cos(angle));

    if(s.x2 == s.x1)
        sinangle = 0;

    if(s.y2 == s.y1)
        cosangle = 0;

    return angle;
}

zr line_point_dist(const SlopeInfo &s, zr tx, zr ty)
{
    zr cx, cy;

    if(s.x1 == s.x2)
    {
        cx = s.x1;
        cy = zbound(ty, s.y1, s.y2);
    }
    else if(s.y1 == s.y2)
    {
        cx = zbound(tx, s.x1, s.x2);
        cy = s.y1;
    }
    else
    {
        zr b = s.y1 - zmul(s.slope(), s.x1);
        zr slope2 = -1 * zdiv(10000, s.slope());
        zr b2 = ty - zmul(tx, slope2);
        cx = zdiv(b2 - b, s.slope() - slope2);
        cx = zbound(cx, s.x1, s.x2);
        cy = zmul(s.slope(), cx) + b;
    }

    double ax = fabs(ztod(tx - cx)), ay = fabs(ztod(ty - cy));
    return zfromd(sqrt(zc_pow(ax, 2) + zc_pow(ay, 2)));
}

enum { BS_UP, BS_DOWN, BS_AWAY0, BS_TOWARD0 };

struct SlopeProbe
{
    virtual int test(zr val, zr &ret) = 0;
    virtual ~SlopeProbe() {}
};

// upstream's binary_search_zfix
zr slope_bsearch(zr b1, zr b2, SlopeProbe &p)
{
    zr ret = 0;

    if(b2 < b1)
        std::swap(b1, b2);

    zr len = b2 - b1;
    bool running = true;

    while(running)
    {
        zr val;

        if(len <= 0)
        {
            running = false;
            val = b1;
        }
        else
            val = b1 + len / 2;

        int res = p.test(val, ret);

        if(res == BS_AWAY0)
            res = val < 0 ? BS_DOWN : BS_UP;
        else if(res == BS_TOWARD0)
            res = val < 0 ? BS_UP : BS_DOWN;

        if(res == BS_UP)
        {
            if(b1 == val)
                break;
            b1 = val;
        }
        else
        {
            if(b2 == val)
                break;
            b2 = val;
        }

        len = b2 - b1;
    }

    return ret;
}

// clear of the line at an offset along one axis: the largest clear offset
struct OffsetProbe : SlopeProbe
{
    const SlopeInfo &s;
    zr rx, ry, rw, rh;
    bool alongx;

    OffsetProbe(const SlopeInfo &s_, zr rx_, zr ry_, zr rw_, zr rh_, bool ax) : s(s_), rx(rx_), ry(ry_), rw(rw_), rh(rh_), alongx(ax) {}

    int test(zr val, zr &ret)
    {
        if(slope_box(s, alongx ? rx + val : rx, alongx ? ry : ry + val, rw, rh))
            return BS_TOWARD0;
        ret = val;
        return BS_AWAY0;
    }
};

struct LerpProbe : SlopeProbe
{
    const SlopeInfo &s;
    zr rx2, ry2, rx, ry, rw, rh;

    LerpProbe(const SlopeInfo &s_, zr rx2_, zr ry2_, zr rx_, zr ry_, zr rw_, zr rh_) : s(s_), rx2(rx2_), ry2(ry2_), rx(rx_), ry(ry_), rw(rw_), rh(rh_) {}

    int test(zr val, zr &ret)
    {
        if(slope_box(s, zlerp(rx2, rx, val), zlerp(ry2, ry, val), rw, rh))
            return BS_AWAY0;
        ret = val;
        return BS_TOWARD0;
    }
};

const int SLOPE_STEP_CAP = 4096;   // a guard upstream doesn't have, against a line that never lets go
}

bool q30_slopes_here()
{
    return q30_active() && !g_slopes.empty();
}

void q30_slopes_update()
{
    g_slopes.clear();

    if(!q30_active() || tmpscr[0].data.empty())
        return;

    for(int slot = 0; slot < SLOPE_SLOTS; ++slot)
    {
        SlopeInfo s = slot_info(slot);
        SlopeOld &o = g_slope_old[slot];
        o.x1 = s.x1;
        o.y1 = s.y1;
        o.x2 = s.x2;
        o.y2 = s.y2;

        if(s.c)
            g_slopes.push_back(slot);
    }
}

int q30_check_slope(int tx, int ty, int tw, int th, bool fallthrough, bool platformonly)
{
    for(size_t i = 0; i < g_slopes.size(); ++i)
    {
        SlopeInfo s = slot_info(g_slopes[i]);

        if(!s.c || !slope_box(s, tx, ty, tw, th))
            continue;

        zr sn, cs;
        double angle = slope_normal(s, tx, ty, tw, th, sn, cs);

        if(s.ignore(sn, cs, fallthrough, false))
            continue;

        int ret = zc_sin(angle) < 0 ? -1 : 1;

        if(ret < 0 || !platformonly)
            return ret;
    }

    return 0;
}

int q30_check_new_slope(int tx, int ty, int tw, int th, int otx, int oty, bool fallthrough, bool platformonly, int id)
{
    for(size_t i = 0; i < g_slopes.size(); ++i)
    {
        int slot = g_slopes[i];
        SlopeInfo s = slot_info(slot);

        if(!s.c)
            continue;

        if(s.stairs() && id != 0 && s.slope() != id)
            continue;

        if(!slope_box(s, tx, ty, tw, th) || old_slope_box(slot, otx, oty, tw, th))
            continue;

        zr sn, cs;
        double angle = slope_normal(s, tx, ty, tw, th, sn, cs);

        if(s.ignore(sn, cs, fallthrough, false))
            continue;

        int ret = zc_sin(angle) < 0 ? -1 : 1;

        if(ret < 0 || !platformonly)
            return ret;
    }

    return 0;
}

int q30_get_new_slope(int tx, int ty, int tw, int th, int otx, int oty)
{
    zr dist = 99999 * 10000;
    int ret = -1;

    for(size_t i = 0; i < g_slopes.size(); ++i)
    {
        int slot = g_slopes[i];
        SlopeInfo s = slot_info(slot);

        if(!s.c || !slope_box(s, tx, ty, tw, th) || old_slope_box(slot, otx, oty, tw, th))
            continue;

        zr sn, cs;
        slope_normal(s, tx, ty, tw, th, sn, cs);

        if(s.ignore(sn, cs, false, false))
            continue;

        zr d = line_point_dist(s, tx + tw / 2 - 10000, ty + th / 2 - 10000);

        if(d > dist)
            continue;

        dist = d;
        ret = slot;
    }

    return ret;
}

int q30_slope_value(int slot)
{
    if(slot < 0)
        return 0;

    SlopeInfo s = slot_info(slot);
    return s.c ? s.slope() : 0;
}

bool q30_slide_slope(int tx, int ty, int tw, int th, int &dx, int &dy, int &id)
{
    dx = dy = 0;
    zr oty = ty;

    for(size_t i = 0; i < g_slopes.size(); ++i)
    {
        int slot = g_slopes[i];
        SlopeInfo s = slot_info(slot);

        if(!s.c)
            continue;

        if(s.stairs() && id != 0 && s.slope() != id)
            continue;

        if(!slope_box(s, tx, ty + 10000, tw, th))
            continue;

        zr sn, cs;
        double angle = slope_normal(s, tx, ty, tw, th, sn, cs);
        double sinangle = (s.x1 == s.x2) ? 0 : zc_sin(angle);

        if(sinangle >= 0)   // upstream's sign() is never 0
            continue;

        dx += s.x1 - g_slope_old[slot].x1;
        dy += s.y1 - g_slope_old[slot].y1;
        id = s.slope();

        if(s.slipperiness())
        {
            ty += s.slipperiness();
            int my = (s.y1 < s.y2 ? s.y1 : s.y2) / 10000;

            if((oty + th) / 10000 < my)
                return false;

            dx += s.getX(ty) - s.getX(oty);
            dy += ty - oty;
        }

        return true;
    }

    return false;
}

void q30_slope_push(int slot, int bx, int by, int bw, int bh, bool sideview, int &dx, int &dy, bool onplatform, bool fallthrough)
{
    SlopeInfo s = slot_info(slot);

    if(slot < 0 || !s.c)
        return;

    bool disabledY = (dy == -10000);
    bool disabledX = (dx == -10000);
    zr rx = bx, ry = by, rw = bw, rh = bh;
    zr orx = rx, ory = ry;
    zr sn, cs;
    slope_normal(s, rx, ry, rw, rh, sn, cs);

    if(s.ignore(sn, cs, fallthrough, onplatform))
        return;

    if(sideview && sn < 0)
    {
        for(int n = 0; n < SLOPE_STEP_CAP && slope_box(s, rx, ry, rw, rh); ++n)
            ry -= 10000;

        OffsetProbe p(s, rx, ry, rw, rh, false);
        ry += slope_bsearch(0, 10000, p);
    }
    else
    {
        zr mx = cs, my = sn;

        if(disabledX && !my)
            return;

        if(disabledY && !mx)
            return;

        if(mx && my)
        {
            for(int n = 0; n < SLOPE_STEP_CAP && slope_box(s, rx, ry, rw, rh); ++n)
            {
                if(!disabledX)
                    rx += cs;
                if(!disabledY)
                    ry += sn;
            }

            zr rx2 = rx - cs, ry2 = ry - sn;
            LerpProbe p(s, rx2, ry2, rx, ry, rw, rh);
            zr percent = slope_bsearch(1, 10000, p);
            zr nx = zlerp(rx2, rx, percent), ny = zlerp(ry2, ry, percent);
            rx = nx;
            ry = ny;
        }
        else
        {
            if(s.y1 == s.y2 && s.x1 != s.x2)
            {
                if(!my || disabledY)
                    return;

                for(int n = 0; n < SLOPE_STEP_CAP && slope_box(s, rx, ry, rw, rh); ++n)
                    ry += sn;

                OffsetProbe p(s, rx, ry, rw, rh, false);
                ry += slope_bsearch(0, -sn, p);
            }

            if(s.x1 == s.x2 && s.y1 != s.y2)
            {
                if(!mx || disabledX)
                    return;

                for(int n = 0; n < SLOPE_STEP_CAP && slope_box(s, rx, ry, rw, rh); ++n)
                    rx += cs;

                OffsetProbe p(s, rx, ry, rw, rh, true);
                rx += slope_bsearch(0, -cs, p);
            }
        }
    }

    dx += rx - orx;
    dy += ry - ory;
}

void q30_trigger_stats()
{
    if(getenv("ZC_Q30_ANIMSTATS"))     // diagnostics: what of upstream's combo animation the quest uses
    {
        int delay = 0, flash = 0, skips = 0, anim = 0;

        for(int i = 0; i < MAXCOMBOS; ++i)
        {
            if(combobuf[i].frames > 1)
            {
                ++anim;
                skips += (combobuf[i].skipanim || combobuf[i].skipanimy) ? 1 : 0;
            }

            if(const Q30Combo *c = g_combos[i])
            {
                delay += (c->delay && combobuf[i].frames > 1) ? 1 : 0;
                flash += (c->cs2_flash_duration && (combobuf[i].csets & 0xF0) && (combobuf[i].csets & 0x0F)) ? 1 : 0;
            }
        }

        al_trace("q30 anim: rule201 %d rule176 %d animated %d skips %d delay %d cs2flash %d\n", get_bit(g_rules, 201) ? 1 : 0,
                 get_bit(g_rules, 176) ? 1 : 0, anim, skips, delay, flash);
    }

    if(!getenv("ZC_Q30_TRIGSTATS"))
        return;

    int types[256], flags[256], tf[Q30TF_MAX];
    int combos = 0, with_trig = 0, ntrig = 0, usrf = 0, attrs = 0;
    int f_level = 0, f_btn = 0, f_item = 0, f_timer = 0, f_sfx = 0, f_chg = 0, f_prox = 0, f_ctr = 0, f_lbeam = 0, f_cs = 0;
    int f_spitem = 0, f_spen = 0, f_ex = 0, f_copy = 0, f_cool = 0, f_lst = 0, f_gst = 0, f_genscr = 0, f_grp = 0;
    int f_exdoor = 0, f_litem = 0, f_dmlvl = 0, f_tint = 0, f_pal = 0, f_quake = 0, f_wavy = 0, f_jinx = 0, f_stun = 0;
    int f_bunny = 0, f_prompt = 0, f_msg = 0, f_fmsg = 0, f_pos = 0, f_ice = 0, f_grav = 0, f_music = 0, f_chance = 0;
    int f_reqst = 0, f_scrst = 0, f_cpos = 0, f_lcc = 0;
    int f_liftable = 0, f_speed = 0, f_sfxs = 0, f_sprs = 0, f_z = 0, f_scripts = 0;
    memset(types, 0, sizeof(types));
    memset(flags, 0, sizeof(flags));
    memset(tf, 0, sizeof(tf));

    for(int i = 0; i < MAXCOMBOS; ++i)
    {
        const Q30Combo *c = g_combos[i];

        if(!c)
            continue;

        ++combos;
        ++types[c->type];
        ++flags[c->flag];

        if(c->usrflags)
            ++usrf;

        for(int q = 0; q < 24; ++q)
            if(c->attributes[q])
            {
                ++attrs;
                break;
            }

        if(c->liftflags & 1) ++f_liftable;
        if(c->speed_mult != 1 || c->speed_div != 1 || c->speed_add) ++f_speed;
        if(c->sfx_appear || c->sfx_disappear || c->sfx_loop || c->sfx_walking || c->sfx_standing || c->sfx_tap || c->sfx_landing) ++f_sfxs;
        if(c->spr_appear || c->spr_disappear || c->spr_walking || c->spr_standing) ++f_sprs;
        if(c->z_height || c->z_step_height) ++f_z;
        if(q30_combo_script(i)) ++f_scripts;

        if(c->triggers.empty())
            continue;

        ++with_trig;

        for(size_t t = 0; t < c->triggers.size(); ++t)
        {
            const Q30Trigger &tr = c->triggers[t];
            ++ntrig;

            for(int b = 0; b < Q30TF_MAX; ++b)
                if(tr.flags.get(b))
                    ++tf[b];

            if(tr.triggerlevel) ++f_level;
            if(tr.triggerbtn) ++f_btn;
            if(tr.triggeritem) ++f_item;
            if(tr.trigtimer) ++f_timer;
            if(tr.trigsfx) ++f_sfx;
            if(tr.trigchange) ++f_chg;
            if(tr.trigprox) ++f_prox;
            if(tr.trigctramnt) ++f_ctr;
            if(tr.triglbeam) ++f_lbeam;
            if(tr.trigcschange) ++f_cs;
            if(tr.spawnitem) ++f_spitem;
            if(tr.spawnenemy) ++f_spen;
            if(tr.exstate > -1) ++f_ex;
            if(tr.trigcopycat) ++f_copy;
            if(tr.trigcooldown) ++f_cool;
            if(tr.flags.get(Q30TF_LEVELSTATE) || tr.flags.get(Q30TF_TRIGLEVELSTATE)) ++f_lst;
            if(tr.flags.get(Q30TF_GLOBALSTATE) || tr.flags.get(Q30TF_TRIGGLOBALSTATE)) ++f_gst;
            if(tr.trig_genscr) ++f_genscr;
            if(tr.trig_group) ++f_grp;
            if(tr.exdoor_dir > -1) ++f_exdoor;
            if(tr.trig_levelitems) ++f_litem;
            if(tr.trigdmlevel > -1) ++f_dmlvl;
            if(tr.trigtint[0] || tr.trigtint[1] || tr.trigtint[2]) ++f_tint;
            if(tr.triglvlpalette > -1 || tr.trigbosspalette > -1) ++f_pal;
            if(tr.trigquaketime > -1) ++f_quake;
            if(tr.trigwavytime > -1) ++f_wavy;
            if(tr.trig_swjinxtime > -2 || tr.trig_itmjinxtime > -2 || tr.trig_shieldjinxtime > -2) ++f_jinx;
            if(tr.trig_stuntime > -2) ++f_stun;
            if(tr.trig_bunnytime > -2) ++f_bunny;
            if(tr.prompt_cid || tr.fail_prompt_cid) ++f_prompt;
            if(tr.trig_msgstr) ++f_msg;
            if(tr.fail_msgstr) ++f_fmsg;
            if(tr.dest_player_x || tr.dest_player_y || tr.dest_player_z || tr.player_bounce || tr.dest_player_dir > -1
                || tr.req_player_x || tr.req_player_y || tr.req_player_z || tr.req_player_dir) ++f_pos;
            if(tr.force_ice_combo > -1) ++f_ice;
            if(tr.trig_gravity) ++f_grav;
            if(tr.play_music > -2) ++f_music;
            if(tr.chance_numerator != tr.chance_denominator) ++f_chance;
            if(tr.req_level_state || tr.unreq_level_state || !tr.req_global_state.empty() || !tr.unreq_global_state.empty()) ++f_reqst;
            if(!tr.req_screen_state.empty() || !tr.unreq_screen_state.empty() || !tr.req_screen_ex_state.empty() || !tr.unreq_screen_ex_state.empty()) ++f_scrst;
            if(tr.combopos_state) ++f_cpos;
            if(tr.large_combo_copycat) ++f_lcc;
        }
    }

    al_trace("q30 combos with extra data %d, with triggers %d, triggers %d, usrflags %d, attributes %d\n", combos, with_trig, ntrig, usrf, attrs);
    al_trace("q30 triggers: level %d btn %d item %d timer %d sfx %d change %d prox %d ctr %d lbeam %d cs %d spawnitem %d spawnenemy %d exstate %d copycat %d cooldown %d lstate %d gstate %d genscr %d group %d\n",
             f_level, f_btn, f_item, f_timer, f_sfx, f_chg, f_prox, f_ctr, f_lbeam, f_cs, f_spitem, f_spen, f_ex, f_copy, f_cool, f_lst, f_gst, f_genscr, f_grp);
    al_trace("q30 triggers: exdoor %d litem %d dmlvl %d tint %d palette %d quake %d wavy %d jinx %d stun %d bunny %d prompt %d msg %d failmsg %d pos %d ice %d gravity %d music %d chance %d reqstates %d scrstates %d cposstate %d largecopy %d\n",
             f_exdoor, f_litem, f_dmlvl, f_tint, f_pal, f_quake, f_wavy, f_jinx, f_stun, f_bunny, f_prompt, f_msg, f_fmsg, f_pos, f_ice, f_grav, f_music, f_chance, f_reqst, f_scrst, f_cpos, f_lcc);
    al_trace("q30 combos: liftable %d speed %d sfx %d sprites %d zheight %d scripts %d\n", f_liftable, f_speed, f_sfxs, f_sprs, f_z, f_scripts);

    for(int i = 0; i < 256; ++i)
        if(types[i])
            al_trace("q30 type %d: %d\n", i, types[i]);

    for(int i = 0; i < 256; ++i)
        if(flags[i])
            al_trace("q30 flag %d: %d\n", i, flags[i]);

    for(int b = 0; b < Q30TF_MAX; ++b)
        if(tf[b])
            al_trace("q30 trigflag %d: %d\n", b, tf[b]);
}

// ---- runtime ---------------------------------------------------------------------

namespace
{

inline long a_int(long v) { return v / 10000; }

enum { ctrigNONE = 0, ctrigIGNORE_SIGN = 1, ctrigSECRETS = 2, ctrigSWITCHSTATE = 4 };

// A combo position, on a layer or in an ffc.
struct H
{
    int layer;      // 0 = the screen, 1-6 = layers; -1 for an ffc
    int pos;        // 0..175
    int ffc;        // -1 for layer positions

    H(int l, int p) : layer(l), pos(p), ffc(-1) {}
    explicit H(int f) : layer(-1), pos(0), ffc(f) {}
    bool is_ffc() const { return ffc >= 0; }
};

// The screen a handle is on. NULL for a layer that doesn't exist.
mapscr *h_scr(const H &h)
{
    if(h.layer > 0)
    {
        mapscr *m = &tmpscr2[h.layer - 1];

        if(!m->valid || m->data.empty())
            return NULL;

        return m;
    }

    return &tmpscr[0];
}

int h_data(const H &h)
{
    if(h.is_ffc())
        return tmpscr[0].ffdata[h.ffc];

    mapscr *m = h_scr(h);
    return m ? m->data[h.pos] : 0;
}

int h_cset(const H &h)
{
    if(h.is_ffc())
        return tmpscr[0].ffcset[h.ffc];

    mapscr *m = h_scr(h);
    return m ? m->cset[h.pos] : 0;
}

int h_sflag(const H &h)
{
    if(h.is_ffc())
        return 0;

    mapscr *m = h_scr(h);
    return m ? m->sflag[h.pos] : 0;
}

void h_set_data(const H &h, int val)
{
    if(h.is_ffc())
    {
        tmpscr[0].ffdata[h.ffc] = (word)val;
        return;
    }

    mapscr *m = h_scr(h);

    if(m)
    {
        m->data[h.pos] = (word)val;
    }
}

void h_set_cset(const H &h, int val)
{
    if(h.is_ffc())
    {
        tmpscr[0].ffcset[h.ffc] = (byte)val;
        return;
    }

    mapscr *m = h_scr(h);

    if(m)
    {
        m->cset[h.pos] = (byte)val;
    }
}

void h_xy(const H &h, int &x, int &y)
{
    if(h.is_ffc())
    {
        x = (int)(tmpscr[0].ffx[h.ffc] / 10000);
        y = (int)(tmpscr[0].ffy[h.ffc] / 10000);
        return;
    }

    x = (h.pos & 15) * 16;
    y = (h.pos >> 4) * 16;
}

void h_size(const H &h, int &w, int &ht)
{
    if(h.is_ffc())
    {
        // ffwidth/ffheight hold tiles in the upper 2 bits, pixels in the low 6
        w = (tmpscr[0].ffwidth[h.ffc] & 63) + 1;
        ht = (tmpscr[0].ffheight[h.ffc] & 63) + 1;
        return;
    }

    w = ht = 16;
}

void h_center(const H &h, int &x, int &y)
{
    h_xy(h, x, y);
    int w, ht;
    h_size(h, w, ht);
    x += w / 2;
    y += ht / 2;
}

const Q30Combo *h_combo(const H &h)
{
    return q30_combo(h_data(h));
}

struct TrigInfo
{
    word clk;
    byte cooldown;
    TrigInfo() : clk(0), cooldown(0) {}
};

struct PosInfo
{
    int data;
    word type_clk;
    byte pushes[4];
    bool crumbling, appeared;
    word sfx_onchange, spr_onchange;
    std::vector<TrigInfo> trig;

    PosInfo() { clear(); }

    void clear()
    {
        data = -1;
        type_clk = 0;
        memset(pushes, 0, sizeof(pushes));
        crumbling = appeared = false;
        sfx_onchange = spr_onchange = 0;
        trig.clear();
    }

    TrigInfo &t(size_t idx)
    {
        if(idx >= trig.size())
            trig.resize(idx + 1);

        return trig[idx];
    }
};

const int POSLAYERS = 7;
std::vector<PosInfo> g_pos;
PosInfo g_ffcpos[Q30_MAXFFCS];  // (a 2.55/3.0 screen has 128 FFC slots: mapscr::ffc_count)

void pos_setup()
{
    if(g_pos.empty())
        g_pos.resize(POSLAYERS * 176);
}

PosInfo &h_info(const H &h)
{
    pos_setup();

    if(h.is_ffc())
        return g_ffcpos[h.ffc];

    return g_pos[h.layer * 176 + h.pos];
}

PosInfo g_block_info;           // the moving push block's (upstream's movingblock::blockinfo); data -1: none

// per-position data that survives on the screen: exstates and friends
std::vector<dword> g_xstates;
std::vector<byte> g_xdoors;                 // [mi*4 + dir]: bits per door index
std::map<int, std::vector<byte> > g_posstates;

dword g_lvlswitches[MAXLEVELS];
byte g_litems_hi[MAXLEVELS];                // level items 8-15 (game->lvlitems has a byte)
long g_gswitch_timers[256];                 // 0 off, -1 on until toggled, >0 frames left

// The Magic Mirror's portal (upstream's savedportal): where it stands (srcdmap and srcscr, -1 for
// none) and where it leads back to. Saved with the states, as upstream saves it with the game.
struct Q30Portal
{
    int destdmap, srcdmap, srcscr, destscr, x, y, sfx, warpfx, spr;
    int xf, yf;     // the ten thousandths of x and y (only a script sets them)
};
const Q30Portal Q30_NO_PORTAL = { -1, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
Q30Portal g_portal = Q30_NO_PORTAL;

void states_setup()
{
    if(g_xstates.empty())
    {
        g_xstates.resize(MAXMAPS2 * MAPSCRSNORMAL, 0);
        g_xdoors.resize(MAXMAPS2 * MAPSCRSNORMAL * 4, 0);
    }
}

// Saved states live in one extra array at the end of game->globalRAM, so game saves
// and continues carry them with no change to the save format. Only 2.55+ quests ever
// create it. Layout: magic, id, then (kind, key, value) triples for what isn't zero.
// Countdown timers aren't stored: upstream zeroes them when a game is loaded.
const long Q30_STATE_MAGIC = 0x51333053;
// which items' pickup strings have been shown (upstream's item_messages_played), kind 6:
// key = word index, value = 32 items' bits
static dword g_item_msg_played[(Q30_MAX_ITEMS + 31) / 32];
// the items on B and A (Bwpn, directItemB, Awpn, directItemA, each + 1; 0 none kept), kind 7.
// Upstream's save keeps the subscreen page each was set on (game->bwpn's low byte); 2.53's
// save has a byte for the cursor only, so an item set on a later page is kept here instead.
static int g_saved_btn[4];
// With the newer subscreens, the A, B, X and Y buttons' slots by page (link.cpp q30_btn: pos << 8
// | page, each + 1; 0 none kept), kind 8, as upstream's save keeps game->awpn..ywpn.
static int g_saved_slot[4];
// 3.0's map chart (upstream's game->bmaps: MAXDMAPS * 128, dmap << 7 | screen, overworlds too), kind 10:
// key = that index, value = the mark (128 charted, 1/2/4/8 the sides); 2.53's 8 x 8 layout has no room
static std::vector<byte> g_charts;
// upstream's 17th screen state, mNO_ENEMIES_RETURN (0x10000: no enemies ever spawn there again), kind 11: key = the
// screen's index in game->maps, whose words have no bit left for it
static std::vector<byte> g_no_enemies;
bool g_states_dirty = false;
long g_state_id = 0;
long g_state_serial = 0;

inline void states_mark() { g_states_dirty = true; }

ZScriptArray *state_array()
{
    if(!game)
        return NULL;

    for(size_t i = game->globalRAM.size(); i > 0; --i)
    {
        ZScriptArray &a = game->globalRAM[i - 1];

        if(a.Size() >= 2 && a[0] == Q30_STATE_MAGIC)
            return &a;
    }

    return NULL;
}

void states_flush()
{
    if(!g_states_dirty || !game)
        return;

    g_states_dirty = false;
    states_setup();
    std::vector<long> out;

    for(size_t i = 0; i < g_xstates.size(); ++i)
        if(g_xstates[i])
        {
            out.push_back(0);
            out.push_back((long)i);
            out.push_back((long)g_xstates[i]);
        }

    for(size_t i = 0; i < g_xdoors.size(); ++i)
        if(g_xdoors[i])
        {
            out.push_back(1);
            out.push_back((long)i);
            out.push_back((long)g_xdoors[i]);
        }

    for(int i = 0; i < MAXLEVELS; ++i)
        if(g_lvlswitches[i])
        {
            out.push_back(2);
            out.push_back(i);
            out.push_back((long)g_lvlswitches[i]);
        }

    for(int i = 0; i < 256; ++i)
        if(g_gswitch_timers[i] == -1)
        {
            out.push_back(3);
            out.push_back(i);
            out.push_back(-1);
        }

    for(std::map<int, std::vector<byte> >::iterator it = g_posstates.begin(); it != g_posstates.end(); ++it)
        for(size_t k = 0; k < it->second.size(); ++k)
            if(it->second[k])
            {
                out.push_back(4);
                out.push_back(((long)it->first << 12) | (long)k);
                out.push_back(it->second[k]);
            }

    if(g_portal.srcdmap >= 0)
    {
        const int fields[11] = { g_portal.destdmap, g_portal.srcdmap, g_portal.srcscr, g_portal.destscr, g_portal.x,
                                 g_portal.y, g_portal.sfx, g_portal.warpfx, g_portal.spr, g_portal.xf, g_portal.yf };

        for(int k = 0; k < 11; ++k)
        {
            if(k >= 9 && !fields[k])    // (most portals stand on whole pixels)
                continue;

            out.push_back(5);
            out.push_back(k);
            out.push_back(fields[k]);
        }
    }

    for(int i = 0; i < (Q30_MAX_ITEMS + 31) / 32; ++i)
        if(g_item_msg_played[i])
        {
            out.push_back(6);
            out.push_back(i);
            out.push_back((long)g_item_msg_played[i]);
        }

    for(int i = 0; i < 4; ++i)
        if(g_saved_btn[i])
        {
            out.push_back(7);
            out.push_back(i);
            out.push_back(g_saved_btn[i]);
        }

    for(int i = 0; i < 4; ++i)
        if(g_saved_slot[i])
        {
            out.push_back(8);
            out.push_back(i);
            out.push_back(g_saved_slot[i]);
        }

    q30_saved_portals_store(out);   // kind 9

    for(size_t i = 0; i < g_charts.size(); ++i)
        if(g_charts[i])
        {
            out.push_back(10);
            out.push_back((long)i);
            out.push_back(g_charts[i]);
        }

    for(size_t i = 0; i < g_no_enemies.size(); ++i)
        if(g_no_enemies[i])
        {
            out.push_back(11);
            out.push_back((long)i);
            out.push_back(1);
        }

    for(int i = 0; i < MAXLEVELS; ++i)
        if(g_litems_hi[i])
        {
            out.push_back(12);
            out.push_back(i);
            out.push_back(g_litems_hi[i]);
        }

    ZScriptArray *a = state_array();

    if(!a)
    {
        if(out.empty())
            return;

        game->globalRAM.resize(game->globalRAM.size() + 1);
        a = &game->globalRAM.back();
    }

    // Only to a new size: ZCArray's Resize to the size an array already has leaves it with size 0
    // (_SetDimensions asks _GetSize with its dimensions the wrong way round, and only a size that
    // changes is set again), which lost the states, and with them the buttons' items and slots,
    // whenever a flush kept the same number of entries.
    if(a->Size() != 2 + out.size())
        a->Resize(2 + out.size());
    g_state_id = ((long)time(NULL) << 6) ^ (++g_state_serial & 63);
    (*a)[0] = Q30_STATE_MAGIC;
    (*a)[1] = g_state_id;

    for(size_t i = 0; i < out.size(); ++i)
        (*a)[2 + i] = out[i];
}

// Tables follow the game data: a loaded save or a new game replaces them. The id tells
// whether game data still matches what's in memory, as it does across a continue.
void states_sync()
{
    ZScriptArray *a = state_array();
    long id = a ? (*a)[1] : 0;

    if(id == g_state_id)
        return;

    states_setup();
    g_xstates.assign(g_xstates.size(), 0);
    g_xdoors.assign(g_xdoors.size(), 0);
    g_posstates.clear();
    memset(g_lvlswitches, 0, sizeof(g_lvlswitches));
    memset(g_litems_hi, 0, sizeof(g_litems_hi));
    memset(g_gswitch_timers, 0, sizeof(g_gswitch_timers));
    memset(g_item_msg_played, 0, sizeof(g_item_msg_played));
    memset(g_saved_btn, 0, sizeof(g_saved_btn));
    memset(g_saved_slot, 0, sizeof(g_saved_slot));
    g_portal = Q30_NO_PORTAL;
    g_charts.assign(MAXDMAPS * MAPSCRSNORMAL, 0);
    g_no_enemies.clear();
    bool charted = false;
    g_state_id = id;
    g_states_dirty = false;
    q30_cutscene_clear();
    q30_lift_reset();
    std::vector<long> portals;

    for(dword i = 2; a && i + 2 < a->Size(); i += 3)
    {
        long kind = (*a)[i], key = (*a)[i + 1], val = (*a)[i + 2];

        switch(kind)
        {
        case 0:
            if(key >= 0 && (size_t)key < g_xstates.size()) g_xstates[key] = (dword)val;
            break;

        case 1:
            if(key >= 0 && (size_t)key < g_xdoors.size()) g_xdoors[key] = (byte)val;
            break;

        case 2:
            if(key >= 0 && key < MAXLEVELS) g_lvlswitches[key] = (dword)val;
            break;

        case 3:
            if(key >= 0 && key < 256) g_gswitch_timers[key] = -1;
            break;

        case 4:
        {
            std::vector<byte> &v = g_posstates[(int)(key >> 12)];

            if(v.empty())
                v.resize(7 * 176 + 1 + 32 + 1000, 0);

            if((size_t)(key & 4095) < v.size())
                v[key & 4095] = (byte)val;

            break;
        }

        case 5:
        {
            int *fields[11] = { &g_portal.destdmap, &g_portal.srcdmap, &g_portal.srcscr, &g_portal.destscr, &g_portal.x,
                                &g_portal.y, &g_portal.sfx, &g_portal.warpfx, &g_portal.spr, &g_portal.xf, &g_portal.yf };

            if(key >= 0 && key < 11)
                *fields[key] = (int)val;

            break;
        }

        case 6:
            if(key >= 0 && key < (Q30_MAX_ITEMS + 31) / 32) g_item_msg_played[key] = (dword)val;
            break;

        case 7:
            if(key >= 0 && key < 4) g_saved_btn[key] = (int)val;
            break;

        case 8:
            if(key >= 0 && key < 4) g_saved_slot[key] = (int)val;
            break;

        case 9:
            portals.push_back(key);
            portals.push_back(val);
            break;

        case 10:
            if(key >= 0 && (size_t)key < g_charts.size()) g_charts[key] = (byte)val, charted = true;
            break;

        case 11:
            if(key >= 0 && key < MAXMAPS2 * MAPSCRSNORMAL)
            {
                g_no_enemies.resize(MAXMAPS2 * MAPSCRSNORMAL, 0);
                g_no_enemies[key] = 1;
            }
            break;

        case 12:
            if(key >= 0 && key < MAXLEVELS) g_litems_hi[key] = (byte)val;
            break;
        }
    }

    q30_saved_portals_load(portals);

    // a save from before the 3.0 chart keeps its marks in 2.53's layout only (game->bmaps, 8 x 8 a
    // DMap from DMap 1): they move to their screens once, and go with the states from then on
    if(!charted && game && q30_active())
    {
        for(int dm = 1; dm < MAXDMAPS; ++dm)
            for(int scr = 0; scr < MAPSCRSNORMAL; ++scr)
            {
                const int col = (scr & 15) - DMaps[dm].xoff;

                if(unsigned(col) > 7)
                    continue;

                const int si = ((dm - 1) << 6) + ((scr >> 4) << 3) + col;

                if(si < MAXDMAPS * 64 && game->bmaps[si])
                {
                    g_charts[(dm << 7) | scr] = game->bmaps[si];
                    g_states_dirty = true;
                }
            }
    }
}

// ---- counters past 2.53's 32 ---------------------------------------------------------------
// 2.55/3.0 quests have 107 counters (upstream's MAX_COUNTERS). gamedata keeps 32; for newer
// quests the rest live in one more extra array at the end of the game's globalRAM, like the
// states above, so saves and continues carry them with no change to the save format. Layout:
// magic, then the 75 counters, their maximums and their drain counters. 2.53 quests never get it.
const long Q30_CTR_MAGIC = 0x5133304B;  // "Q30K"
enum { Q30_HI_CTRS = Q30_MAX_COUNTERS - 32, Q30_CTR_ARRAY = 1 + 3 * Q30_HI_CTRS };

// The playing game's last answer: do_dcounters reads all 75 drain counters every frame, and with
// no counter array each read scanned all of globalRAM (thousands of arrays in Passage Through Time,
// 4% of its frame time). It holds while the game, globalRAM's buffer and its size stay the same;
// the array's mark is checked again on every use, and initZScriptArrayRAM, which remakes globalRAM
// in place, drops it (q30_hi_counter_forget).
gamedata *hc_game = NULL;
const ZScriptArray *hc_data = NULL;
size_t hc_size = 0, hc_index = 0;
bool hc_found = false;

ZScriptArray *hi_counter_array(gamedata *g, bool create)
{
    const bool cached = g == game && hc_game == g && g->globalRAM.data() == hc_data && g->globalRAM.size() == hc_size;

    if(cached && hc_found && hc_index < g->globalRAM.size())
    {
        ZScriptArray &a = g->globalRAM[hc_index];

        if(a.Size() == Q30_CTR_ARRAY && a[0] == Q30_CTR_MAGIC)
            return &a;
    }
    else if(cached && !hc_found && !create)
        return NULL;

    for(size_t i = g->globalRAM.size(); i > 0; --i)
    {
        ZScriptArray &a = g->globalRAM[i - 1];

        if(a.Size() == Q30_CTR_ARRAY && a[0] == Q30_CTR_MAGIC)
        {
            if(g == game)
            {
                hc_game = g;
                hc_data = g->globalRAM.data();
                hc_size = g->globalRAM.size();
                hc_index = i - 1;
                hc_found = true;
            }

            return &a;
        }
    }

    if(!create)
    {
        if(g == game)
        {
            hc_game = g;
            hc_data = g->globalRAM.data();
            hc_size = g->globalRAM.size();
            hc_found = false;
        }

        return NULL;
    }

    g->globalRAM.resize(g->globalRAM.size() + 1);
    ZScriptArray &a = g->globalRAM.back();
    a.Resize(Q30_CTR_ARRAY);
    a[0] = Q30_CTR_MAGIC;

    for(dword i = 1; i < Q30_CTR_ARRAY; ++i)
        a[i] = 0;

    hc_game = NULL;     // the vector may have moved: the next read looks again
    return &a;
}

} // namespace

// 2.55/3.0 quests: 3.0's map chart, dmap << 7 | screen (kept with the states, kind 10). zc_subscr.cpp's
// markBmap writes it; subscr.cpp's large map and the scripts' DMapData->Charted[] read it.
byte q30_chart_get(int di)
{
    if(!q30_active() || !game || di < 0 || di >= MAXDMAPS * MAPSCRSNORMAL)
        return 0;

    states_sync();
    return (size_t)di < g_charts.size() ? g_charts[di] : 0;
}

// The screen's states as upstream keeps them, 17 of them: game->maps' 16 and mNO_ENEMIES_RETURN.
dword q30_screen_states(int mi)
{
    if(!game || mi < 0 || mi >= MAXMAPS2 * MAPSCRSNORMAL)
        return 0;

    dword s = game->maps[mi];

    if(q30_active())
    {
        states_sync();

        if((size_t)mi < g_no_enemies.size() && g_no_enemies[mi])
            s |= 0x10000;
    }

    return s;
}

// Sets or clears mNO_ENEMIES_RETURN for this screen alone (q30_no_enemies_return carries it over).
void q30_no_enemies_store(int mi, bool on)
{
    if(!q30_active() || !game || mi < 0 || mi >= MAXMAPS2 * MAPSCRSNORMAL)
        return;

    states_sync();

    if(((size_t)mi < g_no_enemies.size() && g_no_enemies[mi]) == on)
        return;

    g_no_enemies.resize(MAXMAPS2 * MAPSCRSNORMAL, 0);
    g_no_enemies[mi] = on;
    states_mark();
}

void q30_chart_set(int di, byte v)
{
    if(!q30_active() || !game || di < 0 || di >= MAXDMAPS * MAPSCRSNORMAL)
        return;

    states_sync();

    if(g_charts.size() != MAXDMAPS * MAPSCRSNORMAL)
        g_charts.resize(MAXDMAPS * MAPSCRSNORMAL, 0);

    if(g_charts[di] != v)
    {
        g_charts[di] = v;
        states_mark();
    }
}

// ---- the HP per heart a save's life is in ----------------------------------------------------
// 2.55/3.0 quests choose their HP per heart. Upstream keeps it in each save (its gamedata's
// generic 7), and its file select screen draws each save's hearts with it. Ours keep it in one
// more array at the end of globalRAM (magic, HP per heart), written with each save of a 2.55/3.0
// quest; 2.53 quests never get it. Saves made before 2.53.444.10 kept such a quest's life as if a
// heart were 16 HP (a new game's max life was the init data's hearts x 16); saves made from then
// until this array came keep the quest's own HP, with no array either. An array whose HP per
// heart is 0 marks a save told to be from before 2.53.444.10 by its save file (q30_note_save_file):
// its life is still the old amount, and is converted when it's continued.
const long Q30_HEARTS_MAGIC = 0x51333048;   // "Q30H"
const int64_t Q30_HEARTS_SINCE = 1795324699;    // 2026-11-22 05:18 UTC, when 2.53.444.10's change came

static ZScriptArray *save_hearts_array(gamedata *g, bool create)
{
    for(size_t i = g->globalRAM.size(); i > 0; --i)
    {
        ZScriptArray &a = g->globalRAM[i - 1];

        if(a.Size() == 2 && a[0] == Q30_HEARTS_MAGIC)
            return &a;
    }

    if(!create)
        return NULL;

    g->globalRAM.resize(g->globalRAM.size() + 1);
    ZScriptArray &a = g->globalRAM.back();
    a.Resize(2);
    a[0] = Q30_HEARTS_MAGIC;
    a[1] = 0;
    return &a;
}

// A save of the loaded 2.55/3.0 quest is kept (save_game, or a new save on the file select
// screen): the HP per heart its life is in goes with it.
void q30_mark_save_hearts(gamedata *g)
{
    if(g && q30_active())
        (*save_hearts_array(g, true))[1] = zc_hp_per_heart();
}

// When a save's states (above) were last written: their id is the time << 6, kept in 32 bits, so
// the time is known to 2^26 seconds, counted here from November 2026, when this player began
// writing them. False: the save has no states.
static bool save_states_time(gamedata *g, int64_t &t)
{
    for(size_t i = g->globalRAM.size(); i > 0; --i)
    {
        ZScriptArray &a = g->globalRAM[i - 1];

        if(a.Size() >= 2 && a[0] == Q30_STATE_MAGIC)
        {
            const int64_t since = 1793491200, wrap = (int64_t)1 << 26;     // 2026-11-01 00:00 UTC
            const int64_t low = (int64_t)(((uint32_t)a[1] >> 6) & (uint32_t)(wrap - 1));
            t = since + ((low - since) % wrap + wrap) % wrap;
            return true;
        }
    }

    return false;
}

// What a save of a 2.55/3.0 quest lacks in max life: `was` is what a new game of the quest began
// with before 2.53.444.10 (the init data's hearts x 16), `now` what it begins with since (the
// quest's own HP), hp its HP per heart. Heart containers and the rest added the quest's own
// amounts either way, so an old game's difference stays, even after later versions saved it. A
// save that keeps its HP per heart is never changed. One that doesn't is told to be old by its
// save file (the array's 0, above), by its states, last written before the change came, by a max
// life no game started since could have (below the new start), or by one that is the old start
// plus whole hearts and not the new start plus whole hearts; it is told to be newer by a max life
// below the old start. One that fits both and was written since can't be told apart from the save
// alone and is left as it is.
static int save_life_shortfall(gamedata *g, int hp, int was, int now)
{
    ZScriptArray *a = save_hearts_array(g, false);

    if(hp <= 0 || was == now || (a && (*a)[1] != 0))
        return 0;

    const int m = g->get_maxlife();
    int64_t t = 0;
    bool old;

    if(a || (save_states_time(g, t) && t < Q30_HEARTS_SINCE))
        old = true;
    else if(m < zc_min(was, now))
        old = false;    // (less than either start: nothing tells)
    else if(m < was || m < now)
        old = m < now;
    else
        old = (m - was) % hp == 0 && (m - now) % hp != 0;

    return old ? zc_max(now - was, hp - m) : 0;
}

// zelda.cpp init_game: what a continued save of the loaded 2.55/3.0 quest lacks in max life
// (above). The game's HP per heart is noted with it, so a later continue doesn't add it again.
int q30_old_save_life_shortfall(gamedata *g)
{
    if(!g || !q30_active())
        return 0;

    const int add = save_life_shortfall(g, zc_hp_per_heart(), zinit.hc * HP_PER_HEART, zc_init_maxlife());
    q30_mark_save_hearts(g);
    return add;
}

// A quest's start as save_life_shortfall needs it, for saves of quests that aren't loaded: read
// from the quest file once (q255_core.cpp), nothing kept. hp 0: not a 2.55/3.0 quest, or unreadable.
struct Q30QuestHearts
{
    int hp, was, now;
};

bool q255_peek_init_hearts(const char *filename, int &hp, int &hc, int &maxlife);   // q255_core.cpp

static Q30QuestHearts save_quest_hearts(gamedata *g)
{
    static std::map<std::string, Q30QuestHearts> read;
    Q30QuestHearts q = { 0, 0, 0 };

    if(g->get_quest() < 255 || !g->qstpath[0])
        return q;   // (1st to 4th quest: 2.53's)

    char path[2048];
    snprintf(path, sizeof(path), "%s%s", is_relative_filename(g->qstpath) ? qstdir : "", g->qstpath);

    if(!exists(path))
        snprintf(path, sizeof(path), "%s", g->qstpath);     // (as load_quest looks first)

    std::map<std::string, Q30QuestHearts>::iterator it = read.find(path);

    if(it != read.end())
        return it->second;

    int hp = 0, hc = 0, maxlife = 0;

    if(exists(path) && q255_peek_init_hearts(path, hp, hc, maxlife))
    {
        q.hp = hp;
        q.was = hc * HP_PER_HEART;
        q.now = maxlife;
    }

    read[path] = q;
    return q;
}

// load_savedgames (title.cpp): the save file was last written at `written`. Every save in a file
// written before 2.53.444.10 began then, so each 2.55/3.0 quest's save in it that keeps no HP per
// heart gets the array with 0, which goes with it when the file is written again.
void q30_note_save_file(gamedata *saves, int count, int64_t written)
{
    if(written <= 0 || written >= Q30_HEARTS_SINCE)
        return;

    for(int i = 0; i < count; ++i)
        if(saves[i].get_quest() && !save_hearts_array(saves + i, false) && save_quest_hearts(saves + i).hp > 0)
            save_hearts_array(saves + i, true);
}

// The file select screen (title.cpp): the HP per heart to draw a save's hearts with, and its max
// life as the game will load it. A save that keeps it uses its own; one that doesn't, its quest's,
// read from the save's quest file (not the quest loaded for the save's icon: the screen loads the
// built-in quest over it for its own tiles); a 2.53 quest's save, or one whose quest can't be
// read, 2.53's 16.
int q30_save_list_hearts(gamedata *g, int &maxlife)
{
    maxlife = g->get_maxlife();

    if(ZScriptArray *a = save_hearts_array(g, false))
        if((*a)[1] > 0)
            return (*a)[1] < 256 ? (int)(*a)[1] : HP_PER_HEART;

    const Q30QuestHearts q = save_quest_hearts(g);

    if(q.hp <= 0)
        return HP_PER_HEART;

    maxlife += save_life_shortfall(g, q.hp, q.was, q.now);
    return q.hp;
}

// title.cpp save_game: what changed since the last flush goes into the state array before the
// game is copied to its save slot (2.55/3.0 quests only), the HP per heart its life is in, the
// global variables past 255 and the objects scripts made
void zasm30_extra_gd_store(gamedata *g);    // ffscript.cpp
void zasm30_objects_store(gamedata *g);     // q30_scripts_objsave.h: what its scripts made

void q30_states_flush_for_save()
{
    if(q30_active())
    {
        states_flush();
        q30_mark_save_hearts(game);
        zasm30_extra_gd_store(game);
        zasm30_objects_store(game);
    }
}

// globalRAM is being remade (initZScriptArrayRAM): the counter array has to be looked for again.
void q30_hi_counter_forget()
{
    hc_game = NULL;
}

// kind: 0 the counter, 1 its maximum, 2 its drain counter. 0 for older quests and other numbers.
long q30_hi_counter(gamedata *g, int c, int kind)
{
    if(!g || quest_header_zelda_version < 0x255 || c < 32 || c >= Q30_MAX_COUNTERS)
        return 0;

    ZScriptArray *a = hi_counter_array(g, false);
    return a ? (*a)[(dword)(1 + kind * Q30_HI_CTRS + (c - 32))] : 0;
}

void q30_set_hi_counter(gamedata *g, int c, int kind, long value)
{
    if(!g || quest_header_zelda_version < 0x255 || c < 32 || c >= Q30_MAX_COUNTERS)
        return;

    ZScriptArray *a = hi_counter_array(g, value != 0);

    static const char *trace = getenv("ZC_Q30_CTRTRACE");
    if(trace && atoi(trace) == c && kind == 2)
        al_trace("q30: set counter %d drain %ld -> %ld (array %s)\n", c, a ? (long)(*a)[(dword)(1 + kind * Q30_HI_CTRS + (c - 32))] : 0L,
                 value, a ? "found" : "none");

    if(a)
        (*a)[(dword)(1 + kind * Q30_HI_CTRS + (c - 32))] = value;
}

// init_game remakes globalRAM after resetItems has set a new game's counters: these keep them.
std::vector<long> q30_take_hi_counters(bool firstplay)
{
    std::vector<long> v;
    ZScriptArray *a = (firstplay && game) ? hi_counter_array(game, false) : NULL;

    if(a)
        for(dword i = 0; i < a->Size(); ++i)
            v.push_back((*a)[i]);

    return v;
}

void q30_put_hi_counters(const std::vector<long> &v)
{
    if(!game || v.size() != Q30_CTR_ARRAY)
        return;

    ZScriptArray *a = hi_counter_array(game, true);

    for(dword i = 0; i < Q30_CTR_ARRAY; ++i)
        (*a)[i] = v[i];
}

// Items 256 and up that Link owns (upstream's game->item[] past 2.53's 256): one entry per item
// in another array at the end of globalRAM, so the save keeps them as it keeps the counters.
const long Q30_ITEMS_MAGIC = 0x51333049;    // "Q30I"
enum { Q30_ITEM_ARRAY = 1 + (Q30_MAX_ITEMS - MAXITEMS) };

// (saves from builds that kept items 256-511 only: their array is resized and kept)
enum { Q30_ITEM_ARRAY_512 = 1 + (512 - MAXITEMS) };

static ZScriptArray *hi_item_array(gamedata *g, bool create)
{
    for(size_t i = g->globalRAM.size(); i > 0; --i)
    {
        ZScriptArray &a = g->globalRAM[i - 1];

        if(a.Size() == Q30_ITEM_ARRAY && a[0] == Q30_ITEMS_MAGIC)
            return &a;

        if(a.Size() == Q30_ITEM_ARRAY_512 && a[0] == Q30_ITEMS_MAGIC)
        {
            a.Resize(Q30_ITEM_ARRAY);

            for(dword j = Q30_ITEM_ARRAY_512; j < Q30_ITEM_ARRAY; ++j)
                a[j] = 0;

            return &a;
        }
    }

    if(!create)
        return NULL;

    g->globalRAM.resize(g->globalRAM.size() + 1);
    ZScriptArray &a = g->globalRAM.back();
    a.Resize(Q30_ITEM_ARRAY);
    a[0] = Q30_ITEMS_MAGIC;

    for(dword i = 1; i < Q30_ITEM_ARRAY; ++i)
        a[i] = 0;

    return &a;
}

// The DMaps' disabled items past 255 (dmap * Q30_MAX_ITEMS + item), which dmap's array can't
// hold; item_disabled asks for the current DMap's (2.53 copies the rest into items_off).
static std::set<long> g_dmap_hi_disabled;

void q30_set_dmap_item_disabled(int dmap, int item)
{
    if(dmap < 0)
        g_dmap_hi_disabled.clear();
    else
        g_dmap_hi_disabled.insert((long)dmap * Q30_MAX_ITEMS + item);
}

// A script's dmapdata->DisabledItems[] past 255: set -1 asks, 0 clears, 1 sets.
bool q30_dmap_hi_item_disabled(int dmap, int item, int set)
{
    const long k = (long)dmap * Q30_MAX_ITEMS + item;

    if(set > 0)
        g_dmap_hi_disabled.insert(k);
    else if(set == 0)
        g_dmap_hi_disabled.erase(k);

    return g_dmap_hi_disabled.count(k) != 0;
}

bool q30_high_item_disabled(int item)
{
    return q30_active() && item >= MAXITEMS && item < Q30_MAX_ITEMS &&
           g_dmap_hi_disabled.count((long)currdmap * Q30_MAX_ITEMS + item) != 0;
}

static int g_items_end = MAXITEMS;     // q30_set_items_end

void q30_set_items_end(int count)
{
    g_items_end = count < MAXITEMS ? MAXITEMS : (count > Q30_MAX_ITEMS ? Q30_MAX_ITEMS : count);
}

int q30_items_end()
{
    return quest_header_zelda_version < 0x255 ? MAXITEMS : g_items_end;
}

bool q30_high_item_owned(int id)
{
    if(!game || quest_header_zelda_version < 0x255 || id < MAXITEMS || id >= Q30_MAX_ITEMS)
        return false;

    ZScriptArray *a = hi_item_array(game, false);
    return a && (*a)[(dword)(1 + id - MAXITEMS)] != 0;
}

void q30_set_high_item_owned(int id, bool owned)
{
    if(!game || quest_header_zelda_version < 0x255 || id < MAXITEMS || id >= Q30_MAX_ITEMS)
        return;

    ZScriptArray *a = hi_item_array(game, owned);

    if(a)
        (*a)[(dword)(1 + id - MAXITEMS)] = owned ? 1 : 0;
}

// As the counters (q30_take_hi_counters): a new game's, set before globalRAM is remade.
std::vector<long> q30_take_hi_items(bool firstplay)
{
    std::vector<long> v;
    ZScriptArray *a = (firstplay && game) ? hi_item_array(game, false) : NULL;

    if(a)
        for(dword i = 0; i < a->Size(); ++i)
            v.push_back((*a)[i]);

    return v;
}

void q30_put_hi_items(const std::vector<long> &v)
{
    if(!game || v.size() != Q30_ITEM_ARRAY)
        return;

    ZScriptArray *a = hi_item_array(game, true);

    for(dword i = 0; i < Q30_ITEM_ARRAY; ++i)
        (*a)[i] = v[i];
}

// A trigger's item with "Auto-grab" (upstream's set_forcegrab): Link takes it at his next item
// check, before anything else there (HeroClass::checkitems), not in the middle of the trigger.
static std::vector<long> g_autograb;

void q30_autograb_take()
{
    if(g_autograb.empty())
        return;

    const int act = Link.getAction();
    const bool holding = act == landhold1 || act == landhold2 || act == waterhold1 || act == waterhold2;
    std::vector<long> uids;
    uids.swap(g_autograb);

    for(size_t i = 0; i < uids.size(); ++i)
        for(int j = 0; j < items.Count(); ++j)
            if(items.spr(j)->getUID() == uids[i])
            {
                // (a held-up item waits while one is held up or a linked string is still to come)
                if((((item *)items.spr(j))->pickup & ipHOLDUP) && (holding || linkedmsgclk))
                    g_autograb.push_back(uids[i]);
                else
                {
                    Link.checkitems(j);

                    // (one he couldn't take yet is tried again next frame: it stays force-grabbed)
                    for(int k = 0; k < items.Count(); ++k)
                        if(items.spr(k)->getUID() == uids[i])
                        {
                            q30_set_autograb(uids[i], true);
                            break;
                        }
                }
                break;
            }
}

static void cut_fx(int cid, int type, int fx, int fy, int bx, int sx = -1000, int sy = 0);

// 2.55/3.0: the enemy an armos or grave combo holds, if it names its own (flag 1: attribute 8, or with flag 2
// that or attribute 9), else -1
int q30_armos_enemy(int cid)
{
    const Q30Combo *c = q30_combo(cid);

    if(!c || !(c->usrflags & 0x1))
        return -1;

    return (int)a_int(c->attributes[8 + ((c->usrflags & 0x2) ? zc_game_rand() % 2 : 0)]);
}

// itemsprite->ForceGrab
bool q30_autograbbed(long uid)
{
    return std::find(g_autograb.begin(), g_autograb.end(), uid) != g_autograb.end();
}

void q30_set_autograb(long uid, bool on)
{
    std::vector<long>::iterator it = std::find(g_autograb.begin(), g_autograb.end(), uid);

    if(on && it == g_autograb.end())
        g_autograb.push_back(uid);
    else if(!on && it != g_autograb.end())
        g_autograb.erase(it);
}

namespace
{

int cur_mi()
{
    return (currmap * MAPSCRSNORMAL) + homescr;
}

bool rule(int id)
{
    return g_rules_known && get_bit(g_rules, id) != 0;
}

// Upstream's region_is_lit (qr_NEW_DARKROOM, 237): a "toggle darkness" trigger flips it, and
// while it is set the dark screens show no darkness and the lit ones are dark (is_dark). Each
// screen load clears it; a scroll's old screens keep the value it had (scrolling_region_is_lit).
bool g_region_lit = false, g_scroll_region_lit = false;

bool new_darkroom_rule()
{
    return rule(237);
}

bool screen_dark(const mapscr *s, bool old_scroll_screen = false)
{
    const bool dark = (s->flags & fDARK) != 0;
    return (old_scroll_screen ? g_scroll_region_lit : g_region_lit) ? !dark : dark;
}

// upstream's is_any_room_dark: whether a screen here was dark as Link came, or as the lights were
// last switched. Sprites give light only then, so not in a room a script darkens by its flags.
bool g_any_dark = false;

// upstream's rule numbers, from qrs.h
enum
{
    qr30_OLD_FFC_FUNCTIONALITY = 400,
    qr30_BROKEN_COPYCAT_SELF_TRIGGER = 567,
    qr30_BROKEN_SELF_TRIGGERING_TRIGGERS = 569,
    qr30_AUTOCOMBO_ANY_LAYER = 346,
    qr30_AUTOCOMBO_LAYER_1 = 232,
    qr30_AUTOCOMBO_LAYER_2 = 233,
    qr30_CUSTOMCOMBOS_EVERY_LAYER = 340,
    qr30_CUSTOMCOMBOSLAYERS1AND2 = 197,
    qr30_DUNGEON_DMAPS_PERM_SECRETS = 204
};

bool can_perm_secret()
{
    return !isdungeon() || rule(qr30_DUNGEON_DMAPS_PERM_SECRETS);
}

bool do_trigger(const H &h, size_t idx, int special = 0, weapon *w = NULL);

// ---- the trigger log (q30_show.cpp) ----

// Why the last check of a trigger's conditions failed, and the values behind it
const char *g_why = "";
std::string g_why_more;

#define COND_FAIL(reason) do { g_why = reason; g_why_more.clear(); return false; } while(0)
#define COND_FAIL_WITH(reason, ...) do { g_why = reason; \
        g_why_more = show_trigger_log ? q30_text(__VA_ARGS__) : std::string(); return false; } while(0)

Q30TrigAt log_at(const H &h, size_t idx)
{
    Q30TrigAt at;
    at.screen = homescr;
    at.layer = h.layer;
    at.pos = h.pos;
    at.ffc = h.ffc;
    h_xy(h, at.x, at.y);
    h_size(h, at.w, at.h);
    at.x += q30_region_origin_x();
    at.y += q30_region_origin_y();
    at.combo = h_data(h);
    at.index = (int)idx;
    const Q30Combo *c = h_combo(h);

    if(c && idx < c->triggers.size())
        at.label = c->triggers[idx].label;

    return at;
}

void toggle_switches(dword flags, bool entry);
void toggle_gswitch(int state, bool entry);

typedef bool (*TrigCond)(const Q30Trigger &t, size_t idx, void *ctx);

std::string cause_name(TrigCond cond, void *ctx);      // what these triggers are set off by, for the log (the file's end)

bool execute(const H &h, TrigCond cond, void *ctx, int special = 0, weapon *w = NULL)
{
    const Q30Combo *c = h_combo(h);

    if(!c || c->triggers.empty())
        return false;

    const Q30TrigCause log_cause(show_trigger_log ? cause_name(cond, ctx) : std::string());
    int cid = h_data(h);
    bool ret = false;

    for(size_t idx = 0; idx < c->triggers.size(); ++idx)
    {
        const Q30Trigger &t = c->triggers[idx];

        if(!cond(t, idx, ctx))
            continue;

        ret = true;
        bool success = do_trigger(h, idx, special, w);
        (void)success;

        if(success && t.flags.get(Q30TF_CANCEL_TRIGGER))
            break;

        if(h_data(h) != cid)
            break;
    }

    return ret;
}

bool cond_flag(const Q30Trigger &t, size_t, void *ctx)
{
    return t.flags.get((size_t)(intptr_t)ctx);
}

bool cond_flag2(const Q30Trigger &t, size_t, void *ctx)
{
    const int *f = (const int *)ctx;
    return t.flags.get(f[0]) || t.flags.get(f[1]);
}

void for_all_positions(void (*fn)(const H &, void *), void *ctx, bool include_ffc = true)
{
    for(int lyr = 0; lyr < POSLAYERS; ++lyr)
    {
        if(lyr > 0 && (tmpscr2[lyr - 1].data.empty() || !tmpscr2[lyr - 1].valid))
            continue;

        for(int pos = 0; pos < 176; ++pos)
            fn(H(lyr, pos), ctx);
    }

    if(include_ffc)
    {
        for(int i = 0; i < tmpscr[0].ffc_count(); ++i)
        {
            if(tmpscr[0].ffdata[i] && !(tmpscr[0].ffflags[i] & ffCHANGER))
                fn(H(i), ctx);
        }
    }
}

// is this combo position's ffc at the given point?
bool ffc_at(int i, int x, int y)
{
    int fx = q30_zfix_int(tmpscr[0].ffx[i]);    // (upstream's ffcIsAt: getInt)
    int fy = q30_zfix_int(tmpscr[0].ffy[i]);
    return !(x < fx || x > fx + (tmpscr[0].ffwidth[i] & 63) || y < fy || y > fy + (tmpscr[0].ffheight[i] & 63))
        && !(tmpscr[0].ffflags[i] & (ffCHANGER | ffETHEREAL));
}

// ---- effects --------------------------------------------------------------------

int g_copycat_id = 0;
int g_copycat_skip_lyr = -1, g_copycat_skip_pos = -1, g_copycat_skip_ffc = -1;

bool cond_copycat(const Q30Trigger &t, size_t, void *)
{
    return t.trigcopycat == g_copycat_id && !t.flags.get(Q30TF_NO_COPYCAT_CAUSE);
}

void copycat_visit(const H &h, void *)
{
    if(h.is_ffc())
    {
        if(h.ffc == g_copycat_skip_ffc)
            return;
    }
    else if(h.layer == g_copycat_skip_lyr && h.pos == g_copycat_skip_pos)
        return;

    execute(h, cond_copycat, NULL);
}

void trig_copycat(byte copyid)
{
    if(g_copycat_id || !copyid)
        return;

    g_copycat_id = copyid;
    for_all_positions(copycat_visit, NULL, !rule(qr30_OLD_FFC_FUNCTIONALITY));
    g_copycat_id = 0;
}

void trig_copycat_from(int cid, const H &h, byte trigcopyid)
{
    if(g_copycat_id)
        return;

    bool skip_self = !rule(qr30_BROKEN_COPYCAT_SELF_TRIGGER) || h_data(h) == cid;

    if(h.is_ffc())
    {
        if(skip_self)
            g_copycat_skip_ffc = h.ffc;

        trig_copycat(trigcopyid);
        g_copycat_skip_ffc = -1;
    }
    else
    {
        if(skip_self)
        {
            g_copycat_skip_lyr = h.layer;
            g_copycat_skip_pos = h.pos;
        }

        trig_copycat(trigcopyid);
        g_copycat_skip_lyr = -1;
        g_copycat_skip_pos = -1;
    }
}

// the positions forming a "large combo", linked through large_combo_dirs
void large_combo_handles(const H &base, std::vector<H> &out)
{
    out.clear();
    out.push_back(base);

    if(base.is_ffc())
        return;

    static const int xo[4] = {0, 0, -1, 1};
    static const int yo[4] = {-1, 1, 0, 0};
    static const int opp[4] = {1, 0, 3, 2};
    std::vector<int> visited(1, base.pos);

    for(size_t n = 0; n < out.size(); ++n)
    {
        H cur = out[n];
        const Q30Combo *c = h_combo(cur);

        if(!c || !c->large_combo_dirs)
            continue;

        int cx = cur.pos & 15, cy = cur.pos >> 4;

        for(int dir = 0; dir < 4; ++dir)
        {
            if(!(c->large_combo_dirs & (1 << dir)))
                continue;

            int nx = cx + xo[dir], ny = cy + yo[dir];

            if(nx < 0 || nx > 15 || ny < 0 || ny > 10)
                continue;

            int npos = ny * 16 + nx;

            if(std::find(visited.begin(), visited.end(), npos) != visited.end())
                continue;

            H nh(cur.layer, npos);
            const Q30Combo *nc = h_combo(nh);

            if(!nc || !(nc->large_combo_dirs & (1 << opp[dir])))
                continue;

            visited.push_back(npos);
            out.push_back(nh);
        }
    }

    // top-left first: its settings are the ones read
    size_t lowest = 0;

    for(size_t q = 1; q < out.size(); ++q)
        if(out[q].pos < out[lowest].pos)
            lowest = q;

    std::swap(out[0], out[lowest]);
}

std::map<int, std::vector<byte> > g_large_active;

bool cond_large(const Q30Trigger &t, size_t, void *ctx)
{
    return t.large_combo_copycat == *(byte *)ctx && t.flags.get(Q30TF_TRIGGERED_BY_LARGE_COMBO_COPYCAT);
}

bool handle_large_copycat(const H &h, const Q30Trigger &t, weapon *w)
{
    if(h.is_ffc() || !t.flags.get(Q30TF_TRIGGER_LARGE_COMBO_COPYCAT))
        return false;

    std::vector<H> handles;
    large_combo_handles(h, handles);

    if(handles.empty())
        return false;

    byte id = t.large_combo_copycat;
    int key = handles[0].layer * 176 + handles[0].pos;
    std::vector<byte> &active = g_large_active[key];

    if(std::find(active.begin(), active.end(), id) != active.end())
        return false;

    active.push_back(id);

    for(size_t q = 0; q < handles.size(); ++q)
        execute(handles[q], cond_large, &id, 0, w);

    g_large_active[key].erase(std::find(g_large_active[key].begin(), g_large_active[key].end(), id));
    return true;
}

void change_combo(const H &h, int new_cid)
{
    if(new_cid < 0)
        new_cid = 0;
    else if(new_cid >= MAXCOMBOS)
        new_cid = MAXCOMBOS - 1;

    h_set_data(h, new_cid);
}

int cur_dlevel()
{
    return dlevel < MAXLEVELS ? (dlevel > 0 ? dlevel : 0) : 0;
}

int trig_counter(const Q30Trigger &t)
{
    long cost = t.trigctramnt;

    if(!cost)
        return 0;

    if(t.flags.get(Q30TF_COUNTERDISCOUNT))
    {
        int wmedal = current_item_id(itype_wealthmedal);

        if(wmedal >= 0)
        {
            if(itemsbuf[wmedal].flags & ITEM_FLAG1)
                cost = (cost * itemsbuf[wmedal].misc1) / 100;
            else
                cost += itemsbuf[wmedal].misc1;

            if(t.trigctramnt > 0 && cost < 0)
                cost = 1;
        }
    }

    return (int)cost;
}

// (upstream has 107 counters; gamedata keeps the ones past 2.53's 32 for newer quests)
int ctr_value(int ctr, bool *inf)
{
    *inf = false;

    if(ctr < 0 || ctr >= Q30_MAX_COUNTERS)
        return 0;

    if(ctr == 2 && current_item_power(itype_bombbag))
        *inf = true;
    else if(ctr == 3 && current_item_power(itype_quiver))
        *inf = true;
    else if(ctr == 1 && current_item_power(itype_wallet))
        *inf = true;

    return game->get_counter((byte)ctr);
}

int ctr_max(int ctr)
{
    return (ctr < 0 || ctr >= Q30_MAX_COUNTERS) ? 0 : game->get_maxcounter((byte)ctr);
}

void ctr_modify(int ctr, int amount, bool gradual)
{
    if(ctr < 0 || ctr >= Q30_MAX_COUNTERS)
        return;

    if(gradual)
        game->change_dcounter((short)amount, (byte)ctr);
    else
        game->change_counter((short)amount, (byte)ctr);
}

bool g_generic_secrets = false, g_generic_switchstate = false;

bool item_exists_cheap(int item_id)
{
    return item_id >= 0 && item_id < q30_items_end();
}

// Cooldown and other per-position state of an extra weapon, by the weapon's uid.
std::map<long, std::vector<int> > g_wpn_done;       // positions already checked this weapon

// The spots a weapon imitating a sword or hammer cut or pounded, layers 0-2 (upstream's wscreengrid
// and wscreengrid_layer), by the weapon's uid.
std::map<long, std::vector<byte> > g_wpn_cut;

bool wpn_done(weapon *w, int key)
{
    std::vector<int> &v = g_wpn_done[w->getUID()];
    return std::find(v.begin(), v.end(), key) != v.end();
}

void wpn_mark(weapon *w, int key)
{
    g_wpn_done[w->getUID()].push_back(key);
}

// 'Once Per Weapon' (2.55.18 / 3.0 ad25219): the triggers a weapon has fired, by weapon uid,
// as (position key, combo, trigger index). Only that trigger stops, not the combo's others.
typedef std::pair<int, std::pair<int, int> > WpnTrigKey;
std::map<long, std::vector<WpnTrigKey> > g_wpn_once;

bool wpn_fired_once(weapon *w, int key, int cid, size_t idx)
{
    std::map<long, std::vector<WpnTrigKey> >::iterator it = g_wpn_once.find(w->getUID());

    if(it == g_wpn_once.end())
        return false;

    WpnTrigKey k(key, std::make_pair(cid, (int)idx));
    return std::find(it->second.begin(), it->second.end(), k) != it->second.end();
}

void wpn_set_fired_once(weapon *w, int key, int cid, size_t idx)
{
    if(!wpn_fired_once(w, key, cid, idx))
        g_wpn_once[w->getUID()].push_back(WpnTrigKey(key, std::make_pair(cid, (int)idx)));
}

std::map<long, int> g_wpn_burn;             // fire levels triggers gave a weapon, by uid
bool g_respawn_forced = false;
int g_stun_clk = 0;
int g_pending_warp_type = -1, g_pending_warp_index = 0;
static bool g_pending_warp_pit = false;     // a pitfall's "Direct Warp": Link keeps his place (upstream's setpit)
static int g_pending_warp_sfx = 0;          // the warp combo's own sound
int g_pending_clear = 0;

void do_weapon_fx(weapon *w, const Q30Trigger &t)
{
    if(!w)
        return;

    if(t.flags.get(Q30TF_KILLWPN))
    {
        switch(w->id)
        {
        case wSword:
        case wHammer:
            break;

        default:
            if(w->dead == 0)
                w->dead = 1;
        }
    }

    int levels = (t.flags.get(Q30TF_IGNITE_ANYFIRE) ? 1 : 0) | (t.flags.get(Q30TF_IGNITE_STRONGFIRE) ? 2 : 0)
                 | (t.flags.get(Q30TF_IGNITE_MAGICFIRE) ? 4 : 0) | (t.flags.get(Q30TF_IGNITE_DIVINEFIRE) ? 8 : 0);

    if(levels)
    {
        if(t.flags.get(Q30TF_UNIGNITE_WEAPONS))
            g_wpn_burn[w->getUID()] &= ~levels;
        else
            g_wpn_burn[w->getUID()] |= levels;
    }
}

// Upstream's trigger_string (true: a string was shown)
bool play_string(int str)
{
    switch(str)
    {
    case -1:
        str = tmpscr[0].str;
        break;

    case -2:
        str = tmpscr[0].catchall;
        break;

    default:
        if(str <= -10 && str >= -17)
        {
            int di = (currdmap << 7) + homescr - (DMaps[currdmap].type == dmOVERW ? 0 : DMaps[currdmap].xoff);
            str = game->screen_d[di][-(str + 10)] / 10000L;
        }
    }

    if(str <= 0 || str >= msg_count)
        return false;

    donewmsg(str);
    return true;
}

void trigger_string(const Q30Trigger &t, bool success)
{
    long v = (success ? t.trig_msgstr : t.fail_msgstr);

    if(v)
        play_string((int)(v / 10000));
}

bool has_item_for(int item_id)
{
    return item_id >= 0 && item_id < q30_items_end() && game->get_item(item_id) && !item_disabled(item_id);
}

int q30_abs(int v) { return v < 0 ? -v : v; }

// names in the trigger log's reasons
const char *const log_dirs[8] = { "Up", "Down", "Left", "Right", "Up-Left", "Up-Right", "Down-Left", "Down-Right" };
const char *const log_states[17] = { "Door Up", "Door Down", "Door Left", "Door Right", "Screen Item", "Special Item",
    "Some Enemies Never Return", "Enemies Temp No Return", "Lockblock", "Boss Lockblock", "Chest", "Locked Chest", "Boss Chest",
    "Secrets", "Visited", "Light Triggers", "All Enemies Don't Return" };

const char *log_item(int item)
{
    return item >= 0 && item < ITEMCNT && item_string[item] ? item_string[item] : "the item";
}

std::string log_counter(int ctr)
{
    static const char *const names[7] = { "Life", "Rupees", "Bombs", "Arrows", "Magic", "Keys", "Super Bombs" };
    return ctr < 0 ? std::string("the counter") : ctr < 7 ? std::string(names[ctr]) : q30_text("Custom %d", ctr - 6);
}

int log_low_bit(dword bits)
{
    int n = 0;

    while(n < 31 && !(bits & (1u << n)))
        ++n;

    return n;
}

bool conditions(const H &h, size_t idx, bool &hasitem, bool side_effects)
{
    const Q30Combo *c = h_combo(h);

    if(!c || idx >= c->triggers.size())
        COND_FAIL("invalid trigger");

    const Q30Trigger &t = c->triggers[idx];

    if(t.flags.get(Q30TF_MAPVIEW_ONLY))
        COND_FAIL("the map view setting");

    int hero_x = int(Link.getX()), hero_y = int(Link.getY());
    int center_x, center_y;
    h_center(h, center_x, center_y);

    // viewport conditions: a combo is on screen unless its position is out of the 256x176 area
    {
        bool on_screen = t.flags.get(Q30TF_VIEWPORT_REQ_ONSCREEN);
        bool off_screen = t.flags.get(Q30TF_VIEWPORT_REQ_OFFSCREEN);

        if(on_screen && off_screen)
            COND_FAIL("both 'On Screen' and 'Off Screen' are required");

        if(on_screen || off_screen)
        {
            int cx, cy, w, ht;
            h_xy(h, cx, cy);
            h_size(h, w, ht);
            int r = t.viewport_cond_range;
            bool inside = !(cx + w <= -r || cx >= 256 + r || cy + ht <= -r || cy >= 176 + r);

            if(on_screen != inside)
                COND_FAIL("the viewport position");
        }
    }

    if(t.triggeritem)
    {
        hasitem = has_item_for(t.triggeritem);

        if(t.flags.get(Q30TF_INVERTITEM))
        {
            if(hasitem)
                COND_FAIL_WITH("Req Item (inverted)", "the player has %s (#%d)", log_item(t.triggeritem), t.triggeritem);
        }
        else if(!hasitem)
            COND_FAIL_WITH("Req Item", "the player doesn't have %s (#%d)", log_item(t.triggeritem), t.triggeritem);
    }

    if(t.trigprox)
    {
        // upstream: Link's exact place (zfix, 1/10000), and the distance in whole pixels as a
        // zfix's getInt (cut to 1/10000, then the nearest pixel), so a Link 23.6 px away is 24 away
        const int64_t lx10k = llround(double(Link.getX()) * 10000.0) + 80000;
        const int64_t ly10k = llround(double(Link.getY()) * 10000.0)
                             + ((t.flags.get(Q30TF_PROX_USE_SOL_HITBOX) && !get_bit(quest_rules, qr_LTTPCOLLISION)) ? 120000 : 80000);
        const int64_t cx10k = center_x * 10000LL, cy10k = center_y * 10000LL;
        auto zint = [](int64_t v) { return (long)(v / 10000 + (v % 10000) / 5000); };
        long d;

        if(t.flags.get(Q30TF_PROX_USE_SQUARE))
            d = zc_max(zint(lx10k > cx10k ? lx10k - cx10k : cx10k - lx10k), zint(ly10k > cy10k ? ly10k - cy10k : cy10k - ly10k));
        else
        {
            const double xd = (cx10k - lx10k) / 10000.0, yd = (cy10k - ly10k) / 10000.0;
            d = zint((int64_t)(sqrt(xd * xd + yd * yd) * 10000.0));
        }

        if(t.flags.get(Q30TF_INVERTPROX))
        {
            if(d < t.trigprox)
                COND_FAIL_WITH("Proximity (inverted)", "the player is %dpx away, needs %dpx or more", (int)d, (int)t.trigprox);
        }
        else if(d >= t.trigprox)
            COND_FAIL_WITH("Proximity", "the player is %dpx away, needs less than %dpx", (int)d, (int)t.trigprox);
    }

    if(t.flags.get(Q30TF_REQ_X_LE) || t.flags.get(Q30TF_REQ_X_GE) || t.flags.get(Q30TF_REQ_Y_LE) || t.flags.get(Q30TF_REQ_Y_GE)
        || t.flags.get(Q30TF_REQ_JUMP_LE) || t.flags.get(Q30TF_REQ_JUMP_GE))
    {
        int targ_x = a_int(t.req_player_x), targ_y = a_int(t.req_player_y);

        if(t.flags.get(Q30TF_REQ_X_REL))
            targ_x += center_x - 8;

        if(t.flags.get(Q30TF_REQ_Y_REL))
            targ_y += center_y - 8;

        if(t.flags.get(Q30TF_REQ_X_LE) && hero_x > targ_x)
            COND_FAIL_WITH("Player X", "the player's X is %d, needs %d or less", hero_x, targ_x);

        if(t.flags.get(Q30TF_REQ_X_GE) && hero_x < targ_x)
            COND_FAIL_WITH("Player X", "the player's X is %d, needs %d or more", hero_x, targ_x);

        if(t.flags.get(Q30TF_REQ_Y_LE) && hero_y > targ_y)
            COND_FAIL_WITH("Player Y", "the player's Y is %d, needs %d or less", hero_y, targ_y);

        if(t.flags.get(Q30TF_REQ_Y_GE) && hero_y < targ_y)
            COND_FAIL_WITH("Player Y", "the player's Y is %d, needs %d or more", hero_y, targ_y);

        long jump = -(long)int(Link.getFall()) * 100;   // fall is 1/100 pixel per frame, negative is up; upstream compares it to a zfix

        if(t.flags.get(Q30TF_REQ_JUMP_LE) && jump > t.req_player_jump)
            COND_FAIL_WITH("Player Jump", "the player's jump is %g, needs %g or less", jump / 10000.0, t.req_player_jump / 10000.0);

        if(t.flags.get(Q30TF_REQ_JUMP_GE) && jump < t.req_player_jump)
            COND_FAIL_WITH("Player Jump", "the player's jump is %g, needs %g or more", jump / 10000.0, t.req_player_jump / 10000.0);
    }

    long z_pix = (long)int(Link.getZ()) * 10000;

    if(t.flags.get(Q30TF_INVERT_PLAYER_Z))
    {
        if(z_pix >= t.req_player_z)
            COND_FAIL_WITH("Player Z (inverted)", "the player's Z is %g, needs less than %g", z_pix / 10000.0, t.req_player_z / 10000.0);
    }
    else if(z_pix < t.req_player_z)
        COND_FAIL_WITH("Player Z", "the player's Z is %g, needs %g or more", z_pix / 10000.0, t.req_player_z / 10000.0);

    if(t.req_player_dir && !(t.req_player_dir & (1 << Link.getDir())))
        COND_FAIL_WITH("Player Dir", "the player faces %s", log_dirs[Link.getDir() & 7]);

    if(t.flags.get(Q30TF_PLAYER_STANDING) && Link.q30_hz() > (fix)0)
        COND_FAIL("Player is standing");

    if(t.flags.get(Q30TF_PLAYER_NOTSTANDING) && Link.q30_hz() <= (fix)0)
        COND_FAIL("Player is not standing");

    if(t.flags.get(Q30TF_COND_DARK) || t.flags.get(Q30TF_COND_NODARK))
    {
        // (upstream's get_lights: with the new dark rooms the screen's darkness as drawn)
        bool lit = new_darkroom_rule() ? !screen_dark(&tmpscr[0]) : !darkroom;

        // qr_INVERTED_DARK_COMBO_TRIGGERS: 'only in the dark' and 'only in the light' the wrong way
        // round, as a quest from before compat version 76 expects them
        if(q30_version_rule(484))
            lit = !lit;

        if(t.flags.get(Q30TF_COND_DARK) && lit)
            COND_FAIL("Dark");

        if(t.flags.get(Q30TF_COND_NODARK) && !lit)
            COND_FAIL("Not Dark");
    }

    states_setup();
    int mi = cur_mi();

    if(t.trigstatemap > 0)
    {
        if(t.trigstatemap > map_count)
            COND_FAIL("the state map doesn't exist");

        mi = (t.trigstatemap - 1) * MAPSCRSNORMAL + t.trigstatescreen;
    }

    if(!t.req_screen_state.empty() || !t.unreq_screen_state.empty())
    {
        const dword states = q30_screen_states(mi);

        for(int q = 0; q < 17; ++q)     // (mMAXIND)
        {
            bool has = (states & (1 << q)) != 0;

            if(t.req_screen_state.get(q) && !has)
                COND_FAIL_WITH("Req States", "%s isn't set", log_states[q]);

            if(t.unreq_screen_state.get(q) && has)
                COND_FAIL_WITH("Unreq States", "%s is set", log_states[q]);
        }
    }

    if(!t.req_screen_ex_state.empty() || !t.unreq_screen_ex_state.empty())
    {
        for(int q = 0; q < 32; ++q)
        {
            bool has = (g_xstates[mi] & (1u << q)) != 0;

            if(t.req_screen_ex_state.get(q) && !has)
                COND_FAIL_WITH("Req ExStates", "ExState %d isn't set", q);

            if(t.unreq_screen_ex_state.get(q) && has)
                COND_FAIL_WITH("Unreq ExStates", "ExState %d is set", q);
        }
    }

    for(int dir = 0; dir < 4; ++dir)
    {
        if(t.req_screen_ex_door[dir].empty() && t.unreq_screen_ex_door[dir].empty())
            continue;

        for(int q = 0; q < 8; ++q)
        {
            bool has = (g_xdoors[mi * 4 + dir] & (1 << q)) != 0;

            if(t.req_screen_ex_door[dir].get(q) && !has)
                COND_FAIL_WITH("Req ExDoors", "ExDoor %s %d isn't set", log_dirs[dir], q);

            if(t.unreq_screen_ex_door[dir].get(q) && has)
                COND_FAIL_WITH("Unreq ExDoors", "ExDoor %s %d is set", log_dirs[dir], q);
        }
    }

    {
        bool req = t.flags.get(Q30TF_COMBOPOSSTATE_REQ);
        bool unreq = t.flags.get(Q30TF_COMBOPOSSTATE_UNREQ);

        if(req && unreq)
            COND_FAIL("both req and unreq Position State");

        if(req || unreq)
        {
            int key = h.is_ffc() ? 1000 + h.ffc : h.layer * 176 + h.pos;
            byte state = q30_pos_state(cur_mi(), key);

            if(req != ((state & (1 << t.combopos_state)) != 0))
                COND_FAIL_WITH("Position State", "PosState %d %s", (int)t.combopos_state, req ? "isn't set" : "is set");
        }
    }

    {
        int lvl = t.trigdmlevel > -1 ? t.trigdmlevel : cur_dlevel();

        if(t.flags.get(Q30TF_LITEM_COND) && (t.trig_levelitems & q30_level_items(lvl)) != t.trig_levelitems)
            COND_FAIL("Req Level Items");

        if(t.flags.get(Q30TF_LITEM_REVCOND) && (t.trig_levelitems & q30_level_items(lvl)) == t.trig_levelitems)
            COND_FAIL("Unreq Level Items");

        if((t.req_level_state & g_lvlswitches[lvl]) != t.req_level_state)
            COND_FAIL_WITH("Req LevelStates", "LevelState %d isn't set for level %d", log_low_bit(t.req_level_state & ~g_lvlswitches[lvl]), lvl);

        if(t.unreq_level_state & g_lvlswitches[lvl])
            COND_FAIL_WITH("Unreq LevelStates", "LevelState %d is set for level %d", log_low_bit(t.unreq_level_state & g_lvlswitches[lvl]), lvl);

        for(int q = 0; q < 256; ++q)
        {
            if(t.req_global_state.get(q) && !g_gswitch_timers[q])
                COND_FAIL_WITH("Req GlobalStates", "GlobalState %d isn't set", q);

            if(t.unreq_global_state.get(q) && g_gswitch_timers[q])
                COND_FAIL_WITH("Unreq GlobalStates", "GlobalState %d is set", q);
        }
    }

    if(t.chance_numerator < t.chance_denominator || !t.chance_numerator)
    {
        if(t.chance_numerator <= 0 || t.chance_denominator <= 0)
            COND_FAIL("Chance (0 in N)");

        if(zc_rand_range(t.chance_denominator - 1) >= t.chance_numerator)     // upstream's zc_rand(d - 1)
            COND_FAIL_WITH("Chance", "the %d in %d roll missed", (int)t.chance_numerator, (int)t.chance_denominator);
    }

    // everything checking for side effects goes here
    int ctrcost = trig_counter(t);

    if(ctrcost)
    {
        bool inf = false;
        bool perc = t.flags.get(Q30TF_COUNTER_PERCENT);
        bool partial = t.flags.get(Q30TF_COUNTER_PARTIAL_CONSUME);
        int ctrval = ctr_value(t.trigctr, &inf);
        int ctrmax = ctr_max(t.trigctr);

        if(perc)
            ctrcost = (int)((int64_t)ctrcost * ctrmax / 100);

        if(side_effects && t.flags.get(Q30TF_CTRNONLYTRIG) && t.flags.get(Q30TF_COUNTEREAT))
        {
            if(!inf && (partial || ctrval >= ctrcost))
                ctr_modify(t.trigctr, -ctrcost, t.flags.get(Q30TF_COUNTER_GRADUAL));
        }

        if(t.flags.get(Q30TF_COUNTERGE) && ctrval < ctrcost && !inf)
            COND_FAIL_WITH("Counter: Require >=", "%s is %d, needs %d or more", log_counter(t.trigctr).c_str(), ctrval, ctrcost);

        if(t.flags.get(Q30TF_COUNTERLT) && (ctrval >= ctrcost || inf))
            COND_FAIL_WITH("Counter: Require <", "%s is %s, needs less than %d", log_counter(t.trigctr).c_str(),
                           inf ? "infinite" : q30_text("%d", ctrval).c_str(), ctrcost);
    }

    return true;
}

// force-trigger handlers for exstates etc.

void do_ex_trigger(const H &h, size_t idx);

bool force_ex_trigger(const H &h, size_t idx, int xstate = -1)
{
    const Q30Combo *c = h_combo(h);

    if(!c || idx >= c->triggers.size())
        return false;

    const Q30Trigger &t = c->triggers[idx];

    if(t.flags.get(Q30TF_UNSETEXSTATE))
        return false;

    if(t.exstate > -1 && (xstate < 0 || xstate == t.exstate))
    {
        states_setup();

        if(xstate >= 0 || (g_xstates[cur_mi()] & (1u << t.exstate)))
        {
            do_ex_trigger(h, idx);
            return true;
        }
    }

    return false;
}

bool force_ex_door_trigger(const H &h, size_t idx, int dir = -1, int ind = 0)
{
    const Q30Combo *c = h_combo(h);

    if(!c || idx >= c->triggers.size() || dir > 3 || ind > 7)
        return false;

    const Q30Trigger &t = c->triggers[idx];

    if(t.flags.get(Q30TF_UNSETEXDOOR))
        return false;

    if(t.exdoor_dir > -1 && (dir < 0 || (dir == t.exdoor_dir && ind == t.exdoor_ind)))
    {
        states_setup();

        if(dir >= 0 || (g_xdoors[cur_mi() * 4 + t.exdoor_dir] & (1 << t.exdoor_ind)))
        {
            do_ex_trigger(h, idx);
            return true;
        }
    }

    return false;
}

bool force_combopos_trigger(const H &h, size_t idx)
{
    const Q30Combo *c = h_combo(h);

    if(!c || idx >= c->triggers.size())
        return false;

    const Q30Trigger &t = c->triggers[idx];

    if(!t.flags.get(Q30TF_COMBOPOSSTATE_CAUSE))
        return false;

    int key = h.is_ffc() ? 1000 + h.ffc : h.layer * 176 + h.pos;

    if(q30_pos_state(cur_mi(), key) & (1 << t.combopos_state))
    {
        do_ex_trigger(h, idx);
        return true;
    }

    return false;
}

void do_ex_trigger(const H &h, size_t idx)
{
    int cid = h_data(h);
    int ocs = h_cset(h);
    const Q30Combo *c = q30_combo(cid);

    if(!c || idx >= c->triggers.size())
        return;

    const Q30Trigger &t = c->triggers[idx];
    handle_large_copycat(h, t, NULL);

    if(t.trigcschange || t.flags.get(Q30TF_CSET_CHANGE_ABSOLUTE))
    {
        if(t.flags.get(Q30TF_CSET_CHANGE_ABSOLUTE))
            h_set_cset(h, t.trigcschange & 15);
        else
            h_set_cset(h, (ocs + t.trigcschange) & 15);
    }

    if(t.trigchange || t.flags.get(Q30TF_CMB_CHANGE_ABSOLUTE))
    {
        if(t.flags.get(Q30TF_CMB_CHANGE_ABSOLUTE))
            change_combo(h, t.trigchange);
        else
            change_combo(h, cid + t.trigchange);
    }

    if(t.flags.get(Q30TF_RESETANIM))
    {
        int cid2 = h_data(h);
        reset_combo_animation(cid2);
        reset_combo_animation2(cid2);
    }

    if(t.trigcopycat)
        trig_copycat_from(cid, h, t.trigcopycat);
}

bool trigger_type_effects(const H &h, const Q30Combo *c, const Q30Trigger &t, size_t idx,
                          weapon *w, int special, int cid, bool &used_bit);

void results(const H &h, const Q30Trigger &t, size_t idx, bool &hasitem, bool &used_bit, int special, PosInfo &timer,
             int cid, int ocs, weapon *w)
{
    int combo_x, combo_y, center_x, center_y;
    h_xy(h, combo_x, combo_y);
    h_center(h, center_x, center_y);

    if(t.flags.get(Q30TF_TOGGLEDARK))
    {
        // upstream's toggle_lights: the new dark rooms' region_is_lit, else the palette's
        // lit/dark toggling
        if(new_darkroom_rule())
            g_region_lit = !g_region_lit;
        else
        {
            naturaldark = !naturaldark;
            lighting(false, false);
        }

        q30_dark_decide();
    }

    if(t.flags.get(Q30TF_SECRETS))
    {
        used_bit = true;

        if(!(special & ctrigSECRETS) && !g_generic_secrets)
        {
            g_generic_secrets = true;
            hidden_entrance(0, true, false);
            g_generic_secrets = false;

            if(tmpscr[0].secretsfx)
                sfx(tmpscr[0].secretsfx);
        }

        if(can_perm_secret() && !(tmpscr[0].flags5 & fTEMPSECRETS))
            setmapflag(mSECRET);
    }

    if(t.flags.get(Q30TF_LEVELSTATE))
    {
        used_bit = true;

        if(!(special & ctrigSWITCHSTATE) && !g_generic_switchstate)
        {
            g_generic_switchstate = true;
            (states_mark(), g_lvlswitches[cur_dlevel()]) ^= (1u << t.trig_lstate);
            toggle_switches(1u << t.trig_lstate, false);
            g_generic_switchstate = false;
        }
    }

    if(t.flags.get(Q30TF_GLOBALSTATE))
    {
        used_bit = true;

        if(!(special & ctrigSWITCHSTATE) && !g_generic_switchstate)
        {
            long tmr = t.trig_statetime;
            int pair = t.trig_gstate;
            bool oldstate = g_gswitch_timers[pair] != 0;

            if(tmr > 0)
                (states_mark(), g_gswitch_timers[pair]) = tmr;
            else if(g_gswitch_timers[pair])
                (states_mark(), g_gswitch_timers[pair]) = 0;
            else
                (states_mark(), g_gswitch_timers[pair]) = -1;

            if(oldstate != (g_gswitch_timers[pair] != 0))
            {
                g_generic_switchstate = true;
                toggle_gswitch(pair, false);
                g_generic_switchstate = false;
            }
        }
    }

    if(t.trigsfx)
    {
        if(t.flags.get(Q30TF_SFX_KILL))
            stop_sfx(t.trigsfx);
        else
            sfx(t.trigsfx, t.sfx_pan < 0 ? pan(combo_x) : t.sfx_pan, t.flags.get(Q30TF_SFX_LOOP), !t.flags.get(Q30TF_SFX_NO_RESTART));
    }

    // A weapon's trigger runs inside Lwpns/Ewpns.animate: clearing a list there would
    // delete the running weapon, so these wait for the start of the next update.
    if(t.flags.get(Q30TF_KILLENEMIES))
        g_pending_clear |= 1;

    if(t.flags.get(Q30TF_CLEARENEMIES))
        g_pending_clear |= 2;

    if(t.flags.get(Q30TF_CLEARLWEAPONS))
        g_pending_clear |= 4;

    if(t.flags.get(Q30TF_CLEAREWEAPONS))
        g_pending_clear |= 8;

    if(t.triggeritem && hasitem && t.flags.get(Q30TF_CONSUMEITEM))
        takeitem(t.triggeritem);

    if(!t.flags.get(Q30TF_CTRNONLYTRIG) && t.flags.get(Q30TF_COUNTEREAT))
    {
        int ctrcost = trig_counter(t);

        if(ctrcost)
        {
            bool inf = false;
            int ctrval = ctr_value(t.trigctr, &inf);
            int ctrmax = ctr_max(t.trigctr);

            if(t.flags.get(Q30TF_COUNTER_PERCENT))
                ctrcost = (int)((int64_t)ctrcost * ctrmax / 100);

            if(!inf && (t.flags.get(Q30TF_COUNTER_PARTIAL_CONSUME) || ctrval >= ctrcost))
                ctr_modify(t.trigctr, -ctrcost, t.flags.get(Q30TF_COUNTER_GRADUAL));
        }
    }

    bool trigexstate = true;

    if(t.spawnenemy)
    {
        bool enm_ex = t.flags.get(Q30TF_EXSTENEMY);
        int numcreated = addenemy(combo_x, combo_y, t.spawnenemy, -10);
        (void)numcreated;

        if(enm_ex)
        {
            trigexstate = false;

            if(guys.Count() > 0)
                q30_note_enemy_exstate(((sprite *)guys.spr(guys.Count() - 1))->getUID(), t.exstate);
        }
    }

    if(t.spawnitem)
    {
        bool itm_ex = t.flags.get(Q30TF_EXSTITEM);
        bool specitem = t.flags.get(Q30TF_SPCITEM);

        if(specitem && getmapflag(mBELOW))
        {
            if(itm_ex)
                trigexstate = true;
        }
        else
        {
            int pflags = t.spawnip & (ipHOLDUP | ipTIMER );

            if(specitem)
                pflags |= ipONETIME2;

            int item_id = t.spawnitem;

            if(item_id < 0)
                item_id = select_dropitem(-item_id, combo_x, combo_y);

            item *itm = NULL;

            if(item_exists_cheap(item_id))
            {
                itm = new item((fix)combo_x, (fix)combo_y, (fix)0, item_id, pflags, 0);
                items.add(itm);
            }

            if(itm_ex)
            {
                trigexstate = false;

                if(itm)
                    q30_note_item_exstate(itm->getUID(), t.exstate);
            }

            if(t.flags.get(Q30TF_AUTOGRABITEM) && itm)
            {
                g_autograb.push_back(itm->getUID());    // (taken at Link's next item check)
            }
        }
    }

    // level items
    {
        int lvl = t.trigdmlevel > -1 ? t.trigdmlevel : cur_dlevel();
        bool set_it = t.flags.get(Q30TF_LITEM_SET), unset_it = t.flags.get(Q30TF_LITEM_UNSET);

        if(set_it && unset_it)
            q30_set_level_items(lvl, q30_level_items(lvl) ^ t.trig_levelitems);
        else if(set_it)
            q30_set_level_items(lvl, q30_level_items(lvl) | t.trig_levelitems);
        else if(unset_it)
            q30_set_level_items(lvl, q30_level_items(lvl) & ~t.trig_levelitems);
    }

    // graphics
    if(t.flags.get(Q30TF_TINT_CLEAR))
        q30_tint_clear();

    if(t.trigtint[0] || t.trigtint[1] || t.trigtint[2])
        q30_tint(t.trigtint[0], t.trigtint[1], t.trigtint[2]);

    if(t.triglvlpalette > -1)
        loadlvlpal(t.triglvlpalette);
    else if(t.triglvlpalette == -2)
        loadlvlpal(tmpscr[0].color);

    if(t.trigbosspalette > -1)
        loadpalset(csBOSS, pSprite(t.trigbosspalette));

    if(t.trigquaketime > -1)
        quakeclk = t.trigquaketime;

    if(t.trigwavytime > -1)
        wavy = t.trigwavytime;

    // status effects
    if(t.trig_swjinxtime > -2)
        Link.setSwordClk(t.trig_swjinxtime);

    if(t.trig_itmjinxtime > -2)
        Link.setItemClk(t.trig_itmjinxtime);

    if(t.trig_stuntime > 0)
        g_stun_clk = t.trig_stuntime;
    else if(t.trig_stuntime == 0)
        g_stun_clk = 0;

    if(t.trig_bunnytime == -1)      // upstream: -2, until cured ('-1' is the DMap's bunny effect)
        q30_set_bunny_clock(-2);
    else if(t.trig_bunnytime > -2)
        q30_set_bunny_clock(t.trig_bunnytime);

    // shield jinx has no state in 2.53's Link

    if(t.play_music > -2)
    {
        if(t.play_music == -1)
            playLevelMusic();
        else
            q30_play_quest_music(t.play_music);
    }

    if(t.exstate > -1)
    {
        states_setup();

        if(t.flags.get(Q30TF_UNSETEXSTATE))
            (states_mark(), g_xstates[cur_mi()]) &= ~(1u << t.exstate);
        else if(trigexstate)
            (states_mark(), g_xstates[cur_mi()]) |= (1u << t.exstate);
    }

    if(t.exdoor_dir > -1)
    {
        states_setup();

        if(t.flags.get(Q30TF_UNSETEXDOOR))
            (states_mark(), g_xdoors[cur_mi() * 4 + t.exdoor_dir]) &= (byte)~(1 << t.exdoor_ind);
        else
            (states_mark(), g_xdoors[cur_mi() * 4 + t.exdoor_dir]) |= (byte)(1 << t.exdoor_ind);
    }

    {
        bool do_set = t.flags.get(Q30TF_COMBOPOSSTATE_SET), do_unset = t.flags.get(Q30TF_COMBOPOSSTATE_UNSET);

        if(do_set || do_unset)
        {
            int key = h.is_ffc() ? 1000 + h.ffc : h.layer * 176 + h.pos;
            byte &state = q30_pos_state(cur_mi(), key);
            states_mark();
byte flag = (byte)(1 << t.combopos_state);

            if(do_set && do_unset)
                state ^= flag;
            else if(do_set)
                state |= flag;
            else
                state &= (byte)~flag;
        }
    }

    if(t.flags.get(Q30TF_RESPAWN_HERE))
    {
        g_respawn_forced = false;
        Link.setEntryPoints(center_x - 8, center_y - 8);
        g_respawn_forced = true;
    }

    if(t.flags.get(Q30TF_RESET_RESPAWN))
        g_respawn_forced = false;

    if(t.flags.get(Q30TF_REVERT_GRAVITY))
        q30_revert_gravity();
    else if(t.flags.get(Q30TF_SET_GRAVITY))
        q30_set_gravity(t.trig_gravity, t.trig_terminal_v);

    if(handle_large_copycat(h, t, w))
        used_bit = true;

    if(t.trigcschange || t.flags.get(Q30TF_CSET_CHANGE_ABSOLUTE))
    {
        used_bit = true;

        if(t.flags.get(Q30TF_CSET_CHANGE_ABSOLUTE))
            h_set_cset(h, t.trigcschange & 15);
        else
            h_set_cset(h, (ocs + t.trigcschange) & 15);
    }

    if(t.trigchange || t.flags.get(Q30TF_CMB_CHANGE_ABSOLUTE))
    {
        used_bit = true;

        if(t.flags.get(Q30TF_CMB_CHANGE_ABSOLUTE))
            change_combo(h, t.trigchange);
        else
            change_combo(h, cid + t.trigchange);
    }

    if(t.flags.get(Q30TF_RESETANIM))
    {
        int cid2 = h_data(h);
        reset_combo_animation(cid2);
        reset_combo_animation2(cid2);
    }

    if(t.trigcopycat)
    {
        used_bit = true;
        trig_copycat_from(cid, h, t.trigcopycat);
    }

    timer.data = h_data(h);

    if(t.trigcooldown)
        timer.t(idx).cooldown = t.trigcooldown;

    if(t.player_bounce)
        Link.setFall((fix)(-(t.player_bounce / 100)));

    if(t.flags.get(Q30TF_SETPLAYER_X_ABS))
        Link.setX(a_int(t.dest_player_x));
    else if(t.flags.get(Q30TF_SETPLAYER_X_REL_CMB))
        Link.setX(a_int(t.dest_player_x) + center_x - 8);
    else if(t.dest_player_x)
        Link.setX(int(Link.getX()) + a_int(t.dest_player_x));

    if(t.flags.get(Q30TF_SETPLAYER_Y_ABS))
        Link.setY(a_int(t.dest_player_y));
    else if(t.flags.get(Q30TF_SETPLAYER_Y_REL_CMB))
        Link.setY(a_int(t.dest_player_y) + center_y - 8);
    else if(t.dest_player_y)
        Link.setY(int(Link.getY()) + a_int(t.dest_player_y));

    if(t.flags.get(Q30TF_SETPLAYER_Z_ABS))
        Link.setZ(a_int(t.dest_player_z));
    else if(t.dest_player_z)
        Link.setZ(int(Link.getZ()) + a_int(t.dest_player_z));

    if(t.dest_player_dir > -1)
        Link.setDir(t.dest_player_dir);

    // ice: q30_ice state lives on the Link side
    if(t.force_ice_combo > -1)
        q30_force_ice(t.force_ice_combo);

    if(t.flags.get(Q30TF_FORCE_ICE_VX) || t.flags.get(Q30TF_FORCE_ICE_VY))
        q30_force_ice_velocity(t.flags.get(Q30TF_FORCE_ICE_VX), t.force_ice_vx, t.flags.get(Q30TF_FORCE_ICE_VY), t.force_ice_vy);
}

struct ActiveTrig
{
    bool is_ffc;
    int id, layer;
    size_t idx;
};

std::vector<ActiveTrig> g_active;

bool active_has(const H &h, size_t idx)
{
    int id = h.is_ffc() ? h.ffc : h.pos;

    for(size_t i = 0; i < g_active.size(); ++i)
        if(g_active[i].is_ffc == h.is_ffc() && g_active[i].id == id && g_active[i].layer == h.layer && g_active[i].idx == idx)
            return true;

    return false;
}

static int g_trig_trace = -1;

bool run_trigger_core(const H &h, size_t idx, int special, weapon *w, Q30TrigEnd &end)
{
    end = Q30TL_NOTHING;

    if(h.is_ffc() && rule(qr30_OLD_FFC_FUNCTIONALITY))
        return false;

    const Q30Combo *c = h_combo(h);

    if(!c || idx >= c->triggers.size())
        return false;

    if(h.is_ffc() && (tmpscr[0].ffflags[h.ffc] & ffCHANGER))
        return false;   // changers can't trigger

    const Q30Trigger &t = c->triggers[idx];
    int cid = h_data(h);
    int ocs = h_cset(h);
    bool hasitem = false;
    int key = h.is_ffc() ? 2000 + h.ffc : h.layer * 176 + h.pos;
    // A weapon that already fired a 'Once Per Weapon' trigger doesn't run any of it again: not
    // its weapon effects, and it doesn't count as firing for 'Cancel Trigger'.
    bool once_per_weapon = w && t.flags.get(Q30TF_ONCE_PER_WEAPON);

    if(once_per_weapon && wpn_fired_once(w, key, cid, idx))
        return false;

    if(w && t.flags.get(Q30TF_SEPARATEWEAPON))
    {
        if(once_per_weapon)
            wpn_set_fired_once(w, key, cid, idx);

        do_weapon_fx(w, t);
        end = Q30TL_WEAPON_EFFECTS;
        return true;
    }

    bool force_ex = false;

    for(size_t q = 0; q < c->triggers.size(); ++q)
    {
        const Q30Trigger &ex = c->triggers[q];

        if(ex.exstate > -1 && !ex.flags.get(Q30TF_UNSETEXSTATE) && force_ex_trigger(h, q))
        {
            force_ex = true;

            if(h_data(h) != cid)
                break;
        }

        if(ex.exdoor_dir > -1 && !ex.flags.get(Q30TF_UNSETEXDOOR) && force_ex_door_trigger(h, q))
        {
            force_ex = true;

            if(h_data(h) != cid)
                break;
        }

        if(ex.flags.get(Q30TF_COMBOPOSSTATE_CAUSE) && force_combopos_trigger(h, q))
        {
            force_ex = true;

            if(h_data(h) != cid)
                break;
        }
    }

    if(force_ex)
    {
        end = Q30TL_REAPPLIED;
        return true;
    }

    if(g_trig_trace < 0)
        g_trig_trace = getenv("ZC_Q30_TRIGTRACE") ? 1 : 0;

    if(!conditions(h, idx, hasitem, true))
    {
        if(g_trig_trace)
            al_trace("q30 trig FAIL cid %d idx %d type %d lyr %d pos %d ffc %d wpn %d item %d inv %d frame %d\n", cid, (int)idx, c->type, h.layer, h.pos, h.ffc,
                     w ? w->id : -1, (int)c->triggers[idx].triggeritem, (int)c->triggers[idx].flags.get(Q30TF_INVERTITEM), frame);

        end = Q30TL_FAILED;
        trigger_string(t, false);
        return false;
    }

    if(g_trig_trace)
        al_trace("q30 trig RUN cid %d idx %d type %d lyr %d pos %d ffc %d wpn %d special %d swjinx %d timer %d prox %d frame %d linkdir %d destdir %d dest %ld,%ld item %d inv %d chg %ld copycat %d\n", cid, (int)idx, c->type, h.layer, h.pos, h.ffc, w ? w->id : -1, special, (int)c->triggers[idx].trig_swjinxtime, (int)c->triggers[idx].trigtimer, (int)c->triggers[idx].trigprox, frame, Link.getDir(), (int)c->triggers[idx].dest_player_dir, c->triggers[idx].dest_player_x, c->triggers[idx].dest_player_y,
                 (int)c->triggers[idx].triggeritem, (int)c->triggers[idx].flags.get(Q30TF_INVERTITEM), c->triggers[idx].trigchange, (int)c->triggers[idx].trigcopycat);

    bool check_bit = w ? wpn_done(w, key) : false;
    bool used_bit = false;
    PosInfo &timer = h_info(h);
    bool dorun = !timer.t(idx).cooldown;

    if(dorun)
    {
        // (a step without its item, a chest or lock that stays shut, an armos that can't wake or a
        // shooter that doesn't fire ends the trigger here: none of its other effects run)
        if((t.flags.get(Q30TF_CMBTYPEFX) || c->type == Q30C_CUSTOMBLOCK)
           && !trigger_type_effects(h, c, t, idx, w, special, cid, used_bit))
        {
            end = Q30TL_TYPE_FAILED;
            return false;
        }

        if(!check_bit)
            results(h, t, idx, hasitem, used_bit, special, timer, cid, ocs, w);

        if(w && used_bit)
            wpn_mark(w, key);

        if(once_per_weapon)
            wpn_set_fired_once(w, key, cid, idx);
    }

    if(w)
        do_weapon_fx(w, t);

    if(dorun && !check_bit)
    {
        if(t.trig_genscr)
            q30_run_generic_script(t.trig_genscr);

        trigger_string(t, true);
    }

    // (a weapon still touching a combo it has triggered already did nothing new)
    end = !dorun ? Q30TL_COOLDOWN : check_bit ? Q30TL_NOTHING : Q30TL_FIRED;
    return true;
}

static bool do_trigger_run(const H &h, size_t idx, int special, weapon *w, Q30TrigEnd &end)
{
    if(rule(qr30_BROKEN_SELF_TRIGGERING_TRIGGERS))
    {
        bool broken_ret = run_trigger_core(h, idx, special, w, end);
        states_flush();
        return broken_ret;
    }

    if(active_has(h, idx))
        return false;

    ActiveTrig a;
    a.is_ffc = h.is_ffc();
    a.id = h.is_ffc() ? h.ffc : h.pos;
    a.layer = h.layer;
    a.idx = idx;
    g_active.push_back(a);
    bool ret = run_trigger_core(h, idx, special, w, end);
    g_active.pop_back();
    states_flush();
    return ret;
}

bool do_trigger(const H &h, size_t idx, int special, weapon *w)
{
    Q30TrigEnd end = Q30TL_NOTHING;

    if(!show_trigger_log)
        return do_trigger_run(h, idx, special, w, end);

    const Q30TrigAt at = log_at(h, idx);        // (before it changes its combo)
    const int by = w ? w->id : -1;
    Q30TrigRun run;
    q30_triglog_begin(run);
    const bool ret = do_trigger_run(h, idx, special, w, end);
    q30_triglog_end(run, at, by, end, g_why, g_why_more);
    return ret;
}

// ---- types --------------------------------------------------------------------

void trigger_cswitch_block(const H &h, const Q30Combo *c);
bool trigger_shooter(const Q30Combo *c, int wx, int wy);
void trigger_stepfx(const H &h, const Q30Combo *c, bool stepped);
void trigger_sign(const Q30Combo *c);
void do_cswitch(const Q30Combo *c, weapon *w);
void cutscene_effect(const H &h, const Q30Combo *c);
void do_generic_effect(const H &h, const Q30Combo *c, int cid, weapon *w);
void trigger_cuttable(const H &h, const Q30Combo *c, int cid);
bool trigger_step(const H &h, const Q30Combo *c);
bool trigger_chest(const H &h, const Q30Combo *c);
bool trigger_lockblock(const H &h, const Q30Combo *c);
bool trigger_armos_grave(const H &h, const Q30Combo *c, int cid, int tdir = -1);

// A save point combo's "Cmb Type Effects" (upstream combos.cpp trigger_save): flag 1 refills life
// to attribute 8 percent, flag 2 magic to attribute 9 percent, then attribute 10's save menu
// (1-based) or the save screen (Save and Quit for Save Point 2).
void trigger_save(const Q30Combo *c)
{
    const int save_type = c->type == cSAVE2 ? 1 : 0;

    if(c->usrflags & 0x1)       // restore life
    {
        word life = c->attributes[8] >= 100 * 10000L ? game->get_maxlife()
                    : word((int64_t)c->attributes[8] * game->get_maxlife() / (100 * 10000L));

        if(game->get_life() < life)
            game->set_life(life);
    }

    if(c->usrflags & 0x2)       // restore magic
    {
        word magic = c->attributes[9] >= 100 * 10000L ? game->get_maxmagic()
                     : word((int64_t)c->attributes[9] * game->get_maxmagic() / (100 * 10000L));

        if(game->get_magic() < magic)
            game->set_magic(magic);
    }

    const bool continue_point = (tmpscr->flags4 & fSAVEROOM) != 0;

    if(!q30_savemenu_save_point(a_int(c->attributes[10]), continue_point))
        save_game(continue_point, save_type);
}

// A warp can't run while triggers are being walked: Link's frame picks it up. As upstream's
// trigger_warp: only the auto warps use the side warps, a pit (and a warp with the screen's direct
// warp flag) keeps Link where he is, and a warp set to none does nothing.
void queue_warp(const Q30Combo *c)
{
    const int type = c->type;
    int letter;

    switch(type)
    {
    case cSTAIRB: case cSWIMWARPB: case cDIVEWARPB: case cPITB: case cAWARPB: case cSWARPB: letter = 1; break;
    case cSTAIRC: case cSWIMWARPC: case cDIVEWARPC: case cPITC: case cAWARPC: case cSWARPC: letter = 2; break;
    case cSTAIRD: case cSWIMWARPD: case cDIVEWARPD: case cPITD: case cAWARPD: case cSWARPD: letter = 3; break;
    case cSTAIRR: case cPITR: case cAWARPR: case cSWARPR: letter = zc_game_rand() % 4; break;
    default: letter = 0;
    }

    const bool autowarp = type == cAWARPA || type == cAWARPB || type == cAWARPC || type == cAWARPD || type == cAWARPR;
    const bool sensitive = type == cSWARPA || type == cSWARPB || type == cSWARPC || type == cSWARPD || type == cSWARPR;
    const bool pit = type == cPIT || type == cPITB || type == cPITC || type == cPITD || type == cPITR;
    const mapscr &s = tmpscr[currscr < 128 ? 0 : 1];

    if((autowarp ? s.sidewarptype[letter] : s.tilewarptype[letter]) == wtNOWARP)
        return;

    g_pending_warp_type = autowarp ? 1 : 0;
    g_pending_warp_index = letter;
    g_pending_warp_pit = pit || (autowarp && (tmpscr[0].flags5 & fDIRECTAWARP)) || (sensitive && (tmpscr[0].flags5 & fDIRECTSWARP));
    g_pending_warp_sfx = (int)a_int(c->attributes[8]);
}

// The effects of the combo's type ("->ComboType Effects"). False: they failed, and with them the trigger.
bool trigger_type_effects(const H &h, const Q30Combo *c, const Q30Trigger &t, size_t idx,
                          weapon *w, int special, int cid, bool &used_bit)
{
    int type = c->type;

    switch(type)
    {
    case cSCRIPT1: case cSCRIPT2: case cSCRIPT3: case cSCRIPT4: case cSCRIPT5:
    case Q30C_SCRIPT6: case Q30C_SCRIPT7: case Q30C_SCRIPT8: case Q30C_SCRIPT9: case Q30C_SCRIPT10:
    case Q30C_TRIGGERGENERIC:
        do_generic_effect(h, c, cid, w);
        break;

    case Q30C_CUSTOMBLOCK:
        if(w)
        {
            if(w->dead == 0)
                w->dead = 1;

            if(a_int(c->attributes[8]))
                sfx(a_int(c->attributes[8]));
        }

        break;
    }

    int key = h.is_ffc() ? 2000 + h.ffc : h.layer * 176 + h.pos;

    if(w && wpn_done(w, key))
        return true;

    used_bit = true;

    switch(type)
    {
    case Q30C_CSWITCH:
        do_cswitch(c, w);
        break;

    case Q30C_CSWITCHBLOCK:
        trigger_cswitch_block(h, c);
        break;

    case Q30C_SIGNPOST:
        if(!(special & ctrigIGNORE_SIGN))
            trigger_sign(c);

        break;

    case cSLASH: case cSLASHITEM: case cBUSH: case cFLOWERS: case cTALLGRASS:
    case cTALLGRASSNEXT: case cSLASHNEXT: case cSLASHNEXTITEM: case cBUSHNEXT:
    case cSLASHTOUCHY: case cSLASHITEMTOUCHY: case cBUSHTOUCHY: case cFLOWERSTOUCHY:
    case cTALLGRASSTOUCHY: case cSLASHNEXTTOUCHY: case cSLASHNEXTITEMTOUCHY:
    case cBUSHNEXTTOUCHY:
        trigger_cuttable(h, c, cid);
        break;

    case cSTEP: case cSTEPSAME: case cSTEPALL:
        return trigger_step(h, c);

    case cCHEST: case cLOCKEDCHEST: case cBOSSCHEST:
        return trigger_chest(h, c);

    case cLOCKBLOCK: case cBOSSLOCKBLOCK:
        return trigger_lockblock(h, c);

    case cARMOS: case cBSGRAVE: case cGRAVE:
        return trigger_armos_grave(h, c, cid);

    case Q30C_STEPSFX:
        trigger_stepfx(h, c, false);
        break;

    case cSTAIR: case cSTAIRB: case cSTAIRC: case cSTAIRD: case cSTAIRR:
    case cSWIMWARP: case cSWIMWARPB: case cSWIMWARPC: case cSWIMWARPD:
    case cDIVEWARP: case cDIVEWARPB: case cDIVEWARPC: case cDIVEWARPD:
    case cPIT: case cPITB: case cPITC: case cPITD: case cPITR:
    case cAWARPA: case cAWARPB: case cAWARPC: case cAWARPD: case cAWARPR:
    case cSWARPA: case cSWARPB: case cSWARPC: case cSWARPD: case cSWARPR:
        queue_warp(c);
        break;

    case cDAMAGE1: case cDAMAGE2: case cDAMAGE3: case cDAMAGE4:
    case cDAMAGE5: case cDAMAGE6: case cDAMAGE7:
        Link.q30_trigger_damage(cid);
        break;

    case Q30C_SHOOTER:
    {
        int x, y;
        h_xy(h, x, y);
        return trigger_shooter(c, x, y);
    }

    case Q30C_CUTSCENETRIG:
        q30_cutscene_flags(c);
        break;

    case Q30C_CUTSCENEEFFECT:
        cutscene_effect(h, c);
        break;

    case cSAVE: case cSAVE2:
        trigger_save(c);
        break;

    case Q30C_SWITCHHOOK:       // Link and it change places
        return q30_switchhook_block(h.is_ffc() ? -1 : h.pos, h.is_ffc() ? h.ffc : -1);

    case cSPINTILE1:
    {
        int x, y;
        h_xy(h, x, y);
        addenemy(x, y, (h_cset(h) << 12) + eSPINTILE1, animated_combo_table[cid][1] + zc_max(1, combobuf[cid].frames));

        if(!q30_version_rule(574) && h_data(h) == cid)      // qr_BROKEN_SPINTILE_COMBO_CHANGE
            change_combo(h, cid + 1);

        break;
    }

    default:
        used_bit = false;
    }

    return true;
}

// ---- generic combos ---------------------------------------------------------------

void do_generic_effect(const H &h, const Q30Combo *c, int cid, weapon *w)
{
    if(c->type < Q30C_TRIGGERGENERIC && !(c->usrflags & 0x100))
        return;     // script combos need the Engine flag

    int x, y;
    h_xy(h, x, y);
    mapscr *m = h_scr(h);

    if(!m)
        return;

    int key = h.is_ffc() ? 2000 + h.ffc : h.layer * 176 + h.pos;

    if(w && wpn_done(w, key) && !(c->usrflags & 0x10))
    {
        if(c->usrflags & 0x80)
        {
            if(w->id != wSword && w->id != wHammer && w->dead == 0)
                w->dead = 1;
        }

        return;
    }

    if(c->usrflags & 0x1)           // decoration
    {
        const int dtype = (int)a_int(c->attributes[8]);

        if(!(c->usrflags & 0x200))
            q30_combo_sprite_at(x, y, dtype);       // its own sprite
        else switch(dtype)
        {
        case 2:
            decorations.add(new dFlowerClippings((fix)x, (fix)y, dFLOWERCLIPPINGS, 0));
            break;

        case 3:
            decorations.add(new dGrassClippings((fix)x, (fix)y, dGRASSCLIPPINGS, 0));
            break;

        default:
            decorations.add(new dBushLeaves((fix)x, (fix)y, dBUSHLEAVES, 0));
            break;
        }
    }

    int it = -1;

    if(c->usrflags & 0x2)
    {
        long id = a_int(c->attributes[9]);

        if(c->usrflags & 0x400)
            it = (int)id;
        else
            it = select_dropitem((int)id, x, y);
    }

    if(it >= 0 && it < q30_items_end())
        items.add(new item((fix)x, (fix)y, (fix)0, it, ipBIGRANGE + ipTIMER, 0));

    if((c->usrflags & 0x20) && !getmapflag(mBELOW) && m->catchall < q30_items_end())
    {
        items.add(new item((fix)x, (fix)y, (fix)0, m->catchall, ipONETIME2 | ipBIGRANGE
                           | ((itemsbuf[m->catchall].family == itype_triforcepiece || (m->flags3 & fHOLDITEM)) ? ipHOLDUP : 0)
                           | ((m->flags8 & 0x80) ? Q30_IP_SECRETS : 0)      // fITEMSECRET
                          , 0));
    }

    int ft = a_int(c->attributes[11]);

    if(ft < 0)
        ft = 0;
    else if(ft > 43)
        ft = 43;

    if(c->usrflags & 0x40)      // screen secret combo
    {
        if(!h.is_ffc())
        {
            h_set_data(h, tmpscr[0].secretcombo[ft]);
            h_set_cset(h, tmpscr[0].secretcset[ft]);
            m->sflag[h.pos] = tmpscr[0].secretflag[ft];
        }
        else
        {
            h_set_data(h, tmpscr[0].secretcombo[ft]);
            h_set_cset(h, tmpscr[0].secretcset[ft]);
        }

        if(a_int(c->attributes[10]) > 0)
            sfx(a_int(c->attributes[10]), pan(x));
    }

    if(c->usrflags & 0x8)       // loop to next combo / undercombo
    {
        const Q30Combo *loop = c;
        int lc = cid, guard = 0;

        do
        {
            if(loop->usrflags & 0x800)
            {
                h_set_data(h, tmpscr[0].undercombo);
                h_set_cset(h, tmpscr[0].undercset);

                if(!h.is_ffc())
                    m->sflag[h.pos] = 0;
            }
            else
                h_set_data(h, zc_min(h_data(h) + 1, MAXCOMBOS - 1));

            if(loop->usrflags & 0x800)
                break;

            if(!(loop->usrflags & 0x10))
                break;

            lc = h_data(h);
            loop = q30_combo(lc);
        }
        while(loop && (loop->usrflags & 0x10) && loop->type == Q30C_TRIGGERGENERIC && lc < MAXCOMBOS - 1 && ++guard < 1024);

        if(a_int(c->attributes[10]) > 0)
            sfx(a_int(c->attributes[10]), pan(x));
    }

    if(c->usrflags & 0x2000)
        addenemy(x, y, a_int(c->attributes[12]), (c->usrflags & 0x1000) ? 0 : -15);

    if(w)
    {
        wpn_mark(w, key);

        if((c->usrflags & 0x80) && w->id != wSword && w->id != wHammer && w->dead == 0)
            w->dead = 1;
    }
}

void trigger_sign(const Q30Combo *c)
{
    play_string(a_int(c->attributes[0]));
}

void do_cswitch(const Q30Combo *c, weapon *w)
{
    unsigned pair = a_int(c->attributes[8]);

    if(pair > 255)
        return;

    if(c->usrflags & 0x400)         // global state
    {
        long tmr = a_int(c->attributes[2]);
        bool oldstate = g_gswitch_timers[pair] != 0;

        if(tmr > 0)
            (states_mark(), g_gswitch_timers[pair]) = tmr;
        else if(g_gswitch_timers[pair])
            (states_mark(), g_gswitch_timers[pair]) = 0;
        else
            (states_mark(), g_gswitch_timers[pair]) = -1;

        if(oldstate != (g_gswitch_timers[pair] != 0))
            toggle_gswitch(pair, false);
    }
    else
    {
        if(pair > 31)
            return;

        (states_mark(), g_lvlswitches[cur_dlevel()]) ^= (1u << pair);
        toggle_switches(1u << pair, false);
    }

    if(w && (c->usrflags & 0x1) && w->dead == 0 && w->id != wSword && w->id != wHammer)
        w->dead = 1;

    if(a_int(c->attributes[9]))
        sfx(a_int(c->attributes[9]));
}

void apply_block_toggle(const H &h, int cmbofs, int csofs)
{
    change_combo(h, h_data(h) + cmbofs);
    h_set_cset(h, (h_cset(h) + csofs) & 15);
    int n = h_data(h);
    reset_combo_animation(n);
    reset_combo_animation2(n);
}

void trigger_cswitch_block(const H &h, const Q30Combo *c)
{
    int cmbofs = a_int(c->attributes[0]), csofs = a_int(c->attributes[1]);
    apply_block_toggle(h, cmbofs, csofs);

    int bx, by;
    h_xy(h, bx, by);

    if(h.is_ffc())
    {
        bx += 8;
        by += 8;
    }

    int rpos = ((bx / 16) & 15) + (by / 16) * 16;

    if(rpos < 0 || rpos > 175)
        return;

    for(int lyr = 0; lyr <= 6; ++lyr)
    {
        if(lyr == h.layer)
            continue;

        if(!(c->usrflags & (1 << lyr)))
            continue;

        H other(lyr, rpos);
        mapscr *m = h_scr(other);

        if(!m || !m->data[rpos])
            continue;

        apply_block_toggle(other, cmbofs, csofs);
    }

    if(c->usrflags & 0x400)
    {
        int fx = bx + 8, fy = by + 8;

        for(int q = 0; q < tmpscr[0].ffc_count(); ++q)
        {
            if(h.is_ffc() && q == h.ffc)
                continue;

            if(tmpscr[0].ffdata[q] && ffc_at(q, fx, fy))
                apply_block_toggle(H(q), cmbofs, csofs);
        }
    }
}

void toggle_pos(mapscr *scr, int pos, int cmbofs, int csofs, bool entry, dword usrflags)
{
    int next = scr->data[pos] + cmbofs;

    if(next < 0)
        next = 0;
    else if(next >= MAXCOMBOS)
        next = MAXCOMBOS - 1;

    scr->data[pos] = (word)next;
    scr->cset[pos] = (byte)((scr->cset[pos] + csofs) & 15);

    if(entry && (usrflags & 0x80))
    {
        // skip through cycling combos on screen entry
        std::vector<int> seen(1, next);
        int guard = 0;

        while(combobuf[next].nextcombo != 0 && ++guard < 256)
        {
            int cid = combobuf[next].nextcombo;

            if(std::find(seen.begin(), seen.end(), cid) != seen.end())
                break;

            scr->data[pos] = (word)cid;

            if(!(combobuf[next].animflags & 0x04))
                scr->cset[pos] = combobuf[next].nextcset;

            seen.push_back(cid);
            next = cid;
        }
    }

    reset_combo_animation(scr->data[pos]);
    reset_combo_animation2(scr->data[pos]);
}

bool is_switch_type(int t)
{
    return t == Q30C_CSWITCH || t == Q30C_CSWITCHBLOCK;
}

struct LevelCond { dword flags; };

bool cond_level_trigger(const Q30Trigger &t, size_t, void *ctx)
{
    dword flags = *(dword *)ctx;
    return t.flags.get(Q30TF_TRIGLEVELSTATE) && t.trig_lstate < 32 && (flags & (1u << t.trig_lstate));
}

// qr_SWITCHES_AFFECT_MOVINGBLOCKS: a push block that is a switch or a switch block changes while it moves, by
// level states (flags) or global ones (states)
void toggle_moving_block(dword flags, const bool *states)
{
    if(!rule(349) || mblock2.clk <= 0)
        return;

    const Q30Combo *c = q30_combo(mblock2.bcombo);

    if(!c || !is_switch_type(c->type) || ((c->usrflags & 0x400) != 0) != (states != NULL))
        return;

    const unsigned attr = a_int(c->attributes[8]);

    if(states ? (attr >= 256 || !states[attr]) : (attr >= 32 || !(flags & (1u << attr))))
        return;

    mblock2.bcombo = vbound(mblock2.bcombo + (int)a_int(c->attributes[0]), 0, MAXCOMBOS - 1);
    mblock2.cs = (mblock2.cs + (int)a_int(c->attributes[1])) & 15;

    if(combobuf[mblock2.bcombo].animflags & AF_CYCLE)
    {
        reset_combo_animation(mblock2.bcombo);
        reset_combo_animation2(mblock2.bcombo);
    }
}

void toggle_switches(dword flags, bool entry)
{
    if(!flags)
        return;

    byte togglegrid[176];
    memset(togglegrid, 0, sizeof(togglegrid));

    for(int lyr = 0; lyr <= 6; ++lyr)
    {
        mapscr *scr = lyr ? &tmpscr2[lyr - 1] : &tmpscr[0];

        if(lyr && (!scr->valid || scr->data.empty()))
            continue;

        for(int pos = 0; pos < 176; ++pos)
        {
            const Q30Combo *c = q30_combo(scr->data[pos]);

            if(c && !c->triggers.empty())
                execute(H(lyr, pos), cond_level_trigger, &flags, ctrigSWITCHSTATE);

            if(!c)
                continue;

            unsigned attr = a_int(c->attributes[8]);

            if(!is_switch_type(c->type) || attr >= 32 || (c->usrflags & 0x400) || !(flags & (1u << attr)))
                continue;

            int cmbofs = a_int(c->attributes[0]), csofs = a_int(c->attributes[1]);
            dword cflags = c->usrflags;
            int ctype = c->type;

            toggle_pos(scr, pos, cmbofs, csofs, entry, cflags);
            togglegrid[pos] |= (byte)(1 << lyr);

            if(ctype == Q30C_CSWITCH)
                continue;

            for(int lyr2 = 0; lyr2 < 7; ++lyr2)
            {
                if(lyr == lyr2 || !(cflags & (1 << lyr2)) || (togglegrid[pos] & (1 << lyr2)))
                    continue;

                mapscr *s2 = lyr2 ? &tmpscr2[lyr2 - 1] : &tmpscr[0];

                if(lyr2 && (!s2->valid || s2->data.empty()))
                    continue;

                if(!s2->data[pos])
                    continue;

                const Q30Combo *c2 = q30_combo(s2->data[pos]);

                if(c2 && lyr2 > lyr && is_switch_type(c2->type) && !(cflags & 0x400)
                    && (unsigned)a_int(c2->attributes[8]) < 32 && (flags & (1u << a_int(c2->attributes[8]))))
                    continue;   // a switch/block that will be hit later in the loop

                toggle_pos(s2, pos, cmbofs, csofs, entry, cflags);
                togglegrid[pos] |= (byte)(1 << lyr2);
            }
        }
    }

    toggle_moving_block(flags, NULL);

    for(int i = 0; i < tmpscr[0].ffc_count(); ++i)
    {
        if(tmpscr[0].ffdata[i])
            execute(H(i), cond_level_trigger, &flags, ctrigSWITCHSTATE);
    }
}

bool cond_global_trigger(const Q30Trigger &t, size_t, void *ctx)
{
    const bool *states = (const bool *)ctx;
    return t.flags.get(Q30TF_TRIGGLOBALSTATE) && states[t.trig_gstate];
}

void toggle_gswitches(bool *states, bool entry)
{
    byte togglegrid[176];
    memset(togglegrid, 0, sizeof(togglegrid));

    for(int lyr = 0; lyr <= 6; ++lyr)
    {
        mapscr *scr = lyr ? &tmpscr2[lyr - 1] : &tmpscr[0];

        if(lyr && (!scr->valid || scr->data.empty()))
            continue;

        for(int pos = 0; pos < 176; ++pos)
        {
            const Q30Combo *c = q30_combo(scr->data[pos]);

            if(!c)
                continue;

            if(!c->triggers.empty())
                execute(H(lyr, pos), cond_global_trigger, states, ctrigSWITCHSTATE);

            if(!(c->usrflags & 0x400))
                continue;

            if(!is_switch_type(c->type))
                continue;

            unsigned attr = a_int(c->attributes[8]);

            if(attr >= 256 || !states[attr])
                continue;

            int cmbofs = a_int(c->attributes[0]), csofs = a_int(c->attributes[1]);
            dword cflags = c->usrflags;
            int ctype = c->type;
            toggle_pos(scr, pos, cmbofs, csofs, entry, cflags);
            togglegrid[pos] |= (byte)(1 << lyr);

            if(ctype == Q30C_CSWITCH)
                continue;

            for(int lyr2 = 0; lyr2 <= 6; ++lyr2)
            {
                if(lyr == lyr2 || !(cflags & (1 << lyr2)) || (togglegrid[pos] & (1 << lyr2)))
                    continue;

                mapscr *s2 = lyr2 ? &tmpscr2[lyr2 - 1] : &tmpscr[0];

                if(lyr2 && (!s2->valid || s2->data.empty()))
                    continue;

                if(!s2->data[pos])
                    continue;

                const Q30Combo *c2 = q30_combo(s2->data[pos]);

                if(c2 && lyr2 > lyr && is_switch_type(c2->type) && (c2->usrflags & 0x400)
                    && (unsigned)a_int(c2->attributes[8]) < 256 && states[a_int(c2->attributes[8])])
                    continue;

                toggle_pos(s2, pos, cmbofs, csofs, entry, cflags);
                togglegrid[pos] |= (byte)(1 << lyr2);
            }
        }
    }

    toggle_moving_block(0, states);

    for(int i = 0; i < tmpscr[0].ffc_count(); ++i)
    {
        if(tmpscr[0].ffdata[i])
            execute(H(i), cond_global_trigger, states, ctrigSWITCHSTATE);
    }
}

void toggle_gswitch(int state, bool entry)
{
    bool states[256];
    memset(states, 0, sizeof(states));
    states[state] = true;
    toggle_gswitches(states, entry);
}

// ---- shooters ---------------------------------------------------------------------

// fires one weapon; returns the weapon, already added to its list
weapon *fire_shooter_wpn(const Q30Combo *c, int wx, int wy, double radians, bool angular, int dir)
{
    long weapid = a_int(c->attributes[9]);

    if(!weapid)
        return NULL;

    int weapspr = a_int(c->attributes[10]);
    int damage = a_int(c->attributes[18]);
    long steprate = c->attributes[2] / 100;

    if(damage < 0)
        damage = 0;

    bool lw = weapid < wEnemyWeapons;

    if(weapid >= wScript1 && weapid <= wScript10)
        lw = (c->usrflags & 0x10) != 0;

    bool boss = (c->usrflags & 0x80) != 0;
    bool autorot = (c->usrflags & 0x20) != 0;  // (upstream: made facing right, then turned the way it flies)
    weapon *wpn;
    int pitem = lw ? a_int(c->attributes[14]) : -1;

    if(pitem <= 0 || pitem >= q30_items_end())
        pitem = -1;

    // (upstream passes attribute 10 as the weapon's sprite, 0 too: it replaces the default one,
    // and the weapon's direction picks its tile from it)
    q30_shooter_sprite = weapspr < Q30_SPRITES ? weapspr : -1;
    q30_shooter_sprite_used = false;

    if(lw)
    {
        int plvl = pitem > -1 ? itemsbuf[pitem].fam_type : 0;
        wpn = new weapon((fix)wx, (fix)wy, (fix)0, weapid, plvl, damage, autorot ? right : dir, pitem, Link.getUID());
        Lwpns.add(wpn);
    }
    else
    {
        wpn = new weapon((fix)wx, (fix)wy, (fix)0, weapid, 0, damage, autorot ? right : dir, -1, -1);
        Ewpns.add(wpn);
    }

    q30_shooter_sprite = -1;

    if(!q30_shooter_sprite_used && weapspr >= 0 && weapspr < Q30_SPRITES)
        wpn->LOADGFX(weapspr);

    wpn->angular = angular;
    wpn->angle = radians;
    wpn->dir = dir;
    wpn->step = (fix)(steprate / 10000.0);     // (attribute 2: hundredths of a pixel; upstream's zfix c_attributes[2]/100)
    wpn->xofs = 0;
    wpn->yofs = playing_field_offset;

    if(autorot)
        q30_weapon_autorotate(wpn);

    if(weapid == ewFireball || weapid == ewFireball2)
    {
        if(boss)
            wpn->type |= 1;
    }

    // "custom weapon data": the combo's own viewport ranges (upstream's load_weap_data)
    if(c->usrflags & 0x200)
        q30_vp_weapon_ranges(wpn->getUID(), c->misc_weap.viewport_suspend_range, c->misc_weap.viewport_despawn_range);

    return wpn;
}

int dir_of_angle(double rad)
{
    double a = rad * 180 / PI;

    while(a < 0)
        a += 360;

    while(a >= 360)
        a -= 360;

    if(a < 22.5 || a >= 337.5) return right;
    if(a < 67.5) return r_down;
    if(a < 112.5) return down;
    if(a < 157.5) return l_down;
    if(a < 202.5) return left;
    if(a < 247.5) return l_up;
    if(a < 292.5) return up;
    return r_up;
}

// upstream's WrapAngle: -PI (not included) to PI
double wrap_angle(double rad)
{
    while(rad <= -PI)
        rad += PI * 2;

    while(rad > PI)
        rad -= PI * 2;

    return rad;
}

bool trigger_shooter(const Q30Combo *c, int wx, int wy)
{
    if(c->type != Q30C_SHOOTER || !a_int(c->attributes[9]))
        return false;

    if(wx >= 256 || wx < -15 || wy >= 176 || wy < -15)
        return false;

    bool proxstop = (c->usrflags & 0x8) != 0;
    bool invprox = (c->usrflags & 0x100) != 0;
    double proxlim = c->attributes[1] / 10000.0;
    double dx = wx - (double)(int)Link.getX(), dy = wy - (double)(int)Link.getY();
    double dst = sqrt(dx * dx + dy * dy);

    if(proxstop && (invprox ? (dst > proxlim) : (dst <= proxlim)))
        return false;

    bool angular = (c->usrflags & 0x1) != 0;
    double radians = 0;
    int dir = -1;
    long zdeg = c->attributes[0];

    if(angular)
    {
        if(zdeg >= 0 && zdeg <= 3600000)
        {
            radians = (zdeg / 10000.0) * PI / 180.0;
            dir = dir_of_angle(radians);
        }
        else
        {
            double at_player = zc_atan2(-dy, -dx);

            switch(a_int(zdeg))
            {
            case -1:
                angular = false;
                dir = dir_of_angle(at_player) ;

                // 4-dir
                if(dir == r_down || dir == r_up) dir = right;
                else if(dir == l_down || dir == l_up) dir = left;

                break;

            case -2:
                angular = false;
                dir = dir_of_angle(at_player);
                break;

            case -3:
                radians = at_player;
                dir = dir_of_angle(at_player);
                break;

            default:
                dir = right;
            }
        }
    }
    else
    {
        dir = a_int(zdeg);

        if(dir < -1) dir = -1;
        else if(dir > 15) dir = 15;
    }

    // In a scrolling region a weapon that its weapon data would suspend or remove at once (too far
    // from the viewport) isn't fired. The data: the combo's own ("custom weapon data"), or the
    // parent item's for one of Link's weapons.
    if(q30_region_on())
    {
        const long weapid = a_int(c->attributes[9]);
        bool lw = weapid < wEnemyWeapons;

        if(weapid >= wScript1 && weapid <= wScript10)
            lw = (c->usrflags & 0x10) != 0;

        int pitem = lw ? a_int(c->attributes[14]) : -1;

        if(lw && (pitem <= 0 || pitem >= q30_items_end()))
            pitem = -1;

        long suspend = 0, despawn = 0;
        int tx = wx, ty = wy, tw = 16, th = 16, hx = wx, hy = wy, hw = 16, hh = 16;

        if(c->usrflags & 0x200)
        {
            const Q30WeaponData &d = c->misc_weap;
            suspend = d.viewport_suspend_range;
            despawn = d.viewport_despawn_range;
            bool sized = d.override_flags != 0;     // upstream's compute_do_size

            if(sized)
                switch(weapid)
                {
                case wBeam: case wRefBeam: case wSSparkle: case wFSparkle:
                case wHookshot: case wHSHandle: case wHSChain: case wPhantom:
                    sized = false;
                    break;

                case wSword: case wWand: case wHammer: case wCByrna: case wWhistle:
                case wWind: case wArrow: case wFire:
                case wLitBomb: case wBomb: case wLitSBomb: case wSBomb:
                case wBait: case wMagic: case wBrang:
                case wScript1: case wScript2: case wScript3: case wScript4: case wScript5:
                case wScript6: case wScript7: case wScript8: case wScript9: case wScript10:
                case Q30W_ICE: case Q30W_THROWN: case 53: case 54: case 55:    // upstream's wIce, wThrown, wRefArrow, wRefFire, wRefFire2
                    break;

                default:
                    sized = !lw;
                }

            if(sized)
            {
                if(d.override_flags & 0x80) tx += d.xofs;
                if(d.override_flags & 0x100) ty += d.yofs + 56;
                if(d.override_flags & 0x1) tw = d.tilew * 16;
                if(d.override_flags & 0x2) th = d.tileh * 16;
                if(d.override_flags & 0x20) hx += d.hxofs;
                if(d.override_flags & 0x40) hy += d.hyofs;
                if(d.override_flags & 0x4) hw = d.hxsz;
                if(d.override_flags & 0x8) hh = d.hysz;
            }
        }
        else
        {
            // upstream's get_weapon_data_for_id: magic takes the book's weapon data (else the
            // parent item's, else the wand Link uses), sparkles only with "sparkles inherit
            // properties" (qr 355), the rest the parent item's
            int wd_item = pitem;

            if(weapid == wMagic)
            {
                wd_item = current_item_id(itype_book);

                if(wd_item < 0 || wd_item >= q30_items_end())
                    wd_item = pitem;

                if(wd_item < 0 || wd_item >= q30_items_end())
                    wd_item = directWpn > -1 ? directWpn : current_item_id(itype_wand);
            }
            else if((weapid == wSSparkle || weapid == wFSparkle) && !rule(355))
                wd_item = -1;

            if(wd_item > -1 && wd_item < q30_items_end())
                q30_vp_item_weapon_get(wd_item, &suspend, &despawn);
        }

        if(q30_vp_shot_held(suspend, despawn, tx, ty, tw, th, hx, hy, hw, hh))
            return false;
    }

    int shotsfx = a_int(c->attributes[8]);
    int shotcount = zc_max(1, a_int(c->attributes[11]));

    if((c->usrflags & 0x40) && shotcount > 1)
    {
        if(!angular)
        {
            angular = true;

            switch(dir)
            {
            case up: radians = -PI / 2; break;
            case down: radians = PI / 2; break;
            case left: radians = PI; break;
            case right: radians = 0; break;
            case l_up: radians = -3 * PI / 4; break;
            case r_up: radians = -PI / 4; break;
            case l_down: radians = 3 * PI / 4; break;
            case r_down: radians = PI / 4; break;
            }
        }

        const double spread = wrap_angle((c->attributes[3] / 10000.0) * PI / 180.0);
        // (each shot spread times its place from the middle one, rounded on its own: the same angle on
        // every compiler and CPU, as upstream 7a4bb74c3. An even count's middle is between two shots.)
        const double middle = (shotcount & 1) ? shotcount / 2 : shotcount / 2.0 - 0.5;

        for(int q = 0; q < shotcount; ++q)
        {
            volatile double offset = (q - middle) * spread;
            fire_shooter_wpn(c, wx, wy, wrap_angle(radians + offset), angular, dir);
        }
    }
    else
        fire_shooter_wpn(c, wx, wy, radians, angular, dir);

    if(shotsfx)
        sfx(shotsfx);

    return true;
}

void handle_shooter(const Q30Combo *c, PosInfo &timer, int wx, int wy)
{
    int lowrate = zc_max(0, a_int(c->attributes[16]));
    int highrate = zc_max(0, a_int(c->attributes[17]));
    bool splitrate = (c->usrflags & 0x2) != 0;
    bool instashot = (c->usrflags & 0x4) != 0;

    if(splitrate)
    {
        if(lowrate > highrate)
            return;

        if(lowrate == highrate)
            splitrate = false;
    }

    if(!splitrate && !lowrate)
        return;

    if(timer.type_clk > 1)
    {
        if(--timer.type_clk == 1 && !instashot)
            trigger_shooter(c, wx, wy);
    }
    else
    {
        int rate = splitrate ? zc_rand_range(highrate, lowrate) : lowrate;     // upstream's zc_rand(high, low)
        timer.type_clk = (word)zc_max(1, rate);

        if(instashot || timer.type_clk == 1)
            trigger_shooter(c, wx, wy);
    }
}

// Upstream's trigger_stepfx_add_weapon_and_load_gfx: the weapon gets the combo's sprite (attribute 11)
// and, with flag 10, the weapon data's screen edge ranges.
void stepfx_weapon(sprite_list &list, const Q30Combo *c, weapon *wpn)
{
    if(!list.add(wpn))
        return;

    if(a_int(c->attributes[11]) > 0 && a_int(c->attributes[11]) < Q30_SPRITES)
        wpn->LOADGFX((int)a_int(c->attributes[11]));

    if(c->usrflags & 0x200)
        q30_vp_weapon_ranges(wpn->getUID(), c->misc_weap.viewport_suspend_range, c->misc_weap.viewport_despawn_range);
}

void trigger_stepfx(const H &h, const Q30Combo *c, bool stepped)
{
    int tx, ty;
    h_xy(h, tx, ty);
    q30_sfx_no_repeat((int)a_int(c->attributes[8]), tx);

    if(!(c->usrflags & 0x1))
        return;

    int wpn = a_int(c->attributes[9]);
    int wpdir = a_int(c->attributes[10]);

    if(wpdir > r_down || wpdir < 0)
        wpdir = zc_game_rand() & 3;

    int damg = a_int(c->attributes[0]);

    if(damg < 1)
        damg = 4;

    int parent = a_int(c->attributes[12]);

    if(parent <= 0 || parent >= q30_items_end())
        parent = -1;

    int wlvl = parent > -1 ? itemsbuf[parent].fam_type : 0;

    switch(wpn)
    {
    case ewFireball: case ewArrow: case ewBrang: case ewSword: case ewRock: case ewMagic:
    case ewBomb: case ewSBomb: case ewLitBomb: case ewLitSBomb: case ewFireTrail: case ewFlame:
    case ewWind: case ewFlame2: case ewFlame2Trail: case ewIce: case ewFireball2:
        stepfx_weapon(Ewpns, c, new weapon((fix)tx, (fix)ty, (fix)0, wpn, 0, damg, wpdir, -1, -1));
        break;

    case wBeam: case wBrang: case wBomb: case wSBomb: case wLitBomb: case wLitSBomb: case wArrow:
    case wWhistle: case wBait: case wMagic: case wWind: case wRefMagic: case wRefFireball: case wRefRock:
    case wRefBeam: case wFire:
        stepfx_weapon(Lwpns, c, new weapon((fix)tx, (fix)ty, (fix)0, wpn, wlvl, damg, wpdir, parent, Link.getUID()));
        break;

    case wSSparkle: case wFSparkle:
    case wScript1: case wScript2: case wScript3: case wScript4: case wScript5:
    case wScript6: case wScript7: case wScript8: case wScript9: case wScript10:
        if(wpn != wSSparkle && wpn != wFSparkle && !(c->usrflags & 0x2))
            stepfx_weapon(Ewpns, c, new weapon((fix)tx, (fix)ty, (fix)0, wpn, 0, damg, wpdir, -1, -1));
        else if(!(c->usrflags & 0x8))
            stepfx_weapon(Lwpns, c, new weapon((fix)tx, (fix)ty, (fix)0, wpn, wlvl, damg, wpdir, parent, Link.getUID()));
        else if(stepped)        // flag 4: it hurts Link itself, with no weapon
            Link.q30_step_damage(damg);

        break;

    default:
        stepfx_weapon(Ewpns, c, new weapon((fix)tx, (fix)ty, (fix)0, ewLitBomb, 0, damg, up, -1, -1));
        break;
    }

    if(!(c->usrflags & 0x4))
        change_combo(h, h_data(h) + 1);
}

// ---- cuttables, steps, chests, lock blocks, armos -----------------------------------

bool is_cuttable(int t)
{
    switch(t)
    {
    case cSLASH: case cSLASHITEM: case cBUSH: case cFLOWERS: case cTALLGRASS: case cTALLGRASSNEXT:
    case cSLASHNEXT: case cSLASHNEXTITEM: case cBUSHNEXT: case cSLASHTOUCHY: case cSLASHITEMTOUCHY:
    case cBUSHTOUCHY: case cFLOWERSTOUCHY: case cTALLGRASSTOUCHY: case cSLASHNEXTTOUCHY:
    case cSLASHNEXTITEMTOUCHY: case cBUSHNEXTTOUCHY:
        return true;
    }

    return false;
}

void trigger_cuttable(const H &h, const Q30Combo *c, int cid)
{
    int type = c->type;

    mapscr *scr = h_scr(h);

    if(!is_cuttable(type) || !scr)
        return;

    // (an FFC has no placed flag to set)
    byte noflag = 0;
    byte *sflag = h.is_ffc() ? &noflag : &scr->sflag[h.pos];
    int flag = h_sflag(h);
    int flag2 = c->flag;
    int x, y;
    h_xy(h, x, y);
    bool skip_secrets = q30_slash_next_skip(type) != 0;     // (not with qr_OLD_SLASHNEXT_SECRETS)
    bool done = false;

    if(!skip_secrets)
    {
        done = true;

        if(flag >= mfSECRETS01 && flag <= mfSECRETS16)
        {
            h_set_data(h, scr->secretcombo[flag - mfSECRETS01 + 4]);
            h_set_cset(h, scr->secretcset[flag - mfSECRETS01 + 4]);
            *sflag = scr->secretflag[flag - mfSECRETS01 + 4];
        }
        else if(flag == mfARMOS_SECRET || flag2 == mfARMOS_SECRET)
        {
            h_set_data(h, scr->secretcombo[sSTAIRS]);
            h_set_cset(h, scr->secretcset[sSTAIRS]);
            *sflag = scr->secretflag[sSTAIRS];
            sfx(scr->secretsfx);
        }
        else if((flag >= mfSWORD && flag <= mfXSWORD) || flag == mfSTRIKE || (flag2 >= mfSWORD && flag2 <= mfXSWORD) || flag2 == mfSTRIKE)
        {
            for(int i = 0; i <= 3; ++i)
                findentrance(x, y, mfSWORD + i, true);

            findentrance(x, y, mfSTRIKE, true);
        }
        else if(flag2 >= mfSECRETS01 && flag2 <= mfSECRETS16)
        {
            h_set_data(h, scr->secretcombo[flag2 - mfSECRETS01 + 4]);
            h_set_cset(h, scr->secretcset[flag2 - mfSECRETS01 + 4]);
            *sflag = scr->secretflag[flag2 - mfSECRETS01 + 4];
        }
        else
            done = false;
    }

    if(!done)
    {
        if(isCuttableNextType(type))
            change_combo(h, h_data(h) + 1);
        else
        {
            h_set_data(h, scr->undercombo);
            h_set_cset(h, scr->undercset);
            *sflag = 0;
        }
    }

    if((flag == mfARMOS_ITEM || flag2 == mfARMOS_ITEM) && (!getmapflag(mBELOW) || q30_below_returns()))
    {
        items.add(new item((fix)x, (fix)y, (fix)0, tmpscr[0].catchall, (ipONETIME2 + ipBIGRANGE + ipHOLDUP) | q30_item_secret_flag()
                          , 0));
        sfx(tmpscr[0].secretsfx);
    }
    else if(isCuttableItemType(type))
    {
        int it = -1;

        if(c->usrflags & 0x2)
        {
            long id = a_int(c->attributes[9]);

            if(c->usrflags & 0x400)
                it = (int)id;
            else
                it = select_dropitem((int)id, x, y);
        }
        else
            it = select_dropitem(12, x, y);

        if(it != -1)
            items.add(new item((fix)x, (fix)y, (fix)0, it, ipBIGRANGE + ipTIMER, 0));
    }

    cut_fx(cid, type, x, y, x);     // its sound, and its own clippings or sprite
}

bool is_step_type(int t)
{
    return t == cSTEP || t == cSTEPSAME || t == cSTEPALL || t == cSTEPCOPY;
}

bool trigger_step(const H &h, const Q30Combo *c)
{
    if(!is_step_type(c->type) || c->type == cSTEPCOPY)
        return false;

    int req_item = a_int(c->attributes[9]);

    if(req_item > 0 && req_item < q30_items_end() && !game->get_item(req_item))
        return false;

    if((c->usrflags & 0x1) && !q30_heavy_boots())
        return false;

    if(a_int(c->attributes[8]))
    {
        int x, y;
        h_xy(h, x, y);
        sfx(a_int(c->attributes[8]), pan(x));
    }

    switch(c->type)
    {
    case cSTEP:
        change_combo(h, h_data(h) + 1);
        break;

    case cSTEPSAME:
    {
        int id = h_data(h);

        for(int p = 0; p < 176; ++p)
        {
            H nh(0, p);

            if(h_data(nh) == id)
                change_combo(nh, id + 1);
        }

        if(h.is_ffc() || h.layer > 0)
            change_combo(h, h_data(h) + 1);

        break;
    }

    case cSTEPALL:
        for(int p = 0; p < 176; ++p)
        {
            H nh(0, p);

            if(is_step_type(q30_combo_type(h_data(nh))))
                change_combo(nh, h_data(nh) + 1);
        }

        if(h.is_ffc() || h.layer > 0)
            change_combo(h, h_data(h) + 1);

        break;
    }

    return true;
}

bool can_locked_use(const Q30Combo *c)
{
    int requireditem = (c->usrflags & 0x1) ? a_int(c->attributes[8]) : 0;
    bool itemonly = (c->usrflags & 0x2) != 0;
    int thecounter = a_int(c->attributes[9]);
    int ctr_amount = a_int(c->attributes[0]);

    if(requireditem && has_item_for(requireditem))
        return true;

    if((c->usrflags & 0x1) && itemonly)
        return false;

    if(c->usrflags & 0x8)
    {
        if(game->get_counter(thecounter) >= ctr_amount)
            return true;

        return false;
    }

    // (upstream's canUseKey: a magic key for this level, or enough keys)
    int mk = current_item_id(itype_magickey);
    bool magic = mk >= 0 && ((itemsbuf[mk].flags & ITEM_FLAG1) ? itemsbuf[mk].power >= dlevel
                                                                : itemsbuf[mk].power == dlevel);
    bool keys = magic || game->lvlkeys[cur_dlevel()] + game->get_keys() >= zc_max(1, ctr_amount);

    if(ctr_amount)
        return keys;

    return !requireditem && !itemonly && keys;
}

bool try_locked(const Q30Combo *c)
{
    int requireditem = (c->usrflags & 0x1) ? a_int(c->attributes[8]) : 0;
    bool itemonly = (c->usrflags & 0x2) != 0;
    int thecounter = a_int(c->attributes[9]);
    int ctr_amount = a_int(c->attributes[0]);

    if(requireditem && has_item_for(requireditem))
    {
        if(c->usrflags & 0x10)
            takeitem(requireditem);

        return true;
    }

    if((c->usrflags & 0x1) && itemonly)
        return false;

    if(c->usrflags & 0x8)
    {
        bool nodrain = (c->usrflags & 0x80) != 0;
        bool thief = !nodrain && (c->usrflags & 0x20);

        if(game->get_counter(thecounter) >= ctr_amount)
        {
            if(!nodrain)
                game->change_counter(-ctr_amount, thecounter);

            return true;
        }

        if(thief)
        {
            game->change_counter(-game->get_counter(thecounter), thecounter);
            return false;
        }
    }
    else if(ctr_amount)
    {
        if(!can_locked_use(c))      // (upstream's usekey(num): a magic key opens it, level keys go first)
            return false;

        for(int q = 0; q < ctr_amount; ++q)
            if(!usekey())
                return false;

        return true;
    }
    else if(!requireditem && !itemonly)
    {
        return usekey();
    }

    return false;
}

void remove_xstate_positions(int xstate);

bool trigger_chest(const H &h, const Q30Combo *c)
{
    dword flag = (dword)(1 << a_int(c->attributes[13]));

    switch(c->type)
    {
    case cLOCKEDCHEST:
        if(!try_locked(c))
        {
            play_string(a_int(c->attributes[3]));
            return false;
        }

        if(c->usrflags & 0x8000)
        {
            states_setup();
            (states_mark(), g_xstates[cur_mi()]) |= flag;
            remove_xstate_positions(a_int(c->attributes[13]));
            break;
        }

        setmapflag(mLOCKEDCHEST);
        break;

    case cCHEST:
        if(c->usrflags & 0x8000)
        {
            states_setup();
            (states_mark(), g_xstates[cur_mi()]) |= flag;
            remove_xstate_positions(a_int(c->attributes[13]));
            break;
        }

        setmapflag(mCHEST);
        break;

    case cBOSSCHEST:
        if(!(game->lvlitems[cur_dlevel()] & liBOSSKEY))
        {
            play_string(a_int(c->attributes[3]));
            return false;
        }

        if(c->usrflags & 0x8000)
        {
            states_setup();
            (states_mark(), g_xstates[cur_mi()]) |= flag;
            remove_xstate_positions(a_int(c->attributes[13]));
            break;
        }

        setmapflag(mBOSSCHEST);
        break;
    }

    sfx(a_int(c->attributes[11]));

    bool itemflag = false;

    if(h.is_ffc())
        itemflag = c->flag == mfARMOS_ITEM;
    else
    {
        for(int i = rule(231) ? 2 : 6; i >= 0; --i)     // qr_OLD_CHEST_COLLISION
        {
            H other(i, h.pos);

            if(h_sflag(other) == mfARMOS_ITEM || q30_combo_flag(h_data(other)) == mfARMOS_ITEM)
            {
                itemflag = true;
                break;
            }
        }
    }

    bool itemstate = false;
    int ipflag = 0;

    if(c->usrflags & 0x40)
    {
        int f = (homescr < 128 && get_bit(quest_rules, qr_ITEMPICKUPSETSBELOW)) ? mITEM : mBELOW;
        itemstate = getmapflag(f);
        ipflag = (homescr < 128 && get_bit(quest_rules, qr_ITEMPICKUPSETSBELOW)) ? ipONETIME : ipONETIME2;
    }

    if(itemflag && !itemstate)
    {
        int pflags = ipflag | ipBIGRANGE | ipHOLDUP | q30_item_secret_flag();
        int itid = a_int(c->attributes[18]);

        if(itid <= -10 && itid >= -17)
        {
            int di = (currdmap << 7) + homescr - (DMaps[currdmap].type == dmOVERW ? 0 : DMaps[currdmap].xoff);
            itid = game->screen_d[di][-(itid + 10)] / 10000L;
        }
        else if(itid == -1)
            itid = tmpscr[0].catchall;

        if(itid < 0 || itid >= q30_items_end())
            itid = 0;

        item *itm = new item(Link.getX(), Link.getY(), (fix)0, itid, pflags, 0);
        items.add(itm);
        Link.checkitems(items.Count() - 1);     // the chest hands it straight to him
    }

    return true;
}

bool trigger_lockblock(const H &h, const Q30Combo *c)
{
    dword flag = (dword)(1 << a_int(c->attributes[13]));

    switch(c->type)
    {
    case cLOCKBLOCK:
        if(!try_locked(c))
        {
            play_string(a_int(c->attributes[3]));
            return false;
        }

        if(c->usrflags & 0x8000)
        {
            states_setup();
            (states_mark(), g_xstates[cur_mi()]) |= flag;
            remove_xstate_positions(a_int(c->attributes[13]));
            break;
        }

        setmapflag(mLOCKBLOCK);
        remove_lockblocks(0);
        break;

    case cBOSSLOCKBLOCK:
        if(!(game->lvlitems[cur_dlevel()] & liBOSSKEY))
        {
            play_string(a_int(c->attributes[3]));
            return false;
        }

        if(c->usrflags & 0x8000)
        {
            states_setup();
            (states_mark(), g_xstates[cur_mi()]) |= flag;
            remove_xstate_positions(a_int(c->attributes[13]));
            break;
        }

        setmapflag(mBOSSLOCKBLOCK);
        remove_bosslockblocks(0);
        break;

    default:
        return false;
    }

    if(a_int(c->attributes[11]))
        sfx(a_int(c->attributes[11]));

    return true;
}

// What came out of which armos or graves: an enemy takes away its own (upstream's activated_handles), wherever they
// are. guygrid counts for the screen's own combos, g_armos_clk for layers' (1-6) and FFCs' (0). (3.0's counters never
// run down, as it counts a copy; 2.55's do, and so do these.)
struct ArmosOut
{
    long uid;
    std::vector<H> from;
};
std::vector<ArmosOut> g_armos_out;
std::map<int, int> g_armos_clk[7];

int armos_clk(const H &h)
{
    if(!h.is_ffc() && !h.layer)
        return guygrid[h.pos];

    std::map<int, int> &m = g_armos_clk[h.is_ffc() ? 0 : h.layer];
    std::map<int, int>::iterator it = m.find(h.is_ffc() ? h.ffc : h.pos);
    return it == m.end() ? 0 : it->second;
}

void set_armos_clk(const H &h, int n)
{
    if(!h.is_ffc() && !h.layer)
        guygrid[h.pos] = (byte)n;
    else
        g_armos_clk[h.is_ffc() ? 0 : h.layer][h.is_ffc() ? h.ffc : h.pos] = n;
}

bool armos_at(int layer, int x, int y)
{
    if(x < 0 || y < 0 || x > 255 || y > 175)
        return false;

    const Q30Combo *c = h_combo(H(layer, (y & 0xF0) + (x >> 4)));
    return c && c->type == cARMOS;
}

// Upstream's large enemy (armos flag 3): where the armos around the touched one start. steps: 1 looks up, 2 looks
// left, and each look goes on only if the one before it ended at another combo, not at the edge of the screen
void armos_look(int layer, int tx, int ty, bool up_first, bool left_too, int &xpos, int &ypos, int &chx)
{
    bool go = true;

    if(up_first)
    {
        for(int d = 16; ; d += 16)
        {
            if(ty - d < 0)
            {
                go = false;
                break;
            }

            if(!armos_at(layer, tx, ty - d))
                break;

            ypos -= 16;
        }
    }

    while(go && left_too)
    {
        chx -= 16;

        if(tx + chx < 0 || !armos_at(layer, tx + chx, ty))
            break;

        xpos -= 16;
    }
}

enemy *armos_comes_out(int x, int y, int id, int clk, const std::vector<H> &from, bool armos)
{
    if(id <= 0 || id >= eMAXGUYS || !addenemy(x, y, id, clk))
        return NULL;

    enemy *e = (enemy *)guys.spr(guys.Count() - 1);
    e->did_armos = false;

    if(armos)
        e->flags2 |= cmbflag_armos;

    ArmosOut o;
    o.uid = e->getUID();
    o.from = from;
    g_armos_out.push_back(o);
    return e;
}

// Upstream's trigger_armos_grave: the enemy comes out as when Link touches the combo (tdir: the way he pushes, -1 for
// triggers), but not while one is on its way out, with more than 10 enemies about, or on a layer (unless
// qr_ARMOS_GRAVE_ON_LAYERS)
bool trigger_armos_grave(const H &h, const Q30Combo *c, int cid, int tdir)
{
    if((!h.is_ffc() && h.layer > 0 && !rule(465)) || armos_clk(h))
        return false;

    int mains = 0;

    for(int i = 0; i < guys.Count(); ++i)
        if(((enemy *)guys.spr(i))->mainguy)
            ++mains;

    if(mains > 10)
        return false;

    int tx, ty;
    h_xy(h, tx, ty);
    const bool armos = c->type == cARMOS, next = c->type == cBSGRAVE, big = (c->usrflags & 0x8) != 0, bigguy = (c->usrflags & 0x4) != 0;
    int id2 = q30_armos_enemy(cid), eclk = -14;

    if(id2 < 0)     // the first enemy with the "armos" or "ghini" flag
        for(int i = 0; i < eMAXGUYS; ++i)
            if(guysbuf[i].flags2 & (armos ? cmbflag_armos : cmbflag_ghini))
            {
                id2 = i;

                if(!armos || (guysbuf[i].family == eeWALK && guysbuf[i].misc9 == e9tARMOS))
                    eclk = 0;

                break;
            }

    std::vector<H> from;

    if(big)         // a large combo: one enemy for all of it, in its middle
    {
        large_combo_handles(h, from);
        int l = 0, t = 0, r = 0, b = 0;

        for(size_t n = 0; n < from.size(); ++n)
        {
            int x, y, w, ht;
            h_xy(from[n], x, y);
            h_size(from[n], w, ht);
            l = n ? zc_min(l, x) : x;
            t = n ? zc_min(t, y) : y;
            r = n ? zc_max(r, x + w) : x + w;
            b = n ? zc_max(b, y + ht) : y + ht;
            set_armos_clk(from[n], 61);

            if(next)
                change_combo(from[n], h_data(from[n]) + 1);
        }

        if(enemy *e = armos_comes_out(l, t, id2, eclk, from, armos))
        {
            e->fading = fade_flicker;
            e->x = (fix)(l + (r - l - e->hxsz) / 2 - e->hxofs);
            e->y = (fix)(t + (b - t - e->hysz) / 2 - e->hyofs);
        }

        return true;
    }

    if(armos && bigguy && !h.is_ffc())      // a large enemy: it takes the armos it stands on with it
    {
        set_armos_clk(h, 61);
        int w = 1, ht = 1, xpos = 0, ypos = 0, chx = 0;
        const int family = id2 > 0 && id2 < eMAXGUYS ? guysbuf[id2].family : 0;

        if(family == eeGHOMA)
            w = 3;
        else if(family == eeAQUA || family == eeDIG)
            w = ht = 2;

        if(const Q30GuyData *g = q30_guy_data(id2))      // (3.0 takes the width by the height's flag, and the other way round)
        {
            if(g->sizeflags & 0x2)
                w = g->txsz;

            if(g->sizeflags & 0x1)
                ht = g->tysz;
        }

        if(w > 1 || ht > 1)
        {
            if(tdir == down)
            {
                armos_look(h.layer, tx, ty, false, true, xpos, ypos, chx);

                if(tx + chx < 0)        // (the edge of the screen: then upwards after all)
                    armos_look(h.layer, tx, ty, true, false, xpos, ypos, chx);
            }
            else if(tdir <= right)
                armos_look(h.layer, tx, ty, true, tdir != right, xpos, ypos, chx);
        }

        for(int n = 0; n < ht; ++n)
            for(int m = 0; m < w; ++m)
            {
                const int x = tx + xpos + m * 16, y = ty + ypos + n * 16;

                if(x < 0 || y < 0 || x > 255 || y > 175)
                    continue;

                from.push_back(H(h.layer, y + (x >> 4)));
                set_armos_clk(from.back(), 61);
            }

        if(family == eeGHOMA && armos_at(0, tx + chx + 1, ty))
            xpos += 16;

        if(enemy *e = armos_comes_out(tx + xpos, ty + 1 + ypos, id2, 0, from, true))
            e->fading = fade_flicker;

        return true;
    }

    if(next)
        change_combo(h, h_data(h) + 1);

    set_armos_clk(h, 61);
    from.push_back(h);
    return armos_comes_out(tx, ty + 3, id2, eclk, from, armos) != NULL;
}

// A chest or lock block with the exstate bit set removes the rest of its screen's copies.
void remove_xstate_positions(int xstate)
{
    for(int lyr = 0; lyr <= 6; ++lyr)
    {
        mapscr *scr = lyr ? &tmpscr2[lyr - 1] : &tmpscr[0];

        if(lyr && (!scr->valid || scr->data.empty()))
            continue;

        for(int pos = 0; pos < 176; ++pos)
        {
            H h(lyr, pos);
            const Q30Combo *c = h_combo(h);

            if(!c)
                continue;

            for(size_t q = 0; q < c->triggers.size(); ++q)
            {
                if(force_ex_trigger(h, q, xstate))
                    break;
            }

            if(c->usrflags & 0x8000)
            {
                switch(c->type)
                {
                case cCHEST: case cLOCKEDCHEST: case cBOSSCHEST: case cLOCKBLOCK: case cBOSSLOCKBLOCK:
                    if(a_int(c->attributes[13]) == xstate)
                        change_combo(h, h_data(h) + 1);

                    break;
                }
            }
        }
    }

    for(int i = 0; i < tmpscr[0].ffc_count(); ++i)
    {
        H h(i);
        const Q30Combo *c = h_combo(h);

        if(!c)
            continue;

        for(size_t q = 0; q < c->triggers.size(); ++q)
        {
            if(force_ex_trigger(h, q, xstate))
                break;
        }
    }
}

// ---- crumbling floors -------------------------------------------------------------

void trigger_crumble(const Q30Combo *c, PosInfo &timer, int &cid)
{
    ++cid;
    timer.data = cid;
    const Q30Combo *nc = q30_combo(cid);

    if(nc && nc->type == Q30C_CRUMBLE && (c->usrflags & 0x1) && a_int(nc->attributes[8]) == 2)
        timer.crumbling = true;
}

bool hero_overlaps(int x, int y, int w, int h)
{
    int lx = int(Link.getX()), ly = int(Link.getY());
    return lx + 15 >= x && lx < x + w && ly + 15 >= y && ly < y + h;
}

bool handle_crumble(const Q30Combo *c, PosInfo &timer, int &cid, int x, int y, int w, int h)
{
    bool breaking = false;
    int ty = a_int(c->attributes[8]);

    if(ty == 2 && timer.crumbling)
        breaking = true;

    if(!breaking)
    {
        int sens_offset = a_int(c->attributes[9]);

        if(!sens_offset || (sens_offset * 2 < w && sens_offset * 2 < h))
        {
            if(sens_offset)
            {
                x += sens_offset;
                y += sens_offset;
                w -= sens_offset * 2;
                h -= sens_offset * 2;
            }

            breaking = hero_overlaps(x, y, w, h);
        }
    }

    if(breaking)
    {
        if(c->attributes[16] < 10000)
        {
            trigger_crumble(c, timer, cid);
            return true;
        }

        if(timer.type_clk)
        {
            if(!--timer.type_clk)
            {
                trigger_crumble(c, timer, cid);
                return true;
            }
        }
        else
            timer.type_clk = (word)a_int(c->attributes[16]);
    }
    else if(ty == 0 && timer.crumbling)
    {
        timer.type_clk = 0;
        int diff = a_int(c->attributes[17]);

        if(diff)
        {
            cid += diff;
            timer.data = cid;
        }
    }

    timer.crumbling = breaking;
    return false;
}

// ---- per-frame update -------------------------------------------------------------

int g_trig_groups[256];

void update_timers_for(const H &h, PosInfo &timer, const Q30Combo *c)
{
    int cid = h_data(h);
    bool do_trigger_timer = true;
    size_t max_trig = zc_max(c->triggers.size(), timer.trig.size());

    for(size_t idx = 0; idx < max_trig; ++idx)
    {
        if(do_trigger_timer && idx < c->triggers.size())
        {
            const Q30Trigger &t = c->triggers[idx];

            if(t.trigtimer)
            {
                TrigInfo &ti = timer.t(idx);

                if(++ti.clk >= t.trigtimer)
                {
                    ti.clk = 0;
                    const Q30TrigCause log_cause(show_trigger_log ? q30_text("Timed (%d frames)", (int)t.trigtimer) : std::string());

                    if(do_trigger(h, idx) && t.flags.get(Q30TF_CANCEL_TRIGGER))
                        break;

                    timer.data = h_data(h);

                    if(h_data(h) != cid)
                    {
                        do_trigger_timer = false;
                    }
                }
            }
        }

        if(idx < timer.trig.size() && timer.trig[idx].cooldown)
            --timer.trig[idx].cooldown;
    }
}

void update_position(const H &h, void *)
{
    int cid = h_data(h);
    PosInfo &timer = h_info(h);

    if(timer.data != cid)
    {
        // new combo at this position
        const Q30Combo *oldc = q30_combo(timer.data);
        word sfx_onchange = oldc ? oldc->sfx_disappear : 0;
        word spr_onchange = oldc ? oldc->spr_disappear : 0;
        timer.clear();
        timer.data = cid;
        timer.appeared = false;
        timer.sfx_onchange = sfx_onchange;
        timer.spr_onchange = spr_onchange;
    }

    const Q30Combo *c = q30_combo(cid);

    if(!timer.appeared)
    {
        timer.appeared = true;

        if(c && c->sfx_appear)
            sfx(c->sfx_appear);

        if((c && c->spr_appear) || timer.spr_onchange)
        {
            int ax, ay;
            h_xy(h, ax, ay);

            if(c && c->spr_appear)
                q30_combo_sprite_at(ax, ay, c->spr_appear);

            if(timer.spr_onchange)
                q30_combo_sprite_at(ax, ay, timer.spr_onchange);
        }

        if(timer.sfx_onchange)
            sfx(timer.sfx_onchange);

        timer.sfx_onchange = timer.spr_onchange = 0;
    }

    if(!c)
        return;

    update_timers_for(h, timer, c);

    if(h.is_ffc())
    {
        if(c->type == Q30C_SHOOTER)
        {
            int wx, wy;
            h_xy(h, wx, wy);
            wx += ((tmpscr[0].ffwidth[h.ffc] >> 6) * 8);
            wy += ((tmpscr[0].ffheight[h.ffc] >> 6) * 8);
            handle_shooter(c, timer, wx, wy);
        }

        return;
    }

    switch(c->type)
    {
    case Q30C_SHOOTER:
    {
        int x, y;
        h_xy(h, x, y);
        handle_shooter(c, timer, x, y);
        break;
    }

    case Q30C_CRUMBLE:
    {
        int x, y;
        h_xy(h, x, y);
        int newcid = cid;

        if(handle_crumble(c, timer, newcid, x, y, 16, 16) || newcid != cid)
            h_set_data(h, newcid);

        break;
    }
    }
}

bool g_loaded_pending = false;

} // namespace

// upstream's removearmos: the armos an enemy came out of go (false: it isn't known which, so the one it is on does)
bool q30_remove_armos(long uid)
{
    for(size_t n = 0; n < g_armos_out.size(); ++n)
    {
        if(g_armos_out[n].uid != uid)
            continue;

        const std::vector<H> from = g_armos_out[n].from;

        for(size_t q = 0; q < from.size(); ++q)
        {
            const H &h = from[q];
            const Q30Combo *c = h_combo(h);
            mapscr *m = h_scr(h);

            if(!c || !m || c->type != cARMOS)
                continue;

            const int f = h_sflag(h), f2 = q30_combo_flag(h_data(h));
            int x, y;
            h_xy(h, x, y);

            if(f == mfARMOS_SECRET || f2 == mfARMOS_SECRET)
            {
                h_set_data(h, m->secretcombo[sSTAIRS]);
                h_set_cset(h, m->secretcset[sSTAIRS]);

                if(!h.is_ffc())
                    m->sflag[h.pos] = m->secretflag[sSTAIRS];

                sfx(m->secretsfx);
            }
            else
            {
                h_set_data(h, m->undercombo);
                h_set_cset(h, m->undercset);

                if(!h.is_ffc())
                    m->sflag[h.pos] = 0;
            }

            if((f == mfARMOS_ITEM || f2 == mfARMOS_ITEM) && (!getmapflag() || q30_below_returns()))
            {
                additem(x, y, m->catchall, (ipONETIME2 + ipBIGRANGE) | ((m->flags3 & fHOLDITEM) ? ipHOLDUP : 0) | q30_item_secret_flag());
                sfx(m->secretsfx);
            }

            if(!h.is_ffc() && !h.layer)
                putcombo(scrollbuf, x, y, h_data(h), h_cset(h));
        }

        return true;
    }

    return false;
}

// a ghini is out: the grave can be touched again
bool q30_free_grave(long uid)
{
    for(size_t n = 0; n < g_armos_out.size(); ++n)
        if(g_armos_out[n].uid == uid)
        {
            for(size_t q = 0; q < g_armos_out[n].from.size(); ++q)
                set_armos_clk(g_armos_out[n].from[q], 0);

            return true;
        }

    return false;
}

void q30_armos_tick()
{
    for(int l = 0; l < 7; ++l)
        for(std::map<int, int>::iterator it = g_armos_clk[l].begin(); it != g_armos_clk[l].end(); ++it)
            if(it->second > 0)
                --it->second;
}

void q30_armos_reset()
{
    g_armos_out.clear();

    for(int l = 0; l < 7; ++l)
        g_armos_clk[l].clear();
}

// Upstream's checktouchblk: Link pushes against the n places (x[i], y[i]). The highest layer comes first, one combo a
// layer, and a bridge covers what is under it. (3.0 asks for the effect square under Link by mistake; this is 2.55's:
// the one he touches.)
void q30_touch_armos(const int *x, const int *y, int n, int tdir)
{
    const int top = rule(465) ? 6 : 0;
    bool covered[2] = { false, false };

    for(int layer = zc_max(2, top); layer >= 0; --layer)
        for(int i = 0; i < n; ++i)
        {
            if(covered[i] || x[i] < 0 || y[i] < 0 || x[i] > 255 || y[i] > 175)
                continue;

            if(layer && q30_has_bridge_at(x[i], y[i], layer))
            {
                covered[i] = true;
                continue;
            }

            if(layer > top)
                continue;

            const H h(layer, (y[i] & 0xF0) + (x[i] >> 4));
            const Q30Combo *c = h_scr(h) ? h_combo(h) : NULL;

            if(!c || c->only_gentrig || !((c->walk >> 4) & (((x[i] & 8) ? 4 : 1) << ((y[i] & 8) ? 1 : 0))))
                continue;

            if(c->type != cARMOS && ((c->type != cGRAVE && c->type != cBSGRAVE) || h_sflag(h) || q30_combo_flag(h_data(h))))
                continue;

            trigger_armos_grave(h, c, h_data(h), tdir);
            break;
        }
}

// A string's TriggerComboCopycat (q30_msg.cpp): upstream's trig_copycat.
void q30_trig_copycat(byte copyid)
{
    trig_copycat(copyid);
}

// ffc->Trigger(idx) (upstream FFCTRIGGER: do_trigger_combo on the ffc's handle)
bool q30_trigger_ffc(int ffc, int idx)
{
    if(ffc < 0 || ffc >= tmpscr->ffc_count() || idx < 0)
        return false;

    const Q30TrigCause log_cause("a script");
    return do_trigger(H(ffc), (size_t)idx);
}

bool q30_trigger_combo_at(int layer, int pos, int idx)
{
    if(layer < 0 || layer > 6 || pos < 0 || pos >= 176 || idx < 0)
        return false;

    const Q30TrigCause log_cause("a script");
    return do_trigger(H(layer, pos), (size_t)idx);
}

// ---- bridges ----------------------------------------------------------------------

enum { qr30_NEW_DARKROOM = 237, qr30_BRIDGES_ABOVE_2 = 594, qr30_OLD_BRIDGE_COMBOS = 313,
       qr30_WATER_ON_LAYER_1 = 220, qr30_WATER_ON_LAYER_2 = 221 };

static int walk_byte(int cid)
{
    const Q30Combo *c = q30_combo(cid);
    return c ? c->walk : (combobuf[cid].walk | 0xF0);
}

bool q30_has_bridge_at(int x, int y, int layer)
{
    if(!q30_active() || layer < 1 || layer > 6 || x < 0 || y < 0 || x > 255 || y > 175)
        return false;

    if(layer > 2 && !rule(qr30_BRIDGES_ABOVE_2))
        return false;

    H h(layer, ((y >> 4) << 4) + (x >> 4));

    if(!h_scr(h))
        return false;

    int cid = h_data(h);

    if(q30_combo_type(cid) != Q30C_BRIDGE)
        return false;

    int b = ((x & 8) ? 4 : 1) << ((y & 8) ? 1 : 0);
    int w = walk_byte(cid);
    return rule(qr30_OLD_BRIDGE_COMBOS) ? (w & b) != 0 : ((w >> 4) & b) != 0;
}

bool q30_has_bridge_above(int x, int y, int target_layer)
{
    if(!q30_active())
        return false;

    int maxlayer = rule(qr30_BRIDGES_ABOVE_2) ? 6 : 2;

    for(int lyr = maxlayer; lyr > target_layer; --lyr)
        if(q30_has_bridge_at(x, y, lyr))
            return true;

    return false;
}

// Link's view of the screen's combo: nothing where a bridge covers it.
int q30_link_mapcombo(int x, int y)
{
    if(q30_active() && q30_has_bridge_above(x, y, 0))
        return 0;

    return MAPCOMBO(x, y);
}

// ---- standing on combos -------------------------------------------------------------
// 3.0's "Allow walk-on-top" combos with their Z height and Z step height, and the crystal switch
// blocks that may be walked on (upstream HeroClass::standing_on_z, get_standing_z_state() and
// maps.cpp's standing_on_z()). Heights are zfix numbers (1/10000 pixel).

static const double STAND_MAX = 2147483647.0;   // upstream's STANDING_Z_MAX: on top of any height
static double g_stand_z = 0;        // the height of what Link stands on
static bool g_stand_offs = false;   // ... which draws him 8 pixels up
static double g_walk_z = 0;         // the height the walkability test under way is made from (0: the ground)

// A combo that can be stood on: its height, the step up it allows and the 8 pixel draw offset.
static bool stand_combo(const Q30Combo *c, double *z, double *step, bool *offs)
{
    static const bool off = getenv("ZC_Q30_NO_STAND") != NULL;  // test runs: as before this was ported

    if(!c || off)
        return false;

    if(c->type == Q30C_CSWITCHBLOCK && (c->usrflags & 0x100))
    {
        *z = c->attributes[2];
        *step = c->attributes[3];
        *offs = (c->usrflags & 0x200) != 0;
    }
    else if(c->genflags & 0x4)
    {
        *z = c->z_height;
        *step = c->z_step_height;
        *offs = (c->genflags & 0x8) != 0;
    }
    else
        return false;

    if(*step < 0)
        *step = 0;

    return true;
}

// From that height the combo's solid parts are walked over. Diving deep enough (the state is
// below zero then) goes under a combo with a "dive under" level.
static bool stand_over(const Q30Combo *c, double state)
{
    double z, step;
    bool offs;

    if(c && c->dive_under_level && state <= -double(c->dive_under_level) * 10000.0)
        return true;

    if(!stand_combo(c, &z, &step, &offs))
        return false;

    if(state >= STAND_MAX)
        return true;

    if(!z)
        return false;       // no height given: only from on top of it

    return z - step <= state;
}

// upstream's get_standing_z_state(): what Link stands on plus his own Z; below the water while
// he dives
static double stand_state()
{
    if(g_stand_z < 0)
        return g_stand_z;

    double ret = g_stand_z + double(Link.getZ()) * 10000.0 + Link.fakez;
    return ret > STAND_MAX ? STAND_MAX : ret;
}

// upstream's iswaterex for Link: a combo with a "dive under" level that Link is diving deep
// enough under is passed over (its solid water doesn't stop the check)
bool q30_hero_dives_under(int cid)
{
    const Q30Combo *c = q30_active() ? q30_combo(cid) : NULL;
    return c && c->dive_under_level && stand_state() <= -double(c->dive_under_level) * 10000.0;
}

bool _walkflag(int x, int y, int cnt);

// _walkflag for Link (link.cpp)
bool q30_hero_walkflag(int x, int y, int cnt)
{
    if(!q30_active())
        return _walkflag(x, y, cnt);

    const double old = g_walk_z;
    g_walk_z = stand_state();
    const bool ret = _walkflag(x, y, cnt);
    g_walk_z = old;
    return ret;
}

void q30_standing_reset()
{
    g_stand_z = 0;
    g_stand_offs = false;
}

// Once a frame (LinkClass::animate, where upstream's HeroClass::animate does it): what Link's
// middle is on. On the ground the height is that combo's; in the air over one he is kept above it.
void q30_standing_update(double x, double y, bool ground, bool sideview, fix *yofs)
{
    if(!q30_active())
        return;

    if(ground)
    {
        if(g_stand_offs)
        {
            g_stand_offs = false;
            *yofs += 8;
        }

        if(g_stand_z > 0)
            g_stand_z = 0;
    }

    // Diving (upstream's set_dive, each frame of the dive): as deep as the flippers' level, 1
    // with none; back up when the dive ends.
    const bool diving = Link.isDiving();

    if(diving)
    {
        const int flippers = current_item_id(itype_flippers);
        const double deep = -(flippers >= 0 ? double(itemsbuf[flippers].fam_type) : 1.0) * 10000.0;

        if(g_stand_z > deep)
            g_stand_z = deep;
    }
    else if(g_stand_z < 0)
        g_stand_z = 0;

    if(sideview)
        return;

    const int tx = (int)(x + 0.00001) + 8, ty = (int)(y + 0.00001) + 8;

    if(tx < 0 || ty < 0 || tx > 255 || ty > 175)
        return;

    const bool check_bridge = !rule(588);   // qr_OLD_BRIDGE_COMBO_COVER

    if(check_bridge && q30_has_bridge_above(tx, ty, 2))
        return;

    const int pos = ((ty >> 4) << 4) + (tx >> 4);
    int b = 1;

    if(tx & 8) b <<= 2;

    if(ty & 8) b <<= 1;

    b |= b << 4;    // solid, and with its effect on

    for(int q = 2; q >= 0; --q)
    {
        H h(q, pos);

        if(!h_scr(h))
            continue;

        double z, step;
        bool offs;
        const Q30Combo *hc = h_combo(h);

        // a solid combo with a "dive under" level over a diving Link keeps him under, and as
        // deep as it asks
        if((walk_byte(h_data(h)) & b) == b && hc && hc->dive_under_level && diving)
        {
            Link.q30_keep_diving();

            if(g_stand_z >= -double(hc->dive_under_level) * 10000.0)
                g_stand_z = -double(hc->dive_under_level) * 10000.0;

            break;
        }

        if((walk_byte(h_data(h)) & b) == b && stand_combo(hc, &z, &step, &offs))
        {
            if(!z)
                z = STAND_MAX;

            if(ground)
            {
                if(z > g_stand_z)
                    g_stand_z = z;
            }
            else
            {
                const double state = stand_state();

                if(state < z)
                    g_stand_z += z - state;
            }

            if(ground && offs && !g_stand_offs)
            {
                g_stand_offs = true;
                *yofs -= 8;
            }

            static const bool trace = getenv("ZC_Q30_STAND_TRACE") != NULL;

            if(trace)
                al_trace("q30 stand: frame %d layer %d pos %d cid %d z %.0f step %.0f ground %d -> on %.0f offs %d\n", (int)frame, q, pos, h_data(h), z, step, ground ? 1 : 0, g_stand_z,
                         g_stand_offs ? 1 : 0);

            break;
        }

        if(check_bridge && q30_has_bridge_at(tx, ty, q))
            break;
    }
}

// the whistle dried this screen's lake (DRIEDLAKE: the screen Link is on)
static bool lake_dried()
{
    return (tmpscr->flags7 & fWHISTLEWATER) && whistleclk >= 88;
}

// One cell of a screen (s0, with its 6 layers lay, NULL for one it hasn't): the current one, or another
// screen of a 3.0 scrolling region (q30_walk_cell_solid), which tests the same way, or a map's own
// (mapdata->isSolid), where nobody stands on anything (stand false).
static bool cell_solid_on(const mapscr *s0, const mapscr *const *lay, int pos, int b, bool stand)
{
    const mapscr *s1 = lay[0] ? lay[0] : s0;
    const mapscr *s2 = lay[1] ? lay[1] : s0;
    int c0 = s0->data[pos], c1 = s1->data[pos], c2 = s2->data[pos];
    int t0 = q30_combo_type(c0), t1 = q30_combo_type(c1), t2 = q30_combo_type(c2);
    int w0 = walk_byte(c0), w1 = walk_byte(c1), w2 = walk_byte(c2);
    const Q30Combo *x0 = q30_combo(c0), *x1 = q30_combo(c1), *x2 = q30_combo(c2);
    dword u0 = x0 ? x0->usrflags : 0, u1 = x1 ? x1->usrflags : 0, u2 = x2 ? x2->usrflags : 0;
    bool water0 = t0 < cMAX && iswater_type(t0), water1 = t1 < cMAX && iswater_type(t1), water2 = t2 < cMAX && iswater_type(t2);
    bool dried = (water0 || water1 || water2) && lake_dried();
    bool old_bridge = rule(qr30_OLD_BRIDGE_COMBOS);
    int cwalk = w0;

    if(stand && stand_over(x0, g_walk_z))
        cwalk &= (w0 >> 4) ^ 0xF;
    else if((t0 == Q30C_BRIDGE && old_bridge) || (water0 && ((w0 >> 4) & b) && (u0 & 0xC)))
        cwalk = 0;

    for(int l = 1; l <= 2; ++l)
    {
        const mapscr *sl = l == 1 ? s1 : s2;

        if(sl == s0)
            continue;

        int t = l == 1 ? t1 : t2, w = l == 1 ? w1 : w2;
        dword u = l == 1 ? u1 : u2;
        bool water = l == 1 ? water1 : water2;
        bool waterrule = rule(l == 1 ? qr30_WATER_ON_LAYER_1 : qr30_WATER_ON_LAYER_2);

        if(stand && stand_over(l == 1 ? x1 : x2, g_walk_z))
            cwalk &= (w >> 4) ^ 0xF;
        else if(water && ((w >> 4) & b) && waterrule && !(u & 0xC))
            cwalk &= w;
        else if(t == Q30C_BRIDGE)
        {
            if(!old_bridge)
            {
                int efflag = (w & 0xF0) >> 4, newsolid = w & 0xF;
                cwalk = ((newsolid | cwalk) & (~efflag)) | (newsolid & efflag);
            }
            else
                cwalk &= w;
        }
        else if(water && waterrule && (u & 0xC) && ((w >> 4) & b))
            cwalk = 0;
        else
            cwalk |= w;
    }

    if(rule(qr30_BRIDGES_ABOVE_2))
    {
        for(int l = 3; l <= 6; ++l)
        {
            const mapscr *sl = lay[l - 1];

            if(!sl)
                continue;

            if(q30_combo_type(sl->data[pos]) == Q30C_BRIDGE)
            {
                int w = walk_byte(sl->data[pos]);

                if(!old_bridge)
                    w >>= 4;

                if(w & b)
                    return false;
            }
        }
    }

    return (cwalk & b) && !dried;
}

bool q30_walk_cell_solid(const mapscr *base, const mapscr *layers, int pos, int b)
{
    const mapscr *lay[6];

    // (a layer is there when the screen has a map for it, or a script made it: upstream's valid layer)
    for(int l = 0; l < 6; ++l)
    {
        const bool there = l < 2 ? (base->layermap[l] > 0 || (layers[l].valid & mVALID)) : layers[l].valid != 0;
        lay[l] = there && !layers[l].data.empty() ? &layers[l] : NULL;
    }

    return cell_solid_on(base, lay, pos, b, true);
}

static bool cell_solid(int pos, int b)
{
    return q30_walk_cell_solid(&tmpscr[0], tmpscr2, pos, b);
}

// mapdata->isSolid(x, y) for a screen of the quest's maps (upstream's _walkflag(x, y, 1, scr)): with the
// layers it is set up with, bridges and water as on the screen being played
bool q30_map_screen_solid(const mapscr *m, int x, int y)
{
    const int less = get_bit(quest_rules, qr_LTTPWALK) ? 0 : 7;

    if(x < 0 || y < 0 || x >= 256 - less || y >= 176 - less)
        return false;

    const mapscr *lay[6];

    for(int l = 0; l < 6; ++l)
    {
        const size_t index = (size_t)zc_max(0, (int)m->layermap[l] - 1) * MAPSCRS + m->layerscreen[l];
        lay[l] = m->layermap[l] > 0 && index < TheMaps.size() && (TheMaps[index].valid & mVALID) && !TheMaps[index].data.empty() ? &TheMaps[index] : NULL;
    }

    return cell_solid_on(m, lay, (x >> 4) + (y & 0xF0), ((x & 8) ? 4 : 1) << ((y & 8) ? 1 : 0), false);
}

bool q30_combo_standable(int combo)
{
    double z, step;
    bool offs;
    return stand_combo(q30_combo(combo), &z, &step, &offs);
}

// _walkflag's two-cell test, with bridges and solid water.
bool q30_walkflag(int x, int y, int cnt)
{
    if(cnt == 0 && q30_sideview_gravity(&tmpscr[0]) && q30_sideview_platform_at(x, y))
        return true;

int bx = (x >> 4) + (y & 0xF0);
    int b = 1;

    if(x & 8) b <<= 2;

    if(y & 8) b <<= 1;

    if(bx < 0 || bx > 175)
        return false;

    if(cell_solid(bx, b))
        return true;

    if(cnt == 1)
        return false;

    if(!(x & 8))
        return cell_solid(bx, b << 2);

    ++bx;
    return bx <= 175 && cell_solid(bx, (y & 8) ? 2 : 1);
}

// ---- walk speed -------------------------------------------------------------------

double q30_walk_speed_scale(int x, int y, int z, double step)
{
    if(!q30_active() || (z > 0 && !(tmpscr[0].flags2 & fAIRCOMBOS)))
        return step;

    int px = x + 7, py = y + 8;

    if(px < 0 || py < 0 || px > 255 || py > 175)
        return step;

    int pos = ((py >> 4) << 4) + (px >> 4);

    for(int q = 6; q >= 0; --q)
    {
        H h(q, pos);

        if(!h_scr(h))
            continue;

        const Q30Combo *c = h_combo(h);

        if(c && (c->speed_mult != 1 || c->speed_div > 1 || c->speed_add))
        {
            step *= c->speed_mult;

            if(c->speed_div)
                step /= c->speed_div;

            step += c->speed_add / 10000.0;
        }

        if(q > 0 && q30_has_bridge_at(px, py, q))
            break;
    }

    if(step < 0)
        return 0;

    return step > 3 ? 3 : step;
}

bool q30_respawn_forced() { return q30_active() && g_respawn_forced; }
bool q30_lift_busy();
int q30_stun_clock() { return g_stun_clk; }
void q30_set_stun_clock(int v) { g_stun_clk = v; }

// upstream counts lstunclock down in HeroClass::animate before he moves, so a stun of 1 set this
// frame is over by his next move; the "stunned" action lasts until it reads 0 there
static bool g_stun_action = false;

bool q30_stun_frame()
{
    const bool stunned = q30_active() && g_stun_clk > 0;

    if(stunned)
        --g_stun_clk;

    g_stun_action = stunned && g_stun_clk > 0;
    return stunned;
}

bool q30_stunned_action() { return q30_active() && g_stun_action; }
bool q30_link_stunned() { return q30_active() && (g_stun_clk > 0 || q30_conveyor_stun > 0 || q30_lift_busy()); }

void q30_tint(int r, int g, int b);
void q30_tint_clear();
void q30_set_gravity(long gravity, long terminal);
void q30_revert_gravity();
static void reset_screen_effects();

// ---- exported state ---------------------------------------------------------------

bool q30_get_exstate(int mi, int bit)
{
    states_setup();
    return (g_xstates[mi] & (1u << bit)) != 0;
}

dword q30_level_switches(int level)
{
    return (level >= 0 && level < MAXLEVELS) ? g_lvlswitches[level] : 0;
}

void q30_set_exstate(int mi, int bit, bool on)
{
    states_setup();

    if(on)
        (states_mark(), g_xstates[mi]) |= (1u << bit);
    else
        (states_mark(), g_xstates[mi]) &= ~(1u << bit);
}

bool q30_get_xdoor(int mi, int dir, int ind)
{
    states_setup();
    return (g_xdoors[mi * 4 + dir] & (1 << ind)) != 0;
}

void q30_set_xdoor(int mi, int dir, int ind, bool on)
{
    states_setup();

    if(on)
        (states_mark(), g_xdoors[mi * 4 + dir]) |= (byte)(1 << ind);
    else
        (states_mark(), g_xdoors[mi * 4 + dir]) &= (byte)~(1 << ind);
}

byte &q30_pos_state(int mi, int key)
{
    std::vector<byte> &v = g_posstates[mi];

    if(v.empty())
        v.resize(7 * 176 + 1 + 32 + 1000, 0);

    return v[key];
}

// ---- the game's calls -------------------------------------------------------------

bool q30_active()
{
    return quest_header_zelda_version >= 0x255;
}

static bool cond_screenload(const Q30Trigger &t, size_t, void *)
{
    return t.flags.get(Q30TF_SCREENLOAD);
}

static bool cond_screenunload(const Q30Trigger &t, size_t, void *)
{
    return t.flags.get(Q30TF_SCREENUNLOAD);
}

static void screen_state_on_load(const H &h, void *)
{
    const Q30Combo *c = h_combo(h);

    if(!c)
        return;

    // exstates, ex doors, combo position states already set: apply the combos' effects now
    for(size_t q = 0; q < c->triggers.size(); ++q)
    {
        if(force_ex_trigger(h, q) || force_ex_door_trigger(h, q) || force_combopos_trigger(h, q))
        {
            c = h_combo(h);

            if(!c)
                break;
        }
    }
}

// A copy of another screen of a scrolling region, as drawn before Link goes on it
// (q30_regions.cpp): the combo and cset changes its exstates, ex doors and combo position states
// have made, as screen_state_on_load applies them when a screen loads (only those changes: no
// copycats or anything else a trigger does). mi: that screen's map index; key: the position
// (layer * 176 + pos, or 1000 + the FFC).
static void display_state_cell(int mi, int key, word &data, byte &cset)
{
    std::map<int, std::vector<byte> >::const_iterator ps = g_posstates.find(mi);
    const Q30Combo *c = q30_combo(data);

    for(size_t q = 0; c && q < c->triggers.size(); ++q)
    {
        const Q30Trigger &t = c->triggers[q];
        bool set = false;

        if(t.exstate > -1 && !t.flags.get(Q30TF_UNSETEXSTATE))
            set = (g_xstates[mi] & (1u << t.exstate)) != 0;

        if(!set && t.exdoor_dir > -1 && t.exdoor_dir <= 3 && t.exdoor_ind <= 7 && !t.flags.get(Q30TF_UNSETEXDOOR))
            set = (g_xdoors[mi * 4 + t.exdoor_dir] & (1 << t.exdoor_ind)) != 0;

        if(!set && t.flags.get(Q30TF_COMBOPOSSTATE_CAUSE) && ps != g_posstates.end() && key < (int)ps->second.size())
            set = (ps->second[key] & (1 << t.combopos_state)) != 0;

        if(!set)
            continue;

        // do_ex_trigger's cset and combo change
        if(t.trigcschange || t.flags.get(Q30TF_CSET_CHANGE_ABSOLUTE))
            cset = (byte)((t.flags.get(Q30TF_CSET_CHANGE_ABSOLUTE) ? t.trigcschange : cset + t.trigcschange) & 15);

        if(t.trigchange || t.flags.get(Q30TF_CMB_CHANGE_ABSOLUTE))
        {
            const int cid = t.flags.get(Q30TF_CMB_CHANGE_ABSOLUTE) ? t.trigchange : data + t.trigchange;
            data = (word)vbound(cid, 0, MAXCOMBOS - 1);
        }

        c = q30_combo(data);
    }
}

void q30_trig_display_states(int mi, mapscr *base, mapscr *layers)
{
    if(!q30_active() || mi < 0)
        return;

    states_setup();

    if((size_t)mi >= g_xstates.size())
        return;

    for(int lyr = 0; lyr < POSLAYERS; ++lyr)
    {
        mapscr *s = lyr ? &layers[lyr - 1] : base;

        if(lyr && (!base->layermap[lyr - 1] || s->data.empty() || s->cset.empty()))
            continue;

        for(int pos = 0; pos < 176 && pos < (int)s->data.size() && pos < (int)s->cset.size(); ++pos)
        {
            word data = s->data[pos];
            byte cset = s->cset[pos];
            display_state_cell(mi, lyr * 176 + pos, data, cset);
            s->data[pos] = data;
            s->cset[pos] = cset;
        }
    }

    for(int i = 0; i < base->ffc_count(); ++i)
    {
        if(!base->ffdata[i] || (base->ffflags[i] & ffCHANGER))
            continue;

        word data = base->ffdata[i];
        byte cset = base->ffcset[i];
        display_state_cell(mi, 1000 + i, data, cset);
        base->ffdata[i] = data;
        base->ffcset[i] = cset;
    }
}

static void screen_trig_visit(const H &h, void *ctx)
{
    TrigCond cond = ctx ? cond_screenload : cond_screenunload;
    int cid = h_data(h);
    int guard = 0;

    do
    {
        execute(h, cond, NULL);

        if(h_data(h) == cid)
            break;

        cid = h_data(h);
    }
    while(++guard < 32);
}

bool q30_trig_defer_screen_load = false;
static bool g_screen_load_pending = false;

void q30_trig_screen_load()
{
    g_screen_load_pending = false;

    if(!q30_active() || tmpscr[0].data.empty())
        return;

    if(g_scripts_pending)
    {
        g_scripts_pending = false;

        for(int i = 0; i < MAXCOMBOS; ++i)
            if(g_combos[i] && g_combos[i]->script)
            {
                q30_set_combo_script(i, g_combos[i]->script, g_combos[i]->initd);
                q30_inst_set(Q30IV_COMBO, i, g_combos[i]->script_inst);
            }
    }

    q30_slopes_update();
    pos_setup();
    states_setup();
    states_sync();
    g_respawn_forced = false;
    reset_screen_effects();

    for(size_t i = 0; i < g_pos.size(); ++i)
        g_pos[i].clear();

    for(int i = 0; i < Q30_MAXFFCS; ++i)
        g_ffcpos[i].clear();

    g_wpn_done.clear();
    g_wpn_cut.clear();
    g_wpn_once.clear();
    g_wpn_burn.clear();
    g_large_active.clear();
    g_pending_warp_type = -1;       // (a stun goes on: only Link's init and his death end it, as upstream)
    g_pending_warp_pit = false;
    g_pending_clear = 0;

    // the level state that was on when the player left: apply all its combos
    toggle_switches(g_lvlswitches[cur_dlevel()], true);

    bool states[256];

    for(int q = 0; q < 256; ++q)
        states[q] = g_gswitch_timers[q] != 0;

    toggle_gswitches(states, true);

    for_all_positions(screen_state_on_load, NULL);

    // Timers start from the combos now on the screen, so loading doesn't count as a change
    for(int lyr = 0; lyr < POSLAYERS; ++lyr)
        for(int pos = 0; pos < 176; ++pos)
            g_pos[lyr * 176 + pos].data = h_data(H(lyr, pos));

    for(int i = 0; i < Q30_MAXFFCS; ++i)
        g_ffcpos[i].data = tmpscr[0].ffdata[i];

    // Upstream fires the screen-load triggers in ffscript_engine(true) (handle_region_load_trigger),
    // after the game has placed the hero; init_game defers them to there (q30_trig_defer_screen_load),
    // so a trigger that sets the hero's direction is not undone by Link.init (Mystical Harps'
    // temple 511/0x4D and blacksmith 402/26 start screens)
    if(q30_trig_defer_screen_load)
    {
        g_screen_load_pending = true;
        return;
    }

    for_all_positions(screen_trig_visit, (void *)1);

}

void q30_trig_screen_load_flush()
{
    if(!g_screen_load_pending)
        return;

    g_screen_load_pending = false;

    if(q30_active())
        for_all_positions(screen_trig_visit, (void *)1);
}

void q30_trig_screen_unload()
{
    if(!q30_active())
        return;

    for_all_positions(screen_trig_visit, NULL);
}

static void count_trig_groups(const Q30Combo *c)
{
    for(size_t q = 0; q < c->triggers.size(); ++q)
    {
        const Q30Trigger &t = c->triggers[q];

        if(t.flags.get(Q30TF_TGROUP_CONTRIB))
            ++g_trig_groups[t.trig_group];
    }
}

static void compute_trig_groups(const H &h, void *)
{
    const Q30Combo *c = h_combo(h);

    if(!c)
        return;

    count_trig_groups(c);
}

static bool cond_group(const Q30Trigger &t, size_t, void *)
{
    bool ok = false;

    if(t.flags.get(Q30TF_TGROUP_LESS))
        ok = g_trig_groups[t.trig_group] < t.trig_group_val;

    if(!ok && t.flags.get(Q30TF_TGROUP_GREATER))
        ok = g_trig_groups[t.trig_group] > t.trig_group_val;

    return ok;
}

static void trig_group_visit(const H &h, void *)
{
    if(h.is_ffc() && (tmpscr[0].ffflags[h.ffc] & ffCHANGER))
        return;

    int cid = h_data(h);
    int guard = 0;
    bool recheck;
    std::vector<int> visited;
    visited.push_back(cid);

    do
    {
        recheck = false;
        const Q30Combo *c = q30_combo(cid);

        if(!c)
            break;

        bool cancelled = false;

        for(size_t idx = 0; idx < c->triggers.size(); ++idx)
        {
            const Q30Trigger &t = c->triggers[idx];

            if(show_trigger_log && (t.flags.get(Q30TF_TGROUP_LESS) || t.flags.get(Q30TF_TGROUP_GREATER)))
            {
                std::string waits;

                if(t.flags.get(Q30TF_TGROUP_LESS))
                    waits = q30_text("< %d", (int)t.trig_group_val);

                if(t.flags.get(Q30TF_TGROUP_GREATER))
                    waits += (waits.empty() ? "" : " or ") + q30_text("> %d", (int)t.trig_group_val);

                q30_triglog_group(t.trig_group, g_trig_groups[t.trig_group], waits);
            }

            if(!cond_group(t, idx, NULL))
                continue;

            const Q30TrigCause log_cause(show_trigger_log
                ? q30_text("Trigger Group %d %s %d", (int)t.trig_group, g_trig_groups[t.trig_group] < t.trig_group_val ? "<" : ">", (int)t.trig_group_val)
                : std::string());

            if(do_trigger(h, idx) && t.flags.get(Q30TF_CANCEL_TRIGGER))
                cancelled = true;

            int cid2 = h_data(h);
            h_info(h).data = cid2;

            if(cancelled)
                break;

            if(cid != cid2)
            {
                if(std::find(visited.begin(), visited.end(), cid2) != visited.end())
                    break;

                visited.push_back(cid2);
                cid = cid2;
                recheck = true;
                break;
            }
        }
    }
    while(recheck && ++guard < 64);
}

static void new_darkroom_palette();

extern int Bwpn, Awpn, directItemB, directItemA;     // link.cpp

// init_game, once the saved buttons are resolved: the items kept in the state array (kind 7)
// take B and A back, if Link still has them
void q30_restore_buttons()
{
    if(!q30_active() || !game)
        return;

    states_sync();

    for(int k = 0; k < 4; k += 2)
    {
        if(!g_saved_btn[k])
            continue;

        const int wpn = g_saved_btn[k] - 1, direct = g_saved_btn[k + 1] - 1, id = wpn & 0xFFF;

        if(id < 0 || id >= q30_items_end() || !game->get_item(id) || item_disabled(id))
            continue;

        if(getenv("ZC_EVENTLOG"))
            al_trace("q30 buttons: %s takes back item %d\n", k ? "A" : "B", id);

        (k ? Awpn : Bwpn) = wpn;
        (k ? directItemA : directItemB) = direct;
    }
}

extern int q30_btn[4];          // link.cpp
bool q30_paged_buttons();

// ZC_Q30_BTNSEL (diagnostics only): what the state array holds of the buttons
void q30_states_trace(const char *where)
{
    if(!getenv("ZC_Q30_BTNSEL") || !game)
        return;

    ZScriptArray *a = state_array();
    al_trace("q30 btnsel: %s: state array %s (id %ld, %d values; %d arrays), kept slots %d %d %d %d, items %d %d %d %d, awpn %d bwpn %d\n",
             where, a ? "found" : "missing", a ? (long)(*a)[1] : 0L, a ? (int)a->Size() : 0, (int)game->globalRAM.size(),
             g_saved_slot[0], g_saved_slot[1], g_saved_slot[2], g_saved_slot[3], g_saved_btn[0], g_saved_btn[1], g_saved_btn[2],
             g_saved_btn[3], game->awpn, game->bwpn);
}

// init_game, a loaded or continued game with the newer subscreens: the buttons' slots by page
// kept in the state array (kind 8); false if it has none (a save from before they were kept)
bool q30_saved_button_slots(int w[4])
{
    if(!q30_active() || !game)
        return false;

    states_sync();

    if(getenv("ZC_Q30_BTNSEL"))     // diagnostics only
    {
        ZScriptArray *a = state_array();
        al_trace("q30 btnsel: state array %s (id %ld, %d values), kept slots %d %d %d %d, items %d %d %d %d\n", a ? "found" : "missing",
                 a ? (long)(*a)[1] : 0L, a ? (int)a->Size() : 0, g_saved_slot[0], g_saved_slot[1], g_saved_slot[2], g_saved_slot[3],
                 g_saved_btn[0], g_saved_btn[1], g_saved_btn[2], g_saved_btn[3]);
    }

    for(int i = 0; i < 4; ++i)
        if(!g_saved_slot[i])
            return false;

    for(int i = 0; i < 4; ++i)
        w[i] = (g_saved_slot[i] - 1) & 0xFFFF;

    return true;
}

// ZC_TEST_TRIG_ONCE=<case> (test runs only): the cases of upstream's combo_trigger_weapon_once
// test (tests/scripts/playground/auto), whose script this engine can't run. A still Script 1
// weapon sits for 10 frames on combo 3300 at (5,5), whose triggers each eat a rupee when they
// fire, and the log gets how many were eaten; then a second weapon does the same.
static void test_trig_once()
{
    static const char *env = getenv("ZC_TEST_TRIG_ONCE");
    static int clk = -1;
    static long wpn_uid = 0;

    if(!env)
        return;

    const int test_case = atoi(env), cid = 3300;
    const int start[2] = { 70, 82 };
    ++clk;

    for(int hold = 0; hold < 2; ++hold)
    {
        if(clk == start[hold])
        {
            if(!g_combos[cid])                      // (past the quest's last combo)
                g_combos[cid] = new Q30Combo;

            Q30Combo *c = g_combos[cid];
            Q30Trigger eat;
            eat.flags.set(Q30TF_SCRIPT01);
            eat.flags.set(Q30TF_COUNTEREAT);
            eat.trigctr = 1;            // rupees
            eat.trigctramnt = 1;
            c->type = cNONE;
            c->triggers.assign(test_case >= 5 ? 2 : 1, eat);
            Q30Trigger &first = c->triggers[0];

            switch(test_case)
            {
            case 2: first.flags.set(Q30TF_ONCE_PER_WEAPON); break;
            case 3: first.trigcopycat = 200; first.flags.set(Q30TF_NO_COPYCAT_CAUSE); break;
            case 4: first.trigcopycat = 200; break;
            case 5: first.flags.set(Q30TF_ONCE_PER_WEAPON); break;
            case 6: first.flags.set(Q30TF_SEPARATEWEAPON); break;
            case 7: first.flags.set(Q30TF_SEPARATEWEAPON); first.flags.set(Q30TF_ONCE_PER_WEAPON); break;
            case 8: first.flags.set(Q30TF_ONCE_PER_WEAPON); first.flags.set(Q30TF_CANCEL_TRIGGER); break;
            }

            tmpscr[0].data[5 * 16 + 5] = cid;
            tmpscr[0].data[5 * 16 + 10] = cid;      // a second copy the weapon never touches
            game->set_counter(200, 1);
            game->set_dcounter(0, 1);
            addLwpn(80, 80, 0, wScript1, 0, 0, 0, Link.getUID());

            if(weapon *w = (weapon *)Lwpns.spr(Lwpns.Count() - 1))
            {
                w->step = 0;
                wpn_uid = w->getUID();
            }
        }
        else if(clk == start[hold] + 10)
        {
            for(int i = Lwpns.Count() - 1; i >= 0; --i)
                if(Lwpns.spr(i)->getUID() == wpn_uid)
                    Lwpns.del(i);
        }
        else if(clk == start[hold] + 11)
            al_trace("test: trig_once case %d weapon %d: fired %d\n", test_case, hold + 1,
                     200 - (int)game->get_counter(1) - (int)game->get_dcounter(1));
    }
}

void q30_trig_update()
{
    if(!q30_active() || tmpscr[0].data.empty())
        return;

    test_trig_once();

    // the button items, kept for the save (q30_restore_buttons)
    {
        const int now[4] = { Bwpn + 1, directItemB + 1, Awpn + 1, directItemA + 1 };

        if(memcmp(now, g_saved_btn, sizeof(now)))
        {
            memcpy(g_saved_btn, now, sizeof(now));
            states_mark();
        }
    }

    // and with the newer subscreens their slots by page (q30_saved_button_slots)
    if(q30_paged_buttons())
    {
        const int now[4] = { q30_btn[0] + 1, q30_btn[1] + 1, q30_btn[2] + 1, q30_btn[3] + 1 };

        if(memcmp(now, g_saved_slot, sizeof(now)))
        {
            memcpy(g_saved_slot, now, sizeof(now));
            states_mark();
        }
    }

    q30_slopes_update();    // upstream's update_slopes(): where each slope starts the frame

    if(g_pending_clear)
    {
        int pending = g_pending_clear;
        g_pending_clear = 0;

        if(pending & 1)
            kill_em_all();

        if(pending & 2)
            guys.clear();

        if(pending & 4)
            Lwpns.clear();

        if(pending & 8)
            Ewpns.clear();
    }

    new_darkroom_palette();
    q30_switchhook_update();
    pos_setup();
    for_all_positions(update_position, NULL);

    // gswitch timers
    {
        bool states[256];
        bool any = false;
        memset(states, 0, sizeof(states));

        for(int q = 0; q < 256; ++q)
        {
            if(g_gswitch_timers[q] > 0 && !--g_gswitch_timers[q])
            {
                states[q] = true;
                any = true;
            }
        }

        if(any)
            toggle_gswitches(states, false);
    }

    states_flush();
    memset(g_trig_groups, 0, sizeof(g_trig_groups));
    for_all_positions(compute_trig_groups, NULL);

    // (a push block still counts while it moves, unless qr_BROKEN_PUSHBLOCK_TRIGGER_GROUPS)
    const Q30Combo *moving = q30_version_rule(580) ? NULL : q30_combo(g_block_info.data);

    if(moving)
        count_trig_groups(moving);

    for_all_positions(trig_group_visit, NULL);

    // looping sfx of the combos on screen
    {
        static std::map<word, bool> running;
        std::map<word, bool> present;

        for(int lyr = 0; lyr < POSLAYERS; ++lyr)
        {
            mapscr *scr = lyr ? &tmpscr2[lyr - 1] : &tmpscr[0];

            if(lyr && (!scr->valid || scr->data.empty()))
                continue;

            for(int pos = 0; pos < 176; ++pos)
            {
                const Q30Combo *c = q30_combo(scr->data[pos]);

                if(c && c->sfx_loop)
                    present[c->sfx_loop] = true;
            }
        }

        if(moving && moving->sfx_loop)
            present[moving->sfx_loop] = true;

        for(std::map<word, bool>::iterator it = present.begin(); it != present.end(); ++it)
            if(!running.count(it->first))
            {
                cont_sfx(it->first);
                running[it->first] = true;
            }

        for(std::map<word, bool>::iterator it = running.begin(); it != running.end();)
        {
            if(!present.count(it->first))
            {
                stop_sfx(it->first);
                running.erase(it++);
            }
            else
                ++it;
        }
    }
}

static bool cond_secrets(const Q30Trigger &t, size_t, void *)
{
    return t.flags.get(Q30TF_SECRETSTR);
}

static void secrets_visit(const H &h, void *)
{
    execute(h, cond_secrets, NULL, ctrigSECRETS);
}

void q30_trig_secrets()
{
    if(!q30_active())
        return;

    for_all_positions(secrets_visit, NULL);
}

static bool g_secrets_triggered = false;

void q30_note_secrets(int single)
{
    if(q30_active() && single < 0)
        g_secrets_triggered = true;
}

void q30_clear_secrets_note()
{
    g_secrets_triggered = false;
}

bool q30_secrets_triggered()
{
    return g_secrets_triggered;
}

int q30_level_items(int level)
{
    if(level < 0 || level >= MAXLEVELS)
        return 0;

    return game->lvlitems[level] | (q30_active() ? g_litems_hi[level] << 8 : 0);
}

void q30_set_level_items(int level, int v)
{
    if(level < 0 || level >= MAXLEVELS)
        return;

    game->lvlitems[level] = (byte)v;

    if(q30_active() && g_litems_hi[level] != (byte)(v >> 8))
        (states_mark(), g_litems_hi[level]) = (byte)(v >> 8);
}

void q30_new_game_level_states()
{
    if(!q30_active())
        return;

    states_sync();

    for(int i = 0; i < MAXLEVELS; ++i)
    {
        const int litems = q30_init_level_items(i);
        g_lvlswitches[i] = q30_init_level_state(i);
        g_litems_hi[i] = litems >= 0 ? (byte)(litems >> 8) : 0;

        if(g_lvlswitches[i] || g_litems_hi[i])
            states_mark();
    }
}

dword q30_level_state(int level)
{
    return level >= 0 && level < MAXLEVELS ? g_lvlswitches[level] : 0;
}

void q30_set_level_state(int level, dword value)
{
    if(level < 0 || level >= MAXLEVELS)
        return;

    const dword old = g_lvlswitches[level];
    (states_mark(), g_lvlswitches[level]) = value;

    if(level == cur_dlevel() && !q30_quest_rule(429))        // qr_OLD_SCRIPT_LEVEL_GLOBAL_STATES
        toggle_switches(old ^ value, false);
}

long q30_global_state(int state)
{
    return state >= 0 && state < 256 ? g_gswitch_timers[state] : 0;
}

void q30_set_global_state(int state, long value)
{
    if(state < 0 || state >= 256)
        return;

    const bool was_on = g_gswitch_timers[state] != 0;
    (states_mark(), g_gswitch_timers[state]) = value;

    if(was_on != (value != 0) && !q30_quest_rule(429))
        toggle_gswitch(state, false);
}

int q30_trigger_group_count(int group)
{
    return group >= 0 && group < 256 ? g_trig_groups[group] : 0;
}

static void shutter_visit(const H &h, void *)
{
    execute(h, cond_flag, (void *)(intptr_t)Q30TF_SHUTTER);
}

void q30_trig_shutters()
{
    if(!q30_active())
        return;

    for_all_positions(shutter_visit, NULL);
}

static void enemies_visit(const H &h, void *)
{
    execute(h, cond_flag, (void *)(intptr_t)Q30TF_ENEMIESKILLED);
}

void q30_trig_enemies_killed()
{
    if(!q30_active())
        return;

    for_all_positions(enemies_visit, NULL);
}

void q30_trig_level_state(dword changed)
{
    if(q30_active())
        toggle_switches(changed, false);
}

void q30_trig_global_state(int state)
{
    if(q30_active() && state >= 0 && state < 256)
        toggle_gswitch(state, false);
}

struct LensCtx { bool on; };

static void lens_visit(const H &h, void *ctx)
{
    execute(h, cond_flag, (void *)(intptr_t)(*(bool *)ctx ? Q30TF_LENSON : Q30TF_LENSOFF));
}

void q30_trig_lens(bool on)
{
    if(!q30_active())
        return;

    static int last = -1;

    if(last == (on ? 1 : 0))
        return;

    last = on ? 1 : 0;
    for_all_positions(lens_visit, &on);
}

struct QuakeCtx { int x, y, rad, level; bool super; };

static bool cond_quake(const Q30Trigger &t, size_t, void *ctx)
{
    QuakeCtx *q = (QuakeCtx *)ctx;

    if(!t.flags.get(Q30TF_QUAKESTUN) && !(q->super && t.flags.get(Q30TF_SQUAKESTUN)))
        return false;

    return t.flags.get(Q30TF_INVERTMINMAX) ? (q->level <= t.triggerlevel) : (q->level >= t.triggerlevel);
}

static void quake_visit(const H &h, void *ctx)
{
    QuakeCtx *q = (QuakeCtx *)ctx;
    int cx, cy;
    h_xy(h, cx, cy);
    double dx = q->x - cx, dy = q->y - cy;

    if(sqrt(dx * dx + dy * dy) <= q->rad)
        execute(h, cond_quake, ctx);
}

void q30_trig_quake(int x, int y, int rad, int level, bool super)
{
    if(!q30_active())
        return;

    QuakeCtx q = {x, y, rad, level < 1 ? 1 : level, super};
    for_all_positions(quake_visit, &q);
}

// ---- weapons --------------------------------------------------------------------

struct WeaponMatch
{
    weapon *w;
};

static bool match_weapon(weapon *w, const Q30Trigger &t, std::string *why = NULL)
{
    int wid = w->id;

    if(int(w->z) > 0 && t.flags.get(Q30TF_ONLY_GROUND_WPN))
    {
        if(!why)
            return false;

        *why = "it's only set off by weapons on the ground, and this one is in the air";
    }

    // (upstream's isLWeapon: an enemy's script weapon has no level check, and sets off the enemy flags)
    const bool lw = (wid >= wScript1 && wid <= wScript10) ? w->q30_mirrored || Lwpns.getByUID(w->getUID()) == w : wid < wEnemyWeapons;

    if(lw)  // lweapon level check
    {
        int lv = w->type, tlv = t.triggerlevel;

        if(lv < 1)
            lv = 1;

        if(tlv < 1)
            tlv = 1;

        if(!(t.flags.get(Q30TF_INVERTMINMAX) ? lv <= tlv : lv >= tlv))
        {
            if(!why)
                return false;

            if(why->empty())
                *why = q30_text("the weapon is level %d, and it needs level %d or %s", lv, tlv, t.flags.get(Q30TF_INVERTMINMAX) ? "lower" : "higher");
        }
    }

    // a weapon imitating another matches that one's trigger (upstream MatchComboTrigger)
    if(const int imitated = q30_weapon_imitates(w))
        wid = imitated;

    int f = -1;

    switch(wid)
    {
    case wSword: f = Q30TF_SWORD; break;
    case wBeam: f = Q30TF_SWORDBEAM; break;
    case wBrang: f = Q30TF_BRANG; break;
    case wBomb: f = Q30TF_BOMB; break;
    case wSBomb: f = Q30TF_SBOMB; break;
    case wLitBomb: f = Q30TF_LITBOMB; break;
    case wLitSBomb: f = Q30TF_LITSBOMB; break;
    case wArrow: f = Q30TF_ARROW; break;
    case wFire: f = Q30TF_FIRE; break;
    case wWhistle: f = Q30TF_WHISTLE; break;
    case wBait: f = Q30TF_BAIT; break;
    case wWand: f = Q30TF_WAND; break;
    case wMagic: f = Q30TF_MAGIC; break;
    case wWind: f = Q30TF_WIND; break;
    case wRefMagic: f = Q30TF_REFMAGIC; break;
    case wRefFireball: f = Q30TF_REFFIREBALL; break;
    case wRefRock: f = Q30TF_REFROCK; break;
    case wHammer: f = Q30TF_HAMMER; break;
    case wHookshot: f = Q30TF_HOOKSHOT; break;
    case wFSparkle: case wSSparkle: f = Q30TF_SPARKLE; break;
    case wCByrna: f = Q30TF_BYRNA; break;
    case wRefBeam: f = Q30TF_REFBEAM; break;
    case wStomp: f = Q30TF_STOMP; break;
    case Q30W_THROWN: f = Q30TF_THROWN; break;

    case wScript1: case wScript2: case wScript3: case wScript4: case wScript5:
    case wScript6: case wScript7: case wScript8: case wScript9: case wScript10:
        f = (lw ? Q30TF_SCRIPT01 : Q30TF_EWSCRIPT01) + (wid - wScript1);
        break;

    case Q30W_REFARROW: f = Q30TF_LWREFARROW; break;
    case Q30W_REFFIRE: f = Q30TF_LWREFFIRE; break;
    case Q30W_REFFIRE2: f = Q30TF_LWREFFIRE2; break;

    case ewFireball: case ewFireball2: f = Q30TF_EWFIREBALL; break;
    case ewArrow: f = Q30TF_EWARROW; break;
    case ewBrang: f = Q30TF_EWBRANG; break;
    case ewSword: f = Q30TF_EWSWORD; break;
    case ewRock: f = Q30TF_EWROCK; break;
    case ewMagic: f = Q30TF_EWMAGIC; break;
    case ewBomb: f = Q30TF_EWBBLAST; break;
    case ewSBomb: f = Q30TF_EWSBBLAST; break;
    case ewLitBomb: f = Q30TF_EWLITBOMB; break;
    case ewLitSBomb: f = Q30TF_EWLITSBOMB; break;
    case ewFireTrail: f = Q30TF_EWFIRETRAIL; break;
    case ewFlame: f = Q30TF_EWFLAME; break;
    case ewWind: f = Q30TF_EWWIND; break;
    case ewFlame2: f = Q30TF_EWFLAME2; break;

    default:
        return false;
    }

    return f > -1 && t.flags.get(f);
}

// The triggers the weapon in q30_trig_weapon ran this frame, by (position key, combo, index),
// and whether each fired. Each point of the hitbox finds a combo, so without this a weapon on
// one combo ran its triggers once per hitbox corner each frame (fixed upstream in 2.55.18 /
// 3.0 ad25219, no compat rule). One that ran but didn't fire is kept as false, so its Chance
// isn't rolled again that frame.
typedef std::map<std::pair<int, std::pair<int, int> >, bool> TrigFrameMap;
static TrigFrameMap *g_trig_frame = NULL;

static bool trig_once_this_frame(int key, int cid, size_t idx, const H &h, weapon *w)
{
    if(!g_trig_frame)
        return do_trigger(h, idx, 0, w);

    std::pair<int, std::pair<int, int> > k(key, std::make_pair(cid, (int)idx));
    TrigFrameMap::iterator it = g_trig_frame->find(k);

    if(it != g_trig_frame->end())
        return it->second;

    bool &fired = (*g_trig_frame)[k];
    fired = false;
    fired = do_trigger(h, idx, 0, w);
    return fired;
}

// The trigger log: the triggers here that this kind of weapon sets off, but not this one
static void log_weapon_misses(const H &h, weapon *w)
{
    const Q30Combo *c = h_combo(h);

    for(size_t idx = 0; c && idx < c->triggers.size(); ++idx)
    {
        std::string why;

        if(match_weapon(w, c->triggers[idx], &why) && !why.empty())
            q30_triglog_note(log_at(h, idx), w->id, "didn't fire: " + why);
    }
}

// ... and those that fire sets off, but not this fire
static void log_fire_misses(const H &h, const int *flags, int n, weapon *w, weapon *by)
{
    static const int kinds[4] = { Q30TF_ANYFIRE, Q30TF_STRONGFIRE, Q30TF_MAGICFIRE, Q30TF_DIVINEFIRE };
    static const char *const names[4] = { "Any Fire", "Strong Fire", "Magic Fire", "Divine Fire" };
    const Q30Combo *c = h_combo(h);

    for(size_t idx = 0; c && idx < c->triggers.size(); ++idx)
    {
        const Q30Trigger &t = c->triggers[idx];
        std::string needs, is;
        bool match = false;

        for(int k = 0; k < 4; ++k)
        {
            const bool wanted = t.flags.get(kinds[k]), here = std::find(flags, flags + n, kinds[k]) != flags + n;

            if(wanted)
                needs += (needs.empty() ? "" : " or ") + std::string(names[k]);

            if(here)
                is += (is.empty() ? "" : ", ") + std::string(names[k]);

            match = match || (wanted && here);
        }

        if(needs.empty())
            continue;

        if(!match)
            q30_triglog_note(log_at(h, idx), by ? by->id : -1, "didn't fire: it's set off by " + needs + ", and this fire is " + is);
        else if(w && int(w->z) > 0 && t.flags.get(Q30TF_ONLY_GROUND_WPN))
            q30_triglog_note(log_at(h, idx), by ? by->id : -1, "didn't fire: it's only set off by weapons on the ground, and this one is in the air");
    }
}

static void match_weapon_at(weapon *w, int bx, int by, int layer)
{
    if(q30_weapon_no_triggers(w))
        return;

    // (a 3.0 scrolling region: a point on another screen of it is that screen's, q30_region_point)
    struct At { weapon *w; int layer; } at = { w, layer };

    if(q30_region_point(bx, by, [](int x, int y, void *c) -> int { At *a = (At *)c; match_weapon_at(a->w, x, y, a->layer); return 0; }, &at))
        return;

    if((unsigned)bx > 255 || (unsigned)by > 175)
        return;

    if(!layer && !rule(qr30_OLD_FFC_FUNCTIONALITY))
    {
        for(int i = 0; i < tmpscr[0].ffc_count(); ++i)
        {
            if(!tmpscr[0].ffdata[i] || !ffc_at(i, bx, by))
                continue;

            H h(i);
            int cid = h_data(h);
            const Q30Combo *c = q30_combo(cid);

            if(show_trigger_log)
                log_weapon_misses(h, w);

            for(size_t idx = 0; c && idx < c->triggers.size(); ++idx)
            {
                if(!match_weapon(w, c->triggers[idx]))
                    continue;

                if(trig_once_this_frame(2000 + i, cid, idx, h, w) && c->triggers[idx].flags.get(Q30TF_CANCEL_TRIGGER))
                    break;

                if(h_data(h) != cid)
                    break;
            }
        }
    }

    H h(layer, ((by >> 4) << 4) + (bx >> 4));

    if(!h_scr(h))
        return;

    int cid = h_data(h);
    const Q30Combo *c = q30_combo(cid);

    if(!c)
        return;

    if(show_trigger_log)
        log_weapon_misses(h, w);

    for(size_t idx = 0; idx < c->triggers.size(); ++idx)
    {
        if(!match_weapon(w, c->triggers[idx]))
            continue;

        if(trig_once_this_frame(layer * 176 + h.pos, cid, idx, h, w) && c->triggers[idx].flags.get(Q30TF_CANCEL_TRIGGER))
            break;

        if(h_data(h) != cid)
            break;
    }
}

static bool switch_weapon_check(weapon *w);
static void trig_weapon_frame(weapon *w);

// upstream HeroClass::check_wpn_triggers: an lweapon imitating another weapon (its useweapon)
// triggers that weapon's secret flags where it is, and one imitating a bomb blast opens bomb
// doors (upstream a98662295; the engine's own blasts open them on their detonation timer)
static void imitated_wpn_triggers(weapon *w, int imitated, int bx, int by)
{
    bx = vbound(bx, 0, 255);
    by = vbound(by, 0, 175);

    switch(imitated)
    {
    case wArrow:
        findentrance(bx, by, mfARROW, true);
        findentrance(bx, by, mfSARROW, true);
        findentrance(bx, by, mfGARROW, true);
        break;

    case wBeam: case wRefBeam:
        for(int i = 0; i < 4; ++i)
            findentrance(bx, by, mfSWORDBEAM + i, true);

        break;

    case wHookshot:
        findentrance(bx, by, mfHOOKSHOT, true);
        break;

    case wBrang:
        for(int i = 0; i < 3; ++i)
            findentrance(bx, by, mfBRANG + i, true);

        break;

    case wMagic: case wRefMagic:
        findentrance(bx, by, mfWANDMAGIC, true);
        break;

    case wRefFireball:
        findentrance(bx, by, mfREFFIREBALL, true);
        break;

    case wBomb: case wSBomb:
        findentrance(bx + w->txsz, by + Link.tysz + (q30_sideview_gravity(tmpscr) ? 2 : -3), imitated == wBomb ? mfBOMB : mfSBOMB, true);

        if(w->id != wBomb && w->id != wSBomb)
            bombdoor(bx, by);

        break;

    case wFire:     // (any, strong and magic fire)
        findentrance(bx, by, mfBCANDLE, true);
        findentrance(bx, by, mfRCANDLE, true);
        findentrance(bx, by, mfWANDFIRE, true);
        break;
    }
}

// ---- upstream's Hero.check_slash_block2, check_slash_block_layer2, check_wand_block2 and
// check_pound_block for an lweapon (weapon::animate): one imitating a sword (its useweapon) cuts
// bushes, grass and slash combos and triggers sword flags where it is, on layers 1 and 2 too under
// qr_BUSHESONLAYERS1AND2; one imitating a hammer pounds stakes and triggers hammer flags (layers 1
// and 2 under qr_POUNDLAYERS1AND2); one imitating a wand, or matching a trigger of the combo there,
// triggers wand flags. A weapon does each spot once (g_wpn_cut); an FFC it cut or pounded counts as
// hit only for the rest of its turn (upstream puts recently_hit back afterwards).
static std::vector<int> g_cut_ffcs;     // the FFCs the weapon whose turn it is hit

static byte *wpn_cut_grid(weapon *w, int layer)
{
    std::vector<byte> &g = g_wpn_cut[w->getUID()];

    if(g.size() < 3 * 22)
        g.assign(3 * 22, 0);

    return &g[layer * 22];
}

static bool cut_ffc_hit(int i)
{
    return std::find(g_cut_ffcs.begin(), g_cut_ffcs.end(), i) != g_cut_ffcs.end();
}

static bool cut_only_gentrig(int cid)
{
    const Q30Combo *c = q30_combo(cid);
    return c && c->only_gentrig;
}

static bool cut_old_bridges()
{
    return q30_compat_rule(588);    // qr_OLD_BRIDGE_COMBO_COVER
}

// the item a cut combo drops: its own item or dropset (cflag2, cflag11), else dropset 12, or for an
// FFC the old 15% heart / 20% rupee
static void cut_drop(int cid, int x, int y, bool ffc)
{
    const Q30Combo *c = q30_combo(cid);
    int it = -1;

    if(c && (c->usrflags & 0x2))
    {
        const int id = (int)a_int(c->attributes[9]);
        it = (c->usrflags & 0x400) ? id : select_dropitem(id, x, y);
    }
    else if(!ffc)
        it = select_dropitem(12, x, y);
    else
    {
        const int r = zc_game_rand() % 100;
        it = r < 15 ? iHeart : r < 35 ? iRupy : -1;
    }

    if(it >= 0 && it < q30_items_end() && (!ffc || itemsbuf[it].family != itype_misc))
        items.add(new item((fix)x, (fix)y, (fix)0, it, ipBIGRANGE + ipTIMER, 0));
}

// a cut combo's sound (qr_MORESOUNDS: its own with cflag3, else the bush sound for bushes, flowers
// and grass) and its clippings or sprite (cflag1, cflag10)
static void cut_fx(int cid, int type, int fx, int fy, int bx, int sx, int sy)     // (declared above, with its defaults)
{
    const Q30Combo *c = q30_combo(cid);
    const dword uf = c ? c->usrflags : 0;
    const bool plant = isBushType(type) || isFlowersType(type) || isGrassType(type);

    if(get_bit(quest_rules, qr_MORESOUNDS))
    {
        if(uf & 0x4)
            sfx((int)a_int(c->attributes[10]), pan(bx));
        else if(plant)
            sfx(q30_misc_sfx(0), pan(bx));      // sfxBUSHGRASS
    }

    int deco = (uf & 0x1) ? ((uf & 0x200) ? (int)a_int(c->attributes[8]) : -1) : 0;

    if(deco > 3)
        deco = 0;

    if(!deco)
        deco = isBushType(type) ? 1 : isFlowersType(type) ? 2 : isGrassType(type) ? 3 : (uf & 0x1) ? -1 : -2;

    switch(deco)
    {
    case -1: q30_combo_sprite_at(sx > -1000 ? sx : fx, sx > -1000 ? sy : fy, (int)a_int(c->attributes[8])); break;
    case 1: decorations.add(new dBushLeaves((fix)fx, (fix)fy, dBUSHLEAVES, 0)); break;
    case 2: decorations.add(new dFlowerClippings((fix)fx, (fix)fy, dFLOWERCLIPPINGS, 0)); break;
    case 3: decorations.add(new dGrassClippings((fix)fx, (fix)fy, dGRASSCLIPPINGS, 0)); break;
    }
}

// ---- the hero's sword (upstream's check_slash_block and check_slash_block_layer; link.cpp's
// check_slash_block and q30_slash_layer for 2.55/3.0 quests): the same drops, sounds and
// decorations as above, but a combo's own sprite goes on its spot (sx, sy), and an FFC without its
// own drop drops from dropset 12 unless qr_HARDCODED_FFC_BUSH_DROPS.
bool q30_cut_only_gentrig(int cid) { return cut_only_gentrig(cid); }
bool q30_cut_old_bridges() { return cut_old_bridges(); }

void q30_hero_cut_drop(int cid, int x, int y, bool ffc)
{
    const Q30Combo *c = q30_combo(cid);

    if(ffc && !(c && (c->usrflags & 0x2)) && !q30_quest_rule(403))
    {
        const int it = select_dropitem(12, x, y);

        if(it >= 0 && it < q30_items_end() && itemsbuf[it].family != itype_misc)
            items.add(new item((fix)x, (fix)y, (fix)0, it, ipBIGRANGE + ipTIMER, 0));
        return;
    }

    cut_drop(cid, x, y, ffc);
}

void q30_hero_cut_fx(int cid, int type, int fx, int fy, int bx, int sx, int sy)
{
    cut_fx(cid, type, fx, fy, bx, sx, sy);
}

static void cut_sword_flags(int bx, int by)
{
    const int sworditem = (directWpn > -1 && itemsbuf[directWpn].family == itype_sword) ? itemsbuf[directWpn].fam_type : current_item(itype_sword);

    for(int i2 = 0; i2 <= zc_min(sworditem - 1, 3); i2++)
        findentrance(bx, by, mfSWORD + i2, true);
}

static void cut_secret(mapscr *s, int i, int flag)     // a 16-31 secret flag or Armos->Secret
{
    const int k = flag == mfARMOS_SECRET ? sSTAIRS : s->sflag[i] - 16 + 4;
    s->data[i] = s->secretcombo[k];
    s->cset[i] = s->secretcset[k];
    s->sflag[i] = s->secretflag[k];

    if(flag == mfARMOS_SECRET)
        sfx(s->secretsfx);
}

static void cut_plain(mapscr *s, int i, int type)
{
    if(isCuttableNextType(type))
        s->data[i]++;
    else
    {
        s->data[i] = s->undercombo;
        s->cset[i] = s->undercset;
        s->sflag[i] = 0;
    }
}

static void cut_armos_item(int bx, int by)
{
    items.add(new item((fix)bx, (fix)by, (fix)0, tmpscr->catchall, (ipONETIME2 + ipBIGRANGE + ipHOLDUP) | q30_item_secret_flag(), 0));
    sfx(tmpscr->secretsfx);
}

// upstream check_slash_block2
static void wpn_slash(weapon *w, int bx, int by)
{
    bx = vbound(bx, 0, 255);
    by = vbound(by, 0, 175);
    const int fx = bx, fy = by;
    const int cid = MAPCOMBO(bx, by);
    bx &= 0xF0;
    by &= 0xF0;
    int type = COMBOTYPE(bx, by), type2 = FFCOMBOTYPE(fx, fy);
    const int flag = MAPFLAG(bx, by), flag2 = MAPCOMBOFLAG(bx, by), flag3 = MAPFFCOMBOFLAG(fx, fy);
    const int i = (bx >> 4) + by;
    byte *grid = wpn_cut_grid(w, 0);

    if(cut_only_gentrig(cid))
        type = cNONE;

    if(get_bit(grid, i))
        return;

    bool ignorescreen = false, ignoreffc = false;
    const int ffc = getFFCAt(fx, fy);

    if(ffc < 0 || cut_ffc_hit(ffc))
        ignoreffc = true;
    else if(cut_only_gentrig(tmpscr->ffdata[ffc]))
        type2 = cNONE;

    if(!isCuttableType(type) && (flag < mfSWORD || flag > mfXSWORD) && flag != mfSTRIKE && (flag2 < mfSWORD || flag2 > mfXSWORD) && flag2 != mfSTRIKE)
        ignorescreen = true;

    if(!isCuttableType(type2) && (flag3 < mfSWORD || flag3 > mfXSWORD) && flag3 != mfSTRIKE)
        ignoreffc = true;

    if(!ignorescreen && !cut_old_bridges() && q30_has_bridge_above(fx, fy, 0))
        ignorescreen = true;

    mapscr *s = tmpscr + ((currscr >= 128) ? 1 : 0);
    const int nextskip = q30_slash_next_skip(type);     // 1: no 16-31 secret, 2: no flag at all

    if(!ignorescreen && nextskip == 2)
        cut_plain(s, i, type);
    else if(!ignorescreen)
    {
        if(flag >= 16 && flag <= 31 && nextskip == 0)
            cut_secret(s, i, flag);
        else if(flag == mfARMOS_SECRET)
            cut_secret(s, i, flag);
        else if((flag >= mfSWORD && flag <= mfXSWORD) || flag == mfSTRIKE)
        {
            cut_sword_flags(bx, by);
            findentrance(bx, by, mfSTRIKE, true);
        }
        else if(flag2 >= 16 && flag2 <= 31)
            cut_secret(s, i, flag2);
        else if(flag2 == mfARMOS_SECRET)
            cut_secret(s, i, flag2);
        else if((flag2 >= mfSWORD && flag2 <= mfXSWORD) || flag2 == mfSTRIKE)
        {
            cut_sword_flags(bx, by);
            findentrance(bx, by, mfSTRIKE, true);
        }
        else
            cut_plain(s, i, type);
    }

    if(((flag3 >= mfSWORD && flag3 <= mfXSWORD) || flag3 == mfSTRIKE) && !ignoreffc)
    {
        cut_sword_flags(bx, by);
        findentrance(fx, fy, mfSTRIKE, true);
    }
    else if(!ignoreffc)
    {
        if(isCuttableNextType(type2))
            tmpscr->ffdata[ffc]++;
        else
        {
            tmpscr->ffdata[ffc] = s->undercombo;
            tmpscr->ffcset[ffc] = s->undercset;
        }
    }

    if(!ignorescreen)
    {
        if(!isTouchyType(type) && !q30_quest_rule(275))     // qr_CONT_SWORD_TRIGGERS
            set_bit(grid, i, 1);

        if((flag == mfARMOS_ITEM || flag2 == mfARMOS_ITEM) && (!getmapflag() || q30_below_returns()))
            cut_armos_item(bx, by);
        else if(isCuttableItemType(type))
            cut_drop(cid, bx, by, false);

        putcombo(scrollbuf, (i & 15) << 4, i & 0xF0, s->data[i], s->cset[i]);
        cut_fx(cid, type, fx, fy, bx);
    }

    if(!ignoreffc)
    {
        if(!isTouchyType(type2) && !q30_quest_rule(275))
            g_cut_ffcs.push_back(ffc);

        if(isCuttableItemType(type2))
            cut_drop(cid, fx, fy, true);

        cut_fx(cid, type2, fx, fy, bx);
    }
}

// upstream check_slash_block_layer2
static void wpn_slash_layer(weapon *w, int bx, int by, int layer)
{
    if(!q30_quest_rule(Q30_QR_BUSHESONLAYERS1AND2))
        return;

    bx = vbound(bx, 0, 255);
    by = vbound(by, 0, 175);
    const int fx = bx, fy = by;
    bx &= 0xF0;
    by &= 0xF0;
    mapscr *s = &tmpscr2[layer - 1];
    const int i = (bx >> 4) + by;

    if(!s->valid || s->data.empty())
        return;

    const int cid = s->data[i];
    int type = combobuf[cid].type;
    byte *grid = wpn_cut_grid(w, layer);

    if(cut_only_gentrig(cid))
        type = cNONE;

    if(get_bit(grid, i) || !isCuttableType(type))
        return;

    if(!cut_old_bridges() && q30_has_bridge_above(fx, fy, layer))
        return;

    const int flag = s->sflag[i], flag2 = combobuf[cid].flag;

    if(!isTouchyType(type) && !q30_quest_rule(275))     // qr_CONT_SWORD_TRIGGERS
        set_bit(grid, i, 1);

    cut_plain(s, i, type);

    if((flag == mfARMOS_ITEM || flag2 == mfARMOS_ITEM) && (!getmapflag() || q30_below_returns()))
        cut_armos_item(bx, by);
    else if(isCuttableItemType(type))
        cut_drop(cid, bx, by, false);

    cut_fx(cid, type, fx, fy, bx);
}

// upstream check_wand_block2
static void wpn_wand(weapon *w, bool wand, int bx, int by)
{
    bx = vbound(bx, 0, 255);
    by = vbound(by, 0, 175);
    const int fx = bx, fy = by;
    const int cid = MAPCOMBO(bx, by);
    const int tx = bx & 0xF0, ty = by & 0xF0;
    const int flag = MAPFLAG(tx, ty), flag2 = MAPCOMBOFLAG(tx, ty), ff = MAPFFCOMBOFLAG(fx, fy);
    const int flag3 = ff == mfSTRIKE ? mfSTRIKE : ff == mfWAND ? mfWAND : 0;

    // (upstream checks these after the trigger match and Link's height; neither changes anything)
    if(flag != mfWAND && flag2 != mfWAND && flag3 != mfWAND && flag != mfSTRIKE && flag2 != mfSTRIKE && flag3 != mfSTRIKE)
        return;

    bool matched = false;

    // (upstream FindComboTriggerMatch)
    if(!screenscrolling && !q30_weapon_no_collision(w) && !q30_weapon_no_triggers(w))
        if(const Q30Combo *c = q30_combo(cid))
            for(size_t idx = 0; idx < c->triggers.size() && !matched; ++idx)
                matched = match_weapon(w, c->triggers[idx]);

    if(!wand && !matched)
        return;

    if(Link.q30_hz() > 8)
        return;

    bx = tx;
    by = ty;

    if(!findentrance(bx, by, mfWAND, true) && !findentrance(bx, by, mfSTRIKE, true))
    {
        if(flag3 == mfWAND || flag3 == mfSTRIKE)
        {
            findentrance(fx, fy, mfWAND, true);
            findentrance(fx, fy, mfSTRIKE, true);
        }
    }

    if(matched)
        findentrance(bx, by, mfWAND, true);
}

// upstream check_pound_block_layer
static void wpn_pound_layer(weapon *w, int bx, int by, int layer)
{
    bx = vbound(bx, 0, 255);
    by = vbound(by, 0, 175);
    const int fx = bx, fy = by;

    if(Link.q30_hz() > 8)
        return;

    bx &= 0xF0;
    by &= 0xF0;
    mapscr *s = &tmpscr2[layer - 1];
    const int i = (bx >> 4) + by;

    if(!s->valid || s->data.empty())
        return;

    const int cid = s->data[i], type = combobuf[cid].type;
    const int flag = s->sflag[i], flag2 = combobuf[cid].flag;
    byte *grid = wpn_cut_grid(w, layer);

    if(type != cPOUND && flag != mfHAMMER && flag != mfSTRIKE && flag2 != mfHAMMER && flag2 != mfSTRIKE)
        return;

    if(get_bit(grid, i))
        return;

    if(!cut_old_bridges() && q30_has_bridge_above(fx, fy, layer))
        return;

    bool pound = false;

    if(flag == mfHAMMER || flag == mfSTRIKE || flag2 == mfHAMMER || flag2 == mfSTRIKE)
    {
        findentrance(bx, by, mfHAMMER, true);
        findentrance(bx, by, mfSTRIKE, true);
    }
    else if((flag >= 16 && flag <= 31) || flag == mfARMOS_SECRET)
        cut_secret(s, i, flag);
    else if((flag2 >= 16 && flag2 <= 31) || flag2 == mfARMOS_SECRET)
        cut_secret(s, i, flag2);
    else
        pound = true;

    if(pound)
        s->data[i] += 1;

    set_bit(grid, i, 1);

    if((flag == mfARMOS_ITEM || flag2 == mfARMOS_ITEM) && (!getmapflag() || q30_below_returns()))
        cut_armos_item(bx, by);

    if(type == cPOUND && get_bit(quest_rules, qr_MORESOUNDS))
        sfx(q30_misc_sfx(5), pan(bx));      // sfxHAMMERPOUND
}

// upstream check_pound_block (with a weapon)
static void wpn_pound(weapon *w, int bx, int by)
{
    if(q30_weapon_no_collision(w) || q30_weapon_no_triggers(w))
        return;

    if(q30_quest_rule(Q30_QR_POUNDLAYERS1AND2))
    {
        wpn_pound_layer(w, bx, by, 1);
        wpn_pound_layer(w, bx, by, 2);
    }

    bx = vbound(bx, 0, 255);
    by = vbound(by, 0, 175);
    const int fx = bx, fy = by;

    if(Link.q30_hz() > 8)
        return;

    bx &= 0xF0;
    by &= 0xF0;
    const int type = COMBOTYPE(bx, by), type2 = FFCOMBOTYPE(fx, fy);
    const int flag = MAPFLAG(bx, by), flag2 = MAPCOMBOFLAG(bx, by), flag3 = MAPFFCOMBOFLAG(fx, fy);
    const int i = (bx >> 4) + by;
    byte *grid = wpn_cut_grid(w, 0);
    bool ignorescreen = false, ignoreffc = false, pound = false;

    if(type != cPOUND && flag != mfHAMMER && flag != mfSTRIKE && flag2 != mfHAMMER && flag2 != mfSTRIKE)
        ignorescreen = true;

    if(get_bit(grid, i))
        ignorescreen = true;

    const int ffc = getFFCAt(fx, fy);

    if(ffc < 0 || cut_ffc_hit(ffc))
        ignoreffc = true;

    if(type2 != cPOUND && flag3 != mfSTRIKE && flag3 != mfHAMMER)
        ignoreffc = true;

    if(!ignorescreen && !cut_old_bridges() && q30_has_bridge_above(fx, fy, 0))
        ignorescreen = true;

    if(ignorescreen && ignoreffc)
        return;

    mapscr *s = tmpscr + ((currscr >= 128) ? 1 : 0);

    if(!ignorescreen)
    {
        if(flag == mfHAMMER || flag == mfSTRIKE || flag2 == mfHAMMER || flag2 == mfSTRIKE)
        {
            findentrance(bx, by, mfHAMMER, true);
            findentrance(bx, by, mfSTRIKE, true);
        }
        else if((flag >= 16 && flag <= 31) || flag == mfARMOS_SECRET)
            cut_secret(s, i, flag);
        else if((flag2 >= 16 && flag2 <= 31) || flag2 == mfARMOS_SECRET)
            cut_secret(s, i, flag2);
        else
            pound = true;
    }

    if(!ignoreffc)
    {
        if(flag3 == mfHAMMER || flag3 == mfSTRIKE)
        {
            findentrance(fx, fy, mfHAMMER, true);
            findentrance(fx, fy, mfSTRIKE, true);
        }
        else
            tmpscr->ffdata[ffc]++;
    }

    if(!ignorescreen)
    {
        if(pound)
            s->data[i] += 1;

        set_bit(grid, i, 1);

        if((flag == mfARMOS_ITEM || flag2 == mfARMOS_ITEM) && (!getmapflag() || q30_below_returns()))
            cut_armos_item(bx, by);

        if(type == cPOUND && get_bit(quest_rules, qr_MORESOUNDS))
            sfx(q30_misc_sfx(5), pan(bx));      // sfxHAMMERPOUND

        putcombo(scrollbuf, (i & 15) << 4, i & 0xF0, s->data[i], s->cset[i]);
    }

    if(!ignoreffc)
    {
        g_cut_ffcs.push_back(ffc);

        if(type2 == cPOUND && get_bit(quest_rules, qr_MORESOUNDS))
            sfx(q30_misc_sfx(5), pan(bx));
    }
}

// the cuts and pounds at one point of an lweapon's hitbox
static void wpn_cuts_at(weapon *w, int imitated, int bx, int by)
{
    // (a 3.0 scrolling region: a point on another screen of it cuts that screen's combos)
    struct At { weapon *w; int imitated; } at = { w, imitated };

    if(q30_region_point(bx, by, [](int x, int y, void *c) -> int { At *a = (At *)c; wpn_cuts_at(a->w, a->imitated, x, y); return 0; }, &at))
        return;

    if(imitated == wSword)
    {
        wpn_slash(w, bx, by);
        wpn_slash_layer(w, bx, by, 1);
        wpn_slash_layer(w, bx, by, 2);
    }

    wpn_wand(w, imitated == wWand, bx, by);

    if(imitated == wHammer && w->id != wHammer)
        wpn_pound(w, bx, by);
}

void q30_trig_weapon(weapon *w)
{
    TrigFrameMap frame;
    TrigFrameMap *outer = g_trig_frame;
    g_trig_frame = &frame;
    trig_weapon_frame(w);
    g_trig_frame = outer;
}

// upstream weapon::animate's lweapon part: the cuts and pounds at the corners and every 16 pixels of
// its hitbox, whether or not it is dying
static void q30_weapon_cuts(weapon *w)
{
    if(screenscrolling)
        return;

    const bool lw = (w->id >= wScript1 && w->id <= wScript10) ? Lwpns.getByUID(w->getUID()) == w : w->id < wEnemyWeapons;

    if(!lw)
        return;

    const int imitated = q30_weapon_imitates(w);
    const int wx = int(w->x), wy = int(w->y) - w->q30_fz_px();
    const int hw = zc_max(1, w->hxsz), hh = zc_max(1, w->hysz);
    g_cut_ffcs.clear();

    for(int dx = 0; dx < hw; dx += 16)
    {
        for(int dy = 0; dy < hh; dy += 16)
            wpn_cuts_at(w, imitated, wx + dx + w->hxofs, wy + dy + w->hyofs);

        wpn_cuts_at(w, imitated, wx + dx + w->hxofs, wy + w->hyofs + (hh - 1));
    }

    for(int dy = 0; dy < hh; dy += 16)
        wpn_cuts_at(w, imitated, wx + w->hxofs + (hw - 1), wy + dy + w->hyofs);

    wpn_cuts_at(w, imitated, wx + w->hxofs + (hw - 1), wy + w->hyofs + (hh - 1));
    g_cut_ffcs.clear();
}

static void trig_weapon_frame(weapon *w)
{
    if(q30_active())
    {
        if(switch_weapon_check(w))
            return;

        q30_weapon_cuts(w);
    }

if(!q30_active() || screenscrolling || (w->dead != -1 && w->dead != 0 && w->id != wBomb && w->id != wSBomb && w->id != ewBomb && w->id != ewSBomb))
        return;

    // (upstream CanComboTrigger: a weapon imitating another counts as that one)
    const int imitated = q30_weapon_imitates(w);

    switch(imitated ? imitated : w->id)
    {
    case wSword: case wBeam: case wBrang: case wBomb: case wSBomb: case wLitBomb: case wLitSBomb:
    case wArrow: case wFire: case wWhistle: case wBait: case wWand: case wMagic: case wWind:
    case wRefMagic: case wRefFireball: case wRefRock: case wHammer: case wHookshot:
    case wFSparkle: case wSSparkle: case wCByrna: case wRefBeam: case wStomp:
    case wScript1: case wScript2: case wScript3: case wScript4: case wScript5:
    case wScript6: case wScript7: case wScript8: case wScript9: case wScript10:
    case ewFireball: case ewFireball2: case ewArrow: case ewBrang: case ewSword: case ewRock:
    case ewMagic: case ewBomb: case ewSBomb: case ewLitBomb: case ewLitSBomb: case ewFireTrail:
    case ewFlame: case ewWind: case ewFlame2: case Q30W_THROWN:
    case Q30W_REFARROW: case Q30W_REFFIRE: case Q30W_REFFIRE2:
        break;

    default:
        return;
    }

    int layercount= rule(qr30_CUSTOMCOMBOS_EVERY_LAYER) ? 7 : (rule(qr30_CUSTOMCOMBOSLAYERS1AND2) ? 3 : 1);
    int wx = int(w->x), wy = int(w->y) - w->q30_fz_px();

    // (a burning weapon: lit by a trigger, or its weapon flags)
    const int burn = q30_wpn_trigger_burn(w->getUID()) | q30_weapon_data_burn(w->getUID());

    if(burn)
    {
        if(burn & 1) findentrance(wx, wy, mfBCANDLE, true);
        if(burn & 2) findentrance(wx, wy, mfRCANDLE, true);
        if(burn & 4) findentrance(wx, wy, mfWANDFIRE, true);
        if(burn & 8) findentrance(wx, wy, mfDINSFIRE, true);
        q30_trig_fire(w, wx, wy, burn);
    }
int hw = zc_max(1, w->hxsz), hh = zc_max(1, w->hysz);

    if(w->id == wBomb || w->id == wSBomb || w->id == ewBomb || w->id == ewSBomb)
    {
        // (upstream looks before the bomb's own turn, which gives the blast its hit box at misc - 1)
        const bool old_box = q30_version_rule(411);

        if(w->clk < w->misc - (old_box ? 0 : 1))
            return;

        if(!old_box)
        {
            // every combo the blast's shape or radius covers, lit too by a burning blast (upstream's
            // findcombotriggers); with qr_OLD_BOMB_HITBOXES its hit box goes, as any weapon's below
            std::set<std::pair<int, int> > cells;
            q30_blast_combos(w, cells);

            for(std::set<std::pair<int, int> >::iterator it = cells.begin(); it != cells.end(); ++it)
            {
                const int cx = it->second, cy = it->first;

                for(int ly = 0; ly < layercount; ++ly)
                    match_weapon_at(w, cx, cy, ly);

                if(burn & 1) findentrance(cx, cy, mfBCANDLE, true);
                if(burn & 2) findentrance(cx, cy, mfRCANDLE, true);
                if(burn & 4) findentrance(cx, cy, mfWANDFIRE, true);
                if(burn & 8) findentrance(cx, cy, mfDINSFIRE, true);

                q30_trig_fire(w, cx, cy, burn);
            }

            return;
        }
    }

    // (only lweapons imitate for the secret flags, as upstream's weapon::animate)
    const int imit = (imitated && ((w->id >= wScript1 && w->id <= wScript10) ? Lwpns.getByUID(w->getUID()) == w
                                                                             : w->id < wEnemyWeapons)) ? imitated : 0;

    for(int dx = 0; dx < hw; dx += 16)
    {
        for(int dy = 0; dy < hh; dy += 16)
        {
            for(int ly = 0; ly < layercount; ++ly)
                match_weapon_at(w, wx + dx + w->hxofs, wy + dy + w->hyofs, ly);

            if(imit)
                imitated_wpn_triggers(w, imit, wx + dx + w->hxofs, wy + dy + w->hyofs);
        }

        for(int ly = 0; ly < layercount; ++ly)
            match_weapon_at(w, wx + dx + w->hxofs, wy + w->hyofs + (hh - 1), ly);

        if(imit)
            imitated_wpn_triggers(w, imit, wx + dx + w->hxofs, wy + w->hyofs + (hh - 1));
    }

    for(int dy = 0; dy < hh; dy += 16)
    {
        for(int ly = 0; ly < layercount; ++ly)
            match_weapon_at(w, wx + w->hxofs + (hw - 1), wy + dy + w->hyofs, ly);

        if(imit)
            imitated_wpn_triggers(w, imit, wx + w->hxofs + (hw - 1), wy + dy + w->hyofs);
    }

    for(int ly = 0; ly < layercount; ++ly)
        match_weapon_at(w, wx + w->hxofs + (hw - 1), wy + w->hyofs + (hh - 1), ly);

    if(imit)
        imitated_wpn_triggers(w, imit, wx + w->hxofs + (hw - 1), wy + w->hyofs + (hh - 1));
}

void q30_trig_fire(weapon *w, int x, int y, int levels)
{
    if(!q30_active() || !levels || (w && q30_weapon_no_triggers(w)))
        return;

    int flags[4];
    int n = 0;

    if(levels & 1) flags[n++] = Q30TF_ANYFIRE;
    if(levels & 2) flags[n++] = Q30TF_STRONGFIRE;
    if(levels & 4) flags[n++] = Q30TF_MAGICFIRE;
    if(levels & 8) flags[n++] = Q30TF_DIVINEFIRE;

    int positions[4][2] = {{x, y}, {x, y + 15}, {x + 15, y}, {x + 15, y + 15}};
    weapon *const by = q30_version_rule(445) ? NULL : w;       // (qr_FIRE_LEVEL_TRIGGERS_ARENT_WEAPONS)
    const Q30TrigCause log_cause("Burning");

    for(int q = 0; q < 7; ++q)
    {
        int visited = 0;

        for(int p = 0; p < 4; ++p)
        {
            int px = positions[p][0], py = positions[p][1];

            if(px < 0 || py < 0 || px > 255 || py > 175)
                continue;

            int rpos = ((py >> 4) << 4) + (px >> 4);

            if(visited & (1 << (rpos % 32)))
                continue;

            visited |= (1 << (rpos % 32));
            H h(q, rpos);

            if(!h_scr(h))
                continue;

            int cid = h_data(h);
            const Q30Combo *c = q30_combo(cid);

            if(!c)
                continue;

            if(show_trigger_log)
                log_fire_misses(h, flags, n, w, by);

            for(size_t idx = 0; idx < c->triggers.size(); ++idx)
            {
                const Q30Trigger &t = c->triggers[idx];
                bool match = false;

                for(int f = 0; f < n; ++f)
                    if(t.flags.get(flags[f]))
                        match = true;

                if(!match || (int(w->z) > 0 && t.flags.get(Q30TF_ONLY_GROUND_WPN)))
                    continue;

                if(do_trigger(h, idx, 0, by) && t.flags.get(Q30TF_CANCEL_TRIGGER))
                    break;

                if(h_data(h) != cid)
                    break;
            }
        }
    }

    for(int i = 0; i < tmpscr[0].ffc_count(); ++i)
    {
        if(!tmpscr[0].ffdata[i])
            continue;

        int fx = (int)(tmpscr[0].ffx[i] / 10000), fy = (int)(tmpscr[0].ffy[i] / 10000);

        if(fx > x + 15 || fx + 15 < x || fy > y + 15 || fy + 15 < y)
            continue;

        H h(i);
        const Q30Combo *c = h_combo(h);

        if(!c)
            continue;

        if(show_trigger_log)
            log_fire_misses(h, flags, n, w, by);

        for(size_t idx = 0; idx < c->triggers.size(); ++idx)
        {
            bool match = false;

            for(int f = 0; f < n; ++f)
                if(c->triggers[idx].flags.get(flags[f]))
                    match = true;

            if(match)
                do_trigger(h, idx, 0, by);
        }
    }
}

// ---- Link's frame -------------------------------------------------------------------

static bool cond_auto(const Q30Trigger &t, size_t, void *)
{
    return t.flags.get(Q30TF_AUTOMATIC);
}

static bool cond_step_nonsens(const Q30Trigger &t, size_t, void *ctx)
{
    bool swim = *(bool *)ctx;
    return t.flags.get(Q30TF_STEP) || (swim && t.flags.get(Q30TF_SWIMTRIG));
}

static bool cond_step_sens(const Q30Trigger &t, size_t, void *ctx)
{
    bool swim = *(bool *)ctx;
    return t.flags.get(Q30TF_STEPSENS) || (swim && t.flags.get(Q30TF_SWIMSENSTRIG));
}

static bool cond_step_any(const Q30Trigger &t, size_t, void *ctx)
{
    bool swim = *(bool *)ctx;
    return t.flags.get(Q30TF_STEP) || t.flags.get(Q30TF_STEPSENS)
        || (swim && (t.flags.get(Q30TF_SWIMTRIG) || t.flags.get(Q30TF_SWIMSENSTRIG)));
}

// The automatic triggers of one screen: the current one, or another screen of a 3.0 scrolling
// region standing in for it (upstream's for_some_rpos in HeroClass::animate visits every screen
// of the region, row by row, each with its valid layers; without qr_AUTOCOMBO_ANY_LAYER the visit
// ends at the first layer above 2 it meets, so the screens after that one get none).
static bool g_auto_ended = false;

static bool auto_layer_ends(const mapscr *scr, int lyr)
{
    return lyr > 2 && !rule(qr30_AUTOCOMBO_ANY_LAYER) && scr->valid && !scr->data.empty();
}

static void auto_triggers_here(int)
{
    if(g_auto_ended)
        return;

    for(int lyr = 0; lyr <= 6; ++lyr)
    {
        mapscr *scr = lyr ? &tmpscr2[lyr - 1] : &tmpscr[0];

        if(lyr && (!scr->valid || scr->data.empty()))
            continue;

        if(auto_layer_ends(scr, lyr))
        {
            g_auto_ended = true;
            return;
        }

        if(!rule(qr30_AUTOCOMBO_ANY_LAYER))
        {
            if(lyr == 1 && !rule(qr30_AUTOCOMBO_LAYER_1))
                continue;

            if(lyr == 2 && !rule(qr30_AUTOCOMBO_LAYER_2))
                continue;
        }

        for(int pos = 0; pos < 176; ++pos)
            if(q30_combo(scr->data[pos]))
                execute(H(lyr, pos), cond_auto, NULL);
    }
}

// Whether another screen of the region (its base and 6 layers) has automatic triggers to run, or
// a layer that ends the visit (q30_region_each_screen's Q30_EACH_AUTO_TRIGGERS).
bool q30_trig_screen_has_auto(const mapscr *base, const mapscr *layers)
{
    for(int lyr = 0; lyr <= 6; ++lyr)
    {
        const mapscr *m = lyr ? &layers[lyr - 1] : base;

        if(lyr && (!m->valid || m->data.empty()))
            continue;

        if(auto_layer_ends(m, lyr))
            return true;

        for(int pos = 0; pos < 176 && pos < (int)m->data.size(); ++pos)
        {
            const Q30Combo *c = q30_combo(m->data[pos]);

            for(size_t q = 0; c && q < c->triggers.size(); ++q)
                if(c->triggers[q].flags.get(Q30TF_AUTOMATIC))
                    return true;
        }
    }

    return false;
}

// The screen's FFCs' automatic triggers: upstream goes over them (for_some_ffcs) once the combos
// of every screen are done, whatever their layer. (do_trigger refuses changers, and every FFC
// with qr_OLD_FFC_FUNCTIONALITY.)
static void auto_ffc_triggers_here(int)
{
    for(int i = 0; i < tmpscr[0].ffc_count(); ++i)
        if(q30_combo(tmpscr[0].ffdata[i]))
            execute(H(i), cond_auto, NULL);
}

// Whether another screen of the region has FFCs with automatic triggers (Q30_EACH_AUTO_FFCS)
bool q30_trig_screen_has_auto_ffc(const mapscr *base)
{
    for(int i = 0; i < base->ffc_count(); ++i)
    {
        const Q30Combo *c = q30_combo(base->ffdata[i]);

        for(size_t q = 0; c && q < c->triggers.size(); ++q)
            if(c->triggers[q].flags.get(Q30TF_AUTOMATIC))
                return true;
    }

    return false;
}

void q30_light_update();
static void lift_frame();
static void new_darkroom_palette();
static void mirror_portal_frame();
static void bunny_frame();

// The combo positions at the corners of a box, each with the layers a bridge there leaves open, a bit
// for each (upstream's getRposes).
static std::map<int, int> step_positions(int x1, int y1, int x2, int y2)
{
    std::map<int, int> out;
    const int xs[2] = {x1, x2}, ys[2] = {y1, y2};
    const bool old_cover = rule(588);       // qr_OLD_BRIDGE_COMBO_COVER

    for(int i = 0; i < 4; ++i)
    {
        const int px = xs[i >> 1], py = ys[i & 1];

        if(px < 0 || py < 0 || px > 255 || py > 175)
            continue;

        const int pos = ((py >> 4) << 4) + (px >> 4);
        int lyr = out.count(pos) ? out[pos] : 6;

        if(old_cover)
            lyr = 0;

        while(lyr > 0 && !q30_has_bridge_at(px, py, lyr))
            --lyr;

        out[pos] = lyr;
    }

    for(std::map<int, int>::iterator it = out.begin(); it != out.end(); ++it)
        it->second = 0x7F & ~((1 << it->second) - 1);

    return out;
}

// Whether a layer in bits has a combo with one of the triggers that count as something to step on
static bool step_there(int pos, int bits, bool swim_too)
{
    for(int lyr = 6; lyr >= 0; --lyr)
    {
        H h(lyr, pos);
        const Q30Combo *c = (bits & (1 << lyr)) && h_scr(h) ? h_combo(h) : NULL;

        for(size_t q = 0; c && q < c->triggers.size(); ++q)
        {
            const Q30Trigger &t = c->triggers[q];

            if(t.flags.get(Q30TF_STEP) || t.flags.get(Q30TF_STEPSENS)
               || (swim_too && (t.flags.get(Q30TF_SWIMTRIG) || t.flags.get(Q30TF_SWIMSENSTRIG))))
                return true;
        }
    }

    return false;
}

// The Step-> triggers of steps (when all of them are something to step on), then the sensitive ones
// of sens; a layer that triggered by the first doesn't by the second.
static void run_steps(const std::map<int, int> &steps, std::map<int, int> sens, bool on_steps, bool swim)
{
    std::map<int, int>::const_iterator it;

    for(it = steps.begin(); on_steps && it != steps.end(); ++it)
        for(int lyr = 6; lyr >= 0; --lyr)
        {
            H h(lyr, it->first);

            if((it->second & (1 << lyr)) && h_scr(h) && execute(h, cond_step_nonsens, &swim) && sens.count(it->first))
                sens[it->first] &= ~(1 << lyr);
        }

    for(it = sens.begin(); it != sens.end(); ++it)
        for(int lyr = 6; lyr >= 0; --lyr)
        {
            H h(lyr, it->first);

            if((it->second & (1 << lyr)) && h_scr(h))
                execute(h, cond_step_sens, &swim);
        }
}

// Whether Link stands on the ground at a point just under his feet in sideview: a solid combo, or a
// sideview platform or a sideview ladder's top. On a solid FFC it is that he stands on, not the combo
// behind it.
static bool step_ground(int x, int y, bool platforms)
{
    if(q30_solid_ffc_point(x, y))
        return false;

    return _walkflag(x, y, 1) || (platforms && q30_sideview_platform_at(x, y));
}

// Of the positions under the row from x1 to x2, those with ground somewhere in that row
static std::map<int, int> ground_positions(int x1, int x2, int y, bool platforms)
{
    std::map<int, int> all = step_positions(x1, y, x2, y), out;

    for(int x = x1; x <= x2; x = (x & ~7) + 8)      // (solidity is by quarters of a combo)
    {
        const int pos = ((y >> 4) << 4) + (x >> 4);

        if(x >= 0 && x <= 255 && all.count(pos) && step_ground(x, y, platforms))
            out[pos] = all[pos];
    }

    return out;
}

// Upstream's generic Step-> triggers (checkspecial2). In sideview Link stands on top of the ground, not
// in it, so there the row under his feet counts too (prerelease 247). A sensitive trigger and an FFC's
// don't mind his being in the air, as upstream.
static void step_triggers(int tx, int ty)
{
    bool swim = Link.isSwimming();
    const int top = ty + (Link.getBigHitbox() ? 0 : 8);
    const std::map<int, int> steps = step_positions(tx + 4, ty + 4, tx + 11, ty + 11);
    const bool grounded = Link.q30_hz() <= (fix)0 || (tmpscr[0].flags2 & fAIRCOMBOS);
    bool on_steps = true;
    std::map<int, int>::const_iterator it;

    for(it = steps.begin(); on_steps && it != steps.end(); ++it)
        on_steps = grounded && step_there(it->first, it->second, true);

    run_steps(steps, step_positions(tx, top, tx + 15, ty + 15), on_steps, swim);

    bool platforms = false;
    const bool sideview_ground = !swim && Link.q30_on_sv_ground(platforms);
    const int feet = ty + 16;

    // (off the grid he stands in a combo, such as one solid in its lower half: that was above)
    if(sideview_ground && ty % 16 == 0 && feet <= 175)
    {
        const std::map<int, int> under = ground_positions(tx + 4, tx + 11, feet, platforms);
        bool on = under.size() == step_positions(tx + 4, feet, tx + 11, feet).size();

        for(it = under.begin(); on && it != under.end(); ++it)
            on = step_there(it->first, it->second, false);

        run_steps(under, ground_positions(tx, tx + 15, feet, platforms), on, swim);
    }

    for(int i = 0; i < tmpscr[0].ffc_count(); ++i)
    {
        if(!tmpscr[0].ffdata[i] || (tmpscr[0].ffflags[i] & ffCHANGER))
            continue;

        bool found = false;

        for(int s = 0; s < 4 && !found; ++s)
            found = ffc_at(i, tx + (s & 1 ? 11 : 4), ty + (s & 2 ? 11 : 4));

        if(!found && sideview_ground && q30_ffc_solid(tmpscr[0], i))
            found = ffc_at(i, tx + 4, feet) || ffc_at(i, tx + 11, feet);

        if(found)
            execute(H(i), cond_step_any, &swim);
    }
}

void q30_trig_link_frame()
{
    if(!q30_active())
        return;

    mirror_portal_frame();
    void q30_portals_frame();   // q30_scripts_sys.h: 2.55/3.0 scripts' portals
    q30_portals_frame();
    bunny_frame();

    q30_light_update();
    lift_frame();

if(g_pending_warp_type >= 0)
    {
        int type = g_pending_warp_type, index = g_pending_warp_index;
        g_pending_warp_type = -1;

        if(g_pending_warp_pit)
        {
            didpit = true;
            pitx = int(Link.getX());
            pity = int(Link.getY());
        }

        g_pending_warp_pit = false;
        Link.dowarp(type, index, g_pending_warp_sfx, true);
        return;
    }

    int x = int(Link.getX()), y = int(Link.getY());

    // automatic triggers: every screen of a 3.0 scrolling region, as upstream (else the current one)
    g_auto_ended = false;

    if(!q30_region_each_screen(Q30_EACH_AUTO_TRIGGERS, auto_triggers_here, 0))
        auto_triggers_here(0);

    if(!q30_region_each_screen(Q30_EACH_AUTO_FFCS, auto_ffc_triggers_here, 0))
        auto_ffc_triggers_here(0);

    // step triggers
    if(Link.getAction() != freeze && !msgstr_blocking_step() && !Link.q30_step_blocked())
        step_triggers(x, y);

    // dive triggers
    if(Link.isDiving())
    {
        int cpos = (((y + 8) >> 4) << 4) + ((x + 8) >> 4);

        for(int lyr = 6; lyr >= 0; --lyr)
        {
            if(cpos >= 0 && cpos < 176)
            {
                H h(lyr, cpos);

                if(h_scr(h))
                    execute(h, cond_flag, (void *)(intptr_t)Q30TF_DIVETRIG);
            }
        }

        int corners[4][2] = {{x, y + 8}, {x + 15, y + 8}, {x, y + 15}, {x + 15, y + 15}};

        for(int c = 0; c < 4; ++c)
        {
            int rpos = ((corners[c][1] >> 4) << 4) + (corners[c][0] >> 4);

            if(rpos < 0 || rpos > 175)
                continue;

            for(int lyr = 6; lyr >= 0; --lyr)
            {
                H h(lyr, rpos);

                if(h_scr(h))
                    execute(h, cond_flag, (void *)(intptr_t)Q30TF_DIVESENSTRIG);
            }
        }
    }
}

// Link walks on a step effect combo (upstream's checkspecial2: every frame, the screen's own only)
void q30_step_effect_here(int pos)
{
    if(!q30_active() || pos < 0 || pos > 175)
        return;

    H h(0, pos);
    const Q30Combo *c = h_combo(h);

    if(c && c->type == Q30C_STEPSFX)
        trigger_stepfx(h, c, true);
}

// ---- pitfalls -------------------------------------------------------------------

static int pit_cid_at(int x, int y)
{
    int c = MAPFFCOMBO(x, y);

    if(c)
        return q30_combo_type(c) == Q30C_PITFALL ? c : 0;

    if(q30_has_bridge_above(x, y, 2))
        return 0;

    for(int lyr = 2; lyr >= 0; --lyr)
    {
        c = lyr ? MAPCOMBO2(lyr - 1, x, y) : MAPCOMBO(x, y);

        if(q30_combo_type(c) == Q30C_PITFALL)
            return c;

        if(lyr && q30_has_bridge_at(x, y, lyr))
            return 0;
    }

    return 0;
}

int q30_pitfall_at(int x, int y)
{
    int r;  // (a 3.0 scrolling region: past the screen's edge, the region's screen there)

    if(q30_active() && q30_region_look(x, y, [](int px, int py, void *) -> int { return pit_cid_at(px, py); }, NULL, &r))
        return r;

    if(!q30_active() || x < 0 || y < 0 || x > 255 || y > 175)
        return 0;

    return pit_cid_at(x, y);
}

// Upstream's HeroClass::pitfall, check_pitslide and pitslide. A pit's fall is played as a
// drowning (Link.Drown, 70 frames as upstream's fall); g_pit_drown marks that one, so its end
// isn't taken for a real drowning (q30_player_drown_end): as upstream, the pit's damage, its
// invincibility, the PLAYER_FALL event, its CType Causes-> triggers and its warp come as the
// fall ends. Gone once Link isn't drowning.
static bool g_pit_drown = false;
static int g_pit_combo = 0;                         // the pit Link fell in (upstream's fallCombo)
static int g_pit_pulldir = -1, g_pit_pullclk = 0;   // the pit's pull (upstream's pit_pulldir, pit_pullclk)
enum { PIT_FALL_FRAMES = 70, PIT_IRRESISTABLE = 1 << 24 };

// upstream's qr_OLD_PIT_SENSITIVITY, which its readrules turns on for quests from before the rule
static bool pit_old_sensitivity()
{
    extern dword q255_compat_rule_version;
    extern int q255_header_version[3];
    const int *v = q255_header_version;

    if(q30_quest_rule(472))
        return true;

    if(v[0] >= 3)
        return q255_compat_rule_version < 92;

    return v[0] < 2 || (v[0] == 2 && (v[1] < 55 || (v[1] == 55 && v[2] < 11)));
}

// the pit under a point of Link's (the sums round as upstream's zfix does)
static int pit_at(fix x, int dx, fix y, int dy)
{
    // (a 3.0 scrolling region: past the screen's edge, the region's screen there)
    return q30_region_at(int(x + (fix)dx), int(y + (fix)dy), [](int px, int py, void *) -> int { return pit_cid_at(px, py); });
}

static bool can_pitfall(bool ignore_hover = false)
{
    int act = Link.getAction();
    return !((q30_sideview_gravity(&tmpscr[0]) && !ignoreSideview) || act == rafting || act == drowning || Link.q30_hz() > (fix)0 || Link.getFall() < (fix)0 || Link.fakefall < 0
             || (Link.getHoverClk() && !ignore_hover) || Link.getEaten() || Link.getInWallm() || pull_link || toogam
             || Link.getLadderX() || Link.getLadderY() || q30_has_platform());
}

// All of Link's box is over pits: he falls (the start of upstream's HeroClass::pitfall).
static bool pit_fall_start()
{
    if(!can_pitfall())
        return false;

    const bool big = Link.getBigHitbox(), old = pit_old_sensitivity();
    const int so = old ? 0 : 1, top = big ? 0 : 8;
    fix &x = Link.x, &y = Link.y;

    if(!pit_at(x, so, y, top + so) || !pit_at(x, so, y, 15 - so) || !pit_at(x, 15 - so, y, top + so) || !pit_at(x, 15 - so, y, 15 - so))
        return false;

    const int cid = pit_at(x, 8, y, big ? 8 : 12);

    if(!cid || Link.q30_hover_over_pit())   // (his hover boots carry him)
        return false;

    // the falling sprite goes fully over the pit
    if(old)
    {
        if(!big && !pit_at(x, 8, y, 0))
            y = (fix)(int(y) + 8 - (int(y) % 8));
    }
    else
    {
        if(!pit_at(x, 8, y, 0))
            for(int q = 1; q < (big ? 8 : 12); ++q)
                if(pit_at(x, 8, y, q))
                {
                    y += (fix)q;
                    break;
                }

        if(!pit_at(x, 8, y, 15))
            for(int q = 1; q < 8; ++q)
                if(pit_at(x, 8, y, 15 - q))
                {
                    y -= (fix)q;
                    break;
                }

        if(!pit_at(x, 0, y, 8))
            for(int q = 1; q < 8; ++q)
                if(pit_at(x, q, y, 8))
                {
                    x += (fix)q;
                    break;
                }

        if(!pit_at(x, 15, y, 8))
            for(int q = 1; q < 8; ++q)
                if(pit_at(x, 15 - q, y, 8))
                {
                    x -= (fix)q;
                    break;
                }
    }

    Link.Drown(PIT_FALL_FRAMES);

    if(Link.getAction() != drowning)
        return false;

    g_pit_drown = true;
    g_pit_combo = cid;
    q30_drop_lift();

    const Q30Combo *c = q30_combo(cid);

    if(c && a_int(c->attributes[8]))
        sfx(a_int(c->attributes[8]), pan(int(x)));

    if(getenv("ZC_Q30_TRACE"))     // diagnostics: where the fall starts
        al_trace("q30: pit fall starts, frame %d, Link at %.2f,%.2f, pit combo %d, old sensitivity %d\n", frame, double(x), double(y), cid, old ? 1 : 0);

    return true;
}

// Which way the pits under Link pull him (upstream's HeroClass::check_pitslide): -1 for no pull,
// -2 when he is fully over pits, or a direction, with PIT_IRRESISTABLE if he can't walk against it
// and the pit's combo from bit 8.
static int pit_check_slide(bool ignore_hover = false)
{
    if(!can_pitfall(ignore_hover))
        return -1;

    const bool big = Link.getBigHitbox();
    const bool diag = Link.getDiagMove() || q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) || q30_quest_rule(Q30_QR_DISABLE_4WAY_GRIDLOCK);
    const int so = pit_old_sensitivity() ? 0 : 1, top = big ? 0 : 8;
    const fix x = Link.x, y = Link.y;

    const int ul = pit_at(x, so, y, top + so), bl = pit_at(x, so, y, 15 - so);
    const int ur = pit_at(x, 15 - so, y, top + so), br = pit_at(x, 15 - so, y, 15 - so);

    if(!ul && !bl && !ur && !br)    // (no pit near: the input isn't read)
        return -1;

    const bool in_up = DrunkUp(), in_down = DrunkDown(), in_left = DrunkLeft(), in_right = DrunkRight();
    const int ul50 = pit_at(x, 8, y, big ? 8 : 12), bl50 = pit_at(x, 8, y, big ? 7 : 11);
    const int ur50 = pit_at(x, 7, y, big ? 8 : 12), br50 = pit_at(x, 7, y, big ? 7 : 11);
    const int ul75 = pit_at(x, 12, y, big ? 12 : 14), bl75 = pit_at(x, 12, y, big ? 3 : 9);
    const int ur75 = pit_at(x, 3, y, big ? 12 : 14), br75 = pit_at(x, 3, y, big ? 3 : 9);

    // a pit under one corner: no pull while Link walks away with less than three quarters over it
    auto one = [&](int pit, int p75, int ddir, int sdir, bool away) -> int
    {
        if(!p75 && away)
            return -1;

        return (diag ? ddir : sdir) | (p75 ? PIT_IRRESISTABLE : 0) | (pit << 8);
    };

    // pits under the two corners of one side
    auto two = [&](int a, int a50, int a75, int b, int b50, int b75, int straight, int adiag, int bdiag, int side_a, int side_b,
                   bool away, bool away_a, bool away_b) -> int
    {
        if(away)
        {
            if(a75 && b75) return straight | PIT_IRRESISTABLE | (a << 8);
            if(a75) return (diag ? adiag : side_a) | PIT_IRRESISTABLE | (a << 8);
            if(b75) return (diag ? bdiag : side_b) | PIT_IRRESISTABLE | (b << 8);
            return -1;
        }

        if(a50 && b50) return straight | ((a75 || b75) ? PIT_IRRESISTABLE : 0) | (a << 8);
        if(a50) return one(a, a75, adiag, side_a, away_a);
        if(b50) return one(b, b75, bdiag, side_b, away_b);
        return -1;
    };

    switch((ul ? 1 : 0) + (ur ? 1 : 0) + (bl ? 1 : 0) + (br ? 1 : 0))
    {
    case 4:
        return -2;      // fully over pits: the fall takes him

    case 3:
        if(ul && ur && bl) return ul50 ? one(ul, ul75, l_up, left, in_down || in_right) : -1;
        if(ul && ur && br) return ur50 ? one(ur, ur75, r_up, right, in_down || in_left) : -1;
        if(ul && bl && br) return bl50 ? one(bl, bl75, l_down, left, in_up || in_right) : -1;
        return br50 ? one(br, br75, r_down, right, in_up || in_left) : -1;

    case 2:
        if(ul && ur) return two(ul, ul50, ul75, ur, ur50, ur75, up, l_up, r_up, left, right, in_down, in_right, in_left);
        if(bl && br) return two(bl, bl50, bl75, br, br50, br75, down, l_down, r_down, left, right, in_up, in_right, in_left);
        if(bl && ul) return two(ul, ul50, ul75, bl, bl50, bl75, left, l_up, l_down, up, down, in_right, in_down, in_up);
        if(br && ur) return two(ur, ur50, ur75, br, br50, br75, right, r_up, r_down, up, down, in_left, in_down, in_up);
        break;

    case 1:
        if(ul && ul50) return one(ul, ul75, l_up, left, in_down || in_right);
        if(ur && ur50) return one(ur, ur75, r_up, right, in_down || in_left);
        if(bl && bl50) return one(bl, bl75, l_down, left, in_up || in_right);
        if(br && br50) return one(br, br75, r_down, right, in_up || in_left);
        break;
    }

    return -1;
}

// 2.55/3.0 quests, before Link moves (upstream's HeroClass::pitslide): he falls into the pit he
// is over, or the pits under a part of him pull him in. True when he can't move this frame.
// upstream's check_pitslide() == -2: Link fully over pits (his movexy takes no step on then)
int q30_pit_check_slide(bool ignore_hover) { return pit_check_slide(ignore_hover); }

bool q30_pit_fully_over()
{
    return q30_active() && pit_check_slide() == -2;
}

bool q30_pit_slide()
{
    if(!q30_active())
        return false;

    if(Link.getAction() != drowning)
        g_pit_drown = false;

    if(pit_fall_start())
        return true;

    const int val = pit_check_slide();

    if(val < 0)
    {
        g_pit_pulldir = -1;
        g_pit_pullclk = 0;
        return false;
    }

    const bool irresistable = (val & PIT_IRRESISTABLE) != 0;
    const int d = val & 0xFF;
    const Q30Combo *c = q30_combo((val & 0xFFFF00) >> 8);
    int sensitivity = c ? a_int(c->attributes[10]) : 0;

    if(c && (c->usrflags & 0x10))      // no pull at all
    {
        g_pit_pulldir = -1;
        g_pit_pullclk = 0;
        return false;
    }

    if(Link.q30_hover_over_pit())
    {
        g_pit_pulldir = -1;
        g_pit_pullclk = 0;
        return false;
    }

    g_pit_pulldir = d;
    int step = 1;

    if(sensitivity <= 0)
    {
        step = 2;
        sensitivity = 1;
    }

    if(g_pit_pullclk++ % sensitivity)   // no pull this frame
        return irresistable;

    bool fell = false;

    for(; step > 0 && !fell; --step)
    {
        if(d == l_up || d == l_down || d == left) Link.x -= (fix)1;
        else if(d == r_up || d == r_down || d == right) Link.x += (fix)1;

        if(d == l_up || d == r_up || d == up) Link.y -= (fix)1;
        else if(d == l_down || d == r_down || d == down) Link.y += (fix)1;

        fell = pit_fall_start();
    }

    return fell || irresistable;
}

bool q30_pit_falling()
{
    return q30_active() && g_pit_drown && Link.getAction() == drowning;
}

// Hero->FallClk = v (upstream's fallclk, 0 to 70): he falls for that long, or 0 ends the fall
void q30_set_pit_fall_clk(int v)
{
    if(!q30_active())
        return;

    v = vbound(v, 0, (int)PIT_FALL_FRAMES);

    if(!v)
    {
        if(q30_pit_falling())
        {
            g_pit_drown = false;
            Link.setAction(none);
            Link.q30_set_drown_clk(0);
        }
        return;
    }

    if(!q30_pit_falling())
    {
        Link.Drown(v);
        g_pit_drown = Link.getAction() == drowning;
    }

    if(g_pit_drown)
        Link.q30_set_drown_clk(v);
}

// Hero->Drowning = v (upstream's drownclk, 0 to 70), the same way
void q30_set_water_drown_clk(int v)
{
    if(!q30_active())
        return;

    v = vbound(v, 0, (int)PIT_FALL_FRAMES);

    const bool drowns = Link.getAction() == drowning && !g_pit_drown;

    if(!v)
    {
        if(drowns)
        {
            Link.setAction(none);
            Link.q30_set_drown_clk(0);
        }
        return;
    }

    if(!drowns)
    {
        g_pit_drown = false;
        Link.Drown(v);
    }

    if(Link.getAction() == drowning)
        Link.q30_set_drown_clk(v);
}

// Hero->FallCombo (upstream's fallCombo): the pit of the last fall, which its end looks at
int q30_pit_combo() { return g_pit_combo; }

// Hero->DrownCombo (upstream's drownCombo): the water Link is drowning in, set as he starts to
static int g_drown_combo = 0;
int q30_drown_combo() { return g_drown_combo; }
void q30_set_drown_combo(int cid) { g_drown_combo = (cid > 0 && cid < MAXCOMBOS) ? cid : 0; }
void q30_set_pit_combo(int cid) { g_pit_combo = cid; }

bool q30_lava_drowning()
{
    if(!q30_active() || g_pit_drown || Link.getAction() != drowning)
        return false;

    const int water = MAPCOMBO(int(Link.getX()) + 7, int(Link.getY()) + 12);
    const Q30Combo *c = (water > 0 && water < MAXCOMBOS) ? q30_combo(water) : NULL;
    return c && c->type == cWATER && (c->usrflags & 0x1) != 0;
}

// 2.55/3.0 quests: Link's drowning ends (upstream HeroClass::animate). The PLAYER_DROWN generic
// script event comes first, with the combo he drowned in (a script may name another); then a
// water combo's attributes give the damage and the invincibility (4 damage for quests whose
// combos predate those attributes, as upstream's loader sets it), anything else 4 and 48 frames.
// A drowning that stands in for a pit's fall ends as upstream's HeroClass::pitfall does: the
// PLAYER_FALL generic script event (a script may name another combo to act as the pit, or none:
// a quarter heart), then that combo's damage and invincibility, the CType Causes-> triggers of
// the pit Link fell in, and its warp (*warped: Link stays where he fell until it runs) or the
// way back to the screen's entry. Upstream's stun isn't kept by this engine. False for 2.53
// quests, whose drowning is unchanged.
bool q30_player_drown_end(int *damage, int *inv_timer, bool *warped)
{
    if(warped)
        *warped = false;

    if(!q30_active())
        return false;

    const bool pit = g_pit_drown;
    g_pit_drown = false;

    if(pit)
    {
        const bool big = Link.getBigHitbox();
        const int so = pit_old_sensitivity() ? 0 : 1, top = big ? 0 : 8;
        const int pts[5][2] = {{8, big ? 8 : 12}, {so, top + so}, {15 - so, top + so}, {so, 15 - so}, {15 - so, 15 - so}};
        const int pit_cid = g_pit_combo;
        int trig_lyr = -1, trig_pos = -1;

        // the pit he fell in, under his middle or a corner
        for(int i = 0; i < 5 && trig_lyr < 0; ++i)
        {
            const int px = int(Link.x + (fix)pts[i][0]), py = int(Link.y + (fix)pts[i][1]);

            if(px < 0 || py < 0 || px > 255 || py > 175)
                continue;

            for(int lyr = 2; lyr >= 0 && trig_lyr < 0; --lyr)
            {
                H h(lyr, (py >> 4) * 16 + (px >> 4));

                if(h_scr(h) && h_data(h) == pit_cid)
                {
                    trig_lyr = lyr;
                    trig_pos = (py >> 4) * 16 + (px >> 4);
                }
            }
        }

        int cid = pit_cid;

        if(q30_generic_listening(Z30EV_PLAYER_FALL))
        {
            long ev[1] = { cid * 10000L };
            q30_throw_generic_event(Z30EV_PLAYER_FALL, ev, 1);
            cid = int(ev[0] / 10000);
        }

        if(cid < 0 || cid >= MAXCOMBOS)
            cid = 0;

        const Q30Combo *c = cid ? q30_combo(cid) : NULL;
        int dmg = c ? a_int(c->attributes[0]) : zc_hp_per_heart() / 4;
        const bool dmg_perc = c && (c->usrflags & 0x4) != 0;
        const bool warp = c && (c->usrflags & 0x1) != 0;
        int inv = c ? a_int(c->attributes[3]) : 0;

        if(!inv && dmg > 0)
            inv = 48;

        if(dmg)
        {
            int life = game->get_life();

            if(dmg_perc)
                life -= (zc_min(zc_max(dmg, -100), 100) * game->get_maxlife()) / 100;
            else
                life -= dmg;

            game->set_life(zc_max(0, zc_min(life, (int)game->get_maxlife())));
        }

        *damage = 0;
        *inv_timer = zc_max(inv, 0);

        if(trig_lyr >= 0)
            execute(H(trig_lyr, trig_pos), cond_flag, (void *)(intptr_t)Q30TF_CMBTYPECAUSES);

        if(warp)
        {
            g_pending_warp_type = 0;
            g_pending_warp_index = zc_max(0, zc_min(3, a_int(c->attributes[9])));
            g_pending_warp_pit = (c->usrflags & 0x2) != 0;
            g_pending_warp_sfx = 0;

            if(warped)
                *warped = true;
        }

        if(getenv("ZC_Q30_TRACE"))     // diagnostics: what the fall cost
            al_trace("q30: pit fall ends, frame %d, combo %d: damage %d%s, invincible %d frames, warp %d\n", frame, cid, dmg,
                     dmg_perc ? "%" : "", *inv_timer, warp ? 1 : 0);

        return true;
    }

    int water = g_drown_combo ? g_drown_combo : Link.q30_drown_water(false);
    H at(0, -1);
    bool found = false;

    // the combo itself, if it is still there (for its "ComboType Causes->" triggers)
    {
        const int px = int(Link.getX()) + 7, py = int(Link.getY()) + 12;

        for(int i = 0; i < tmpscr[0].ffc_count() && water && !found; ++i)
            if(ffc_at(i, px, py) && tmpscr[0].ffdata[i] == water)
            {
                at = H(i);
                found = true;
            }

        if(px >= 0 && py >= 0 && px < 256 && py < 176)
            for(int lyr = 2; lyr >= 0 && water && !found; --lyr)
            {
                H h(lyr, (py >> 4) * 16 + (px >> 4));

                if(h_scr(h) && h_data(h) == water)
                {
                    at = h;
                    found = true;
                }
            }
    }

    g_drown_combo = 0;

    if(q30_generic_listening(Z30EV_PLAYER_DROWN))
    {
        long ev[1] = { water * 10000L };
        q30_throw_generic_event(Z30EV_PLAYER_DROWN, ev, 1);
        water = int(ev[0] / 10000);
    }

    *damage = 4;
    *inv_timer = 48;

    const Q30Combo *c = (water > 0 && water < MAXCOMBOS) ? q30_combo(water) : NULL;

    // (a combo with no entry of its own, made water by a script, has every attribute 0)
    if(water > 0 && water < MAXCOMBOS && (c ? c->type : combobuf[water].type) == cWATER)
    {
        *damage = c ? a_int(c->attributes[0]) : 0;     // (4 for an old section's water: q255_combos.cpp)
        *inv_timer = c ? a_int(c->attributes[3]) : 0;

        if(!*inv_timer)
            *inv_timer = 48;
    }

    *inv_timer = zc_max(*inv_timer, 0);

    if(getenv("ZC_Q30_TRACE"))     // diagnostics: what the drowning cost
        al_trace("q30: drowning ends on combo %d (type %d): damage %d, invincible %d frames\n", water,
                 c ? (int)c->type : -1, *damage, *inv_timer);

    // (with a rule for water on layer 1 or 2 on, upstream's iswaterex names the square there, not the FFC)
    if(found && !(at.is_ffc() && (rule(qr30_WATER_ON_LAYER_1) || rule(qr30_WATER_ON_LAYER_2))))
        execute(at, cond_flag, (void *)(intptr_t)Q30TF_CMBTYPECAUSES);

    return true;
}

static bool cond_land_here(const Q30Trigger &t, size_t, void *)
{
    return t.flags.get(Q30TF_PLAYERLANDHERE);
}

static bool cond_land_anywhere(const Q30Trigger &t, size_t, void *)
{
    return t.flags.get(Q30TF_PLAYERLANDANYWHERE);
}

static void land_anywhere_visit(const H &h, void *);

void q30_trig_land()
{
    if(!q30_active())
        return;

    int x = int(Link.getX()), y = int(Link.getY());
    int rposes[4] = {((y + 8) >> 4) * 16 + (x >> 4), ((y + 8) >> 4) * 16 + ((x + 15) >> 4),
                     ((y + 15) >> 4) * 16 + (x >> 4), ((y + 15) >> 4) * 16 + ((x + 15) >> 4)};
    const bool old_sfx = q30_version_rule(444);     // qr_OLD_LANDING_SFX: only the splash (link.cpp)
    bool played = old_sfx;

    for(int r = 0; r < 4; ++r)
    {
        bool dup = false;

        for(int q = 0; q < r; ++q)
            if(rposes[q] == rposes[r])
                dup = true;

        if(dup || rposes[r] < 0 || rposes[r] > 175)
            continue;

        for(int lyr = 0; lyr <= 6; ++lyr)
        {
            H h(lyr, rposes[r]);
            const Q30Combo *c = h_scr(h) ? h_combo(h) : NULL;

            if(!c)
                continue;

            if(c->sfx_landing && !old_sfx)
            {
                sfx(c->sfx_landing, pan(x));
                played = true;
            }

            execute(h, cond_land_here, NULL);
        }
    }

    if(!played && q30_misc_sfx(12))     // sfxHERO_LANDS
        sfx(q30_misc_sfx(12), pan(x));

    for_all_positions(land_anywhere_visit, NULL);
}

static void land_anywhere_visit(const H &h, void *)
{
    execute(h, cond_land_anywhere, NULL);
}

// ---- pushing, buttons and signs ----------------------------------------------------

static bool cond_push(const Q30Trigger &t, size_t, void *ctx)
{
    int pushing = *(int *)ctx;
    return t.flags.get(Q30TF_PUSH) && pushing && !(pushing % zc_max(1, (int)t.trig_pushtime));
}

// Two points just past Link's front, as upstream measures them.
static void push_points(int d, int x, int y, int &bx, int &by, int &bx2, int &by2)
{
    bool big = get_bit(quest_rules, qr_LTTPCOLLISION) != 0;

    switch(d)
    {
    case up:
        by = y + (big ? -2 : 6);
        by2 = by;
        bx = x + 4;
        bx2 = bx + 8;
        break;

    case down:
        by = y + 17;
        by2 = by;
        bx = x + 4;
        bx2 = bx + 8;
        break;

    case left:
        by = y + (big ? 0 : 8);
        by2 = y + 8;
        bx = x - 2;
        bx2 = x - 2;
        break;

    default:
        by = y + (big ? 0 : 8);
        by2 = y + 8;
        bx = x + 17;
        bx2 = x + 17;
        break;
    }
}

void q30_trig_push()
{
    if(!q30_active())
        return;

    int pushing = Link.getPushing();

    if(!pushing)
        return;

    int x = int(Link.getX()), y = int(Link.getY()), d = Link.getDir();
    int bx, by, bx2, by2;
    push_points(d, x, y, bx, by, bx2, by2);

    if(bx < 0 || bx2 < 0 || by < 0 || by2 < 0 || bx > 255 || bx2 > 255 || by > 175 || by2 > 175)
        return;

    int rpos1 = ((by >> 4) << 4) + (bx >> 4);
    int rpos2 = ((by2 >> 4) << 4) + (bx2 >> 4);

    for(int lyr = 0; lyr < 7; ++lyr)
    {
        H h(lyr, rpos1);

        if(h_scr(h))
            execute(h, cond_push, &pushing);
    }

    if(rpos1 != rpos2)
    {
        for(int lyr = 0; lyr < 7; ++lyr)
        {
            H h(lyr, rpos2);

            if(h_scr(h))
                execute(h, cond_push, &pushing);
        }
    }

    if(!rule(qr30_OLD_FFC_FUNCTIONALITY))
    {
        for(int i = 0; i < tmpscr[0].ffc_count(); ++i)
        {
            if(tmpscr[0].ffdata[i] && (ffc_at(i, bx, by) || ffc_at(i, bx2, by2)))
                execute(H(i), cond_push, &pushing);
        }
    }
}

// A press of one of these buttons, not used up (rButton without taking it). A button let go
// is no longer down, as rButton has it; otherwise one nothing else reads (L, R, Ex1-4) would
// stay down after its first use and never be pressed again.
static bool btn_peek_one(bool pressed, bool &down)
{
    if(!pressed)
        down = false;

    return pressed && !down;
}

static bool btn_peek(byte mask)
{
    bool ret = false;
    if((mask & 0x01) && btn_peek_one(cAbtn(), Adown)) ret = true;
    if((mask & 0x02) && btn_peek_one(cBbtn(), Bdown)) ret = true;
    if((mask & 0x04) && btn_peek_one(cLbtn(), LBdown)) ret = true;
    if((mask & 0x08) && btn_peek_one(cRbtn(), RBdown)) ret = true;
    if((mask & 0x10) && btn_peek_one(cEx1btn(), Ex1down)) ret = true;
    if((mask & 0x20) && btn_peek_one(cEx2btn(), Ex2down)) ret = true;
    if((mask & 0x40) && btn_peek_one(cEx3btn(), Ex3down)) ret = true;
    if((mask & 0x80) && btn_peek_one(cEx4btn(), Ex4down)) ret = true;
    return ret;
}

static void btn_eat(byte mask)
{
    if(mask & 0x01) rAbtn();
    if(mask & 0x02) rBbtn();
    if(mask & 0x04) rLbtn();
    if(mask & 0x08) rRbtn();
    if(mask & 0x10) rEx1btn();
    if(mask & 0x20) rEx2btn();
    if(mask & 0x40) rEx3btn();
    if(mask & 0x80) rEx4btn();
}

// upstream's getIntBtnInput(mask, INPUT_PRESS | INPUT_PEEK) and the same without INPUT_PEEK
bool q30_btn_pressed(byte mask) { return btn_peek(mask); }
void q30_btn_take(byte mask) { btn_eat(mask); }

static bool has_btn_trigger(const Q30Combo *c)
{
    for(size_t q = 0; c && q < c->triggers.size(); ++q)
        if(c->triggers[q].triggerbtn)
            return true;

    return false;
}

static bool combo_btn_target(const Q30Combo *c)
{
    return c && ((c->type == Q30C_SIGNPOST && !c->only_gentrig) || has_btn_trigger(c));
}

// The "effect" square of a combo at this pixel: whether the quadrant is set.
static bool effect_at(int x, int y, int layer)
{
    if(x < 0 || y < 0 || x > 255 || y > 175)
        return false;

    int pos = ((y >> 4) << 4) + (x >> 4);
    H h(layer, pos);
    const Q30Combo *c = h_combo(h);

    if(!c)
        return true;

    // (upstream's effectflag: the right half is bit 2, the lower half bit 1, as the walk bits)
    int quadrant = ((x & 8) ? 2 : 0) | ((y & 8) ? 1 : 0);
    return (c->walk >> 4) & (1 << quadrant) ? true : false;
}

int g_prompt_combo = 0, g_prompt_cset = 0, g_prompt_x = 0, g_prompt_y = 0;

enum { qr30_OLD_CHEST_COLLISION = 231, qr30_CHESTS_SIGNS_LOCKBLOCKS_ABOVE_2 = 595 };

// Upstream 3.0's chest collision (qr_OLD_CHEST_COLLISION off) replaces the 2.53 one. The
// rule is on for quests saved before 2.55 build 60, as upstream's readrules sets it.
bool q30_new_chests()
{
    extern int q255_header_build;
    return q30_active() && !rule(qr30_OLD_CHEST_COLLISION)
           && !(quest_header_zelda_version == 0x255 && q255_header_build < 60);
}

// Upstream's old lock block collision (qr_OLD_LOCKBLOCK_COLLISION) once Link has pushed long enough:
// `cid` is the lock block found, `first` the combo on layer 0 in front of him, which says (as there)
// whether the lock opens by an ExState. False if it stays shut.
bool q30_open_old_lockblock(int cid, int first, bool boss)
{
    const Q30Combo *c = q30_combo(cid), *f = q30_combo(first);

    if(boss ? !(game->lvlitems[cur_dlevel()] & liBOSSKEY) : (c ? !try_locked(c) : !usekey()))
        return false;

    if(f && (f->usrflags & 0x8000))
    {
        states_setup();
        (states_mark(), g_xstates[cur_mi()]) |= (dword)(1 << a_int(f->attributes[13]));
        remove_xstate_positions(a_int(f->attributes[13]));
    }
    else if(boss)
    {
        setmapflag(mBOSSLOCKBLOCK);
        remove_bosslockblocks(0);
    }
    else
    {
        setmapflag(mLOCKBLOCK);
        remove_lockblocks(0);
    }

    if(boss ? c != NULL : (c && (c->usrflags & 0x4)))
        sfx(a_int(c->attributes[11]));
    else
        sfx(WAV_DOOR);

    return true;
}

// The same for lock blocks (qr_OLD_LOCKBLOCK_COLLISION off).
bool q30_new_lockblocks()
{
    return !q30_version_rule(343);
}

// Upstream's checkchest: a chest (or lock block) of this type in front of Link, on layer 0 or the layers above
// it, opens from the sides it allows, by its interaction button (showing its prompt till then)
// or by pushing against it.
static void check_chest(int type, int d, int x, int y)
{
    int bx, by, bx2, by2;
    push_points(d, x, y, bx, by, bx2, by2);

    int found = -1, foundlayer = 0, fx = -1, fy = -1;

    for(int p = 0; p < 2 && found < 0; ++p)
    {
        int px = p ? bx2 : bx, py = p ? by2 : by;

        if(px < 0 || py < 0 || px > 255 || py > 175)
            continue;

        const Q30Combo *c = q30_combo(MAPCOMBO(px, py));

        if(c && c->type == type && !c->only_gentrig && effect_at(px, py, 0) && !q30_has_bridge_above(px, py, 0))
        {
            found = MAPCOMBO(px, py);
            fx = px;
            fy = py;
        }
    }

    if(found < 0)
    {
        bool done[2] = { false, false };
        int maxlayer = q30_version_rule(qr30_CHESTS_SIGNS_LOCKBLOCKS_ABOVE_2) ? 6 : 2;

        for(int i = maxlayer - 1; i >= 0 && found < 0; --i)
        {
            for(int p = 0; p < 2 && found < 0; ++p)
            {
                int px = p ? bx2 : bx, py = p ? by2 : by;

                if(done[p] || px < 0 || py < 0 || px > 255 || py > 175)
                    continue;

                int cid = MAPCOMBO2(i, px, py);
                const Q30Combo *c = q30_combo(cid);

                if(c && c->type == type && !c->only_gentrig && effect_at(px, py, i + 1))
                    found = cid;

                if(q30_has_bridge_at(px, py, i + 1))
                {
                    found = -1;
                    done[p] = true;
                }

                if(found >= 0)
                {
                    foundlayer = i + 1;
                    fx = px;
                    fy = py;
                }
            }
        }
    }

    if(found < 0)
        return;

    const Q30Combo *c = q30_combo(found);

    if((d == up && (c->usrflags & 0x200)) || (d == down && (c->usrflags & 0x100))
       || (d == left && (c->usrflags & 0x800)) || (d == right && (c->usrflags & 0x400)))
        return;

    byte intbtn = a_int(c->attributes[10]);

    if(intbtn)
    {
        if(c->usrflags & 0x1000)
        {
            int altcmb = a_int(c->attributes[2]);
            bool cant = ((type == cLOCKEDCHEST || type == cLOCKBLOCK) && !can_locked_use(c))
                        || ((type == cBOSSCHEST || type == cBOSSLOCKBLOCK) && !(game->lvlitems[cur_dlevel()] & liBOSSKEY));
            g_prompt_combo = (altcmb && cant) ? altcmb : a_int(c->attributes[1]);
            g_prompt_cset = a_int(c->attributes[12]);
            g_prompt_x = a_int(c->attributes[16]);
            g_prompt_y = a_int(c->attributes[17]);
        }

        if(!btn_peek(intbtn))
            return;

        btn_eat(intbtn);
    }
    else if(Link.getPushing() < 8 || Link.getPushing() % 8)
        return;

    const H h(foundlayer, ((fy >> 4) << 4) + (fx >> 4));

    if(type == cLOCKBLOCK || type == cBOSSLOCKBLOCK ? !trigger_lockblock(h, c) : !trigger_chest(h, c))
        return;

    if(intbtn && (c->usrflags & 0x1000))
        g_prompt_combo = 0;
}

struct BtnCtx
{
    int dir_flag;
    byte sign_input;
    PosInfo *cpos;
    bool found_trigger_dir, did_trigger;
    byte inputs_to_eat;
};

bool q30_trig_buttons(int d)
{
    if(!q30_active())
        return false;

    if(Link.getAction() == freeze)
        return false;

    int x = int(Link.getX()), y = int(Link.getY());
    g_prompt_combo = 0;

    if(Link.q30_hz() > (fix)0)
        return false;

    if(q30_new_chests() && !toogam)
    {
        check_chest(cCHEST, d, x, y);
        check_chest(cLOCKEDCHEST, d, x, y);
        check_chest(cBOSSCHEST, d, x, y);
    }

    if(q30_new_lockblocks() && !toogam)
    {
        check_chest(cLOCKBLOCK, d, x, y);
        check_chest(cBOSSLOCKBLOCK, d, x, y);
    }

    // (signs and buttons wait for a string that is to be dismissed; one that stays on the screen, with
    // qr_MSGDISAPPEAR off, stops nothing: upstream's checksigns)
    if(msg_active || (msg_onscreen && get_bit(quest_rules, qr_MSGDISAPPEAR)))
        return false;

    int bx, by, bx2, by2;
    push_points(d, x, y, bx, by, bx2, by2);

    int found = -1, found_lyr = 0, fx = -1, fy = -1, ffc = -1;

    if(bx >= 0 && by >= 0 && bx < 256 && by < 176)
    {
        const Q30Combo *c = q30_combo(MAPCOMBO(bx, by));

        if(combo_btn_target(c) && effect_at(bx, by, 0))
        {
            found = MAPCOMBO(bx, by);
            fx = bx;
            fy = by;
        }
    }

    if(bx2 >= 0 && by2 >= 0 && bx2 < 256 && by2 < 176)
    {
        const Q30Combo *c = q30_combo(MAPCOMBO(bx2, by2));

        if(combo_btn_target(c) && effect_at(bx2, by2, 0))
        {
            found = MAPCOMBO(bx2, by2);
            fx = bx2;
            fy = by2;
        }
    }

    if(!rule(qr30_OLD_FFC_FUNCTIONALITY))
    {
        for(int i = 0; i < tmpscr[0].ffc_count(); ++i)
        {
            if(!tmpscr[0].ffdata[i] || !(ffc_at(i, bx, by) || ffc_at(i, bx2, by2)))
                continue;

            if(combo_btn_target(q30_combo(tmpscr[0].ffdata[i])))
            {
                ffc = i;
                break;
            }
        }
    }

    if(found < 0 && ffc < 0)
    {
        for(int i = 5; i >= 0 && found < 0; --i)
        {
            for(int p = 0; p < 2 && found < 0; ++p)
            {
                int px = p ? bx2 : bx, py = p ? by2 : by;

                if(px < 0 || py < 0 || px > 255 || py > 175)
                    continue;

                int cid = MAPCOMBO2(i, px, py);
                const Q30Combo *c = q30_combo(cid);

                if(combo_btn_target(c) && effect_at(px, py, i + 1))
                {
                    found = cid;
                    found_lyr = i + 1;
                    fx = px;
                    fy = py;
                }
            }
        }
    }

    if(found < 0 && ffc < 0)
        return false;

    int cid = ffc >= 0 ? tmpscr[0].ffdata[ffc] : found;
    const Q30Combo *c = q30_combo(cid);
    byte sign_input = 0;
    bool didprompt = false;

    if(c && c->type == Q30C_SIGNPOST && !c->only_gentrig)
    {
        bool blocked = (d == up && (c->usrflags & 0x200)) || (d == down && (c->usrflags & 0x100))
                       || (d == left && (c->usrflags & 0x800)) || (d == right && (c->usrflags & 0x400));

        if(!blocked)
        {
            byte intbtn = a_int(c->attributes[10]);

            if(intbtn)
            {
                sign_input = btn_peek(intbtn) ? intbtn : 0;

                if(!sign_input)
                {
                    if(c->usrflags & 0x1000)
                    {
                        g_prompt_combo = a_int(c->attributes[1]);
                        g_prompt_cset = a_int(c->attributes[12]);
                        g_prompt_x = a_int(c->attributes[16]);
                        g_prompt_y = a_int(c->attributes[17]);
                        didprompt = true;
                    }
                }
                else
                {
                    btn_eat(sign_input);
                    trigger_sign(c);
                }
            }
            else if(Link.getPushing() >= 8 && !(Link.getPushing() % 8))
                trigger_sign(c);
        }
    }

    // generic button triggers
    {
        int dir_flag;

        switch(d)
        {
        case down: dir_flag = Q30TF_BTN_TOP; break;
        case up: dir_flag = Q30TF_BTN_BOTTOM; break;
        case right: dir_flag = Q30TF_BTN_LEFT; break;
        default: dir_flag = Q30TF_BTN_RIGHT; break;
        }

        H h = ffc >= 0 ? H(ffc) : H(found_lyr, ((fy >> 4) << 4) + (fx >> 4));
        PosInfo &cpos = h_info(h);
        bool found_trigger_dir = false, did_trigger = false;
        byte inputs_to_eat = 0;
        int base_cid = h_data(h);

        if(c)
        {
            for(size_t idx = 0; idx < c->triggers.size(); ++idx)
            {
                const Q30Trigger &t = c->triggers[idx];

                if(!t.flags.get(dir_flag))
                    continue;

                found_trigger_dir = true;

                if(ffc < 0 && cpos.t(idx).cooldown)
                    continue;

                if(!(t.triggerbtn && (btn_peek(t.triggerbtn) || (t.triggerbtn & sign_input))))
                    continue;

                did_trigger = true;
                const Q30TrigCause log_cause("Button press");
                bool success = do_trigger(h, idx);

                if(success || t.fail_msgstr)
                    inputs_to_eat |= t.triggerbtn;

                if(success && t.flags.get(Q30TF_CANCEL_TRIGGER))
                    break;

                if(h_data(h) != base_cid)
                    break;
            }
        }

        if(inputs_to_eat)
            btn_eat(inputs_to_eat);

        if(!found_trigger_dir || didprompt || did_trigger)
            return did_trigger;

        if(c->type == Q30C_BUTTONPROMPT)
        {
            g_prompt_combo = a_int(c->attributes[0]);
            g_prompt_cset = a_int(c->attributes[8]);
            g_prompt_x = a_int(c->attributes[16]);
            g_prompt_y = a_int(c->attributes[17]);
        }
        else
        {
            for(size_t idx = 0; idx < c->triggers.size(); ++idx)
            {
                if(ffc < 0 && cpos.t(idx).cooldown)
                    continue;

                const Q30Trigger &t = c->triggers[idx];
                bool hasitem = false;
                bool cond = conditions(h, idx, hasitem, false);
                word pcid = cond ? t.prompt_cid : t.fail_prompt_cid;
                byte pcs = cond ? t.prompt_cs : t.fail_prompt_cs;

                if(pcid)
                {
                    g_prompt_combo = pcid;
                    g_prompt_cset = pcs;
                    g_prompt_x = t.prompt_x;
                    g_prompt_y = t.prompt_y;
                    break;
                }
            }
        }
    }

    return false;
}

// upstream's HeroClass::prompt_draw: drawn over Link wherever he is drawn (sx, sy: his sprite's
// place, lifted by his Z), and lifted by his FakeZ too
void q30_draw_prompt(BITMAP *dest, int sx, int sy)
{
    if(!g_prompt_combo || !q30_active())
        return;

    overcombo(dest, sx + g_prompt_x, sy + g_prompt_y - Link.q30_fz_px(), g_prompt_combo, g_prompt_cset);
}

// ---- item and enemy states, misc hooks ----------------------------------------------

static std::map<long, int> g_item_exstate, g_enemy_exstate;

void q30_note_item_exstate(long uid, int exstate) { g_item_exstate[uid] = exstate; }
void q30_note_enemy_exstate(long uid, int exstate) { g_enemy_exstate[uid] = exstate; }

int q30_item_exstate(long uid)
{
    std::map<long, int>::const_iterator it = g_item_exstate.find(uid);
    return it == g_item_exstate.end() ? -1 : it->second;
}

int q30_enemy_exstate(long uid)
{
    std::map<long, int>::const_iterator it = g_enemy_exstate.find(uid);
    return it == g_enemy_exstate.end() ? -1 : it->second;
}

void q30_item_collected(long uid)
{
    std::map<long, int>::iterator it = g_item_exstate.find(uid);

    if(it == g_item_exstate.end())
        return;

    if(it->second >= 0)
    {
        states_setup();
        (states_mark(), g_xstates[cur_mi()]) |= (1u << it->second);
        states_flush();
    }

    g_item_exstate.erase(it);
}

void q30_enemy_killed(long uid)
{
    std::map<long, int>::iterator it = g_enemy_exstate.find(uid);

    if(it == g_enemy_exstate.end())
        return;

    if(it->second >= 0)
    {
        states_setup();
        (states_mark(), g_xstates[cur_mi()]) |= (1u << it->second);
        states_flush();
    }

    g_enemy_exstate.erase(it);
}

static void (*g_music_player)(long) = NULL;

void q30_play_quest_music(long id)
{
    // 3.0's advanced music objects belong to the audio code; the dmap's music otherwise
    if(g_music_player)
        g_music_player(id);
    else if(id > 0)
        playLevelMusic();
}

static void (*g_genscr_runner)(word) = NULL;

void q30_set_generic_script_runner(void (*fn)(word)) { g_genscr_runner = fn; }
void q30_set_music_player(void (*fn)(long)) { g_music_player = fn; }

void q30_run_generic_script(word id)
{
    if(g_genscr_runner)
        g_genscr_runner(id);
}

// ---- ice ---------------------------------------------------------------------------

static int g_script_ice = 0, g_ice_combo = 0, g_sliding = 0, g_ice_entry = 0, g_ice_mentry = 0;
static double g_ice_vx = 0, g_ice_vy = 0;

static bool icy_player(int cid)
{
    const Q30Combo *c = q30_combo(cid);
    return c && c->type == Q30C_ICY && (c->usrflags & 0x2);
}

static bool icy_block(int cid)
{
    const Q30Combo *c = q30_combo(cid);
    return c && c->type == Q30C_ICY && (c->usrflags & 0x1);
}

static int get_icy(int x, int y, bool (*icy)(int) = icy_player)
{
    if(x < 0 || y < 0 || x > 255 || y > 175 || q30_has_bridge_above(x, y, 2))
        return 0;

    int c = MAPCOMBO2(1, x, y);

    if(icy(c))
        return c;

    if(q30_has_bridge_at(x, y, 2))
        return 0;

    c = MAPCOMBO2(0, x, y);

    if(icy(c))
        return c;

    if(q30_has_bridge_at(x, y, 1))
        return 0;

    c = MAPCOMBO(x, y);
    return icy(c) ? c : 0;
}

// the ice there that slides push blocks (upstream's get_icy with ICY_BLOCK), or 0
int q30_icy_block_at(int x, int y)
{
    return get_icy(x, y, icy_block);
}

static void clear_ice()
{
    g_ice_vx = g_ice_vy = 0;
    g_sliding = g_ice_entry = g_ice_mentry = g_ice_combo = 0;
}

static double clamp_abs(double v, double cap)
{
    return v > cap ? cap : (v < -cap ? -cap : v);
}

void q30_force_ice(long combo)
{
    g_script_ice = (int)combo;
}

void q30_force_ice_velocity(bool setx, long vx, bool sety, long vy)
{
    int ic = g_script_ice ? (icy_player(g_script_ice) ? g_script_ice : 0) : g_ice_combo;
    const Q30Combo *c = ic ? q30_combo(ic) : NULL;

    if(!c)
        return;

    if(g_script_ice && !g_sliding)
    {
        g_sliding = 1;
        g_ice_vx = g_ice_vy = 0;
        g_ice_entry = g_ice_mentry = a_int(c->attributes[9]);
    }

    double cap = zc_max(0.0001, fabs(c->attributes[2] / 10000.0));

    if(setx)
        g_ice_vx = clamp_abs(vx / 10000.0, cap);

    if(sety)
        g_ice_vy = clamp_abs(vy / 10000.0, cap);
}

// A solid FFC with a damage combo has pushed Link (upstream's ffcdata::doContactDamage)
void q30_ffc_push_damage(int, int cid)
{
    const Q30Combo *c = q30_combo(cid);

    if(c && combo_class_buf[c->type].modify_hp_amount < 0)
        Link.q30_trigger_damage(cid);
}

bool q30_ice_sliding()
{
    return g_sliding != 0;
}

// upstream's zfix product: four decimals, the rest cut off
static double ice_mul(double a, double b)
{
    const double v = a * b * 10000;
    return (v < 0 ? ceil(v - 1e-6) : floor(v + 1e-6)) / 10000;
}

// a frame's push of the slide's speed v in the air, a hundredth of his step od (0 then: he may slow down)
static void ice_air_push(double &v, double &od)
{
    const double accel = ice_mul(fabs(od), 0.01);

    if(!accel)
        return;

    const int s = od < 0 ? -1 : 1;

    if((v + s * accel - od) * s <= 0)
        v += s * accel;
    else if((v - od) * s < 0)
        v = od;
    else
        od = 0;
}

static void ice_slow(double &v, double od, double decel)
{
    if(!v)
        return;

    if(!od && fabs(v) < decel)
        v = 0;
    else if(v > 0 && od <= 0)
        v -= decel;
    else if(v < 0 && od >= 0)
        v += decel;
}

static double ice_grid(double v) { return floor(v * 10000 + 0.5) / 10000; }

// upstream's newmove_slide and handle_slide (qr_NEW_HERO_MOVEMENT2's walk; no other slides): on icy floor
// Link's step of this frame, 0 and 0 with no way held, becomes the slide's. False: he isn't on ice.
bool q30_ice_slide(double &dx, double &dy, double walk_step)
{
    if(!q30_active())
        return false;

    // (upstream's zfix look-ups: the nearest pixel)
    const int x = (int)floor(double(Link.x) + 0.5), y = (int)floor(double(Link.y) + 0.5);
    const bool high = Link.z > 0 || Link.fakez > 0;
    // (qr_BROKEN_ICY_FLOOR_SIDEVIEW off: in sideview the ice is what he stands on)
    const bool below = q30_sideview_gravity(tmpscr) && !q30_version_rule(449);
    int ic = g_ice_combo;

    if(!high && !(below && !Link.q30_is_standing()))    // (in the air he goes on as he was)
    {
        const int sens = 2;
        const bool big = get_bit(quest_rules, qr_LTTPCOLLISION) != 0;
        const int ty = y + (big ? 0 : 8);
        const int xs[5] = {x + 7, x + sens, x + sens, x + 15 - sens, x + 15 - sens};
        const int ys[5] = {y + (big ? 8 : 12), ty + sens, y + 15 - sens, ty + sens, y + 15 - sens};
        ic = 0;

        if(below)
        {
            ic = get_icy(x + sens, y + 16);

            if(!ic)
                ic = get_icy(x + 15 - sens, y + 16);
        }
        else
            for(int q = 0; q < 5 && !ic; ++q)
                ic = get_icy(xs[q], ys[q]);

        g_ice_combo = ic;
    }

    if(g_script_ice)
        ic = icy_player(g_script_ice) ? g_script_ice : 0;

    const Q30Combo *c = ic ? q30_combo(ic) : NULL;

    if(!c)
    {
        clear_ice();
        return false;
    }

    double odx = dx, ody = dy;

    if(g_sliding == 2 && !high)     // landed from sliding on in the air
    {
        if((g_ice_vx + odx) * g_ice_vx <= 0)
            g_ice_vx = 0;

        if((g_ice_vy + ody) * g_ice_vy <= 0)
            g_ice_vy = 0;

        g_sliding = 1;
    }

    if(!g_sliding)      // just on the ice
    {
        if(high)
            return true;

        g_sliding = 1;
        const double start = ice_mul(c->attributes[8] / 10000.0, 0.01);
        g_ice_vx = ice_mul(dx, start);
        g_ice_vy = ice_mul(dy, start);
        g_ice_entry = g_ice_mentry = a_int(c->attributes[9]);
    }
    else
    {
        if(high)
            g_sliding = 2;

        const double accel = zc_max(0.0001, c->attributes[0] / 10000.0);
        double decel = zc_max(0.0001, c->attributes[1] / 10000.0);

        if(g_ice_entry && --g_ice_entry)
        {
            double perc = ice_mul((double)g_ice_entry / g_ice_mentry, 1);
            perc = ice_mul(perc, perc);
            decel = ice_mul(perc, ice_mul(walk_step, 0.5)) + ice_mul(1 - perc, decel);
        }

        if(high)
        {
            ice_air_push(g_ice_vx, odx);
            ice_air_push(g_ice_vy, ody);
            decel = q30_init_air_drag() / 10000.0;
        }
        else
        {
            g_ice_vx += odx > 0 ? accel : odx < 0 ? -accel : 0;
            g_ice_vy += ody > 0 ? accel : ody < 0 ? -accel : 0;
        }

        if(decel > 0)
        {
            ice_slow(g_ice_vx, odx, decel);
            ice_slow(g_ice_vy, ody, decel);
        }
    }

    const double cap = zc_max(0.0001, fabs(c->attributes[2] / 10000.0));
    dx = g_ice_vx = ice_grid(clamp_abs(g_ice_vx, cap));
    dy = g_ice_vy = ice_grid(clamp_abs(g_ice_vy, cap));

    if(!dx && !dy)
        g_ice_entry = 0;

    return true;
}

void q30_ice_stop()
{
    clear_ice();
}

// ---- tint and gravity set by triggers -----------------------------------------------

static bool g_tinted = false;
static PALETTE g_tint_backup;
static int g_tint_add[3] = {0, 0, 0};

static void apply_tint()
{
    for(int i = 0; i <= 0xEF; ++i)
    {
        RAMpal[i].r = (byte)zc_max(0, zc_min(63, RAMpal[i].r + g_tint_add[0] / 4));
        RAMpal[i].g = (byte)zc_max(0, zc_min(63, RAMpal[i].g + g_tint_add[1] / 4));
        RAMpal[i].b = (byte)zc_max(0, zc_min(63, RAMpal[i].b + g_tint_add[2] / 4));
    }

    refreshpal = true;
}

void q30_tint(int r, int g, int b)
{
    if(g_tinted)
        memcpy(RAMpal, g_tint_backup, sizeof(PALETTE));
    else
    {
        memcpy(g_tint_backup, RAMpal, sizeof(PALETTE));
        g_tint_add[0] = g_tint_add[1] = g_tint_add[2] = 0;
    }

    g_tint_add[0] += r;
    g_tint_add[1] += g;
    g_tint_add[2] += b;
    g_tinted = true;
    apply_tint();
}

void q30_tint_clear()
{
    if(!g_tinted)
        return;

    memcpy(RAMpal, g_tint_backup, sizeof(PALETTE));
    g_tinted = false;
    refreshpal = true;
}

static void reapply_tint()
{
    if(!g_tinted)
        return;

    // the new screen's palette replaced what was tinted
    memcpy(g_tint_backup, RAMpal, sizeof(PALETTE));
    apply_tint();
}

static bool g_grav_set = false;
static int g_grav = 0, g_termv = 0;

void q30_set_gravity(long gravity, long terminal)
{
    g_grav_set = true;
    g_grav = (int)(gravity / 100);
    g_termv = (int)(terminal / 100);
}

void q30_revert_gravity()
{
    g_grav_set = false;
}

bool q30_custom_gravity(int index, bool screen_grav, int dmap, long &gravity, long &terminal_v);  // q30_scripts_data.h

// upstream's sprite::get_gravity / get_terminalv (in 1/100 px a frame): a trigger's, else the screen's or
// the DMap's own gravity, else the init data's
int q30_link_gravity()
{
    long g, t;

    if(!q30_active())
        return (int)zinit.gravity;
    if(g_grav_set)
        return g_grav;
    if(q30_custom_gravity(currmap * MAPSCRS + currscr, (tmpscr->flags10 & Q30_FLAGS10_GRAVITY) != 0, currdmap, g, t))
        return (int)(g / 100);
    return (int)zinit.gravity;
}

int q30_link_terminalv()
{
    long g, t;

    if(!q30_active())
        return (int)zinit.terminalv;
    if(g_grav_set)
        return g_termv;
    if(q30_custom_gravity(currmap * MAPSCRS + currscr, (tmpscr->flags10 & Q30_FLAGS10_GRAVITY) != 0, currdmap, g, t))
        return (int)(t / 100);
    return (int)zinit.terminalv;
}

// the gravity and terminal velocity here for what has none of its own (upstream's sprite::get_gravity)
void q30_gravity_here(int &gravity, int &terminalv)
{
    long g, t;
    const bool own = q30_custom_gravity(currmap * MAPSCRS + currscr, (tmpscr->flags10 & Q30_FLAGS10_GRAVITY) != 0, currdmap, g, t);
    gravity = own ? (int)(g / 100) : (int)zinit.gravity;
    terminalv = abs(own ? (int)(t / 100) : (int)zinit.terminalv);
}

static void reset_screen_effects()
{
    g_grav_set = false;
    g_script_ice = 0;
    clear_ice();
    reapply_tint();
}

// ---- new mirrors and push blocks ----------------------------------------------------

int q30_mirror_type(int cid)
{
    const Q30Combo *c = q30_combo(cid);
    return (c && c->type == Q30C_MIRRORNEW) ? (int)Q30C_MIRRORNEW : (int)combobuf[cid].type;
}

// upstream's check_mirror_type, and the mirror's attribute 1: the weapons it turns, 0 for all
static bool mirror_turns(int cid, long kinds, bool prisms)
{
    switch(q30_mirror_type(cid))
    {
    case cMIRROR: case cMIRRORSLASH: case cMIRRORBACKSLASH: case Q30C_MIRRORNEW:
        break;

    case cMAGICPRISM: case cMAGICPRISM4:
        if(!prisms)
            return false;
        break;

    default:
        return false;
    }

    const Q30Combo *c = q30_combo(cid);
    return !c || !c->attributes[0] || (c->attributes[0] & kinds) != 0;
}

// The mirror or prism combo at a point, on every layer with qr_MIRROR_PRISM_LAYERS.
int q30_mirror_combo(int x, int y, long kinds, bool prisms)
{
    int cid = 0;   // past the edge of a scrolling region's screen: the combo on the screen there
    const bool out = x < 0 || y < 0 || x > 255 || y > 175;

    if(!out)
        cid = MAPCOMBO(x, y);
    else if(!q30_region_combo_past(x, y, &cid))
        return -1;

    if(mirror_turns(cid, kinds, prisms))
        return cid;

    if(out || !q30_quest_rule(419))
        return -1;

    for(int ly = 0; ly < 6; ++ly)
    {
        cid = MAPCOMBO2(ly, x, y);

        if(mirror_turns(cid, kinds, prisms))
            return cid;
    }

    return -1;
}

// qr_MIRROR_PRISM_FFCS: the same for the screen's FFCs. skip: the one that turned the weapon last.
int q30_mirror_ffc(int x, int y, long kinds, bool prisms, int skip, bool *skipped)
{
    for(int i = 0; i < tmpscr[0].ffc_count(); ++i)
    {
        if(!tmpscr[0].ffdata[i] || !ffc_at(i, x, y))
            continue;

        if(i == skip)
            *skipped = true;
        else if(mirror_turns(tmpscr[0].ffdata[i], kinds, prisms))
            return i;
    }

    return -1;
}

int q30_mirror_newdir(int cid, int dir)
{
    // (upstream's NORMAL_DIR: 8-15 are the eight directions clockwise from up)
    static const byte normal[16] = { up, down, left, right, l_up, r_up, l_down, r_down,
                                     up, r_up, right, r_down, down, l_down, left, l_up };
    const Q30Combo *c = q30_combo(cid);

    if(!c || dir < 0 || dir > 15)
        return -1;

    const int newdir = a_int(c->attributes[8 + normal[dir]]) & 0xFF;
    return newdir > 7 ? -1 : newdir;
}

// ---- the moving push block (zc_sprite.cpp) ----------------------------------------
// Its position's times pushed and trigger timers go with it, as upstream's blockinfo.

// how often the block at this position was pushed in direction d (d < 0: in all four)
int q30_block_pushes(int layer, int pos, int d)
{
    const byte *n = h_info(H(layer, pos)).pushes;
    return d < 0 ? n[0] + n[1] + n[2] + n[3] : n[d & 3];
}

// It leaves its position. generic: a "Push Block (Generic)" combo, whose pushes count (cancel: one the
// other way is taken back first). Without qr_BROKEN_PUSHBLOCK_TRIGGER_GROUPS any block's info goes with it.
void q30_block_info_take(int layer, int pos, int d, bool generic, bool cancel)
{
    g_block_info.clear();

    if(!generic && q30_version_rule(580))
        return;

    PosInfo &from = h_info(H(layer, pos));
    g_block_info = from;
    from.clear();

    if(generic && d >= 0 && d < 4)
    {
        byte *n = g_block_info.pushes;

        if(cancel && n[d ^ 1])
            --n[d ^ 1];
        else
            ++n[d];
    }
}

// It comes to rest there as the combo it was.
void q30_block_info_put(int layer, int pos)
{
    if(g_block_info.data >= 0)
        h_info(H(layer, pos)) = g_block_info;
}

void q30_block_info_drop()
{
    g_block_info.clear();
}

// Block (Same Layer)-> and Block (Any Layer)->, run on what is there before the block is put down
void q30_trig_block_lands(int layer, int pos)
{
    execute(H(layer, pos), cond_flag, (void *)(intptr_t)Q30TF_BLOCK_TRIGGER_SAME_LAYER);

    for(int lyr = 0; lyr < POSLAYERS; ++lyr)
        if(h_scr(H(lyr, pos)))
            execute(H(lyr, pos), cond_flag, (void *)(intptr_t)Q30TF_BLOCK_TRIGGER_ANY_LAYER);
}

// Pushed->, run where it stopped once it is there
void q30_trig_block_pushed(int layer, int pos)
{
    execute(H(layer, pos), cond_flag, (void *)(intptr_t)Q30TF_PUSHEDTRIG);
}

// ---- light beams ------------------------------------------------------------------

namespace
{

const int BEAM_SOLID = -1;
const word SP_VISITED = 0x1, SP_MASK = 0x1F;
const int BEAM_AGE_LIMIT = 512;
const long BEAM_STEP_LIMIT = 200000;     // a bad map can't hang the game

struct BeamCell
{
    int type;
    bool blocks;
    int mirror[4];
};

// (a 3.0 scrolling region: the beams' world is the whole region, as upstream's beam_world: its
// cells by rpos, g_bw by g_bh combos across; one screen elsewhere)
std::vector<BeamCell> g_beam_cells;
std::vector<dword> g_beam_trig;
int g_bw = 16, g_bh = 11;
int g_beam_hero_x = 0, g_beam_hero_y = 0;   // Link in region pixels
bool g_beam_view = false;                   // the picture is drawn as the camera showed it
std::map<int, std::vector<word> > g_beam_grids;
long g_beam_steps = 0;
bool g_beam_present = false;
BITMAP *g_beam_bmp = NULL;
int g_beam_hero_pos = -1, g_beam_hero_dir = 0;
bool g_beam_hero_blocks = false, g_beam_hero_reflects = false;

inline int beam_rpos(int x, int y) { return ((y / 11) * (g_bw / 16) + x / 16) * 176 + (y % 11) * 16 + x % 16; }
inline void beam_xy(int rpos, int &x, int &y) { const int i = rpos / 176, p = rpos % 176; x = (i % (g_bw / 16)) * 16 + (p & 15); y = (i / (g_bw / 16)) * 11 + (p >> 4); }
inline int beam_px(int rpos, bool horiz) { int x, y; beam_xy(rpos, x, y); return (horiz ? x : y) * 16; }

// a layer (0 the screen, 1-6 its layers) of the region's screen at index si (its rpos start at
// si * 176); NULL for a layer it lacks
const mapscr *beam_layer(int si, int lyr)
{
    int pos;
    bool current;
    const mapscr *m = q30_region_rpos_screen(si * 176, lyr, &pos, &current);

    if(current)
        m = lyr ? &tmpscr2[lyr - 1] : &tmpscr[0];

    return (!m || (lyr && !m->valid) || m->data.size() < 176) ? NULL : m;
}

inline word sp_flag(int d) { return (word)(0x2 << d); }
inline word sp_goflag(int d) { return (word)(0x20 << d); }

dword beam_flag(unsigned idx)
{
    return idx ? (dword)1 << (idx - 1) : ~(dword)0;
}

bool beam_turn(const BeamCell &cell, int &d)
{
    switch(cell.type)
    {
    case Q30C_LIGHTTARGET:
        if(cell.blocks)
            return false;

        if(q30_version_rule(428))   // qr_BROKEN_LIGHTBEAM_HITBOX: a target the light goes through turns it back
            d ^= 1;

        break;

    case cMIRROR:
        d ^= 1;
        break;

    case cMIRRORSLASH:
        switch(d)
        {
        case up: d = right; break;
        case right: d = up; break;
        case down: d = left; break;
        case left: d = down; break;
        }

        break;

    case cMIRRORBACKSLASH:
        switch(d)
        {
        case up: d = left; break;
        case left: d = up; break;
        case down: d = right; break;
        case right: d = down; break;
        }

        break;

    case Q30C_MIRRORNEW:
    {
        int nd = cell.mirror[d];

        if(nd < 0 || nd > 7)
            return false;

        if(nd <= 3)
            d = nd;

        break;
    }
    }

    return true;
}

void beam_run(std::vector<word> &grid, int age, int d, int pos, unsigned set)
{
    if(d < 0 || d > 3)
        return;

    dword flag = beam_flag(set);
    bool do_age = true;

    while(++g_beam_steps < BEAM_STEP_LIMIT)
    {
        int x, y;
        beam_xy(pos, x, y);

        if((grid[pos] & sp_goflag(d)) == sp_goflag(d))
            return;

        grid[pos] |= sp_goflag(d);

        if((grid[pos] & sp_flag(d)) != sp_flag(d))
        {
            grid[pos] |= sp_flag(d);
            g_beam_trig[pos] |= flag;
            do_age = false;
            age = 0;
        }

        switch(d)
        {
        case up: --y; break;
        case down: ++y; break;
        case left: --x; break;
        case right: ++x; break;
        }

        if(x < 0 || x >= g_bw || y < 0 || y >= g_bh)
            return;

        pos = beam_rpos(x, y);
        const BeamCell &cell = g_beam_cells[pos];

        if(cell.type == BEAM_SOLID || cell.type == cBLOCKALL)
            return;

        if(pos == g_beam_hero_pos && g_beam_hero_blocks && d == (g_beam_hero_dir ^ 1))
            return;

        word opp = sp_flag(d ^ 1);

        if((grid[pos] & opp) != opp)
        {
            grid[pos] |= opp;
            g_beam_trig[pos] |= flag;
            do_age = false;
            age = 0;
        }

        if(do_age)
        {
            if(++age > BEAM_AGE_LIMIT)
                return;
        }
        else
            do_age = true;

        if(pos == g_beam_hero_pos && g_beam_hero_reflects)
            d = g_beam_hero_dir;
        else if(cell.type == cMAGICPRISM || cell.type == cMAGICPRISM4)
        {
            for(int nd = 0; nd < 4; ++nd)
            {
                if(cell.type == cMAGICPRISM && nd == (d ^ 1))
                    continue;

                beam_run(grid, age, nd, pos, set);
            }

            return;
        }
        else if(!beam_turn(cell, d))
            return;
    }
}

// An ffc's beam moves in steps of 16 from wherever the ffc is, so its spots are keyed
// by pixel position; upstream's lattice holds the same data.
long ff_key(int x, int y)
{
    return ((long)(y + 1000) << 16) | (long)(x + 1000);
}

int ff_cell(int x, int y)
{
    int cx = x < 0 ? 0 : (x > g_bw * 16 - 1 ? g_bw * 16 - 1 : x), cy = y < 0 ? 0 : (y > g_bh * 16 - 1 ? g_bh * 16 - 1 : y);
    return beam_rpos(cx >> 4, cy >> 4);
}

bool ff_valid(int x, int y)
{
    return x + 16 >= 0 && x - 16 < g_bw * 16 && y + 16 >= 0 && y - 16 < g_bh * 16;
}

bool ff_hits_hero(int x, int y, int wid)
{
    int bx = x - wid / 2, by = y - wid / 2;
    int hx = g_beam_hero_x, hy = g_beam_hero_y;
    return hx + 15 >= bx && hx < bx + wid && hy + 15 >= by && hy < by + wid;
}

std::map<int, std::map<long, word> > g_ffbeams;

void ff_beam_run(std::map<long, word> &spots, int age, int d, int x, int y, unsigned set, int wid)
{
    if(d < 0 || d > 3)
        return;

    dword flag = beam_flag(set);
    bool do_age = true;

    while(ff_valid(x, y) && ++g_beam_steps < BEAM_STEP_LIMIT)
    {
        word &spot = spots[ff_key(x, y)];

        if((spot & sp_goflag(d)) == sp_goflag(d))
            return;

        spot |= sp_goflag(d);

        if((spot & sp_flag(d)) != sp_flag(d))
        {
            spot |= sp_flag(d);
            g_beam_trig[ff_cell(x, y)] |= flag;
            do_age = false;
            age = 0;
        }

        switch(d)
        {
        case up: y -= 16; break;
        case down: y += 16; break;
        case left: x -= 16; break;
        case right: x += 16; break;
        }

        int pos = ff_cell(x, y);
        const BeamCell &cell = g_beam_cells[pos];

        if(cell.type == BEAM_SOLID || cell.type == cBLOCKALL)
            return;

        if(cell.type == Q30C_MIRRORNEW && (cell.mirror[d] < 0 || cell.mirror[d] > 7))
            return;

        bool hit_hero = g_beam_hero_pos >= 0 && ff_hits_hero(x, y, wid);

        if(g_beam_hero_blocks && d == (g_beam_hero_dir ^ 1) && hit_hero)
            return;

        word &entered = spots[ff_key(x, y)];
        word opp = sp_flag(d ^ 1);

        if((entered & opp) != opp)
        {
            entered |= opp;
            g_beam_trig[pos] |= flag;
            do_age = false;
            age = 0;
        }

        if(!ff_valid(x, y))
            return;

        if(do_age)
        {
            if(++age > BEAM_AGE_LIMIT)
                return;
        }
        else
            do_age = true;

        if(g_beam_hero_reflects && hit_hero)
            d = g_beam_hero_dir;
        else if(cell.type == cMAGICPRISM || cell.type == cMAGICPRISM4)
        {
            for(int nd = 0; nd < 4; ++nd)
            {
                if(cell.type == cMAGICPRISM && nd == (d ^ 1))
                    continue;

                ff_beam_run(spots, age, nd, x, y, set, wid);
            }

            return;
        }
        else if(!beam_turn(cell, d))
            return;
    }
}

int beam_id(const Q30Combo *c)
{
    if(c->usrflags & 0x1)
        return zc_max(0, a_int(c->attributes[0])) | ((a_int(c->attributes[9]) % 12) << 24);

    int id = -((a_int(c->attributes[11]) << 16) | (a_int(c->attributes[10]) << 8) | a_int(c->attributes[9]));
    return id ? id : (1 << 24);
}

void beam_launch(const Q30Combo *c, int pos)
{
    int d = a_int(c->attributes[8]);
    unsigned set = a_int(c->attributes[12]);

    if(d < 0)
        d = 0;
    else if(d > 255)
        d = 255;

    std::vector<word> &grid = g_beam_grids[beam_id(c)];

    if(grid.empty())
        grid.resize(g_beam_trig.size(), 0);

    if(d > 3)
    {
        grid[pos] |= SP_VISITED;
        g_beam_trig[pos] |= beam_flag(set);
    }

    if(g_beam_hero_reflects && pos == g_beam_hero_pos)
        d = g_beam_hero_dir;

    beam_run(grid, 0, d, pos, set);
}

int beam_offs(word val)
{
    static const int table[16] = {0, 1, 2, 9, 3, 5, 7, 14, 4, 6, 8, 13, 10, 12, 11, 15};
    int dirs = (val & SP_MASK) >> 1;

    if(!dirs)
        return val ? 0 : -1;

    return table[dirs];
}

void beam_draw_cell(BITMAP *b, int x, int y, word val, int id)
{
    int offs = beam_offs(val);

    if(offs < 0)
        return;

    // As upstream's generate_beam_bitmap and its masked blit: the cell's picture is made apart
    // and put on masked, so its colour 0 leaves another beam's cell under it alone.
    static BITMAP *cell = NULL;

    if(!cell)
        cell = create_bitmap_ex(8, 16, 16);

    clear_bitmap(cell);

    if(id > 0 && id != (1 << 24))
        puttile16(cell, (id & 0xFFFFFF) + offs, 0, 0, (id >> 24) & 15, 0);
    else
    {
        int cid = (id == (1 << 24)) ? 0 : -id;
        const int colors[3] = {(cid >> 16) & 0xFF, (cid >> 8) & 0xFF, cid & 0xFF};  // outer, middle, inner
        const int half[3] = {4, 2, 1};
        const int rad[3] = {offs ? 3 : 7, offs ? 1 : 5, offs ? 0 : 3};

        // the hub: four circles about the cell's middle four pixels (round, not a square)
        for(int q = 0; q < 3; ++q)
            for(int k = 0; k < 4; ++k)
                circlefill(cell, 8 - (k & 1), 8 - (k >> 1), rad[q], colors[q]);

        // then the arms over it, each colour in turn
        int dirs = offs ? (val & SP_MASK) >> 1 : 0;

        for(int q = 0; q < 3; ++q)
        {
            int h = half[q];

            if(dirs & 1)
                rectfill(cell, 8 - h, 0, 7 + h, 7, colors[q]);

            if(dirs & 2)
                rectfill(cell, 8 - h, 8, 7 + h, 15, colors[q]);

            if(dirs & 4)
                rectfill(cell, 0, 8 - h, 7, 7 + h, colors[q]);

            if(dirs & 8)
                rectfill(cell, 8, 8 - h, 15, 7 + h, colors[q]);
        }
    }

    masked_blit(cell, b, 0, 0, x, y, 16, 16);
}

bool cond_light(const Q30Trigger &t, size_t, void *ctx)
{
    bool lit = (g_beam_trig[*(int *)ctx] & beam_flag(t.triglbeam)) != 0;
    return t.flags.get(lit ? Q30TF_LIGHTON : Q30TF_LIGHTOFF);
}

} // namespace

// whether a screen (a region's other screen, its slot) has light targets or Light-> triggers
bool q30_light_screen_work(const mapscr *m, const mapscr *layers)
{
    auto works = [](int cid) -> bool
    {
        const Q30Combo *c = q30_combo(cid);

        for(size_t q = 0; c && q < c->triggers.size(); ++q)
            if(c->triggers[q].flags.get(Q30TF_LIGHTON) || c->triggers[q].flags.get(Q30TF_LIGHTOFF))
                return true;

        return c && c->type == Q30C_LIGHTTARGET;
    };

    for(int lyr = 0; lyr <= 6; ++lyr)
    {
        const mapscr *s = lyr ? &layers[lyr - 1] : m;

        if(lyr && (!s->valid || s->data.empty()))
            continue;

        for(int pos = 0; pos < 176 && pos < (int)s->data.size(); ++pos)
            if(works(s->data[pos]))
                return true;
    }

    for(int i = 0; i < m->ffc_count(); ++i)
        if(m->ffdata[i] && !(m->ffflags[i] & ffCHANGER) && works(m->ffdata[i]))
            return true;

    return false;
}

static void light_targets(int);
static void light_secrets(int);
static bool g_lt_had = false, g_lt_all = true;     // a target anywhere; every one lit
static std::set<int> g_lt_screens;                  // screens with targets, not solved yet

// Once per frame: builds the beams and fires light targets and Light-> triggers.
void q30_light_update()
{
    if(!q30_active() || tmpscr[0].data.empty())
        return;

    bool any_spot = false, any_light_use = false;
    const int nrpos = q30_region_num_rpos(), nscr = nrpos / 176;
    g_bw = q30_region_screens_wide() * 16;
    g_bh = q30_region_screens_high() * 11;
    g_beam_trig.assign(nrpos, 0);
    g_beam_cells.assign(nrpos, BeamCell());
    g_beam_grids.clear();
    g_ffbeams.clear();
    g_beam_steps = 0;

    for(int si = 0; si < nscr; ++si)    // (each screen of a 3.0 scrolling region: pos is an rpos)
    {
        bool seen[176];
        memset(seen, 0, sizeof(seen));

        for(int lyr = 6; lyr >= 0; --lyr)
        {
            const mapscr *m = beam_layer(si, lyr);

            for(int pos = si * 176; m && pos < si * 176 + 176; ++pos)
            {
                int cid = m->data[pos % 176];
                const Q30Combo *c = q30_combo(cid);

                if(c && (c->type == Q30C_SPOTLIGHT || c->type == Q30C_LIGHTTARGET))
                    any_light_use = true;

                for(size_t q = 0; c && q < c->triggers.size(); ++q)
                    if(c->triggers[q].flags.get(Q30TF_LIGHTON) || c->triggers[q].flags.get(Q30TF_LIGHTOFF))
                        any_light_use = true;

                if(seen[pos % 176])
                    continue;

                int t = q30_combo_type(cid);
                BeamCell &cell = g_beam_cells[pos];
                bool found = false;
                long mask = c ? c->attributes[0] : 0;

                switch(t)
                {
                case cMIRROR: case cMIRRORSLASH: case cMIRRORBACKSLASH: case cMAGICPRISM: case cMAGICPRISM4:
                    if(!mask || (mask & 0x200))
                    {
                        cell.type = t;
                        found = true;
                    }

                    break;

                case cBLOCKALL:
                    cell.type = t;
                    found = true;
                    break;

                case Q30C_LIGHTTARGET:
                    cell.type = t;
                    cell.blocks = c && (c->usrflags & 0x4);
                    found = true;
                    break;

                case Q30C_MIRRORNEW:
                    if(c && (!mask || (mask & 0x200)))
                    {
                        cell.type = t;

                        for(int d = 0; d < 4; ++d)
                            cell.mirror[d] = a_int(c->attributes[8 + d]);

                        found = true;
                    }

                    break;

                case Q30C_GLASS:
                    found = true;
                    break;

                case Q30C_SPOTLIGHT:
                    any_spot = true;
                    break;
                }

                if(found)
                    seen[pos % 176] = true;
                else if(lyr < 3 && (walk_byte(cid) & 0xF))
                    cell.type = BEAM_SOLID;
            }
        }
    }

    // solid FFCs stop the beams too (upstream's solid objects, qr_SPOTLIGHT_IGNR_SOLIDOBJ off)
    if(!q30_version_rule(427))
        for(int si = 0; si < nscr; ++si)
        for(const mapscr *f = q30_region_ffc_table(q30_region_index_screen(si)); f; f = NULL)
        for(int i = 0; i < f->ffc_count(); ++i)
        {
            if(!q30_ffc_solid(*f, i))
                continue;

            int sx, sy;
            q30_region_screen_pixels(q30_region_index_screen(si), &sx, &sy);
            sx += int(f->ffx[i] / 10000);
            sy += int(f->ffy[i] / 10000);
            const int ex = sx + (f->ffwidth[i] & 63), ey = sy + (f->ffheight[i] & 63);

            for(int cy = zc_max(0, sy) >> 4; cy <= (ey >> 4) && cy < g_bh; ++cy)
                for(int cx = zc_max(0, sx) >> 4; cx <= (ex >> 4) && cx < g_bw; ++cx)
                {
                    BeamCell &cell = g_beam_cells[beam_rpos(cx, cy)];

                    if(!cell.type)
                        cell.type = BEAM_SOLID;
                }
        }

    // and so does the moving push block, unless qr_MOVINGBLOCK_FAKE_SOLID
    if(blockmoving && !q30_version_rule(427))
        for(int pos = 0; pos < nrpos; ++pos)
            if(!g_beam_cells[pos].type && q30_moving_block_solid(beam_px(pos, true) - q30_region_offset_x(),
                                                                 beam_px(pos, false) - q30_region_offset_y(), 16, 16))
                g_beam_cells[pos].type = BEAM_SOLID;

    for(int si = 0; si < nscr; ++si)    // (every screen's FFCs in a 3.0 scrolling region)
    for(const mapscr *f = q30_region_ffc_table(q30_region_index_screen(si)); f; f = NULL)
    for(int i = 0; i < f->ffc_count(); ++i)
    {
        if(f->ffflags[i] & (ffCHANGER | ffETHEREAL))
            continue;

        const Q30Combo *c = q30_combo(f->ffdata[i]);

        if(c && c->type == Q30C_SPOTLIGHT && (c->usrflags & 0x2))
            any_spot = true;

        if(c && !c->triggers.empty())
            any_light_use = true;
    }

    if(!any_spot && !any_light_use)
    {
        g_beam_present = false;
        return;
    }

    if(any_spot)
    {
        int shield = q30_current_shield(false);

        if(shield >= 0 && q30_item_flag(shield, Q30_ITEM_FLAG9) && !q30_using_active_shield(shield))
            shield = -1;    // (flag 9: an active shield that isn't raised)

        g_beam_hero_reflects = shield >= 0 && (itemsbuf[shield].misc2 & 0x200);
        g_beam_hero_blocks = !g_beam_hero_reflects && shield >= 0 && (itemsbuf[shield].misc1 & 0x200);
        g_beam_hero_x = int(Link.getX()) + q30_region_offset_x();
        g_beam_hero_y = int(Link.getY()) + q30_region_offset_y();
        int hx = g_beam_hero_x + 8, hy = g_beam_hero_y + 8;
        g_beam_hero_pos = (hx >= 0 && hy >= 0 && hx < g_bw * 16 && hy < g_bh * 16) ? beam_rpos(hx >> 4, hy >> 4) : -1;
        g_beam_hero_dir = Link.getDir();

        if(g_beam_hero_pos >= 0 && (g_beam_cells[g_beam_hero_pos].type == BEAM_SOLID || g_beam_cells[g_beam_hero_pos].type == cBLOCKALL))
            g_beam_hero_pos = -1;

        for(int si = 0; si < nscr; ++si)    // (screen by screen, as upstream's for_every_rpos)
        for(int lyr = 0; lyr <= 6; ++lyr)
        {
            const mapscr *m = beam_layer(si, lyr);

            for(int pos = si * 176; m && pos < si * 176 + 176; ++pos)    // (pos: an rpos)
            {
                const Q30Combo *c = q30_combo(m->data[pos % 176]);

                if(c && c->type == Q30C_SPOTLIGHT)
                    beam_launch(c, pos);
            }
        }

        for(int si = 0; si < nscr; ++si)    // (every screen's FFCs in a 3.0 scrolling region)
        for(const mapscr *f = q30_region_ffc_table(q30_region_index_screen(si)); f; f = NULL)
        for(int i = 0; i < f->ffc_count(); ++i)
        {
            if(f->ffflags[i] & (ffCHANGER | ffETHEREAL))
                continue;

            const Q30Combo *c = q30_combo(f->ffdata[i]);

            if(!c || c->type != Q30C_SPOTLIGHT || !(c->usrflags & 0x2))
                continue;

            int cx, cy;     // (its middle, as h_center finds it, in region pixels)
            q30_region_screen_pixels(q30_region_index_screen(si), &cx, &cy);
            cx += int(f->ffx[i] / 10000) + ((f->ffwidth[i] & 63) + 1) / 2;
            cy += int(f->ffy[i] / 10000) + ((f->ffheight[i] & 63) + 1) / 2;
            int d = a_int(c->attributes[8]);
            unsigned set = a_int(c->attributes[12]);
            int wid = a_int(c->attributes[13]);

            if(wid < 1)
                wid = 8;

            std::map<long, word> &spots = g_ffbeams[beam_id(c)];

            if(d > 3 && ff_valid(cx, cy))
            {
                spots[ff_key(cx, cy)] |= SP_VISITED;
                g_beam_trig[ff_cell(cx, cy)] |= beam_flag(set);
            }

            if(g_beam_hero_reflects && g_beam_hero_pos >= 0 && ff_hits_hero(cx, cy, wid))
                d = g_beam_hero_dir;

            switch(d)
            {
            case up: cy = zc_min(g_bh * 16 - 1, cy); break;
            case down: cy = zc_max(0, cy); break;
            case left: cx = zc_min(g_bw * 16 - 1, cx); break;
            case right: cx = zc_max(0, cx); break;
            }

            if(d >= 0 && d <= 3 && ff_valid(cx, cy))
                ff_beam_run(spots, 0, d, cx, cy, set, wid);
}
    }

    g_beam_present = !g_beam_grids.empty() || !g_ffbeams.empty();

    if(g_beam_present)
    {
        if(!g_beam_bmp)
            g_beam_bmp = create_bitmap_ex(8, 256, 176);

        if(g_beam_bmp)
        {
            clear_bitmap(g_beam_bmp);

            // (a 3.0 scrolling region's beams as the camera shows them now, as upstream's viewport)
            int vx = 0, vy = 0;
            g_beam_view = q30_region_on();

            if(g_beam_view)
            {
                q30_region_camera(0, 0, &vx, &vy);
                vx += q30_region_offset_x();
                vy += q30_region_offset_y();
            }

            for(std::map<int, std::vector<word> >::iterator it = g_beam_grids.begin(); it != g_beam_grids.end(); ++it)
                for(int pos = 0; pos < nrpos; ++pos)
                    if(it->second[pos] & SP_MASK)
                        beam_draw_cell(g_beam_bmp, beam_px(pos, true) - vx, beam_px(pos, false) - vy, it->second[pos], it->first);

            for(std::map<int, std::map<long, word> >::iterator it = g_ffbeams.begin(); it != g_ffbeams.end(); ++it)
                for(std::map<long, word>::iterator sp = it->second.begin(); sp != it->second.end(); ++sp)
                    if(sp->second & SP_MASK)
                        beam_draw_cell(g_beam_bmp, (int)(sp->first & 0xFFFF) - 1000 - 8 - vx, (int)(sp->first >> 16) - 1000 - 8 - vy, sp->second, it->first);
}
    }

    // targets and Light-> triggers: every screen of a 3.0 scrolling region that has them, each
    // standing in for the current one; their secrets once all the region's targets are lit (upstream)
    g_lt_had = false;
    g_lt_all = true;
    g_lt_screens.clear();

    if(!q30_region_each_screen(Q30_EACH_LIGHT, light_targets, 0))
        light_targets(0);

    if(g_lt_had && g_lt_all && !q30_region_each_screen(Q30_EACH_LIGHT, light_secrets, 0))
        light_secrets(0);
}

static void light_targets(int)
{
    bool had_target = false, all_lit = true;
    byte &solved_state = q30_pos_state(cur_mi(), 2264);
    bool solved = (solved_state & 1) != 0;

    for(int lyr = 0; lyr <= 6; ++lyr)
    {
        if(lyr && (!tmpscr2[lyr - 1].valid || tmpscr2[lyr - 1].data.empty()))
            continue;

        for(int pos = 0; pos < 176; ++pos)
        {
            H h(lyr, pos);
            const Q30Combo *c = h_combo(h);

            if(!c)
                continue;

            if(c->type != Q30C_LIGHTTARGET)
            {
                int ctx = q30_region_rpos_of_pos(pos);

                if(!c->triggers.empty())
                    execute(h, cond_light, &ctx);

                continue;
            }

            had_target = true;
            bool lit = (g_beam_trig[q30_region_rpos_of_pos(pos)] & beam_flag(a_int(c->attributes[12]))) != 0;

            if(c->usrflags & 0x2)
                lit = !lit;

            if(c->usrflags & 0x1)       // the solved version of a target
            {
                if(!(solved || lit))
                {
                    change_combo(h, h_data(h) - 1);
                    all_lit = false;
                }
            }
            else if(solved || lit)
                change_combo(h, h_data(h) + 1);
            else
                all_lit = false;
        }
    }

    for(int i = 0; i < tmpscr[0].ffc_count(); ++i)
    {
        if(!tmpscr[0].ffdata[i] || (tmpscr[0].ffflags[i] & ffCHANGER))
            continue;

        const Q30Combo *c = q30_combo(tmpscr[0].ffdata[i]);

        if(!c)
            continue;

        int cx, cy;

        if(q30_version_rule(428))   // qr_BROKEN_LIGHTBEAM_HITBOX: 8, 8 into it, whatever its size
        {
            h_xy(H(i), cx, cy);
            cx += 8;
            cy += 8;
        }
        else
            h_center(H(i), cx, cy);

        cx += q30_region_offset_x();    // (region pixels)
        cy += q30_region_offset_y();

        if(cx < 0 || cy < 0 || cx >= g_bw * 16 || cy >= g_bh * 16)
            continue;

        int ctx = beam_rpos(cx >> 4, cy >> 4);

        if(c->type == Q30C_LIGHTTARGET)
        {
            had_target = true;
            bool lit = (g_beam_trig[ctx] & beam_flag(a_int(c->attributes[12]))) != 0;

            if(c->usrflags & 0x2)
                lit = !lit;

            if(c->usrflags & 0x1)
            {
                if(!(solved || lit))
                {
                    change_combo(H(i), h_data(H(i)) - 1);
                    all_lit = false;
                }
            }
            else if(solved || lit)
                change_combo(H(i), h_data(H(i)) + 1);
            else
                all_lit = false;
        }
        else if(!c->triggers.empty())
            execute(H(i), cond_light, &ctx);
    }

    g_lt_had |= had_target;
    g_lt_all &= all_lit;

    if(had_target && !solved)
        g_lt_screens.insert(currscr);
}

static void light_secrets(int)
{
    byte &solved_state = q30_pos_state(cur_mi(), 2264);

    if(g_lt_screens.count(currscr))
    {
        hidden_entrance(0, true, false);
        sfx(tmpscr[0].secretsfx);

        if(!(tmpscr[0].flags5 & fTEMPSECRETS))
        {
            setmapflag(mSECRET);
            solved_state |= 1;
            states_mark();
            states_flush();
        }
    }
}

void q30_draw_beams(BITMAP *dest)
{
    if(!g_beam_present || !g_beam_bmp || !q30_active())
        return;

    // this screen's beams, where a scrolling region's camera shows this screen (0, 0 otherwise);
    // see-through with qr_LIGHTBEAM_TRANSPARENT, as upstream's draw_screen draws them
    enum { QR_LIGHTBEAM_TRANSPARENT = 252 };
    int cx, cy;
    q30_region_camera(0, 0, &cx, &cy);

    if(g_beam_view)     // (drawn as the camera showed them, q30_light_update)
        cx = cy = 0;

    if(rule(QR_LIGHTBEAM_TRANSPARENT))
    {
        COLOR_MAP *keep = color_map;
        color_map = &trans_table2;
        draw_trans_sprite(dest, g_beam_bmp, -cx, playing_field_offset - cy);
        color_map = keep;
    }
    else
        masked_blit(g_beam_bmp, dest, 0, 0, -cx, playing_field_offset - cy, 256, 176);
}

static void bottle_rooms_clear();

void q30_clear_placed_flags()
{
    bottle_rooms_clear();
}

int q30_flag_number(int flag)
{
    return q30_active() && (flag == 104 || flag == mfPUSHED) ? 104 + mfPUSHED - flag : flag;
}

byte q30_loaded_flag(byte flag)     // (only 2.55 and 3.0 quests are read through this)
{
    return flag == 104 || flag == mfPUSHED ? (byte)(104 + mfPUSHED - flag) : flag;
}

// ---- true item families --------------------------------------------------------------

static std::map<int, long> g_item_family;

void q30_clear_item_families()
{
    g_item_family.clear();
}

void q30_set_item_family(int item, long family)
{
    if(family >= itype_max)
        g_item_family[item] = family;
}

void q30_script_item_family(int item, int family)
{
    if(item < 0 || item >= Q30_MAX_ITEMS)
        return;

    g_item_family.erase(item);
    itemsbuf[item].family = (byte)vbound(family, 0, 254);
}

long q30_item_family(int item)
{
    if(item < 0 || item >= Q30_MAX_ITEMS)
        return -1;

    std::map<int, long>::const_iterator it = g_item_family.find(item);
    return it == g_item_family.end() ? (long)itemsbuf[item].family : it->second;
}

// The owned item of a family the 2.53 tables can't name, best level first.
int q30_current_item(long family)
{
    if(!q30_active() || !game)
        return -1;

    const int over = q30_override_item((int)family);    // (Game->OverrideItems[], as current_item_id)

    if(over == -1 || over >= q30_items_end())
        return -1;

    if(over >= 0 && q30_item_family(over) == family)
        return over;

    int best = -1;

    for(std::map<int, long>::const_iterator it = g_item_family.begin(); it != g_item_family.end(); ++it)
    {
        if(it->second != family || !game->get_item(it->first) || item_disabled(it->first))
            continue;

        if(best < 0 || itemsbuf[it->first].fam_type > itemsbuf[best].fam_type)
            best = it->first;
    }

    return best;
}

// The same, of those Link can pay for and use as he is (upstream's current_item_id with its cost
// and bunny checks); as there, the last one of the best level.
int q30_current_item_paid(long family)
{
    if(!q30_active() || !game)
        return -1;

    int best = -1;

    for(std::map<int, long>::const_iterator it = g_item_family.begin(); it != g_item_family.end(); ++it)
    {
        if(it->second != family || !game->get_item(it->first) || item_disabled(it->first) || !checkmagiccost(it->first))
            continue;

        if(best < 0 || itemsbuf[it->first].fam_type >= itemsbuf[best].fam_type)
            best = it->first;
    }

    return best;
}

const itemdata &q30_item_data(int item)
{
    static itemdata none;       // (all zeros)
    return (q30_active() && (item < 0 || item >= q30_items_end())) ? none : itemsbuf[item];
}

// upstream's _get_progressive_item and _check_itembundle_recursive (items.cpp). seen: the items on
// the way here, as a list that comes back to itself gives nothing.
static bool progressive_bundle_safe(int item, std::set<int> &seen);

static bool progressive_step(int item, std::set<int> &seen, int *last, int *give)
{
    if(!seen.insert(item).second)
        return false;

    const itemdata &it = itemsbuf[item];
    const long ids[10] = { it.misc1, it.misc2, it.misc3, it.misc4, it.misc5, it.misc6, it.misc7, it.misc8, it.misc9, it.misc10 };

    for(int q = 0; q < 10; ++q)
    {
        if(ids[q] < 0 || ids[q] >= q30_items_end())
            continue;

        const int id = (int)ids[q];
        const long family = q30_item_family(id);
        *last = id;

        if(game->get_item(id))
            continue;

        // an item that would raise a counter's maximum past its 'but not above' is no use any more
        if((short)itemsbuf[id].setmax > 0 && itemsbuf[id].count >= 0 && game->get_maxcounter(itemsbuf[id].count) >= itemsbuf[id].max)
            continue;

        if(family == itype_heartpiece)
        {
            int hc = 0;

            while(hc < q30_items_end() && itemsbuf[hc].family != itype_heartcontainer)
                ++hc;

            if(hc >= q30_items_end())
                continue;

            if((short)itemsbuf[hc].setmax > 0 && itemsbuf[hc].count >= 0 && game->get_maxcounter(itemsbuf[hc].count) >= itemsbuf[hc].max)
                continue;
        }
        else if(family == 276)      // itype_progressive_itm: one in another
        {
            int sub_last = -1, sub_give = -1;

            if(!progressive_step(id, seen, &sub_last, &sub_give))
                return false;

            *last = sub_last;

            if(sub_give < 0)
                continue;

            *give = sub_give;
            break;
        }
        else if(family == 275 && !progressive_bundle_safe(id, seen))    // itype_itmbundle
            return false;

        *give = id;
        break;
    }

    seen.erase(item);
    return true;
}

static bool progressive_bundle_safe(int item, std::set<int> &seen)
{
    if(!seen.insert(item).second)
        return false;

    const itemdata &it = itemsbuf[item];
    const long ids[10] = { it.misc1, it.misc2, it.misc3, it.misc4, it.misc5, it.misc6, it.misc7, it.misc8, it.misc9, it.misc10 };

    for(int q = 0; q < 10; ++q)
    {
        if(ids[q] < 0 || ids[q] >= q30_items_end())
            continue;

        int last = -1, give = -1;
        const long family = q30_item_family((int)ids[q]);

        if((family == 275 && !progressive_bundle_safe((int)ids[q], seen))
           || (family == 276 && !progressive_step((int)ids[q], seen, &last, &give)))
            return false;
    }

    seen.erase(item);
    return true;
}

bool q30_play_combo_string(int str)
{
    return play_string(str);
}

int q30_progressive_item(int item, bool last_owned)
{
    if(!q30_active() || !game || item < 0 || item >= q30_items_end() || q30_item_family(item) != 276)
        return -1;

    std::set<int> seen;
    int last = -1, give = -1;

    if(!progressive_step(item, seen, &last, &give))
    {
        Z_error("Failed to parse progressive item '%d'; infinite loop!\n", item);
        return -1;
    }

    return last_owned ? last : give;
}

int q30_item_shown(int item)
{
    if(!q30_active() || q30_item_family(item) != 276)
        return -1;

    const int give = q30_progressive_item(item);
    return give > -1 ? give : item;
}

// ---- lifting -----------------------------------------------------------------------

static const long Q30_ITYPE_LIFTGLOVE = 279, Q30_ITYPE_LANTERN = 268;
enum { LIFT_DIS_SHIELD = 1, LIFT_DIS_ITEMS = 2, LIFT_DIS_SWIM = 4, LIFT_DROP_HIT = 8 };

static weapon *g_lift_wpn = NULL;
static int g_lift_clk = 0, g_lift_tclk = 0, g_lift_flags = 0, g_last_lift_id = -1;
static double g_lift_height = 0;

bool q30_lifting() { return q30_active() && g_lift_wpn != NULL; }
bool q30_lift_busy() { return q30_active() && g_lift_clk > 0; }

bool q30_lift_anim(int *clk, int *tclk)
{
    if(!q30_active() || !g_lift_wpn)
        return false;

    if(g_lift_clk > 0)
    {
        *clk = g_lift_clk;
        *tclk = g_lift_tclk;
        return true;
    }

    // (the frame the clock runs out shows Link's walking pose: upstream's handle_lift ends the
    // lifting action before he is drawn)
    return false;
}

void q30_lift_reset()
{
    delete g_lift_wpn;
    g_lift_wpn = NULL;
    g_lift_clk = g_lift_tclk = 0;
    g_last_lift_id = -1;
}

weapon *q30_lifted_weapon(long uid)
{
    if(!q30_active() || !g_lift_wpn || (uid && g_lift_wpn->getUID() != uid))
        return NULL;

    return g_lift_wpn;
}

// Upstream's Hero->LiftedWeapon write: the weapon held goes (deleted), then the lweapon named,
// if there is one, is taken out of the lweapons and held instead (the lift's clock and height
// stay as they are). Naming the one already held deletes it, as there.
void q30_set_lifted_weapon(weapon *w)
{
    if(!q30_active())
        return;

    if(g_lift_wpn)
    {
        weapon *old = g_lift_wpn;
        g_lift_wpn = NULL;

        if(old == w)
            w = NULL;

        delete old;
    }

    if(!w || !Lwpns.remove(w))
        return;

    g_lift_wpn = w;
}

// upstream's HEROLIFTRELEASE: the weapon held goes back to the lweapons as it is, not thrown; its uid, 0 for none
long q30_release_lifted_weapon()
{
    if(!q30_active() || !g_lift_wpn)
        return 0;

    weapon *w = g_lift_wpn;
    g_lift_wpn = NULL;
    const long uid = w->getUID();
    return Lwpns.add(w) ? uid : 0;
}

static void set_lift_flags(int liftid)
{
    if(liftid < 0)
        return;

    word fl = itemsbuf[liftid].flags;
    g_lift_flags = ((fl & ITEM_FLAG2) ? 0 : LIFT_DIS_SWIM) | ((fl & ITEM_FLAG3) ? LIFT_DIS_SHIELD : 0)
                   | ((fl & ITEM_FLAG4) ? LIFT_DIS_ITEMS : 0) | ((fl & ITEM_FLAG5) ? LIFT_DROP_HIT : 0);
}

// base + d as upstream's zfix holds it (1/10000 pixel, the offset cut off there)
static fix lift_at(fix base, double d)
{
    return fix(((long)floor(double(base) * 10000 + 0.5) + (long)(d * 10000)) / 10000.0);
}

void q30_run_held_weapon_script(weapon *w);     // q30_scripts_engine.h
bool q30_weapon_crosses_screens(weapon *w);
void q30_lifted_combo_weapon(weapon *w, const Q30WeaponData &d, int ditem, int dset, int pflags, int dsprite, int dsfx);
void q30_lift_released(weapon *w, bool by_fakez);
void q30_weapon_death_fx(weapon *w);

static void handle_lift(bool dec)
{
    if(!g_lift_wpn)
    {
        g_lift_clk = 0;
        return;
    }

    // Upstream's HeroClass::handle_lift: the object follows Link's exact position, a large one
    // centred on him; where gravity pulls down the screen, it is held up there rather than by its Z.
    const bool side = q30_sideview_gravity(tmpscr) != 0;
    const fix x = Link.getX(), y = Link.getY();
    const int d = Link.getDir(), tw = g_lift_wpn->txsz, th = g_lift_wpn->tysz;
    g_lift_wpn->dir = d;
    g_lift_wpn->fakez = 0;

    if(g_lift_clk <= (dec ? 1 : 0))
    {
        g_lift_clk = g_lift_tclk = 0;
        g_lift_wpn->x = lift_at(x, (tw > 1 || th > 1) ? 8 - tw * 8 : 0);
        g_lift_wpn->y = lift_at(y, ((tw > 1 || th > 1) ? 8 - th * 8 : 0) - (side ? g_lift_height : 0));

        if(!side)
            g_lift_wpn->z = lift_at((fix)0, g_lift_height);

        return;
    }

    if(dec)
        --g_lift_clk;

    double perc = g_lift_clk / (double)g_lift_tclk;
    double xd = 0, yd = 0;

    switch(d)
    {
    case up:
        xd = tw > 1 ? -(tw * 8 - 8) : 0;
        yd = (th > 1 ? -(th * 16) : -16) * perc;
        break;

    case down:
        xd = tw > 1 ? -(tw * 8 - 8) : 0;
        yd = 16 * perc;
        break;

    case left:
        xd = (tw > 1 ? -(tw * 16) : -16) * perc;
        yd = th > 1 ? -(th * 8 - 8) : 0;
        break;

    case right:
        xd = 16 * perc;
        yd = th > 1 ? -(th * 8 - 8) : 0;
        break;
    }

    g_lift_wpn->x = lift_at(x, xd);
    g_lift_wpn->y = lift_at(y, yd);

    if(side)
        g_lift_wpn->y = lift_at(g_lift_wpn->y, -(g_lift_height * (1.0 - perc)));
    else
        g_lift_wpn->z = lift_at((fix)0, g_lift_height * (1.0 - perc));
}

// The object leaves his hands and is a weapon like any other from then on: thrown with the glove's speeds
// (upstream's do_liftglove), or only dropped (drop_liftwpn)
static void release_lift(int glove, bool thrown)
{
    weapon *w = g_lift_wpn;
    g_lift_wpn = NULL;
    g_lift_clk = g_lift_tclk = 0;
    const bool side = q30_sideview_gravity(tmpscr) != 0;
    const bool by_fakez = !side && glove > -1 && (itemsbuf[glove].flags & ITEM_FLAG1) != 0;
    const int step = thrown && glove > -1 ? itemsbuf[glove].misc2 : 0, up_speed = thrown && glove > -1 ? itemsbuf[glove].misc3 : 0;
    w->dir = Link.getDir();

    if(thrown)
    {
        if(w->angular)
        {
            static const double rad[8] = { -PI/2, PI/2, PI, 0, -3*PI/4, -PI/4, 3*PI/4, PI/4 };
            w->angle = rad[w->dir & 7];
        }

        q30_weapon_turn(w, false, true);
    }
    else
    {
        w->fall = 0;
        w->fakefall = 0;
    }

    w->step = fix(step / 100.0);

    if(side)
    {
        if(thrown)
        {
            w->fall = -up_speed;

            if(w->dir == up)            // (the throw's speed goes up, or straight down)
            {
                w->fall = -up_speed - step;
                w->step = 0;
            }
            else if(w->dir == down)
            {
                w->fall = zc_min(step, q30_sprite_terminalv(w));
                w->step = 0;
            }
        }
    }
    else
    {
        const long height = (long)floor((g_lift_height + double(Link.getZ())) * 10000 + 0.5) + Link.fakez;

        if(by_fakez)
        {
            w->z = 0;
            w->fakez = height;

            if(thrown)
                w->fakefall = -(long)up_speed * 10000;
        }
        else
        {
            w->z = fix(height / 10000.0);

            if(thrown)
                w->fall = -up_speed;
        }
    }

    q30_lift_released(w, by_fakez);
    Lwpns.add(w);
}

void q30_drop_lift()
{
    if(!g_lift_wpn)
        return;

    handle_lift(false);
    release_lift(g_last_lift_id > -1 ? g_last_lift_id : q30_current_item(Q30_ITYPE_LIFTGLOVE), false);
}

void q30_lift_on_hit()
{
    if(q30_active() && g_lift_wpn && (g_lift_flags & LIFT_DROP_HIT))
        q30_drop_lift();
}

// An enemy ambush item (upstream's handle_ambush_item): enemies come out of it as soon as it is there, or with
// flag 1 when Link picks it up. Attribute 1 is how many, 6 to 10 which, in turn with flag 2.
bool q30_ambush_item(int id, bool collected, int x, int y)
{
    if(!q30_active() || id < 0 || q30_item_family(id) != 284)
        return false;

    const itemdata &d = itemsbuf[id];

    if(((d.flags & ITEM_FLAG1) != 0) != collected)
        return false;

    const long all[5] = { d.misc6, d.misc7, d.misc8, d.misc9, d.misc10 };
    int which[5], n = 0, made = 0;

    for(int i = 0; i < 5; ++i)
        if(all[i] > 0 && all[i] < MAXGUYS)
            which[n++] = (int)all[i];

    if(d.misc1 <= 0 || !n)
    {
        Z_eventlog("Enemy ambush item %d has no enemies to make\n", id);
        return true;
    }

    for(int q = 0; q < (int)d.misc1; ++q)
        if(addenemy(x, y, which[(d.flags & ITEM_FLAG2) ? q % n : zc_rand_range(n - 1)], -10))
            ++made;

    Z_eventlog("Enemy ambush item %d made %d enemies\n", id, made);
    return true;
}

bool q30_lift_no_scroll()
{
    return q30_active() && g_lift_wpn && q30_quest_rule(408) && !q30_weapon_crosses_screens(g_lift_wpn);
}

static void delete_lift()
{
    weapon *w = g_lift_wpn;
    g_lift_wpn = NULL;
    g_lift_clk = g_lift_tclk = 0;
    delete w;
}

void q30_lift_screen_loaded()
{
    if(q30_active() && g_lift_wpn && q30_quest_rule(407) && !q30_weapon_crosses_screens(g_lift_wpn))
        delete_lift();
}

// upstream HeroClass::animate's lift_wpn part: the fuse of a held bomb, the weapon's script, its end
static void held_weapon_frame()
{
    weapon *w = g_lift_wpn;
    const long uid = w->getUID();
    w->q30_stepped = true;      // (its picture moves on although it is in no list)

    if(w->misc > 0 && (w->id == wLitBomb || w->id == wBomb || w->id == wLitSBomb || w->id == wSBomb) && q30_quest_rule(409))
    {
        // (it leaves his hands as it goes off: weapon::animate does the blast itself, this frame)
        if(w->clk == w->misc - 2 && (w->step == 0 || !q30_quest_rule(410)))
        {
            q30_drop_lift();
            return;
        }

        ++w->clk;
    }

    if(w->dead > 0)
        --w->dead;

    if(q30_quest_rule(453))
    {
        q30_run_held_weapon_script(w);

        if(!g_lift_wpn || g_lift_wpn->getUID() != uid)      // (the script took it away, or he let go of it)
            return;
    }

    if(w->dead == 0)
    {
        q30_weapon_death_fx(w);
        delete_lift();
    }
}

bool q30_item_jinx_ok(int item, bool sword);    // link.cpp: upstream's checkitem_jinx

static bool can_lift(int glove)
{
    if(glove < 0 || q30_link_stunned() || !q30_item_jinx_ok(glove, false))
        return false;

    int act = Link.getAction();

    if(act == swimming)
        return (itemsbuf[glove].flags & ITEM_FLAG2) != 0;

    return act == none || act == walking;
}

static void set_lift_gfx(weapon *w, const Q30Combo *c, int cid, int cset)
{
    switch(c->liftgfx)
    {
    case 1:
        w->tile = combobuf[c->liftcmb].tile;
        w->cs = (c->liftflags & 0x20) ? cset : c->liftcs;
        w->flip = combobuf[c->liftcmb].flip;
        break;

    case 2:
        w->LOADGFX(c->liftsprite);
        break;

    default:
        w->tile = combobuf[cid].tile;
        w->cs = cset;
        w->flip = combobuf[cid].flip;
        break;
    }

    w->o_tile = w->tile;
    w->o_cset = w->cs;
    w->frames = 0;
}

static bool lift_combo(const H &base, int glove)
{
    const Q30Combo *first = h_combo(base);

    if(!first || !(first->liftflags & 0x1))
        return false;

    std::vector<H> handles;

    if(first->liftflags & 0x80)
        large_combo_handles(base, handles);
    else
        handles.push_back(base);

    if(handles.empty())
        return false;

    const H &main_h = handles[0];
    const Q30Combo *c = h_combo(main_h);

    if(!c || !(c->liftflags & 0x1) || c->liftlvl > itemsbuf[glove].fam_type)
        return false;

    if(Q30Combo *own = q30_combo_for_write(h_data(main_h)))
        q30_lift_weap_default(*own);

    int left_x = 256, top_y = 176, right_x = 0, bottom_y = 0;

    for(size_t q = 0; q < handles.size(); ++q)
    {
        int hx, hy;
        h_xy(handles[q], hx, hy);
        left_x = zc_min(left_x, hx);
        top_y = zc_min(top_y, hy);
        right_x = zc_max(right_x, hx + 16);
        bottom_y = zc_max(bottom_y, hy + 16);
    }

    int center_x = (left_x + right_x) / 2, center_y = (top_y + bottom_y) / 2;

    if(c->liftsfx)
        sfx(c->liftsfx, pan(center_x));
    else if(itemsbuf[glove].usesound)
        sfx(itemsbuf[glove].usesound, pan(center_x));

    int dropitem = -1, dropset = -1;
    bool hasitem = c->liftitm > 0;
    int pflags = ipBIGRANGE | ((c->liftflags & 0x8) ? ipONETIME2 : ipTIMER);

    if(hasitem)
    {
        if(c->liftflags & 0x2)
            dropset = c->liftitm;
        else
            dropitem = c->liftitm;
    }

    if(hasitem && (c->liftflags & 0x8) && getmapflag(mBELOW))
    {
        hasitem = false;
        dropitem = dropset = -1;
    }

    if(hasitem && (c->liftflags & 0x4))
    {
        if(dropset > -1)
            dropitem = select_dropitem(dropset, center_x - 8, center_y - 8);

        if(dropitem > -1)
            items.add(new item((fix)(center_x - 8), (fix)(center_y - 8), (fix)0, dropitem, pflags, 0));

        dropitem = dropset = -1;
    }

    int cid = h_data(main_h), cset = h_cset(main_h);
    // (a combo whose parent item is a bomb gives a lit one)
    const int parent = c->lift_parent_item, family = parent > 0 && parent < q30_items_end() ? itemsbuf[parent].family : 0;
    const bool bomb = family == itype_bomb || family == itype_sbomb;
    weapon *w = new weapon((fix)left_x, (fix)top_y, (fix)0, !bomb ? Q30W_THROWN : family == itype_bomb ? wLitBomb : wLitSBomb,
                           bomb ? itemsbuf[parent].fam_type : 0, c->liftdmg * zc_hero_dmgmult(), Link.getDir() ^ 1,
                           bomb ? parent : glove, Link.getUID());

    if(!bomb)
    {
        w->xofs = 0;
        w->yofs = playing_field_offset - 2;     // (upstream leaves the weapon's own offset: 2 pixels up)
        w->hxofs = w->hyofs = 0;
        w->hxsz = w->hysz = 15;                 // (upstream's weapons are 15 x 15)
        w->hzsz = 8;
        w->txsz = w->tysz = 1;
    }

    if(first->liftflags & 0x80)
    {
        w->txsz = (w->hxsz = zc_max(16, right_x - left_x)) / 16;
        w->tysz = (w->hysz = zc_max(16, bottom_y - top_y)) / 16;
    }

    if(w->txsz > 1 || w->tysz > 1)
        w->extend = 3;

    set_lift_gfx(w, c, cid, cset);

    q30_lifted_combo_weapon(w, c->lift_weap, dropitem, dropset, pflags, c->liftbreaksprite, c->liftbreaksfx);

    g_lift_wpn = w;
    g_lift_clk = g_lift_tclk = c->lifttime;
    g_lift_height = c->lifthei < 0 ? 0 : c->lifthei;

    // read before the combo goes: the undercombos replace what c describes
    bool large = (first->liftflags & 0x80) != 0;

    for(size_t q = 0; q < handles.size(); ++q)
    {
        const Q30Combo *tmp = h_combo(handles[q]);

        if(!tmp || (large && !(tmp->liftflags & 0x80)))
            continue;

        int ucmb = tmp->liftundercmb, ucs = tmp->liftundercs;
        bool nocs = (tmp->liftflags & 0x10) != 0;
        h_set_data(handles[q], ucmb);

        if(!nocs)
            h_set_cset(handles[q], ucs);

        mapscr *m = h_scr(handles[q]);

        if(m && !handles[q].is_ffc())
            m->sflag[handles[q].pos] = 0;
    }

    return true;
}

// upstream HeroClass::do_liftglove: an lweapon in front of Link whose LiftLevel the glove's level
// reaches (a bomb, a thrown object that landed) is lifted first, before any combo
static bool lift_weapon(int glove)
{
    const int lx = int(Link.getX()), ly = int(Link.getY());
    int hx = lx, hy = ly, hw = 16, hh = 16;

    switch(Link.getDir())
    {
    case up: hy = ly - 8; hh = Link.getBigHitbox() ? 8 : 16; break;
    case down: hy = ly + 16; hh = 8; break;
    case left: hx = lx - 8; hw = 8; break;
    case right: hx = lx + 16; hw = 8; break;
    }

    for(int q = 0; q < Lwpns.Count(); ++q)
    {
        weapon *w = (weapon *)Lwpns.spr(q);
        int time = 0;
        long height = 0;
        const int level = q30_weapon_lift_data(w, &time, &height);

        if(!level || level > itemsbuf[glove].fam_type)
            continue;

        q30_weapon_still_hits = true;   // (upstream: WFLAG_NO_COLL_WHEN_STILL doesn't stop the lift)
        const bool reach = w->hit(hx, hy, 0, hw, hh, 1);
        q30_weapon_still_hits = false;

        if(!reach)
            continue;

        if(itemsbuf[glove].usesound)
            sfx(itemsbuf[glove].usesound, pan(lx));

        q30_set_lifted_weapon(w);
        g_lift_clk = g_lift_tclk = time;
        g_lift_height = height < 0 ? 0 : height / 10000.0;
        return true;
    }

    return false;
}

void q30_do_liftglove(int liftid, bool passive)
{
    if(!g_lift_wpn)
        g_last_lift_id = -1;

    if(liftid < 0)
        liftid = (g_last_lift_id >= 0 && can_lift(g_last_lift_id)) ? g_last_lift_id : q30_current_item(Q30_ITYPE_LIFTGLOVE);

    if(!can_lift(liftid) || q30_on_cooldown(liftid))
        return;

    byte intbtn = (byte)(itemsbuf[liftid].misc1 & 0xFF);

    static int logged_glove = -1;
    if(getenv("ZC_EVENTLOG") && logged_glove != liftid)
    {
        logged_glove = liftid;
        al_trace("q30 lift: glove item %d lifts with button mask 0x%x (level %d)\n", liftid, intbtn, (int)itemsbuf[liftid].fam_type);
    }

    if(passive && (!intbtn || !btn_peek(intbtn)))
        return;

    bool had_weapon = g_lift_wpn != NULL;

    if(!had_weapon && !checkmagiccost(liftid))
        return;

    if(g_lift_wpn)
    {
        if(!g_lift_clk)
        {
            handle_lift(false);
            release_lift(liftid, true);
            g_last_lift_id = -1;

            if(q30_item_usesound2(liftid) > 0)
                sfx(q30_item_usesound2(liftid), pan(int(Link.getX())));
        }
        else
            g_last_lift_id = liftid;

        if(passive)
            btn_eat(intbtn);

        q30_start_cooldown(liftid);
        return;
    }

    int bx, by, bx2, by2;
    push_points(Link.getDir(), int(Link.getX()), int(Link.getY()), bx, by, bx2, by2);
    bool lifted = lift_weapon(liftid);

    for(int lyr = 6; lyr >= 0 && !lifted; --lyr)
    {
        if(bx >= 0 && by >= 0 && bx < 256 && by < 176)
        {
            H h(lyr, ((by >> 4) << 4) + (bx >> 4));

            if(h_scr(h) && lift_combo(h, liftid))
                lifted = true;
        }

        if(!lifted && bx2 >= 0 && by2 >= 0 && bx2 < 256 && by2 < 176 && (bx2 >> 4 != bx >> 4 || by2 >> 4 != by >> 4))
        {
            H h(lyr, ((by2 >> 4) << 4) + (bx2 >> 4));

            if(h_scr(h) && lift_combo(h, liftid))
                lifted = true;
        }
    }

    if(getenv("ZC_EVENTLOG"))
        al_trace("q30 lift: glove %d facing %d at %d,%d: %s\n", liftid, (int)Link.getDir(), bx, by, lifted ? "lifted" : "nothing to lift");

    if(!lifted)
    {
        g_last_lift_id = -1;
        return;
    }

    g_last_lift_id = liftid;
    paymagiccost(liftid);
    q30_start_cooldown(liftid);
    set_lift_flags(liftid);

    if(passive)
        btn_eat(intbtn);
}

// >=0: the use was handled, the return for startwpn. -1: not a lift matter.
// ---- bottles -------------------------------------------------------------------------
// Upstream's bottle system. Slot contents are kept in the save's generic bytes, which 2.53
// saves to zc.sav whole: 128-253 hold slots 0-125 and 127 says the quest's starting
// contents have been put in. Only 0-6 are the engine's own; 254 and 255 are the X and Y
// item positions; upstream's own generic values stop near 34.

void put_passive_subscr(BITMAP *dest, miscQdata *misc, int x, int y, bool showtime, int pos2);

namespace
{
enum { BOTTLE_GEN_READY = 127, BOTTLE_GEN_FIRST = 128, BOTTLE_SLOTS = 126, BOTTLE_TYPES = 64 };
enum { ITYPE_BOTTLE = 270, ITYPE_BOTTLEFILL = 271 };
enum { BT_CURESHJINX = 0x08, BT_CURESWJINX = 0x10, BT_CUREITJINX = 0x20, BT_ALLOWIFFULL = 0x40, BT_AUTOONDEATH = 0x80 };
enum { MSFX_LOWHEART = 2, MSFX_ERROR = 3, MSFX_HAMMERPOUND = 5, MSFX_REFILL = 8, MSFX_MAX = 256 };
enum { ROOM_BOTTLESHOP = 22 };

Q30BottleType g_bottle_types[BOTTLE_TYPES];
Q30BottleShop g_bottle_shops[256];
byte g_init_bottle_slots[256];
int g_misc_sfx[MSFX_MAX];
std::map<int, int> g_new_rooms;     // screen index -> upstream room type past 2.53's

void bottles_ready()
{
    if(!game || game->get_generic(BOTTLE_GEN_READY) == 1)
        return;

    for(int i = 0; i < BOTTLE_SLOTS; ++i)
        game->set_generic(g_init_bottle_slots[i], (byte)(BOTTLE_GEN_FIRST + i));

    game->set_generic(1, BOTTLE_GEN_READY);
}

// the slots of the bottles Link owns
void owned_bottle_slots(bool *owned)
{
    memset(owned, 0, BOTTLE_SLOTS);

    for(int i = 0; i < q30_items_end(); ++i)
        if(game->get_item(i) && q30_item_family(i) == ITYPE_BOTTLE)
        {
            long slot = itemsbuf[i].misc1;

            if(slot >= 0 && slot < BOTTLE_SLOTS)
                owned[slot] = true;
        }
}

void bottle_amounts(const Q30BottleType &bt, word *fill)
{
    for(int q = 0; q < 3; ++q)
    {
        int c = bt.counter[q];
        fill[q] = 0;

        if(c < 0 || c >= 32)
            continue;

        int max = game->get_maxcounter((byte)c), now = game->get_counter((byte)c);

        if(bt.flags & (1 << q))
            fill[q] = (bt.amount[q] == 100) ? (word)max : (word)((max / 100.0) * bt.amount[q]);
        else
            fill[q] = bt.amount[q];

        if(fill[q] + now > max)
            fill[q] = (word)(now < max ? max - now : 0);
    }
}

// upstream's do_refill_waitframe: the game holds still while the passive subscreen counts up
void refill_waitframe()
{
    put_passive_subscr(framebuf, &QMisc, 0, passive_subscreen_offset, false, 1);
    advanceframe(true);
}

// always: drinking takes its time even with nothing to fill (using a bottle; a revive only
// drinks when there is something to fill)
void drink(const Q30BottleType &bt, word *fill, int usesound, bool always)
{
    word max = fill[0];

    if(fill[1] > max)
        max = fill[1];

    if(fill[2] > max)
        max = fill[2];

    if(!max && !always)
        return;

    stop_sfx(g_misc_sfx[MSFX_LOWHEART]);

    if(usesound)
        sfx(usesound, pan(int(Link.getX())));

    for(int q = 0; q < 20; ++q)
        refill_waitframe();

    double inc = max / 60.0, extra[3] = { 0, 0, 0 };

    for(int q = 0; q < 60; ++q)
    {
        if(!(q % 6) && (fill[0] || fill[1] || fill[2]))
            sfx(g_misc_sfx[MSFX_REFILL]);

        for(int j = 0; j < 3; ++j)
        {
            extra[j] += inc;
            word f = (word)floor(extra[j]);
            extra[j] -= f;

            if(fill[j] > f)
            {
                fill[j] -= f;
                game->change_counter(f, (byte)bt.counter[j]);
            }
            else if(fill[j])
            {
                game->change_counter(fill[j], (byte)bt.counter[j]);
                fill[j] = 0;
            }
        }

        refill_waitframe();
    }

    for(int j = 0; j < 3; ++j)
        if(fill[j])
            game->change_counter(fill[j], (byte)bt.counter[j]);

    for(int q = 0; q < 20; ++q)
        refill_waitframe();
}

void bottle_cures(const Q30BottleType &bt)
{
    if(bt.flags & BT_CURESWJINX)
    {
        Link.setSwordClk(0);
        verifyAWpn();
    }

    if(bt.flags & BT_CUREITJINX)
        Link.setItemClk(0);
}

// upstream's startwpn case itype_bottle
void use_bottle(int itemid)
{
    const itemdata &itm = itemsbuf[itemid];
    const bool script_pays = itm.script != 0;   // movelink charges magic when it runs the item script

    if(!script_pays && !checkmagiccost(itemid))
    {
        if(g_misc_sfx[MSFX_ERROR])
            sfx(g_misc_sfx[MSFX_ERROR]);
        return;
    }

    if(script_pays && checkmagiccost(itemid))   // (its cooldown starts as its script is paid for)
        q30_start_cooldown(itemid);

    int bind = q30_bottle_slot((int)itm.misc1);

    if(bind <= 0 || bind > BOTTLE_TYPES)
        return;

    const Q30BottleType &bt = g_bottle_types[bind - 1];
    word fill[3];
    bottle_amounts(bt, fill);
    bool run = fill[0] || fill[1] || fill[2], check_jinxes = true;

    if(q30_quest_rule(251))     // qr_NO_BOTTLE_IF_ANY_COUNTER_FULL
    {
        for(int q = 0; q < 3; ++q)
            if(bt.counter[q] > -1)
            {
                check_jinxes = false;

                if(!fill[q])
                {
                    run = false;
                    break;
                }
            }
    }

    if(check_jinxes && (((bt.flags & BT_CURESWJINX) && Link.getSwordClk()) || ((bt.flags & BT_CUREITJINX) && Link.getItemClk())))
        run = true;

    if(!run && !(bt.flags & BT_ALLOWIFFULL))
        return;

    bottle_cures(bt);

    if(!script_pays)
        paymagiccost(itemid);

    if(!script_pays)
        q30_start_cooldown(itemid);

    drink(bt, fill, itm.usesound, true);
    q30_set_bottle_slot((int)itm.misc1, bt.next_type);
}
}

static int g_item_box[4];
static bool g_item_box_set = false;

static void bottle_rooms_clear()
{
    g_new_rooms.clear();
}

// ZC_Q255_DUMP_USE: the quest's bottle types, shops, starting contents and bottle shop screens
void q30_bottle_audit()
{
    for(int i = 0; i < BOTTLE_TYPES; ++i)
    {
        const Q30BottleType &t = g_bottle_types[i];

        if(t.name[0] || t.flags || t.next_type || t.counter[0] > -1)
            al_trace("bottle type %d '%.32s' counters %d/%d/%d amounts %d/%d/%d flags %x next %d\n", i + 1, t.name, t.counter[0], t.counter[1], t.counter[2],
                     t.amount[0], t.amount[1], t.amount[2], t.flags, t.next_type);
    }

    for(int i = 0; i < 256; ++i)
    {
        const Q30BottleShop &b = g_bottle_shops[i];

        if(b.fill[0] || b.name[0])
            al_trace("bottle shop %d '%.32s' fill %d/%d/%d price %d/%d/%d combo %d/%d/%d\n", i, b.name, b.fill[0], b.fill[1], b.fill[2],
                     b.price[0], b.price[1], b.price[2], b.comb[0], b.comb[1], b.comb[2]);
    }

    for(int i = 0; i < 256; ++i)
        if(g_init_bottle_slots[i])
            al_trace("bottle start slot %d holds %d\n", i, g_init_bottle_slots[i]);

    for(std::map<int, int>::const_iterator it = g_new_rooms.begin(); it != g_new_rooms.end(); ++it)
    {
        int map = it->first / MAPSCRS, scr = it->first % MAPSCRS, dm = -1, wscr = -1;

        for(int d = 0; d < MAXDMAPS && dm < 0; ++d)
            if(DMaps[d].map == map && scr < 128 && (scr & 15) - DMaps[d].xoff >= 0 && (scr & 15) - DMaps[d].xoff < 16)
            {
                dm = d;
                wscr = scr - DMaps[d].xoff;
            }

        al_trace("bottle room: map %d scr %d room %d catchall %d (dmap %d screen %d)\n", map, scr, it->second,
                 it->first < (int)TheMaps.size() ? (int)TheMaps[it->first].catchall : -1, dm, wscr);
    }

    al_trace("bottle sfx: lowheart %d refill %d error %d\n", g_misc_sfx[MSFX_LOWHEART], g_misc_sfx[MSFX_REFILL], g_misc_sfx[MSFX_ERROR]);

    for(size_t n = 0; n < TheMaps.size(); ++n)
    {
        const mapscr &m = TheMaps[n];
        long fam = q30_item_family(m.item);

        if((m.valid & mVALID) && m.hasitem && (fam == ITYPE_BOTTLE || fam == ITYPE_BOTTLEFILL))
            al_trace("bottle item placed: map %d scr %d item %d at %d,%d\n", (int)(n / MAPSCRS), (int)(n % MAPSCRS), m.item, m.itemx, m.itemy);
    }
}

void q30_bottles_clear()
{
    memset(g_bottle_types, 0, sizeof(g_bottle_types));
    memset(g_bottle_shops, 0, sizeof(g_bottle_shops));
    memset(g_init_bottle_slots, 0, sizeof(g_init_bottle_slots));    // the init section comes later
    g_item_box_set = false;

    for(int i = 0; i < BOTTLE_TYPES; ++i)
        for(int q = 0; q < 3; ++q)
            g_bottle_types[i].counter[q] = -1;

    // upstream's defaults for quests older than the misc sounds
    memset(g_misc_sfx, 0, sizeof(g_misc_sfx));
    g_misc_sfx[0] = WAV_ZN1GRASSCUT;    // sfxBUSHGRASS
    g_misc_sfx[MSFX_LOWHEART] = WAV_ER;
    g_misc_sfx[MSFX_HAMMERPOUND] = WAV_ZN1HAMMERPOST;
    g_misc_sfx[MSFX_REFILL] = WAV_MSG;
}

void q30_set_item_box(int xofs, int yofs, int w, int h)
{
    g_item_box[0] = xofs;
    g_item_box[1] = yofs;
    g_item_box[2] = w;
    g_item_box[3] = h;
    g_item_box_set = true;
}

// The item sprites' own side (items.cpp, item::item): 16x16 from their top left corner in a
// 2.55/3.0 quest without qr_OLD_ITEM_HITBOXES, as upstream; 2.53's boxes otherwise.
bool q30_new_item_hitboxes()
{
    return q30_active() && !q30_compat_rule(570);
}

// Items' own sprite sizes (upstream's itemdata overrideFLAGS with tilew, tileh, the hit box
// and draw offsets): the reader keeps them for items that set any flag.
struct Q30ItemSize
{
    dword flags;
    long v[9];      // hxofs, hyofs, hxsz, hysz, hzsz, xofs, yofs, tile width, tile height
};

static std::map<int, Q30ItemSize> g_item_sizes;

void q30_set_item_size(int item, dword flags, const long *v)
{
    if(item < 0)
        g_item_sizes.clear();
    else if(flags && v)
    {
        Q30ItemSize &s = g_item_sizes[item];
        s.flags = flags;
        memcpy(s.v, v, sizeof(s.v));
    }
    else
        g_item_sizes.erase(item);
}

bool q30_item_has_size(int item)
{
    return q30_active() && g_item_sizes.count(item) != 0;
}

// The same nine values of every item, flags or not, for scripts' itemdata (upstream keeps them
// in itemsbuf): what the reader gave, and what scripts wrote since, which also reaches the sizes
// above when the item has them.
static std::map<int, std::vector<long> > g_item_size_values;

void q30_keep_item_size_values(int item, const long *v)
{
    if(item < 0)
        g_item_size_values.clear();
    else
        g_item_size_values[item].assign(v, v + 9);
}

long q30_item_size_value(int item, int which)
{
    std::map<int, std::vector<long> >::const_iterator it = g_item_size_values.find(item);
    return (it == g_item_size_values.end() || which < 0 || which >= 9) ? 0 : it->second[which];
}

void q30_set_item_size_value(int item, int which, long v)
{
    if(item < 0 || which < 0 || which >= 9)
        return;

    std::vector<long> &all = g_item_size_values[item];

    if(all.size() != 9)
        all.assign(9, 0);

    all[which] = v;
    std::map<int, Q30ItemSize>::iterator it = g_item_sizes.find(item);

    if(it != g_item_sizes.end())
        it->second.v[which] = v;
}

// Each item's 3.0 record (the item reader's; upstream keeps these fields in itemsbuf).
Q30ItemRec::Q30ItemRec()
{
    weaprange = weapduration = duplicates = 0;
    drawlayer = 0;
    magiccosttimer[0] = magiccosttimer[1] = 0;
    pickup_litems = 0;
    pickup_litem_level = -1;
    cooldown = collectflags = power = 0;
    memset(wpn_misc_d, 0, sizeof(wpn_misc_d));
    memset(collect_initd, 0, sizeof(collect_initd));
}

static std::vector<Q30ItemRec> g_item_recs;

// The arguments of an item's pickup script (upstream's collect_scrconfig), into d
bool q30_collect_initd(int item, long *d)
{
    const Q30ItemRec *r = q30_item_rec(item);

    if(!r)
        return false;

    memcpy(d, r->collect_initd, sizeof(r->collect_initd));
    return true;
}

void q30_set_item_rec(int item, const Q30ItemRec *r)
{
    if(item < 0 || !r)
        g_item_recs.clear();
    else if(item < Q30_MAX_ITEMS)
    {
        if(g_item_recs.size() <= (size_t)item)
            g_item_recs.resize(item + 1);

        g_item_recs[item] = *r;
    }
}

Q30ItemRec *q30_item_rec(int item)
{
    return (q30_active() && item >= 0 && (size_t)item < g_item_recs.size()) ? &g_item_recs[item] : NULL;
}

// An item's weapon's imitate_weapon and default_defense (upstream's weap_data), for scripts:
// the item's record has them.
void q30_set_item_weapon_use(int item, int weapon, int defense)
{
    Q30ItemRec *r = item >= 0 ? q30_item_rec(item) : NULL;

    if(r)
    {
        r->weap.imitate_weapon = (byte)weapon;
        r->weap.default_defense = (byte)defense;
    }
}

int q30_item_weapon_use(int item, bool defense)
{
    const Q30ItemRec *r = q30_item_rec(item);
    return !r ? 0 : (defense ? r->weap.default_defense : r->weap.imitate_weapon);
}

// upstream's item::item (and putitem, in_place: drawn where it's put, with no playing field
// offset): an item with size flags is drawn and hit at the sizes they pick.
void q30_item_apply_size(sprite *s, int item, bool in_place)
{
    enum { TILE_W = 0x1, TILE_H = 0x2, HIT_W = 0x4, HIT_H = 0x8, HIT_Z = 0x10, HIT_X = 0x20, HIT_Y = 0x40,
           DRAW_X = 0x80, DRAW_Y = 0x100 };
    enum { QR_OLD_DRAWOFFSET = 319 };

    if(!q30_active() || g_item_sizes.empty())
        return;

    std::map<int, Q30ItemSize>::const_iterator it = g_item_sizes.find(item);

    if(it == g_item_sizes.end())
        return;

    const dword f = it->second.flags;
    const long *v = it->second.v;
    s->extend = 3;

    if(f & TILE_W) s->txsz = (int)v[7];
    if(f & TILE_H) s->tysz = (int)v[8];
    if(f & HIT_W) s->hxsz = (int)v[2];
    if(f & HIT_H) s->hysz = (int)v[3];
    if(f & HIT_Z) s->hzsz = (int)v[4];
    if(f & HIT_X) s->hxofs = (int)v[0];
    if(f & HIT_Y) s->hyofs = (int)v[1];
    if(f & DRAW_X) s->xofs = (int)v[5];
    if(f & DRAW_Y) s->yofs = (int)v[6] + (in_place ? 0 : (q30_quest_rule(QR_OLD_DRAWOFFSET) ? playing_field_offset : original_playing_field_offset));
}

// The item's hit box as its size flags set it (left as it is where they don't).
void q30_item_hit_box(int item, int &hxofs, int &hyofs, int &hxsz, int &hysz)
{
    enum { HIT_W = 0x4, HIT_H = 0x8, HIT_X = 0x20, HIT_Y = 0x40 };
    std::map<int, Q30ItemSize>::const_iterator it = g_item_sizes.find(item);

    if(!q30_active() || it == g_item_sizes.end())
        return;

    const dword f = it->second.flags;
    const long *v = it->second.v;

    if(f & HIT_W) hxsz = (int)v[2];
    if(f & HIT_H) hysz = (int)v[3];
    if(f & HIT_X) hxofs = (int)v[0];
    if(f & HIT_Y) hyofs = (int)v[1];
}

bool q30_item_box(bool big_hitbox, int *xofs, int *yofs, int *w, int *h)
{
    if(q30_compat_rule(570))    // qr_OLD_ITEM_HITBOXES, on for compat versions before 103
        return false;

    if(g_item_box_set)
    {
        *xofs = g_item_box[0];
        *yofs = g_item_box[1];
        *w = g_item_box[2];
        *h = g_item_box[3];
    }
    else
    {
        // upstream's defaults: the lower half of Link, or all of him with big hitboxes
        *xofs = 0;
        *yofs = big_hitbox ? 0 : 8;
        *w = 16;
        *h = big_hitbox ? 16 : 8;
    }

    return true;
}

void q30_set_bottle_type(int i, const Q30BottleType &t)
{
    if(i >= 0 && i < BOTTLE_TYPES)
        g_bottle_types[i] = t;
}

void q30_set_bottle_shop(int i, const Q30BottleShop &s)
{
    if(i >= 0 && i < 256)
        g_bottle_shops[i] = s;
}

void q30_set_init_bottle_slots(const byte *slots, int count)
{
    memset(g_init_bottle_slots, 0, sizeof(g_init_bottle_slots));

    for(int i = 0; slots && i < count && i < 256; ++i)
        g_init_bottle_slots[i] = slots[i];
}

void q30_set_misc_sfx(int i, int s)
{
    if(i >= 0 && i < MSFX_MAX)
        g_misc_sfx[i] = s;
}

int q30_misc_sfx(int i)
{
    return (i >= 0 && i < MSFX_MAX) ? g_misc_sfx[i] : 0;
}

void q30_note_room(int screen_index, int room)
{
    g_new_rooms[screen_index] = room;
}

bool q30_bottle_shop_here(int *shop)
{
    if(!q30_active())
        return false;

    std::map<int, int>::const_iterator it = g_new_rooms.find(currmap * MAPSCRS + currscr);

    if(it == g_new_rooms.end() || it->second != ROOM_BOTTLESHOP)
        return false;

    // (a catchall past the last bottle shop is an empty shop: q30_bottle_shop gives none for it,
    // as upstream 81b95a243 / 2.55.18's get_bottle_shop)
    if(shop)
        *shop = tmpscr[currscr >= 128 ? 1 : 0].catchall;

    return true;
}

const Q30BottleShop *q30_bottle_shop(int i)
{
    return (i >= 0 && i < 256) ? &g_bottle_shops[i] : NULL;
}

// scripts' bottledata and bottleshopdata (q30_scripts_data.h)
Q30BottleType *q30_bottle_type_edit(int i)
{
    return (i >= 0 && i < BOTTLE_TYPES) ? &g_bottle_types[i] : NULL;
}

Q30BottleShop *q30_bottle_shop_edit(int i)
{
    return (i >= 0 && i < 256) ? &g_bottle_shops[i] : NULL;
}

int q30_bottle_slot(int slot)
{
    if(!q30_active() || !game || slot < 0 || slot >= BOTTLE_SLOTS)
        return 0;

    bottles_ready();
    return game->get_generic((byte)(BOTTLE_GEN_FIRST + slot));
}

void q30_set_bottle_slot(int slot, int type)
{
    if(!q30_active() || !game || slot < 0 || slot >= BOTTLE_SLOTS)
        return;

    bottles_ready();
    game->set_generic((byte)type, (byte)(BOTTLE_GEN_FIRST + slot));
}

bool q30_has_bottle(int type)
{
    if(!q30_active() || !game)
        return false;

    bool owned[BOTTLE_SLOTS];
    owned_bottle_slots(owned);

    for(int s = 0; s < BOTTLE_SLOTS; ++s)
        if(owned[s] && q30_bottle_slot(s) == type)
            return true;

    return false;
}

int q30_fill_bottle(int type)
{
    if(!q30_active() || !game)
        return -1;

    bool owned[BOTTLE_SLOTS];
    owned_bottle_slots(owned);

    for(int s = 0; s < BOTTLE_SLOTS; ++s)
        if(owned[s] && q30_bottle_slot(s) == 0)
        {
            q30_set_bottle_slot(s, type);
            return s;
        }

    return -1;
}

int q30_bottle_item_for_slot(int slot)
{
    int unowned = -1;

    for(int i = 0; i < q30_items_end(); ++i)
        if(q30_item_family(i) == ITYPE_BOTTLE && itemsbuf[i].misc1 == slot)
        {
            if(game && game->get_item(i))
                return i;

            if(unowned < 0)
                unowned = i;
        }

    return unowned;
}

bool q30_is_bottle(int item)
{
    return q30_active() && item >= 0 && item < q30_items_end() && q30_item_family(item) == ITYPE_BOTTLE;
}

std::string q30_bottle_contents_name(int item)
{
    if(!q30_is_bottle(item))
        return std::string();

    int bind = q30_bottle_slot((int)itemsbuf[item].misc1);

    if(bind <= 0 || bind > BOTTLE_TYPES)
        return std::string("Empty");

    return std::string(g_bottle_types[bind - 1].name);
}

int q30_bottle_tile_offset(int item, int frames)
{
    if(!q30_is_bottle(item))
        return 0;

    return (frames ? frames : 1) * q30_bottle_slot((int)itemsbuf[item].misc1);
}

// upstream's fairy-in-a-bottle: at 0 life, each slot holding a type that revives is drunk
// in turn until Link has life again
bool q30_bottle_revive()
{
    if(!q30_active() || !game)
        return false;

    for(int slot = 0; slot < BOTTLE_SLOTS; ++slot)
    {
        int bind = q30_bottle_slot(slot);

        if(bind <= 0 || bind > BOTTLE_TYPES)
            continue;

        const Q30BottleType &bt = g_bottle_types[bind - 1];

        if(!(bt.flags & BT_AUTOONDEATH))
            continue;

        word fill[3];
        bottle_amounts(bt, fill);
        bottle_cures(bt);

        int itemid = q30_bottle_item_for_slot(slot);
        drink(bt, fill, itemid >= 0 ? itemsbuf[itemid].usesound : 0, false);
        q30_set_bottle_slot(slot, bt.next_type);

        if(game->get_life() > 0)
            return true;
    }

    return false;
}

static void do_mirror(int id);

int q30_startwpn(int itemid)
{
    if(!q30_active())
        return -1;

    if(q30_item_family(itemid) == ITYPE_BOTTLE)
    {
        use_bottle(itemid);
        return 0;
    }

    if(q30_item_family(itemid) == 273)  // itype_mirror
    {
        do_mirror(itemid);
        return 0;
    }

    if(q30_item_family(itemid) == 272)  // itype_bugnet: Link swings it (LinkClass::startwpn)
        return 2;

    bool glove = q30_item_family(itemid) == Q30_ITYPE_LIFTGLOVE;

    if(glove)
    {
        q30_do_liftglove(itemid, false);
        return 0;
    }

    if(g_lift_wpn && (g_lift_flags & LIFT_DIS_ITEMS))
        return 0;

    return -1;
}

static void lift_frame()
{
    if(g_lift_wpn)
        held_weapon_frame();

    if(g_lift_wpn)
    {
        if(Link.isSwimming() && (g_lift_flags & LIFT_DIS_SWIM) && !q30_version_rule(436))
            q30_drop_lift();
        else
            handle_lift(true);
    }
}

// upstream's readcombo_loop for quests from before a combo had its own weapon data, and its defaults for a combo
// with none: the lifted object is what its parent item makes when that is a bomb, else one that breaks as it lands
void q30_lift_weap_default(Q30Combo &c)
{
    Q30WeaponData &d = c.lift_weap;

    if(d.data_version >= 0)
        return;

    const int parent = c.lift_parent_item, family = parent > 0 && parent < q30_items_end() ? itemsbuf[parent].family : 0;
    const Q30ItemRec *r = family == itype_bomb || family == itype_sbomb ? q30_item_rec(parent) : NULL;

    if(r)
    {
        const byte glow = d.light_rads[0];
        d = r->weap;

        if(!(d.wflags & 0x200))     // (WFLAG_UPDATE_IGNITE_SPRITE)
        {
            d.flags |= 0x1;         // (wdata_glow_rad)
            d.light_rads[0] = glow;
        }
    }
    else
    {
        d.wflags |= 0x2;            // (WFLAG_BREAK_WHEN_LANDING)
        d.flags |= 0x1;
    }

    d.moveflags |= 0x3;             // (it falls, into pits too)

    if(c.liftflags & 0x40)
        d.wflags |= 0x4;            // (WFLAG_BREAK_ON_SOLID)

    d.data_version = 0;
}

// upstream's handle_passive_buttons, early in Link's frame (before his items read the buttons)
void q30_passive_buttons()
{
    if(!q30_active())
        return;

    if(Link.getAction() == none || Link.getAction() == walking || Link.getAction() == swimming)
        q30_do_liftglove(-1, true);
}

static void q30_add_combo_sprite(int x, int y, int spr);

void q30_draw_lift(BITMAP *dest)
{
    if(!g_lift_wpn || !q30_active())
        return;

    const fix oz = g_lift_wpn->z;
    const long ofz = g_lift_wpn->fakez;
    g_lift_wpn->z = oz + Link.getZ();
    g_lift_wpn->fakez = ofz + Link.fakez;
    g_lift_wpn->draw(dest);
    g_lift_wpn->z = oz;
    g_lift_wpn->fakez = ofz;
}

// ---- new dark rooms ------------------------------------------------------------------

static BITMAP *g_dark_mask = NULL;

// Lights, the darkness pass and the quest's lighting defaults: q30_scripts_light.h, after upstream's
// handle_lighting and draw_darkroom.
void q30_add_light(BITMAP *mask, int shape, int cx, int cy, int rad, int dir, bool wave);
void q30_darkness_dither(BITMAP *mask, int x0, int y0, int x1, int y1);
void q30_darkness_draw(BITMAP *dest, BITMAP *mask, int yofs, const Q30DarkArea *areas, int count);
void q30_darkness_view(int vx, int vy);
int q30_default_light_radius();

static void dark_shape(int cx, int cy, int shape, int rad, int dir = up, bool wave = true)
{
    if(rad > 0)
        q30_add_light(g_dark_mask, shape, cx, cy, rad, dir, wave);
}

static void dark_offset(int &cx, int &cy, int d, int offs)
{
    switch(d)
    {
    case up: cy -= offs; break;
    case down: cy += offs; break;
    case left: cx -= offs; break;
    case right: cx += offs; break;
    }
}

static void torch_light(const Q30Combo *c, int cx, int cy)
{
    int d = a_int(c->attributes[10]);
    int offs = a_int(c->attributes[11]);

    if(offs)
        dark_offset(cx, cy, d, offs);

    dark_shape(cx, cy, a_int(c->attributes[9]), a_int(c->attributes[8]), d);
}

// an FFC's centre on its screen (upstream's ffc x + ffEffectWidth / 2)
static void dark_ffc_centre(const mapscr *s, int i, int &x, int &y)
{
    x = q30_zfix_int(s->ffx[i]) + ((s->ffwidth[i] & 63) + 1) / 2;     // (upstream: x.getInt())
    y = q30_zfix_int(s->ffy[i]) + ((s->ffheight[i] & 63) + 1) / 2;
}

// The new dark room over the playing field (upstream's draw_screen darkness and draw_darkroom, and
// scrollscr_handle_dark). The mask is the view; view[0..n) are the screens it shows, each with its
// top-left on the view (ox, oy), dark or lit by its own flags, with its own dither and
// transparency; near_view[0..m) the screens whose torches light it (the same coordinates). (vx, vy)
// is the view's top-left from the current screen's (the dither patterns stay put on the map;
// scripts' lights and sprites' glow are in the current screen's coordinates), (lx, ly) Link's
// top-left on the view (his lantern).
static void draw_darkness_view(BITMAP *dest, const Q30ViewScreen *view, int n, const Q30ViewScreen *near_view, int m,
                               int vx, int vy, int lx, int ly)
{
    bool any_dark = false;

    for(int i = 0; i < n; ++i)
        any_dark |= screen_dark(view[i].base, view[i].old_scroll);

    if(!any_dark)
        return;

    if(!g_dark_mask)
    {
        g_dark_mask = create_bitmap_ex(8, 256, 176);

        if(!g_dark_mask)
            return;
    }

    q30_darkness_view(vx, vy);
    clear_to_color(g_dark_mask, 1);

    // ZC_Q30_LIGHTLOG (tests): the screens in view and their dark flags, every 50th frame
    static const bool log = getenv("ZC_Q30_LIGHTLOG") != NULL;

    if(log && frame % 50 == 0)
        for(int i = 0; i < n; ++i)
            al_trace("q30 lightlog: frame %d view screen %d at %d,%d: flags %x flags9 %x\n", frame, i, view[i].ox, view[i].oy,
                     (int)view[i].base->flags, (int)view[i].base->flags9);

    enum { FDARK_DITHER = 0x08, FDARK_TRANS = 0x10 };
    Q30DarkArea areas[Q30_VIEW_SCREENS];

    for(int i = 0; i < n; ++i)
    {
        const mapscr *s = view[i].base;
        Q30DarkArea &a = areas[i];
        a.x0 = view[i].ox;
        a.y0 = view[i].oy;
        a.x1 = a.x0 + 256;
        a.y1 = a.y0 + 176;
        a.trans = (s->flags9 & FDARK_TRANS) != 0;

        if(!screen_dark(s, view[i].old_scroll))
            rectfill(g_dark_mask, a.x0, a.y0, a.x1 - 1, a.y1 - 1, 0);     // a lit screen
        else if(s->flags9 & FDARK_DITHER)
            q30_darkness_dither(g_dark_mask, a.x0, a.y0, a.x1, a.y1);
    }

    for(int i = 0; i < m; ++i)
    {
        const int ox = near_view[i].ox, oy = near_view[i].oy;

        for(int lyr = 0; lyr <= 6; ++lyr)
        {
            const mapscr *s = lyr ? &near_view[i].layers[lyr - 1] : near_view[i].base;

            if(lyr && (!s->valid || s->data.empty()))
                continue;

            for(int pos = 0; pos < 176 && pos < (int)s->data.size(); ++pos)
            {
                const Q30Combo *c = q30_combo(s->data[pos]);

                if(c && c->type == Q30C_TORCH)
                    torch_light(c, ox + (pos & 15) * 16 + 8, oy + (pos >> 4) * 16 + 8);
            }
        }

        const mapscr *b = near_view[i].base;

        for(int k = 0; k < b->ffc_count(); ++k)
        {
            const Q30Combo *c = b->ffdata[k] ? q30_combo(b->ffdata[k]) : NULL;

            if(c && c->type == Q30C_TORCH)
            {
                int fx, fy;
                dark_ffc_centre(b, k, fx, fy);
                torch_light(c, ox + fx, oy + fy);
            }
        }
    }

    // a torch being pushed (upstream's movingblock::handle_sprlighting)
    if(q30_any_room_dark() && mblock2.clk > 0)
    {
        const Q30Combo *c = q30_combo(mblock2.bcombo);

        if(c && c->type == Q30C_TORCH)
            torch_light(c, int(mblock2.x) + 8 - vx, int(mblock2.y) + 8 - vy);
    }

    int lamp = q30_current_item_paid(Q30_ITYPE_LANTERN);

    if(lamp >= 0)
    {
        q30_pay_item_costs(lamp, false, true);  // (it takes its costs that have a timer, each so many frames)

        int hx = lx + 8, hy = ly + 8;
        dark_offset(hx, hy, Link.getDir(), itemsbuf[lamp].misc3);
        // (a lantern with its first flag set doesn't follow the light wave)
        dark_shape(hx, hy, itemsbuf[lamp].misc1, itemsbuf[lamp].misc2, Link.getDir(), !(itemsbuf[lamp].flags & ITEM_FLAG1));
    }

    q30_script_lights(g_dark_mask, vx, vy);     // q30_scripts_light.h: lights scripts drew, sprites' glow (Link's fire, q30_weapon_default_moveflags)
    q30_darkness_view(0, 0);

    // ZC_Q30_DARKDUMP=folder (tests): the mask of frame N as dark_<N>.bmp (white lit, grey the
    // ring, black dark), every 50th frame
    static const char *dump = getenv("ZC_Q30_DARKDUMP");

    if(dump && frame % 50 == 0)
    {
        PALETTE pal;
        memset(pal, 0, sizeof(pal));
        pal[0].r = pal[0].g = pal[0].b = 63;
        pal[2].r = pal[2].g = pal[2].b = 32;
        char path[1024];
        snprintf(path, sizeof(path), "%s/dark_%d.bmp", dump, frame);
        save_bmp(path, g_dark_mask, pal);
    }

    // script drawing under and over the darkness (upstream draw_darkroom)
    q30_draw_script_layer(dest, Q30_SPLAYER_DARKROOM_UNDER);
    q30_darkness_draw(dest, g_dark_mask, playing_field_offset, areas, n);
    q30_draw_script_layer(dest, Q30_SPLAYER_DARKROOM_OVER);
}

// Screen->Lit in a 2.55/3.0 quest (ffscript.cpp): upstream's get_lights / set_lights. Setting it
// sets region_is_lit to the opposite (under qr_NEW_DARKROOM that flips which screens are dark);
// without the rule the palette is lit or darkened as in 2.53 too. Reading it gives
// !region_is_lit, or with old dark rooms also true while a lasting fire keeps the room lit.
bool q30_stays_lit();   // pal.cpp

bool q30_get_lights()
{
    return new_darkroom_rule() ? !g_region_lit : (!g_region_lit || q30_stays_lit());
}

void q30_set_lights(bool state)
{
    g_region_lit = !state;

    if(!new_darkroom_rule())
    {
        naturaldark = !state;
        lighting(false, false);
    }

    q30_dark_decide();
}

bool q30_any_room_dark()
{
    return g_any_dark;
}

// (loadscr's end, and each switching of the lights)
void q30_dark_decide()
{
    g_any_dark = screen_dark(&tmpscr[0]);

    for(int i = q30_region_on() ? q30_region_screens_wide() * q30_region_screens_high() : 0; i-- > 0 && !g_any_dark; )
    {
        const int scr = q30_region_index_screen(i);
        const mapscr *s = scr < 0 || scr == currscr ? NULL : q30_region_ffc_table(scr);
        g_any_dark = s && screen_dark(s);
    }
}

// loadscr's, as a new screen loads (not another screen of its region): upstream's loadscr clears
// region_is_lit; a scroll's old screen keeps what it had (scrollscr's scrolling_region_is_lit)
void q30_dark_screen_loaded()
{
    g_scroll_region_lit = g_region_lit;
    g_region_lit = false;

    // ZC_Q30_DARKSCAN (tests): the quest's dark screens with a torch combo, once, to pick test spots
    static bool scanned = false;

    if(!scanned && getenv("ZC_Q30_DARKSCAN") && q30_active())
    {
        scanned = true;
        al_trace("test: darkscan new_darkroom %d\n", new_darkroom_rule() ? 1 : 0);

        for(size_t n = 0; n < TheMaps.size(); ++n)
        {
            const mapscr &m = TheMaps[n];
            int torches = 0;

            if(!(m.valid & mVALID) || !(m.flags & fDARK))
                continue;

            for(int lyr = 0; lyr <= 6; ++lyr)
            {
                const int at = lyr ? (m.layermap[lyr - 1] - 1) * MAPSCRS + m.layerscreen[lyr - 1] : (int)n;

                if(lyr && (!m.layermap[lyr - 1] || at < 0 || at >= (int)TheMaps.size()))
                    continue;

                const mapscr &l = TheMaps[at];

                for(int pos = 0; pos < 176 && pos < (int)l.data.size(); ++pos)
                {
                    const Q30Combo *c = q30_combo(l.data[pos]);
                    torches += c && c->type == Q30C_TORCH;
                }
            }

            al_trace("test: darkscan map %d screen %02X flags9 %x torches %d\n", (int)(n / MAPSCRS) + 1, (int)(n % MAPSCRS),
                     (int)m.flags9, torches);
        }
    }
}

// Where the darkness goes: with qr_NEWDARK_L6 right over layer 6, under the strings and the
// passive subscreen (late false); without it after the subscreen, a layer 6 string and layer 7's
// script drawing, which it darkens too (late true: upstream's draw_screen_post_passive_subscreen
// and scrollscr's second scrollscr_handle_dark).
enum { qr30_NEWDARK_L6 = 238 };

static bool darkness_here(bool late)
{
    return q30_active() && rule(qr30_NEW_DARKROOM) && rule(qr30_NEWDARK_L6) != late;
}

// draw_screen's: the screen Link is on, or in a scrolling region every screen the camera shows,
// lit by torches up to 128 pixels outside the view (positions from the current screen's top-left
// less the camera, (cx, cy); 0 outside regions).
void q30_draw_darkness(BITMAP *dest, bool late)
{
    if(!darkness_here(late))
        return;

    int cx, cy;
    q30_region_camera(0, 0, &cx, &cy);

    Q30ViewScreen view[Q30_VIEW_SCREENS], near_view[Q30_VIEW_SCREENS];
    const int n = q30_region_view_screens(view, 0), m = q30_region_view_screens(near_view, 128);

    for(int i = 0; i < n; ++i)
        view[i].ox -= cx, view[i].oy -= cy;

    for(int i = 0; i < m; ++i)
        near_view[i].ox -= cx, near_view[i].oy -= cy;

    draw_darkness_view(dest, view, n, near_view, m, cx, cy, int(Link.getX()) - cx, int(Link.getY()) - cy);
}

// A scroll's (LinkClass::scrollscr, at its view sx, sy): the old and the new screen, and the
// screens beside them a 3.0 scroll's view shows, each dark or lit (upstream draws the darkness
// through the scroll; 2.53's lighting only fades the palette).
void q30_draw_scroll_darkness(BITMAP *dest, int sx, int sy, bool late)
{
    if(!darkness_here(late))
        return;

    Q30ViewScreen view[Q30_VIEW_SCREENS];
    int vx, vy, lx, ly;
    const int n = q30_scroll_view_screens(view, sx, sy, &vx, &vy, &lx, &ly);

    if(n > 0)
        draw_darkness_view(dest, view, n, view, n, vx, vy, lx, ly);
}

// ---- level-specific CSets 1, 5, 7 and 8 ------------------------------------------------
// Upstream's loadlvlpal: with the rule "CSet N is level-specific" (qr_CSET1_LEVEL, 5, 7, 8) the
// level palette also brings its own copy of that CSet (the 4 past its 13, q255_media.cpp's
// q255_level_cset), and the fades don't put the main palette's CSet 5 back over it.
enum { Q30_QR_CSET1_LEVEL = 303 };     // then CSet 5's, 7's and 8's rules

byte *q255_level_cset(int level, int k);
extern void (*q30_level_csets_hook)(int level);
extern bool (*q30_cset_from_level_hook)(int cset);
extern bool (*q30_new_darkroom_hook)();
extern void (*q30_fade_csets_hook)(int pos);

static const int g_level_csets[4] = { 1, 5, 7, 8 };

static void level_csets(int level)
{
    for(int k = 0; k < 4; ++k)
    {
        byte *si = q30_quest_rule(Q30_QR_CSET1_LEVEL + k) ? q255_level_cset(level, k) : NULL;

        if(!si)
            continue;

        for(int i = 0; i < 16; ++i, si += 3)
            RAMpal[CSET(g_level_csets[k]) + i] = _RGB(si);
    }
}

static bool cset_from_level(int cset)
{
    for(int k = 0; k < 4; ++k)
        if(g_level_csets[k] == cset)
            return q30_quest_rule(Q30_QR_CSET1_LEVEL + k) && q255_level_cset(0, k) != NULL;

    return false;
}

// pal.cpp's fades: "Fade CSet 1", 7, 8 and 9 (upstream's qr_FADECS1 on). CSet 9 always comes with the
// level palette.
static void fade_csets(int pos)
{
    enum { QR_FADECS1 = 307 };  // then CSet 7's, 8's and 9's rules
    static const int csets[4] = { 1, 7, 8, 9 };

    if(!q30_active())
        return;

    for(int k = 0; k < 4; ++k)
    {
        if(!q30_quest_rule(QR_FADECS1 + k))
            continue;

        const int cs = csets[k];

        if(cs != 9 && !cset_from_level(cs))
            loadpalset(cs, cs);

        if(pos >= 0)
            fade_interpolate(RAMpal, black_palette, RAMpal, pos, CSET(cs), CSET(cs) + 15);
    }
}

// pal.cpp's lighting: the new dark rooms never fade the palette (upstream's lighting sets its
// new state to lit with qr_NEW_DARKROOM)
static bool new_darkroom()
{
    return q30_active() && rule(qr30_NEW_DARKROOM);
}

bool q30_new_darkroom() { return new_darkroom(); }

namespace
{
struct InstallPaletteHooks
{
    InstallPaletteHooks()
    {
        q30_level_csets_hook = level_csets;
        q30_cset_from_level_hook = cset_from_level;
        q30_new_darkroom_hook = new_darkroom;
        q30_fade_csets_hook = fade_csets;
    }
} install_palette_hooks;
}

// The lighting code still darkens the palette for an fDARK screen; new dark rooms
// show the screen in full colour under the overlay.
static void new_darkroom_palette()
{
    if(rule(qr30_NEW_DARKROOM) && (darkroom || naturaldark))
    {
        darkroom = false;
        naturaldark = false;
        loadlvlpal(DMaps[currdmap].color);

        if(get_bit(quest_rules, qr_FADECS5) && !cset_from_level(5))
            loadpalset(5, 5);

        fade_csets(-1);
    }
}

// ---- cutscene locks -----------------------------------------------------------------

static bool g_cutscene = false, g_cutscene_nof6 = false;
static long g_cutscene_btns = 0;
static int g_cutscene_err = 0;

void q30_cutscene_flags(const Q30Combo *c)
{
    if(c->usrflags & 0x1)
    {
        g_cutscene = false;
        return;
    }

    g_cutscene = true;
    g_cutscene_btns = c->attributes[0];
    g_cutscene_nof6 = (c->usrflags & 0x2) != 0;
    g_cutscene_err = a_int(c->attributes[8]);
}

void q30_cutscene_clear()
{
    g_cutscene = false;
}

// ---- cutscene effects ---------------------------------------------------------------

namespace
{

enum { CUTEFF_WALK, CUTEFF_CAMERA };    // (attribute 9)

// the combo an effect came from: it may be on a screen of the region Link has left by the time it ends
struct CutEffect { int kind, scr, layer, pos, ffc, cid; };
CutEffect g_cut_walk = { CUTEFF_WALK, 0, 0, 0, -1, 0 }, g_cut_camera = { CUTEFF_CAMERA, 0, 0, 0, -1, 0 };

// (attributes 1-3 of a walk: x, y, speed; flags 1 and 2: x and y are from the combo's place, or from Link's)
void cutscene_effect(const H &h, const Q30Combo *c)
{
    const int kind = a_int(c->attributes[8]);
    const CutEffect from = { kind, currscr, h.layer, h.pos, h.is_ffc() ? h.ffc : -1, h_data(h) };
    const int ox = q30_region_offset_x() * 10000, oy = q30_region_offset_y() * 10000;
    int cx, cy;     // its centre, in region pixels

    if(h.is_ffc())
    {
        int w, ht;
        h_size(h, w, ht);
        cx = int(tmpscr[0].ffx[h.ffc]) + ox + w / 2 * 10000;
        cy = int(tmpscr[0].ffy[h.ffc]) + oy + ht / 2 * 10000;
    }
    else
    {
        cx = ((h.pos & 15) * 16 + 8) * 10000 + ox;
        cy = ((h.pos >> 4) * 16 + 8) * 10000 + oy;
    }

    if(kind == CUTEFF_WALK)
    {
        int x = int(c->attributes[0]), y = int(c->attributes[1]);

        if(c->usrflags & 0x1)
        {
            x += cx - 80000;
            y += cy - 80000;
        }
        else if(c->usrflags & 0x2)
        {
            if(q30_scroll_on())     // where the scroll will put him
            {
                x += q30_scroll_data(Q30_SCROLL_NEW_HERO_X) * 10000;
                y += q30_scroll_data(Q30_SCROLL_NEW_HERO_Y) * 10000;
            }
            else
            {
                x += (int)floor(double(Link.x) * 10000 + 0.5) + ox;
                y += (int)floor(double(Link.y) * 10000 + 0.5) + oy;
            }
        }

        g_cut_walk = from;
        Link.q30_start_autowalk(x, y);
    }
    else if(kind == CUTEFF_CAMERA)
    {
        int a[7];

        for(int i = 0; i < 7; ++i)
            a[i] = int(c->attributes[i]);

        if(q30_camera_effect_start(a, c->usrflags, cx, cy))
            g_cut_camera = from;
    }
}

int cut_causes_here(int, int, void *ctx)
{
    const CutEffect &e = *(const CutEffect *)ctx;
    const H h = e.ffc >= 0 ? H(e.ffc) : H(e.layer, e.pos);

    if(!h_scr(h) || (h.is_ffc() && h.ffc >= tmpscr[0].ffc_count()) || h_data(h) != e.cid)
        return 0;

    const Q30Combo *c = q30_combo(e.cid);

    if(c && c->type == Q30C_CUTSCENEEFFECT && a_int(c->attributes[8]) == e.kind)
        execute(h, cond_flag, (void *)(intptr_t)Q30TF_CMBTYPECAUSES);

    return 0;
}

void cut_causes(CutEffect e)    // (its own copy: the triggers may start another)
{
    if(e.scr == currscr)
        cut_causes_here(0, 0, &e);
    else if(q30_region_on())
        q30_region_point((e.scr % 16 - currscr % 16) * 256 + 128, (e.scr / 16 - currscr / 16) * 176 + 88, cut_causes_here, &e);
}

} // namespace

void q30_autowalk_causes() { cut_causes(g_cut_walk); }
void q30_camera_causes() { cut_causes(g_cut_camera); }

int q30_autowalk_speed()
{
    const Q30Combo *c = q30_combo(g_cut_walk.cid);
    return c && c->type == Q30C_CUTSCENEEFFECT && a_int(c->attributes[8]) == CUTEFF_WALK ? int(c->attributes[2]) : 0;
}

// F6 while a cutscene that refuses it goes on: only its error sound (upstream's onTryQuit)
bool q30_cutscene_blocks_f6()
{
    if(!g_cutscene || !g_cutscene_nof6 || !q30_active())
        return false;

    q30_sfx_no_repeat(g_cutscene_err, 128);
    return true;
}

// The buttons the cutscene doesn't allow read as up, for the scripts and the messages too. (Not
// in a save menu, where Playing is off: the player must be able to choose.)
void q30_cutscene_input()
{
    if(!g_cutscene || !q30_active() || !Playing)
        return;

    if(game->get_life() <= 0)
    {
        g_cutscene = false;     // a dead Link must be able to continue
        return;
    }

    bool blocked = false;

    for(int q = 0; q < 18; ++q)
    {
        if(control_state[q] && !(g_cutscene_btns & (1L << q)))
        {
            control_state[q] = false;
            blocked = true;
        }
    }

    if(blocked)
        q30_sfx_no_repeat(g_cutscene_err, 128);
}

// ---- flags at a position, past 2.53's range ---------------------------------------------

static bool layer_has_flag(const H &h, int flag)
{
    const mapscr *m = h_scr(h);

    if(!m)
        return false;

    if(q30_combo_flag(h_data(h)) == flag)
        return true;

    return m->sflag[h.pos] == flag;
}

static bool flag_at_point(int x, int y, int flag, int maxlayer)
{
    if(x < 0 || y < 0 || x > 255 || y > 175)
        return false;

    int pos = ((y >> 4) << 4) + (x >> 4);

    for(int l = 0; l <= maxlayer; ++l)
        if(layer_has_flag(H(l, pos), flag))
            return true;

    return false;
}

enum { Q30MF_SIDEVIEWLADDER = 161, Q30MF_SIDEVIEWPLATFORM = 162, Q30MF_UNSAFEGROUND_SENS = 167, Q30MF_UNSAFEGROUND = 168 };

bool q30_sideview_platform_at(int x, int y)
{
    if(!q30_active())
        return false;

    if(flag_at_point(x, y, Q30MF_SIDEVIEWPLATFORM, 2))
        return true;

    return flag_at_point(x, y, Q30MF_SIDEVIEWLADDER, 2) && !flag_at_point(x, y - 16, Q30MF_SIDEVIEWLADDER, 2);
}

// upstream's is_starting_pos: no enemy is placed where the screen or its combo has the "No Enemy
// Spawn" flag (mfNOENEMYSPAWN, 163)
bool q30_no_enemy_spawn_at(int x, int y)
{
    return q30_active() && flag_at_point(x, y, 163, 0);
}

// upstream's isSVLadder
bool q30_sideview_ladder_at(int x, int y)
{
    return q30_active() && flag_at_point(x, y, Q30MF_SIDEVIEWLADDER, 2);
}

bool q30_unsafe_ground(int x, int y)
{
    if(!q30_active())
        return false;

    for(int px = x; px <= x + 15; px += 15)
        for(int py = y + 8; py <= y + 15; py += 7)
            if(flag_at_point(px, py, Q30MF_UNSAFEGROUND_SENS, 6))
                return true;

    return flag_at_point(x + 8, y + 12, Q30MF_UNSAFEGROUND, 6);
}

// 2.55/3.0 quests without upstream's qr_OLD_RESPAWN_POINTS (its readrules turns that on for quests
// from before the rule): a fall or a drowning puts Link back on the last safe ground he stood on,
// not where he came on the screen (LinkClass::q30_keep_respawn_point).
bool q30_new_respawn_points()
{
    extern dword q255_compat_rule_version;
    return q30_active() && !q30_quest_rule(254) && q255_compat_rule_version >= 11;
}

// What link.cpp can't see of upstream's HeroClass::set_respawn_point: no respawn point where a
// trigger fixed it, on a pit's edge, on sliding ice or on "unsafe ground" flags.
bool q30_respawn_unsafe(int x, int y)
{
    return g_respawn_forced || pit_check_slide() != -1 || g_sliding || q30_unsafe_ground(x, y);
}

// ---- switch hook ---------------------------------------------------------------------
// Upstream's switch (HeroClass::doSwitchHook and the switch part of HeroClass::animate,
// the hook head in weapon::animate and onhit, enemy::defend's edSWITCH, trigger_switchhookblock
// for FFCs, the switch hook's item grab). When the tip reaches a switchable combo, an enemy,
// a grabbable item or an FFC showing a switch-hook block, Link is held for the switch's length
// and he and the target change places half-way through. The hook (head, handle, chain) stays
// out, held still, until the switch ends; with an enemy, item or FFC it turns round at the
// swap. Link, the hook and a switched enemy or item flicker or rise with the switch's style
// (sprite.cpp's q30_sprite_switch_hook); combos don't, as upstream's don't.

static const int Q30_ITYPE_SWITCHHOOK = 274;
enum { SWSTYLE_POOF, SWSTYLE_FLICKER, SWSTYLE_RISE };
enum { Q30_SPR_FALL = 0, Q30_SPR_SWITCHPOOF = 3 };
enum { MSFX_SWITCHED_SND = 1 };
enum { FILE_edNORMAL = 0, FILE_edHALF = 1, FILE_edQUARTER = 2, FILE_ed1HKO = 14, FILE_ed2x = 16, FILE_ed3x = 17,
       FILE_ed4x = 18, FILE_edSWITCH_DEF = 51 };
enum { FILE_DEF_SLOTS = 41, FILE_DEF_SWITCHHOOK = 36 };

static int g_misc_sprites[256];
static std::map<int, int> g_item_usesound2;
static long g_init_switch_style = 0;
static std::map<int, std::vector<byte> > g_guy_defenses;

struct Q30Switch
{
    bool active;
    int clk, maxtime, style;
    int target;             // the combo position being switched, or -1
    int layerbits;          // 1<<q: layer q switches; 1<<(q+8): its combo comes back
    int item;               // the hook, or -1
    int cost_item;          // paid at the swap ("Cost on Swap"), or -1
    int64_t enemy_uid;      // the enemy being switched, or 0
    int ex, ey;             // where that enemy is held
    int64_t item_uid;       // the item sprite being switched, or 0
    int ix, iy;             // where it is held
    int ffc;                // the FFC being switched, or -1
};

static Q30Switch g_sw;
static int g_sw_pending_cost = -1;

static void sw_clear()
{
    memset(&g_sw, 0, sizeof(g_sw));
    g_sw.target = g_sw.item = g_sw.cost_item = g_sw.ffc = -1;
}

// ZC_SW_DEBUG: logs each switch and each block it puts down
static bool sw_debug()
{
    static int on = -1;

    if(on < 0)
        on = getenv("ZC_SW_DEBUG") ? 1 : 0;

    return on != 0;
}

int q30_misc_sprite(int i)
{
    return (i >= 0 && i < 256) ? g_misc_sprites[i] : 0;
}

void q30_set_misc_sprite(int i, int spr)
{
    if(i >= 0 && i < 256)
        g_misc_sprites[i] = spr;
}

void q30_set_item_usesound2(int item, int s)
{
    if(item < 0)
        g_item_usesound2.clear();
    else if(s)
        g_item_usesound2[item] = s;
    else
        g_item_usesound2.erase(item);
}

static int item_usesound2(int item)
{
    std::map<int, int>::const_iterator it = g_item_usesound2.find(item);
    return it == g_item_usesound2.end() ? 0 : it->second;
}

int q30_item_usesound2(int item)
{
    return item_usesound2(item);
}

// ---- the Magic Mirror (upstream HeroClass::doMirror, mirrorBonk, the mirror portal) ----------
// The warps take a DMap-relative screen and add the DMap's x offset themselves; the portal's
// screens are DMap-relative, its position relative to its screen (upstream's 05c4e1fed).

extern int skipcont;

static const int Q30_MF_NOMIRROR = 166;             // mfNOMIRROR
static const dword Q30_DMF_MIRRORCONTINUE = 0x200000;
static const byte Q30_FDISABLE_MIRROR = 0x20;      // screen flags9

// upstream HASFLAG_ANY: the flag on the screen or any layer, placed or in the combo
static bool flag_anywhere(int flag, int pos)
{
    if(pos < 0 || pos > 175)
        return false;

    for(int layer = 0; layer < 7; ++layer)
    {
        const mapscr &m = layer ? tmpscr2[layer - 1] : tmpscr[0];

        if(!m.valid)
            continue;

        if(m.sflag[pos] == flag || q30_combo_flag(m.data[pos]) == flag)
            return true;
    }

    return false;
}

static void item_error()
{
    if(g_misc_sfx[MSFX_ERROR])
        sfx(g_misc_sfx[MSFX_ERROR]);
}

// upstream's item_error for LinkClass::startwpn: an item Link can't pay for sounds the quest's
// error sound (none for 2.53 quests); ZC_Q30_BTNSEL=1 logs each one
void q30_item_error()
{
    if(!q30_active())
        return;

    static const bool log = getenv("ZC_Q30_BTNSEL") != NULL;

    if(log)
        al_trace("q30 btnsel: frame %d item error, sfx %d\n", frame, g_misc_sfx[MSFX_ERROR]);

    item_error();
}

// upstream FFCore.warp_player(wtIWARP, dmap, scr, -1, -1, effect, sound, 0, -1): an instant
// warp that keeps Link where he stands (2.53's pit warp does that through didpit)
static void mirror_warp(int dmap, int scr, int effect, int sound)
{
    static const int by_effect[5] = { wtIWARP, wtIWARPZAP, wtIWARPWAVE, wtIWARPBLK, wtIWARPOPEN };
    mapscr &m = tmpscr[currscr < 128 ? 0 : 1];

    m.sidewarpdmap[0] = dmap;
    m.sidewarpscr[0] = scr;
    m.sidewarptype[0] = (effect >= 0 && effect < 5) ? by_effect[effect] : wtIWARP;
    m.sidewarpoverlayflags &= ~1;
    didpit = true;
    pitx = int(Link.getX());
    pity = int(Link.getY());

    if(sound)
        sfx(sound);

    Link.dowarp(1, 0);
}

// upstream's go_respawn_point (link.cpp's drowning end, 2.55/3.0 with the newer respawn points):
// FFCore.warp_player(wtIWARP, respawn_dmap, respawn_scr - xoff, -1, -1, 0, 0, NOSTEPFORWARD, -1)
// back to a respawn point on another screen, Link already at its position
void q30_respawn_warp(int dmap, int scr)
{
    if(dmap >= 0 && dmap < MAXDMAPS)
        mirror_warp(dmap, scr, 0, 0);
}

// upstream mirrorBonk: true where Link can't stand after a mirror warp (solid, deep water, a pit)
static bool mirror_bonk()
{
    const int x = int(Link.getX()), y = int(Link.getY());
    const int fy = y + (get_bit(quest_rules, qr_LTTPCOLLISION) ? 0 : 8);
    const bool solid = _walkflag(x, fy, 2) || _walkflag(x + 15, fy, 1);
    const bool water = iswater(MAPCOMBO(x + 8, y + 12)) && !current_item(itype_flippers);
    const bool pit = pit_cid_at(x + 8, y + 12) != 0;

    if(getenv("ZC_EVENTLOG") && (solid || water || pit))
        al_trace("q30 mirror: landing at %d,%d: solid %d (%d %d %d) water %d pit %d, combo %d type %d\n", x, y, solid, _walkflag(x, fy, 1),
                 _walkflag(x + 8, fy, 1), _walkflag(x + 15, fy, 1), water, pit, MAPCOMBO(x + 8, y + 12), q30_combo_type(MAPCOMBO(x + 8, y + 12)));

    return solid || water || pit;
}

// the portal standing on this screen (upstream's mirror_portal), not saved: a sprite of the
// scripts' portals (q30_scripts_sys.h)
bool q30_mirror_sprite_loaded();
void q30_mirror_sprite_load(int destdmap, int destscr, int effect, int sound, int spr, int srcscr, double x, double y);
int q30_mirror_sprite_frame();
void q30_mirror_sprite_draw(BITMAP *dest);

// the screen the portal stands on (srcscr is DMap-relative)
static int portal_screen()
{
    return g_portal.srcscr + DMaps[g_portal.srcdmap].xoff;
}

// on that screen, or on another screen of its scrolling region (upstream keeps it in region pixels)
static bool portal_here()
{
    return g_portal.srcdmap >= 0 && currdmap == g_portal.srcdmap && q30_region_screen_index(portal_screen()) >= 0 &&
           g_portal.destdmap >= 0 && g_portal.destdmap < MAXDMAPS;
}

// its position on the current screen
static int portal_x() { return g_portal.x + (portal_screen() % 16 - currscr % 16) * 256; }
static int portal_y() { return g_portal.y + (portal_screen() / 16 - currscr / 16) * 176; }

// upstream's load_portal: the saved portal stands on this screen, or the screen has none
static void portal_load()
{
    if(portal_here())
        q30_mirror_sprite_load(g_portal.destdmap, g_portal.destscr, g_portal.warpfx, g_portal.sfx, g_portal.spr, portal_screen(),
                               portal_x() + g_portal.xf / 10000.0, portal_y() + g_portal.yf / 10000.0);
    else
        q30_mirror_sprite_load(-1, 0, 0, 0, 0, 0, 0, 0);
}

// A warp the mirror or its portal made that lands somewhere Link can't stand goes back.
struct MirrorUndo
{
    int lastentrance, lastentrance_dmap, cont_scr, cont_dmap, dmap, scr, x, y;
};

static MirrorUndo mirror_undo_point()
{
    MirrorUndo u = { lastentrance, lastentrance_dmap, game->get_continue_scrn(), game->get_continue_dmap(),
                     currdmap, currscr, int(Link.getX()), int(Link.getY()) };
    return u;
}

static void mirror_undo(const MirrorUndo &u, int effect, int sound)
{
    Link.setAction(none);
    lastentrance = u.lastentrance;
    lastentrance_dmap = u.lastentrance_dmap;
    game->set_continue_scrn(u.cont_scr);
    game->set_continue_dmap(u.cont_dmap);
    Link.setX(u.x);
    Link.setY(u.y);
    mirror_warp(u.dmap, u.scr - DMaps[u.dmap].xoff, effect, sound);
}

static bool q30_check_bunny(int itemid);

static void do_mirror(int id)
{
    if(Link.q30_hz() > (fix)0 || q30_on_cooldown(id))
        return;     // no mirror in the air (nor on cooldown)

    if((tmpscr->flags9 & Q30_FDISABLE_MIRROR) || !q30_check_bunny(id) || !checkmagiccost(id))
    {
        if(getenv("ZC_EVENTLOG"))
            al_trace("q30 mirror: can't use it here (screen disables it %d, bunny %d, magic %d of %d)\n", (tmpscr->flags9 & Q30_FDISABLE_MIRROR) != 0,
                     !q30_check_bunny(id), (int)game->get_magic(), (int)itemsbuf[id].magic);
        item_error();
        return;
    }

    const int x = int(Link.getX()), y = int(Link.getY()), sens = 4;
    const int px[4] = { x + sens, x + sens, x + 15 - sens, x + 15 - sens };
    const int py[4] = { y + sens, y + 15 - sens, y + sens, y + 15 - sens };

    for(int k = 0; k < 4; ++k)
    {
        if(px[k] >= 0 && px[k] < 256 && py[k] >= 0 && py[k] < 176 && flag_anywhere(Q30_MF_NOMIRROR, (py[k] & 0xF0) + (px[k] >> 4)))
        {
            if(getenv("ZC_EVENTLOG"))
                al_trace("q30 mirror: a No Mirror flag at %d,%d\n", px[k], py[k]);
            item_error();
            return;
        }
    }

    const itemdata &mirror = itemsbuf[id];

    if(DMaps[currdmap].flags & Q30_DMF_MIRRORCONTINUE)
    {
        paymagiccost(id);
        q30_start_cooldown(id);

        if(item_usesound2(id))
            sfx(item_usesound2(id));

        switch(mirror.misc2)   // upstream doWarpEffect(warpEffect, true)
        {
        case 1: zapout(); break;
        case 2: wavyout(false); break;
        case 3: blackscr(30, true); break;
        case 4:
            if(COOLSCROLL)
                close_black_opening(x + 8, y + 8 + playing_field_offset, true);
            else
                blackscr(30, true);
            break;
        }

        if(mirror.flags & ITEM_FLAG2)   // as F6 > Continue
        {
            Quit = qCONT;
            skipcont = 1;
        }
        else                            // as Divine Escape
            restart_level();

        return;
    }

    const int destdmap = q30_dmap_mirror(currdmap);
    const int offscr = currscr - DMaps[currdmap].xoff;

    if(getenv("ZC_EVENTLOG"))
        al_trace("q30 mirror: dmap %d screen %d -> dmap %d\n", (int)currdmap, (int)currscr, destdmap);

    if(destdmap < 0 || destdmap >= MAXDMAPS)
        return;

    const int destscr = DMaps[destdmap].xoff + offscr;

    if((offscr / 16 != destscr / 16) || unsigned(destscr) >= 0x80)
        return;

    paymagiccost(id);
    q30_start_cooldown(id);

    const MirrorUndo undo = mirror_undo_point();
    const int old_portal_dmap = g_portal.srcdmap;
    g_portal.srcdmap = -1;
    states_mark();
    Link.setAction(none);
    mirror_warp(destdmap, offscr, mirror.misc1, mirror.usesound);

    const bool bonk = mirror_bonk();

    if(getenv("ZC_EVENTLOG"))
        al_trace("q30 mirror: landed on dmap %d screen %d at %d,%d%s\n", (int)currdmap, (int)currscr, int(Link.getX()), int(Link.getY()),
                 bonk ? ", can't stand there: back" : "");

    if(bonk)
    {
        g_portal.srcdmap = old_portal_dmap;
        states_mark();
        mirror_undo(undo, mirror.misc1, mirror.usesound);
    }
    else if(mirror.flags & ITEM_FLAG1)  // leave a portal back
    {
        Q30Portal p = { undo.dmap, destdmap, offscr, offscr, int(Link.getX()), int(Link.getY()), mirror.usesound, mirror.misc1, mirror.wpn };
        g_portal = p;
        states_mark();
        portal_load();          // (Link has to step off it first)

        if(currdmap != game->get_continue_dmap())
            game->set_continue_scrn(DMaps[currdmap].cont + DMaps[currdmap].xoff);

        game->set_continue_dmap(currdmap);
        lastentrance_dmap = currdmap;
        lastentrance = game->get_continue_scrn();
    }
}

// Each frame, from Link's (upstream: the start of HeroClass::animate): touching the portal on
// this screen, after having stepped off it, warps back and removes it.
static void mirror_portal_frame()
{
    if(!q30_mirror_sprite_loaded())
        portal_load();

    if(q30_mirror_sprite_frame() == 3)
    {
        g_portal = Q30_NO_PORTAL;   // used up
        states_mark();
    }
}

void q30_draw_mirror_portal(BITMAP *dest)
{
    if(q30_active())
        q30_mirror_sprite_draw(dest);
}

// Test runs (ZC_LIGHTSCAN): screens with liftable combos, torches and switch-hook targets, as
// ZC_TEST_START takes them (Link 16 pixels below the combo)
void q30_test_list_features()
{
    if(!q30_active())
        return;

    const char *names[3] = { "lift", "torch", "switchhook" };
    int shown[3] = { 0, 0, 0 };

    for(int i = 0; i < MAXITEMS; ++i)
        if(itemsbuf[i].family == itype_flippers)
            al_trace("test: feature flippers item %d: dive %ld wait %ld button bits %ld flags 0x%lx\n", i, (long)itemsbuf[i].misc1,
                     (long)itemsbuf[i].misc2, (long)itemsbuf[i].misc3, (unsigned long)q30_item_flags(i));

    for(int i = 0; i < MAXITEMS; ++i)
        if(q30_item_family(i) == Q30_ITYPE_SWITCHHOOK || q30_item_family(i) == Q30_ITYPE_LIFTGLOVE)
            al_trace("test: feature item %d family %ld level %d flags 0x%lx style %ld\n", i, q30_item_family(i), (int)itemsbuf[i].fam_type,
                     (unsigned long)q30_item_flags(i), (long)itemsbuf[i].misc5);

    for(int dm = 0; dm < MAXDMAPS; ++dm)
    {
        if(DMaps[dm].map >= map_count || (dm > 0 && DMaps[dm].map == DMaps[dm - 1].map && DMaps[dm].xoff == DMaps[dm - 1].xoff))
            continue;

        for(int s = 0; s < 0x80; ++s)
        {
            const mapscr &m = TheMaps[DMaps[dm].map * MAPSCRS + s];
            const int col = (s & 15) - DMaps[dm].xoff;

            if(col < 0 || ((DMaps[dm].type & dmfTYPE) != dmOVERW && col > 7) || !(m.valid & mVALID))
                continue;

            int found[3] = { -1, -1, -1 };
            const mapscr *lms[3] = { &m, NULL, NULL };
            std::vector<int> hooks;

            for(int layer = 0; layer < 3; ++layer)     // the screen and its layers 1 and 2
            {
                const mapscr *lm = &m;

                if(layer > 0)
                {
                    if(m.layermap[layer - 1] <= 0 || m.layermap[layer - 1] > map_count)
                        continue;

                    lm = &TheMaps[(m.layermap[layer - 1] - 1) * MAPSCRS + m.layerscreen[layer - 1]];
                    lms[layer] = lm;
                }

                for(int p = 0; p < 176; ++p)
                {
                    const Q30Combo *c = q30_combo(lm->data[p]);

                    if(!c)
                        continue;

                    if(found[0] < 0 && (c->liftflags & 1)) found[0] = p;
                    if(found[1] < 0 && c->type == Q30C_TORCH) found[1] = p;
                    if(c->type == Q30C_SWITCHHOOK) hooks.push_back(p);
                }
            }

            // a switch-hook block with open floor beside it, and the way Link faces it from there
            int face = -1, stand = -1;

            for(size_t h = 0; h < hooks.size() && face < 0; ++h)
            {
                const int p = hooks[h], r = p / 16, c = p % 16;
                const int nr[4] = { r + 1, r - 1, r, r }, nc[4] = { c, c, c + 1, c - 1 };   // Link faces up, down, left, right

                for(int d = 0; d < 4 && face < 0; ++d)
                {
                    if(nr[d] < 1 || nr[d] > 9 || nc[d] < 1 || nc[d] > 14)
                        continue;

                    const int np = nr[d] * 16 + nc[d];
                    bool open = true;

                    for(int layer = 0; layer < 3 && open; ++layer)
                        if(lms[layer] && ((combobuf[lms[layer]->data[np]].walk & 0xF) || combobuf[lms[layer]->data[np]].type != cNONE))
                            open = false;

                    if(open)
                    {
                        face = d;
                        stand = np;
                        found[2] = p;
                    }
                }
            }

            static const char *const faces[4] = { "up", "down", "left", "right" };

            for(int k = 0; k < 3; ++k)
                if(found[k] >= 0 && shown[k] < 6)
                {
                    ++shown[k];

                    if(k == 2)
                        al_trace("test: feature %s: ZC_TEST_START=%d,%d,%d,%d face %s (combo at %d,%d, %d on the screen)\n", names[k], dm,
                                 s - DMaps[dm].xoff, (stand % 16) * 16, (stand / 16) * 16, faces[face], (found[k] % 16) * 16, (found[k] / 16) * 16,
                                 (int)hooks.size());
                    else
                        al_trace("test: feature %s: ZC_TEST_START=%d,%d,%d,%d (combo at %d,%d)\n", names[k], dm, s - DMaps[dm].xoff,
                                 (found[k] % 16) * 16, (found[k] / 16) * 16 + 16, (found[k] % 16) * 16, (found[k] / 16) * 16);
                }

            // sideview screens with sideview ladders (161) or platforms (162), placed or inherent
            static int lad_shown = 0;

            if((m.flags7 & fSIDEVIEW) && lad_shown < 12)
            {
                int lad = 0, plat = 0;

                for(int p = 0; p < 176; ++p)
                {
                    const int pf = m.sflag[p], cf = q30_combo_flag(m.data[p]);
                    lad += (pf == Q30MF_SIDEVIEWLADDER || cf == Q30MF_SIDEVIEWLADDER) ? 1 : 0;
                    plat += (pf == Q30MF_SIDEVIEWPLATFORM || cf == Q30MF_SIDEVIEWPLATFORM) ? 1 : 0;
                }

                if((lad || plat) && ++lad_shown)
                    al_trace("test: feature svladder: dmap %d screen %d: %d ladder, %d platform squares\n", dm, s - DMaps[dm].xoff, lad, plat);
            }

            // sideview screens with water (qr_SIDESWIM): Link starts in the open above it
            static int sw_shown = 0;

            if((m.flags7 & fSIDEVIEW) && sw_shown < 12)
            {
                int wet = 0, top = -1;

                for(int p = 16; p < 176; ++p)
                    if(combo_class_buf[combobuf[m.data[p]].type].water)
                    {
                        ++wet;
                        if(top < 0 && !combo_class_buf[combobuf[m.data[p - 16]].type].water && !(combobuf[m.data[p - 16]].walk & 0xF))
                            top = p;
                    }

                if(wet >= 4 && top >= 0 && ++sw_shown)
                    al_trace("test: feature sideswim: ZC_TEST_START=%d,%d,%d,%d (%d water combos, surface at %d,%d)\n", dm, s - DMaps[dm].xoff,
                             (top % 16) * 16, (top / 16) * 16 - 16, wet, (top % 16) * 16, (top / 16) * 16);
            }

            // top-down screens with water beside open floor (drowning): Link starts on the floor, to walk right
            static int dr_shown = 0;

            if(!(m.flags7 & fSIDEVIEW) && dr_shown < 16 && (m.valid & mVALID))
                for(int p = 17; p < 159; ++p)
                    if((p % 16) > 1 && (p % 16) < 14 && combo_class_buf[combobuf[m.data[p]].type].water && !(combobuf[m.data[p]].walk & 0xF)
                       && combobuf[m.data[p - 1]].type == cNONE && !(combobuf[m.data[p - 1]].walk & 0xF)
                       && combobuf[m.data[p - 2]].type == cNONE && !(combobuf[m.data[p - 2]].walk & 0xF))
                    {
                        ++dr_shown;
                        al_trace("test: feature drown: ZC_TEST_START=%d,%d,%d,%d (water at %d,%d; walk right)\n", dm, s - DMaps[dm].xoff,
                                 (p % 16) * 16 - 32, (p / 16) * 16, (p % 16) * 16, (p / 16) * 16);
                        break;
                    }
        }
    }
}

// ---- item pickups (upstream item::item's pickupflag, HeroClass::checkitems' strings) -----------
// An item's own pickup flags change an item sprite's as it's made (mode 1 replace, 2 add,
// 3 remove, 4 keep only these). Its pickup string shows once per save game unless its flags
// say always (1) or don't mark (4); flag 2 means only when Link holds the item up. ipSECRETS
// triggers the screen's secrets on pickup; screen items get it from the screen's flags8 0x80.

struct Q30ItemPickup
{
    long pickup;
    byte mode;
    word pstring, psflags;
};

static std::vector<Q30ItemPickup> g_item_pickup(Q30_MAX_ITEMS);
static std::vector<dword> g_item_flags32(Q30_MAX_ITEMS, 0);

void q30_set_item_flags32(int item, dword flags)
{
    if(item < 0)
        g_item_flags32.assign(Q30_MAX_ITEMS, 0);
    else if(item < Q30_MAX_ITEMS)
        g_item_flags32[item] = flags;
}

dword q30_item_flags(int item)
{
    if(item < 0 || item >= Q30_MAX_ITEMS)
        return 0;

    return q30_active() ? ((g_item_flags32[item] & ~0xFFFFu) | itemsbuf[item].flags) : itemsbuf[item].flags;
}

bool q30_item_flag(int item, dword bit)
{
    return (q30_item_flags(item) & bit) != 0;
}

// upstream's cost_counter[2] / cost_amount[2]; 2.53's itemdata keeps only a magic cost
static std::vector<int> g_item_cost(Q30_MAX_ITEMS * 4, 0);

void q30_set_item_cost(int item, int ctr0, int amt0, int ctr1, int amt1)
{
    if(item < 0)
    {
        g_item_cost.assign(Q30_MAX_ITEMS * 4, 0);
        return;
    }

    if(item >= Q30_MAX_ITEMS)
        return;

    g_item_cost[item * 4] = ctr0;
    g_item_cost[item * 4 + 1] = amt0;
    g_item_cost[item * 4 + 2] = ctr1;
    g_item_cost[item * 4 + 3] = amt1;
}

int q30_item_cost_counter(int item, int which)
{
    if(item < 0 || item >= Q30_MAX_ITEMS || which < 0 || which > 1 || !g_item_cost[item * 4 + which * 2 + 1])
        return -1;      // crNONE: no such cost

    return g_item_cost[item * 4 + which * 2];
}

// The four cost values as stored (slot: counter 0, amount 0, counter 1, amount 1), for scripts.
int q30_item_cost_value(int item, int slot)
{
    return (item < 0 || item >= Q30_MAX_ITEMS || slot < 0 || slot > 3) ? 0 : g_item_cost[item * 4 + slot];
}

void q30_set_item_cost_value(int item, int slot, int v)
{
    if(item >= 0 && item < Q30_MAX_ITEMS && slot >= 0 && slot <= 3)
        g_item_cost[item * 4 + slot] = v;
}

// upstream's checkCost (zc/zelda.cpp): whether Link can pay amnt from counter ctr, which the
// wallet, quiver and bomb bags can make free. A counter the quest can't have (crNONE included)
// holds nothing, as upstream's get_counter.
static bool item_cost_payable(int ctr, int amnt)
{
    enum { crMONEY = 1, crBOMBS = 2, crARROWS = 3, crMAGIC = 4, crSBOMBS = 6 };

    if(!game || amnt <= 0)
        return true;

    switch(ctr)
    {
    case crMONEY:
        if(current_item_power(itype_wallet))
            return true;

        break;

    case crMAGIC:
        if(get_bit(quest_rules, qr_ENABLEMAGIC))
            return ((current_item_power(itype_magicring) > 0) ? game->get_maxmagic()
                    : game->get_magic() + game->get_dmagic()) >= amnt * game->get_magicdrainrate();

        return true;

    case crARROWS:
        if(current_item_power(itype_quiver))
            return true;

        if(!get_bit(quest_rules, qr_TRUEARROWS))
            return item_cost_payable(crMONEY, amnt);

        break;

    case crBOMBS:
        if(current_item_power(itype_bombbag))
            return true;

        break;

    case crSBOMBS:
    {
        const int bag = current_item_id(itype_bombbag);

        if(bag >= 0 && itemsbuf[bag].power && (itemsbuf[bag].flags & ITEM_FLAG1))
            return true;

        break;
    }
    }

    if(ctr < 0 || ctr >= Q30_MAX_COUNTERS)
        return false;

    return game->get_counter((byte)ctr) + game->get_dcounter((byte)ctr) >= amnt;
}

// upstream's magiccosttimer: how many frames there are between a cost's payments (0: each time)
static int item_cost_timer(int item, int which)
{
    const Q30ItemRec *r = q30_item_rec(item);
    return r ? (int)r->magiccosttimer[which] : 0;
}

// upstream's checkmagiccost: whether Link can pay both of the item's costs, whichever counters
// they use (2.53's checkmagiccost knows only magic and rupees, as the reader leaves them in
// itemdata)
bool q30_item_costs_payable(int item, bool check_time)
{
    if(item < 0 || item >= Q30_MAX_ITEMS)
        return false;

    for(int q = 0; q < 2; ++q)
    {
        const int timer = check_time ? item_cost_timer(item, q) : 0;

        if(timer && q30_global_frame() % timer)
            continue;

        if(!item_cost_payable(g_item_cost[item * 4 + q * 2], g_item_cost[item * 4 + q * 2 + 1]))
            return false;
    }

    return true;
}

// upstream's payCost (zc/zelda.cpp), after its timer: Link pays amnt from counter ctr, which
// the wallet, quiver, bomb bags and magic ring can make free (rule 160, qr_OLDINFMAGIC: the magic
// ring frees rupees too)
static void item_cost_pay(int ctr, int amnt)
{
    enum { crMONEY = 1, crBOMBS = 2, crARROWS = 3, crMAGIC = 4, crSBOMBS = 6 };

    if(!game || !amnt)
        return;

    const bool cost = amnt > 0;

    switch(ctr)
    {
    case crMAGIC:
        if(!get_bit(quest_rules, qr_ENABLEMAGIC) || (cost && current_item_power(itype_magicring) > 0))
            return;

        if(cost)
            amnt *= game->get_magicdrainrate();

        break;

    case crMONEY:
        if(cost && (current_item_power(itype_wallet) || (q30_quest_rule(160) && current_item_power(itype_magicring) > 0)))
            return;

        break;

    case crARROWS:
        if(cost && current_item_power(itype_quiver))
            return;

        if(!get_bit(quest_rules, qr_TRUEARROWS))
            return item_cost_pay(crMONEY, amnt);

        break;

    case crBOMBS:
        if(cost && current_item_power(itype_bombbag))
            return;

        break;

    case crSBOMBS:
        if(cost)
        {
            const int bag = current_item_id(itype_bombbag);

            if(bag >= 0 && itemsbuf[bag].power && (itemsbuf[bag].flags & ITEM_FLAG1))
                return;
        }

        break;
    }

    if(ctr < 0 || ctr >= Q30_MAX_COUNTERS)
        return;

    game->change_counter(-amnt, (byte)ctr);
}

// upstream's paymagiccost: Link pays both of the item's costs, whichever counters they use, but not
// a cost the item only checks (item flags 24 and 27, "validate only"), nor one between the frames
// of its timer
void q30_pay_item_costs(int item, bool ignore_timer, bool only_timer)
{
    if(item < 0 || item >= Q30_MAX_ITEMS)
        return;

    for(int q = 0; q < 2; ++q)
    {
        const int timer = item_cost_timer(item, q);

        if(q30_item_flag(item, q ? (1u << 27) : (1u << 24)) || (only_timer && !timer))
            continue;

        if(timer > 0 && !ignore_timer && q30_global_frame() % timer)
            continue;

        item_cost_pay(g_item_cost[item * 4 + q * 2], g_item_cost[item * 4 + q * 2 + 1]);
    }
}

// Rules that became item flags in 2.55 (upstream reads the item; 2.53 quests the rule)
bool q30_slash_flip(int itemid)     // qr_SLASHFLIPFIX: sword/wand/candle/byrna flag 8
{
    return q30_active() ? q30_item_flag(itemid, Q30_ITEM_FLAG8) : get_bit(quest_rules, qr_SLASHFLIPFIX) != 0;
}

bool q30_quick_sword(int itemid)    // qr_QUICKSWORD: sword/wand flag 5
{
    return q30_active() ? (itemid >= 0 && q30_item_flag(itemid, ITEM_FLAG5)) : get_bit(quest_rules, qr_QUICKSWORD) != 0;
}

bool q30_no_diving()                // qr_NODIVING: the flippers' flag 1
{
    return q30_active() ? q30_item_flag(current_item_id(itype_flippers), ITEM_FLAG1) : get_bit(quest_rules, qr_NODIVING) != 0;
}

bool q30_slow_charging(int itemid)  // qr_SLOWCHARGINGWALK: the sword's flag 10
{
    return q30_active() ? (itemid >= 0 && q30_item_flag(itemid, Q30_ITEM_FLAG10)) : get_bit(quest_rules, qr_SLOWCHARGINGWALK) != 0;
}

// The lens Link last used: flag 1 shows hints unless flag 2 (no reveals) is set, flag 4 shows
// raft paths, flag 5 invisible enemies (upstream's replacements for qr_LENSHINTS, qr_RAFTLENS
// and qr_LENSSEESENEMIES)
bool q30_lens_does(int what)
{
    if(!q30_active())
        return get_bit(quest_rules, what == 0 ? qr_LENSHINTS : what == 1 ? qr_RAFTLENS : qr_LENSSEESENEMIES) != 0;

    const int lens = Link.getLastLensID();

    switch(what)
    {
    case 0: return q30_item_flag(lens, ITEM_FLAG1) && !(q30_version_rule(593) && q30_item_flag(lens, ITEM_FLAG2));  // (qr_BROKEN_LENS_HINTS_SECRETS)
    case 1: return q30_item_flag(lens, ITEM_FLAG4);
    default: return q30_item_flag(lens, ITEM_FLAG5);
    }
}
enum { Q30_PSTR_ALWAYS = 1, Q30_PSTR_HOLDUP = 2, Q30_PSTR_NOMARK = 4 };
enum { Q30_QR_ITEMCOMBINE_NEW_PSTR = 259 };

void q30_set_item_pickup(int item, long pickup, int mode, int pstring, int psflags)
{
    if(item < 0)
    {
        const Q30ItemPickup none = { 0, 0, 0, 0 };
        g_item_pickup.assign(Q30_MAX_ITEMS, none);
        return;
    }

    if(item >= Q30_MAX_ITEMS)
        return;

    Q30ItemPickup &p = g_item_pickup[item];
    p.pickup = pickup;
    p.mode = (byte)mode;
    p.pstring = (word)pstring;
    p.psflags = (word)psflags;
}

void q30_item_pickup_info(int item, long *pickup, int *mode, int *pstring, int *psflags)
{
    const Q30ItemPickup none = { 0, 0, 0, 0 };
    const Q30ItemPickup &p = (item >= 0 && item < Q30_MAX_ITEMS) ? g_item_pickup[item] : none;
    *pickup = p.pickup;
    *mode = p.mode;
    *pstring = p.pstring;
    *psflags = p.psflags;
}

extern int (*q30_item_pickup_hook)(int item, int pickup);  // items.cpp
static int item_pickup(int item, int pickup)
{
    if(!q30_active() || item < 0 || item >= Q30_MAX_ITEMS)
        return pickup;

    const Q30ItemPickup &p = g_item_pickup[item];

    switch(p.mode)
    {
    case 1: return (int)p.pickup;
    case 2: return pickup | (int)p.pickup;
    case 3: return pickup & ~(int)p.pickup;
    case 4: return pickup & (int)p.pickup;
    }

    return pickup;
}

namespace
{
struct InstallPickupHook
{
    InstallPickupHook() { q30_item_pickup_hook = item_pickup; }
} install_pickup_hook;
}

static bool item_msg_played(int item)
{
    return item >= 0 && item < Q30_MAX_ITEMS && (g_item_msg_played[item / 32] & (1u << (item % 32)));
}

extern int q30_enqueued_str;   // guys.cpp

bool q30_live_item_string(long uid, int *str, int *flags);  // q30_scripts_live.h

Q30PickupString q30_item_string(int id, long uid)
{
    Q30PickupString s = { 0, 0 };

    if(!q30_active() || id < 0 || id >= Q30_MAX_ITEMS)
        return s;

    s.str = g_item_pickup[id].pstring;
    s.flags = g_item_pickup[id].psflags;

    if(uid)
        q30_live_item_string(uid, &s.str, &s.flags);

    return s;
}

bool q30_item_pickup_string(const Q30PickupString &s, int item, bool held, int shop_pstr)
{
    if(!q30_active() || item < 0 || item >= Q30_MAX_ITEMS)
        return false;

    int pstr = s.str;
    const int flags = s.flags;
    const bool pstr_ok = pstr > 0 && pstr < msg_count;
    const bool shop_ok = shop_pstr > 0 && shop_pstr < msg_count;

    if(!pstr_ok && !shop_ok)
        return false;

    // flag 2: only when held up
    if(pstr_ok && (held || !(flags & Q30_PSTR_HOLDUP))
       && ((flags & (Q30_PSTR_ALWAYS | Q30_PSTR_NOMARK)) || !item_msg_played(item)))
    {
        if(!(flags & Q30_PSTR_NOMARK))
        {
            g_item_msg_played[item / 32] |= 1u << (item % 32);
            states_mark();
        }
    }
    else
        pstr = 0;

    if(getenv("ZC_EVENTLOG"))
        al_trace("q30 pickup string: item %d string %d shop string %d (%s)\n", item, pstr, shop_ok ? shop_pstr : 0, held ? "held up" : "picked up");

    if(shop_ok)
    {
        donewmsg(shop_pstr);
        q30_msg_from_return_screen();   // (upstream's item_scr: in a cave, the screen outside)
        q30_enqueued_str = pstr;    // the item's own after the shop's
        return true;
    }

    if(pstr)
    {
        donewmsg(pstr);
        q30_msg_from_return_screen();
        return true;
    }

    return false;
}

// shops' strings, one per item for sale (MISC v8+), kept for 2.55+ quests
static word g_shop_str[256][3];

void q30_set_shop_string(int shop, int slot, int str)
{
    if(shop < 0)
        memset(g_shop_str, 0, sizeof(g_shop_str));
    else if(shop < 256 && slot >= 0 && slot < 3)
        g_shop_str[shop][slot] = (word)str;
}

int q30_shop_string(int shop, int slot)
{
    return (q30_active() && shop >= 0 && shop < 256 && slot >= 0 && slot < 3) ? g_shop_str[shop][slot] : 0;
}

// shops' items numbered 256 and up, which shoptype's bytes can't hold (2.55+ quests' readers)
static word g_shop_hi_item[256][3];

void q30_set_shop_item(int shop, int slot, int id)
{
    if(shop < 0)
        memset(g_shop_hi_item, 0, sizeof(g_shop_hi_item));
    else if(shop < 256 && slot >= 0 && slot < 3)
        g_shop_hi_item[shop][slot] = (word)id;
}

int q30_shop_item(int shop, int slot)
{
    if(!q30_active())
        return QMisc.shop[shop].item[slot];     // 2.53 quests: as the game always read it

    if(shop < 0 || shop >= 256 || slot < 0 || slot >= 3)
        return 0;

    return g_shop_hi_item[shop][slot] ? g_shop_hi_item[shop][slot] : QMisc.shop[shop].item[slot];
}

const shoptype &q30_room_shop(int id)
{
    static const shoptype none = shoptype();

    return (q30_active() && (unsigned)id >= 256) ? none : QMisc.shop[id];
}

const infotype &q30_room_info(int id)
{
    static const infotype none = infotype();

    return (q30_active() && (unsigned)id >= 256) ? none : QMisc.info[id];
}

void q30_item_pickup_secrets(int pickup)
{
    if(!q30_active() || !(pickup & Q30_IP_SECRETS))
        return;

    if(tmpscr[0].flags9 & 0x01)     // fITEMSECRETPERM
        setmapflag(mSECRET);

    if(getenv("ZC_EVENTLOG"))
        al_trace("q30 pickup: the item triggers the screen's secrets%s\n", (tmpscr[0].flags9 & 0x01) ? " (for good)" : "");

    hidden_entrance(0, true, false, -5);    // (-5: "by Items->Secret", as 2.55's log says)
}

int q30_item_secret_flag()
{
    return (q30_active() && (tmpscr[0].flags8 & 0x80)) ? Q30_IP_SECRETS : 0;     // fITEMSECRET
}

bool q30_item_returns()
{
    return q30_active() && (tmpscr[0].flags9 & 0x02) != 0;     // fITEMRETURN
}

bool q30_below_returns(int tmp)
{
    return q30_active() && tmp >= 0 && tmp < 2 && (tmpscr[tmp].flags9 & 0x04) != 0;     // fBELOWRETURN
}

// ---- the bug net (upstream wBugNet: HeroClass::positionNet and the melee item check) ---------
// A swing of 24 frames (link.cpp runs it as Link's attack Q30W_BUGNET) that sweeps the net
// through 8 places around Link, drawing the item's weapon sprite (one tile per place) and
// catching what it touches: items that can be grabbed or are timed, and fairies, which go into
// an empty bottle unless the net's flag 1 is set. It never hits enemies or triggers anything.

static const int Q30_NET_CLK_TOTAL = 24, Q30_NET_DIR_INC = Q30_NET_CLK_TOTAL / 3;
static const int Q30_IP_CANGRAB = 8192;     // upstream ipCANGRAB
static int g_net_item = -1;
static int g_net_x = 0, g_net_y = 0, g_net_z = 0, g_net_tile = 0, g_net_cs = 0, g_net_drawn_frame = -1;

void q30_bugnet_start(int itemid)
{
    g_net_item = itemid;
    g_net_drawn_frame = -1;

    if(getenv("ZC_EVENTLOG"))
        al_trace("q30 bug net: swing item %d facing %d at %d,%d\n", itemid, int(Link.getDir()), int(Link.getX()), int(Link.getY()));

    if(itemid >= 0 && itemid < q30_items_end() && itemsbuf[itemid].usesound)
        sfx(itemsbuf[itemid].usesound, pan(int(Link.getX())));
}

// upstream positionNet
static void position_net(int attackclk)
{
    const int id = vbound(g_net_item, 0, q30_items_end() - 1);
    const int clock = (itemsbuf[id].flags & ITEM_FLAG2) ? (Q30_NET_CLK_TOTAL - 1) - attackclk : attackclk;
    const int d = Link.getDir();
    int tiledir = d;

    switch(d)
    {
    case up:    if(clock < Q30_NET_DIR_INC) tiledir = l_up;   else if(clock >= Q30_NET_DIR_INC * 2) tiledir = r_up;   break;
    case down:  if(clock < Q30_NET_DIR_INC) tiledir = r_down; else if(clock >= Q30_NET_DIR_INC * 2) tiledir = l_down; break;
    case left:  if(clock < Q30_NET_DIR_INC) tiledir = l_down; else if(clock >= Q30_NET_DIR_INC * 2) tiledir = l_up;   break;
    case right: if(clock < Q30_NET_DIR_INC) tiledir = r_up;   else if(clock >= Q30_NET_DIR_INC * 2) tiledir = r_down; break;
    }

    int offs;
    if(tiledir > right)
        offs = ((clock % Q30_NET_DIR_INC) < Q30_NET_DIR_INC / 2) ? 1 : 0;
    else
        offs = vbound(((clock % Q30_NET_DIR_INC) / (Q30_NET_DIR_INC / 3)) - 1, -1, 1);

    int wx = 1, wy = 1;

    switch(tiledir)
    {
    case up:     wx = 6 * offs;           wy = -14;                break;
    case r_up:   wx = offs ? 10 : 14;     wy = offs ? -12 : -10;   break;
    case right:  wx = 14;                 wy = 6 * offs;           break;
    case r_down: wx = offs ? 14 : 10;     wy = offs ? 10 : 12;     break;
    case down:   wx = -6 * offs;          wy = 14;                 break;
    case l_down: wx = offs ? -10 : -14;   wy = offs ? 12 : 10;     break;
    case left:   wx = -14;                wy = -6 * offs;          break;
    case l_up:   wx = offs ? -14 : -10;   wy = offs ? -10 : -12;   break;
    }

    // where a weapon of Link's goes (as 2.53's sword: w->y = y+wy-(54-yofs)), so it sits as
    // upstream's does in dungeons that raise Link 2 pixels
    const wpndata &w = wpnsbuf[itemsbuf[id].wpn];
    g_net_x = int(Link.getX()) + wx;
    g_net_y = int(Link.getY()) + wy - (54 - int(Link.yofs)) - 2 * Link.q30_fz_px();    // (upstream takes it off its y and gives it the FakeZ too)
    g_net_z = int(Link.getZ());
    g_net_tile = w.tile + tiledir;
    g_net_cs = w.csets & 0xF;
    g_net_drawn_frame = frame;
}

// upstream's melee item check, for the net
static void net_catch()
{
    const int id = vbound(g_net_item, 0, q30_items_end() - 1);
    const bool fairies_free = (itemsbuf[id].flags & ITEM_FLAG1) != 0;   // flag 1: fairies aren't bottled

    for(int j = 0; j < items.Count(); j++)
    {
        item *ptr = (item*)items.spr(j);
        const bool fairy = !fairies_free && itemsbuf[ptr->id].family == itype_fairy;

        if((q30_item_family(ptr->id) == ITYPE_BOTTLEFILL || fairy) && !q30_has_bottle(0))
            continue;   // nothing to put it in

        if(!((ptr->pickup & Q30_IP_CANGRAB) || (ptr->pickup & ipTIMER) || fairy))
            continue;

        if(!((ptr->pickup & Q30_IP_CANGRAB) || ptr->clk2 >= q30_item_spawn_flicker() || fairy) || q30_sprite_sinks(ptr))
            continue;

        if(!ptr->hit(g_net_x, g_net_y, g_net_z, 16, 16, 1))
            continue;

        const int pickup = ptr->pickup;
        const int caught = ptr->id;
        const Q30PickupString pstring = q30_item_string(caught, ptr->getUID());

        if(pickup & ipONETIME)
            setmapflag(mITEM);
        else if(pickup & ipONETIME2)
            setmapflag();

        q30_item_pickup_secrets(pickup);

        if(fairy)
            q30_fill_bottle(itemsbuf[caught].misc4);
        else
        {
            if(itemsbuf[caught].collect_script)
                q30_run_collect_script(caught);

            q30_item_collected(ptr->getUID());
            getitem(caught);
        }

        if(getenv("ZC_EVENTLOG"))
            al_trace("q30 bug net: caught item %d%s\n", caught, fairy ? " (into a bottle)" : "");

        items.del(j);

        for(int i = 0; i < Lwpns.Count(); i++)
        {
            weapon *w2 = (weapon*)Lwpns.spr(i);

            if(w2->dragging == j)
                w2->dragging = -1;
            else if(w2->dragging > j)
                w2->dragging -= 1;
        }

        if(q30_item_pickup_string(pstring, caught, false))
            break;      // upstream stops at a shown string

        --j;
    }
}

// Each frame of the swing, from Link's doattack (after it counts attackclk).
void q30_bugnet_frame(int attackclk)
{
    position_net(attackclk);

    if(attackclk > 4)   // upstream's checkstab skips the first 4 frames of any swing
        net_catch();
}

// draw_screen, after Link (upstream draws the net as Link's weapon)
void q30_draw_bugnet(BITMAP *dest)
{
    if(!q30_active() || g_net_drawn_frame != frame || !g_net_tile)
        return;

    // a weapon sprite's offset (2.53 weapons draw at playing_field_offset - 2)
    overtile16(dest, g_net_tile, g_net_x, g_net_y + playing_field_offset - 2 - g_net_z, g_net_cs, 0);
}

// ---- the bunny form (upstream checkbunny, lbunnyclock, dmfBUNNYIFNOPEARL) ---------------------
// While Link is a bunny, only items marked usable as a bunny (and the Moon Pearl) count as his:
// the item lookups and the magic cost check, which upstream pairs with checkbunny everywhere,
// leave the rest out. The subscreen still shows them all (upstream's subscreen doesn't check).
// Link's tiles move by the quest's bunny tile modifier.

static const long Q30_ITYPE_PEARL = 269;
static const dword Q30_DMF_BUNNYIFNOPEARL = 0x100000;

static int g_bunny_clock = 0;       // upstream lbunnyclock: >0 frames left, -1 from the DMap, 0 none
static long g_bunny_ltm = 0;
static std::vector<bool> g_item_bunny(Q30_MAX_ITEMS, false);
static int g_bunny_check_off = 0;   // the subscreen is drawing or choosing

extern std::map<int, int> itemcache;    // zc_sys.cpp: current_item_id's
void q30_flush_item_cost_cache();

static void set_bunny_clock(int v)
{
    const bool was = g_bunny_clock != 0;
    g_bunny_clock = v;

    if(was != (g_bunny_clock != 0))
    {
        itemcache.clear();      // the items Link has changed
        q30_flush_item_cost_cache();

        if(getenv("ZC_EVENTLOG"))
            al_trace("q30 bunny: %s (clock %d, tile modifier %ld)\n", g_bunny_clock ? "Link is a bunny" : "Link is himself", g_bunny_clock, g_bunny_ltm);
    }
}

void q30_set_bunny_ltm(long ltm) { g_bunny_ltm = ltm; }

long *q30_triggers_generic(int index)   // upstream's genBUNNY_LTM 22, genSWITCHSTYLE 23
{
    return index == 22 ? &g_bunny_ltm : index == 23 ? &g_init_switch_style : NULL;
}

void q30_set_item_bunny(int item, bool usable)
{
    if(item < 0)
        g_item_bunny.assign(Q30_MAX_ITEMS, false);
    else if(item < Q30_MAX_ITEMS)
        g_item_bunny[item] = usable;
}

bool q30_item_bunny(int item)
{
    return item >= 0 && item < Q30_MAX_ITEMS && g_item_bunny[item];
}

int q30_bunny_clock() { return q30_active() ? g_bunny_clock : 0; }
void q30_set_bunny_clock(int v) { if(q30_active()) set_bunny_clock(v); }

void q30_bunny_check(bool on) { g_bunny_check_off += on ? -1 : 1; }

// upstream checkbunny: false for an item Link can't use as a bunny
static bool q30_check_bunny(int itemid)
{
    return !q30_active() || !g_bunny_clock || g_bunny_check_off > 0 || (itemid > 0 && q30_item_bunny(itemid)) ||
           q30_item_family(itemid) == Q30_ITYPE_PEARL;
}

bool q30_bunny_allows(int itemid)
{
    const bool ok = q30_check_bunny(itemid);

    static std::set<int> logged;    // diagnostics: each item once while Link stays a bunny
    if(!g_bunny_clock)
        logged.clear();
    else if(!ok && getenv("ZC_EVENTLOG") && logged.insert(itemid).second)
        al_trace("q30 bunny: item %d can't be used as a bunny\n", itemid);

    return ok;
}

int q30_bunny_tile_mod()
{
    return (q30_active() && g_bunny_clock) ? (int)g_bunny_ltm : 0;
}

// Each frame (upstream: in HeroClass::animate): the timer runs down, and a DMap that makes Link
// a bunny without the Moon Pearl does so until he has it or leaves.
static void bunny_frame()
{
    if(g_bunny_clock > 0)
        set_bunny_clock(g_bunny_clock - 1);

    if(DMaps[currdmap].flags & Q30_DMF_BUNNYIFNOPEARL)
    {
        if(q30_current_item(Q30_ITYPE_PEARL) > -1)
        {
            if(g_bunny_clock == -1)
                set_bunny_clock(0);
        }
        else if(g_bunny_clock > -1)
            set_bunny_clock(-1);
    }
    else if(g_bunny_clock == -1)
        set_bunny_clock(0);
}

void q30_bunny_reset()
{
    set_bunny_clock(0);
}

void q30_set_init_switch_style(int style)
{
    g_init_switch_style = style;
}

void q30_set_guy_defenses(int guy, const byte *defs)
{
    if(!defs)
    {
        if(guy < 0)
        {
            g_guy_defenses.clear();
        }
        else
            g_guy_defenses.erase(guy);

        return;
    }

    bool any = false;

    for(int q = 0; q < FILE_DEF_SLOTS; ++q)
    {
        any = any || defs[q] != 0;
    }

    if(any)
        g_guy_defenses[guy] = std::vector<byte>(defs, defs + FILE_DEF_SLOTS);
    else
        g_guy_defenses.erase(guy);
}

static int guy_defense(int guy, int slot)
{
    std::map<int, std::vector<byte> >::const_iterator it = g_guy_defenses.find(guy);
    return (it == g_guy_defenses.end() || slot < 0 || slot >= FILE_DEF_SLOTS) ? 0 : it->second[slot];
}

int q30_guy_defense(int guy, int slot) { return guy_defense(guy, slot); }     // (npc->ScriptDefense[])

// q30_scripts_live.h's Hero registers over the state this file keeps (upstream's HeroClass
// members): 0 pit_pulldir, 1 pit_pullclk, 2 ice_combo, 3 script_ice_combo, 4 ice_vx and 5 ice_vy
// (1/10000ths), 6 ice_entry_count, 7 ice_entry_mcount, 8 sliding, 9 liftclk, 10 tliftclk,
// 11 liftheight (1/10000ths), 12 liftflags, 13 switchhookclk, 14 switchhookmaxtime,
// 15 forced_respawn_point, 16-19 itembox_xofs, _yofs, _width, _height (the init data's, or
// zinit's defaults; a write goes through q30_set_item_box). A write sets it; the value is returned.
long q30_live_state(int what, bool write, long v)
{
    switch(what)
    {
    case 0:  if(write) g_pit_pulldir = (int)v; return g_pit_pulldir;
    case 1:  if(write) g_pit_pullclk = (int)v; return g_pit_pullclk;
    case 2:  if(write) g_ice_combo = (int)v; return g_ice_combo;
    case 3:  if(write) g_script_ice = (int)v; return g_script_ice;
    case 4:  if(write) g_ice_vx = v / 10000.0; return (long)floor(g_ice_vx * 10000.0 + 0.5);
    case 5:  if(write) g_ice_vy = v / 10000.0; return (long)floor(g_ice_vy * 10000.0 + 0.5);
    case 6:  if(write) g_ice_entry = (int)v; return g_ice_entry;
    case 7:  if(write) g_ice_mentry = (int)v; return g_ice_mentry;
    case 8:  if(write) g_sliding = (int)v; return g_sliding;
    case 9:  if(write) g_lift_clk = (int)v; return g_lift_clk;
    case 10: if(write) g_lift_tclk = (int)v; return g_lift_tclk;
    case 11: if(write) g_lift_height = v / 10000.0; return (long)(g_lift_height * 10000.0);
    case 12: if(write) g_lift_flags = (int)v; return g_lift_flags;
    case 13: return g_sw.clk;
    case 14: return g_sw.maxtime;
    case 15: if(write) g_respawn_forced = v != 0; return g_respawn_forced ? 1 : 0;
    case 16: case 17: case 18: case 19:
    {
        int b[4] = { 0, 8, 16, 8 };     // (upstream's zinit defaults)

        if(g_item_box_set)
            memcpy(b, g_item_box, sizeof(b));

        if(write)
        {
            b[what - 16] = (int)v;
            q30_set_item_box(b[0], b[1], b[2], b[3]);
        }

        return b[what - 16];
    }
    }

    return 0;
}

// A wpnsbuf sprite played once at a spot: the switch poof (upstream's comboSprite), or a
// push block dropping into a pit (hold_last: the last frame stays until the end).
enum { Q30_DECO_WALK = 0x3057 };    // the walking sprite's id among the decorations

// upstream's sfx_no_repeat: not while the sound still plays
void q30_sfx_no_repeat(int id, int x)
{
    if(id > 0 && !sfx_allocated(id))
        sfx(id, pan(x), false, false);
}

class q30_sprite_deco : public decoration
{
    int spr, dur;
    bool hold;
public:
    q30_sprite_deco(int X, int Y, int sprite_id, int duration, bool hold_last, int yofs_set)
        : decoration((fix)X, (fix)Y, 0, 0), spr(sprite_id), dur(duration), hold(hold_last)
    {
        yofs = yofs_set;
    }
    virtual bool animate(int)
    {
        return clk++ >= dur;
    }
    virtual void draw(BITMAP *dest)
    {
        if(spr < 0 || spr >= Q30_SPRITES)
            return;

        const wpndata &w = wpnsbuf[spr];
        int fr = zc_max(1, (int)w.frames), spd = zc_max(1, (int)w.speed);
        int c = zc_max(0, clk - 1);
        tile = w.tile + (hold ? zc_min(c / spd, fr - 1) : (c / spd) % fr);
        cs = w.csets & 15;
        flip = 0;
        decoration::draw(dest);
    }
};

// Upstream's customWalkSprite: the sprite of the combo Link walks or stands on, at his feet for as long as
// he is on it.
class q30_walk_deco : public decoration
{
    int spr;
    bool on, drawn;
public:
    q30_walk_deco(int X, int Y) : decoration((fix)X, (fix)Y, Q30_DECO_WALK, 0), spr(-1), on(false), drawn(false)
    {
        yofs = playing_field_offset - (q30_compat_rule(344) ? 2 : 0);
    }
    void run(int s)
    {
        on = true;

        if(s != spr)
        {
            clk = 0;
            drawn = false;
            spr = s;
        }
    }
    virtual bool animate(int)
    {
        if(!on)
            return true;

        on = false;

        if(drawn && spr >= 0 && spr < Q30_SPRITES)
            clk = (clk + 1) % (zc_max(1, (int)wpnsbuf[spr].frames) * zc_max(1, (int)wpnsbuf[spr].speed));

        return false;
    }
    virtual void draw(BITMAP *dest)
    {
        if(spr < 0 || spr >= Q30_SPRITES)
            return;

        drawn = true;
        const wpndata &w = wpnsbuf[spr];
        tile = w.tile + (clk / zc_max(1, (int)w.speed)) % zc_max(1, (int)w.frames);
        cs = w.csets & 15;
        flip = 0;
        x = Link.getX();
        y = Link.getY() + 2;
        decoration::draw(dest);
    }
};

static void q30_stand_effect(const H &h, bool walking)
{
    const Q30Combo *c = h_scr(h) ? h_combo(h) : NULL;

    if(!c)
        return;

    q30_sfx_no_repeat(walking ? c->sfx_walking : c->sfx_standing, int(Link.getX()));
    const int spr = walking ? c->spr_walking : c->spr_standing;

    if(!spr)
        return;

    int i = decorations.idFirst(Q30_DECO_WALK);

    if(i < 0)
    {
        decorations.add(new q30_walk_deco(int(Link.getX()), int(Link.getY())));
        i = decorations.idFirst(Q30_DECO_WALK);
    }

    if(i >= 0)
        ((q30_walk_deco *)decorations.spr(i))->run(spr);
}

// Upstream's for_each_rpos_stood_on: the combo under Link's feet on every layer down to a bridge; in
// sideview the one below him, or the one he is in where it says so (general flag 5).
void q30_stand_effects(bool walking, bool sideview)
{
    const int x = int(Link.getX()) + 8, y = int(Link.getY()) + (sideview ? 16 : 12), y2 = int(Link.getY()) + 12;
    bool below = x >= 0 && x < 256 && y >= 0 && y < 176, in = sideview && x >= 0 && x < 256 && y2 >= 0 && y2 < 176;

    for(int lyr = 6; lyr >= 0 && (below || in); --lyr)
    {
        if(below)
        {
            const H h(lyr, (y & 0xF0) + (x >> 4));
            const Q30Combo *c = h_scr(h) ? h_combo(h) : NULL;

            if(!sideview || !(c && (c->genflags & 0x10)))
                q30_stand_effect(h, walking);

            if(q30_has_bridge_at(x, y, lyr))
                below = false;
        }

        if(in)
        {
            const H h(lyr, (y2 & 0xF0) + (x >> 4));
            const Q30Combo *c = h_scr(h) ? h_combo(h) : NULL;

            if(c && (c->genflags & 0x10))
                q30_stand_effect(h, walking);

            if(q30_has_bridge_at(x, y2, lyr))
                in = false;
        }
    }
}

void q30_add_sprite_deco(int x, int y, int spr, int duration, bool hold_last)
{
    decorations.add(new q30_sprite_deco(x, y, spr, duration, hold_last, hold_last ? playing_field_offset : playing_field_offset - 2));
}

// Upstream's comboSprite: a quest sprite played once, drawn where every decoration is (two pixels
// up only under qr_DECO_2_YOFFSET).
static void q30_add_combo_sprite(int x, int y, int spr)
{
    decorations.add(new q30_sprite_deco(x, y, spr, zc_max(1, (int)wpnsbuf[spr].frames) * zc_max(1, (int)wpnsbuf[spr].speed), false,
                                        playing_field_offset - (q30_compat_rule(344) ? 2 : 0)));
}

void q30_combo_sprite_at(int x, int y, int spr)     // (a weapon's death sprite, q30_scripts_live.h)
{
    switch(spr)
    {
    case -2: decorations.add(new dBushLeaves((fix)x, (fix)y, dBUSHLEAVES, 0)); break;
    case -3: decorations.add(new dFlowerClippings((fix)x, (fix)y, dFLOWERCLIPPINGS, 0)); break;
    case -4: decorations.add(new dGrassClippings((fix)x, (fix)y, dGRASSCLIPPINGS, 0)); break;
    default:
        if(spr >= 0 && spr < Q30_SPRITES)
            q30_add_combo_sprite(x, y, spr);
    }
}

// Upstream's breakable: the switched combo shown where Link stood until the switch ends,
// then broken (sprite or clippings, sound, item drop).
class q30_breakable : public decoration
{
    int cid, ccs, timer, drop, sfx_id, sprtype, spr;
public:
    q30_breakable(int X, int Y, int combo, int cset, int it, int sound, int break_type, int break_spr, int time)
        : decoration((fix)X, (fix)Y, 0, 0), cid(combo), ccs(cset), timer(time), drop(it), sfx_id(sound),
          sprtype(break_type), spr(break_spr)
    {
        yofs = playing_field_offset;
    }
    virtual bool animate(int)
    {
        if(timer > 0 && --timer)
            return false;

        int bx = int(x), by = int(y);

        switch(sprtype)
        {
        case -1: q30_add_sprite_deco(bx, by, spr, zc_max(1, (int)wpnsbuf[spr & (Q30_SPRITES - 1)].frames) * zc_max(1, (int)wpnsbuf[spr & (Q30_SPRITES - 1)].speed), false); break;
        case 1: decorations.add(new dBushLeaves((fix)bx, (fix)by, dBUSHLEAVES, 0)); break;
        case 2: decorations.add(new dFlowerClippings((fix)bx, (fix)by, dFLOWERCLIPPINGS, 0)); break;
        case 3: decorations.add(new dGrassClippings((fix)bx, (fix)by, dGRASSCLIPPINGS, 0)); break;
        }

        if(sfx_id > 0 && sfx_id < WAV_COUNT)
            sfx(sfx_id, pan(bx));

        if(drop >= 0 && drop < q30_items_end())
            items.add(new item((fix)bx, (fix)by, (fix)0, drop, ipBIGRANGE | ipTIMER, 0));

        return true;
    }
    virtual void draw(BITMAP *dest)
    {
        if(q30_switchhook_hide_link())
            return;

        overcombo(dest, real_x(x + xofs), real_y(y + yofs) - q30_switchhook_rise(), cid, ccs);
    }
};

long q30_item_switch_family(int itemid)
{
    return (q30_active() && q30_item_family(itemid) == Q30_ITYPE_SWITCHHOOK) ? (long)itype_hookshot : (long)itemsbuf[itemid].family;
}

bool q30_item_is_switchhook(int itemid)
{
    return q30_active() && itemid >= 0 && q30_item_family(itemid) == Q30_ITYPE_SWITCHHOOK;
}

bool q30_switchhook_defer_cost(int itemid)
{
    if(!q30_active() || itemid < 0 || q30_item_family(itemid) != Q30_ITYPE_SWITCHHOOK || !(itemsbuf[itemid].flags & 0x8000))
        return false;

    g_sw_pending_cost = itemid;     // item_flag8, "Cost on Swap"
    return true;
}

bool q30_switchhook_hide_link()
{
    return g_sw.active && g_sw.style == SWSTYLE_FLICKER && !(abs(g_sw.clk - 33) & 8);
}

int q30_switchhook_rise()
{
    return (g_sw.active && g_sw.style == SWSTYLE_RISE) ? 8 - abs(g_sw.clk - 32) / 4 : 0;
}

static bool is_push_flag30(int f)
{
    switch(f)
    {
    case mfPUSHUD: case mfPUSHUDNS: case mfPUSHUDINS: case mfPUSHLR: case mfPUSHLRNS: case mfPUSHLRINS:
    case mfPUSHU: case mfPUSHUNS: case mfPUSHUINS: case mfPUSHD: case mfPUSHDNS: case mfPUSHDINS:
    case mfPUSHL: case mfPUSHLNS: case mfPUSHLINS: case mfPUSHR: case mfPUSHRNS: case mfPUSHRINS:
    case mfPUSH4: case mfPUSH4NS: case mfPUSH4INS:
        return true;
    }

    return false;
}

// The hookshot (upstream's check_hshot): besides 2.53's grab combos, combos of any type with the general
// flag "Hookshot Grabbable" and, unless qr_OLD_FFC_FUNCTIONALITY is on, FFCs. An FFC it holds on to takes
// Link along when it moves (upstream's ffcdata::hooked; q30_ffc_moved).
static int g_hook_ffc = -1, g_hook_ffc_scr = -1;

static bool hookshot_grabs_combo(int cmb)
{
    if(cmb <= 0)
        return false;

    const Q30Combo *c = q30_combo(cmb);
    return combobuf[cmb].type == cHSGRAB || (c && (c->genflags & 0x1));
}

bool q30_hookshot_grabs(int x, int y)
{
    if(!q30_active())
        return false;

    if(!rule(qr30_OLD_FFC_FUNCTIONALITY))
    {
        for(int i = 0, n = tmpscr[0].ffc_count(); i < n; ++i)
            if(ffc_at(i, x, y) && hookshot_grabs_combo(tmpscr[0].ffdata[i]))
            {
                g_hook_ffc = i;
                g_hook_ffc_scr = currscr;
                return true;
            }

        if(q30_region_find_ffc([&](const mapscr &m, int i, int ox, int oy, int scr) {
            const int fx = q30_zfix_int(m.ffx[i]) + ox, fy = q30_zfix_int(m.ffy[i]) + oy;

            if(x < fx || x > fx + (m.ffwidth[i] & 63) || y < fy || y > fy + (m.ffheight[i] & 63)
                    || (m.ffflags[i] & (ffCHANGER | ffETHEREAL)) || !hookshot_grabs_combo(m.ffdata[i]))
                return false;

            g_hook_ffc = i;
            g_hook_ffc_scr = scr;
            return true; }))
            return true;
    }

    const int layers = q30_quest_rule(Q30_QR_HOOKSHOTALLLAYER) ? 6 : get_bit(quest_rules, qr_HOOKSHOTLAYERFIX) ? 2 : 0;

    for(int l = 0; l <= layers; ++l)
        if(hookshot_grabs_combo(MAPCOMBO2(l - 1, x, y)))
            return true;

    return false;
}

void q30_hookshot_let_go()
{
    g_hook_ffc = g_hook_ffc_scr = -1;
}

bool q30_hookshot_on_ffc(int i)
{
    if(g_hook_ffc != i || g_hook_ffc_scr != currscr)
        return false;

    if(Lwpns.idFirst(wHookshot) < 0)
    {
        q30_hookshot_let_go();
        return false;
    }

    return true;
}

static bool hookable(const Q30Combo *c)
{
    return c && (c->type == Q30C_SWITCHHOOK || (c->genflags & 0x2));
}

// upstream's getPushDir
static int push_dir30(int f)
{
    switch(f)
    {
    case mfPUSHUD: case mfPUSH4: case mfPUSHU: case mfPUSHUDNS: case mfPUSH4NS: case mfPUSHUNS:
    case mfPUSHUDINS: case mfPUSH4INS: case mfPUSHUINS:
        return up;
    case mfPUSHD: case mfPUSHDNS: case mfPUSHDINS:
        return down;
    case mfPUSHLR: case mfPUSHL: case mfPUSHLRNS: case mfPUSHLNS: case mfPUSHLRINS: case mfPUSHLINS:
        return left;
    case mfPUSHR: case mfPUSHRNS: case mfPUSHRINS:
        return right;
    }

    return -1;
}

static int sw_maxlayer()
{
    return q30_quest_rule(Q30_QR_HOOKSHOTALLLAYER) ? 6 : (get_bit(quest_rules, qr_HOOKSHOTLAYERFIX) ? 2 : 0);
}

// The combo position under Link's centre, or -1.
static int sw_link_pos()
{
    int lx = int(Link.getX()) + 8, ly = int(Link.getY()) + 8;

    if(lx < 0 || ly < 0 || lx > 255 || ly > 175)
        return -1;

    return ((ly >> 4) << 4) + (lx >> 4);
}

// The Z1 bosses and segmented enemies can't be switched with.
static bool sw_unswitchable(const enemy *e)
{
    switch(e->family)
    {
    case eeAQUA: case eeMOLD: case eeDONGO: case eeMANHAN: case eeGLEEOK:
    case eeDIG: case eeGHOMA: case eeLANM: case eePATRA: case eeGANON:
        return true;
    }

    return false;
}

// doSwitchHook: freeze Link and start the clock; the target is a combo position, an enemy, an
// item sprite or an FFC.
static void sw_start(int style, int item, int target, enemy *e, sprite *it = NULL, int ffc = -1)
{
    int cost = (item >= 0 && g_sw_pending_cost == item) ? item : -1;

    if(const char *ts = getenv("ZC_SW_STYLE"))  // test runs: another style than the item's
        style = atoi(ts);

    sw_clear();
    g_sw_pending_cost = -1;
    g_sw.active = true;
    g_sw.style = style;
    g_sw.item = item;
    g_sw.cost_item = cost;
    g_sw.target = target;
    g_sw.ffc = ffc;

    if(e)
    {
        g_sw.enemy_uid = e->getUID();
        g_sw.ex = int(e->x);
        g_sw.ey = int(e->y);
    }

    if(it)
    {
        g_sw.item_uid = it->getUID();
        g_sw.ix = int(it->x);
        g_sw.iy = int(it->y);
    }

    int player = sw_link_pos();

    if(target >= 0 && player >= 0)
    {
        int level = item >= 0 ? itemsbuf[item].fam_type : 1;

        for(int q = sw_maxlayer(); q >= 0; --q)
        {
            H th(q, target), ph(q, player);
            mapscr *ts = h_scr(th), *ps = h_scr(ph);

            if(!ts || !ps)
                continue;

            const Q30Combo *c = h_combo(th);

            if(!hookable(c))
                continue;

            if(sw_debug())
                al_trace("swdbg layer %d target cid %d type %d usrflags 0x%lx minlevel %d level %d player cid %d\n", q, ts->data[target], c->type,
                         (unsigned long)c->usrflags, a_int(c->attributes[8]), level, ps->data[player]);

            if(c->type == Q30C_SWITCHHOOK)
            {
                if((c->usrflags & 0x1) && ps->data[player])
                    continue;           // only onto an empty square

                if(zc_max(1, level) < a_int(c->attributes[8]))
                    continue;           // the hook's level is too low

                g_sw.layerbits |= 1 << q;

                if(!(c->usrflags & 0x4))
                    g_sw.layerbits |= 1 << (q + 8);
            }
            else if(is_cuttable(c->type))
                g_sw.layerbits |= 1 << q;
            else
                g_sw.layerbits |= (1 << q) | (1 << (q + 8));

            if(g_sw.layerbits & (1 << (q + 8)))
            {
                int t = c->type;

                if(t < cMAX && (t == cPUSH_WAIT || t == cPUSH_HW || t == cPUSH_HW2) && hasMainGuy())
                    g_sw.layerbits &= ~(0x101 << q);    // not while the enemies remain
                else if(ts->sflag[target] == mfPUSHED)
                    g_sw.layerbits &= ~(0x101 << q);    // locked in place
            }
        }
    }

    switch(style)
    {
    case SWSTYLE_FLICKER:
    case SWSTYLE_RISE:
        g_sw.maxtime = g_sw.clk = 64;
        break;

    default:
    {
        int spr = q30_misc_sprite(Q30_SPR_SWITCHPOOF);

        if(spr < 0 || spr >= Q30_SPRITES)
            spr = 0;

        g_sw.maxtime = g_sw.clk = zc_max(1, (int)wpnsbuf[spr].frames) * zc_max(1, (int)wpnsbuf[spr].speed);
        q30_add_sprite_deco(int(Link.getX()), int(Link.getY()), spr, g_sw.maxtime, false);

        if(target >= 0)
            q30_add_sprite_deco((target & 15) * 16, (target >> 4) * 16, spr, g_sw.maxtime, false);
        else if(e)
            q30_add_sprite_deco(int(e->x), int(e->y), spr, g_sw.maxtime, false);
        else if(it)
            q30_add_sprite_deco(int(it->x), int(it->y), spr, g_sw.maxtime, false);
        else if(ffc >= 0)
            q30_add_sprite_deco((int)(tmpscr[0].ffx[ffc] / 10000), (int)(tmpscr[0].ffy[ffc] / 10000), spr, g_sw.maxtime, false);

        break;
    }
    }

    // Link stays frozen through link.cpp's hookshot hold (hookshot_frozen and hookshot_used)
    hookshot_frozen = true;
    hookshot_used = true;
    pull_link = false;

    if(sw_debug())
        al_trace("swdbg start style %d time %d target %d layerbits %x enemy %d cost %d frame %d\n", style, g_sw.maxtime, target, g_sw.layerbits,
                 (int)g_sw.enemy_uid, g_sw.cost_item, frame);
}

static void sw_end()
{
    sw_clear();
    Link.reset_hookshot();

    if(getenv("ZC_EVENTLOG"))
        al_trace("q30 switch hook: done, Link at %d,%d\n", int(Link.getX()), int(Link.getY()));
}

// One layer of a combo switch, at the half-way point.
static void sw_swap_layer(int q, int target, int player, int lx, int ly)
{
    H th(q, target), ph(q, player);
    mapscr *ts = h_scr(th), *ps = h_scr(ph);

    if(!ts || !ps)
        return;

    int tcid = ts->data[target], tcs = ts->cset[target];
    const Q30Combo *c = q30_combo(tcid);
    int type = q30_combo_type(tcid);
    dword uf = c ? c->usrflags : 0;
    int srcfl = ts->sflag[target];
    int cflag = combobuf[tcid].flag;
    int pc = ps->data[player], pcs = ps->cset[player], pfl = ps->sflag[player];
    int pcflag = combobuf[pc].flag;
    int px = (player & 15) * 16, py = (player >> 4) * 16;
    bool fake_push = type == Q30C_SWITCHHOOK && (uf & 0x40);
    bool push = fake_push || is_push_flag30(srcfl) || is_push_flag30(cflag);

    if(srcfl == mfPUSHED)
        push = false;

    if(type == Q30C_SWITCHHOOK)
    {
        if(uf & 0x4)
        {
            // breaks on the switch
            int it = -1;

            if(uf & 0x8)
            {
                int id = c ? (int)a_int(c->attributes[11]) : 0;
                it = (uf & 0x10) ? id : select_dropitem(id, lx, ly);
            }

            int brspr = c ? (int)a_int(c->attributes[9]) : 0;
            decorations.add(new q30_breakable(lx, ly, tcid, tcs, it, c ? (int)a_int(c->attributes[10]) : 0,
                                              brspr ? -1 : 0, brspr, g_sw.clk));
            g_sw.layerbits &= ~(0x101 << q);

            if(uf & 0x20)
                change_combo(th, tcid + 1);
            else
            {
                ts->data[target] = ts->undercombo;
                ts->cset[target] = ts->undercset;

                if(uf & 0x2)
                    ts->sflag[target] = 0;
            }
        }
        else if(push)
        {
            // the block clicks into place where Link stood, as if pushed there
            int d = push_dir30(srcfl);

            if(d < 0)
                d = push_dir30(cflag);

            bool hole = false;
            bool trig = q30_switch_block_land(px, py, tcid, tcs, q, srcfl, d, fake_push, &hole);

            if(sw_debug())
                al_trace("swdbg land layer %d at %d trig %d hole %d now cid %d sflag %d\n", q, player, trig ? 1 : 0, hole ? 1 : 0, ps->data[player], ps->sflag[player]);

            if((hole || trig) && (pfl == mfBLOCKTRIGGER || pfl == mfBLOCKHOLE || pcflag == mfBLOCKTRIGGER || pcflag == mfBLOCKHOLE))
            {
                ts->data[target] = ts->undercombo;
                ts->cset[target] = ts->undercset;
                ts->sflag[target] = 0;
            }
            else
            {
                ts->data[target] = pc;
                ts->cset[target] = pcs;
                ts->sflag[target] = (uf & 0x2) ? pfl : 0;
            }
        }
        else
        {
            ps->data[player] = tcid;
            ps->cset[player] = tcs;

            if(uf & 0x2)
                ps->sflag[player] = srcfl;

            ts->data[target] = pc;
            ts->cset[target] = pcs;

            if(uf & 0x2)
                ts->sflag[target] = pfl;
        }
    }
    else if(is_cuttable(type))
    {
        if(isCuttableNextType(type))
            change_combo(th, tcid + 1);
        else
        {
            ts->data[target] = ts->undercombo;
            ts->cset[target] = ts->undercset;
            ts->sflag[target] = 0;
        }

        int it = -1;

        if(isCuttableItemType(type))
        {
            if(uf & 0x2)
            {
                int id = c ? (int)a_int(c->attributes[9]) : 0;
                it = (uf & 0x400) ? id : select_dropitem(id, lx, ly);
            }
            else
                it = select_dropitem(12, lx, ly);
        }

        int breaksfx = 0;
        bool leafy = isBushType(type) || isFlowersType(type) || isGrassType(type);

        if(get_bit(quest_rules, qr_MORESOUNDS))
        {
            if(uf & 0x4)
                breaksfx = c ? (int)a_int(c->attributes[10]) : 0;
            else if(leafy)
                breaksfx = g_misc_sfx[0];       // sfxBUSHGRASS
        }

        int decotype = (uf & 0x1) ? ((uf & 0x200) ? (c ? (int)a_int(c->attributes[8]) : 0) : -1) : 0;

        if(decotype > 3)
            decotype = 0;

        if(!decotype)
            decotype = isBushType(type) ? 1 : isFlowersType(type) ? 2 : isGrassType(type) ? 3 : ((uf & 0x1) ? -1 : -2);

        decorations.add(new q30_breakable(lx, ly, tcid, tcs, it, breaksfx, decotype, c ? (int)a_int(c->attributes[8]) : 0, g_sw.clk));
        g_sw.layerbits &= ~(0x101 << q);
    }
    else if(push)
    {
        int d = push_dir30(srcfl);

        if(d < 0)
            d = push_dir30(cflag);

        bool hole = false;
        bool trig = q30_switch_block_land(px, py, tcid, tcs, q, srcfl, d, false, &hole);

        if(sw_debug())
            al_trace("swdbg land layer %d at %d trig %d hole %d now cid %d sflag %d\n", q, player, trig ? 1 : 0, hole ? 1 : 0, ps->data[player], ps->sflag[player]);

        if(hole || trig)
        {
            ts->data[target] = ts->undercombo;
            ts->cset[target] = ts->undercset;
            ts->sflag[target] = 0;
        }
        else
        {
            ts->data[target] = pc;
            ts->cset[target] = pcs;
            ts->sflag[target] = 0;
        }
    }
    else
    {
        ps->data[player] = tcid;
        ps->cset[player] = tcs;
        ts->data[target] = pc;
        ts->cset[target] = pcs;
    }
}

// The item being switched, put where the switch holds it. A flying fairy follows its guide
// enemy each frame, so the guide goes there too (upstream's movefairynew2 after the swap).
static void sw_place_item(sprite *s)
{
    s->x = g_sw.ix;
    s->y = g_sw.iy;

    if(items.getByUID(s->getUID()) != s)    // an lweapon or eweapon a script switched with
        return;

    item *it = (item *)s;

    if(itemsbuf[it->id].family == itype_fairy && itemsbuf[it->id].misc3)
        movefairy2(it->x, it->y, it->misc);
}

// The sprite being switched with: an item, or an lweapon or eweapon a script picked.
static sprite *sw_item_sprite()
{
    if(sprite *s = items.getByUID(g_sw.item_uid))
        return s;
    if(sprite *s = Lwpns.getByUID(g_sw.item_uid))
        return s;
    return Ewpns.getByUID(g_sw.item_uid);
}

// After Link and an object changed places (Link came from tx, ty): the hook turns round so
// it still runs from Link's hand to the object, as upstream's switch does.
static void sw_shift_hook(int tx, int ty)
{
    weapon *w = (weapon *)Lwpns.spr(Lwpns.idFirst(wHookshot));
    weapon *hw = (weapon *)Lwpns.spr(Lwpns.idFirst(wHSHandle));

    if(!w || !hw)
        return;

    const int lx = int(Link.getX()), ly = int(Link.getY());
    int dx = lx - tx, dy = ly - ty;

    if(sw_debug())
        al_trace("swdbg shift: Link %d,%d -> %d,%d, head %d,%d dir %d, handle %d,%d\n", tx, ty, lx, ly, int(w->x), int(w->y), w->dir,
                 int(hw->x), int(hw->y));

    if(w->dir < 4)
    {
        if(w->dir & 2)
            dx = 0;
        else
            dy = 0;
    }

    w->x = hw->x + dx;
    w->y = hw->y + dy;
    w->dir = oppositeDir[w->dir & 7];
    q30_weapon_turn(w, true, false);
    const int hflip = w->dir > 3 ? 3 : ((w->dir & 2) ? 1 : 2);
    w->flip ^= hflip;
    hw->x = lx - (int(hw->x) - tx);
    hw->y = ly - (int(hw->y) - ty);
    hw->dir = oppositeDir[hw->dir & 7];
    q30_weapon_turn(hw, true, false);
    hw->flip ^= hflip;

    for(int j = 0; j < chainlinks.Count(); ++j)
    {
        chainlinks.spr(j)->x += dx;
        chainlinks.spr(j)->y += dy;
    }
}

// The half-way point: Link and the target change places.
static void sw_swap()
{
    if(g_sw.cost_item >= 0 && !checkmagiccost(g_sw.cost_item))
    {
        sw_end();
        return;
    }

    if(g_sw.target >= 0)
    {
        int target = g_sw.target, player = sw_link_pos();

        if(!g_sw.layerbits || player < 0)
        {
            sw_end();
            return;
        }

        int lx = int(Link.getX()), ly = int(Link.getY());

        for(int q = sw_maxlayer(); q >= 0; --q)
            if(g_sw.layerbits & (1 << q))
                sw_swap_layer(q, target, player, lx, ly);

        if(g_sw.cost_item >= 0)
            paymagiccost(g_sw.cost_item);

        Link.x = (target & 15) * 16;     // x and y themselves: setX/setY would drag the hook along
        Link.y = (target >> 4) * 16;
        Link.dir = oppositeDir[Link.dir & 7];
        g_sw.target = player;
        sw_shift_hook(lx, ly);

        if(getenv("ZC_EVENTLOG"))
            al_trace("q30 switch hook: swapped combo %d with Link at %d,%d; Link now %d,%d\n", target, lx, ly,
                     int(Link.getX()), int(Link.getY()));
    }
    else if(g_sw.enemy_uid)
    {
        enemy *e = (enemy *)guys.getByUID(g_sw.enemy_uid);

        if(!e)
        {
            sw_end();
            return;
        }

        if(g_sw.cost_item >= 0)
            paymagiccost(g_sw.cost_item);

        int lx = int(Link.getX()), ly = int(Link.getY());
        Link.x = int(e->x);
        Link.y = int(e->y);
        Link.dir = oppositeDir[Link.dir & 7];
        e->x = lx;
        e->y = ly;
        g_sw.ex = lx;
        g_sw.ey = ly;

        // (a script can leave the Hero facing any number: only a real direction has an opposite)
        if(e->dir >= 0 && e->dir < 8 && (e->dir == Link.dir || (Link.dir >= 0 && Link.dir < 8 && e->dir == oppositeDir[Link.dir])))
            e->dir = oppositeDir[e->dir];

        sw_shift_hook(lx, ly);
    }
    else if(g_sw.item_uid)
    {
        sprite *it = sw_item_sprite();

        if(!it)
        {
            sw_end();
            return;
        }

        if(g_sw.cost_item >= 0)
            paymagiccost(g_sw.cost_item);

        int lx = int(Link.getX()), ly = int(Link.getY());
        Link.x = int(it->x);
        Link.y = int(it->y);
        Link.dir = oppositeDir[Link.dir & 7];
        g_sw.ix = lx;
        g_sw.iy = ly;
        sw_place_item(it);
        sw_shift_hook(lx, ly);
    }
    else if(g_sw.ffc >= 0 && g_sw.ffc < tmpscr[0].ffc_count() && tmpscr[0].ffdata[g_sw.ffc])
    {
        if(g_sw.cost_item >= 0)
            paymagiccost(g_sw.cost_item);

        const int f = g_sw.ffc;
        int lx = int(Link.getX()), ly = int(Link.getY());
        Link.x = (int)(tmpscr[0].ffx[f] / 10000);
        Link.y = (int)(tmpscr[0].ffy[f] / 10000);
        Link.dir = oppositeDir[Link.dir & 7];
        tmpscr[0].ffx[f] = lx * 10000;
        tmpscr[0].ffy[f] = ly * 10000;
        sw_shift_hook(lx, ly);
    }

    q30_drop_lift();
}

// Link.animate, each frame the hookshot holds him (link.cpp).
void q30_switchhook_tick()
{
    if(!g_sw.active)
        return;

    // The hook (head, handle, chain) stays out, drawn with Link, until the switch ends
    // (sw_end's reset_hookshot takes it away), as upstream's does.

    if(g_sw.item_uid)
    {
        // the hooked item is held where it is
        sprite *it = sw_item_sprite();

        if(it)
            sw_place_item(it);
    }

    if(g_sw.enemy_uid)
    {
        // the hooked enemy is held where it is
        enemy *e = (enemy *)guys.getByUID(g_sw.enemy_uid);

        if(e)
        {
            e->x = g_sw.ex;
            e->y = g_sw.ey;
        }
    }

    if(g_sw.clk)
    {
        --g_sw.clk;

        if(g_sw.clk == g_sw.maxtime / 2)
            sw_swap();
    }
    else
        sw_end();
}

static bool switch_weapon_check(weapon *w);

// the switch hook's head at this place: 2 a switch starts, 1 it is Link's own square, 0 nothing
static int switchhook_at(int pitem, weapon *w, int tx, int ty)
{
    const int wx = int(w->x);

    if(tx < 0 || ty < 0 || tx > 255 || ty > 175)
        return 0;

    // an FFC showing a switch-hook block (upstream trigger_switchhookblock on an FFC): Link and
    // the FFC change places
    for(int i = 0; i < tmpscr[0].ffc_count(); ++i)
    {
        if(!tmpscr[0].ffdata[i] || !ffc_at(i, tx, ty))
            continue;

        const Q30Combo *c = h_combo(H(i));

        if(!c || c->type != Q30C_SWITCHHOOK)
            continue;

        sw_start((int)itemsbuf[pitem].misc5, pitem, -1, NULL, NULL, i);

        if(item_usesound2(pitem))
            sfx(item_usesound2(pitem), pan(wx));

        stop_sfx(itemsbuf[pitem].usesound);
        w->step = 0;
        return 2;
    }

    int target = ((ty >> 4) << 4) + (tx >> 4);
    bool found = false;

    for(int q = sw_maxlayer(); q >= 0 && !found; --q)
    {
        H h(q, target);
        found = h_scr(h) && hookable(h_combo(h));
    }

    if(!found)
        return 0;

    int player = sw_link_pos();

    if(player < 0 || player == target)
        return 1;       // on its own square: the head ends (its end lets Link go)

    sw_start((int)itemsbuf[pitem].misc5, pitem, target, NULL);

    if(item_usesound2(pitem))
        sfx(item_usesound2(pitem), pan(wx));

    stop_sfx(itemsbuf[pitem].usesound);
    w->step = 0;
    return 2;
}

// The hook's tip, before it moves this frame: a switchable combo, a grabbable item or an FFC
// showing a switch-hook block starts the switch. Returns 0 to carry on, 1 if the head should
// end this frame (weapons.cpp then removes it), 2 while a switch holds it still.
int q30_switchhook_frame(weapon *w)
{
    if(!q30_active() || w->parentitem < 0 || q30_item_family(w->parentitem) != Q30_ITYPE_SWITCHHOOK || w->misc != 0)
        return 0;

    if(g_sw.active)
    {
        w->step = 0;
        return 2;
    }

    // an enemy the head is already on (its first frame skips the check at the end of its animate)
    if(switch_weapon_check(w))
    {
        w->step = 0;
        return 2;
    }

    const int pitem = w->parentitem;

    // an item it can grab (upstream: the same items a hookshot would drag), switched with Link
    for(int j = 0; j < items.Count(); ++j)
    {
        item *it = (item *)items.spr(j);

        if(!it->hit(w) || q30_sprite_sinks(it))
            continue;

        const bool key = itemsbuf[it->id].family == itype_key || itemsbuf[it->id].family == itype_lkey;
        const bool grab = ((it->pickup & ipTIMER) && it->clk2 >= q30_item_spawn_flicker())
                          || ((q30_item_flag(pitem, ITEM_FLAG4) || (it->pickup & Q30_IP_CANGRAB) || (key && q30_item_flag(pitem, Q30_ITEM_FLAG7)))
                              && it->PriceIndex < 0 && !(it->pickup & ipDUMMY));

        if(!grab)
            continue;

        it->clk2 = q30_item_timeout_dur() / 2;  // half the time a timed item lasts: it doesn't vanish mid-switch
        sw_start((int)itemsbuf[pitem].misc5, pitem, -1, NULL, it);

        if(item_usesound2(pitem))
            sfx(item_usesound2(pitem), pan(int(w->x)));
        else if(g_misc_sfx[MSFX_SWITCHED_SND])
            sfx(g_misc_sfx[MSFX_SWITCHED_SND], pan(int(w->x)));

        stop_sfx(itemsbuf[pitem].usesound);
        w->step = 0;
        return 2;
    }

    const int wx = int(w->x), wy = int(w->y), d = w->dir;

    if(d > right && d <= r_down)        // diagonally: what is beside it, then what is above or below it
    {
        const int r = switchhook_at(pitem, w, wx + ((d == l_up || d == l_down) ? 6 : 9), wy + 13);
        return r ? r : switchhook_at(pitem, w, wx + ((d == l_up || d == r_up) ? 2 : 12), wy + ((d == l_up || d == r_up) ? 7 : 12));
    }

    return switchhook_at(pitem, w, wx + (d == up ? 2 : d == down ? 12 : d == left ? 6 : 9), wy + (d == up ? 7 : d == down ? 12 : 13));
}

bool q30_switchhook_held(const weapon *w)
{
    return g_sw.active && w && (w->id == wHookshot || w->id == wHSHandle);
}

// sprite.cpp's q30_sprite_switch_hook: the hook (head, handle, chain), the enemy and the item
// being switched flicker or rise as Link does (upstream's sprite::draw for switch_hooked).
static int switch_sprite(const sprite *s)
{
    if(!g_sw.active || g_sw.style == SWSTYLE_POOF)
        return 0;

    const long uid = const_cast<sprite *>(s)->getUID();     // (2.53's getUID isn't const)
    bool part = (g_sw.enemy_uid && uid == g_sw.enemy_uid) || (g_sw.item_uid && uid == g_sw.item_uid)
                || s == Lwpns.spr(Lwpns.idFirst(wHookshot)) || s == Lwpns.spr(Lwpns.idFirst(wHSHandle));

    for(int j = 0; !part && j < chainlinks.Count(); ++j)
        part = s == chainlinks.spr(j);

    if(!part)
        return 0;

    if(g_sw.style == SWSTYLE_FLICKER)
        return q30_switchhook_hide_link() ? -1 : 0;

    return q30_switchhook_rise();
}

// upstream's sprite::switch_hooked (sprite->SwitchHooked): while a switch goes on, Link, the
// enemy, item or FFC being switched, and the hook's head, handle and chain
bool q30_switch_hooked(sprite *s, int ffc)
{
    if(!q30_active() || !g_sw.active)
        return false;

    if(ffc >= 0)
        return g_sw.ffc == ffc;

    if(!s)
        return false;

    if(s == (sprite *)&Link)
        return true;

    const long uid = s->getUID();

    if((g_sw.enemy_uid && uid == g_sw.enemy_uid) || (g_sw.item_uid && uid == g_sw.item_uid)
       || s == Lwpns.spr(Lwpns.idFirst(wHookshot)) || s == Lwpns.spr(Lwpns.idFirst(wHSHandle)))
        return true;

    for(int j = 0; j < chainlinks.Count(); ++j)
        if(s == chainlinks.spr(j))
            return true;

    return false;
}

// (declared here, at file scope: a block-scope extern inside the unnamed namespace below would
// name a variable of that namespace with GCC and Clang)
extern int (*q30_sprite_switch_hook)(const sprite *);

namespace
{
struct InstallSwitchSpriteHook
{
    InstallSwitchSpriteHook()
    {
        q30_sprite_switch_hook = switch_sprite;
    }
} install_switch_sprite_hook;
}

// How each player weapon meets an enemy's defenses: upstream's weaponToDefence, as the
// slots are stored in the quest. -1 for weapons left to the engine.
static int sw_defense_slot(int id)
{
    switch(id)
    {
    case wBrang: return 0;
    case wBomb: return 1;
    case wSBomb: return 2;
    case wArrow: return 3;
    case wFire: return 4;
    case wMagic: return 6;
    case wBeam: return 10;
    case wRefBeam: return 11;
    case wRefMagic: return 12;
    case wRefFireball: return 13;
    case wRefRock: return 14;
    case wStomp: return 15;
    case wCByrna: return 16;
    case wBait: return 31;
    case wWind: return 32;
    case wSSparkle: case wFSparkle: return 33;
    case wWhistle: return 35;
    case Q30W_THROWN: return 37;
    }

    if(id >= wScript1 && id <= wScript10)
        return 20 + (id - wScript1);

    return -1;
}

// upstream's weaponToDefence in full, for enemy::takehit; upstream's own numbers for the weapons
// 2.53 doesn't have (a weapon can imitate them)
int q30_weapon_defense_slot(int id)
{
    switch(id)
    {
    case wLitBomb: return edefBOMB;
    case wLitSBomb: return edefSBOMB;
    case wWand: return edefWAND;
    case wHookshot: case wHSHandle: case wHSChain: return edefHOOKSHOT;
    case wHammer: return edefHAMMER;
    case wSword: return edefSWORD;
    case 41: return 30;     // wIce
    case 43: return 34;     // wSound: Sonic
    case Q30W_THROWN: return 37;
    case 53: return 38;     // wRefArrow
    case 54: return 39;     // wRefFire
    case 55: return 40;     // wRefFire2
    }

    return sw_defense_slot(id);
}

bool q30_weapon_is_switchhook(weapon *w)
{
    return q30_active() && w->parentitem >= 0 && q30_item_family(w->parentitem) == Q30_ITYPE_SWITCHHOOK;
}


static bool in_lwpns(weapon *w)
{
    for(int i = 0; i < Lwpns.Count(); ++i)
        if(Lwpns.spr(i) == w)
            return true;

    return false;
}

// An enemy hit by a weapon its defence against is "Switch w/ Player" (guys.cpp's enemy::q30_defend, any
// weapon, the sword too): they change places, in the player's own switching style.
bool q30_switch_with_enemy(enemy *e)
{
    if(g_sw.active || sw_unswitchable(e))
        return false;

    sw_start(g_init_switch_style, -1, -1, e);

    if(g_misc_sfx[MSFX_SWITCHED_SND])
        sfx(g_misc_sfx[MSFX_SWITCHED_SND], pan(int(e->x)));

    return true;
}

// Before the frame's collision check: the switch hook's head meeting an enemy it can switch
// with. Returns true if a switch started.
static bool switch_weapon_check(weapon *w)
{
    if(g_sw.active || w->dead != -1 || screenscrolling)
        return false;

    bool head = w->id == wHookshot && w->misc == 0 && w->parentitem >= 0 && q30_item_family(w->parentitem) == Q30_ITYPE_SWITCHHOOK;

    if(!head || !in_lwpns(w))
        return false;

    for(int j = 0; j < guys.Count(); ++j)
    {
        enemy *e = (enemy *)guys.spr(j);

        if(e->dying || e->clk < 0 || e->hclk > 0 || e->superman || !e->hit(w))
            continue;

        int d = guy_defense(e->id & 0xFFF, FILE_DEF_SWITCHHOOK);

        if(sw_debug())
            al_trace("swdbg enemy %d (family %d) hit by %d, defense %d\n", e->id & 0xFFF, e->family, w->id, d);

        if(d == FILE_edSWITCH_DEF)
        {
            if(!q30_switch_with_enemy(e))
                continue;

            stop_sfx(itemsbuf[w->parentitem].usesound);
            w->step = 0;    // the head stays on the enemy through the switch
            return true;
        }

        // the hook's own defense: damage outcomes still switch (upstream's defend returns -1)
        int power = w->power;

        switch(d)
        {
        case FILE_edNORMAL: break;
        case FILE_edHALF: power = zc_max(1, power / 2); break;
        case FILE_edQUARTER: power = zc_max(1, zc_max(1, power / 2) / 2); break;
        case FILE_ed2x: power *= 2; break;
        case FILE_ed3x: power *= 3; break;
        case FILE_ed4x: power *= 4; break;
        case FILE_ed1HKO: power = e->hp; break;
        default: return false;      // blocked, stunned or ignored: the engine's hookshot hit
        }

        if(sw_unswitchable(e))
            return false;

        if(w->power > 0 && power > 0)
        {
            e->hp -= power;
            e->hclk = 33;

            if(e->hitsfx)
                sfx(e->hitsfx, pan(int(e->x)));
        }

        int item = w->parentitem;
        sw_start((int)itemsbuf[item].misc5, item, -1, e);

        if(item_usesound2(item))
            sfx(item_usesound2(item), pan(int(w->x)));
        else if(g_misc_sfx[MSFX_SWITCHED_SND])
            sfx(g_misc_sfx[MSFX_SWITCHED_SND], pan(int(w->x)));

        stop_sfx(itemsbuf[item].usesound);
        w->step = 0;            // the head stays on the enemy through the switch
        return true;
    }

    return false;
}

void q30_switchhook_update()
{
    // something else let go of Link (a hit, a warp, a script): the switch is over
    if(g_sw.active && !hookshot_frozen)
        sw_clear();

    if(!g_sw.active && Lwpns.idFirst(wHookshot) < 0)
        g_sw_pending_cost = -1;
}

bool q30_quest_rule(int id)
{
    return quest_header_zelda_version >= 0x255 && g_rules_known && get_bit(g_rules, id) != 0;
}

// Game->FFRules[] from a script: any of upstream's rules.
bool q30_script_rule_get(long id)
{
    return g_rules_known && id >= 0 && id < (long)sizeof(g_rules) * 8 && get_bit(g_rules, (int)id) != 0;
}

void q30_script_rule_set(long id, bool on)
{
    if(g_rules_known && id >= 0 && id < (long)sizeof(g_rules) * 8)
        set_bit(g_rules, (int)id, on ? 1 : 0);
}

extern dword q255_compat_rule_version;

// q30_types.cpp: the compat rule version from which a clear bit means the rule is off (ZQuest's
// subscreen layout editor asks the same table)
dword q30_compat_rule_since(int id);

bool q30_compat_rule(int id)
{
    return quest_header_zelda_version < 0x255 || q30_quest_rule(id) || q255_compat_rule_version < q30_compat_rule_since(id);
}

extern int q255_header_build;
extern int q255_header_version[3];

// Rules upstream's readrules turns on by what a quest was saved in: in a 3.0 quest by the compat rule
// version, in a 2.55 one by the header's version (its branch can't raise the compat rule version), or
// by the compat rule version in both (patch 0). 595 and 599 went by the compat rule version alone
// before prerelease 242, so 2.55.15 and later quests couldn't turn them off. The bits are set as the
// quest loads, so a script reads them in Game->FFRules[] and can turn them off, as there.
static void q30_set_version_rules()
{
    static const struct { int id; dword compat; int patch; } since[] =
    {
        { 253, 10, 0 },         // qr_CANDLES_SHARED_LIMIT
        { 250, 8, 0 },          // qr_HARDCODED_LITEM_LTMS
        { 295, 12, 0 },         // qr_OLD_FLAMETRAIL_DURATION
        { 263, 20, 0 },         // qr_CUSTOMWEAPON_IGNORE_COST
        { 266, 22, 0 },         // qr_BROKEN_KEEPOLD_FLAG
        { 287, 5, 0 },          // qr_NO_LANMOLA_RINGLEADER
        { 315, 16, 0 },         // qr_OLD_TILE_INITIALIZATION
        { 322, 19, 0 },         // qr_BROKEN_ITEM_CARRYING
        { 326, 21, 0 },         // qr_WIZZROBES_DONT_OBEY_STUN
        { 328, 21, 0 },         // qr_MANHANDLA_BLOCK_SFX
        { 333, 24, 0 },         // qr_WARPS_RESTART_DMAPSCRIPT
        { 337, 26, 0 },         // qr_OLD_KEESE_Z_AXIS
        { 338, 26, 0 },         // qr_POLVIRE_NO_SHADOW
        { 343, 29, 0 },         // qr_OLD_LOCKBLOCK_COLLISION
        { 353, 34, 0 },         // qr_OLD_FFC_SPEED_CAP
        { 356, 41, 0 },         // qr_BROKENHITBY
        { 401, 36, 0 },         // qr_OLD_SHALLOW_SFX
        { 402, 38, 0 },         // qr_BUGGED_LAYERED_FLAGS
        { 405, 40, 0 },         // qr_MOVINGBLOCK_FAKE_SOLID
        { 410, 42, 0 },         // qr_BROKEN_MOVING_BOMBS
        { 411, 43, 0 },         // qr_OLD_BOMB_HITBOXES
        { 435, 62, 0 },         // qr_OLD_BROKEN_WARPEX_MUSIC
        { 467, 89, 0 },         // qr_BROKEN_ARMOS_GRAVE_BIGHITBOX_COLLISION
        { 436, 63, 0 },         // qr_BROKEN_LIFTSWIM
        { 438, 64, 0 },         // qr_BROKEN_FLAME_ARROW_REFLECTING
        { 460, 84, 11 },        // qr_CUSTOM_WEAPON_BROKEN_SIZE
        { 461, 85, 0 },         // qr_OLD_WEAPON_REFLECTION (3.0's own: on in every 2.55 quest)
        { 413, 46, 0 },         // qr_BROKEN_RAFT_SCROLL
        { 418, 49, 0 },         // qr_FAIRY_FLAG_COMPAT
        { 420, 50, 0 },         // qr_OLD_LENS_LAYEREFFECT
        { 426, 54, 0 },         // qr_WALKTHROUGHWALL_NO_DOORSTATE
        { 427, 55, 0 },         // qr_SPOTLIGHT_IGNR_SOLIDOBJ
        { 428, 56, 0 },         // qr_BROKEN_LIGHTBEAM_HITBOX
        { 432, 60, 0 },         // qr_SEPARATE_BOMBABLE_TAPPING_SFX
        { 437, 63, 0 },         // qr_BROKEN_GENERIC_PUSHBLOCK_LOCKING
        { 444, 73, 0 },         // qr_OLD_LANDING_SFX
        { 449, 77, 0 },         // qr_BROKEN_ICY_FLOOR_SIDEVIEW
        { 445, 73, 0 },         // qr_FIRE_LEVEL_TRIGGERS_ARENT_WEAPONS
        { 456, 82, 0 },         // qr_EW_ROCKS_HARDCODED_BREAK_ON_SOLID
        { 459, 83, 11 },        // qr_BROKEN_BLOCKHOLE_PITFALLS
        { 471, 90, 0 },         // qr_OLD_WEAPON_DRAW_ANIMATE_TIMING
        { 490, 122, 17 },       // qr_BROKEN_FFC_WRAP_CHANGERS
        { 566, 99, 13 },        // qr_NO_DEATH_EVENTS_FOR_SEGMENTED_ENEMY_CORES
        { 485, 78, 0 },         // qr_SCRIPTS_SCREEN_DRAW_LIGHT_NO_OFFSET
        { 572, 105, 14 },       // qr_BROKEN_0_DAMAGE_BRANG_HSHOT
        { 582, 110, 0 },        // qr_MAP_SPOILS_DARKROOMS
        { 574, 106, 14 },       // qr_BROKEN_SPINTILE_COMBO_CHANGE
        { 586, 112, 15 },       // qr_BROKEN_PLAYER_SOLIDPUSH
        { 591, 113, 0 },        // qr_QUAKE_HAMMER_IN_AIR
        { 593, 114, 0 },        // qr_BROKEN_LENS_HINTS_SECRETS
        { 596, 115, 15 },       // qr_KNOCKBACK_THROUGH_PLATFORMS
        { 597, 115, 15 },       // qr_BROKEN_SIDEVIEW_SOLID_FFC_COLLISION
        { 481, 74, 9 },         // qr_BROKEN_SCRIPTS_SCROLLING_HERO_POSITION
        { 492, 123, 17 },       // qr_OLD_SCRIPTS_TRUNCATE_TO_ARRAY_SIZE
        { 493, 124, 20 },       // qr_BROKEN_NEWER_MOVEMENT_WATER_HOPS
        { 494, 125, 20 },       // qr_SLOW_SOLID_WATER_HOPS
        { 495, 34, 0 },         // qr_OLD_250_ENEMY_SIDEVIEW_PLATFORM_HITBOX
        { 496, 126, 0 },        // qr_OLD_HERO_SCRIPT_GRAPHICS
        { 563, 65, 0 },         // qr_BROKEN_SIDEVIEW_SPRITE_JUMP
        { 565, 98, 13 },        // qr_BUGGY_MULTIPLE_WIND
        { 580, 109, 15 },       // qr_BROKEN_PUSHBLOCK_TRIGGER_GROUPS
        { 584, 111, 15 },       // qr_BROKEN_ENEMY_SIDEVIEW_PLATFORM_HITBOX
        { 595, 115, 15 },       // qr_CHESTS_SIGNS_LOCKBLOCKS_ABOVE_2
        { 599, 117, 15 },       // qr_BROKEN_LARGE_ARMOS_ANIM
        { 688, 35, 0 },         // qr_ZS_NO_NEG_ARRAY
        { 441, 67, 0 },         // qr_OLD_HERO_WARP_RETSQUARE
        { 693, 80, 0 },         // qr_ZS_OLD_SUSPEND_FFC
        { 691, 69, 0 },         // qr_SETENEMYWEAPONSOUNDSONWPNCHANGE
        { 430, 59, 0 },         // qr_SCRIPT_CONTHP_IS_HEARTS
        { 479, 97, 13 },        // qr_DRAWCOMBO_IGNORES_FRAME
        { 484, 76, 0 },         // qr_INVERTED_DARK_COMBO_TRIGGERS
        { 598, 116, 0 },        // qr_OLD_SUMMONER_COUNTS
        { 347, 31, 0 }          // qr_GOHMA_UNDAMAGED_BUG
    };

    const int *v = q255_header_version;

    for(size_t i = 0; i < sizeof(since) / sizeof(since[0]); ++i)
        if(v[0] >= 3 || !since[i].patch ? q255_compat_rule_version < since[i].compat
                                        : v[0] < 2 || (v[0] == 2 && (v[1] < 55 || (v[1] == 55 && v[2] < since[i].patch))))
            set_bit(g_rules, since[i].id, 1);

    // and by the header's build alone, before the compat rule version was there
    static const struct { int id, build; } builds[] =
    {
        { 177, 47 },            // qr_ENEMY_BROKEN_TOP_HALF_SOLIDITY
        { 185, 47 },            // qr_0AFRAME_ITEMS_IGNORE_AFRAME_CHANGES
        { 186, 47 },            // qr_OLD_ENEMY_KNOCKBACK_COLLISION
        { 203, 49 },            // qr_NO_OVERWRITING_HOPPING
        { 651, 42 },            // qr_OLDEWPNPARENT
        { 666, 48 },            // qr_SETENEMYWEAPONSPRITESONWPNCHANGE
        { 655, 46 },            // qr_CLEARINITDONSCRIPTCHANGE
        { 683, 52 },            // qr_OLD_PRINTF_ARGS
        { 211, 54 },            // qr_BROKEN_RING_POWER
        { 230, 59 },            // qr_ALLOW_EDITING_COMBO_0
        { 663, 47 }             // qr_DISALLOW_SETTING_RAFTING
    };

    for(size_t i = 0; i < sizeof(builds) / sizeof(builds[0]); ++i)
        if(quest_header_zelda_version == 0x255 && q255_header_build < builds[i].build)
            set_bit(g_rules, builds[i].id, 1);

    if(quest_header_zelda_version == 0x255 && q255_header_build < 46 && get_bit(quest_rules, qr_SELECTAWPN))
        set_bit(g_rules, 172, 1);       // qr_NO_L_R_BUTTON_INVENTORY_SWAP
}

// One of those rules, for the engine: on in a 2.53 quest.
bool q30_version_rule(int id)
{
    return quest_header_zelda_version < 0x255 || !g_rules_known || q30_quest_rule(id);
}

// Upstream's compat_qr_hide_bottom_pixels (core/qst.cpp): a quest saved before 2.55.9 that has a
// scripted active subscreen, or a script setting one of the values that mean "the old bottom of
// the screen", keeps the bottom 8 rows hidden.
static bool compat_hide_bottom_pixels()
{
    const int *v = q255_header_version;

    if(v[0] > 2 || (v[0] == 2 && (v[1] > 55 || (v[1] == 55 && v[2] >= 9))))
        return false;

    for(int i = 0; i < MAXDMAPS; ++i)
    {
        const Q30ScriptRef *r = q30_dmap_script(i, q30_dmap_active_subscreen);

        if(r && r->script > 0 && r->script < 256 && q30_dmap_scripts[r->script])
            return true;
    }

    if(!strcmp(QHeader.title, "Yuurand: Tales of the Labyrinth"))
        return true;

    extern ffscript *zasm30_stream;
    std::vector<ffscript *> all;
    all.push_back(zasm30_stream);
    for(int i = 0; i < 512; ++i) all.push_back(ffscripts[i]);
    for(int i = 0; i < 256; ++i) { all.push_back(itemscripts[i]); all.push_back(guyscripts[i]); all.push_back(wpnscripts[i]); all.push_back(screenscripts[i]); }
    for(int i = 0; i < NUMSCRIPTGLOBAL; ++i) all.push_back(globalscripts[i]);
    for(int i = 0; i < 3; ++i) all.push_back(linkscripts[i]);
    for(int i = 0; i < Q30_GLOBAL_SLOTS; ++i) all.push_back(q30_global_scripts[i]);
    for(int i = 0; i < Q30_HERO_SLOTS; ++i) all.push_back(q30_hero_scripts[i]);
    for(int i = 0; i < 256; ++i)
    {
        all.push_back(q30_lwpn_scripts[i]); all.push_back(q30_ewpn_scripts[i]); all.push_back(q30_dmap_scripts[i]);
        all.push_back(q30_itemsprite_scripts[i]); all.push_back(q30_subscreen_scripts[i]);
    }
    for(int i = 0; i < 512; ++i) { all.push_back(q30_combo_scripts[i]); all.push_back(q30_generic_scripts[i]); }

    for(size_t s = 0; s < all.size(); ++s)
        for(int pc = 0; all[s] && pc < 20000000 && all[s][pc].command != 0xFFFF; ++pc)
        {
            const word c = all[s][pc].command;

            if(c != SETV && c != PUSHV)
                continue;

            const long value = all[s][pc].arg2;

            if(value == 167000000 || value == 168000000 || value == 167870000 || value == 167910000 || value == 168130000)
                return true;
        }

    return false;
}

#include "player_options.h"
#include "replay.h"

bool q30_show_bottom_8px()
{
    enum { QR_HIDE_BOTTOM_8_PIXELS = 482 };

    if(quest_header_zelda_version < 0x255)
        return false;

    // (Settings > More Options)
    if(zc_player_opt.bottom_8_px && !replay_active())
        return zc_player_opt.bottom_8_px == 1;

    return !q30_quest_rule(QR_HIDE_BOTTOM_8_PIXELS) && !compat_hide_bottom_pixels();
}
extern int q255_combo_section_version;

// Slashing a ->Next combo (upstream's check_slash_block). 2.55 build 50 stopped those
// combos opening the 16-31 secret under them; quests from earlier builds keep the old way
// through qr_OLD_SLASHNEXT_SECRETS (680). Combo sections 13 to 20 come from builds that
// skipped every flag on them, so upstream turns on qr_BUGGY_BUGGY_SLASH_TRIGGERS (318).
int q30_slash_next_skip(int type)
{
    if(!q30_active() || !isCuttableNextType(type))
        return 0;

    if(q255_header_build < 50 || q30_quest_rule(680))
        return 0;

    if(q30_quest_rule(318) || (q255_combo_section_version >= 13 && q255_combo_section_version < 21))
        return 2;

    return 1;
}

// ---- 3.0 scrolling regions: each screen's own trigger state (q30_triggers.h) ------------------
// Every screen of a region stays live while Link is in it (q30_regions.h). The one he is on uses
// g_pos and friends; each other keeps its own here, swapped in while it runs, so a screen's
// timers and trigger states go on where they were when Link comes back to it.

struct Q30TrigScreenState
{
    std::vector<PosInfo> pos;
    PosInfo ffcpos[Q30_MAXFFCS];
    bool secrets_triggered;     // Screen->SecretsTriggered
};

void *q30_trig_state_new()
{
    Q30TrigScreenState *s = new Q30TrigScreenState;
    s->pos.resize(POSLAYERS * 176);
    s->secrets_triggered = false;
    return s;
}

void q30_trig_state_swap(void *state)
{
    Q30TrigScreenState *s = (Q30TrigScreenState *)state;

    if(!s)
        return;

    pos_setup();
    std::swap(g_pos, s->pos);

    for(int i = 0; i < Q30_MAXFFCS; ++i)
        std::swap(g_ffcpos[i], s->ffcpos[i]);

    std::swap(g_secrets_triggered, s->secrets_triggered);
}

void q30_trig_state_delete(void *state)
{
    delete (Q30TrigScreenState *)state;
}

// q30_trig_screen_load for another screen of the region, loaded beside the current one while it
// stands in for it: its timers start from its combos and its ScreenLoad triggers run, as upstream
// runs them for every screen of a region it loads. The slopes, the screen effects and the level
// state the current screen set up stay as they are.
void q30_trig_screen_load_other()
{
    if(!q30_active() || tmpscr[0].data.empty())
        return;

    pos_setup();
    states_setup();

    for(size_t i = 0; i < g_pos.size(); ++i)
        g_pos[i].clear();

    for(int i = 0; i < Q30_MAXFFCS; ++i)
        g_ffcpos[i].clear();

    // the level and global switch states on its combos
    toggle_switches(g_lvlswitches[cur_dlevel()], true);

    bool states[256];

    for(int q = 0; q < 256; ++q)
        states[q] = g_gswitch_timers[q] != 0;

    toggle_gswitches(states, true);

    for_all_positions(screen_state_on_load, NULL);

    for(int lyr = 0; lyr < POSLAYERS; ++lyr)
        for(int pos = 0; pos < 176; ++pos)
            g_pos[lyr * 176 + pos].data = h_data(H(lyr, pos));

    for(int i = 0; i < Q30_MAXFFCS; ++i)
        g_ffcpos[i].data = tmpscr[0].ffdata[i];

    for_all_positions(screen_trig_visit, (void *)1);
}

// Another screen of the region standing in for the current one (q30_regions.cpp, each frame):
// its combos' timers, shooters and crumbling floors run, as q30_trig_update runs the current
// screen's (upstream updates every screen of a region).
void q30_trig_update_other()
{
    if(!q30_active() || tmpscr[0].data.empty())
        return;

    pos_setup();
    for_all_positions(update_position, NULL);
}

// Whether a screen (its base and layers) has combos q30_trig_update_other has work for.
bool q30_trig_screen_busy(const mapscr *base, const mapscr *layers)
{
    for(int lyr = 0; lyr < POSLAYERS; ++lyr)
    {
        const mapscr *m = lyr ? &layers[lyr - 1] : base;

        if(lyr && !m->valid)
            continue;

        for(int pos = 0; pos < 176 && pos < (int)m->data.size(); ++pos)
        {
            const Q30Combo *c = q30_combo(m->data[pos]);

            if(c && (!c->triggers.empty() || c->type == Q30C_SHOOTER || c->type == Q30C_CRUMBLE))
                return true;
        }
    }

    for(int i = 0; i < base->ffc_count(); ++i)
    {
        const Q30Combo *c = base->ffdata[i] ? q30_combo(base->ffdata[i]) : NULL;

        if(c && (!c->triggers.empty() || c->type == Q30C_SHOOTER))
            return true;
    }

    return false;
}

// A triggered switch hook block (upstream's trigger_switchhookblock): no hookshot, the game's own style of switching
bool q30_switchhook_block(int pos, int ffc)
{
    if(g_sw.active)
        return false;

    sw_start(g_init_switch_style, -1, pos, NULL, NULL, ffc);

    if(pos >= 0 && !g_sw.layerbits)
    {
        sw_end();
        return false;
    }

    return true;
}

// Scripts' switches (upstream's SWITCHNPC, SWITCHITM, SWITCHLW, SWITCHEW and SWITCHCMB):
// doSwitchHook with that object, no hookshot and no item. False if a switch is going on, or
// a combo position finds nothing to switch with on any layer (upstream resets the hookshot then).
bool q30_switchhook_script(int style, int pos, enemy *e, sprite *s)
{
    if(g_sw.active)
        return false;

    sw_start(style, -1, pos, e, s);

    if(pos >= 0 && !g_sw.layerbits)
    {
        sw_end();
        return false;
    }

    return true;
}

// The Magic Mirror's saved portal for scripts (upstream's saved_mirror_portal, savedportal uid 2):
// savedportal->Remove() on it forgets it.
void q30_mirror_portal_remove()
{
    g_portal = Q30_NO_PORTAL;
    states_mark();
}

// A screen has loaded (q30_portals_loadscr): the mirror's portal stands on it before its scripts run
// (cleared when it has none there: what a script sets on it stays until the next screen loads)
void q30_mirror_portal_loadscr()
{
    portal_load();
}

// its script registers, by Q30Portal's fields 0-8, then the fractions of x and y. NULL: no such field.
int *q30_mirror_portal_field(int field)
{
    int *const f[11] = { &g_portal.destdmap, &g_portal.srcdmap, &g_portal.srcscr, &g_portal.destscr, &g_portal.x, &g_portal.y,
                         &g_portal.sfx, &g_portal.warpfx, &g_portal.spr, &g_portal.xf, &g_portal.yf };
    return (field >= 0 && field < 11) ? f[field] : NULL;
}

// The state array again now (kind 9, a script changed the saved portals)
void q30_states_changed()
{
    states_mark();
    states_flush();
}

// A script portal's warp (upstream's handle_portal_collide): Link onto its spot, then to its
// DMap and screen; one that lands where Link can't stand goes back (true then).
bool q30_portal_warp(int x, int y, int dmap, int scr, int effect, int sound)
{
    const MirrorUndo undo = mirror_undo_point();
    Link.setX(x);
    Link.setY(y);
    mirror_warp(dmap, scr, effect, sound);

    if(mirror_bonk())
    {
        mirror_undo(undo, effect, sound);
        return true;
    }

    return false;
}

// the fire levels combo triggers lit a weapon with (q30_weapon_fx.h's burn state)
int q30_wpn_trigger_burn(long uid)
{
    std::map<long, int>::const_iterator it = g_wpn_burn.find(uid);
    return it == g_wpn_burn.end() ? 0 : it->second;
}

// ---- what sets triggers off, for the trigger log (upstream's TriggerData::set_cause) ----
namespace
{
std::string cause_name(TrigCond cond, void *ctx)
{
    if(cond == cond_flag)
        switch((int)(intptr_t)ctx)
        {
        case Q30TF_CMBTYPECAUSES: return "ComboType Causes->";
        case Q30TF_SHUTTER: return "Shutter->";
        case Q30TF_ENEMIESKILLED: return "Enemies->";
        case Q30TF_LENSON: return "Lens On->";
        case Q30TF_LENSOFF: return "Lens Off->";
        case Q30TF_DIVETRIG: return "Dive->";
        case Q30TF_DIVESENSTRIG: return "Dive-> (Sensitive)";
        case Q30TF_BLOCK_TRIGGER_SAME_LAYER: return "Block (Same Layer)";
        case Q30TF_BLOCK_TRIGGER_ANY_LAYER: return "Block (Any Layer)";
        case Q30TF_PUSHEDTRIG: return "Pushed->";
        }

    if(cond == cond_copycat) return q30_text("Copycat %d", g_copycat_id);
    if(cond == cond_large) return "Large Combo Copycat";
    if(cond == cond_level_trigger) return "LevelState toggles";
    if(cond == cond_global_trigger) return "GlobalState toggles";
    if(cond == cond_screenload) return "On screen load";
    if(cond == cond_screenunload) return "On screen unload";
    if(cond == cond_secrets) return "Secrets->";
    if(cond == cond_quake) return "Quake Hammer";
    if(cond == cond_auto) return "Always";
    if(cond == cond_step_nonsens || cond == cond_step_any) return *(const bool *)ctx ? "Step-> or Swim->" : "Step->";
    if(cond == cond_step_sens) return *(const bool *)ctx ? "Step-> or Swim-> (Sensitive)" : "Step-> (Sensitive)";
    if(cond == cond_land_here) return "Land Here->";
    if(cond == cond_land_anywhere) return "Land Anywhere->";
    if(cond == cond_push) return "Push->";
    if(cond == cond_light) return "Light beam";
    return std::string();
}
}
