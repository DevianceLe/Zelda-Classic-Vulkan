// The "Show Walkability" overlay of a 2.55 or 3.0 quest, as 3.0's ZQuest draws it (put_walkflags,
// put_walkflags_layered; prerelease 246's fix for liquids with effect squares off included): solid
// squares, deep and shallow liquid by the quest's rules and the effect squares, what a bridge covers,
// slopes, sideview ladders and platforms, and solid FFCs. 2.53's quests keep 2.53's overlay
// (zq_class.cpp).

#include "precompiled.h" //always first

#include "zdefs.h"
#include "zsys.h"
#include "zc_custom.h"
#include "zq_class.h"
#include "zquest.h"
#include "zq_flags.h"
#include "zq_q255.h"
#include "zq_q255_store.h"
#include "zq_walk_overlay.h"

extern newcombo *combobuf;

namespace
{
bool walk_rule(int id)
{
    const size_t b = (size_t)id / 8;
    return b < zq255.rules.size() && (zq255.rules[b] & (1 << (id % 8))) != 0;
}

const Q30Combo *walk_extra(int id) { return zq255.combos[id]; }
int walk_type(int id) { return zq_combo_type(id); }
int walk_flag_number(int flag) { return zq_flag_number(flag); }
int walk_color(int c) { return vc(c); }

#include "../game/q255_walk_draw.h"
}

bool zq255_walk_combo(BITMAP *dest, int x, int y, int combo)
{
    if(!zq255_quest_is_newer())
        return false;

    const Cell c(combo);

    if(c.type == Q30C_BRIDGE && walk_rule(RULE_OLD_BRIDGE_COMBOS))
        return true;

    for(int i = 0; i < 4; ++i)
    {
        const int tx = ((i & 2) << 2) + x, ty = ((i & 1) << 3) + y;

        if(c.eff(i) && c.liquid() && !c.solid_is_not(i))
            rectfill(dest, tx, ty, tx + 7, ty + 7, vc(11));

        if(c.shallow(i))
            dots(dest, tx, ty, 8, vc(11));

        if(c.sol(i) && !c.solid_is_not(i))
        {
            if(c.type == cLADDERHOOKSHOT && c.eff(i))
                dots(dest, tx, ty, 8, vc(7), vc(6));
            else
                rectfill(dest, tx, ty, tx + 7, ty + 7,
                         c.type == cLADDERONLY ? vc(6) : c.type == cHOOKSHOTONLY ? vc(7) : vc(4));
        }

        if(c.hurts() && c.eff(i))
            dots(dest, tx, ty, 8, vc(14));
    }

    slope(dest, x, y, c);

    if(c.flag == FLAG_SVLADDER)
        ladder(dest, x, y, false);
    else if(c.flag == FLAG_SVPLATFORM)
        line(dest, x, y, x + 15, y, vc(6));

    return true;
}

bool zq255_walk_squares(BITMAP *dest, int x, int y, const mapscr *scr, const mapscr *preview, const int *shown,
                        int first, int last, int step, bool ffcs)
{
    if(!zq255_quest_is_newer())
        return false;

    Layers m = { { scr } };

    for(int k = 0; k < 6; ++k)
    {
        const int map = scr->layermap[k] - 1, n = map * MAPSCRS + scr->layerscreen[k];

        if(map >= 0 && map < map_count && n < (int)TheMaps.size())
            m.s[k + 1] = preview ? &preview[k] : &TheMaps[n];
    }

    // (as before, a layer the screen hasn't got shows nothing of its own)
    for(int l = 0; l < 3; ++l)
        for(int pos = first; shown[l] && m.s[l] && pos <= last; pos += step)
            draw_cell(dest, ((pos & 15) << 4) + x, (pos & 0xF0) + y, m, pos, l);

    if(ffcs)
        draw_ffcs(dest, x, y, scr);

    return true;
}
