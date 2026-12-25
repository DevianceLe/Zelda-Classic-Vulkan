//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  link.cc
//
//  Link's class: LinkClass
//  Handles a lot of game play stuff as well as Link's
//  movement, attacking, etc.
//
//--------------------------------------------------------

#ifndef __GTHREAD_HIDE_WIN32API
#define __GTHREAD_HIDE_WIN32API 1
#endif                            //prevent indirectly including windows.h

#include "precompiled.h" //always first
#include "port/game/zc_rng.h"       // the game's random numbers (2.55/3.0: upstream's generators)
#include "port/game/q30_math.h"     // zc_sin & co.: upstream's deterministic trig for 2.55/3.0 quests

#include <string.h>
#include <set>
#include <map>
#include <algorithm>
#include <stdio.h>

#include "link.h"
#include "guys.h"
#include "subscr.h"
#include "zc_subscr.h"
#include "decorations.h"
#include "gamedata.h"
#include "zc_custom.h"
#include "title.h"
#include "ffscript.h"
#include "mem_debug.h"
#include "zscriptversion.h"
#include "zc_sys.h"
#include "replay.h"   // replay_active(): in a 2.55/3.0 replay the whistle waits out its sound's length
#include "port/game/q30_triggers.h"
#include "port/game/q30_regions.h"
#include "port/game/q30_scripts.h"
#include "port/game/session_replay.h"
#include "port/game/q30.h"

extern int skipcont;                          // zelda.cpp
int q30_gameover_screen_setting(int index);   // title.cpp: the game over screen's background (0) and text colour (1)
bool q30_screen_music_is_playing(int dmap, int scr);   // q30_audio.cpp

// On 2.55+ quests a bridge hides what's under it from Link; 2.53 quests get MAPCOMBO unchanged.
#define MAPCOMBO(x,y) q30_link_mapcombo((x),(y))
#define COMBOTYPE(x,y) (combobuf[q30_link_mapcombo((x),(y))].type)
// Link's walkability tests are made from the height he stands at (2.55+ quests: "walk-on-top"
// combos with a Z height, crystal switch blocks walked on); plain _walkflag for a 2.53 quest.
#define _walkflag(x,y,cnt) q30_hero_walkflag((x),(y),(cnt))
extern byte zc_192b163_compatibility;
bool q30_quest_rule(int id);

// Wavy and Cancel Warps change places, as in 1.92 beta 163: the player's setting for the old quests,
// and qr_192b163_WARP (280) for 2.55/3.0 ones (upstream has only the rule)
static inline bool q30_192b163_warps()
{
    return q30_active() ? q30_quest_rule(280) : zc_192b163_compatibility != 0;
}
extern word quest_header_zelda_version;
extern word quest_header_zelda_build; 
extern  zquestheader QHeader;
extern LinkClass Link;
extern byte emulation_patches[emuLAST];
extern byte epilepsyFlashReduction;

using std::set;

extern int draw_screen_clip_rect_x1;
extern int draw_screen_clip_rect_x2;
extern int draw_screen_clip_rect_y1;
extern int draw_screen_clip_rect_y2;
//extern bool draw_screen_clip_rect_show_link;
extern bool global_wait;
extern bool q30_reset_game_frame;   // zelda.cpp: a 2.55/3.0 scroll ended, the next frame starts at once
extern std::map<long, byte> g_q30_door_none;  // q255_maps.cpp: doors a 2.55/3.0 quest left as dNONE (read as walls)

// 2.55/3.0 with the newer respawn points: the DMap and screen of the respawn point (entry_x,
// entry_y), upstream's respawn_dmap / respawn_scr. A scroll onto unsafe ground keeps the point
// on the screen Link came from, and a drowning or a fall warps him back to it (go_respawn_point).
static long q30_active_wind = 0;        // upstream's active_wind: the whirlwind that has Link (its UID)
static int q30_respawn_dmap = -1, q30_respawn_scr = -1;
static void q30_respawn_here()
{
    q30_respawn_dmap = currdmap;
    q30_respawn_scr = currscr;
}
void q30_respawn_warp(int dmap, int scr);   // q30_triggers.cpp

// Hero->RespawnDMap and RespawnScreen: which 0 the DMap, 1 the screen on its map
int q30_respawn_place(int which, bool write, int v)
{
    if(q30_respawn_dmap < 0)
        q30_respawn_here();

    int &place = which ? q30_respawn_scr : q30_respawn_dmap;

    if(write)
        place = v;

    return place;
}

int link_count = -1;
int link_animation_speed = 1; //lower is faster animation
int z3step = 2;
bool did_scripta=false;
bool did_scriptb=false;
bool did_scriptl=false;
byte lshift = 0;
int dowpn = -1;
int directItem = -1; //Is set if Link is currently using an item directly
int directItemA = -1;
int directItemB = -1;
int directWpn = -1;
int whistleitem=-1;
extern word g_doscript;

void playLevelMusic();

byte lsteps[8] = { 1, 1, 2, 1, 1, 2, 1, 1 };     // (2.55/3.0 scripts can change it: Hero->Steps[])
long q30_hero_shove = 65000;    // 2.55/3.0: Hero->ShoveOffset in 1/10000ths (upstream's shove_offset, 6.5 to start)


// 2.55/3.0: upstream's _walkflag takes Link's position cut off to whole pixels (zfix_round's
// ROUND_TRUNC) where 2.53's fix goes to the nearest. With the fractions of a pixel Link stops on
// in those quests (the swim steps, for one) that decides whether his head meets a ceiling.
extern word quest_header_zelda_version;
extern int q255_header_build;           // q255_basic.cpp: a 2.55 quest's build
extern int q255_header_version[3];      // q255_basic.cpp: a 2.55/3.0 quest's header version

// (Written under its real name: in this file _walkflag is a macro for q30_hero_walkflag, which
// tests from the height Link stands at; this is that function's overload for fix positions.)
static inline bool q30_hero_walkflag(fix fx, fix fy, int cnt)
{
    if(quest_header_zelda_version < 0x255)
        return q30_hero_walkflag(int(fx), int(fy), cnt);

    return q30_hero_walkflag(int(fx.v / 65536), int(fy.v / 65536), cnt);
}

static inline bool isSideview()
{
    return q30_sideview_gravity(tmpscr) && !ignoreSideview;
}

// 2.55/3.0: a tall grass or shallow water combo names the sprite drawn over Link's feet
// (upstream's attribytes[6]). 0 keeps iwTallGrass / iwRipples; 2.53 quests always get 0.
static int q30_deco_sprite(int cx, int cy, bool grass, bool any_water = false)
{
    int cid = MAPCOMBO(cx, cy);
    const Q30Combo *qc = q30_combo(cid);

    if(!qc || cid <= 0)
        return 0;

    int t = combobuf[cid].type;

    if(grass ? !isGrassType(t) : (t != cSHALLOWWATER && !(any_water && combo_class_buf[t].water)))
        return 0;

    return int(qc->attributes[8 + 6] / 10000);
}

// 2.55/3.0: the tall grass combo at Link's feet, 0 = none (upstream hero.cpp: qr_GRASS_SENSITIVE
// asks four points inside his feet, qr_BUSHESONLAYERS1AND2 layers 1 and 2 too)
static int q30_tall_grass(int x, int y)
{
    const int maxlyr = q30_quest_rule(Q30_QR_BUSHESONLAYERS1AND2) ? 2 : 0;
    const bool sens = q30_quest_rule(Q30_QR_GRASS_SENSITIVE);
    const int xa = sens ? x+4 : x, xb = sens ? x+11 : x+15, ym = sens ? y+12 : y+15;
    bool g1 = false, g2 = false, g3 = !sens, g4 = !sens;

    for(int q = maxlyr; q >= 0; --q)
    {
        g1 = g1 || isGrassType(combobuf[MAPCOMBO2(q-1, xa, y+15)].type);
        g2 = g2 || isGrassType(combobuf[MAPCOMBO2(q-1, xb, y+15)].type);
        g3 = g3 || isGrassType(combobuf[MAPCOMBO2(q-1, xa, y+9)].type);
        g4 = g4 || isGrassType(combobuf[MAPCOMBO2(q-1, xb, y+9)].type);
    }

    if(!(g1 && g2 && g3 && g4))
        return 0;

    for(int q = maxlyr; q >= 0; --q)
    {
        const int cid = MAPCOMBO2(q-1, x+8, ym);

        if(cid > 0 && isGrassType(combobuf[cid].type))
            return cid;
    }

    return 0;
}

// decorations.cpp: whether the tall grass sprite ends, -1 for 2.53 quests (upstream's
// dTallGrass::animate: layers 1 and 2 count too under qr_BUSHESONLAYERS1AND2)
int q30_grass_gone()
{
    if(!q30_active())
        return -1;

    const int x = int(LinkX()), y = int(LinkY());
    const bool lyr = q30_quest_rule(Q30_QR_BUSHESONLAYERS1AND2);
    bool g1 = false, g2 = false;

    for(int q = lyr ? 2 : 0; q >= 0; --q)
    {
        g1 = g1 || isGrassType(combobuf[MAPCOMBO2(q-1, x, y+15)].type);
        g2 = g2 || isGrassType(combobuf[MAPCOMBO2(q-1, x+15, y+15)].type);
    }

    return (Link.q30_hz() > 8 || !(g1 && g2)) ? 1 : 0;
}

// 2.55+ movement rules: no snap to the half-tile grid while walking.
static inline bool q30_no_gridlock()
{
    return q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) || q30_quest_rule(Q30_QR_DISABLE_4WAY_GRIDLOCK);
}

// 2.55+ Hero step rate, in 1/100 pixel per frame (upstream's steprate, tmp_step_boost and
// zinit.heroStep). It sets the walking speed only under qr_NEW_HERO_MOVEMENT or
// qr_NEW_HERO_MOVEMENT2; 2.53 quests never read it.
static int q30_zinit_hero_step = 150;   // zinit.heroStep: the init data, or what a script last wrote
static int q30_steprate = 150;
static int q30_step_boost = 0;

bool q30_classic_dungeon_charting();    // zc_subscr.cpp: 2.55/3.0 rules 213 and 212 (with readrules' compat)
bool q30_no_overworld_charting();

// The quest's init data, as it loads (q255_init.cpp).
void q30_set_init_hero_step(int step)
{
    q30_zinit_hero_step = q30_steprate = step;
    q30_step_boost = 0;
}

int q30_hero_step_rate() { return q30_steprate; }
int q30_hero_step_boost() { return q30_step_boost; }
void q30_set_hero_step_boost(int boost) { q30_step_boost = boost; }

// Hero->Step: upstream also writes zinit.heroStep, so the next game start keeps it, unless
// qr_SCRIPT_WRITING_HEROSTEP_DOESNT_CARRY_OVER (228).
void q30_set_hero_step_rate(int rate)
{
    q30_steprate = rate < 0 ? 0 : rate;

    if(!q30_quest_rule(228))
        q30_zinit_hero_step = q30_steprate;
}

// The swim step's multiplier and divisor under qr_NEW_HERO_MOVEMENT2 (upstream's game->swim_mult and
// swim_div, from the init data's hero_swim_mult / hero_swim_div). Init data before v34 has none:
// upstream's herosprites reader makes them 2/3 for a swim speed over 60, else 1/2 (-1 here).
static int q30_swim_mult = 2, q30_swim_div = 3;

void q30_set_init_swim_step(int mult, int div)
{
    q30_swim_mult = mult;
    q30_swim_div = div;
}

// Upstream's fast_solid_water_hops and hop_in_delay: with 'Disable LA_HOPPING', and without
// qr_SLOW_SOLID_WATER_HOPS (494), Link hops into solid water as soon as he pushes against it, and hops
// in and out at walking speed. Otherwise he pushes for 22 frames first.
extern int q30_game_frame_base;     // zelda.cpp (upstream's global_frame = frame - this during the frame)

static bool q30_fast_water_hops()
{
    return q30_quest_rule(Q30_QR_NO_HOPPING) && !q30_version_rule(494);
}

static int q30_hop_in_delay()
{
    return q30_fast_water_hops() ? 1 : 22;
}

static bool q30_new_hero_movement()
{
    return q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT) || q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2);
}

// upstream's hero_newstep and hero_newstep_diag (moveOld2, the qr_NEW_HERO_MOVEMENT walk without
// qr_NEW_HERO_MOVEMENT2): the most a step may move, the full step after every step but 1.5 at a
// new game's start, so a game's first step is at most 1.5 pixels.
static double q30_hero_newstep = 1.5, q30_hero_newstep_diag = 1.5;

// upstream's HeroClass::reset_step_statics: init_game, on a new game (not a continue)
void q30_reset_step_statics()
{
    q30_hero_newstep = q30_hero_newstep_diag = 1.5;
}

// ---- 2.55/3.0 sideview swimming (qr_SIDESWIM) ----------------------------------------
//
// In a sideview screen's water Link swims freely, with no gravity. Upstream gives that actions
// of its own; here Link keeps the 2.53 action and q30_ss says it is the sideview kind: swimming
// (upstream's sideswimming), swimhit (sideswimhit), attacking (sideswimattacking), waterhold1/2
// (sidewaterhold1/2), casting (sideswimcasting) and freeze (sideswimfreeze). Only q30_set_swim
// sets it, and only under the rule, so a 2.53 quest never has it.
static bool q30_ss = false;
static bool q30_ss_drown = false;       // the drowning under way is upstream's sidedrowning
static bool q30_ss_draw = false;        // LinkClass::draw: Link is drawn from the sideswim sets
static int q30_dead_fall = 0;           // gameover: the fall's clock when Link died falling into a pit (upstream's fallclk stays)
static int q30_ss_dir = right;          // upstream's sideswimdir
// The init data's steps (1/100 pixel a frame), jump out of the water and swim gravity (1/10000).
static long q30_ss_up = 150, q30_ss_side = 100, q30_ss_down = 75;
static long q30_ss_jump = 0, q30_ss_grav = 5;
// 2.55/3.0: Link is on a sideview ladder (upstream's on_sideview_ladder; only ever set where a
// sideview ladder flag is, so never in a 2.53 quest)
static bool q30_on_svladder = false;

// Game->Generic[] for a 2.55/3.0 script, the sideview swimming part (upstream's genWATER_GRAV,
// genSIDESWIM_UP/SIDE/DOWN, genSIDESWIM_JUMP at 17-21): the value in the init data's units.
long *q30_sideswim_generic(int index)
{
    switch(index)
    {
    case 17: return &q30_ss_grav;
    case 18: return &q30_ss_up;
    case 19: return &q30_ss_side;
    case 20: return &q30_ss_down;
    case 21: return &q30_ss_jump;
    default: return NULL;
    }
}

void q30_set_init_sideswim(int up_step, int side_step, int down_step, long jump, long gravity)
{
    q30_ss_up = up_step;
    q30_ss_side = side_step;
    q30_ss_down = down_step;
    q30_ss_jump = jump;
    q30_ss_grav = gravity;

    if(getenv("ZC_Q30_TRACE"))  // diagnostics: the values as read, and the quest's flippers
    {
        al_trace("q30 sideswim: steps up %d side %d down %d, jump %ld, gravity %ld; flippers:", up_step, side_step, down_step, jump, gravity);

        for(int i = 0; i < 256; ++i)
            if(itemsbuf[i].family == itype_flippers)
                al_trace(" %d (level %d)", i, itemsbuf[i].fam_type);

        al_trace("\n");
    }
}

// upstream's CanSideSwim
bool LinkClass::q30_can_side_swim()
{
    return isSideview() && q30_quest_rule(244);     // qr_SIDESWIM
}

// upstream's IsSideSwim
bool LinkClass::q30_is_side_swim()
{
    if(!q30_ss)
        return false;

    switch(action)
    {
    case swimming: case swimhit: case attacking: case waterhold1: case waterhold2: case casting: case freeze:
        return true;

    default:
        return false;
    }
}

// The casting sprite while Link swims in a sideview screen (upstream's ls_sideswimcast)
void LinkClass::q30_side_swim_cast_tile()
{
    const int *spr = q30_is_side_swim() ? q255_hero_sprite(Q255HS_SIDESWIMCAST, 0) : NULL;

    if(spr)
    {
        tile = spr[spr_tile];
        flip = spr[spr_flip];
        extend = spr[spr_extend];
    }
}

// upstream's SetSwim: Link swims, the sideview way where the screen and the rule say so
void LinkClass::q30_set_swim()
{
    q30_ss = q30_can_side_swim();

    if(!q30_ss)
    {
        action = swimming;
        return;
    }

    if(action != attacking)     // (an attack goes on, as upstream's sideswimattacking)
        action = swimming;

    if(q30_quest_rule(245) && spins <= 0 && dir != left && dir != right)   // qr_SIDESWIMDIR
        dir = q30_ss_dir;
}

// Which layer 1 and 2 combos this sword swing has already cut (qr_BUSHESONLAYERS1AND2).
static byte q30_layer_grid[2][22];

// 2.55+ slopes are ground in sideview. q30_slope_under is false at once on a screen with none.
// Water for a sideview swim: upstream's iswaterex (maps.cpp) as Link asks it at a point. Besides
// the screen's own combo it is water put on layers 1 and 2 (qr_WATER_ON_LAYER_1 and _2); a bridge
// combo over it, solid water under qr_NO_SOLID_SWIM, and solid water Link can't swim (not enough
// flippers, or lava without the flippers' flag 3) are not water. Returns the combo, 0 for none.
// shallow: shallow water counts too (upstream's ShallowCheck: the combo type, or water with its flag 4).
static bool q30_ignore_dive_under = false;  // (the water as it would be with Link at the surface)
static bool q30_water_nohero = false;       // (a sprite's water: upstream's iswaterex with hero false)
static bool q30_water_ffc = false;          // (without qr_SMARTER_WATER: FFCs count too, as in upstream's ripple checks: q30_ripple_water)

// 2.55/3.0: upstream's getFFCAt, the first FFC at x, y with a combo that is neither a changer
// nor ethereal (ffcIsAt); -1 for none
static int q30_ffc_index_at(int x, int y)
{
    for(int i = 0; i < tmpscr->ffc_count(); ++i)
    {
        if(tmpscr->ffdata[i] <= 0 || (tmpscr->ffflags[i] & (ffCHANGER | ffETHEREAL)))
            continue;

        const int fx = q30_ffc_px(tmpscr->ffx[i]), fy = q30_ffc_px(tmpscr->ffy[i]);

        if(x >= fx && x <= fx + (tmpscr->ffwidth[i] & 63) && y >= fy && y <= fy + (tmpscr->ffheight[i] & 63))
            return i;
    }

    return -1;
}

static int q30_ss_water_layer(int layer, int x, int y, bool shallow)   // layer -1: the screen; 0 and 1: layers 1 and 2
{
    const int b = ((x & 8) ? 2 : 0) + ((y & 8) ? 1 : 0);    // the quarter of the combo

    for(int m = layer; m <= 1; ++m)
    {
        const int cid = MAPCOMBO2(m, x, y);
        const Q30Combo *c = q30_combo(cid);
        const int walk = c ? c->walk : (combobuf[cid].walk | 0xF0);

        bool q30_hero_dives_under(int cid);     // (q30_triggers.cpp)

        if(!q30_ignore_dive_under && !q30_water_nohero && q30_hero_dives_under(cid))     // (upstream: Link diving under this layer's combo)
            continue;

        if(c && c->type == Q30C_BRIDGE && (q30_quest_rule(313) ? !(walk & (1 << b)) : (walk & (0x10 << b)) != 0))  // qr_OLD_BRIDGE_COMBOS
            return 0;

        // (solid water with its "shallow" flag 4 is shallow water)
        const bool shallow_here = shallow && c && iswater_type(combobuf[cid].type) && (walk & (1 << b)) && (c->usrflags & 0x8);

        if(q30_quest_rule(Q30_QR_NO_SOLID_SWIM) && (walk & (1 << b)) && !(shallow_here && (walk & (0x10 << b))))
            return 0;

        if(c && iswater_type(combobuf[cid].type) && (walk & (1 << b)) && !shallow_here)
        {
            const int flippers = current_item_id(itype_flippers);

            if((c->usrflags & 0xC) || (!q30_water_nohero && (current_item(itype_flippers) < c->attributes[8] / 10000
               || ((c->usrflags & 0x1) && !(flippers >= 0 && q30_item_flag(flippers, ITEM_FLAG3))))))
                return 0;
        }
    }

    // (upstream, 2.55's too: an FFC there that isn't water is land; the first water one is the water)
    {
        int water = -1;

        for(int i = 0; i < tmpscr->ffc_count(); ++i)
        {
            if(tmpscr->ffdata[i] <= 0 || (tmpscr->ffflags[i] & (ffCHANGER | ffETHEREAL)))
                continue;

            const int fx = q30_ffc_px(tmpscr->ffx[i]), fy = q30_ffc_px(tmpscr->ffy[i]);

            if(x < fx || x > fx + (tmpscr->ffwidth[i] & 63) || y < fy || y > fy + (tmpscr->ffheight[i] & 63))
                continue;

            const int t = combobuf[tmpscr->ffdata[i]].type;

            if(!combo_class_buf[t].water && !(shallow && t == cSHALLOWWATER))
                return 0;

            if(water < 0)
                water = i;
        }

        // (a 3.0 scrolling region: the FFCs of its other screens, too)
        const int other = q30_region_ffcombo_at(x, y);

        if(other > 0 && !combo_class_buf[combobuf[other].type].water && !(shallow && combobuf[other].type == cSHALLOWWATER))
            return 0;

        if(water >= 0)
            return tmpscr->ffdata[water];

        if(other > 0)
            return other;
    }

    const int cid = MAPCOMBO2(layer, x, y);
    const Q30Combo *c = q30_combo(cid);

    if(c && !(c->walk & (0x10 << b)))   // (the combo has no effect in this quarter)
        return 0;

    return (iswater_type(combobuf[cid].type) || (shallow && combobuf[cid].type == cSHALLOWWATER)) ? cid : 0;
}

// upstream's fullcheck: every quarter of the combo at x, y must be water, not only the one there
static bool q30_water_full = false;

static int q30_ss_water_quarters(int layer, int x, int y, bool shallow)
{
    for(int i = 3; q30_water_full && i > 0; --i)
        if(!q30_ss_water_layer(layer, x + ((i & 2) << 2), y + ((i & 1) << 3), shallow))
            return 0;

    return q30_ss_water_layer(layer, x, y, shallow);
}

static int q30_ss_water(int x, int y, bool shallow = false)
{
    int q30_r;  // (a 3.0 scrolling region: past the screen's edge, the region's screen there)

    if(q30_region_look(x, y, [](int px, int py, void *s) -> int { return q30_ss_water(px, py, s != NULL); }, shallow ? &q30_r : NULL, &q30_r))
        return q30_r;

    x = vbound(x, 0, 255);
    y = vbound(y, 0, 175);

    if(!q30_quest_rule(217))    // without qr_SMARTER_WATER: the screen's combo alone (an FFC's there, for q30_water_ffc: FFORCOMBO)
    {
        const int ffc = q30_water_ffc ? q30_ffc_index_at(x, y) : -1;
        const int cid = ffc >= 0 ? int(tmpscr->ffdata[ffc]) : MAPCOMBO(x, y), b = ((x & 8) ? 2 : 0) + ((y & 8) ? 1 : 0);
        const Q30Combo *c = q30_combo(cid);
        const int walk = c ? c->walk : (combobuf[cid].walk | 0xF0);

        if((q30_quest_rule(Q30_QR_NO_SOLID_SWIM) && (walk & (1 << b))) || !(walk & (0x10 << b)))
            return 0;

        return ((iswater_type(combobuf[cid].type) || (shallow && combobuf[cid].type == cSHALLOWWATER)) && !DRIEDLAKE) ? cid : 0;
    }

    if(DRIEDLAKE)
        return 0;

    const bool layer1 = q30_quest_rule(220), layer2 = q30_quest_rule(221);     // qr_WATER_ON_LAYER_1, _2

    if(!layer1 && !layer2)
        return q30_ss_water_quarters(-1, x, y, shallow);

    for(int m = -1; m <= 1; ++m)
        if(m < 0 || (m == 0 && layer1) || (m == 1 && layer2))
            if(const int cid = q30_ss_water_quarters(m, x, y, shallow))
                return cid;

    return 0;
}

// 2.55/3.0 weapons drowning (q30_weapon_fx.h): the water a sprite other than Link is over, 0 for none
int q30_water_at(int x, int y)
{
    q30_water_nohero = true;
    const int cid = q30_ss_water(x, y);
    q30_water_nohero = false;
    return cid;
}

// ... or shallow water (or deep; upstream's ShallowCheck)
int q30_shallow_water_at(int x, int y)
{
    q30_water_nohero = true;
    const int cid = q30_ss_water(x, y, true);
    q30_water_nohero = false;
    return cid;
}

// where a Zora of a 2.55/3.0 quest comes up (guys.cpp): the water of the whole square at x, y, as
// upstream's iswaterex_z3 with fullcheck, and FFCs under qr_SMARTER_WATER; 0 for none
int q30_zora_water(int x, int y, bool shallow)
{
    q30_water_full = true;
    q30_water_ffc = q30_quest_rule(217);
    const int cid = q30_ss_water(x, y, shallow);
    q30_water_full = q30_water_ffc = false;
    return cid;
}

// Upstream's ripple checks under qr_SHALLOW_SENSITIVE (hero.cpp, dRipples::animate): a corner of
// Link is in water as iswaterex_z3(FFORCOMBO(x, y), ..., ShallowCheck) finds it, with FFCs and
// hero false
static bool q30_ripple_corner(int x, int y)
{
    q30_water_ffc = q30_water_nohero = true;
    const int cid = q30_ss_water(x, y, true);
    q30_water_ffc = q30_water_nohero = false;
    return cid != 0;
}

// and the water the ripples come from (at x+7, y+12): only where the FFC or screen combo there
// is not combo 0 (upstream's layer-0 combined handle), then the water as Link asks it
static int q30_ripple_water(int x, int y)
{
    x = vbound(x, 0, 255);
    y = vbound(y, 0, 175);

    const int ffc = q30_ffc_index_at(x, y);

    if(!(ffc >= 0 ? int(tmpscr->ffdata[ffc]) : MAPCOMBO(x, y)))
        return 0;

    q30_water_ffc = true;
    const int cid = q30_ss_water(x, y, true);
    q30_water_ffc = false;
    return cid;
}

// 2.55/3.0 quests: upstream's handle_water_passive_damage. Liquid set to modify HP (its flag 2)
// hurts or heals Link standing (shallow) or swimming in it unless he has its item class
// (attribute 10) at attribute 11's level: attribute 1 the amount, 2 the sound, 9 the frames between.
// px, py: the point the water was found at (the FFC or combo position the hit events name).
// compat: upstream's 1 (the ripples' water), 2 (the older shallow water check) or 3 (swimming);
// qr_BROKEN_WATER_PASSIVE_DAMAGE (compat rule 101, so every 2.55 quest) keeps their differences.
static int q30_dot_clk = 0;             // upstream's damageovertimeclk
static bool q30_on_passive_dmg = false; // upstream's onpassivedmg

void LinkClass::q30_water_passive_damage(int waterid, int px, int py, int compat)
{
    if(waterid <= 0 || waterid >= MAXCOMBOS)
        return;

    const Q30Combo *c = q30_combo(waterid);
    extern dword q255_compat_rule_version;
    const bool broken = q30_quest_rule(568) || q255_compat_rule_version < 101;
    const int itype = c ? c->attributes[10] / 10000 : 0, req_lvl = c ? c->attributes[11] / 10000 : 0;
    const int ilvl = (c && (c->usrflags & 0x2)) ? current_item(itype) : 0;

    if(!c || !(c->usrflags & 0x2) || !(broken ? (ilvl <= 0 || ilvl < req_lvl) : (!itype || ilvl < req_lvl)))
    {
        q30_dot_clk = 0;
        return;
    }

    q30_on_passive_dmg = true;

    if(!q30_dot_clk)
    {
        const int curhp = game->get_life();
        int dmg = c->attributes[1] / 10000, hitsfx = c->attributes[2] / 10000;
        const bool hitstun = dmg < 0 && (c->usrflags & 0x40);

        if(!broken)
            compat = 0;

        if(compat == 1)
            hitsfx = 0;

        const bool do_event = compat < 2;
        px = vbound(px, 0, 255);
        py = vbound(py, 0, 175);
        const int ffc = q30_ffc_index_at(px, py);
        const bool is_ffc = ffc >= 0 && tmpscr->ffdata[ffc] == waterid;
        const long objid = is_ffc ? ffc : q30_region_rpos_of_pos((py & 0xF0) + (px >> 4));
        // damage, hit dir, nullify, (invincible), iframes, combodata, the combo, FFC / combo position, its id
        long ev[10] = { -dmg * 10000L, -10000L, 0, 0, 48 * 10000L, 4 * 10000L, waterid, (is_ffc ? 6 : 5) * 10000L, objid * 10000L, 0 };

        if(do_event)
            q30_throw_generic_event(Z30EV_HERO_HIT_1, ev, 10);

        if(c->usrflags & 0x10)
            ev[0] = ringpower(ev[0] / 10000) * 10000L;

        if(do_event)
            q30_throw_generic_event(Z30EV_HERO_HIT_2, ev, 10);

        dmg = -ev[0] / 10000;

        if(!ev[2])     // (not nullified)
        {
            game->set_life(vbound(game->get_life() + dmg, 0, game->get_maxlife()));

            if(game->get_life() == curhp && (c->usrflags & 0x20))
                hitsfx = 0;

            if(hitsfx > 0)
                sfx(hitsfx);

            if(hitstun)
            {
                hclk = ev[4] / 10000;
                hitdir = ev[1] / 10000;
                action = gothit;
                q30_lift_on_hit();
            }
        }
    }

    const int delay = c->attributes[9] / 10000;

    if(delay > 0)
    {
        if(!q30_dot_clk || q30_dot_clk > delay)
            q30_dot_clk = delay;
        else
            --q30_dot_clk;
    }
    else
        q30_dot_clk = 0;
}

// dRipples::animate under qr_SHALLOW_SENSITIVE (2.55/3.0): 1 when the ripples go, 0 while they
// stay, -1 for the 2.53 rule. They stay while Link stands in water and (as upstream) through a
// drowning in lava or in a sideview screen, but not through a plain one, nor a swim.
int q30_ripples_gone()
{
    if(!q30_quest_rule(Q30_QR_SHALLOW_SENSITIVE))
        return -1;

    const int act = Link.getAction();
    const int lx = int(Link.getX()), ly = int(Link.getY());

    if(Link.q30_hz() != 0 || act == swimming || act == isdiving || (q30_ss && (act == swimhit || act == attacking))
       || (act == drowning && !q30_ss_drown && !q30_lava_drowning()))
        return 1;

    return (q30_ripple_corner(lx+11,ly+15) && q30_ripple_corner(lx+4,ly+15) && q30_ripple_corner(lx+11,ly+9) && q30_ripple_corner(lx+4,ly+9)) ? 0 : 1;
}

// upstream's drown_check: in the water combo cid Link drowns without flippers, with flippers
// under the level the water asks (its attribute 8), or in lava without the flippers' flag 3.
static bool q30_ss_drowns(int cid)
{
    if(Link.q30_autowalking())      // (he swims, flippers or not)
        return false;

    const int flippers = current_item_id(itype_flippers);

    if(flippers < 0)
        return true;

    const Q30Combo *c = q30_combo(cid);

    return c && (itemsbuf[flippers].fam_type < c->attributes[8] / 10000 || ((c->usrflags & 0x1) && !q30_item_flag(flippers, ITEM_FLAG3)));
}

// In a 2.55/3.0 quest every iswater(MAPCOMBO(x, y)) of this file asks q30_ss_water(x, y), as all of
// upstream's ask iswaterex_z3 (qr_NO_SOLID_SWIM, the combo's effect squares, and qr_SMARTER_WATER's
// layers, bridges and FFCs): MAPCOMBO notes the point it looks up, and iswater takes it when handed
// that very combo. In a 2.53 quest, and for a combo that didn't just come from MAPCOMBO, it is
// maps.cpp's iswater as ever.
static int q30_mc_x = 0, q30_mc_y = 0, q30_mc_combo = -1;

static inline int q30_mapcombo(int x, int y)
{
    q30_mc_x = x;
    q30_mc_y = y;
    return q30_mc_combo = MAPCOMBO(x, y);
}

static inline bool q30_iswater(int combo)
{
    const bool noted = combo == q30_mc_combo;

    q30_mc_combo = -1;
    return noted && q30_active() ? q30_ss_water(q30_mc_x, q30_mc_y) != 0 : iswater(combo);
}

#define MAPCOMBO(x, y) q30_mapcombo((x), (y))
#define iswater(c) q30_iswater(c)

#undef ON_SIDEPLATFORM
#define ON_SIDEPLATFORM (_walkflag(x+4,y+16,0) || (y>=160 && currscr>=0x70 && !(tmpscr->flags2&wfDOWN)) || q30_slope_under(0, false))

// Link's slope state (upstream keeps these in the sprite): where his box was when this
// frame began, the gradient of the slope he stands on, and how long that holds.
static int q30_slope_ox = 0, q30_slope_oy = 0;
static int q30_slopeid = 0;
static int q30_onplatid = 0;
static bool q30_platformfell = false;
static FILE *q30_slope_trace = NULL;     // ZC_SLOPE_TRACE

static inline int q30_raw(fix v)
{
    return (int)floor(double(v) * 10000 + 0.5);
}

static inline int q30_sign(int v)
{
    return v < 0 ? -1 : 1;
}

int LinkClass::DrunkClock()
{
    return drunkclk;
}
void LinkClass::setDrunkClock(int newdrunkclk)
{
    drunkclk=newdrunkclk;
}

LinkClass::LinkClass() : sprite()
{
    init();
}

//void LinkClass::linkstep() { lstep = lstep<(BSZ?27:11) ? lstep+1 : 0; }
void LinkClass::linkstep()
{
    lstep = lstep<((zinit.linkanimationstyle==las_bszelda)?27:11) ? lstep+1 : 0;
}

bool is_moving()
{
    return DrunkUp()||DrunkDown()||DrunkLeft()||DrunkRight();
}

bool q30_shield_jinxed();            // q30_scripts_regs.h: a newer quest's script jinxed the shield
bool q30_item_jinx_immune(int item); // q30_scripts_data.h: false for every 2.53 quest's item

// Upstream's checkitem_jinx (2.55/3.0): an item immune to jinxes always works; one flagged "flip jinx"
// is held back by the other jinx (a sword by the item jinx, other items by the sword jinx).
// 2.53 quests: the sword by the sword jinx, the rest by the item jinx.
bool q30_item_jinx_ok(int item, bool sword)
{
    if(!q30_active())
        return sword ? LinkSwordClk() == 0 : LinkItemClk() == 0;

    if(q30_item_jinx_immune(item))
        return true;

    bool uses_sword = item >= 0 && itemsbuf[item & 0xFFF].family == itype_sword;

    if(item >= 0 && q30_item_flag(item, 1u << 29))     // item_flip_jinx
        uses_sword = !uses_sword;

    return uses_sword ? LinkSwordClk() == 0 : LinkItemClk() == 0;
}

// ---- 2.55/3.0 active shields (upstream usingActiveShield, getCurrentShield, refreshActiveShield,
// compareDir and compareShield). A shield with item flag 9 ("Active Use") is raised only while a
// button it is on, or one of its own buttons (misc 5), is held: then it blocks with the sides of
// flags 1-4 and gives its LTM, Link can't attack, flag 11 locks his direction and flag 10 changes
// his speed (misc 7 percent, misc 8 step bonus); lowered it blocks with flags 5-8 and gives its
// "inactive" tile modifier (misc 6). Raising it plays its second use sound. Passive shields block
// with flags 1-4. 2.53 quests: none of it (the 2.53 code below). Raising it starts its cooldown
// (below) and runs its item script.
static bool q30_shield_on = false;          // upstream shield_active
static int q30_shield_forcedir = -1;        // shield_forcedir
static int q30_shield_id = -1;              // active_shield_id
long q30_live_state(int what, bool write, long value);  // q30_triggers.cpp (12: Hero->LiftFlags)

// ---- 2.55/3.0 item cooldowns (upstream HeroClass::item_cooldown, on_cooldown, start_cooldown and
// calc_item_cooldown). Items start them where upstream's do: as they are used (startwpn), a sword,
// wand or hammer as it swings, the Cane of Byrna as its beams end, the lens as it goes off, an
// active shield when it is raised (it can't be raised again until the cooldown is over). An item
// on cooldown can't be used: its button does nothing (upstream's can_be_used).
// Scripts read and write them (Hero->ItemCooldown[]); a negative one stays until a script clears it.
// They count down once a frame and are cleared when Link is set up and on every screen change.

// item -> frames left (a map local to the function: LinkClass's constructor clears it as the
// program starts, maybe before this file's statics are set up)
static std::map<int, long> &q30_cooldown_map()
{
    static std::map<int, long> m;
    return m;
}

long q30_item_cooldown(int itm)
{
    const std::map<int, long> &cd = q30_cooldown_map();
    std::map<int, long>::const_iterator it = cd.find(itm);
    return it == cd.end() ? 0 : it->second;
}

void q30_set_item_cooldown(int itm, long v)
{
    if(itm >= 0 && itm < Q30_MAX_ITEMS)
        q30_cooldown_map()[itm] = v;
}

bool q30_on_cooldown(int itm)
{
    return q30_item_cooldown(itm) != 0;
}

// upstream dec_cooldowns, once a frame in HeroClass::animate
static void q30_cooldowns_tick()
{
    std::map<int, long> &cd = q30_cooldown_map();

    for(std::map<int, long>::iterator it = cd.begin(); it != cd.end();)
    {
        if(it->second > 1)
        {
            --it->second;
            ++it;
        }
        else if(it->second >= 0)
            cd.erase(it++);
        else
            ++it;
    }
}

// upstream calc_item_cooldown and apply_cooldown_ring: the item's cooldown, changed by the best
// cooldown ring Link has and can pay for: (cooldown + misc 1) * misc 2 / misc 3 (a 0 divides by 1),
// at least 0, + misc 4, rounded up. Flag 1 lets it change items without a cooldown, flag 2 only
// lets it shorten one and flag 3 only lengthen one. *ring: the ring that changed it, else -1.
static long q30_calc_cooldown(int itm, long *base, int *ring)
{
    const Q30ItemRec *r = q30_item_rec(itm);
    long mx = *base = r ? r->cooldown : 0;
    *ring = -1;
    const int cr = q30_current_item(283);      // itype_cooldown_ring

    if(cr < 0 || !checkmagiccost(cr))           // (bunny included)
        return mx;

    if(!mx && !q30_item_flag(cr, ITEM_FLAG1))
        return mx;

    // (upstream's zfix: 32 bits of 1/10000ths, wrapping as it does)
    const itemdata &d = itemsbuf[cr];
    int32_t v = (int32_t)((uint32_t)(int32_t)mx * 10000u);
    v = (int32_t)((uint32_t)v + (uint32_t)(int32_t)d.misc1 * 10000u);
    v = (int32_t)((uint32_t)v * (uint32_t)(int32_t)d.misc2);

    if(d.misc3)
        v /= (int32_t)d.misc3;

    if(v < 0)
        v = 0;

    v = (int32_t)((uint32_t)v + (uint32_t)(int32_t)d.misc4 * 10000u);

    if(v < 0)
        v = 0;

    const long cd = v / 10000 + (v % 10000 ? 1 : 0);

    if(cd == mx || (q30_item_flag(cr, ITEM_FLAG2) && cd >= mx) || (q30_item_flag(cr, ITEM_FLAG3) && cd <= mx))
        return mx;

    *ring = cr;
    return cd;
}

// upstream start_cooldown (2.53 quests: nothing)
void q30_start_cooldown(int itm)
{
    if(!q30_active() || itm < 0 || itm >= Q30_MAX_ITEMS || q30_item_cooldown(itm) < 0)
        return;

    long base = 0;
    int ring = -1;
    const long mx = q30_calc_cooldown(itm, &base, &ring);

    if(mx <= 0)
        return;

    if(mx > q30_item_cooldown(itm))
    {
        q30_cooldown_map()[itm] = mx;

        if(ring > -1)
            paymagiccost(ring);
    }
    else if(base > q30_item_cooldown(itm) && ring > -1)    // (the ring still did something)
        paymagiccost(ring);
}

// The item of a 2.55/3.0 item cooldown gauge or text (upstream's calc_item_from_class_id_button):
// its own item, else the item on its button (A, B, X, Y; item 0 past those), else the owned item
// of its class (bow and arrow: the arrow, with a bow; letter or potion: the potion, else the
// letter; item 0 without one of those). -1: none.
bool q30_cooldown_widget(int k, long *iclass, long *iid, int *btn);

static int q30_cooldown_class_item(long family)
{
    return family >= itype_max ? q30_current_item(family) : current_item_id((int)family, false);
}

static int q30_cooldown_widget_item(int k)
{
    long iclass = -1, iid = -1;
    int btn = -1;

    if(!q30_cooldown_widget(k, &iclass, &iid, &btn))
        return -1;

    if(iid > -1)
        return iid < Q30_MAX_ITEMS ? (int)iid : -1;

    if(btn > -1)
    {
        if(btn >= 4)
            return 0;

        const int wpn = btn == 0 ? Awpn : btn == 1 ? Bwpn : btn == 2 ? Xwpn : Ywpn;
        return (wpn || q30_btn_item0[btn]) ? (wpn & 0x0FFF) : -1;
    }

    long family = -1;

    switch(iclass)
    {
    case itype_bowandarrow:
    case itype_arrow:
        if(q30_cooldown_class_item(itype_bow) > -1 && q30_cooldown_class_item(itype_arrow) > -1)
            family = itype_arrow;
        break;

    case itype_letterpotion:
        if(q30_cooldown_class_item(itype_potion) > -1)
            family = itype_potion;
        else if(q30_cooldown_class_item(itype_letter) > -1)
            family = itype_letter;
        break;

    default:
        family = iclass;
        break;
    }

    return family < 0 ? 0 : q30_cooldown_class_item(family);
}

// SW_ItemCooldownGauge::get_ctr: the cooldown left over the item's cooldown (all of it while it
// lasts until reset, none for an item without one), times the gauge's points, rounded up.
int q30_cooldown_gauge_points(int k, int total)
{
    const int itm = q30_cooldown_widget_item(k);

    if(itm < 0 || itm >= Q30_MAX_ITEMS)
        return 0;

    long base = 0;
    int ring = -1;
    const long mx = q30_calc_cooldown(itm, &base, &ring);
    const long cd = q30_item_cooldown(itm);
    int64_t perc = cd < 0 ? 10000 : mx ? (int64_t)cd * 10000 / mx : 0;

    if(perc < 0)
        perc = 0;
    else if(perc > 10000)
        perc = 10000;

    const int64_t pts = perc * total;
    return (int)(pts / 10000 + (pts % 10000 > 0 ? 1 : 0));
}

// SW_ItemCooldownText::get_text: the cooldown left as "s.ff" or "m:ss.ff" (alternate style:
// "s.ffs" or "mmss.ffs"), ff the frames (0-59); "" without one. One that lasts until reset shows
// the item's cooldown (1 second for an item without one).
void q30_cooldown_text(int k, bool alt, char *buf, int size)
{
    buf[0] = 0;
    const int itm = q30_cooldown_widget_item(k);

    if(itm < 0 || itm >= Q30_MAX_ITEMS)
        return;

    long cd = q30_item_cooldown(itm);

    if(!cd)
        return;

    if(cd < 0)
    {
        long base = 0;
        int ring = -1;
        cd = q30_calc_cooldown(itm, &base, &ring);

        if(!cd)
            cd = 60;
    }

    const int frames = (int)(cd % 60), seconds = (int)((cd / 60) % 60), minutes = (int)((cd / 3600) % 60);

    if(minutes)
        snprintf(buf, size, alt ? "%dm%02d.%02ds" : "%d:%02d.%02d", minutes, seconds, frames);
    else
        snprintf(buf, size, alt ? "%d.%02ds" : "%d.%02d", seconds, frames);
}

// 2.55/3.0 (upstream's LF_PAID_SWORD_COST, LF_PAID_WAND_COST and LF_PAID_CBYRNA_COST): a sword or wand
// with flag 6 has been paid for as it was swung, so its beam or magic isn't paid for again. (The
// cane's is set by its first swing and nothing takes it back, so later swings are free there.)
enum { Q30_PAID_SWORD = 1, Q30_PAID_WAND = 2, Q30_PAID_BYRNA = 4 };
static int q30_paid_swing = 0;

// 2.55/3.0: the scroll the current spin attack or quake hammer was made with (upstream's
// currentscroll; -1 none): its power counts to the end, whatever Link can still pay for
static int q30_spin_scroll = -1;

static int q30_raft_clk = 0;            // upstream's raftclk: frames on the raft, for slow ones

// 2.55/3.0: the hit that q30_hit_events looked at last doesn't knock Link back (upstream's divprot_kb)
static bool q30_hit_nokb = false;
static bool q30_hit_safe = false;       // nor does it hurt him (upstream's divineprot)

// 2.55/3.0: whether Stomp Boots landing on the enemy weapon break it: their attribute 2 has the
// shields' bits, one for each kind of weapon (upstream's sh_check in EwpnHit)
static bool q30_stomp_breaks(long bits, const weapon *w)
{
    switch(w->id)
    {
    case ewRock: return (bits & shROCK) != 0;
    case ewArrow: return (bits & shARROW) != 0;
    case ewBrang: return (bits & shBRANG) != 0;
    case ewSword: return (bits & shSWORD) != 0;
    case ewMagic: return (bits & shMAGIC) != 0;
    case ewFlame: return (bits & shFLAME) != 0;
    case ewFlame2: return q30_version_rule(438) || (bits & 0x100000) != 0;     // qr_BROKEN_FLAME_ARROW_REFLECTING
    case ewFireball: case ewFireball2: return (bits & ((w->type & 1) ? shFIREBALL2 : shFIREBALL)) != 0;
    case ewWind: return (bits & 0x200000) != 0;
    case ewLitBomb: case ewLitSBomb: return true;
    }

    return w->id >= wScript1 && w->id <= wScript10 && (bits & (shSCRIPT | (0x400 << (w->id - wScript1)))) != 0;
}

// 2.55/3.0: whether the sword, wand or cane can't be swung (upstream's movehero): not by a bunny it
// isn't for, nor, with its flag 6 ("Magic Cost: Melee"), when Link can't pay for it; it sounds the
// error sound. Otherwise he pays for the swing here, if the flag asks for it.
static bool q30_swing_refused(int item, int paid)
{
    if(!q30_active())
        return false;

    const bool melee_cost = item >= 0 && (itemsbuf[item].flags & Q30_ITEM_FLAG6) != 0;

    if(item < 0 || !q30_bunny_allows(item) || (melee_cost && !checkmagiccost(item)))
    {
        if(item >= 0 || paid != Q30_PAID_SWORD)
            q30_item_error();

        return true;
    }

    if(melee_cost && !(q30_paid_swing & paid))
    {
        paymagiccost(item, true);
        q30_paid_swing |= paid;
    }

    return false;
}

// startwpn's default case (upstream's cases for these families): a passive shield starts its
// cooldown as it is used (an active one when raised), the lens none (it starts as the lens goes
// off), a scripted weapon item or ice rod only if Link can pay for it; a clock, Kill All Enemies,
// note or refill none (they start it as they do something). Any other item starts it.
static bool q30_used_cooldown(int itemid)
{
    const long fam = q30_item_family(itemid);

    switch(fam)
    {
    case itype_lens: case itype_clock: case itype_killem: case 277: case 278:  // (itype_note, itype_refill)
        return false;
    case itype_shield:
        return !q30_item_flag(itemid, Q30_ITEM_FLAG9);
    }

    return true;
}

bool q30_item_sets_step(int itemid);        // q30_scripts_data.h: its weapon data has a step of its own

// 2.55/3.0: a custom weapon item (upstream's itype_script1-10, classes 256-265) fires script weapon
// 1-10 and an ice rod (266) an ice weapon, one at a time, at attribute 1 / 100 pixels a frame.
static bool q30_fire_custom_weapon(int itemid, int wx, int wy, int wz)
{
    const long fam = q30_item_family(itemid);
    const int wtype = fam == 266 ? (int)Q30W_ICE : (int)(wScript1 + (fam - 256));

    if(Lwpns.idCount(wtype))
        return false;

    if(!checkmagiccost(itemid))     // (bunny included)
    {
        q30_item_error();
        return false;
    }

    if(!q30_version_rule(263))      // qr_CUSTOMWEAPON_IGNORE_COST
        paymagiccost(itemid);

    q30_start_cooldown(itemid);

    weapon *w = new weapon((fix)wx,(fix)wy,(fix)wz,wtype,itemsbuf[itemid].fam_type,zc_hero_dmgmult()*itemsbuf[itemid].power,Link.getDir(),itemid,Link.getUID());

    if(Lwpns.add(w) && !q30_item_sets_step(itemid))     // (add deletes what it has no room for)
        w->step = itemsbuf[itemid].misc1/100.0;

    sfx(itemsbuf[itemid].usesound,pan(wx));
    return true;
}

static int q30_btn_item_id(int wpn)
{
    return (wpn & 0xF000) == 0xF000 ? wpn - 0xF000 : (wpn & 0xFFF);
}

static bool q30_is_active_shield(int itm)
{
    return itm >= 0 && itm < MAXITEMS && itemsbuf[itm].family == itype_shield && q30_item_flag(itm, Q30_ITEM_FLAG9);
}

// upstream getIntBtnInput(btns, INPUT_DRUNK | INPUT_PEEK): one of these buttons (A 1, B 2, L 4,
// R 8, Ex1-4 16-128) held
static bool q30_int_btns_held(int intbtn)
{
    return ((intbtn & 1) && DrunkcAbtn()) || ((intbtn & 2) && DrunkcBbtn()) || ((intbtn & 4) && DrunkcLbtn())
        || ((intbtn & 8) && DrunkcRbtn()) || ((intbtn & 16) && cEx1btn()) || ((intbtn & 32) && cEx2btn())
        || ((intbtn & 64) && cEx3btn()) || ((intbtn & 128) && cEx4btn());
}

// upstream isItmPressed: the item is on a button that is held
static bool q30_item_btn_held(int itm)
{
    return (itm == q30_btn_item_id(Bwpn) && DrunkcBbtn()) || (itm == q30_btn_item_id(Awpn) && DrunkcAbtn())
        || (q30_use_x_button() && itm == q30_btn_item_id(Xwpn) && cEx1btn())
        || (q30_use_y_button() && itm == q30_btn_item_id(Ywpn) && cEx2btn());
}

// ---- 2.55/3.0: a Roc's Feather's extra jumps (attribute 1), coyote time (attribute 5), held gravity
// and terminal velocity (flags 2-5, attributes 3 and 4) and decay on release (flag 6, attribute 6),
// as upstream's HeroClass keeps them. None of it for 2.53 quests: the values below stay as they are.
static int q30_jump_count = 0;          // extra_jump_count: jumps made in the air since he last stood
static int q30_coyote = 0;              // coyotetime: frames since he last stood, 65535 once he jumps
static int q30_rocs_held = -1;          // last_rocs_id: the feather whose button is held this frame
static int q30_rocs_jumped = -1;        // current_rocs_jump_id: a flag 6 feather's jump, while he rises
static bool q30_rocs_released = false;  // released_jump_button
static int q30_hover_rest = 0;          // the hover time an air jump put off (upstream's negative hoverclk)
static bool q30_hover_out = false;      // HOV_OUT: flag 1 hover boots used up until he lands
static bool q30_pit_hover_out = false;  // HOV_PITFALL_OUT: used up over a pit, until he is off it

// a "Cutscene Effects" combo walks him to this place (region pixels, 1/10000: upstream's autowalk_dest_x / _y)
static bool q30_aw_on = false;
static int q30_aw_x = 0, q30_aw_y = 0;
bool q30_no_control = false;            // (q30_triggers.h)
static bool q30_in_animate = false;     // LinkClass::animate runs

static void q30_jump_state_clear()
{
    q30_jump_count = q30_coyote = q30_hover_rest = 0;
    q30_rocs_held = q30_rocs_jumped = -1;
    q30_rocs_released = q30_hover_out = q30_pit_hover_out = false;
}

// Hero->JumpCount (0) and Hero->CoyoteTime (1): q30_scripts_live.h
long q30_jump_state(int what, bool write, long value)
{
    int &v = what ? q30_coyote : q30_jump_count;

    if(write)
        v = (int)value;

    return v;
}

// upstream's getRocsPressed: the best feather if one of its own buttons is held, else one on a held button
static int q30_rocs_pressed()
{
    const int best = current_item_id(itype_rocs);

    if(best > -1 && q30_int_btns_held(itemsbuf[best].misc2 & 0xFF))
        return best;

    const int on[4] = { DrunkcBbtn() ? q30_btn_item_id(Bwpn) : -1, DrunkcAbtn() ? q30_btn_item_id(Awpn) : -1,
                        q30_use_x_button() && cEx1btn() ? q30_btn_item_id(Xwpn) : -1,
                        q30_use_y_button() && cEx2btn() ? q30_btn_item_id(Ywpn) : -1 };

    for(int i = 0; i < 4; ++i)
        if(on[i] >= 0 && on[i] < Q30_MAXITEMS && itemsbuf[on[i]].family == itype_rocs)
            return on[i];

    return -1;
}

// upstream's get_grav_boots_id: 3.0's Gravity Boots (280), in sideview the Up (281) or Down (282) ones
// while that direction is held. Those of a frame are kept until its fall is done (-1: look again).
static int q30_grav_boots_id = -1;

static int q30_grav_boots()
{
    if(!q30_active())
        return -1;

    if(q30_grav_boots_id > -1)
        return q30_grav_boots_id;

    int id = -1;

    if(isSideview())
    {
        if(DrunkDown())
            id = q30_current_item_paid(282);
        if(id < 0 && DrunkUp())
            id = q30_current_item_paid(281);
    }

    if(id < 0)
    {
        id = q30_current_item_paid(280);

        if(id > -1 && (itemsbuf[id].flags & ITEM_FLAG1) && !isSideview())     // "Sideview only"
            id = -1;
    }

    return q30_grav_boots_id = id;
}

// upstream's HeroClass::get_gravity and get_terminalv, in 1/100 px a frame: a held feather's own, else
// the Gravity Boots', else the screen's, the DMap's or the init data's
long q30_hero_moveflags();          // q30_scripts_regs.h: Hero->MoveFlags

static int q30_hero_gravity(double vfall)
{
    if(q30_rocs_held > -1)
    {
        const itemdata &itm = itemsbuf[q30_rocs_held];

        if((itm.flags & ITEM_FLAG2) && (!(itm.flags & ITEM_FLAG3) || vfall < 0) && (!(itm.flags & ITEM_FLAG4) || vfall > 0))
            return (int)itm.misc3;
    }

    const int boots = q30_grav_boots();

    if(boots > -1)
        return (int)(itemsbuf[boots].misc1 / 100);

    return q30_link_gravity();
}

static int q30_hero_terminalv()
{
    if(q30_rocs_held > -1 && (itemsbuf[q30_rocs_held].flags & ITEM_FLAG5))
        return (int)itemsbuf[q30_rocs_held].misc4;

    const int boots = q30_grav_boots();

    if(boots > -1)
        return (int)(itemsbuf[boots].misc2 / 100);

    return q30_link_terminalv();
}

// Hover boots with flag 1 ("Timer only resets on landing") go on with what was left of their time;
// others start afresh.
static bool q30_hover_land_only()
{
    const int id = q30_active() ? current_item_id(itype_hoverboots) : -1;
    return id > -1 && (itemsbuf[id].flags & ITEM_FLAG1) != 0;
}

// Over a pit seen from above, his hover boots start as they do in the air (upstream's try_hover); a
// "Cutscene Effects" combo's walk goes over it without boots. True: he hovers now.
bool LinkClass::q30_try_hover()
{
    if(hoverclk)
        return false;

    if(!(q30_aw_on && q30_pit_check_slide() != -1)
       && (!can_use_item(itype_hoverboots,i_hoverboots) || ladderx || laddery || q30_hover_out))
        return false;

    const int id = current_item_id(itype_hoverboots);
    const int rest = q30_hover_rest;
    q30_hover_rest = 0;

    if(rest)
        hoverclk = rest;
    else
    {
        fall = jumping = 0;
        fakefall = 0;
        hoverclk = id > -1 && itemsbuf[id].misc1 ? itemsbuf[id].misc1 : -1;

        if(id > -1)
            sfx(itemsbuf[id].usesound,pan(int(x)));
    }

    if(id > -1 && itemsbuf[id].wpn)
        decorations.add(new dHover(x, y, dHOVER, 0));

    return true;
}

bool LinkClass::q30_hover_over_pit()
{
    return !q30_pit_hover_out && q30_try_hover();
}

// each frame on the ground: over a pit the hover time runs down (upstream's tick_hover), and off it
// the boots are as new
void LinkClass::q30_tick_pit_hover()
{
    if(q30_pit_check_slide(true) == -1)
    {
        hoverclk = q30_hover_rest = 0;
        q30_hover_out = q30_pit_hover_out = false;
    }
    else if(hoverclk > 0 && !q30_aw_on && !--hoverclk)
        q30_hover_out = q30_pit_hover_out = true;
}

bool q30_using_active_shield(int itm)
{
    if(!q30_active() || q30_shield_jinxed())
        return false;

    switch(Link.getAction())
    {
    case none: case walking: case rafting: case gothit: case swimhit:
        break;

    default:
        return false;
    }

    if(q30_lifting() && (q30_live_state(12, false, 0) & 1))  // LIFTFL_DIS_SHIELD
        return false;

    if(itm < 0)
        itm = q30_shield_id < 0 ? current_item_id(itype_shield, true) : q30_shield_id;

    if(itm < 0 || itm >= MAXITEMS || (q30_shield_id != itm && q30_on_cooldown(itm))
       || item_disabled(itm) || !q30_item_jinx_ok(itm, false) || !q30_item_flag(itm, Q30_ITEM_FLAG9))
        return false;

    if(!q30_item_btn_held(itm) && (!itemsbuf[itm].misc5 || !q30_int_btns_held(itemsbuf[itm].misc5 & 0xFF)))
        return false;

    return checkmagiccost(itm);     // (bunny included)
}

// upstream getCurrentShield: the raised active shield, else (requireActive false) the best shield
int q30_current_shield(bool require_active)
{
    if(q30_shield_jinxed())
        return -1;

    if(q30_shield_id > -1 && q30_using_active_shield(q30_shield_id))
        return q30_shield_id;

    return require_active ? -1 : current_item_id(itype_shield, false);
}

static int q30_refresh_active_shield()
{
    int id = -1;

    if(DrunkcBbtn() && q30_is_active_shield(q30_btn_item_id(Bwpn)))
        id = q30_btn_item_id(Bwpn);

    if(id < 0 && DrunkcAbtn() && q30_is_active_shield(q30_btn_item_id(Awpn)))
        id = q30_btn_item_id(Awpn);

    if(id < 0 && q30_use_x_button() && cEx1btn() && q30_is_active_shield(q30_btn_item_id(Xwpn)))
        id = q30_btn_item_id(Xwpn);

    if(id < 0 && q30_use_y_button() && cEx2btn() && q30_is_active_shield(q30_btn_item_id(Ywpn)))
        id = q30_btn_item_id(Ywpn);

    if(id < 0)
    {
        const int s = current_item_id(itype_shield, false);

        if(q30_is_active_shield(s) && q30_int_btns_held(itemsbuf[s].misc5 & 0xFF))
            id = s;
    }

    return q30_using_active_shield(id) ? id : -1;
}

// qr_ACTIVE_SHIELD_PASSIVE_ROC_NO_SCRIPT, on for 3.0 quests before compat version 93 and 2.55
// quests before 2.55.12 (upstream's readrules)
static bool q30_shield_roc_no_script()
{
    extern dword q255_compat_rule_version;
    const int *v = q255_header_version;

    if(q30_quest_rule(473))
        return true;

    if(v[0] >= 3)
        return q255_compat_rule_version < 93;

    return v[0] < 2 || (v[0] == 2 && (v[1] < 55 || (v[1] == 55 && v[2] < 12)));
}

// upstream run_item_action_script: the item's script runs as when it is used from a button
// (paid_magic: its cost is paid already)
static bool q30_item_action_script(int itemid, bool paid_magic)
{
    if(itemid < 0 || itemid >= MAXITEMS || !itemsbuf[itemid].script || q30_item_script_busy(itemid))
        return false;

    if(!q30_item_jinx_ok(itemid, false) || !(paid_magic || checkmagiccost(itemid)) || !q30_bunny_allows(itemid))
        return false;

    if(!paid_magic)
        paymagiccost(itemid);

    q30_use_item_script(itemid);
    did_scriptb = true;
    return true;
}

// upstream HeroClass::animate's "active shield handling", each frame before the action
static void q30_active_shield_frame()
{
    if(!q30_active())
    {
        q30_shield_on = false;
        q30_shield_forcedir = -1;
        q30_shield_id = -1;
        return;
    }

    q30_shield_id = q30_refresh_active_shield();

    if(q30_shield_id > -1 && !q30_shield_on && q30_on_cooldown(q30_shield_id))
        q30_shield_id = -1;

    const bool sh = q30_shield_id > -1;
    q30_shield_forcedir = -1;

    if(sh && Link.getAction() != rafting && q30_item_flag(q30_shield_id, Q30_ITEM_FLAG11))     // Lock Direction
        q30_shield_forcedir = Link.getDir();

    if(sh != q30_shield_on)
    {
        q30_shield_on = sh;

        if(sh && q30_item_usesound2(q30_shield_id) > 0)    // 'Activate' sound
            sfx(q30_item_usesound2(q30_shield_id));

        if(sh)
            q30_start_cooldown(q30_shield_id);

        if(sh && !q30_shield_roc_no_script())       // its script runs as it is raised
            q30_item_action_script(q30_shield_id, true);
    }
}

// upstream compareDir + compareShield: whether the shield covers the side a weapon moving in
// wdir comes at (dirs past 7 never hit shields)
static bool q30_shield_covers(int wdir, int itm)
{
    enum { CMP_FRONT = 1, CMP_BACK = 2, CMP_LEFT = 4, CMP_RIGHT = 8 };

    if(wdir < 0 || wdir > 7 || itm < 0)
        return false;

    const int xd = (wdir == left || wdir == l_up || wdir == l_down) ? left : (wdir == right || wdir == r_up || wdir == r_down) ? right : -1;
    const int yd = (wdir == up || wdir == l_up || wdir == r_up) ? up : (wdir == down || wdir == l_down || wdir == r_down) ? down : -1;
    const int d = q30_shield_forcedir < 0 ? Link.getDir() : q30_shield_forcedir;
    int cmp = 0;

    switch(d)
    {
    case up:
        cmp |= (xd == left ? CMP_RIGHT : xd == right ? CMP_LEFT : 0) | (yd == up ? CMP_BACK : yd == down ? CMP_FRONT : 0);
        break;

    case down:
        cmp |= (xd == left ? CMP_LEFT : xd == right ? CMP_RIGHT : 0) | (yd == up ? CMP_FRONT : yd == down ? CMP_BACK : 0);
        break;

    case left:
        cmp |= (xd == left ? CMP_BACK : xd == right ? CMP_FRONT : 0) | (yd == up ? CMP_LEFT : yd == down ? CMP_RIGHT : 0);
        break;

    case right:
        cmp |= (xd == left ? CMP_FRONT : xd == right ? CMP_BACK : 0) | (yd == up ? CMP_RIGHT : yd == down ? CMP_LEFT : 0);
        break;
    }

    const dword f = q30_item_flags(itm);
    // a passive shield, or a raised active one, uses flags 1-4; a lowered active one flags 5-8
    const bool standard = !(f & Q30_ITEM_FLAG9) || q30_using_active_shield(-1);
    const dword fr = standard ? ITEM_FLAG1 : ITEM_FLAG5, bk = standard ? ITEM_FLAG2 : Q30_ITEM_FLAG6;
    const dword lf = standard ? ITEM_FLAG3 : Q30_ITEM_FLAG7, rt = standard ? ITEM_FLAG4 : Q30_ITEM_FLAG8;

    return ((cmp & CMP_FRONT) && (f & fr)) || ((cmp & CMP_BACK) && (f & bk)) || ((cmp & CMP_LEFT) && (f & lf))
        || ((cmp & CMP_RIGHT) && (f & rt));
}

// upstream mod_steps / moveOld2 (the new movement rules): a raised active shield with flag 10
// ("Change Speed") scales Link's step by misc 7 percent (negative: that much more) plus misc 8
// hundredths of a pixel
static double q30_shield_step(double step)
{
    const int s = q30_current_shield(true);

    if(s < 0 || !q30_item_flag(s, Q30_ITEM_FLAG10))
        return step;

    double perc = itemsbuf[s].misc7 / 100.0;

    if(perc < 0)
        perc = -perc + 1;

    return step * perc + itemsbuf[s].misc8 / 100.0;
}

static int q30_sprite_index(sprite_list &list, int index, long uid);    // below
void q30_shield_jinx_reset(bool all);
void q30_bubble_shield_jinx(int guy, int dm7, int divisor, bool ringflag1);   // (q30_scripts_regs.h)
void q30_shield_jinx_tick();

// 2.55/3.0 conveyors: upstream's newconveyorclk, is_conveyor_stunned and is_on_conveyor start over
// (HeroClass::init and resetflags); q30_check_conveyor counts them
static int q30_conv_on = 0;
// upstream's conv_forcedir (flag 3: the way Link faces while the conveyor has him, even walking)
// and convey_forcex / convey_forcey (flag 6 under qr_NEW_HERO_MOVEMENT2: the conveyor walks him)
static int q30_conv_forcedir = -1;
static double q30_convey_forcex = 0, q30_convey_forcey = 0;

static void q30_conveyor_reset()
{
    q30_newconveyorclk = 0;
    q30_conveyor_stun = 0;
    q30_conv_on = 0;
    q30_conv_forcedir = -1;
    q30_convey_forcex = q30_convey_forcey = 0;
}

// called by ALLOFF()
void LinkClass::resetflags(bool all)
{
    q30_conveyor_reset();
    q30_cooldown_map().clear();
    q30_dot_clk = 0;
    refilling=REFILL_NONE;
    inwallm=false;
    inlikelike=blowcnt=whirlwind=specialcave=hclk=fairyclk=refill_why=didstuff=0;
    
    if(swordclk>0 || all)
        swordclk=0;
        
    if(itemclk>0 || all)
        itemclk=0;
        
    q30_shield_jinx_reset(all);     // newer quests' shield jinx (q30_scripts_regs.h)
    
    if(all)
    {
        NayrusLoveShieldClk=0;
        
        if(nayruitem != -1)
        {
            stop_sfx(itemsbuf[nayruitem].usesound);
            stop_sfx(itemsbuf[nayruitem].usesound+1);
        }
        
        nayruitem = -1;
        hoverclk=jumping=0;
    }
    
    hopclk=0;
    hopdir=-1;
    attackclk=0;
    stomping=false;
    reset_swordcharge();
    diveclk=drownclk=0;
    q30_set_drown_combo(0);
    action=none;
    conveyor_flags=0;
    magiccastclk=0;
    magicitem=-1;
}

void LinkClass::Freeze()
{
    if (action != inwind)
    {
        // (2.55/3.0: a pit's fall goes on, as upstream's fallclk puts the falling action back)
        if(!q30_pit_falling())
        {
            q30_ss = q30_is_side_swim();    // (2.55/3.0: upstream's sideswimfreeze)
            action = freeze;
        }
        // also cancel Link's attack
        attackclk = 0;
    }
}
void LinkClass::unfreeze()
{
    if(action==freeze && fairyclk<1) action = q30_is_side_swim() ? swimming : none;
}

void LinkClass::Drown(int clk)
{
    // Link should never drown if the ladder is out
    if(ladderx+laddery)
        return;
        
    q30_ss_drown = q30_can_side_swim();    // (2.55/3.0: upstream's sidedrowning)

    if(q30_active())
        q30_set_drown_combo(q30_drown_water(true));

    q30_ss = false;
    action=drowning;
    attackclk=0;
    attack=wNone;
    attackid=-1;
    reset_swordcharge();
    drownclk=clk;
    z=fall=0;
    fakez=fakefall=0;
}

void LinkClass::finishedmsg()
{
    //these are to cancel out any keys that Link may
    //be pressing so he doesn't attack at the end of
    //a message if he was scrolling through it quickly.
    rAbtn();
    rBbtn();
    unfreeze();
    
    if(action == landhold1 ||
            action == landhold2 ||
            action == waterhold1 ||
            action == waterhold2)
    {
        holdclk = 1;
    }
}
void LinkClass::setEaten(int i)
{
    inlikelike=i;
}
int LinkClass::getEaten()
{
    return inlikelike;
}
fix  LinkClass::getX()
{
    return x;
}
fix  LinkClass::getY()
{
    return y;
}
fix  LinkClass::getZ()
{
    return z;
}
fix  LinkClass::getFall()
{
    return fall;
}
fix  LinkClass::getXOfs()
{
    return xofs;
}
fix  LinkClass::getYOfs()
{
    return yofs;
}
void LinkClass::setXOfs(int newxofs)
{
    xofs=newxofs;
}
void LinkClass::setYOfs(int newyofs)
{
    yofs=newyofs;
}
int  LinkClass::getHXOfs()
{
    return hxofs;
}
int  LinkClass::getHYOfs()
{
    return hyofs;
}
int  LinkClass::getHXSz()
{
    return hxsz;
}
int  LinkClass::getHYSz()
{
    return hysz;
}
fix  LinkClass::getClimbCoverX()
{
    return climb_cover_x;
}
fix  LinkClass::getClimbCoverY()
{
    return climb_cover_y;
}
int  LinkClass::getLadderX()
{
    return ladderx;
}
int  LinkClass::getLadderY()
{
    return laddery;
}

void LinkClass::setX(int new_x)
{
    fix dx=new_x-x;
    if(Lwpns.idFirst(wHookshot)>-1)
    {
        Lwpns.spr(Lwpns.idFirst(wHookshot))->x+=dx;
    }
    
    if(Lwpns.idFirst(wHSHandle)>-1)
    {
        Lwpns.spr(Lwpns.idFirst(wHSHandle))->x+=dx;
    }
	
	if(chainlinks.Count()>0)
	{
		for(int j=0; j<chainlinks.Count(); j++)
        {
            chainlinks.spr(j)->x+=dx;
        }
	}
    
    x=new_x;
    
    // A kludge
    if(!diagonalMovement && dir<=down)
        is_on_conveyor=true;
}

void LinkClass::setY(int new_y)
{
    fix dy=new_y-y;
    if(Lwpns.idFirst(wHookshot)>-1)
    {
        Lwpns.spr(Lwpns.idFirst(wHookshot))->y+=dy;
    }
    
    if(Lwpns.idFirst(wHSHandle)>-1)
    {
        Lwpns.spr(Lwpns.idFirst(wHSHandle))->y+=dy;
    }
	
	if(chainlinks.Count()>0)
	{
		for(int j=0; j<chainlinks.Count(); j++)
        {
            chainlinks.spr(j)->y+=dy;
        }
	}
    
    y=new_y;
    
    // A kludge
    if(!diagonalMovement && dir>=left)
        is_on_conveyor=true;
}

// 2.55/3.0 (upstream's setXfix/setYfix): setX and setY keeping the fraction, for a script's
// Link->X and Link->Y under qr_SPRITEXY_IS_FLOAT (Mystical Harps' floor spinner turns Link
// through a circle of such positions).
void LinkClass::setXfix(fix new_x)
{
    fix dx=new_x-x;
    if(Lwpns.idFirst(wHookshot)>-1)
    {
        Lwpns.spr(Lwpns.idFirst(wHookshot))->x+=dx;
    }

    if(Lwpns.idFirst(wHSHandle)>-1)
    {
        Lwpns.spr(Lwpns.idFirst(wHSHandle))->x+=dx;
    }

    for(int j=0; j<chainlinks.Count(); j++)
    {
        chainlinks.spr(j)->x+=dx;
    }

    x=new_x;

    // A kludge
    if(!diagonalMovement && dir<=down)
        is_on_conveyor=true;
}

void LinkClass::setYfix(fix new_y)
{
    fix dy=new_y-y;
    if(Lwpns.idFirst(wHookshot)>-1)
    {
        Lwpns.spr(Lwpns.idFirst(wHookshot))->y+=dy;
    }

    if(Lwpns.idFirst(wHSHandle)>-1)
    {
        Lwpns.spr(Lwpns.idFirst(wHSHandle))->y+=dy;
    }

    for(int j=0; j<chainlinks.Count(); j++)
    {
        chainlinks.spr(j)->y+=dy;
    }

    y=new_y;

    // A kludge
    if(!diagonalMovement && dir>=left)
        is_on_conveyor=true;
}

void LinkClass::setZ(int new_z)
{
    if(isSideview())
        return;
        
    if(z==0 && new_z > 0)
    {
        switch(action)
        {
        case swimming:
            diveclk=0;
            action=walking;
            break;
            
        case waterhold1:
            action=landhold1;
            break;
            
        case waterhold2:
            action=landhold2;
            break;
            
        default:
            if(charging)
            {
                reset_swordcharge();
                attackclk=0;
            }
            
            break;
        }
    }
    
    z=(new_z>0 ? new_z : 0);
}

// 2.55/3.0 (upstream's setZfix): setZ keeping the fraction, under qr_SPRITEXY_IS_FLOAT
void LinkClass::setZfix(fix new_z)
{
    if(isSideview())
        return;

    if(z==0 && new_z > 0)
        setZ(1);    // leaves the water or the charge as setZ does

    z=(new_z>0 ? new_z : fix(0));
}

// 2.55/3.0 (upstream's setFakeZ and setFakeFall)
void LinkClass::q30_set_fakez(long v)
{
    if(isSideview())
        return;

    if(!fakez && v > 0)     // leaves the water or the charge as setZ does
    {
        const fix oz = z;
        z = 0;
        setZ(1);
        z = oz;
    }

    fakez = v > 0 ? v : 0;
}

void LinkClass::q30_set_fakefall(long v)
{
    fakefall = v;

    if((!jumping && v) || !q30_quest_rule(464))
        jumping = -1;
}

// upstream's fall seen from above with a FakeZ, or with a move flag that stops one of the two heights:
// each falls at its own speed, and he has landed once neither holds him up. (Without both, animate()'s
// own fall comes to the same.)
bool LinkClass::q30_fakez_falls() const
{
    return q30_active() && (fakez || fakefall || (q30_hero_moveflags() & 0x300));
}

void LinkClass::q30_fakez_gravity(int grav, int termv)
{
    const bool no_fake = (q30_hero_moveflags() & 0x100) != 0, no_real = (q30_hero_moveflags() & 0x200) != 0;
    const long g = long(grav) * 10000, tv = long(termv) * 10000;
    const auto put_boots_on = [&]()     // over the top of the jump his hover boots hold him
    {
        return ((fall + grav > 0 && fall <= 0 && !no_real && z > 0) || (fakefall + g > 0 && fakefall <= 0 && !no_fake && fakez > 0))
               && q30_try_hover();
    };
    const auto step = [&]()
    {
        if(!no_real && z > 0 && fall <= termv)
            fall += grav;

        if(!no_fake && fakez > 0 && fakefall <= tv)
            fakefall += g;
    };

    if(!no_fake)
        fakez -= fakefall / (spins && fakefall > 0 ? 200 : 100);

    if(!no_real)
        z -= fall / (spins && fall > 0 ? 200 : 100);

    if(z > 0 || fakez > 0)
    {
        switch(action)
        {
        case swimming: diveclk = 0; action = walking; break;
        case waterhold1: action = landhold1; break;
        case waterhold2: action = landhold2; break;
        default: break;
        }
    }

    for(int j = 0; j < chainlinks.Count(); j++)
    {
        chainlinks.spr(j)->z = z;
        chainlinks.spr(j)->fakez = fakez;
    }

    static const int hooks[2] = { wHookshot, wHSHandle };

    for(int k = 0; k < 2; ++k)
        if(Lwpns.idFirst(hooks[k]) > -1)
        {
            Lwpns.spr(Lwpns.idFirst(hooks[k]))->z = z;
            Lwpns.spr(Lwpns.idFirst(hooks[k]))->fakez = fakez;
        }

    const bool real_down = z <= 0 && !no_real;

    if(real_down || (fakez <= 0 && !no_fake))
    {
        const bool fell = real_down ? fall > 0 : fakefall > 0;

        if(real_down)
            z = fall = 0;
        else
            fakez = fakefall = 0;

        if(real_down ? (fakez <= 0 || no_fake) : (z <= 0 || no_real))
        {
            if(fell)
            {
                if(q30_version_rule(444) && ((iswater(MAPCOMBO(x,y+8)) && ladderx<=0 && laddery<=0) || COMBOTYPE(x,y+8)==cSHALLOWWATER))
                    sfx(WAV_ZN1SPLASH,int(x));

                stomping = true;
                q30_trig_land();
            }

            jumping = 0;
            q30_tick_pit_hover();
        }
    }

    if((fall <= termv && !no_real && z > 0) || (fakefall <= tv && !no_fake && fakez > 0))
    {
        if(fall != 0 || fakefall || hoverclk > 0)
            jumping++;

        if(hoverclk)
        {
            if(hoverclk > 0 && !q30_aw_on && !--hoverclk)
            {
                q30_hover_out = q30_hover_land_only();
                q30_pit_hover_out = true;
                step();
            }
        }
        else if(!put_boots_on())
            step();
    }

    if(q30_quest_rule(464) && ((fall > termv && !no_real && z > 0) || (fakefall > tv && !no_fake && fakez > 0))
       && (fall != 0 || fakefall || hoverclk > 0))
        jumping++;

    if(fakez < 0)
        fakez = 0;

    if(z < 0)
        z = 0;
}

void LinkClass::setFall(fix new_fall)
{
    fall=new_fall;

    // 2.55/3.0 (upstream's setFall): under qr_BETTER_PLAYER_JUMP_ANIM (464) only a fall set from
    // rest starts a jump; a 0 written (Hero->Jump = 0) leaves him as he was, on a ladder too
    if(!q30_active() || (!jumping && new_fall != 0) || !q30_quest_rule(464))
        jumping=-1;
}
void LinkClass::setClimbCoverX(int new_x)
{
    climb_cover_x=new_x;
}
void LinkClass::setClimbCoverY(int new_y)
{
    climb_cover_y=new_y;
}
int  LinkClass::getLStep()
{
    return lstep;
}
int  LinkClass::getCharging()
{
    return charging;
}
bool LinkClass::isCharged()
{
    return spins>0;
}
int  LinkClass::getAttackClk()
{
    return attackclk;
}
void  LinkClass::setAttackClk(int new_clk)
{
    attackclk=new_clk;
}
void LinkClass::setCharging(int new_charging)
{
    charging=new_charging;
}
int  LinkClass::getSwordClk()
{
    return swordclk;
}
int  LinkClass::getItemClk()
{
    return itemclk;
}
void LinkClass::setSwordClk(int newclk)
{
    swordclk=newclk;
}
void LinkClass::setItemClk(int newclk)
{
    itemclk=newclk;
}
fix  LinkClass::getModifiedX()
{
    fix tempx=x;
    
    if(screenscrolling&&(dir==left)&&!q30_active())   // (2.55/3.0: upstream looks at Link's own x)
    {
        tempx=tempx+256;
    }
    
    return tempx;
}

fix  LinkClass::getModifiedY()
{
    fix tempy=y;
    
    if(screenscrolling&&(dir==up)&&!q30_active())     // (2.55/3.0: upstream looks at Link's own y)
    {
        tempy=tempy+176;
    }
    
    return tempy;
}

int  LinkClass::getDir()
{
    return dir;
}
void LinkClass::setDir(int newdir)
{
    dir=newdir;
    reset_hookshot();
}
int  LinkClass::getHitDir()
{
    return hitdir;
}
void LinkClass::setHitDir(int newdir)
{
    hitdir = newdir;
}
int  LinkClass::getClk()
{
    return clk;
}
int  LinkClass::getPushing()
{
    return pushing;
}
void LinkClass::Catch()
{
    if(!inwallm && (action==none || action==walking))
    {
        action=attacking;
        attackclk=0;
        attack=wCatching;
    }
}

bool LinkClass::getClock()
{
    return superman;
}
void LinkClass::setClock(bool state)
{
    superman=state;
}
int  LinkClass::getAction() // Used by ZScript
{
    if(spins > 0)
        return isspinning;
    else if(charging > 0)
        return ischarging;
    else if(diveclk > 0)
        return isdiving;
        
    return action;
}

bool isRaftFlag(int flag);

void LinkClass::setAction(actiontype new_action) // Used by ZScript
{
    if(new_action==dying || new_action==won || new_action==scrolling ||
       new_action==inwind || new_action==ischarging ||
       new_action==hopping)
        return; // Can't use these actions.

    // (2.55/3.0: rafting where there is a raft path ahead, unless qr_DISALLOW_SETTING_RAFTING)
    if(new_action==rafting && (q30_version_rule(663)
                               || !(isRaftFlag(nextflag(x+8,y+8,dir,false))||isRaftFlag(nextflag(x+8,y+8,dir,true)))))
        return;
    
    if(magicitem>-1 && itemsbuf[magicitem].family==itype_faroreswind)
    {
        // Using Farore's Wind
        if(magiccastclk<96)
        {
            // Not cast yet; cancel it
            magicitem=-1;
            magiccastclk=0;
        }
        else
            // Already activated; don't do anything
            return;
    }
    
    if(action==inwind) // Remove from whirlwind
    {
        xofs=0;
        whirlwind=0;
        lstep=0;
        dontdraw=false;
    }
    else if(action==freeze) // Might be in enemy wind
    {
        sprite* wind=0;
        bool foundWind=false;
        for(int i=0; i<Ewpns.Count(); i++)
        {
            wind=Ewpns.spr(i);
            if(wind->id==ewWind && wind->misc==999)
            {
                foundWind=true;
                break;
            }
        }
        
        if(foundWind)
        {
            xofs=0;
            dontdraw=false;
            wind->misc=-1;
            x=wind->x;
            y=wind->y;
        }
    }
    
    if(action==hopping && !q30_version_rule(203))   // (2.55/3.0, qr_NO_OVERWRITING_HOPPING off)
    {
        hopclk=0;
        hopdir=-1;
    }

    if(new_action != attacking)
    {
        attackclk=0;
        
        if(attack==wHookshot)
            reset_hookshot();
    }
    if(new_action != isspinning)
    {
        charging = 0;
        spins = 0;
    }
    
    switch(new_action)
    {
    case isspinning:
        if(attack==wSword)
        {
            attackclk = SWORDCHARGEFRAME+1;
            charging = 0;
            
            if(spins==0)
                spins = 5;
        }
        return;
        
    case isdiving:
        if(action==swimming && diveclk==0)
        {
            if(q30_active())        // 2.55/3.0: the flippers' dive length (50 without them)
            {
                const int fid = current_item_id(itype_flippers);
                q30_set_dive(fid >= 0 ? itemsbuf[fid].misc1 : 50);
            }
            else
                diveclk = 80; // Who cares about qr_NODIVING? It's the questmaker's business.
        }
        return;
        
    case drowning:
        if(!drownclk)
            Drown();
            
        break;
        
    case gothit:
    case swimhit:
        if(!hclk)
            hclk=48;
            
        break;
        
    case landhold1:
    case landhold2:
    case waterhold1:
    case waterhold2:
        if(!holdclk)
            holdclk=130;
            
        attack=none;
        break;
        
    case attacking:
        attack=none;
        break;
        
    default:
        break;
    }
    
    action=new_action;
}

// ---- Hero->Action for a 2.55/3.0 quest's scripts (upstream's numbering) ------------------
//
// Upstream has actions 2.53 lacks: falling 29, lavadrowning 30, the sideview swim set 31-40
// (sideswimming, sideswimhit, sideswimattacking, sidewaterhold1/2, sideswimcasting,
// sideswimfreeze, sidedrowning, sideswimisspinning, sideswimischarging) and lifting 41. Here those
// are the 2.53 actions with q30_ss / q30_ss_drown, a pit drowning, a lava drowning or a lift.
// hookshotout, stunned and ispushing (26-28) are numbers only scripts write (upstream's
// FF_hero_action): read back until the engine's action changes.
static int q30_action_note = -1, q30_action_note_of = 0;

int LinkClass::q30_script_action()
{
    const int a = getAction();      // spinning, charging, diving first, as upstream's getAction2

    if(a == isspinning || a == ischarging || a == isdiving)
        return a;

    if(q30_stunned_action())
        return 27;                  // stunned

    if(q30_action_note >= 0)
    {
        if(action == q30_action_note_of)
            return q30_action_note;

        q30_action_note = -1;
    }

    if(action == drowning)
    {
        if(q30_pit_falling())
            return 29;          // falling

        return q30_lava_drowning() ? 30 : q30_ss_drown ? 38 : (int)drowning;
    }

    if(q30_ss)
    {
        switch(action)
        {
        case swimming: return 31;
        case swimhit: return 32;
        case attacking: return 33;
        case waterhold1: return 34;
        case waterhold2: return 35;
        case casting: return 36;
        case freeze: return 37;
        default: break;
        }
    }

    if(q30_lift_busy() && q30_lifting() && (action == none || action == walking))
        return 41;              // lifting

    return action;
}

// upstream's setAction with its numbers; the sideview ones only in a sideview screen
void LinkClass::q30_set_script_action(int a)
{
    const bool side = a >= 31 && a <= 40;

    if(side && !isSideview())
        return;

    q30_action_note = -1;

    switch(a)
    {
    case 26: case 27: case 28:  // hookshotout, stunned, ispushing
        q30_action_note = a;
        q30_action_note_of = action;
        return;

    case 25: case 29: case 40: case 41:     // gameover, falling, sideswimischarging, lifting
        return;

    case 30: a = drowning; break;           // lavadrowning: the combo says which drowning it is
    case 31: a = swimming; break;
    case 32: a = swimhit; break;
    case 33: a = attacking; break;
    case 34: a = waterhold1; break;
    case 35: a = waterhold2; break;
    case 36: a = casting; break;
    case 37: a = freeze; break;
    case 38: a = drowning; break;
    case 39: a = isspinning; break;

    default:
        if(a < 0 || a > isdiving)
            return;

        break;
    }

    const bool sidedrown = (a == drowning && side);
    setAction((actiontype)a);

    if(action == a)
    {
        q30_ss = side;          // a plain action is upstream's plain one, even in sideview water

        if(a == drowning)
            q30_ss_drown = sidedrown;
    }
}

void LinkClass::setHeldItem(int newitem)
{
    holditem=newitem;
}
int LinkClass::getHeldItem()
{
    return holditem;
}
bool LinkClass::isDiving()
{
    return (diveclk>30);
}
bool LinkClass::isSwimming()
{
    return ((action==swimming)||(action==swimhit)||
            (action==waterhold1)||(action==waterhold2)||
            (hopclk==0xFF)||q30_is_side_swim());
}

void LinkClass::setDontDraw(bool new_dontdraw)
{
    dontdraw=new_dontdraw;
}

bool LinkClass::getDontDraw()
{
    return dontdraw;
}

void LinkClass::setHClk(int newhclk)
{
    hclk=newhclk;
}

int LinkClass::getHClk()
{
    return hclk;
}

int LinkClass::getSpecialCave()
{
    return specialcave;    // used only by maps.cpp
}

void LinkClass::init()
{
    q30_conveyor_reset();
    q30_cooldown_map().clear();
    q30_dot_clk = 0;
    q30_on_passive_dmg = false;
    // upstream's HeroClass::init: steprate = zinit.heroStep, tmp_step_boost = 0
    q30_steprate = q30_zinit_hero_step;
    q30_step_boost = 0;
    q30_standing_reset();
    q30_ss = q30_ss_drown = false;
    q30_ss_dir = right;
    q30_on_svladder = false;

    hookshot_used=false;
    hookshot_frozen=false;
    dir = up;
    shiftdir = -1;
    holddir = -1;
    landswim = 0;
    sdir = up;
    ilswim=true;
    walkable=false;
    
    if(get_bit(quest_rules,qr_NOARRIVALPOINT))
    {
        x=tmpscr->warpreturnx[0];
        y=tmpscr->warpreturny[0];
    }
    else
    {
        x=tmpscr->warparrivalx;
        y=tmpscr->warparrivaly;
    }
    
    z=fall=0;
    fakez=fakefall=0;
    hzsz = 12; // So that flying peahats can still hit him.
    
    if(x==0)   dir=right;
    
    if(x==240) dir=left;
    
    if(y==0)   dir=down;
    
    if(y==160) dir=up;
    
    lstep=0;
    skipstep=0;
    autostep=false;
    attackclk=holdclk=hoverclk=jumping=0;
    q30_jump_state_clear();
    q30_aw_on = false;
    attack=wNone;
    attackid=-1;
    action=none;
    xofs=0;
    yofs=playing_field_offset;
    cs=6;
    pushing=fairyclk=0;
    id=0;
    inlikelike=0;
    superman=inwallm=false;
    scriptcoldet=1;
    blowcnt=whirlwind=specialcave=0;
    hopclk=diveclk=0;
    q30_set_dive(0);
    hopdir=-1;
    conveyor_flags=0;
    drunkclk=0;
    q30_set_stun_clock(0);
    q30_hero_kill = 0;
    q30_hero_nostep = false;
    drawstyle=3;
    ffwarp = false;
    stepoutindex=stepoutwr=stepoutdmap=stepoutscr=0;
    stepnext=stepsecret=-1;
    ffpit = false;
    entry_x=x;
    entry_y=y;
    q30_respawn_here();
    falling_oldy = y;
    magiccastclk=0;
    q30_paid_swing = 0;
    q30_spin_scroll = -1;
    magicitem = nayruitem = -1;
	last_lens_id = 0; //should also init at -1, @Venrob. -Z
	last_cane_of_byrna_item_id = -1; 

    
    for(int i=0; i<16; i++) miscellaneous[i] = 0;
    
    bigHitbox=get_bit(quest_rules, qr_LTTPCOLLISION);
    diagonalMovement=get_bit(quest_rules,qr_LTTPWALK);
}

void LinkClass::draw_under(BITMAP* dest)
{
    int c_raft=current_item_id(itype_raft);
    int c_ladder=current_item_id(itype_ladder);
    // (a 3.0 scrolling region's camera moves them as it moves Link; both 0 otherwise)
    const int camx = q30_draw_cam_x, camy = q30_draw_cam_y;
    
    if(action==rafting && c_raft >-1)
    {
        if(((dir==left) || (dir==right)) && (get_bit(quest_rules,qr_RLFIX)))
        {
            overtile16(dest, itemsbuf[c_raft].tile, x-camx, y+playing_field_offset+4-camy,
                       itemsbuf[c_raft].csets&15, rotate_value((itemsbuf[c_raft].misc>>2)&3)^3);
        }
        else
        {
            overtile16(dest, itemsbuf[c_raft].tile, x-camx, y+playing_field_offset+4-camy,
                       itemsbuf[c_raft].csets&15, (itemsbuf[c_raft].misc>>2)&3);
        }
    }
    
    if(ladderx+laddery && c_ladder >-1)
    {
        if((ladderdir>=left) && (get_bit(quest_rules,qr_RLFIX)))
        {
            overtile16(dest, itemsbuf[c_ladder].tile, ladderx-camx, laddery+playing_field_offset-camy,
                       itemsbuf[c_ladder].csets&15, rotate_value((itemsbuf[iRaft].misc>>2)&3)^3);
        }
        else
        {
            overtile16(dest, itemsbuf[c_ladder].tile, ladderx-camx, laddery+playing_field_offset-camy,
                       itemsbuf[c_ladder].csets&15, (itemsbuf[c_ladder].misc>>2)&3);
        }
    }
}

void LinkClass::drawshadow(BITMAP* dest, bool translucent)
{
    int tempy=yofs;
    yofs+=8;
    shadowtile = wpnsbuf[iwShadow].tile;
    sprite::drawshadow(dest,translucent);
    yofs=tempy;
}

// The Stone of Agony reacts to these flags.
bool LinkClass::agonyflag(int flag)
{
    switch(flag)
    {
    case mfWHISTLE:
    case mfBCANDLE:
    case mfARROW:
    case mfBOMB:
    case mfSBOMB:
    case mfBRANG:
    case mfMBRANG:
    case mfFBRANG:
    case mfSARROW:
    case mfGARROW:
    case mfRCANDLE:
    case mfWANDFIRE:
    case mfDINSFIRE:
    case mfWANDMAGIC:
    case mfREFMAGIC:
    case mfREFFIREBALL:
    case mfSWORD:
    case mfWSWORD:
    case mfMSWORD:
    case mfXSWORD:
    case mfSWORDBEAM:
    case mfWSWORDBEAM:
    case mfMSWORDBEAM:
    case mfXSWORDBEAM:
    case mfHOOKSHOT:
    case mfWAND:
    case mfHAMMER:
    case mfSTRIKE:
        return true;
    }
    
    return false;
}


// Find the attack power of the current melee weapon.
// The Whimsical Ring is applied on a target-by-target basis.
int LinkClass::weaponattackpower()
{
    // 2.55/3.0 (upstream): a Cane of Byrna's stab has its attribute 4 as its power, and a spin attack
    // or quake hammer multiplies by the scroll it was made with
    if(q30_active())
    {
        const int type = attack==wCByrna ? itype_cbyrna : attack==wWand ? itype_wand : attack==wHammer ? itype_hammer : itype_sword;
        const int item = (directWpn>-1 && itemsbuf[directWpn].family==type) ? directWpn : current_item_id(type);

        if(item < 0)
            return 0;

        int p = attack==wCByrna ? (int)itemsbuf[item].misc4 : itemsbuf[item].power;

        if(spins > 0)
        {
            const int scroll = q30_spin_scroll > -1 ? q30_spin_scroll : current_item_id(attack==wHammer ? itype_quakescroll
                               : (spins>5 || current_item_id(itype_spinscroll) < 0) ? itype_spinscroll2 : itype_spinscroll);

            if(scroll > -1)
                p *= itemsbuf[scroll].power;
        }
        else
            q30_spin_scroll = -1;

        return p;
    }

    int power = directWpn>-1 ? itemsbuf[directWpn].power : (current_item_power(attack==wWand ? itype_wand : attack==wHammer ? itype_hammer : itype_sword));
    
    // Multiply it by the power of the spin attack/quake hammer, if applicable.
    power *= (spins>0 ? itemsbuf[current_item_id(attack==wHammer ? itype_quakescroll : (spins>5 || current_item_id(itype_spinscroll) < 0) ? itype_spinscroll2 : itype_spinscroll)].power : 1);
    return power;
}

// Must only be called once per frame!
void LinkClass::positionSword(weapon *w, int itemid)
{
    itemid=vbound(itemid, 0, q30_items_end()-1);
    // Place a sword weapon at the right spot.
    int wy=1;
    int wx=1;
    int f=0,t,cs2;
    
    t = w->o_tile;
    cs2 = w->o_cset;
    slashxofs=0;
    slashyofs=0;
    
    switch(dir)
    {
    case up:
        wx=-1;
        wy=-12;
        
        if(game->get_canslash() && w->id==wSword && itemsbuf[itemid].flags & ITEM_FLAG4 && charging==0)
        {
            if(attackclk>10) //extended stab
            {
                slashyofs-=3;
                wy-=2;
            }
            
            if(attackclk>=14) //retracting stab
            {
                slashyofs+=3;
                wy+=2;
            }
        }
        else
        {
            if(attackclk==SWORDCHARGEFRAME)
            {
                wy+=4;
            }
            else if(attackclk==13)
            {
                wy+=4;
            }
            else if(attackclk==14)
            {
                wy+=8;
            }
        }
        
        break;
        
    case down:
        f=get_bit(quest_rules,qr_SWORDWANDFLIPFIX)?3:2;
        wy=11;
        
        if(game->get_canslash() && w->id==wSword && itemsbuf[itemid].flags & ITEM_FLAG4 && charging==0)
        {
            if(attackclk>10) //extended stab
            {
                slashyofs+=3;
                wy+=2;
            }
            
            if(attackclk>=14) //retracting stab
            {
                slashyofs-=3;
                wy-=2;
            }
        }
        else
        {
            if(attackclk==SWORDCHARGEFRAME)
            {
                wy-=2;
            }
            else if(attackclk==13)
            {
                wy-=4;
            }
            else if(attackclk==14)
            {
                wy-=8;
            }
        }
        
        break;
        
    case left:
        f=1;
        wx=-11;
        ++t;
        
        if(game->get_canslash() && w->id==wSword && itemsbuf[itemid].flags & ITEM_FLAG4 && charging==0)
        {
            if(attackclk>10)  //extended stab
            {
                slashxofs-=4;
                wx-=7;
            }
            
            if(attackclk>=14) //retracting stab
            {
                slashxofs+=3;
                wx+=7;
            }
        }
        else
        {
            if(attackclk==SWORDCHARGEFRAME)
            {
                wx+=2;
            }
            else if(attackclk==13)
            {
                wx+=4;
            }
            else if(attackclk==14)
            {
                wx+=8;
            }
        }
        
        break;
        
    case right:
        wx=11;
        ++t;
        
        if(game->get_canslash() && w->id==wSword && itemsbuf[itemid].flags & ITEM_FLAG4 && charging==0)
        {
            if(attackclk>10) //extended stab
            {
                slashxofs+=4;
                wx+=7;
            }
            
            if(attackclk>=14) //retracting stab
            {
                slashxofs-=3;
                wx-=7;
            }
        }
        else
        {
            if(attackclk==SWORDCHARGEFRAME)
            {
                wx-=2;
            }
            else if(attackclk==13)
            {
                wx-=4;
            }
            else if(attackclk==14)
            {
                wx-=8;
            }
        }
        
        break;
    }
    
    if(game->get_canslash() && itemsbuf[itemid].flags & ITEM_FLAG4 && attackclk<11)
    {
        int wpn2=itemsbuf[itemid].wpn2;
        wpn2=vbound(wpn2, 0, MAXWPNS);
        
        //slashing tiles
        switch(dir)
        {
        case up:
            wx=15;
            wy=-3;
            ++t;
            f=0;                                     //starts pointing right
            
            if(attackclk>=7)
            {
                wy-=9;
                wx-=3;
                t = wpnsbuf[wpn2].tile;
                cs2 = wpnsbuf[wpn2].csets&15;
                f=0;
            }
            
            break;
            
        case down:
            wx=-13;
            wy=-1;
            ++t;
            f=1;                                     //starts pointing left
            
            if(attackclk>=7)
            {
                wy+=15;
                wx+=2;
                t = wpnsbuf[wpn2].tile;
                cs2 = wpnsbuf[wpn2].csets&15;
                ++t;
                f=0;
            }
            
            break;
            
        case left:
            wx=3;
            wy=-15;
            --t;
            f=0;                                     //starts pointing up
            
            if(attackclk>=7)
            {
                wx-=15;
                wy+=3;
                slashxofs-=1;
                t = wpnsbuf[wpn2].tile;
                cs2 = wpnsbuf[wpn2].csets&15;
                t+=2;
                f=0;
            }
            
            break;
            
        case right:
            --t;
            
            if(spins>0 || q30_slash_flip(itemid))     // (2.55/3.0: the item's flag 8)
            {
                wx=1;
                wy=13;
                f=2;
            }
            else
            {
                wx=3;
                wy=-15;
                f=0;
            }
            
            if(attackclk>=7)
            {
                wx+=15;
                slashxofs+=1;
                t = wpnsbuf[wpn2].tile;
                cs2 = wpnsbuf[wpn2].csets&15;
                
                if(spins>0 || q30_slash_flip(itemid))     // (2.55/3.0: the item's flag 8)
                {
                    wx-=1;
                    wy-=2;
                }
                else
                {
                    t+=3;
                    f=0;
                    wy+=3;
                }
            }
            
            break;
        }
    }
    
    int itemid2 = current_item_id(itype_chargering);
    
    if(charging>(itemid2>=0 ? itemsbuf[itemid2].misc1 : 64))
    {
        cs2=(BSZ ? (frame&3)+6 : ((frame>>2)&1)+7);
    }
    
    /*if(BSZ || ((isdungeon() && currscr<128) && !get_bit(quest_rules,qr_LINKDUNGEONPOSFIX)))
    {
      wy+=2;
    }*/
    w->x = x+wx;
    w->y = y+wy-(original_playing_field_offset-2-(yofs+slashyofs))-q30_fz();  // (54 but in a 2.55/3.0 extended height view, upstream)
    w->z = (z+zofs);
    w->tile = t;
    w->flip = f;
    w->power = weaponattackpower();
    w->dir = dir;
    q30_weapon_turn(w, true, false);
}

// 2.55/3.0 scripts' drawing just under Link and just over him (upstream SPLAYER_UNDER_PLAYER_DRAW
// and SPLAYER_PLAYER_DRAW, drawn however HeroClass::draw ends). Nothing for 2.53 quests.
struct Q30LinkDrawLayers
{
    BITMAP *dest;

    explicit Q30LinkDrawLayers(BITMAP *d) : dest(d) { q30_draw_script_layer(dest, Q30_SPLAYER_UNDER_PLAYER_DRAW); }
    ~Q30LinkDrawLayers() { q30_draw_script_layer(dest, Q30_SPLAYER_PLAYER_DRAW); }
};

// The tile of the state draw() last gave Link, before any animation frame (for q30_hero_script_look)
static int q30_state_tile = 0;

// 2.55/3.0 quests: upstream's newer hero sprite sets (herotile's ls_drown, ls_lavadrown,
// ls_falling, ls_lifting, ls_liftwalk and ls_revslash), as the quest's hero sprites hold them.
static void q255_herotile(int *tile, int *flip, int *extend, int set, int dir)
{
    const int *s = q255_hero_sprite(set, dir);

    if(s)
    {
        *tile = s[spr_tile];
        *flip = s[spr_flip];
        *extend = s[spr_extend];
    }

    q30_state_tile = *tile;
}

// Drowning: upstream draws the drowning sprites (or the lava ones) where 2.53 draws diving.
static void q255_drowntile(int *tile, int *flip, int *extend, int drownclk, int dir)
{
    if(q30_ss_drown && q30_active() && !q30_lava_drowning())    // upstream's sidedrowning
        q255_herotile(tile, flip, extend, Q255HS_SIDEDROWN, up);
    else if(drownclk > 60 || !q30_active())
        linktile(tile, flip, extend, (drownclk > 60) ? ls_float : ls_dive, dir, zinit.linkanimationstyle);
    else
        q255_herotile(tile, flip, extend, q30_lava_drowning() ? Q255HS_LAVADROWN : Q255HS_DROWN, dir);

    q30_state_tile = *tile;
}

// Walking: carrying a lifted object, upstream draws the lift-walk sprites (unless qr_NO_LIFT_SPRITE).
static void q255_walktile(int *tile, int *flip, int *extend, int dir)
{
    if(q30_ss_draw)     // sideview swimming (upstream's sideswimfreeze and the like)
        q255_herotile(tile, flip, extend, Q255HS_SIDESWIM, dir);
    else if(q30_lifting() && !q30_quest_rule(351))
        q255_herotile(tile, flip, extend, Q255HS_LIFTWALK, dir);
    else
        linktile(tile, flip, extend, ls_walk, dir, zinit.linkanimationstyle);

    q30_state_tile = *tile;
}

// 2.55/3.0 sideview swimming: while Link swims that way, draw() takes his stab, slash, pound,
// charge and item-hold sprites from the sideswim sets (upstream's ls_sideswimstab and the rest).
static void q30_ss_linktile(int *tile, int *flip, int *extend, int state, int dir, int style)
{
    int set = -1, d = dir;

    if(q30_ss_draw)
    {
        switch(state)
        {
        case ls_stab: set = Q255HS_SIDESWIMSTAB; break;
        case ls_slash: set = Q255HS_SIDESWIMSLASH; break;
        case ls_pound: set = Q255HS_SIDESWIMPOUND; break;
        case ls_charge: set = Q255HS_SIDESWIMCHARGE; break;
        case ls_waterhold1: set = Q255HS_SIDESWIMHOLD; d = 0; break;
        case ls_waterhold2: set = Q255HS_SIDESWIMHOLD; d = 1; break;
        default: break;
        }
    }

    if(set >= 0)
        q255_herotile(tile, flip, extend, set, d);
    else
        linktile(tile, flip, extend, state, dir, style);

    q30_state_tile = *tile;
}

// Hero->Kill(): 1 he dies, 2 past the bottles and the last frame (upstream's dying_flags); Hero->NoStepForward
int q30_hero_kill = 0;
bool q30_hero_nostep = false;

// ---- 2.55/3.0: the hit flicker (init data: speed, colour, transparency passes) -------------------
static int q30_flicker_speed = 1, q30_flicker_color = 0, q30_flicker_transp = 0;
static int q30_flicker_now = 0, q30_flicker_passes = 0;     // what q30_flicker_end uses
int q30_own_flicker(enemy *e, bool transp);                 // q30_scripts_live.h: a script's, for an enemy or Link (NULL); -1 none
static BITMAP *q30_flicker_bmp = NULL;

void q30_set_sprite_flicker(int speed, int color, int transp)
{
    q30_flicker_speed = speed;
    q30_flicker_color = color;
    q30_flicker_transp = transp;
}

// the part of the flicker's period a hurt Link (its second half) or enemy (its first) is hidden in
bool q30_flicker_phase(bool hero)
{
    const int fr = q30_flicker_speed;
    return !fr || (frame % (fr * 2) >= fr) == hero;
}

// How a hurt (or invincible) Link or enemy is drawn this frame under qr_HEROFLICKER /
// qr_ENEMIESFLICKER: 0 as ever, 1 not at all, 2 in the flicker colour. 2.53 hides every other
// frame; a newer quest flickers at its flicker speed (upstream's is_hitflickerframe: Link on the
// second half of each period, enemies on the first), to its flicker colour if it has one.
int q30_hit_flicker(bool hero, bool alive, enemy *e)
{
    if(!q30_active())
        return (frame & 1) == (hero ? 1 : 0) ? 1 : 0;

    if(!q30_flicker_phase(hero) || (hero && !q30_hero_can_flicker()))      // (Hero->CanFlicker off: drawn as ever)
        return 0;

    // (its own colour and passes, where a script set them; colour 0 once the sprite is dead: drawn as ever)
    const int own = q30_own_flicker(e, false), passes = q30_own_flicker(e, true);
    q30_flicker_now = !alive ? 0 : own < 0 ? q30_flicker_color : own;
    q30_flicker_passes = passes < 0 ? q30_flicker_transp : passes;

    if(q30_flicker_now)
        return 2;

    return q30_flicker_color ? 0 : 1;
}

// The flicker colour's drawing: the sprite goes onto a cleared bitmap the size of dest, then every
// pixel it covers becomes the colour (or the colour blended into it, transparency passes times
// through trans_table2: upstream's monocolor) on dest.
BITMAP *q30_flicker_begin(BITMAP *dest)
{
    if(!q30_flicker_bmp || q30_flicker_bmp->w != dest->w || q30_flicker_bmp->h != dest->h)
    {
        if(q30_flicker_bmp)
            destroy_bitmap(q30_flicker_bmp);

        q30_flicker_bmp = create_bitmap_ex(8, dest->w, dest->h);
    }

    if(q30_flicker_bmp)
        clear_bitmap(q30_flicker_bmp);

    return q30_flicker_bmp ? q30_flicker_bmp : dest;
}

void q30_flicker_end(BITMAP *dest)
{
    if(!q30_flicker_bmp || q30_flicker_bmp->w != dest->w || q30_flicker_bmp->h != dest->h)
        return;

    const int x0 = dest->clip ? dest->cl : 0, x1 = dest->clip ? dest->cr : dest->w;
    const int y0 = dest->clip ? dest->ct : 0, y1 = dest->clip ? dest->cb : dest->h;

    for(int y = y0; y < y1; ++y)
    {
        const byte *src = (const byte *)q30_flicker_bmp->line[y];
        byte *dst = (byte *)dest->line[y];

        for(int x = x0; x < x1; ++x)
        {
            byte c = src[x];

            if(!c)
                continue;

            if(q30_flicker_passes)
                for(int q = 0; q < q30_flicker_passes; ++q)
                    c = trans_table2.data[c][q30_flicker_now];
            else
                c = (byte)q30_flicker_now;

            dst[x] = c;
        }
    }
}

#define linktile q30_ss_linktile    // (LinkClass::draw only; undone after it)

void LinkClass::draw(BITMAP* dest)
{
    Q30LinkDrawLayers q30_layers(dest);

    q30_ss_draw = q30_is_side_swim();

    const int q30_start[3] = { tile, flip, extend };    // (for q30_hero_script_look)
    q30_state_tile = tile;
/*{
    	char buf[36];
    	//sprintf(buf,"%d %d %d %d %d %d %d",dir, action, attack, attackclk, charging, spins, tapping);
    	textout_shadowed_ex(framebuf,font, buf, 2,72,WHITE,BLACK,-1);
    }*/
    int oxofs, oyofs;
    bool shieldModify = false;
    
    bool invisible=dontdraw || (tmpscr->flags3&fINVISLINK) || q30_switchhook_hide_link();

    if(action==dying)
    {
        if(!invisible)
        {
            cs = q30_hero_cset_base(cs);
            sprite::draw(dest);
        }

        return;
    }

    bool useltm=(get_bit(quest_rules,qr_EXPANDEDLTM) != 0);
    
    oxofs=xofs;
    oyofs=yofs;

    if(!invisible)
        yofs = oyofs-((!BSZ && isdungeon() && currscr<128 && !get_bit(quest_rules,qr_LINKDUNGEONPOSFIX)) ? 2 : 0)-q30_switchhook_rise();

    // Stone of Agony
    bool agony=false;
    int agonyid = current_item_id(itype_agony);
    
    if(invisible)
        goto attack;
        
    if(agonyid>-1)
    {
        int power=itemsbuf[agonyid].power;
        int left=static_cast<int>(x+8-power)&0xF0; // Check top-left pixel of each tile
        int right=(static_cast<int>(x+8+power)&0xF0)+16;
        int top=static_cast<int>(y+(bigHitbox ? 8 : 12)-power)&0xF0;
        int bottom=(static_cast<int>(y+(bigHitbox ? 8 : 12)+power)&0xF0)+16;
        
        for(int x=left; x<right; x+=16)
        {
            for(int y=top; y<bottom; y+=16)
            {
                if(agonyflag(MAPFLAG(x, y)) || agonyflag(MAPCOMBOFLAG(x, y)))
                {
                    agony=true;
                    x=right; // Break out of outer loop
                    break;
                }
            }
        }
    }
    
    cs = q30_hero_cset_base(6);

    if(!get_bit(quest_rules,qr_LINKFLICKER) && (!q30_active() || q30_hero_can_flicker()))
    {
        if(superman)
        {
            cs += (((~frame)>>1)&3);
        }
        else if(hclk&&!q30_invincible(false))
        {
            cs += ((hclk>>1)&3);
        }
    }
    
attack:

    if(attackclk || action==attacking)
    {
        /* Spaghetti code constants!
        * - Link.attack contains a weapon type...
        * - which must be converted to an itype...
        * - which must be converted to an item ID...
        * - which is used to acquire a wpn ID! Aack!
        */
        int itype = (attack==wFire ? itype_candle : attack==wCByrna ? itype_cbyrna : attack==wWand ? itype_wand : attack==wHammer ? itype_hammer : itype_sword);
        int itemid = (directWpn>-1 && itemsbuf[directWpn].family==itype) ? directWpn : current_item_id(itype);
        itemid=vbound(itemid, 0, q30_items_end()-1);
        
        if(attackclk>4||(attack==wSword&&game->get_canslash()))
        {
            if((attack==wSword || attack==wWand || ((attack==wFire || attack==wCByrna) && itemsbuf[itemid].wpn)) && wpnsbuf[itemsbuf[itemid].wpn].tile)
            {
                // Create a sword weapon at the right spot.
                weapon *w=NULL;
                bool found = false;
                
                // Look for pre-existing sword
                for(int i=0; i<Lwpns.Count(); i++)
                {
                    w = (weapon*)Lwpns.spr(i);
                    
                    if(w->id == (attack==wSword ? wSword : wWand))
                    {
                        found = true;
                        break;
                    }
                }
                
                if(!found)  // Create one if sword nonexistant
                {
                    Lwpns.add(new weapon((fix)0,(fix)0,(fix)0,(attack==wSword ? wSword : wWand),0,0,dir,itemid,getUID()));
                    w = (weapon*)Lwpns.spr(Lwpns.Count()-1);
                    
                    positionSword(w,itemid);
                    
                    // Stone of Agony
                    if(agony)
                    {
                        w->y-=!(frame%zc_max(60-itemsbuf[agonyid].misc1,2));
                    }
                }
                
                // These are set by positionSword(), above or in checkstab()
                yofs += slashyofs;
                xofs += slashxofs;
                slashyofs = slashxofs = 0;
            }
        }
        
        // 2.55/3.0 (upstream's FIXED_Z3_ANIMATION): with a Zelda 3 animation style the stab and slash
        // tiles step through their frames with the attack clock, unless qr_BROKEN_Z3_ANIMATION (314,
        // which upstream sets for quests from before compat rule version 15)
        extern dword q255_compat_rule_version;
        const bool fixed_z3 = q30_active() && (zinit.linkanimationstyle==las_zelda3 || zinit.linkanimationstyle==las_zelda3slow)
                              && !q30_quest_rule(314) && q255_compat_rule_version >= 15;

        if(attackclk<7
                || (attack==wSword &&
                    (attackclk<(game->get_canslash()?15:13) || (fixed_z3 && attackclk<(game->get_canslash()?16:12))
                     || (charging>0 && attackclk!=SWORDCHARGEFRAME)))
                || ((attack==wWand || attack==wFire || attack==wCByrna) && attackclk<13)
                || (attack==wHammer && attackclk<=30)
                || (attack==Q30W_BUGNET && attackclk<24))
        {
            if(!invisible)
            {
                linktile(&tile, &flip, &extend, ls_stab, dir, zinit.linkanimationstyle);

                if(fixed_z3)
                {
                    if(attackclk >= 2) tile += (extend==2?2:1);
                    if(attackclk >= 13) tile += (extend==2?2:1);
                }

                // 2.55/3.0 bug net (without qr_OLD_BUG_NET): a slash at one end of the swing and
                // a reverse slash at the other, the way round its flag 2 and the direction say
                if(attack==Q30W_BUGNET && !q30_quest_rule(327) && (attackclk<9 || attackclk>15))
                {
                    const bool rev_first = (dir==right) == ((itemsbuf[itemid].flags & ITEM_FLAG2) != 0);

                    if((attackclk<9) == rev_first)
                        q255_herotile(&tile, &flip, &extend, Q255HS_REVSLASH, dir);
                    else
                        linktile(&tile, &flip, &extend, ls_slash, dir, zinit.linkanimationstyle);
                }
                
                if((game->get_canslash() && (attack==wSword || attack==wWand || attack==wFire || attack==wCByrna)) && itemsbuf[itemid].flags&ITEM_FLAG4 && (attackclk<7 || (fixed_z3 && attackclk<16)))
                {
                    linktile(&tile, &flip, &extend, ls_slash, dir, zinit.linkanimationstyle);

                    if(fixed_z3)
                    {
                        if(attackclk >= 7) tile += (extend==2?2:1);
                        if(attackclk >= 11) tile += (extend==2?2:1);
                        if(attackclk >= 14) tile += (extend==2?2:1);
                    }
                }
                
                if((attack==wHammer) && (attackclk<13))
                {
                    linktile(&tile, &flip, &extend, ls_pound, dir, zinit.linkanimationstyle);
                }
                
                const int q30_step = tile - q30_state_tile;     // (the fixed Z3 swing's frame)
                if(useltm)
                {
                    tile+=item_tile_mod(shieldModify);
                }

                tile+=dmap_tile_mod();
                tile+=q30_bunny_tile_mod();   // 2.55/3.0: Link as a bunny
                q30_hero_script_look(&tile, &flip, &extend, q30_start, q30_state_tile, q30_step);  // 2.55/3.0: Hero->ScriptTile, Animation
                
                // Stone of Agony
                if(agony)
                {
                    yofs-=!(frame%zc_max(60-itemsbuf[agonyid].misc1,3));
                }
                
                const int q30_fl = (get_bit(quest_rules,qr_LINKFLICKER)&&(superman||hclk)) ? q30_hit_flicker(true, game->get_life() > 0) : 0;
                if(q30_fl == 0)
                    masked_draw(dest);
                else if(q30_fl == 2 && !superman)   // (2.55/3.0: the flicker colour)
                {
                    masked_draw(q30_flicker_begin(dest));
                    q30_flicker_end(dest);
                    q30_draw_prompt(dest, int(x+xofs), int(y+yofs)-int(z+zofs));
                }
            }
            
            if(attack!=wHammer)
            {
                xofs=oxofs;
                yofs=oyofs;
                return;
            }
        }
        
        if(attack==wHammer) // To do: possibly abstract this out to a positionHammer routine?
        {
            int wy=1;
            int wx=1;
            int f=0,t,cs2;
            weapon *w=NULL;
            bool found = false;
            
            for(int i=0; i<Lwpns.Count(); i++)
            {
                w = (weapon*)Lwpns.spr(i);
                
                if(w->id == wHammer)
                {
                    found = true;
                    break;
                }
            }
            
            if(!found)
            {
                Lwpns.add(new weapon((fix)0,(fix)0,(fix)0,wHammer,0,0,dir,itemid,getUID()));
                w = (weapon*)Lwpns.spr(Lwpns.Count()-1);
                found = true;
            }
            
            t = w->o_tile;
            cs2 = w->o_cset;
            
            switch(dir)
            {
            case up:
                wx=-1;
                wy=-15;
                
                if(attackclk>=13)
                {
                    wx-=1;
                    wy+=1;
                    ++t;
                }
                
                if(attackclk>=15)
                {
                    ++t;
                }
                
                break;
                
            case down:
                wx=3;
                wy=-14;
                t+=3;
                
                if(attackclk>=13)
                {
                    wy+=16;
                    ++t;
                }
                
                if(attackclk>=15)
                {
                    wx-=1;
                    wy+=12;
                    ++t;
                }
                
                break;
                
            case left:
                wx=0;
                wy=-14;
                t+=6;
                f=1;
                
                if(attackclk>=13)
                {
                    wx-=7;
                    wy+=8;
                    ++t;
                }
                
                if(attackclk>=15)
                {
                    wx-=8;
                    wy+=8;
                    ++t;
                }
                
                break;
                
            case right:
                wx=0;
                wy=-14;
                t+=6;
                
                if(attackclk>=13)
                {
                    wx+=7;
                    wy+=8;
                    ++t;
                }
                
                if(attackclk>=15)
                {
                    wx+=8;
                    wy+=8;
                    ++t;
                }
                
                break;
            }

            if(q30_ss_draw && attackclk<15)     // sideview swimming: upstream's hammeroffsets
                wy += (int)q255_hero_hammer_swim_offset(dir);
            
            if(BSZ || ((isdungeon() && currscr<128) && !get_bit(quest_rules,qr_LINKDUNGEONPOSFIX)))
            {
                wy+=2;
            }
            
            // Stone of Agony
            if(agony)
            {
                wy-=!(frame%zc_max(60-itemsbuf[agonyid].misc1,3));
            }
            
            w->x = x+wx;
            w->y = y+wy-(original_playing_field_offset-2-yofs)-q30_fz();   // (54 but in an extended height view)
            w->z = (z+zofs);
            w->tile = t;
            w->flip = f;
            w->hxsz=20;
            w->hysz=20;
            
            if(dir>down)
            {
                w->hysz-=6;
            }
            else
            {
                w->hxsz-=6;
                w->hyofs=4;
            }
            
            w->power = weaponattackpower();
            
            if(attackclk==15 && q30_hz()==0 && (sideviewhammerpound() || !isSideview()))
            {
                sfx(((iswater(MAPCOMBO(x+wx+8,y+wy)) || COMBOTYPE(x+wx+8,y+wy)==cSHALLOWWATER) && get_bit(quest_rules,qr_MORESOUNDS)) ? WAV_ZN1SPLASH : itemsbuf[itemid].usesound,pan(int(x)));
            }
            
            xofs=oxofs;
            yofs=oyofs;
            return;
        }
    }
    else if(!charging && !spins)  // remove the sword
    {
        for(int i=0; i<Lwpns.Count(); i++)
        {
            weapon *w = (weapon*)Lwpns.spr(i);
            
            if(w->id == wSword || w->id == wHammer || w->id==wWand)
                w->dead=1;
        }
    }
    
    if(invisible)
    {
        xofs=oxofs;
        yofs=oyofs;
        return;
    }
    
    if(action != casting)
    {
        // Keep this consistent with checkspecial2, line 7800-ish...
        bool inwater = iswater(MAPCOMBO(x+4,y+9))  && iswater(MAPCOMBO(x+4,y+15)) &&  iswater(MAPCOMBO(x+11,y+9)) && iswater(MAPCOMBO(x+11,y+15));
        
        if(q30_active())    // 2.55/3.0: upstream's iswaterex_z3 at y+9 and y+14 (water on layers 1 and 2, bridges, ...)
        {
            const int wx = int(x), wy = int(y);
            q30_water_nohero = true;
            inwater = q30_ss_water(wx+4,wy+9) && q30_ss_water(wx+4,wy+14) && q30_ss_water(wx+11,wy+9) && q30_ss_water(wx+11,wy+14);
            q30_water_nohero = false;
        }

        int jumping2 = int(jumping*(q30_hero_gravity(double(fall))/16.0));

        // 2.55/3.0, qr_BETTER_PLAYER_JUMP_ANIM: the jump's three frames go round for as long as
        // he is in the air, six ticks each
        if(q30_active() && q30_quest_rule(464))
            jumping2 = jumping ? ((jumping/6)%3)*8+1 : 0;
        
        //if (jumping!=0) al_trace("%d %d %f %d\n",jumping,q30_link_gravity(),q30_link_gravity()/16.0,jumping2);
        int q30_liftclk = 0, q30_tliftclk = 0;

        // 2.55/3.0: a pit's fall (played here as a drowning, 70 frames as upstream's) and the
        // lift animation, as every style of upstream's hero drawing has them
        if(q30_ss_draw && (action==swimming || action==swimhit))
        {
            // sideview swimming (upstream's sideswimming and sideswimhit), each style's own steps
            q255_herotile(&tile, &flip, &extend, Q255HS_SIDESWIM, dir);

            if(zinit.linkanimationstyle != las_original)
                tile += anim_3_4(lstep,7)*(extend==2?2:1);
            else if(lstep>=6)
            {
                if(dir==up)
                    ++flip;
                else
                    extend==2?tile+=2:++tile;
            }
        }
        else if(q30_pit_falling() || q30_dead_fall)
        {
            // (upstream draws the falling sprite while its fallclk runs, whatever the action)
            const int fclk = q30_pit_falling() ? (int)drownclk : q30_dead_fall;
            q255_herotile(&tile, &flip, &extend, Q255HS_FALLING, dir);
            tile += (zc_max(0, 70 - fclk) / 10) * (extend == 2 ? 2 : 1);
        }
        else if(!q30_quest_rule(351) && q30_lift_anim(&q30_liftclk, &q30_tliftclk)
                && !((q30_hz() > 0 || isSideview()) && jumping2 > 0 && jumping2 < 24 && game->get_life() > 0))
        {
            q255_herotile(&tile, &flip, &extend, Q255HS_LIFTING, dir);
            const int frames = q255_hero_lift_frames(dir);
            const int speed = zc_max(1, q30_tliftclk / frames);
            const int curframe = q30_tliftclk ? (q30_tliftclk - q30_liftclk) / speed : frames - 1;

            if(curframe >= 0 && curframe < frames)
                tile += curframe * (extend == 2 ? 2 : 1);
        }
        else switch(zinit.linkanimationstyle)
        {
        case las_original:                                               //normal
            if(action==drowning)
            {
                if(inwater || q30_lava_drowning() || q30_ss_drown)
                {
                    q255_drowntile(&tile, &flip, &extend, drownclk, dir);
                    tile+=((frame>>3) & 1)*(extend==2?2:1);
                }
                else
                {
                    xofs=oxofs;
                    yofs=oyofs;
                    return;
                }
            }
            else if(action==swimming || action==swimhit || hopclk==0xFF)
            {
		    if ( (emulation_patches[emuCOPYSWIMSPRITES] || q30_quest_rule(278)) ) 
		    {
			linktile(&tile, &flip, &extend, ls_walk, dir, zinit.linkanimationstyle);
		    }
		    else
			linktile(&tile, &flip, &extend, is_moving()?ls_swim:ls_float, dir, zinit.linkanimationstyle);
                
                if(lstep>=6)
                {
                    if(dir==up)
                    {
                        ++flip;
                    }
                    else
                    {
                        extend==2?tile+=2:++tile;
                    }
                }
                
                if(diveclk>30)
                {
		    if ( (emulation_patches[emuCOPYSWIMSPRITES] || q30_quest_rule(278)) ) 
		    {
			linktile(&tile, &flip, &extend, ls_walk, dir, zinit.linkanimationstyle);
		    }
		    else
		    {
			linktile(&tile, &flip, &extend, ls_dive, dir, zinit.linkanimationstyle);
		    }
                    tile+=((frame>>3) & 1)*(extend==2?2:1);
                }
            }
            else if(charging > 0 && attack != wHammer)
            {
                linktile(&tile, &flip, &extend, ls_charge, dir, zinit.linkanimationstyle);
                
                if(lstep>=6)
                {
                    if(dir==up)
                    {
                        ++flip;
                    }
                    else
                    {
                        extend==2?tile+=2:++tile;
                    }
                }
            }
            else if((q30_hz()>0 || isSideview()) && jumping2>0 && jumping2<24 && game->get_life()>0 && action!=rafting)
            {
                linktile(&tile, &flip, &extend, ls_jump, dir, zinit.linkanimationstyle);
                tile+=((int)jumping2/8)*(extend==2?2:1);
            }
            else
            {
                q255_walktile(&tile, &flip, &extend, dir);
                
                if(dir>up)
                {
                    useltm=true;
                    shieldModify=true;
                }
                
                if(lstep>=6)
                {
                    if(dir==up)
                    {
                        ++flip;
                    }
                    else
                    {
                        extend==2?tile+=2:++tile;
                    }
                }
            }
            
            break;
            
        case las_bszelda:                                               //BS
            if(action==drowning)
            {
                if(inwater || q30_lava_drowning() || q30_ss_drown)
                { //Not sure if drowning should use the walking sprites in 1.90, BS ANim, too. -Z (22-Jan-2019)
		    //if ( emulation_patches[emuCOPYSWIMSPRITES] ) 
		    //{
		//	linktile(&tile, &flip, &extend, ls_walk, dir, zinit.linkanimationstyle);
		  //  }
		    //else
		    //{
			q255_drowntile(&tile, &flip, &extend, drownclk, dir);
                    //}
		    tile += anim_3_4(lstep,7)*(extend==2?2:1);
                }
                else
                {
                    xofs=oxofs;
                    yofs=oyofs;
                    return;
                }
            }
            else if(action==swimming || action==swimhit || hopclk==0xFF)
            {
		    if ( (emulation_patches[emuCOPYSWIMSPRITES] || q30_quest_rule(278)) ) 
		    {
			linktile(&tile, &flip, &extend, ls_walk, dir, zinit.linkanimationstyle);
		    }
		    else
		    {
			linktile(&tile, &flip, &extend, is_moving()?ls_swim:ls_float, dir, zinit.linkanimationstyle);
		    }
		    tile += anim_3_4(lstep,7)*(extend==2?2:1);
                
                if(diveclk>30)
                {
		    if ( (emulation_patches[emuCOPYSWIMSPRITES] || q30_quest_rule(278)) ) 
		    {
			linktile(&tile, &flip, &extend, ls_walk, dir, zinit.linkanimationstyle);
		    }
		    else
		    {
			linktile(&tile, &flip, &extend, ls_dive, dir, zinit.linkanimationstyle);
		    }
                    tile += anim_3_4(lstep,7)*(extend==2?2:1);
                }
            }
            else if(charging > 0 && attack != wHammer)
            {
                linktile(&tile, &flip, &extend, ls_charge, dir, zinit.linkanimationstyle);
                tile += anim_3_4(lstep,7)*(extend==2?2:1);
            }
            else if((q30_hz()>0 || isSideview()) && jumping2>0 && jumping2<24 && game->get_life()>0)
            {
                linktile(&tile, &flip, &extend, ls_jump, dir, zinit.linkanimationstyle);
                tile+=((int)jumping2/8)*(extend==2?2:1);
            }
            else
            {
                q255_walktile(&tile, &flip, &extend, dir);
                
                if(dir>up)
                {
                    useltm=true;
                    shieldModify=true;
                }
                
                /*
                else if (dir==up)
                {
                useltm=true;
                }
                */
                tile += anim_3_4(lstep,7)*(extend==2?2:1);
            }
            
            break;
            
        case las_zelda3slow:                                           //8-frame Zelda 3 (slow)
        case las_zelda3:                                               //8-frame Zelda 3
            if(action == drowning)
            {
                if(inwater || q30_lava_drowning() || q30_ss_drown)
                {
                    q255_drowntile(&tile, &flip, &extend, drownclk, dir);
                    tile += anim_3_4(lstep,7)*(extend==2?2:1);
                }
                else
                {
                    xofs=oxofs;
                    yofs=oyofs;
                    return;
                }
            }
            else if(action == swimming || action==swimhit || hopclk==0xFF)
            {
		    if ( (emulation_patches[emuCOPYSWIMSPRITES] || q30_quest_rule(278)) ) 
		    {
			linktile(&tile, &flip, &extend, ls_walk, dir, zinit.linkanimationstyle);
		    }
		    else
		    {
			linktile(&tile, &flip, &extend, is_moving()?ls_swim:ls_float, dir, zinit.linkanimationstyle);
		    }
		    tile += anim_3_4(lstep,7)*(extend==2?2:1);
                
                if(diveclk>30)
                {
		    if ( (emulation_patches[emuCOPYSWIMSPRITES] || q30_quest_rule(278)) ) 
		    {
			linktile(&tile, &flip, &extend, ls_walk, dir, zinit.linkanimationstyle);
		    }
		    else
		    {
			linktile(&tile, &flip, &extend, ls_dive, dir, zinit.linkanimationstyle);
		    }
                    tile += anim_3_4(lstep,7)*(extend==2?2:1);
                }
            }
            else if(charging > 0 && attack != wHammer)
            {
                linktile(&tile, &flip, &extend, ls_charge, dir, zinit.linkanimationstyle);
                tile+=(extend==2?2:1);
//          int l=link_count/link_animation_speed;
                int l=(link_count/link_animation_speed)&15;
                //int l=((p[lt_clock]/link_animation_speed)&15);
                l-=((l>3)?1:0)+((l>12)?1:0);
                tile+=(l/2)*(extend==2?2:1);
            }
            else if((q30_hz()>0 || isSideview()) && jumping2>0 && jumping2<24 && game->get_life()>0)
            {
                linktile(&tile, &flip, &extend, ls_jump, dir, zinit.linkanimationstyle);
                tile+=((int)jumping2/8)*(extend==2?2:1);
            }
            else
            {
                q255_walktile(&tile, &flip, &extend, dir);
                
                if(action == walking || action == climbcoverbottom || action == climbcovertop)
                {
                    tile += (extend == 2 ? 2 : 1);
                }
                
                if(dir>up)
                {
                    useltm=true;
                    shieldModify=true;
                }
                
                if(action == walking || action == hopping || action == climbcoverbottom || action == climbcovertop)
                {
                    //tile+=(extend==2?2:1);
                    //tile+=(((active_count>>2)%8)*(extend==2?2:1));
                    int l = link_count / link_animation_speed;
                    l -= ((l > 3) ? 1 : 0) + ((l > 12) ? 1 : 0);
                    tile += (l / 2) * (extend == 2 ? 2 : 1);
                }
            }
            
            break;
            
        default:
            break;
        }
    }
    
    yofs = oyofs-((!BSZ && isdungeon() && currscr<128 && !get_bit(quest_rules,qr_LINKDUNGEONPOSFIX)) ? 2 : 0);
    
    if(action==won)
    {
        yofs=playing_field_offset - 2;
    }
    
    if(action==landhold1 || action==landhold2)
    {
        useltm=(get_bit(quest_rules,qr_EXPANDEDLTM) != 0);
        yofs = oyofs-((!BSZ && isdungeon() && currscr<128 && !get_bit(quest_rules,qr_LINKDUNGEONPOSFIX)) ? 2 : 0);
        linktile(&tile, &flip, &extend, (action==landhold1)?ls_landhold1:ls_landhold2, dir, zinit.linkanimationstyle);
    }
    else if(action==waterhold1 || action==waterhold2)
    {
        useltm=(get_bit(quest_rules,qr_EXPANDEDLTM) != 0);
        linktile(&tile, &flip, &extend, (action==waterhold1)?ls_waterhold1:ls_waterhold2, dir, zinit.linkanimationstyle);
    }
    
    if(action!=casting)
    {
        if(useltm)
        {
            tile+=item_tile_mod(shieldModify);
        }
    }

    tile+=dmap_tile_mod();
    tile+=q30_bunny_tile_mod();   // 2.55/3.0: Link as a bunny
    q30_hero_script_look(&tile, &flip, &extend, q30_start, q30_state_tile, 0);  // 2.55/3.0: Hero->ScriptTile, Animation

    // Stone of Agony
    if(agony)
    {
        yofs-=!(frame%zc_max(60-itemsbuf[agonyid].misc1,3));
    }
    
    const int q30_fl = (get_bit(quest_rules,qr_LINKFLICKER)&&(superman||hclk)) ? q30_hit_flicker(true, game->get_life() > 0) : 0;
    if(q30_fl == 0)
        masked_draw(dest);
    else if(q30_fl == 2 && !superman)   // (2.55/3.0: the flicker colour)
    {
        masked_draw(q30_flicker_begin(dest));
        q30_flicker_end(dest);
        q30_draw_prompt(dest, int(x+xofs), int(y+yofs)-int(z+zofs));
    }
    
    //draw held items after Link so they don't go behind his head
    if(action==landhold1 || action==landhold2)
    {
        if(holditem > -1)
        {
            if(get_bit(quest_rules,qr_HOLDITEMANIMATION))
            {
                putitem2(dest,x-((action==landhold1)?4:0),y+yofs-16-(get_bit(quest_rules, qr_NOITEMOFFSET))-q30_fz_px(),holditem,lens_hint_item[holditem][0], lens_hint_item[holditem][1], 0);
            }
            else
            {
                putitem(dest,x-((action==landhold1)?4:0),y+yofs-16-(get_bit(quest_rules, qr_NOITEMOFFSET))-q30_fz_px(),holditem);
            }
        }
    }
    else if(action==waterhold1 || action==waterhold2)
    {
        if(holditem > -1)
        {
            if(get_bit(quest_rules,qr_HOLDITEMANIMATION))
            {
                putitem2(dest,x-((action==waterhold1)?4:0),y+yofs-(q30_ss_draw?16:12)-(get_bit(quest_rules, qr_NOITEMOFFSET)),holditem,lens_hint_item[holditem][0], lens_hint_item[holditem][1], 0);
            }
            else
            {
                putitem(dest,x-((action==waterhold1)?4:0),y+yofs-(q30_ss_draw?16:12)-(get_bit(quest_rules, qr_NOITEMOFFSET)),holditem);
            }
        }
    }
    
    if(fairyclk==0||(get_bit(quest_rules,qr_NOHEARTRING)))
    {
        xofs=oxofs;
        yofs=oyofs;
        return;
    }
    
    double a2 = fairyclk*2*PI/80 + (PI/2);
    double a2d = fairyclk*4.5 + 90;     // 2.55/3.0: upstream's angle, in degrees
    int hearts=0;
    //  int htile = QHeader.dat_flags[ZQ_TILES] ? 2 : 0;
    int htile = 2;
    
    do
    {
        int nx=125;
        
        if(get_bit(quest_rules,qr_HEARTRINGFIX))
        {
            nx=x;
        }
        
        int ny=88;
        
        if(get_bit(quest_rules,qr_HEARTRINGFIX))
        {
            ny=y;
        }
        
        double tx, ty;

        if(zc_rng_upstream)
        {
            // 2.55/3.0: upstream's CosD/SinD take whole degrees (an int16) through its deterministic trig
            tx = int(zc_cos(int16_t(a2d)*PI/180)*53 + nx);
            ty = int(-zc_sin(int16_t(a2d)*PI/180)*53 + ny+playing_field_offset);
        }
        else
        {
            tx = cos(a2)*53  +nx;
            ty = -sin(a2)*53 +ny+playing_field_offset;
        }

        overtile8(dest,htile,int(tx),int(ty),1,0);
        a2-=PI/4;
        a2d-=45;
        ++hearts;
    }
    while((zc_rng_upstream ? a2d>90 : a2>PI/2) && hearts<8);
    
    xofs=oxofs;
    yofs=oyofs;
}

#undef linktile

void LinkClass::masked_draw(BITMAP* dest)
{
    if(isdungeon() && currscr<128 && (x<16 || x>224 || y<18 || y>146) && !get_bit(quest_rules,qr_FREEFORM))
    {
        // clip under doorways
        BITMAP *sub=create_sub_bitmap(dest,16,playing_field_offset+16,224,144);
        
        if(sub!=NULL)
        {
            yofs -= (playing_field_offset+16);
            xofs -= 16;
            sprite::draw(sub);

            if(dest != q30_flicker_bmp)     // (2.55/3.0: the button prompt over Link, as upstream)
                q30_draw_prompt(sub, int(x+xofs), int(y+yofs)-int(z+zofs));

            xofs=0;
            yofs += (playing_field_offset+16);
            destroy_bitmap(sub);
        }
    }
    else
    {
        sprite::draw(dest);

        if(dest != q30_flicker_bmp)
            q30_draw_prompt(dest, int(x+xofs), int(y+yofs)-int(z+zofs));
    }
    
    return;
}

// separate case for sword/wand/hammer/slashed weapons only
// the main weapon checking is in the global function check_collisions()
void LinkClass::checkstab()
{
    if(action!=attacking || (attack!=wSword && attack!=wWand && attack!=wHammer && attack!=wCByrna && attack!=wFire)
            || (attackclk<=4))
        return;
        
    weapon *w=NULL;
    
    int wx=0,wy=0,wz=0,wxsz=0,wysz=0;
    bool found = false;
    
    for(int i=0; i<Lwpns.Count(); i++)
    {
        w = (weapon*)Lwpns.spr(i);
        
        if(w->id == (attack==wCByrna || attack==wFire ? wWand : attack))  // Kludge: Byrna and Candle sticks are wWand-type.
        {
            found = true;
            
            // Position the sword as Link slashes with it.
            if(w->id!=wHammer)
                positionSword(w,w->parentitem);
                
            wx=w->x;
            wy=w->y;
            wz=w->z;
            wxsz = w->hxsz;
            wysz = w->hysz;
            break;
        }
    }
    
    if(attack==wSword && attackclk>=14 && charging==0)
        return;
        
    if(!found)
        return;
        
    if(attack==wCByrna||attack==wFire)
        return;
        
    if(attack==wHammer)
    {
        if(attackclk<15)
        {
            switch(w->dir)
            {
            case up:
                wx=x-1;
                wy=y-4;
                break;
                
            case down:
                wx=x+8;
                wy=y+28;
                break; // This is consistent with 2.10
                
            case left:
                wx=x-13;
                wy=y+14;
                break;
                
            case right:
                wx=x+21;
                wy=y+14;
                break;
            }
            
            if(attackclk==12 && q30_hz()==0 && sideviewhammerpound())
            {
		//decorations.add(new dHammerSmack((fix)wx, (fix)wy, dHAMMERSMACK, 0));
                   
		/* The hammer smack sprites weren't being positioned properly if Link changed directions on the same frame that they are created.
		
                switch(dir)
                {
                case up:
                    decorations.add(new dHammerSmack(x-1, y-4, dHAMMERSMACK, 0));
                    break;
                    
                case down:
                    decorations.add(new dHammerSmack(x+8, y+28, dHAMMERSMACK, 0));
                    break;
                    
                case left:
                    decorations.add(new dHammerSmack(x-13, y+14, dHAMMERSMACK, 0));
                    break;
                    
                case right:
                    decorations.add(new dHammerSmack(x+21, y+14, dHAMMERSMACK, 0));
                    break;
                }
		*/
            }
            
            return;
        }
        else if(attackclk==15)
        {
            // Hammer's reach needs adjusted slightly for backward compatibility
            if(w->dir==up)
                w->hyofs-=1;
            else if(w->dir==left)
                w->hxofs-=2;
        }
    }
    
    // The return of Spaghetti Code Constants!
    int itype = (attack==wWand ? itype_wand : itype_sword);
    int itemid = (directWpn>-1 && itemsbuf[directWpn].family==itype) ? directWpn : current_item_id(itype);
    itemid = vbound(itemid, 0, q30_items_end()-1);
    
    // The sword offsets aren't based on anything other than what felt about right
    // compared to the NES game and what mostly kept it from hitting things that
    // should clearly be out of range. They could probably still use more tweaking.
    // Don't use 2.10 for reference; it's pretty far off.
    // - Saf
    
    if(game->get_canslash() && (attack==wSword || attack==wWand) && itemsbuf[itemid].flags & ITEM_FLAG4)
    {
        switch(w->dir)
        {
        case up:
            if(attackclk<8)
            {
                wy-=4;
            }
            
            break;
            
        case down:
            //if(attackclk<8)
        {
            wy-=2;
        }
        break;
        
        case left:
        
            //if(attackclk<8)
        {
            wx+=2;
        }
        
        break;
        
        case right:
        
            //if(attackclk<8)
        {
            wx-=3;
            //wy+=((spins>0 || get_bit(quest_rules, qr_SLASHFLIPFIX)) ? -4 : 4);
        }
        
        break;
        }
    }
    
    switch(w->dir)
    {
    case up:
        wx+=2;
        break;
        
    case down:
        break;
        
    case left:
        wy-=3;
        break;
        
    case right:
        wy-=3;
        break;
    }
    
    wx+=w->hxofs;
    wy+=w->hyofs;
    wy-=w->q30_fz_px();

    // 2.55/3.0 (upstream checkstab): the melee item's own flags replace qr_NOWANDMELEE and
    // qr_NOITEMMELEE: flag 3 of a wand, hammer or Cane of Byrna means no contact damage, flag 7
    // of the item means it doesn't collect items
    int q30_mid = -1;

    if(q30_active())
    {
        const int t = attack==wWand ? itype_wand : attack==wSword ? itype_sword : attack==wCByrna ? itype_cbyrna : itype_hammer;
        q30_mid = (directWpn>-1 && itemsbuf[directWpn].family==t) ? directWpn : current_item_id(t);
    }

    const bool q30_nomelee = q30_mid > -1 && q30_item_flag(q30_mid, ITEM_FLAG3);
    const bool wand_nomelee = q30_active() ? q30_nomelee : get_bit(quest_rules,qr_NOWANDMELEE) != 0;
    const bool q30_byrna = q30_active() && attack==wCByrna;
    const bool q30_notrig = q30_active() && q30_weapon_no_triggers(w);     // (weapon->NoTriggers: no combos below)

    for(int i=0; i<guys.Count(); i++)
    {
        // So that Link can actually hit peahats while jumping, his weapons' hzsz becomes 16 in midair.
        if((guys.spr(i)->hit(wx,wy,wz,wxsz,wysz,wz>0?16:8) && ((attack!=wWand && !q30_byrna && !(q30_active() && attack==wHammer)) || !wand_nomelee))
                || ((attack==wWand || q30_byrna) && guys.spr(i)->hit(wx,wy-8,z,16,24,z>8) && !wand_nomelee)
                || (attack==wHammer && guys.spr(i)->hit(wx,wy-8,z,16,24,z>0?16:8) && !(q30_active() && q30_nomelee)))
        {
            // Checking the whimsical ring for every collision check causes
            // an odd bug. It's much more likely to activate on a 0-damage
            // weapon, since a 0-damage hit won't make the enemy invulnerable
            // to damaging hits in the following frames.
            
            int whimsyid = current_item_id(itype_whimsicalring);
            int whimsypower = 0;
            
            if(whimsyid>-1)
            {
                whimsypower = zc_game_rand()%zc_max(itemsbuf[current_item_id(itype_whimsicalring)].misc1,1) ?
                              0 : current_item_power(itype_whimsicalring);
            }
            
            int q30_dmg = weaponattackpower() + whimsypower;
            const int q30_atkring = q30_current_item_paid(267);     // 2.55/3.0: the Attack Ring (-1 for 2.53)

            if(q30_atkring > -1)
                q30_dmg = q30_dmg * itemsbuf[q30_atkring].misc2 + itemsbuf[q30_atkring].misc1;

            int h = hit_enemy(i,attack,q30_dmg*zc_hero_dmgmult(),wx,wy,dir,directWpn);

            if(h < 0)
                q30_npc_hit(guys.spr(i), w);    // (npc->HitBy[]; nothing in 2.53 quests)
            
            if(h<0 && whimsypower)
            {
                sfx(itemsbuf[whimsyid].usesound);
            }
            
            if(h && charging>0)
            {
                attackclk = SWORDTAPFRAME;
                spins=0;
            }
            
            if(h && hclk==0 && inlikelike != 1 && !q30_quest_rule(300))     // (qr_DYING_ENEMIES_IGNORE_STUN)
            {
                if(GuyHit(i,x+7,y+7-q30_fz(),z,2,2,hzsz)!=-1)
                {
                    hitlink(i);
                }
            }
            
            if(h==2 || (h==-2 && q30_active()))
                break;
        }
    }
    
    if(q30_active() ? (q30_mid > -1 ? !q30_item_flag(q30_mid, Q30_ITEM_FLAG7) : !get_bit(quest_rules,qr_NOITEMMELEE))
                    : !get_bit(quest_rules,qr_NOITEMMELEE))
    {
        for(int j=0; j<items.Count(); j++)
        {
            // 2.55/3.0: what can be grabbed (pickup 8192) goes at once, and nothing that sinks
            const bool q30_grab = q30_active() && (((item*)items.spr(j))->pickup & 8192);

            if((((item*)items.spr(j))->pickup & ipTIMER) || q30_grab)
            {
                if((((item*)items.spr(j))->clk2 >= q30_item_spawn_flicker() || q30_grab) && !q30_sprite_sinks(items.spr(j)))
                {
                    // 2.55+ bottle fillers can't be taken without an empty bottle to fill
                    if(q30_item_family(items.spr(j)->id) == 271 && q30_active() && !q30_has_bottle(0))
                        continue;

                    if(items.spr(j)->hit(wx,wy,z,wxsz,wysz,1) || (attack==wWand && items.spr(j)->hit(x,y-8-q30_fz(),z,wxsz,wysz,1))
                            || (attack==wHammer && items.spr(j)->hit(x,y-8-q30_fz(),z,wxsz,wysz,1)))
                    {
                        int pickup = ((item*)items.spr(j))->pickup;
                        Q30PickupString q30_pstr = q30_item_string(items.spr(j)->id, items.spr(j)->getUID());
                        
                        // 2.55/3.0 quests: COLLECT_ITEM for an item the sword, wand or hammer
                        // touches (upstream HeroClass::checkstab: how 1, melee; the weapon). A
                        // script may change the item taken and its pickup flags, or cancel it.
                        if(q30_generic_listening(Z30EV_COLLECT_ITEM))
                        {
                            const long it_uid = items.spr(j)->getUID();
                            long ev[8] = { items.spr(j)->id * 10000L, pickup * 10000L, q30_pstr.str * 10000L, q30_pstr.flags * 10000L, 0, it_uid, 1 * 10000L, w->getUID() };
                            q30_throw_generic_event(Z30EV_COLLECT_ITEM, ev, 8);

                            if(ev[4])
                                continue;

                            if((j = q30_sprite_index(items, j, it_uid)) < 0)
                                break;      // a script removed the item

                            if(ev[0] / 10000 >= 0 && ev[0] / 10000 < q30_items_end())
                                items.spr(j)->id = ev[0] / 10000;   // the item taken (the sprite goes below)

                            pickup = (pickup & (ipCHECK|ipDUMMY)) | (ev[1] / 10000);
                            q30_pstr.str = ev[2] / 10000;
                            q30_pstr.flags = ev[3] / 10000;
                        }

                        // (a 3.0 scrolling region: the state is its own screen's, as upstream's screen_spawned)
                        const int q30_home = homescr;

                        if(q30_region_sprite_screen(items.spr(j)->getUID()) >= 0)
                            homescr = q30_region_sprite_screen(items.spr(j)->getUID());

                        if(pickup&ipONETIME) // set mITEM for one-time-only items
                            setmapflag(mITEM);
                        else if(pickup&ipONETIME2) // set mBELOW flag for other one-time-only items
                            setmapflag();

                        homescr = q30_home;
                        q30_item_pickup_secrets(pickup);    // (2.55/3.0)
                        const int q30_taken = items.spr(j)->id;
                            
                        if(itemsbuf[items.spr(j)->id].collect_script)
                        {
                            q30_run_collect_script(items.spr(j)->id);
                        }
                        
                        q30_item_collected(items.spr(j)->getUID());     // (2.55/3.0: itemsprite->PickupExState, NoSound)
                        getitem(items.spr(j)->id, q30_item_quiet(items.spr(j)->getUID(), false));
                        items.del(j);
                        
                        for(int i=0; i<Lwpns.Count(); i++)
                        {
                            weapon *w2 = (weapon*)Lwpns.spr(i);
                            
                            if(w2->dragging==j)
                            {
                                w2->dragging=-1;
                            }
                            else if(w2->dragging>j)
                            {
                                w2->dragging-=1;
                            }
                        }
                        
                        if(q30_item_pickup_string(q30_pstr, q30_taken, false))  // (2.55/3.0)
                            break;

                        --j;
                    }
                }
            }
        }
    }
    
    if(q30_notrig)
        return;
        
    if(attack==wSword)
    {
        // 2.10 quests: forget the cut tiles on every frame of the swing, so sword
        // triggers and slashable secret combos are checked again each frame.
        if(attackclk == 6 || quest_header_zelda_version == 0x210)
        {
            for(int q=0; q<176; q++)
            {
                set_bit(screengrid,q,0); memset(q30_layer_grid,0,sizeof(q30_layer_grid));
            }
            
            for(int q=0; q<Q30_MAXFFCS; q++)
                set_bit(ffcgrid, q, 0);
        }
        
        if(dir==up && ((int(x)&15)==0))
        {
            check_slash_block(wx,wy);
            check_slash_block(wx,wy+8);
        }
        else if(dir==up && ((int(x)&15)==8||diagonalMovement||q30_no_gridlock()))
        {
            check_slash_block(wx,wy);
            check_slash_block(wx,wy+8);
            check_slash_block(wx+8,wy);
            check_slash_block(wx+8,wy+8);
        }
        
        if(dir==down && ((int(x)&15)==0))
        {
            check_slash_block(wx,wy+wysz-8);
            check_slash_block(wx,wy+wysz);
        }
        else if(dir==down && ((int(x)&15)==8||diagonalMovement||q30_no_gridlock()))
        {
            check_slash_block(wx,wy+wysz-8);
            check_slash_block(wx,wy+wysz);
            check_slash_block(wx+8,wy+wysz-8);
            check_slash_block(wx+8,wy+wysz);
        }
        
        if(dir==left)
        {
            check_slash_block(wx,wy+8);
            check_slash_block(wx+8,wy+8);
        }
        
        if(dir==right)
        {
            check_slash_block(wx+wxsz,wy+8);
            check_slash_block(wx+wxsz-8,wy+8);
        }
    }
    else if(attack==wWand)
    {
        if(attackclk == 5)
        {
            for(int q=0; q<176; q++)
            {
                set_bit(screengrid,q,0); memset(q30_layer_grid,0,sizeof(q30_layer_grid));
            }
            
            for(int q=0; q<Q30_MAXFFCS; q++)
                set_bit(ffcgrid,q, 0);
        }
        
        // cutable blocks
        if(dir==up && (int(x)&15)==0)
        {
            check_wand_block(wx,wy);
            check_wand_block(wx,wy+8);
        }
        else if(dir==up && ((int(x)&15)==8||diagonalMovement||q30_no_gridlock()))
        {
            check_wand_block(wx,wy);
            check_wand_block(wx,wy+8);
            check_wand_block(wx+8,wy);
            check_wand_block(wx+8,wy+8);
        }
        
        if(dir==down && (int(x)&15)==0)
        {
            check_wand_block(wx,wy+wysz-8);
            check_wand_block(wx,wy+wysz);
        }
        else if(dir==down && ((int(x)&15)==8||diagonalMovement||q30_no_gridlock()))
        {
            check_wand_block(wx,wy+wysz-8);
            check_wand_block(wx,wy+wysz);
            check_wand_block(wx+8,wy+wysz-8);
            check_wand_block(wx+8,wy+wysz);
        }
        
        if(dir==left)
        {
            check_wand_block(wx,y+8);
            check_wand_block(wx+8,y+8);
        }
        
        if(dir==right)
        {
            check_wand_block(wx+wxsz,y+8);
            check_wand_block(wx+wxsz-8,y+8);
        }
    }
    
    /*
    int quakescr = current_item_id(itype_quakescroll);
if ( quakescr >= 0 )
{
	
	
}
    */
    else if((attack==wHammer) && ((attackclk==15) || ( spins==1 && attackclk >=15 ))) //quake hammer should be spins == 1
    //else if((attack==wHammer) && (attackclk==15))
    //reverting this, because it breaks multiple-hit pegs
    //else if((attack==wHammer) && (attackclk>=15)) //>= instead of == for time it takes to charge up hammer with quake scrolls.
    {
        // poundable blocks
        for(int q=0; q<176; q++)
        {
            set_bit(screengrid,q,0); memset(q30_layer_grid,0,sizeof(q30_layer_grid));
        }
        
        for(int q=0; q<Q30_MAXFFCS; q++)
            set_bit(ffcgrid, q, 0);

        if(dir==up && q30_quest_rule(605))      // qr_OLD_210_HAMMER_POUND_REACH: from Link, not from the hammer
        {
            wx=int(x);
            wy=int(y)-13;
        }
            
        if(dir==up && (int(x)&15)==0)
        {
            check_pound_block(wx,wy);
            check_pound_block(wx,wy+8);
        }
        else if(dir==up && ((int(x)&15)==8||diagonalMovement||q30_no_gridlock()))
        {
            check_pound_block(wx,wy);
            check_pound_block(wx,wy+8);
            check_pound_block(wx+8,wy);
            check_pound_block(wx+8,wy+8);
        }
        
        if(dir==down && (int(x)&15)==0)
        {
            check_pound_block(wx,wy+wysz-8);
            check_pound_block(wx,wy+wysz);
        }
        else if(dir==down && ((int(x)&15)==8||diagonalMovement||q30_no_gridlock()))
        {
            check_pound_block(wx,wy+wysz-8);
            check_pound_block(wx,wy+wysz);
            check_pound_block(wx+8,wy+wysz-8);
            check_pound_block(wx+8,wy+wysz);
        }
        
        if(dir==left)
        {
            check_pound_block(wx,y+8);
            check_pound_block(wx+8,y+8);
        }
        
        if(dir==right)
        {
            check_pound_block(wx+wxsz,y+8);
            check_pound_block(wx+wxsz-8,y+8);
        }
    }
    
    return;
}

void LinkClass::check_slash_block(int bx, int by)
{
    // (a 3.0 scrolling region: a point past the screen's edge slashes the other screen's combo)
    if(q30_region_point(bx, by, [](int px, int py, void *) -> int { Link.check_slash_block(px, py); return 0; }))
        return;

    q30_slash_layer(bx,by,1);
    q30_slash_layer(bx,by,2);

    //keep things inside the screen boundaries
    bx=vbound(bx, 0, 255);
    by=vbound(by, 0, 176);
    int fx=vbound(bx, 0, 255);
    int fy=vbound(by, 0, 176);
    
    //first things first
    if(attack!=wSword)
        return;
        
    if(q30_hz()>8 || attackclk==SWORDCHARGEFRAME  // is not charging>0, as tapping a wall reduces attackclk but retains charging
            || (attackclk>SWORDTAPFRAME && tapping))
        return;
        
    //find out which combo row/column the coordinates are in
    bx &= 0xF0;
    by &= 0xF0;
    
    int type = COMBOTYPE(bx,by);
    int type2 = FFCOMBOTYPE(fx,fy);
    int flag = MAPFLAG(bx,by);
    int flag2 = MAPCOMBOFLAG(bx,by);
    int flag3 = MAPFFCOMBOFLAG(fx,fy);
    int i = (bx>>4) + by;
    
    if(i > 175)
        return;
        
    bool ignorescreen=false;
    bool ignoreffc=false;
    
    if(get_bit(screengrid, i) != 0)
    {
        ignorescreen = true;
    }
    
    int current_ffcombo = getFFCAt(fx,fy);
    
    if(current_ffcombo == -1 || get_bit(ffcgrid, current_ffcombo) != 0)
    {
        ignoreffc = true;
    }
    
    if(!isCuttableType(type) &&
            (flag<mfSWORD || flag>mfXSWORD) &&  flag!=mfSTRIKE && (flag2<mfSWORD || flag2>mfXSWORD) && flag2!=mfSTRIKE)
    {
        ignorescreen = true;
    }
    
    if(!isCuttableType(type2) &&
            (flag3<mfSWORD || flag3>mfXSWORD) && flag3!=mfSTRIKE)
    {
        ignoreffc = true;
    }
    
    // 2.55/3.0: a combo only general triggers use isn't cut, nor one under a bridge (upstream)
    const int q30_cid = MAPCOMBO(bx,by), q30_cid_ff = current_ffcombo >= 0 ? tmpscr->ffdata[current_ffcombo] : 0;

    if(q30_active())
    {
        if(q30_cut_only_gentrig(q30_cid) || (!q30_cut_old_bridges() && q30_has_bridge_above(fx, fy, 0)))
            ignorescreen = true;

        if(current_ffcombo >= 0 && q30_cut_only_gentrig(q30_cid_ff))
            ignoreffc = true;
    }

    mapscr *s = tmpscr + ((currscr>=128) ? 1 : 0);

    int sworditem = (directWpn>-1 && itemsbuf[directWpn].family==itype_sword) ? itemsbuf[directWpn].fam_type : current_item(itype_sword);
    bool plain_cut = false; // cut to its undercombo (not a secret or trigger flag)
    int q30_nextskip = q30_slash_next_skip(type);  // 2.55+ ->Next combos: 1 skip the 16-31 secret, 2 skip every flag

    if(!ignorescreen && q30_nextskip == 2)
    {
        plain_cut = true;

        if(isCuttableNextType(type))
            s->data[i]++;
        else
        {
            s->data[i] = s->undercombo;
            s->cset[i] = s->undercset;
            s->sflag[i] = 0;
        }
    }
    else if(!ignorescreen)
    {
        if((flag >= 16)&&(flag <= 31)&&q30_nextskip == 0)
        {
            s->data[i] = s->secretcombo[(s->sflag[i])-16+4];
            s->cset[i] = s->secretcset[(s->sflag[i])-16+4];
            s->sflag[i] = s->secretflag[(s->sflag[i])-16+4];
        }
        else if(flag == mfARMOS_SECRET)
        {
            s->data[i] = s->secretcombo[sSTAIRS];
            s->cset[i] = s->secretcset[sSTAIRS];
            s->sflag[i] = s->secretflag[sSTAIRS];
            sfx(tmpscr->secretsfx);
        }
        else if(((flag>=mfSWORD&&flag<=mfXSWORD)||(flag==mfSTRIKE)))
        {
            for(int i2=0; i2<=zc_min(sworditem-1,3); i2++)
            {
                findentrance(bx,by,mfSWORD+i2,true);
            }
            
            findentrance(bx,by,mfSTRIKE,true);
        }
        else if(((flag2 >= 16)&&(flag2 <= 31)))
        {
            s->data[i] = s->secretcombo[(s->sflag[i])-16+4];
            s->cset[i] = s->secretcset[(s->sflag[i])-16+4];
            s->sflag[i] = s->secretflag[(s->sflag[i])-16+4];
        }
        else if(flag2 == mfARMOS_SECRET)
        {
            s->data[i] = s->secretcombo[sSTAIRS];
            s->cset[i] = s->secretcset[sSTAIRS];
            s->sflag[i] = s->secretflag[sSTAIRS];
            sfx(tmpscr->secretsfx);
        }
        else if(((flag2>=mfSWORD&&flag2<=mfXSWORD)||(flag2==mfSTRIKE)))
        {
            for(int i2=0; i2<=zc_min(sworditem-1,3); i2++)
            {
                findentrance(bx,by,mfSWORD+i2,true);
            }
            
            findentrance(bx,by,mfSTRIKE,true);
        }
        else
        {
            plain_cut = true;

            if(isCuttableNextType(type))
            {
                s->data[i]++;
            }
            else
            {
                s->data[i] = s->undercombo;
                s->cset[i] = s->undercset;
                s->sflag[i] = 0;
            }

            //pausenow=true;
        }
    }
    
    if(((flag3>=mfSWORD&&flag3<=mfXSWORD)||(flag3==mfSTRIKE)) && !ignoreffc)
    {
        for(int i2=0; i2<=zc_min(sworditem-1,3); i2++)
        {
            findentrance(bx,by,mfSWORD+i2,true);
        }
        
        findentrance(fx,fy,mfSTRIKE,true);
    }
    else if(!ignoreffc)
    {
        if(isCuttableNextType(type2))
        {
            s->ffdata[current_ffcombo]++;
        }
        else
        {
            s->ffdata[current_ffcombo] = s->undercombo;
            s->ffcset[current_ffcombo] = s->undercset;
        }
    }
    
    if(!ignorescreen)
    {
        // 2.10 only remembered plain cuts, and only for the rest of that frame.
        if(quest_header_zelda_version == 0x210 ? plain_cut
           : (!isTouchyType(type) && !emulation_patches[emuSWORDTRIGARECONTINUOUS])) set_bit(screengrid,i,1);
        
        if((flag==mfARMOS_ITEM||flag2==mfARMOS_ITEM) && (!getmapflag() || q30_below_returns()))
        {
            items.add(new item((fix)bx, (fix)by,(fix)0, tmpscr->catchall, (ipONETIME2 + ipBIGRANGE + ipHOLDUP) | q30_item_secret_flag(), 0));
            sfx(tmpscr->secretsfx);
        }
        else if(isCuttableItemType(type) && q30_active())
            q30_hero_cut_drop(q30_cid, bx, by, false);     // 2.55/3.0: the combo's own drop (upstream)
        else if(isCuttableItemType(type))
        {
            int it = select_dropitem(12, bx, by);
            
            if(it!=-1)
            {
                items.add(new item((fix)bx, (fix)by,(fix)0, it, ipBIGRANGE + ipTIMER, 0));
            }
        }
        
        putcombo(scrollbuf,(i&15)<<4,i&0xF0,s->data[i],s->cset[i]);
        
        if(q30_active())    // 2.55/3.0: the combo's own sound and decoration (upstream)
            q30_hero_cut_fx(q30_cid, type, fx, fy, bx, bx, by);
        else if(isBushType(type) || isFlowersType(type) || isGrassType(type))
        {
            if(get_bit(quest_rules,qr_MORESOUNDS))
            {
                sfx(WAV_ZN1GRASSCUT,int(bx));
            }
            
            if(isBushType(type))
            {
                decorations.add(new dBushLeaves((fix)fx, (fix)fy, dBUSHLEAVES, 0));
            }
            else if(isFlowersType(type))
            {
                decorations.add(new dFlowerClippings((fix)fx, (fix)fy, dFLOWERCLIPPINGS, 0));
            }
            else if(isGrassType(type))
            {
                decorations.add(new dGrassClippings((fix)fx, (fix)fy, dGRASSCLIPPINGS, 0));
            }
        }
    }
    
    if(!ignoreffc)
    {
        if(!isTouchyType(type) && !emulation_patches[emuSWORDTRIGARECONTINUOUS]) set_bit(ffcgrid, current_ffcombo, 1);
        
        if(isCuttableItemType(type2) && q30_active())
            q30_hero_cut_drop(q30_cid_ff, fx, fy, true);
        else if(isCuttableItemType(type2))
        {
            int it=-1;
            int r=zc_game_rand()%100;
            
            if(r<15)
            {
                it=iHeart;                                // 15%
            }
            else if(r<35)
            {
                it=iRupy;                                 // 20%
            }
            
            if(it!=-1 && itemsbuf[it].family != itype_misc) // Don't drop non-gameplay items
            {
                items.add(new item((fix)fx, (fix)fy,(fix)0, it, ipBIGRANGE + ipTIMER, 0));
            }
        }
        
        if(q30_active())    // (its own sprite goes on the FFC's middle, as upstream's)
            q30_hero_cut_fx(q30_cid_ff, type2, fx, fy, bx, int(tmpscr->ffx[current_ffcombo] / 10000) + ((tmpscr->ffwidth[current_ffcombo] & 63) + 1) / 2 - 8,
                            int(tmpscr->ffy[current_ffcombo] / 10000) + ((tmpscr->ffheight[current_ffcombo] & 63) + 1) / 2 - 8);
        else if(isBushType(type2) || isFlowersType(type2) || isGrassType(type2))
        {
            if(get_bit(quest_rules,qr_MORESOUNDS))
            {
                sfx(WAV_ZN1GRASSCUT,int(bx));
            }
            
            if(isBushType(type2))
            {
                decorations.add(new dBushLeaves((fix)fx, (fix)fy, dBUSHLEAVES, 0));
            }
            else if(isFlowersType(type2))
            {
                decorations.add(new dFlowerClippings((fix)fx, (fix)fy, dFLOWERCLIPPINGS, 0));
            }
            else if(isGrassType(type2))
            {
                decorations.add(new dGrassClippings((fix)fx, (fix)fy, dGRASSCLIPPINGS, 0));
            }
        }
    }
}

//TODO: Boomerang that cuts bushes. -L
/*void LinkClass::slash_bush()
{

}*/

void LinkClass::check_wand_block(int bx, int by)
{
    // (a 3.0 scrolling region: a point past the screen's edge is the other screen's combo)
    if(q30_region_point(bx, by, [](int px, int py, void *) -> int { Link.check_wand_block(px, py); return 0; }))
        return;

    //keep things inside the screen boundaries
    bx=vbound(bx, 0, 255);
    by=vbound(by, 0, 176);
    int fx=vbound(bx, 0, 255);
    int fy=vbound(by, 0, 176);
    
    //first things first
    if(q30_hz()>8) return;
    
    //find out which combo row/column the coordinates are in
    bx &= 0xF0;
    by &= 0xF0;
    
    int flag = MAPFLAG(bx,by);
    int flag2 = MAPCOMBOFLAG(bx,by);
    int flag3=0;
    int flag31 = MAPFFCOMBOFLAG(fx,fy);
    int flag32 = MAPFFCOMBOFLAG(fx,fy);
    int flag33 = MAPFFCOMBOFLAG(fx,fy);
    int flag34 = MAPFFCOMBOFLAG(fx,fy);
    
    if(flag31==mfWAND||flag32==mfWAND||flag33==mfWAND||flag34==mfWAND)
        flag3=mfWAND;
        
    if(flag31==mfSTRIKE||flag32==mfSTRIKE||flag33==mfSTRIKE||flag34==mfSTRIKE)
        flag3=mfSTRIKE;
        
    int i = (bx>>4) + by;
    
    if(flag!=mfWAND&&flag2!=mfWAND&&flag3!=mfWAND&&flag!=mfSTRIKE&&flag2!=mfSTRIKE&&flag3!=mfSTRIKE)
        return;
        
    if(i > 175)
        return;
        
    //mapscr *s = tmpscr + ((currscr>=128) ? 1 : 0);
    
    //findentrance(bx,by,mfWAND,true);
    //findentrance(bx,by,mfSTRIKE,true);
    if((findentrance(bx,by,mfWAND,true)==false)&&(findentrance(bx,by,mfSTRIKE,true)==false))
    {
        if(flag3==mfWAND||flag3==mfSTRIKE)
        {
            findentrance(fx,fy,mfWAND,true);
            findentrance(fx,fy,mfSTRIKE,true);
        }
    }
    
    //putcombo(scrollbuf,(i&15)<<4,i&0xF0,s->data[i],s->cset[i]);
}

void LinkClass::check_pound_block(int bx, int by)
{
    // (a 3.0 scrolling region: a point past the screen's edge pounds the other screen's combo)
    if(q30_region_point(bx, by, [](int px, int py, void *) -> int { Link.check_pound_block(px, py); return 0; }))
        return;

    q30_pound_layer(bx,by,1);
    q30_pound_layer(bx,by,2);

    //keep things inside the screen boundaries
    bx=vbound(bx, 0, 255);
    by=vbound(by, 0, 176);
    int fx=vbound(bx, 0, 255);
    int fy=vbound(by, 0, 176);
    
    //first things first
    if(q30_hz()>8) return;
    
    //find out which combo row/column the coordinates are in
    bx &= 0xF0;
    by &= 0xF0;
    
    int type = COMBOTYPE(bx,by);
    int type2 = FFCOMBOTYPE(fx,fy);
    int flag = MAPFLAG(bx,by);
    int flag2 = MAPCOMBOFLAG(bx,by);
    int flag3 = MAPFFCOMBOFLAG(fx,fy);
    int i = (bx>>4) + by;
    
    if(i > 175)
        return;
        
    bool ignorescreen=false;
    bool ignoreffc=false;
    bool pound=false;
    
    if(type!=cPOUND && flag!=mfHAMMER && flag!=mfSTRIKE && flag2!=mfHAMMER && flag2!=mfSTRIKE)
        ignorescreen = true; // Affect only FFCs
        
    if(get_bit(screengrid, i) != 0)
        ignorescreen = true;
        
    int current_ffcombo = getFFCAt(fx,fy);
    
    if(current_ffcombo == -1 || get_bit(ffcgrid, current_ffcombo) != 0)
        ignoreffc = true;
        
    if(type2!=cPOUND && flag3!=mfSTRIKE && flag3!=mfHAMMER)
        ignoreffc = true;
        
    if(ignorescreen && ignoreffc)  // Nothing to do.
        return;
        
    mapscr *s = tmpscr + ((currscr>=128) ? 1 : 0);
    
    if(!ignorescreen)
    {
        if(flag==mfHAMMER||flag==mfSTRIKE)  // Takes precedence over Secret Tile and Armos->Secret
        {
            findentrance(bx,by,mfHAMMER,true);
            findentrance(bx,by,mfSTRIKE,true);
        }
        else if(flag2==mfHAMMER||flag2==mfSTRIKE)
        {
            findentrance(bx,by,mfHAMMER,true);
            findentrance(bx,by,mfSTRIKE,true);
        }
        else if((flag >= 16)&&(flag <= 31))
        {
            s->data[i] = s->secretcombo[(s->sflag[i])-16+4];
            s->cset[i] = s->secretcset[(s->sflag[i])-16+4];
            s->sflag[i] = s->secretflag[(s->sflag[i])-16+4];
        }
        else if(flag == mfARMOS_SECRET)
        {
            s->data[i] = s->secretcombo[sSTAIRS];
            s->cset[i] = s->secretcset[sSTAIRS];
            s->sflag[i] = s->secretflag[sSTAIRS];
            sfx(tmpscr->secretsfx);
        }
        else if((flag2 >= 16)&&(flag2 <= 31))
        {
            s->data[i] = s->secretcombo[(s->sflag[i])-16+4];
            s->cset[i] = s->secretcset[(s->sflag[i])-16+4];
            s->sflag[i] = s->secretflag[(s->sflag[i])-16+4];
        }
        else if(flag2 == mfARMOS_SECRET)
        {
            s->data[i] = s->secretcombo[sSTAIRS];
            s->cset[i] = s->secretcset[sSTAIRS];
            s->sflag[i] = s->secretflag[sSTAIRS];
            sfx(tmpscr->secretsfx);
        }
        else pound = true;
    }
    
    if(!ignoreffc)
    {
        if(flag3==mfHAMMER||flag3==mfSTRIKE)
        {
            findentrance(fx,fy,mfHAMMER,true);
            findentrance(fx,fy,mfSTRIKE,true);
        }
        else
        {
            s->ffdata[current_ffcombo]+=1;
        }
    }
    
    if(!ignorescreen)
    {
        if(pound)
            s->data[i]+=1;
            
        set_bit(screengrid,i,1);
        
        if((flag==mfARMOS_ITEM||flag2==mfARMOS_ITEM) && (!getmapflag() || q30_below_returns()))
        {
            items.add(new item((fix)bx, (fix)by, (fix)0, tmpscr->catchall, (ipONETIME2 + ipBIGRANGE + ipHOLDUP) | q30_item_secret_flag(), 0));
            sfx(tmpscr->secretsfx);
        }
        
        if(type==cPOUND && get_bit(quest_rules,qr_MORESOUNDS))
            sfx(WAV_ZN1HAMMERPOST,int(bx));
            
        putcombo(scrollbuf,(i&15)<<4,i&0xF0,s->data[i],s->cset[i]);
    }
    
    if(!ignoreffc)
    {
        set_bit(ffcgrid,current_ffcombo,1);
        
        if(type2==cPOUND && get_bit(quest_rules,qr_MORESOUNDS))
            sfx(WAV_ZN1HAMMERPOST,int(bx));
    }
    
    return;
}

void q30_weapon_left_ewpn_script(long uid);     // q30_scripts_engine.h

// 2.55/3.0: an enemy weapon that becomes Link's (moved from Ewpns to Lwpns after weapon::onhit
// reflected it) no longer runs its eweapon script: its script number named an eweapon script,
// and the lweapon pass would run the lweapon script of that number (upstream's
// weapon::setIsLWeapon, 635e4b842 / 3d0b658cd). moved: the caller moves it next.
static void q30_reflected_ewpn(weapon *ew, bool moved)
{
    if(q30_active() && moved)
        q30_weapon_left_ewpn_script(ew->getUID());
}

// The same off Link's shield (EwpnHit). Upstream's weapon::onhit moves every weapon it reflects
// to Lwpns, those that keep their id too (script weapons, wRefBeam, wRefMagic); 2.53 moves only
// those whose id changed, which EwpnHit does next. oldid: the id before weapon::onhit, which
// reflects only with collision on.
static void q30_shield_reflected(weapon *ew, bool reflect, int oldid)
{
    if(!q30_active())
        return;

    if(ew->id != oldid)
    {
        q30_reflected_ewpn(ew, true);
        return;
    }

    if(!reflect || !(ew->scriptcoldet & 1) || !(oldid == wRefBeam || oldid == wRefMagic || oldid == wRefRock || oldid == Q30W_REFARROW
       || oldid == Q30W_REFFIRE || oldid == Q30W_REFFIRE2 || (oldid >= wScript1 && oldid <= wScript10)))
        return;

    // (with Lwpns full it can't move, and stays an eweapon with its script: upstream's shield
    // just blocks it then, dbc0b978e)
    if(Lwpns.Count() >= Lwpns.getMax() || !Ewpns.remove(ew))
        return;

    q30_reflected_ewpn(ew, true);
    Lwpns.add(ew);
}

int q30_weapon_unblockable(weapon *w);          // q30_weapon_fx.h: its weapon data's "unblockable" flags

// upstream's sh_check: whether a shield, boomerang or hookshot that blocks and reflects these kinds
// (upstream's shield flags) stops the weapon, and whether it sends it back. Script weapons 1-10
// each have a flag of their own beside 2.53's one for all. other: the answer for any other weapon.
static bool q30_sh_check(long blocks, long reflects, const weapon *w, bool *reflect, bool other)
{
    long kind = 0;
    *reflect = false;

    if(w->id >= wScript1 && w->id <= wScript10)
        kind = shSCRIPT | (Q30SH_SCRIPT1 << (w->id - wScript1));
    else switch(w->id)
    {
    case ewBrang: kind = shBRANG; break;
    case ewArrow: case Q30W_REFARROW: kind = shARROW; break;
    case ewRock: case wRefRock: kind = shROCK; break;
    case ewFlame: case Q30W_REFFIRE: kind = shFLAME; break;
    case ewFireball2: case ewFireball: case wRefFireball: kind = (w->type & 1) ? shFIREBALL2 : shFIREBALL; break;
    case ewSword: case wRefBeam: kind = shSWORD; break;
    case ewMagic: case wRefMagic: kind = shMAGIC; break;
    case wWind: case ewWind: kind = Q30SH_WIND; break;

    case ewFlame2: case Q30W_REFFIRE2:
        if(q30_version_rule(438))       // qr_BROKEN_FLAME_ARROW_REFLECTING: always blocked
            return true;

        kind = Q30SH_FLAME2;
        break;

    case ewLitBomb: case ewLitSBomb:
        return true;

    default:
        return other;
    }

    if(!(blocks & kind))
        return false;

    *reflect = (reflects & kind) != 0;
    return true;
}

int LinkClass::EwpnHit()
{
    for(int i=0; i<Ewpns.Count(); i++)
    {
        if(Ewpns.spr(i)->hit(x+7,y+7-q30_fz(),z,2,2,1))
        {
            weapon *ew = (weapon*)(Ewpns.spr(i));
            bool hitshield=false;
            
            if((ew->ignoreLink)==true)
                break;
                
            if(q30_active())
            {
                const int stomp = current_item_id(itype_stompboots);

                if(stomp > -1 && (stomping || z + q30_fz() > ew->z + ew->q30_fz() || (isSideview() && (y+16)-(ew->y)<=14 && falling_oldy<y))
                   && q30_stomp_breaks(itemsbuf[stomp].misc2, ew))
                {
                    ew->onhit(false);
                    sfx(WAV_CHINK,pan(int(x)));
                    continue;
                }
            }

            if(ew->id==ewWind)
            {
                xofs=1000;
                action=freeze;
                ew->misc=999;                                         // in enemy wind
                attackclk=0;
                return -1;
            }
            
            switch(dir)
            {
            case up:
                if(ew->dir==down || ew->dir==l_down || ew->dir==r_down)
                    hitshield=true;
                    
                break;
                
            case down:
                if(ew->dir==up || ew->dir==l_up || ew->dir==r_up)
                    hitshield=true;
                    
                break;
                
            case left:
                if(ew->dir==right || ew->dir==r_up || ew->dir==r_down)
                    hitshield=true;
                    
                break;
                
            case right:
                if(ew->dir==left || ew->dir==l_up || ew->dir==l_down)
                    hitshield=true;
                    
                break;
            }
            
            switch(ew->id)
            {
            case ewLitBomb:
            case ewBomb:
            case ewLitSBomb:
            case ewSBomb:
                return i;
            }
            
            int itemid = -1;

            if(q30_active())
            {
                // upstream: the raised active shield, else the best one, and the sides it
                // covers (compareShield); an active shield isn't let down by attacking,
                // swimming, charging, spinning or hopping
                itemid = q30_current_shield(false);

                if(itemid<0 || !checkmagiccost(itemid) || !q30_shield_covers(ew->dir, itemid))
                    return i;

                if(!q30_item_flag(itemid, Q30_ITEM_FLAG9) && ((q30_lifting() && (q30_live_state(12, false, 0) & 1))
                   || action==attacking || action==swimming || charging > 0 || spins > 0 || hopclk==0xFF))
                    return i;
            }
            else
            {
                if(!hitshield || action==attacking || action==swimming || charging > 0 || spins > 0 || hopclk==0xFF)
                {
                    return i;
                }

                itemid = q30_shield_jinxed() ? -1 : current_item_id(itype_shield);

                if(itemid<0 || !checkmagiccost(itemid)) return i;
            }

            paymagiccost(itemid);

            bool reflect = false;
            
            if(q30_active())
            {
                if(!q30_sh_check(itemsbuf[itemid].misc1, itemsbuf[itemid].misc2, ew, &reflect, true))
                    return i;

                // (upstream's WPNUNB_REFL, WPNUNB_SHLD: it can't be sent back; shields don't stop it)
                const int unblockable = q30_weapon_unblockable(ew);

                if(unblockable & 8)
                    reflect = false;

                if(!reflect && (unblockable & 4))
                    return i;
            }
            else switch(ew->id)
            {
            case ewFireball2:
            case ewFireball:
                if(ew->type & 1) //Boss fireball
                {
                    if(!(itemsbuf[itemid].misc1 & (shFIREBALL2)))
                        return i;
                        
                    reflect = ((itemsbuf[itemid].misc2 & shFIREBALL2) != 0);
                }
                else
                {
                    if(!(itemsbuf[itemid].misc1 & (shFIREBALL)))
                        return i;
                        
                    reflect = ((itemsbuf[itemid].misc2 & shFIREBALL) != 0);
                }
                
                break;
                
            case ewMagic:
                if(!(itemsbuf[itemid].misc1 & shMAGIC))
                    return i;
                    
                reflect = ((itemsbuf[itemid].misc2 & shMAGIC) != 0);
                break;
                
            case ewSword:
                if(!(itemsbuf[itemid].misc1 & shSWORD))
                    return i;
                    
                reflect = ((itemsbuf[itemid].misc2 & shSWORD) != 0);
                break;
                
            case ewFlame:
                if(!(itemsbuf[itemid].misc1 & shFLAME))
                    return i;
                    
                reflect = ((itemsbuf[itemid].misc2 & shFLAME) != 0); // Actually isn't reflected.
                break;
                
            case ewRock:
                if(!(itemsbuf[itemid].misc1 & shROCK))
                    return i;
                    
                reflect = (itemsbuf[itemid].misc2 & shROCK);
                break;
                
            case ewArrow:
                if(!(itemsbuf[itemid].misc1 & shARROW))
                    return i;
                    
                reflect = ((itemsbuf[itemid].misc2 & shARROW) != 0); // Actually isn't reflected.
                break;
                
            case ewBrang:
                if(!(itemsbuf[itemid].misc1 & shBRANG))
                    return i;
                    
                break;
                
            default: // Just throw the script weapons in here...
                if(ew->id>=wScript1 && ew->id<=wScript10)
                {
                    // (2.55/3.0: each kind has a bit of its own too)
                    const long bits = shSCRIPT | (q30_active() ? 0x400 << (ew->id - wScript1) : 0);

                    if(!(itemsbuf[itemid].misc1 & bits))
                        return i;
                        
                    reflect = ((itemsbuf[itemid].misc2 & bits) != 0);
                }
                // (2.55/3.0: so has the second flame, without qr_BROKEN_FLAME_ARROW_REFLECTING)
                else if(ew->id==ewFlame2 && !q30_version_rule(438) && !(itemsbuf[itemid].misc1 & 0x100000))
                    return i;
                
                break;
            }
            
            // 2.55/3.0: the weapon's own flags: a shield can't reflect it (8), or can't block it (4)
            const int unblockable = q30_weapon_unblockable(ew);

            if(reflect && (unblockable & Q30_UNB_REFL))
                reflect = false;

            if(!reflect && (unblockable & Q30_UNB_SHLD))
                return i;

            int oldid = ew->id;
            ew->onhit(false, reflect ? 2 : 1, dir);
            q30_shield_reflected(ew, reflect, oldid);
            
            if(ew->id != oldid)                                     // changed type from ewX to wX
            {
                //        ew->power*=zc_hero_dmgmult();
                // Out of Ewpns first: a full Lwpns deletes what it can't add, and 2.53 went on
                // using the weapon after that. It is gone either way, as it was in 2.53.
                Ewpns.remove(ew);
                
                if(!Lwpns.add(ew))
                    ew = NULL;
            }
            
            if(ew && ew->id==wRefMagic)
            {
                ew->ignoreLink=true;
                ew->ignorecombo=-1;
            }
            
            sfx(itemsbuf[itemid].usesound,pan(int(x)));
        }
    }
    
    return -1;
}

int LinkClass::LwpnHit()                                    //only here to check magic hits
{
    for(int i=0; i<Lwpns.Count(); i++)
        if(Lwpns.spr(i)->hit(x+7,y+7-q30_fz(),z,2,2,1))
        {
            weapon *lw = (weapon*)(Lwpns.spr(i));
            bool hitshield=false;
            
            if((lw->ignoreLink)==true)
                break;
                
            if(q30_active())    // upstream's LwpnHit
            {
                const bool scripted = lw->id>=wScript1 && lw->id<=wScript10 && lw->q30_mirrored;

                if(!scripted && lw->id!=wRefFireball && lw->id!=wRefMagic && lw->id!=wRefBeam && lw->id!=wRefRock
                   && lw->id!=Q30W_REFARROW && lw->id!=Q30W_REFFIRE && lw->id!=Q30W_REFFIRE2)
                    return -1;

                const int shield = q30_current_shield(false);
                bool back = false;

                if(shield<0 || !checkmagiccost(shield) || !q30_shield_covers(lw->dir, shield))
                    return i;

                if(!q30_item_flag(shield, Q30_ITEM_FLAG9) && ((q30_lifting() && (q30_live_state(12, false, 0) & 1))
                   || action==attacking || action==swimming || charging > 0 || spins > 0 || hopclk==0xFF))
                    return i;

                if(!q30_sh_check(itemsbuf[shield].misc1, itemsbuf[shield].misc2, lw, &back, true))
                    return i;

                paymagiccost(shield);
                lw->onhit(false, back ? 2 : 1, dir);
                lw->ignoreLink=true;
                lw->ignorecombo=-1;
                sfx(itemsbuf[shield].usesound,pan(int(x)));
                continue;
            }

            switch(dir)
            {
            case up:
                if(lw->dir==down || lw->dir==l_down || lw->dir==r_down)
                    hitshield=true;
                    
                break;
                
            case down:
                if(lw->dir==up || lw->dir==l_up || lw->dir==r_up)
                    hitshield=true;
                    
                break;
                
            case left:
                if(lw->dir==right || lw->dir==r_up || lw->dir==r_down)
                    hitshield=true;
                    
                break;
                
            case right:
                if(lw->dir==left || lw->dir==l_up || lw->dir==l_down)
                    hitshield=true;
                    
                break;
            }
            
            int itemid = q30_shield_jinxed() ? -1 : current_item_id(itype_shield);
            bool reflect = false;
            
            switch(lw->id)
            {
            case wRefFireball:
                if(itemid<0)
                    return i;
                    
                if(lw->type & 1)  //Boss fireball
                    return i;
                    
                if(!(itemsbuf[itemid].misc1 & (shFIREBALL)))
                    return i;
                    
                reflect = ((itemsbuf[itemid].misc2 & shFIREBALL) != 0);
                break;
                
            case wRefMagic:
                if(itemid<0)
                    return i;
                    
                if(!(itemsbuf[itemid].misc1 & shMAGIC))
                    return i;
                    
                reflect = ((itemsbuf[itemid].misc2 & shMAGIC) != 0);
                break;
                
            case wRefBeam:
                if(itemid<0)
                    return i;
                    
                if(!(itemsbuf[itemid].misc1 & shSWORD))
                    return i;
                    
                reflect = ((itemsbuf[itemid].misc2 & shSWORD) != 0);
                break;
                
            case wRefRock:
                if(itemid<0)
                    return i;
                    
                if(!(itemsbuf[itemid].misc1 & shROCK))
                    return i;
                    
                reflect = (itemsbuf[itemid].misc2 & shROCK);
                break;
                
            default:
                return -1;
            }
            
            if(!hitshield || action==attacking || action==swimming || hopclk==0xFF)
                return i;

            if(itemid<0 || !checkmagiccost(itemid)) return i;
            
            paymagiccost(itemid);
            
            lw->onhit(false, 1+reflect, dir);
            lw->ignoreLink=true;
            lw->ignorecombo=-1;
            sfx(itemsbuf[itemid].usesound,pan(int(x)));
        }
        
    return -1;
}

void LinkClass::checkhit()
{
    if(checklink==true)
    {
        if(hclk>0)
        {
            --hclk;
        }
        
        if(NayrusLoveShieldClk>0)
        {
            --NayrusLoveShieldClk;
            
            if(NayrusLoveShieldClk == 0 && nayruitem != -1)
            {
                stop_sfx(itemsbuf[nayruitem].usesound);
                stop_sfx(itemsbuf[nayruitem].usesound+1);
                nayruitem = -1;
            }
            else if(get_bit(quest_rules,qr_MORESOUNDS) && !(NayrusLoveShieldClk&0xF00) && nayruitem != -1)
            {
                stop_sfx(itemsbuf[nayruitem].usesound);
                cont_sfx(itemsbuf[nayruitem].usesound+1);
            }
        }
    }
    
    if(hclk<39 && action==gothit)
        action=none;
        
    if(hclk<39 && action==swimhit)
        q30_set_swim();
        
    if(hclk>=40 && action==gothit)
    {
        if(((ladderx+laddery) && ((hitdir&2)==ladderdir))||(!(ladderx+laddery)))
        {
            for(int i=0; i<4; i++)
            {
                switch(hitdir)
                {
                case up:
                    if(hit_walkflag(x,y+(bigHitbox?-1:7),2)||(int(x)&7?hit_walkflag(x+16,y+(bigHitbox?-1:7),1):0))    action=none;
                    else --y;
                    
                    break;
                    
                case down:
                    if(hit_walkflag(x,y+16,2)||(int(x)&7?hit_walkflag(x+16,y+16,1):0))   action=none;
                    // (2.55/3.0: nor down through a platform, qr_KNOCKBACK_THROUGH_PLATFORMS off)
                    else if(q30_active() && !q30_version_rule(596) && isSideview() && q30_sideview_solid(0, false, 0))   action=none;
                    else ++y;
                    
                    break;
                    
                case left:
                    if(hit_walkflag(x-1,y+(bigHitbox?0:8),1)||hit_walkflag(x-1,y+8,1)||(int(y)&7?hit_walkflag(x-1,y+16,1):0))  action=none;
                    else --x;
                    
                    break;
                    
                case right:
                    if(hit_walkflag(x+16,y+(bigHitbox?0:8),1)||hit_walkflag(x+16,y+8,1)||(int(y)&7?hit_walkflag(x+16,y+16,1):0)) action=none;
                    else ++x;
                    
                    break;
                }
            }
        }
    }
    
    if(hclk>0 || inlikelike == 1 || q30_aw_on || action==inwind || action==drowning || inwallm || diveclk>30 || (action==hopping && hopclk<255))
    {
        return;
    }
    
    for(int i=0; i<Lwpns.Count(); i++)
    {
        sprite *s = Lwpns.spr(i);
        
        // 2.55/3.0 (upstream try_lwpn_hit): the rule only covers fire with no item behind it;
        // a candle's or book's own fire spares Link by the item's flag 3
        const int q30_fire_item = ((weapon*)(Lwpns.spr(i)))->parentitem;
        const bool fireproof = q30_active()
            ? ((q30_fire_item < 0 && get_bit(quest_rules,qr_FIREPROOFLINK)) ||
               (q30_fire_item >= 0 && q30_fire_item < q30_items_end() &&
                (itemsbuf[q30_fire_item].family==itype_candle || itemsbuf[q30_fire_item].family==itype_book) &&
                q30_item_flag(q30_fire_item, ITEM_FLAG3)))
            : get_bit(quest_rules,qr_FIREPROOFLINK) != 0;

        if(!fireproof && (scriptcoldet&1) && (!superman || !get_bit(quest_rules,qr_FIREPROOFLINK2)))
        {
            int itemid = ((weapon*)(Lwpns.spr(i)))->parentitem;
            
            if(s->id==wFire && (superman ? ((diagonalMovement||q30_no_gridlock())?s->hit(x+4,y+4-q30_fz(),z,7,7,1):s->hit(x+7,y+7-q30_fz(),z,2,2,1)) : s->hit(this))&&
                        (itemid < 0 || itemsbuf[itemid].family!=itype_dinsfire))
            {
                int q30_hdir = s->hitdir(x,y,16,16,dir), q30_iframes = 48;
                const int q30_hit = q30_hit_events(lwpn_dp(i), true, q30_hdir, q30_iframes, 1, s->getUID());

                if(q30_hit < 0 && !q30_invincible(false))
                {
                    int ringpow = ringpower(lwpn_dp(i));
                    game->set_life(zc_max(game->get_life()-ringpow,0));
                }
                
                if(q30_hit != 0)    // 0: a script nullified the hit
                {
                if(!q30_version_rule(356))      // (qr_BROKENHITBY: Hero->HitBy[] misses his own weapons)
                    q30_hero_hit(2, i, s);

                if(q30_hit_nokb)    // (2.55/3.0)
                    return;

                hitdir = q30_hdir;

                if (action != rafting && action != freeze)
                {
                    if (action == swimming || hopclk == 0xFF || q30_is_side_swim())
                        action = swimhit;
                    else
                        action = gothit;
                }

                if(charging > 0 || spins > 0 || attack == wSword || attack == wHammer)
                {
                    spins = charging = attackclk = 0;
                    attack=none;
                    tapping = false;
                }

                hclk=q30_iframes;
                sfx(q30_hero_hurt_sfx(),pan(int(x)));
                return;
                }
            }
        }

        //   check enemy weapons true, 1, -1
        //
        // (2.55/3.0: the boomerang's or hookshot's flag 6 says whether it blocks enemy weapons)
        if((q30_active() && q30_fire_item >= 0) ? q30_item_flag(q30_fire_item, Q30_ITEM_FLAG6) : get_bit(quest_rules,qr_Z3BRANG_HSHOT))
        {
            if(s->id==wBrang || s->id==wHookshot)
            {
                int itemid = ((weapon*)s)->parentitem>-1 ? ((weapon*)s)->parentitem :
                             directWpn>-1 ? directWpn : current_item_id(s->id==wHookshot ? itype_hookshot : itype_brang);
                itemid = vbound(itemid, 0, q30_items_end()-1);
                
                for(int j=0; j<Ewpns.Count(); j++)
                {
                    sprite *t = Ewpns.spr(j);
                    
                    if(s->hit(t->x+7,t->y+7,t->z,2,2,1))
                    {
                        bool reflect = false;
                        
                        if(q30_active())
                        {
                            if(!q30_sh_check(itemsbuf[itemid].misc3, itemsbuf[itemid].misc4, (weapon*)t, &reflect, false))
                                break;

                            goto killweapon;
                        }

                        switch(t->id)
                        {
                        case ewBrang:
                            if(!(itemsbuf[itemid].misc3 & shBRANG)) break;
                            
                            reflect = ((itemsbuf[itemid].misc4 & shBRANG) != 0);
                            goto killweapon;
                            
                        case ewArrow:
                            if(!(itemsbuf[itemid].misc3 & shARROW)) break;
                            
                            reflect = ((itemsbuf[itemid].misc4 & shARROW) != 0);
                            goto killweapon;
                            
                        case ewRock:
                            if(!(itemsbuf[itemid].misc3 & shROCK)) break;
                            
                            reflect = ((itemsbuf[itemid].misc4 & shROCK) != 0);
                            goto killweapon;
                            
                        case ewFireball2:
                        case ewFireball:
                        {
                            int mask = (((weapon*)t)->type&1 ? shFIREBALL2 : shFIREBALL);
                            
                            if(!(itemsbuf[itemid].misc3 & mask)) break;
                            
                            reflect = ((itemsbuf[itemid].misc4 & mask) != 0);
                            goto killweapon;
                        }
                        
                        case ewSword:
                            if(!(itemsbuf[itemid].misc3 & shSWORD)) break;
                            
                            reflect = ((itemsbuf[itemid].misc4 & shSWORD) != 0);
                            goto killweapon;
                            
                        case wRefMagic:
                        case ewMagic:
                            if(!(itemsbuf[itemid].misc3 & shMAGIC)) break;
                            
                            reflect = ((itemsbuf[itemid].misc4 & shMAGIC) != 0);
                            goto killweapon;
                            
                        case wScript1:
                        case wScript2:
                        case wScript3:
                        case wScript4:
                        case wScript5:
                        case wScript6:
                        case wScript7:
                        case wScript8:
                        case wScript9:
                        case wScript10:
                            if(!(itemsbuf[itemid].misc3 & shSCRIPT)) break;
                            
                            reflect = ((itemsbuf[itemid].misc4 & shSCRIPT) != 0);
                            goto killweapon;
                            
                        case ewLitBomb:
                        case ewLitSBomb:
killweapon:
                            ((weapon*)s)->dead=1;
                            weapon *ew = ((weapon*)t);
                            int oldid = ew->id;
                            ew->onhit(true, reflect ? 2 : 1, s->dir);

                            if(q30_active())        // (what goes back is Link's; upstream's weapon::onhit)
                            {
                                q30_shield_reflected(ew, reflect, oldid);

                                if(ew->id == oldid)
                                    break;
                            }
                            
                            /*if (s->dummy_bool[0])
                            {
                              add_grenade(s->x,s->y,s->z,0,-1);
                              s->dummy_bool[0]=false;
                            }*/
                            if(ew->id != oldid || (ew->id>=wScript1 && ew->id<=wScript10)) // changed type from ewX to wX... Except for script weapons
                            {
                                // (out of Ewpns first: a full Lwpns deletes it, see EwpnHit)
                                Ewpns.remove(ew);
                                
                                if(!Lwpns.add(ew))
                                    ew = NULL;
                            }
                            
                            if(ew && ew->id==wRefMagic)
                            {
                                ew->ignoreLink=true;
                                ew->ignorecombo=-1;
                            }
                            
                            break;
                        }
                        
                        break;
                    }
                }
            }
        }
        
        // (2.55/3.0: by the bomb item's flag 2; the rule for a bomb with no item behind it)
        if((q30_active() && q30_fire_item >= 0 && q30_fire_item < q30_items_end()) ? q30_item_flag(q30_fire_item, ITEM_FLAG2)
                                                                                 : get_bit(quest_rules,qr_OUCHBOMBS) != 0)
        {
            //     if(((s->id==wBomb)||(s->id==wSBomb)) && (superman ? s->hit(x+7,y+7,z,2,2,1) : s->hit(this)))
            if(((s->id==wBomb)||(s->id==wSBomb)) && s->hit(this) && !superman && (scriptcoldet&1))
            {
                int q30_hdir = s->hitdir(x,y,16,16,dir), q30_iframes = 48;
                const int q30_hit = q30_hit_events((((weapon*)s)->parentitem>-1 ? itemsbuf[((weapon*)s)->parentitem].misc3 : ((weapon*)s)->power) *zc_hp_per_heart(),
                                                   true, q30_hdir, q30_iframes, 1, s->getUID());

                if(q30_hit < 0 && !q30_invincible(false))
                {
                    int ringpow = ringpower(((((weapon*)s)->parentitem>-1 ? itemsbuf[((weapon*)s)->parentitem].misc3 : ((weapon*)s)->power) *zc_hp_per_heart()));
                    game->set_life(zc_min(game->get_maxlife(), zc_max(game->get_life()-ringpow,0)));
                }
                
                if(q30_hit != 0)    // 0: a script nullified the hit
                {
                if(!q30_version_rule(356))      // (qr_BROKENHITBY: Hero->HitBy[] misses his own weapons)
                    q30_hero_hit(2, i, s);

                if(q30_hit_nokb)    // (2.55/3.0)
                    return;

                hitdir = q30_hdir;

                if (action != rafting && action != freeze)
                {
                    if (action == swimming || hopclk == 0xFF || q30_is_side_swim())
                        action = swimhit;
                    else
                        action = gothit;
                }

                if(charging > 0 || spins > 0 || attack == wSword || attack == wHammer)
                {
                    spins = charging = attackclk = 0;
                    attack=none;
                    tapping = false;
                }

                hclk=q30_iframes;
                sfx(q30_hero_hurt_sfx(),pan(int(x)));
                return;
                }
            }
        }

        if(hclk==0 && s->id==wWind && s->hit(x+7,y+7-q30_fz(),z,2,2,1) && !fairyclk)
        {
            if(q30_active())    // (upstream: scripts see it as a hit without damage)
            {
                const long wind = s->getUID();
                int q30_hdir = s->dir, q30_iframes = 0;
                const int seen = q30_hit_events(0, false, q30_hdir, q30_iframes, 1, wind);

                if(seen == 0)
                    return;

                if(seen > 0)
                {
                    i = q30_sprite_index(Lwpns, i, wind);   // (a script may have moved or removed it)
                    s = i >= 0 ? Lwpns.spr(i) : NULL;
                }

                q30_active_wind = wind;
                dir = q30_hdir;

                if(s)
                    s->dir = q30_hdir;
            }
            else
                dir = s->dir;

            reset_hookshot();
            xofs=1000;
            action=inwind;
            spins = charging = attackclk = 0;
            
            // In case Link used two whistles in a row, summoning two whirlwinds,
            // check which whistle's whirlwind picked him up so the correct
            // warp ring will be used
            int whistle=s ? ((weapon*)s)->parentitem : -1;
            
            if(whistle>-1 && itemsbuf[whistle].family==itype_whistle)
                whistleitem=whistle;
                
            return;
        }
    }
    
    if(action==rafting || action==freeze ||
            action==casting || action==drowning || superman || !(scriptcoldet&1))
        return;
        
    // 2.55/3.0 (upstream's checkhit): every enemy Link touches, the harmless and stunned ones too: he may
    // stomp on several, and the first that hurts him is the last looked at
    if(q30_active())
    {
        const int o = (diagonalMovement||q30_no_gridlock()) ? 4 : 7, sz = o == 4 ? 8 : 2;

        for(int i = 0; i < guys.Count(); ++i)
            if(guys.spr(i)->hit(x+o,y+o-q30_fz(),z,sz,sz,hzsz) && hitlink(i))
                return;

        if(superman || !(scriptcoldet&1) || q30_pit_falling())
            return;
    }

    int hit2 = q30_active() ? -1 : (diagonalMovement||q30_no_gridlock())?GuyHit(x+4,y+4-q30_fz(),z,8,8,hzsz):GuyHit(x+7,y+7-q30_fz(),z,2,2,hzsz);
    
    if(hit2!=-1)
    {
        hitlink(hit2);
        return;
    }

    hit2 = LwpnHit();

    if(hit2!=-1)
    {
        int q30_hdir = Lwpns.spr(hit2)->hitdir(x,y,16,16,dir), q30_iframes = 48;
        const long q30_hit_uid = Lwpns.spr(hit2)->getUID();
        const int q30_hit = q30_hit_events(lwpn_dp(hit2), true, q30_hdir, q30_iframes, 1, Lwpns.spr(hit2)->getUID());

        if(q30_hit == 0)    // a script nullified the hit
            return;

        if(q30_hit > 0)
            hit2 = q30_sprite_index(Lwpns, hit2, q30_hit_uid);  // a script that saw the hit may have moved it

        if(hit2 < 0)
        {
            if(q30_hit_nokb)
                return;

            // the weapon was removed by the script that saw the hit: the hit itself stands
            hitdir = q30_hdir;
            action = (action==swimming || hopclk==0xFF || q30_is_side_swim()) ? swimhit : gothit;
            hclk = q30_iframes;
            q30_lift_on_hit();
            sfx(q30_hero_hurt_sfx(),pan(int(x)));
            return;
        }

        if(!q30_hit_safe)
            q30_hero_hit(2, hit2, Lwpns.spr(hit2));

        if(q30_hit < 0 && !q30_invincible(false))
        {
            int ringpow = ringpower(lwpn_dp(hit2));
            game->set_life(zc_max(game->get_life()-ringpow,0));
        }
        
        if(!q30_hit_nokb)
            hitdir = q30_hdir;

        ((weapon*)Lwpns.spr(hit2))->q30_hit_pierce(true);  // (2.53: onhit)

        if(q30_hit_nokb)    // (2.55/3.0)
            return;
        
        if(action==swimming || hopclk==0xFF || q30_is_side_swim())
            action=swimhit;
        else
            action=gothit;
            
        hclk=q30_iframes;
        q30_lift_on_hit();
        
        if(charging > 0 || spins > 0 || attack == wSword || attack == wHammer)
        {
            spins = charging = attackclk = 0;
            attack=none;
            tapping = false;
        }
        
        sfx(q30_hero_hurt_sfx(),pan(int(x)));
        return;
    }
    
    hit2 = EwpnHit();

    if(hit2!=-1)
    {
        int q30_hdir = Ewpns.spr(hit2)->hitdir(x,y,16,16,dir), q30_iframes = 48;
        const long q30_hit_uid = Ewpns.spr(hit2)->getUID();
        const int q30_hit = q30_hit_events(ewpn_dp(hit2), true, q30_hdir, q30_iframes, 2, Ewpns.spr(hit2)->getUID());

        if(q30_hit == 0)    // a script nullified the hit
            return;

        if(q30_hit > 0)
            hit2 = q30_sprite_index(Ewpns, hit2, q30_hit_uid);  // a script that saw the hit may have moved it

        if(hit2 < 0)
        {
            if(q30_hit_nokb)
                return;

            // the weapon was removed by the script that saw the hit: the hit itself stands
            hitdir = q30_hdir;
            action = (action==swimming || hopclk==0xFF || q30_is_side_swim()) ? swimhit : gothit;
            hclk = q30_iframes;
            q30_lift_on_hit();
            sfx(q30_hero_hurt_sfx(),pan(int(x)));
            return;
        }

        if(!q30_hit_safe)
            q30_hero_hit(1, hit2, Ewpns.spr(hit2));

        if(q30_hit < 0 && !q30_invincible(false))
        {
            int ringpow = ringpower(ewpn_dp(hit2));
            game->set_life(zc_max(game->get_life()-ringpow,0));
        }
        
        if(!q30_hit_nokb)
            hitdir = q30_hdir;

        ((weapon*)Ewpns.spr(hit2))->q30_hit_pierce(true);  // (2.53: onhit)

        if(q30_hit_nokb)    // (2.55/3.0)
            return;
        
        if(action==swimming || hopclk==0xFF || q30_is_side_swim())
            action=swimhit;
        else
            action=gothit;
            
        hclk=q30_iframes;
        q30_lift_on_hit();
        
        if(charging > 0 || spins > 0 || attack == wSword || attack == wHammer)
        {
            spins = charging = attackclk = 0;
            attack=none;
            tapping = false;
        }
        
        sfx(q30_hero_hurt_sfx(),pan(int(x)));
        return;
    }
    
    // The rest of this method deals with damage combos, which can be jumped over.
    if(q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) return;
    
    int dx1 = (int)x+8-(tmpscr->csensitive);
    int dx2 = (int)x+8+(tmpscr->csensitive-1);
    int dy1 = (int)y+(bigHitbox?8:12)-(bigHitbox?tmpscr->csensitive:(tmpscr->csensitive+1)/2);
    int dy2 = (int)y+(bigHitbox?8:12)+(bigHitbox?tmpscr->csensitive-1:((tmpscr->csensitive+1)/2)-1);
    
    for(int i=get_bit(quest_rules, qr_DMGCOMBOLAYERFIX) ? 1 : -1; i>=-1; i--)  // Layers 0, 1 and 2!!
        (void)checkdamagecombos(dx1,dx2,dy1,dy2,i);
}

bool LinkClass::checkdamagecombos(int dx, int dy)
{
    return checkdamagecombos(dx,dx,dy,dy);
}

// 2.55/3.0: the combo at a point of a layer (-1: the screen) if it can hurt Link there, else -1. Upstream
// only counts it under its effect squares and where no bridge covers it.
static int q30_damage_at(int cx, int cy, void *l)
{
    const int lyr = *(int *)l;
    const int cid = lyr > -1 ? MAPCOMBO2(lyr, cx, cy) : MAPCOMBO(cx, cy);
    const Q30Combo *c = q30_combo(cid);
    const int b = ((cx & 8) ? 4 : 1) << ((cy & 8) ? 1 : 0);

    if((c && !((c->walk >> 4) & b)) || q30_has_bridge_above(cx, cy, 0))
        return -1;

    return cid;
}

// 2.55/3.0: a warp, step or secret trigger combo's own sound (attribute 8), 0 for none
static int q30_warp_sfx(int cid)
{
    const Q30Combo *c = q30_combo(cid);
    return c ? (int)(c->attributes[8] / 10000) : 0;
}

// 2.55/3.0: whether a step combo gives way under Link: it may need an item (attribute 9) or the heavy
// boots (flag 1). Plays its sound if so.
static bool q30_step_on(int cid, int px)
{
    const Q30Combo *c = q30_combo(cid);

    if(!c)
        return true;

    const int req = (int)(c->attributes[9] / 10000);

    if((req > 0 && req < q30_items_end() && !game->get_item(req)) || ((c->usrflags & 0x1) && !q30_heavy_boots()))
        return false;

    if(q30_warp_sfx(cid) > 0)
        sfx(q30_warp_sfx(cid), pan(px));

    return true;
}

// 2.55/3.0 (upstream's checkspecial2): Link doesn't touch the screen's combo at a point a bridge covers
// (unless qr_OLD_BRIDGE_COMBO_COVER)
static bool q30_bridge_covered(int px, int py)
{
    return q30_active() && !q30_cut_old_bridges() && q30_has_bridge_above(px, py, 0);
}

// ... nor what a combo only triggers use would do. The combos at checkspecial2's corners (an FFC
// before the screen's), with the types of those he doesn't touch cleared.
static void q30_special_corners(int *types, int *cids, int x1, int x2, int y1, int y2)
{
    if(!q30_active())
        return;

    for(int i=0; i<4; i++)
    {
        const int px = i<2 ? x1 : x2, py = (i&1) ? y2 : y1, ff = MAPFFCOMBO(px,py);
        cids[i] = ff ? ff : MAPCOMBO(px,py);

        if(q30_only_gentrig(cids[i]) || (!ff && q30_bridge_covered(px,py)))
        {
            types[i] = cNONE;
            cids[i] = -1;
        }
    }
}

// 2.55/3.0: how much a damage combo changes Link's life: its class's amount, or with flag 1 attribute 0's.
// kb: set for one that knocks him back (flag 2: it doesn't).
static int q30_damage_amount(int cid, bool &kb)
{
    const Q30Combo *c = cid < 0 ? NULL : q30_combo(cid);
    const int amount = cid < 0 ? 0 : combo_class_buf[combobuf[cid].type].modify_hp_amount;

    if(!amount || (c && c->only_gentrig))
        return 0;

    if(!c || !(c->usrflags & 0x2))
        kb = true;

    return c && (c->usrflags & 0x1) ? -(int)(c->attributes[0] / 10000) : amount;
}

bool LinkClass::checkdamagecombos(int dx1, int dx2, int dy1, int dy2, int layer, bool solid, bool do_health_check) //layer = -1, solid = false (without do_health_check: only whether it would hurt)
{
    if(hclk || superman)
        return false;
        
    int hp_mod[4];
    const int q30_px[4] = { dx1, dx1, dx2, dx2 }, q30_py[4] = { dy1, dy2, dy1, dy2 };
    int q30_cids[4] = { 0, 0, 0, 0 }, q30_best = 0;     // 2.55/3.0: the combos there, and the one that hurts most
    bool q30_kb = !q30_active();
    // the combo on the layer at a point (a 3.0 scrolling region: past the screen's edge, the region's screen there)
    auto q30_cmb = [](int cx, int cy, void *l) -> int { const int lyr = *(int *)l; return lyr>-1?MAPCOMBO2(lyr,cx,cy):MAPCOMBO(cx,cy); };
    
    hp_mod[0]=combo_class_buf[combobuf[q30_region_at(dx1,dy1,q30_cmb,&layer)].type].modify_hp_amount;
    hp_mod[1]=combo_class_buf[combobuf[q30_region_at(dx1,dy2,q30_cmb,&layer)].type].modify_hp_amount;
    hp_mod[2]=combo_class_buf[combobuf[q30_region_at(dx2,dy1,q30_cmb,&layer)].type].modify_hp_amount;
    hp_mod[3]=combo_class_buf[combobuf[q30_region_at(dx2,dy2,q30_cmb,&layer)].type].modify_hp_amount;
    
    if(q30_active())
    {
        // (upstream's _effectflag leaves out the last 7 pixels of the screen with 2.53's walk)
        const int edge = (q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) || get_bit(quest_rules, qr_LTTPWALK)) ? 0 : 7;
        const int maxx = q30_region_width() - q30_region_offset_x() - edge, maxy = q30_region_height() - q30_region_offset_y() - edge;

        for(int i=0; i<4; i++)
        {
            q30_cids[i] = (q30_px[i] < maxx && q30_py[i] < maxy) ? q30_region_at(q30_px[i],q30_py[i],q30_damage_at,&layer) : -1;
            hp_mod[i] = q30_damage_amount(q30_cids[i], q30_kb);
        }
    }

    int hp_modtotal=0;
    
    for(int i=0; i<4; i++)
    {
        if(get_bit(quest_rules,qr_DMGCOMBOPRI))
        {
            if(hp_modtotal >= 0)
                hp_modtotal = zc_min(hp_modtotal, hp_mod[i]);
            else if(hp_mod[i] < 0)
                hp_modtotal = zc_max(hp_modtotal, hp_mod[i]);
        }
        else
            hp_modtotal = zc_min(hp_modtotal, hp_mod[i]);
    }
    
    for(int i=3; i>=0; i--)
        if(hp_mod[i] == hp_modtotal)
            q30_best = q30_cids[i];
    
    hp_mod[0]=combo_class_buf[combobuf[MAPFFCOMBO(dx1,dy1)].type].modify_hp_amount;
    hp_mod[1]=combo_class_buf[combobuf[MAPFFCOMBO(dx1,dy2)].type].modify_hp_amount;
    hp_mod[2]=combo_class_buf[combobuf[MAPFFCOMBO(dx2,dy1)].type].modify_hp_amount;
    hp_mod[3]=combo_class_buf[combobuf[MAPFFCOMBO(dx2,dy2)].type].modify_hp_amount;

    if(q30_active())
        for(int i=0; i<4; i++)
        {
            q30_cids[i] = MAPFFCOMBO(q30_px[i],q30_py[i]);
            hp_mod[i] = q30_damage_amount(q30_cids[i], q30_kb);
        }

    int hp_modtotalffc = 0;
    
    for(int i=0; i<4; i++)
    {
        if(get_bit(quest_rules,qr_DMGCOMBOPRI))
        {
            if(hp_modtotalffc >= 0)
                hp_modtotalffc = zc_min(hp_modtotalffc, hp_mod[i]);
            else if(hp_mod[i] < 0)
                hp_modtotalffc = zc_max(hp_modtotalffc, hp_mod[i]);
        }
        else
            hp_modtotalffc = zc_min(hp_modtotalffc, hp_mod[i]);
    }
    
    int hp_modmin = zc_min(hp_modtotal, hp_modtotalffc);
    
    if(hp_modtotalffc < hp_modtotal)
        for(int i=3; i>=0; i--)
            if(hp_mod[i] == hp_modtotalffc)
                q30_best = q30_cids[i];
    
    bool global_ring = (get_bit(quest_rules,qr_RINGAFFECTDAMAGE) != 0);
    bool current_ring = ((tmpscr->flags6&fTOGGLERINGDAMAGE) != 0);
    
    int itemid = current_item_id(itype_boots);
    
    bool bootsnosolid = itemid >= 0 && 0 != (itemsbuf[itemid].flags & ITEM_FLAG1);

    // 2.55/3.0: whether the ring and the Peril Ring help here are their own flag 1 (the screen's
    // flag turns both around)
    bool q30_ring = global_ring != current_ring, q30_peril = q30_ring;

    if(q30_active())
    {
        q30_ring = ((q30_item_data(current_item_id(itype_ring)).flags & ITEM_FLAG1) != 0) != current_ring;
        q30_peril = ((q30_item_data(current_item_id(itype_perilring)).flags & ITEM_FLAG1) != 0) != current_ring;
    }
    
    if(hp_modmin<0)
    {
        // (2.55/3.0: boots with flag 3 don't protect him, nor does any item a bunny can't use)
        if((itemid<0) || (tmpscr->flags5&fDAMAGEWITHBOOTS) || (4<<current_item_power(itype_boots)<(abs(hp_modmin))) || (solid && bootsnosolid)
           || (q30_active() && (q30_item_flag(itemid, ITEM_FLAG3) || !q30_bunny_allows(itemid))) || !checkmagiccost(itemid))
        {
            if(!do_health_check)
                return true;

            int q30_hdir = q30_kb ? dir^1 : -1, q30_iframes = 48;   // (-1: no knockback)
            const int q30_hit = q30_hit_events(-hp_modmin, q30_ring, q30_hdir, q30_iframes, 4, q30_best, q30_peril ? 1 : 0);

            if(q30_hit == 0)    // a script nullified the hit
                return false;

            if(q30_hit < 0 && !q30_invincible(false))
            {
                int ringpow = ringpower(-hp_modmin, !q30_peril, !q30_ring);
                game->set_life(zc_max(game->get_life()-((q30_active() || global_ring!=current_ring) ? ringpow:-hp_modmin),0));
            }

            if(q30_hit_nokb)    // (2.55/3.0)
                return true;
            
            hitdir = q30_hdir;
            
            if (action != rafting && action != freeze)
            {
                if (action == swimming || hopclk == 0xFF || q30_is_side_swim())
                    action = swimhit;
                else
                    action = gothit;
            }
                
                
            hclk=q30_iframes;
            
            if(charging > 0 || spins > 0 || attack == wSword || attack == wHammer)
            {
                spins = charging = attackclk = 0;
                attack=none;
                tapping = false;
            }
            
            sfx(q30_hero_hurt_sfx(),pan(int(x)));
            return true;
        }
        else if(do_health_check) paymagiccost(itemid); // Boots are successful
    }
    
    return false;
}

// 2.55/3.0: upstream's doHit: Link's hit action, invincibility and sound (hdir -1: no knockback)
void LinkClass::q30_do_hit(int hdir, int iframes)
{
    hitdir = hdir;

    if(action != rafting && action != freeze)
        action = (action == swimming || hopclk == 0xFF || q30_is_side_swim()) ? swimhit : gothit;

    hclk = iframes;
    q30_lift_on_hit();

    if(charging > 0 || spins > 0 || attack == wSword || attack == wHammer)
    {
        spins = charging = attackclk = 0;
        attack = none;
        tapping = false;
    }

    sfx(q30_hero_hurt_sfx(), pan(int(x)));
}

// 2.55/3.0: upstream's trigger_damage_combo: a damage combo that a trigger set off hurts Link wherever he
// is, with his boots, rings and the hit events as when he stands on it, but never knocks him back
bool LinkClass::q30_trigger_damage(int cid)
{
    const Q30Combo *c = q30_combo(cid);

    if(!c || hclk || superman || q30_pit_falling())
        return false;

    const int hurt = (c->usrflags & 0x1) ? (int)(c->attributes[0] / 10000) : -combo_class_buf[combobuf[cid].type].modify_hp_amount;

    if(hurt <= 0)
        return false;

    const int itemid = current_item_id(itype_boots);

    if(itemid >= 0 && !q30_item_flag(itemid, ITEM_FLAG3) && !(tmpscr->flags5&fDAMAGEWITHBOOTS) && (4<<itemsbuf[itemid].power) >= hurt
       && !((c->walk & 0xF) && (itemsbuf[itemid].flags & ITEM_FLAG1)) && q30_bunny_allows(itemid) && checkmagiccost(itemid))
    {
        paymagiccost(itemid);   // (the boots protected him)
        return false;
    }

    const bool turned = (tmpscr->flags6&fTOGGLERINGDAMAGE) != 0;
    const bool ring = q30_item_flag(current_item_id(itype_ring), ITEM_FLAG1) != turned;
    const bool peril = q30_item_flag(current_item_id(itype_perilring), ITEM_FLAG1) != turned;
    int hdir = -1, iframes = 48;
    const int hit = q30_hit_events(hurt, ring, hdir, iframes, 4, cid, peril ? 1 : 0);

    if(hit == 0)    // a script nullified the hit
        return false;

    if(hit < 0 && !q30_invincible(false))
        game->set_life(zc_max(game->get_life()-ringpower(hurt, !peril, !ring),0));

    if(!q30_hit_nokb)
        q30_do_hit(hdir, iframes);

    return true;
}

// 2.55/3.0: a step effect combo that hurts Link itself, with no weapon (upstream's trigger_stepfx)
void LinkClass::q30_step_damage(int dmg)
{
    if(action == rafting || action == freeze || hclk)
        return;

    game->set_life(zc_max(game->get_life()-ringpower(dmg),0));
    q30_do_hit(-1, 48);
}

// (2.55/3.0, upstream's hithero: whether the enemy hurt him, and no other needs a look this frame)
bool LinkClass::hitlink(int hit2)
{
    enemy *const e30 = (enemy*)guys.spr(hit2);
    const bool harmless = q30_active() && ((e30->flags & Q30_GUY_NO_CONTACT) || e30->stunclk || e30->q30_frozenclock
                                           || (get_bit(quest_rules, qr_SAFEENEMYFADE) && e30->fading == fade_flicker)
                                           || (e30->d->family == eeGUY && !e30->dmisc1));

//printf("Stomp check: %d <= 12, %d < %d\n", int((y+16)-(((enemy*)guys.spr(hit2))->y)), (int)falling_oldy, (int)y);
    // (2.55/3.0: the boots' own cost)
    const int q30_stomp = q30_active() ? current_item_id(itype_stompboots) : -1;

    if((q30_active() ? q30_stomp > -1 : current_item(itype_stompboots) && checkmagiccost(current_item(itype_stompboots))) && (stomping ||
            (z + q30_fz() > e30->z + e30->q30_fz()) ||
            ((isSideview() && (y+16)-(((enemy*)guys.spr(hit2))->y)<=14) && falling_oldy<y)))
    {
        int itemid = q30_active() ? q30_stomp : current_item_id(itype_stompboots);
        paymagiccost(itemid);
        hit_enemy(hit2,wStomp,itemsbuf[itemid].power*zc_hero_dmgmult(),x,y,0,itemid);

        if(q30_active() && (itemsbuf[itemid].flags & ITEM_FLAG1))   // 2.55/3.0: boots with flag 1 bounce him up
            fall = -itemsbuf[itemid].misc1;
        
        if(itemsbuf[itemid].flags & ITEM_DOWNGRADE)
            game->set_item(itemid,false);
            
        // Stomp Boots script
        if(itemsbuf[itemid].script != 0 && !q30_item_script_busy(itemid))
        {
            q30_use_item_script(itemid);
        }
        
        return false;
    }
    else if(superman || !(scriptcoldet&1))
        return true;
    else if(harmless)
        return false;

    int q30_hdir = guys.spr(hit2)->hitdir(x,y,16,16,dir), q30_iframes = 48;
    const long q30_hit_uid = guys.spr(hit2)->getUID();
    const int q30_hit = q30_hit_events(enemy_dp(hit2), true, q30_hdir, q30_iframes, 0, q30_hit_uid);

    if(q30_hit == 0)    // a script nullified the hit
        return false;

    if(!q30_hit_safe)
        q30_hero_hit(0, hit2, e30);

    if(q30_hit < 0 && !q30_invincible(false))
    {
        int ringpow = ringpower(enemy_dp(hit2));
        game->set_life(zc_max(game->get_life()-ringpow,0));
    }
    
    if(!q30_hit_nokb)
    {
    hitdir = q30_hdir;
    
    if(action==swimming || hopclk==0xFF || q30_is_side_swim())
        action=swimhit;
    else
        action=gothit;
        
    hclk=q30_iframes;
    q30_lift_on_hit();
    sfx(q30_hero_hurt_sfx(),pan(int(x)));
    }

    if(q30_hit > 0 && (hit2 = q30_sprite_index(guys, hit2, q30_hit_uid)) < 0)
        return true;    // a script that saw the hit removed the enemy
    
    if(!q30_hit_nokb && (charging > 0 || spins > 0 || attack == wSword || attack == wHammer))
    {
        spins = charging = attackclk = 0;
        attack=none;
        tapping = false;
    }
    
    enemy_scored(hit2);
    int dm7 = ((enemy*)guys.spr(hit2))->dmisc7;
    int dm8 = ((enemy*)guys.spr(hit2))->dmisc8;
    
    switch(((enemy*)guys.spr(hit2))->family)
    {
    case eeWALLM:
        if(((enemy*)guys.spr(hit2))->hp>0)
        {
            GrabLink(hit2);
            inwallm=true;
            action=none;
        }
        
        break;
        
        //case eBUBBLEST:
        //case eeBUBBLE:
    case eeWALK:
    {
        int itemid = current_item_id(itype_whispring);
        //I can only assume these are supposed to be int, not bool ~pkmnfrk
        int sworddivisor = ((itemid>-1 && itemsbuf[itemid].misc1 & 1) ? itemsbuf[itemid].power : 1);
        int itemdivisor = ((itemid>-1 && itemsbuf[itemid].misc1 & 2) ? itemsbuf[itemid].power : 1);

        if(q30_active())    // (2.55/3.0: the shield too, upstream's e8tSHIELD)
            q30_bubble_shield_jinx(((enemy*)guys.spr(hit2))->id & 0xFFF, dm7, (itemid>-1 && (itemsbuf[itemid].misc1 & 4)) ? itemsbuf[itemid].power : 1,
                                   itemid>-1 && (itemsbuf[itemid].flags & ITEM_FLAG1));
        
        switch(dm7)
        {
        case e7tTEMPJINX:
            if(dm8==0 || dm8==2)
                if(swordclk>=0 && !(sworddivisor==0))
                    swordclk=150;
                    
            if(dm8==1 || dm8==2)
                if(itemclk>=0 && !(itemdivisor==0))
                    itemclk=150;
                    
            break;
            
        case e7tPERMJINX:
            if(dm8==0 || dm8==2)
                if(sworddivisor) swordclk=(itemid >-1 && itemsbuf[itemid].flags & ITEM_FLAG1)? int(150/sworddivisor) : -1;
                
            if(dm8==1 || dm8==2)
                if(itemdivisor) itemclk=(itemid >-1 && itemsbuf[itemid].flags & ITEM_FLAG1)? int(150/itemdivisor) : -1;
                
            break;
            
        case e7tUNJINX:
            if(dm8==0 || dm8==2)
                swordclk=0;
                
            if(dm8==1 || dm8==2)
                itemclk=0;
                
            break;
            
        case e7tTAKEMAGIC:
            game->change_dmagic(-dm8*game->get_magicdrainrate());
            break;
            
        case e7tTAKERUPEES:
            game->change_drupy(-dm8);
            break;
            
        case e7tDRUNK:
            drunkclk += dm8;
            break;
        }
        
        if(dm7 >= e7tEATITEMS)
        {
            EatLink(hit2);
            inlikelike=(dm7 == e7tEATHURT ? 2:1);
            action=none;
        }
    }
    }

    return true;
}

void LinkClass::addsparkle(int wpn)
{
    weapon *w = (weapon*)Lwpns.spr(wpn);
    int itemid = w->parentitem;
    
    if(itemid<0)
        return;
        
    int itemtype = itemsbuf[itemid].family;
    
    if(itemtype!=itype_cbyrna && frame%4)
        return;
        
    int wpn2 = (itemtype==itype_cbyrna) ? itemsbuf[itemid].wpn4 : itemsbuf[itemid].wpn2;
    int wpn3 = (itemtype==itype_cbyrna) ? itemsbuf[itemid].wpn5 : itemsbuf[itemid].wpn3;
    // Either one (wpn2) or the other (wpn3). If both are present, randomise.
    int sparkle_type = (!wpn2 ? (!wpn3 ? 0 : wpn3) : (!wpn3 ? wpn2 : (zc_game_rand()&1 ? wpn2 : wpn3)));
    int direction=w->dir;
    
    if(sparkle_type)
    {
        int h=0;
        int v=0;
        
        if(w->dir==right||w->dir==r_up||w->dir==r_down)
        {
            h=-1;
        }
        
        if(w->dir==left||w->dir==l_up||w->dir==l_down)
        {
            h=1;
        }
        
        if(w->dir==down||w->dir==l_down||w->dir==r_down)
        {
            v=-1;
        }
        
        if(w->dir==up||w->dir==l_up||w->dir==r_up)
        {
            v=1;
        }
        
        // Damaging boomerang sparkle?
        if(wpn3 && itemtype==itype_brang && !emulation_patches[emuNOFLIPFIRETRAIL])
        {
            // If the boomerang just bounced, flip the sparkle direction so it doesn't hit
            // whatever it just bounced off of if it's shielded from that direction.
            if(w->misc==1 && w->clk2>256 && w->clk2<272)
                direction=(q30_active() && (direction < 0 || direction > 7)) ? -1 : oppositeDir[direction];    // (2.55/3.0: as upstream 2.55.18)
        }

        if(itemtype==itype_brang && q30_quest_rule(279))    // qr_WRONG_BRANG_TRAIL_DIR
            direction = 0;
        
        if(q30_active())    // 2.55/3.0 (upstream's addsparkle): the x offset is drawn before the y one
        {
            const int sx = itemtype==itype_cbyrna ? 2 : zc_game_rand()%4;
            const int sy = itemtype==itype_cbyrna ? 2 : zc_game_rand()%4;
            Lwpns.add(new weapon((fix)(w->x+sx+(h*4)), (fix)(w->y+sy+(v*4)-w->q30_fz()),
                                 w->z,sparkle_type==wpn3 ? wFSparkle : wSSparkle,sparkle_type,0,direction,itemid,getUID()));
        }
        else
        Lwpns.add(new weapon((fix)(w->x+(itemtype==itype_cbyrna ? 2 : zc_game_rand()%4)+(h*4)),
                             (fix)(w->y+(itemtype==itype_cbyrna ? 2 : zc_game_rand()%4)+(v*4)-w->q30_fz()),
                             w->z,sparkle_type==wpn3 ? wFSparkle : wSSparkle,sparkle_type,0,direction,itemid,getUID()));
    }
}

// For wPhantoms
void LinkClass::addsparkle2(int type1, int type2)
{
    if(frame%4) return;
    
    int arrow = -1;
    
    for(int i=0; i<Lwpns.Count(); i++)
    {
        weapon *w = (weapon*)Lwpns.spr(i);
        
        if(w->id == wPhantom && w->type == type1)
        {
            arrow = i;
            break;
        }
    }
    
    if(arrow==-1)
    {
        return;
    }
    
    if(q30_active())    // 2.55/3.0 (upstream's addsparkle2): the x offset is drawn before the y one
    {
        const int sx = zc_game_rand()%7;
        const int sy = zc_game_rand()%7;
        Lwpns.add(new weapon((fix)((Lwpns.spr(arrow)->x-3)+sx), (fix)((Lwpns.spr(arrow)->y-3)+sy-Lwpns.spr(arrow)->q30_fz()),
                             Lwpns.spr(arrow)->z, wPhantom, type2,0,0,((weapon*)Lwpns.spr(arrow))->parentitem,-1));
    }
    else
    Lwpns.add(new weapon((fix)((Lwpns.spr(arrow)->x-3)+(zc_game_rand()%7)),
                         (fix)((Lwpns.spr(arrow)->y-3)+(zc_game_rand()%7)-Lwpns.spr(arrow)->q30_fz()),
                         Lwpns.spr(arrow)->z, wPhantom, type2,0,0,((weapon*)Lwpns.spr(arrow))->parentitem,-1));
}

//cleans up decorations that exit the bounds of the screen for a long time, to prevebt them wrapping around.
void LinkClass::PhantomsCleanup()
{
	if(Lwpns.idCount(wPhantom))
	{
		for(int i=0; i<Lwpns.Count(); i++)
		{
			weapon *w = ((weapon *)Lwpns.spr(i));
			if ( w->id == wPhantom )
			{
				if ( w->x < -10000 || w->y > 10000 || w->x < -10000 || w->y > 10000 )
				{
					Lwpns.remove(w);
				}				
			}
		}	
	}
}

// returns true when game over
bool LinkClass::animate(int)
{
    int lsave=0;

    struct NoControl    // (3.0: his buttons read as up while he walks by himself)
    {
        NoControl() { q30_in_animate = true; q30_no_control = q30_aw_on; }
        ~NoControl() { q30_in_animate = q30_no_control = false; }
    } no_control;

    // 3.0 scrolling region: once Link's centre is past a border inside it (checkscroll saw it last
    // frame), he goes on to that screen now, at the start of the frame, as upstream's hero screen
    // changes (HeroClass::animate's update_current_screen)
    if(q30_region_on() && !q30_maze_active())   // (in a maze he stays on its screen until he is out)
    {
        int ndx, ndy;

        if(q30_region_crossed(int(x), int(y), &ndx, &ndy) >= 0)
            q30_region_handoff(ndx, ndy);
    }

    // (2.55/3.0: a frame out of damaging liquid starts its delay over, upstream's animate)
    if(q30_on_passive_dmg)
        q30_on_passive_dmg = false;
    else if(q30_dot_clk)
        q30_dot_clk = 0;

    q30_slopes_begin();

    if(q30_ss && !q30_is_side_swim())   // (2.55/3.0 sideview swimming, left some other way)
        q30_ss = false;

    if(do_cheat_goto)
    {
        didpit=true;
        pitx=x;
        pity=y;
        dowarp(3,0);
        do_cheat_goto=false;
        return false;
    }
    
    if(do_cheat_light)
    {
        naturaldark = !naturaldark;
        lighting(false, false);
        do_cheat_light = false;
    }
    
    if(action!=climbcovertop&&action!=climbcoverbottom)
    {
        climb_cover_x=-1000;
        climb_cover_y=-1000;
    }
    
    if(q30_active())
    {
        // 2.55/3.0: the grass as upstream finds it; the sprite comes from that grass combo
        const int gc = q30_hz()<=8 ? q30_tall_grass(int(x), int(y)) : 0;
        const Q30Combo *gq = gc ? q30_combo(gc) : NULL;

        if(gc && decorations.idCount(dTALLGRASS)==0)
            decorations.add(new dTallGrass(x, y, dTALLGRASS, 0, gq ? int(gq->attributes[8 + 6] / 10000) : 0));

        if(gq && action==walking)
            q30_sfx_no_repeat(int(gq->attributes[11] / 10000), int(x));
    }
    else if(isGrassType(COMBOTYPE(x,y+15)) && isGrassType(COMBOTYPE(x+15,y+15))&& q30_hz()<=8)
    {
        if(decorations.idCount(dTALLGRASS)==0)
        {
            decorations.add(new dTallGrass(x, y, dTALLGRASS, 0, q30_deco_sprite(x+8, y+15, true)));
        }
    }
    
    if(q30_quest_rule(Q30_QR_SHALLOW_SENSITIVE))
    {
        // 2.55/3.0 (qr_SHALLOW_SENSITIVE): ripples wherever Link stands in water, shallow or deep
        // (upstream: FFCs over the water count, and the water at Link's middle is asked only
        // where the FFC or screen combo there is not combo 0; q30_ripple_water)
        if(q30_hz()==0 && action!=swimming && action!=isdiving && action!=drowning && action!=rafting && action!=inwind && !q30_is_side_swim()
           && !(ladderx+laddery) && !pull_link && !toogam
           && q30_ripple_corner(x+11,y+15) && q30_ripple_corner(x+4,y+15) && q30_ripple_corner(x+11,y+9) && q30_ripple_corner(x+4,y+9))
        {
            const int waterid = q30_ripple_water(int(x)+7, int(y)+12);
            const Q30Combo *wc = waterid ? q30_combo(waterid) : NULL;

            if(waterid && decorations.idCount(dRIPPLES)==0)
                decorations.add(new dRipples(x, y, dRIPPLES, 0, wc ? int(wc->attributes[8 + 6] / 10000) : 0));   // (the water's own sprite, as upstream)

            if(waterid)
                q30_water_passive_damage(waterid, int(x)+7, int(y)+12, 1);

            if(wc && action==walking)     // (shallow water's wading sound with qr_OLD_SHALLOW_SFX is another attribute)
                q30_sfx_no_repeat(int(wc->attributes[wc->type == cSHALLOWWATER && q30_version_rule(401) ? 8 : 13] / 10000), int(x));
        }
    }
    // (2.55/3.0: a whirlwind carries Link above it, upstream's 558779cf9)
    else if((COMBOTYPE(x,y+15)==cSHALLOWWATER)&&(COMBOTYPE(x+15,y+15)==cSHALLOWWATER) && q30_hz()==0 && !(q30_active() && action==inwind))
    {
        if(decorations.idCount(dRIPPLES)==0)
        {
            decorations.add(new dRipples(x, y, dRIPPLES, 0, q30_deco_sprite(x+7, y+15, false)));
        }

        if(q30_active())    // (the FFC or screen combo at x+7.5 rounded, y+15, as upstream)
        {
            const double wx = double(x) + 7.5;
            const int tx = vbound(int(wx < 0 ? ceil(wx - 0.5) : floor(wx + 0.5)), 0, 255);
            const int ty = vbound(int(double(y) < 0 ? ceil(double(y) - 0.5) : floor(double(y) + 0.5)) + 15, 0, 175);
            const int ffc = q30_ffc_index_at(tx, ty);
            const int wid = ffc >= 0 ? int(tmpscr->ffdata[ffc]) : MAPCOMBO(tx, ty);
            q30_water_passive_damage(wid, tx, ty, 2);

            if(const Q30Combo *wc = action==walking ? q30_combo(wid) : NULL)
                q30_sfx_no_repeat(int(wc->attributes[8] / 10000), int(x));
        }
    }

    // 2.55/3.0: the sounds and sprites of the combos he walks or stands on
    if(q30_active() && q30_hz()==0)
        q30_stand_effects(action==walking, isSideview() && !toogam);
    
    if(stomping)
        stomping = false;
        
    q30_check_sv_ladder();      // 2.55/3.0: off a sideview ladder he can no longer hold

    if(q30_active())
        q30_jump_frame();       // ... and a Roc's Feather's air jumps, coyote time and held button

    q30_grav_boots_id = -1;     // (3.0's Gravity Boots: looked for anew each frame)
    const int q30_fall_before = fall;
    const int herograv = q30_hero_gravity(double(fall)), herotermv = q30_hero_terminalv();

    q30_handle_termv();

    if(((q30_rocs_held > -1 && (itemsbuf[q30_rocs_held].flags & ITEM_FLAG5)) || q30_grav_boots_id > -1) && fall > herotermv)
        fall = herotermv;       // (a held feather's or the boots', under qr_OLD_TERMINAL_VELOCITY too)

    if(((q30_rocs_held > -1 && (itemsbuf[q30_rocs_held].flags & ITEM_FLAG5)) || q30_grav_boots_id > -1) && fakefall > long(herotermv) * 10000)
        fakefall = long(herotermv) * 10000;

    if(q30_aw_on && isSideview())   // (3.0: walking by himself, he doesn't fall)
    {
    }
    else if(isSideview())  // Sideview gravity
    {
        q30_slope_fall_through();

        // Fall, unless on a ladder, rafting, using the hookshot, drowning or cheating.
        if(!(toogam && Up()) && !drownclk && action!=rafting && !pull_link && !((ladderx || laddery) && fall>0) && !q30_is_side_swim()
           && !q30_on_svladder)     // (2.55/3.0: or on a sideview ladder)
        {
            int ydiff = fall/(spins && fall<0 ? 200:100);

            if(q30_active())    // (upstream: int() of a zfix, the nearest pixel, halves away from 0)
            {
                const double fd = double(fall) / (spins && fall<0 ? 200 : 100);
                ydiff = (int)(fd < 0 ? ceil(fd - 0.5) : floor(fd + 0.5));
            }

            // (2.55/3.0: falling into a sideview ladder's top or a platform, upstream cuts the fall
            // to its top edge; with qr_BROKEN_SIDEVIEW_SOLID_FFC_COLLISION from the whole pixel)
            double q30_yfrac = 0;

            if(q30_active() && fall > 0)
            {
                auto px = [](double v) { return (int)(v < 0 ? ceil(v - 0.5) : floor(v + 0.5)); };
                const double fy = double(y);
                const int rx = px(double(x)), ry = px(fy + ydiff + 15);

                if((q30_sideview_platform_at(rx + 4, ry) || q30_sideview_platform_at(rx + 12, ry))
                   && ((px(fy) + ydiff + 15) & ~15) != ((px(fy) + 15) & ~15) && !q30_fallthrough_input())
                {
                    const bool broken = q30_compat_rule(597) || (q255_header_version[0] == 2 &&
                        (q255_header_version[1] < 55 || (q255_header_version[1] == 55 && q255_header_version[2] < 15)));

                    if(broken)
                        ydiff -= (px(fy) + ydiff) % 16;
                    else
                    {
                        const double m = fmod(fy + ydiff, 16.0);
                        ydiff -= (int)floor(m);
                        q30_yfrac = m - floor(m);
                    }
                }
            }

            falling_oldy = y; // Stomp Boots-related variable
            // (2.55/3.0: a solid FFC under him stops the fall at its top)
            const double q30_onto = q30_active() && ydiff > 0 && !q30_version_rule(597) ? q30_fall_onto_ffc(double(x), double(y), ydiff) : ydiff;
            if(q30_onto < ydiff)
            {
                y = (fix)(double(y) + q30_onto);
                ydiff = 0;
                q30_yfrac = 0;
            }
            y+=ydiff;
            if(q30_yfrac != 0)
                y -= q30_yfrac;
            hs_starty+=ydiff;
            
            for(int j=0; j<chainlinks.Count(); j++)
            {
                chainlinks.spr(j)->y+=ydiff;
            }
            
            if(Lwpns.idFirst(wHookshot)>-1)
            {
                Lwpns.spr(Lwpns.idFirst(wHookshot))->y+=ydiff;
            }
            
            if(Lwpns.idFirst(wHSHandle)>-1)
            {
                Lwpns.spr(Lwpns.idFirst(wHSHandle))->y+=ydiff;
            }
        }
        // 2.55/3.0 sideview swimming: no gravity in the water, only the swim gravity's drift
        else if(q30_is_side_swim() && action!=waterhold1 && action!=waterhold2 && action!=casting && action!=freeze)
            q30_side_swim_float();

        // Stop hovering/falling if you land on something.
        // (2.55/3.0: upstream's on_sideview_solid_oldpos, where a ladder's top or a platform holds
        // him only standing on the tile's edge)
        if(((q30_active() ? q30_sideview_solid(0, false, 0) : ON_SIDEPLATFORM) || q30_on_svladder) && !(pull_link && dir==down) && action!=rafting && !q30_platformfell)
        {
            stop_item_sfx(itype_hoverboots);
            const int q30_oldfall = fall;
            fall = hoverclk = jumping = 0;

            // (2.55/3.0 with qr_OLD_SIDEVIEW_LANDING_CODE: upstream floors him first, and only after
            // a fall or with qr_OLD_SIDEVIEW_CEILING_COLLISON, which quests before 2.55 build 47 have)
            if(q30_active() && q30_compat_rule(352))
            {
                if(!q30_on_svladder && (q30_oldfall > 0 || q30_quest_rule(184) || (quest_header_zelda_version == 0x255 && q255_header_build < 47)))
                {
                    y = (int)floor(double(y));
                    y-=(int)y%8;
                }
            }
            else if(!q30_slope_under(0, false) && !q30_on_svladder   // a slope, a ladder or a solid FFC keeps Link where it holds him
                    && !(q30_active() && !q30_version_rule(597) && (q30_solid_ffc_point(double(x) + 4, double(y) + 16) || q30_solid_ffc_point(double(x) + 12, double(y) + 16))))
                y-=(int)y%8; //fix position
            
            if(y>=160 && currscr>=0x70 && !(tmpscr->flags2&wfDOWN))  // Landed on the bottommost screen.
                y = 160;
        }
        // Stop hovering if you press down.
        else if((hoverclk || ladderx || laddery) && DrunkDown())
        {
            stop_item_sfx(itype_hoverboots);
            q30_hover_rest = q30_hover_land_only() ? hoverclk : 0;
            hoverclk = 0;
            reset_ladder();
            fall = herograv;
        }
        // Continue falling.
        else if(fall <= herotermv)
        {
            if(fall != 0 || hoverclk)
                jumping++;
                
            // Bump head if: hit a solid combo from beneath, or hit a solid combo in the screen above this one.
            if((_walkflag(x+4,y-(bigHitbox?9:1),0)
                || (y<=(bigHitbox?9:1) &&
                // Extra checks if Smart Screen Scrolling is enabled
                 (nextcombo_wf(up) || ((get_bit(quest_rules, qr_SMARTSCREENSCROLL)&&(!(tmpscr->flags&fMAZE)) &&
                                               !(tmpscr->flags2&wfUP)) && (nextcombo_solid(up))))))
                    && fall < 0)
            {
                fall = 0; // Bumped his head
                
		// ... maybe on spikes //this is the change from 2.50.1RC3 that Saffith made, that breaks some old quests. -Z
                if ( !get_bit(quest_rules, qr_OLDSIDEVIEWSPIKES) )  //fix for older sideview quests -Z
		{
			checkdamagecombos(x+4, x+12, y-1, y-1);
		}
            }
            
            if(hoverclk)
            {
                if(hoverclk > 0)
                {
                    hoverclk--;
                    q30_hover_out = !hoverclk && q30_hover_land_only();
                }
                
                if(!hoverclk && !ladderx && !laddery)
                {
                    fall += herograv;
                }
            }
            else if(fall+herograv > 0 && fall<=0 && can_use_item(itype_hoverboots,i_hoverboots) && !ladderx && !laddery && !q30_hover_out)
            {
                fall = jumping = 0;
                int itemid = current_item_id(itype_hoverboots);
                const itemdata &boots = q30_item_data(itemid);
                const int rest = q30_hover_rest;    // (2.55/3.0: what an air jump put off goes on, silently)
                q30_hover_rest = 0;
                hoverclk = rest ? rest : boots.misc1 ? boots.misc1 : -1;
                
                if(boots.wpn)
                    decorations.add(new dHover(x, y, dHOVER, 0));
                    
                if(!rest)
                    sfx(boots.usesound,pan(int(x)));
            }
            else if(!ladderx && !laddery && !q30_is_side_swim() && !q30_on_svladder)
            {
                fall += herograv;
            }
        }
        else if(q30_active() && q30_quest_rule(464) && (fall != 0 || hoverclk > 0))
            jumping++;      // (at full speed too)
    }
    else if(q30_fakez_falls())
        q30_fakez_gravity(herograv, herotermv);
    else // Topdown gravity
    {
        z-=fall/(spins && fall>0 ? 200:100);

        if(q30_active())    // (upstream's zfix keeps four decimals: he lands the frame his height comes to 0)
            z = fix(floor(double(z) * 10000 + 0.5) / 10000);
        
        if(z>0)
        {
            switch(action)
            {
            case swimming:
                diveclk=0;
                action=walking;
                break;
                
            case waterhold1:
                action=landhold1;
                break;
                
            case waterhold2:
                action=landhold2;
                break;
                
            default:
                break;
            }
        }
        
        for(int j=0; j<chainlinks.Count(); j++)
        {
            chainlinks.spr(j)->z=z;
        }
        
        if(Lwpns.idFirst(wHookshot)>-1)
        {
            Lwpns.spr(Lwpns.idFirst(wHookshot))->z=z;
        }
        
        if(Lwpns.idFirst(wHSHandle)>-1)
        {
            Lwpns.spr(Lwpns.idFirst(wHSHandle))->z=z;
        }
        
        if(z<=0)
        {
            if(fall > 0)
            {
                // (2.55/3.0, qr_OLD_LANDING_SFX off: the combos' own landing sounds, in q30_trig_land)
                if((!q30_active() || q30_version_rule(444)) && ((iswater(MAPCOMBO(x,y+8)) && ladderx<=0 && laddery<=0) || COMBOTYPE(x,y+8)==cSHALLOWWATER))
                    sfx(WAV_ZN1SPLASH,int(x));
                    
                stomping = true;
                q30_trig_land();
            }

            z = fall = jumping = 0;

            if(q30_active())
                q30_tick_pit_hover();       // (his hover boots carry him over a pit)
            else
                hoverclk = 0;
}
        else if(fall <= herotermv)
        {
            if(fall != 0 || hoverclk)
                jumping++;
                
            if(hoverclk)
            {
                if(hoverclk > 0)
                {
                    hoverclk--;
                    q30_hover_out = !hoverclk && q30_hover_land_only();

                    if(!hoverclk)
                        q30_pit_hover_out = true;   // (and into a pit he falls)
                }
                
                if(!hoverclk)
                {
                    fall += herograv;
                }
            }
            else if(fall+herograv > 0 && fall<=0 && can_use_item(itype_hoverboots,i_hoverboots) && !q30_hover_out)
            {
                fall = 0;
                int itemid = current_item_id(itype_hoverboots);
                const itemdata &boots = q30_item_data(itemid);
                const int rest = q30_hover_rest;    // (as in sideview)
                q30_hover_rest = 0;
                hoverclk = rest ? rest : boots.misc1 ? boots.misc1 : -1;
                if(!q30_active() || boots.wpn)
                    decorations.add(new dHover(x, y, dHOVER, 0));

                if(!rest)
                    sfx(boots.usesound,pan(int(x)));
            }
            else fall += herograv;
        }

        // (upstream looks at the fall again here, with this frame's gravity in it: at full speed a
        // frame counts twice)
        if(q30_active() && q30_quest_rule(464) && z>0 && fall > herotermv && (fall != 0 || hoverclk > 0))
            jumping++;
    }
    
    q30_handle_termv();

    // (Gravity Boots are paid for in each frame they changed his fall)
    if(q30_grav_boots_id > -1 && (isSideview() || z>0 || fakez>0) && (fall != 0 || q30_fall_before < 0 || fakefall))
        paymagiccost(q30_grav_boots_id);

    q30_cooldowns_tick();       // 2.55/3.0 item cooldowns

    if(drunkclk)
    {
        --drunkclk;
    }
    
    if(q30_stun_frame())        // 2.55/3.0 (Hero->Stun, a trigger's stun): counts down here, and ends his attack
        attackclk = 0;
        
    if(!is_on_conveyor && !diagonalMovement && !q30_no_gridlock() && (fall==0 || z>0) && (!fakefall || fakez>0) && charging==0 && spins<=5
            && action != gothit && !q30_aw_on)
    {
        switch(dir)
        {
        case up:
        case down:
            x=(int(x)+4)&0xFFF8;
            break;
            
        case left:
        case right:
            y=(int(y)+4)&0xFFF8;
            break;
        }
    }
    
    if((watch==true) && clockclk)
    {
        --clockclk;
        
        if(!clockclk)
        {
            if(cheat_superman==false)
            {
                setClock(false);
            }
            
            watch=false;
            
            for(int i=0; i<eMAXGUYS; i++)
            {
                for(int zoras=0; zoras<clock_zoras[i]; zoras++)
                {
                    addenemy(0,0,i,0);
                }
            }
        }
    }
    
    if(hookshot_frozen==true)
    {
        const bool q30_snap = hs_fix && q30_active();   // (reset_hookshot, below, clears hs_fix)

        if(hookshot_used==true)
        {
            action=freeze;
            q30_switchhook_tick();  // 2.55+: a switch hook switch in progress

            if(pull_link==true)
            {
                sprite *t;
                int i;
                
                for(i=0; i<Lwpns.Count() && (Lwpns.spr(i)->id!=wHSHandle); i++)
                {
                    /* do nothing */
                }
                
                t = Lwpns.spr(i);
                
                for(i=0; i<Lwpns.Count(); i++)
                {
                    sprite *s = Lwpns.spr(i);
                    
                    if(s->id==wHookshot)
                    {
                        // 2.55/3.0: less than a pixel from it (an FFC took him along), he is put there
                        if(q30_active() && s->y - y < fix(1) && y - s->y < fix(1))
                            y = s->y;

                        if(q30_active() && s->x - x < fix(1) && x - s->x < fix(1))
                            x = s->x;

                        if((s->y)>y)
                        {
                            y+=4;
                            
                            if(Lwpns.idFirst(wHSHandle)!=-1)
                            {
                                t->y+=4;
                            }
                            
                            hs_starty+=4;
                        }
                        
                        if((s->y)<y)
                        {
                            y-=4;
                            
                            if(Lwpns.idFirst(wHSHandle)!=-1)
                            {
                                t->y-=4;
                            }
                            
                            hs_starty-=4;
                        }
                        
                        if((s->x)>x)
                        {
                            x+=4;
                            
                            if(Lwpns.idFirst(wHSHandle)!=-1)
                            {
                                t->x+=4;
                            }
                            
                            hs_startx+=4;
                        }
                        
                        if((s->x)<x)
                        {
                            x-=4;
                            
                            if(Lwpns.idFirst(wHSHandle)!=-1)
                            {
                                t->x-=4;
                            }
                            
                            hs_startx-=4;
                        }
                    }
                }
            }
        }
        else
        {
            Lwpns.del(Lwpns.idFirst(wHSHandle));
            reset_hookshot();
        }
        
        // 2.55/3.0: he ends on the grid, the way he faces. (2.53 has the same below, but never gets there)
        if(q30_snap)
        {
            if(dir==up || dir==down)
                y=int(y+7)&~15;
            else if(dir==left || dir==right)
                x=int(x+7)&~15;

            hs_fix=false;
        }

        if(hs_fix)
        {
            if(dir==up)
            {
                y=int(y+7)&0xF0;
            }
            
            if(dir==down)
            {
                y=int(y+7)&0xF0;
            }
            
            if(dir==left)
            {
                x=int(x+7)&0xF0;
            }
            
            if(dir==right)
            {
                x=int(x+7)&0xF0;
            }
            
            hs_fix=false;
        }
        
    }
    
    // (2.55/3.0: a rule of its own, qr_NO_L_R_BUTTON_INVENTORY_SWAP)
    const bool q30_lr_swap = q30_active() ? !q30_quest_rule(172) : !get_bit(quest_rules,qr_SELECTAWPN);

    if(DrunkrLbtn() && q30_lr_swap)
        selectNextBWpn(SEL_LEFT);
    else if(DrunkrRbtn() && q30_lr_swap)
        selectNextBWpn(SEL_RIGHT);

    if(get_bit(quest_rules,qr_SELECTAWPN) && q30_quest_rule(173))   // 2.55/3.0, qr_USE_EX1_EX2_INVENTORYSWAP: Ex3 and Ex4 for A
    {
        if(rEx3btn())
            selectNextAWpn(SEL_LEFT);
        else if(rEx4btn())
            selectNextAWpn(SEL_RIGHT);
    }
        
    if(rPbtn())
    
        // #define PBUTTONDEBUG
        
#ifndef PBUTTONDEBUG
        onViewMap();
        
#else
        /* This is here to allow me to output something to allegro.log on demand. */
    {
        al_trace("**********\n");
    }
#endif
        
    for(int i=0; i<Lwpns.Count(); i++)
    {
        weapon *w = ((weapon*)Lwpns.spr(i));
        
        if(w->id == wArrow || w->id == wBrang || w->id == wCByrna)
            addsparkle(i);
    }
    
    if(Lwpns.idCount(wPhantom))
    {
        addsparkle2(pDINSFIREROCKET,pDINSFIREROCKETTRAIL);
        addsparkle2(pDINSFIREROCKETRETURN,pDINSFIREROCKETTRAILRETURN);
        addsparkle2(pNAYRUSLOVEROCKET1,pNAYRUSLOVEROCKETTRAIL1);
        addsparkle2(pNAYRUSLOVEROCKET2,pNAYRUSLOVEROCKETTRAIL2);
        addsparkle2(pNAYRUSLOVEROCKETRETURN1,pNAYRUSLOVEROCKETTRAILRETURN1);
        addsparkle2(pNAYRUSLOVEROCKETRETURN2,pNAYRUSLOVEROCKETTRAILRETURN2);
    }
    
    // Pay magic cost for Byrna beams
    
    //Byrna needs a secondary timer, for 254+, as do all items that reduce MP on a per-frae basis. Essentially, we will do % divisor == 0 for that. -Z
    if(Lwpns.idCount(wCByrna))
    {
        weapon *ew = (weapon*)(Lwpns.spr(Lwpns.idFirst(wCByrna)));
        int itemid = ew->parentitem;
        
        if(!checkmagiccost(itemid))
        {
            for(int i=0; i<Lwpns.Count(); i++)
            {
                weapon *w = ((weapon*)Lwpns.spr(i));
                
                if(w->id==wCByrna)
		{
                    w->dead=1;
		}
		
            }
	    //kill the sound effect for the orbits -Z 14FEB2019
	    stop_sfx(itemsbuf[itemid].usesound);
        }
        else paymagiccost(itemid);
    }
    
    q30_standing_update(double(x), double(y), q30_hz() == 0, isSideview(), &yofs);    // what Link stands on (2.55+)
    q30_hero_hit_clear();
    checkhit();

    // 2.55/3.0: Hero->Kill() (upstream's dying_flags): he dies whatever his life or Hero->Immortal
    // say, and with its argument set without a bottle or the frame a script could save him in
    const int q30_dying = q30_active() ? q30_hero_kill : 0;

    if(q30_dying)
        game->set_life(0);

    // A newer quest's revive bottle (a fairy in a bottle) is drunk before Link dies.
    if((q30_dying ? q30_dying == 1 : game->get_life()<=0 && !q30_hero_immortal()) && q30_active())
    {
        q30_bottle_revive();

        if(q30_dying && game->get_life() > 0)
            q30_hero_kill = 0;      // (revived)
    }

    if(q30_dying ? q30_hero_kill != 0 : game->get_life()<=0 && !q30_hero_immortal())
    {
        // So scripts can have one frame to handle hp zero events
        if(q30_dying == 2 || false == (last_hurrah = !last_hurrah))
        {
            drunkclk=0;
            q30_hero_kill = 0;
            q30_set_stun_clock(0);

            // 2.55/3.0 (upstream): the Hero's onDeath script runs to its end before the death
            // animation, or after it with qr_ONDEATH_RUNS_AFTER_DEATH_ANIM (662)
            const bool ondeath = q30_active(), ondeath_after = ondeath && q30_quest_rule(662);

            // (Link dying as he falls into a pit keeps the fall's sprite, as upstream's fallclk)
            q30_dead_fall = q30_pit_falling() ? zc_max((int)drownclk, 1) : 0;

            if(ondeath)     // (and every sprite and the message are off before it and after it)
                ALLOFF(true, true);

            if(ondeath && !ondeath_after)
                q30_run_ondeath();

            gameover();

            if(ondeath_after)
            {
                Playing = true;
                q30_run_ondeath();
                Playing = false;
            }

            if(ondeath)
                ALLOFF(true, true);

            return true;
        }
    }
    else last_hurrah=false;
    
    if(swordclk>0)
        --swordclk;
        
    if(itemclk>0)
        --itemclk;

    if(q30_active())
        q30_shield_jinx_tick();
        
    if(action!=inwind)
        q30_active_wind = 0;

    // 2.55/3.0: signs and button triggers (upstream's checksigns), before Link moves or his
    // sword can take the press
    if(action!=inwind && action!=drowning)
        q30_trig_buttons(dir);

    if(inwallm)
    {
        attackclk=0;
        linkstep();
        
        if(CarryLink()==false)
            restart_level();
            
        return false;
    }
    
    if(ewind_restart)
    {
        attackclk=0;
        restart_level();
        xofs=0;
        action=none;
        ewind_restart=false;
        return false;
    }
    
    
    if(hopclk)
        action = hopping;

    q30_passive_buttons();      // 2.55/3.0: the lift glove's own button, before items take it
    q30_do_jump(-1, true);      // ... and the Roc's Feather's

    // get user input or do other animation
    freeze_guys=false;                                        // reset this flag, set it again if holding
    
    if(action != landhold1 && action != landhold2 && action != waterhold1 && action != waterhold2 && fairyclk==0 && holdclk>0)
    {
        holdclk=0;
    }

    q30_active_shield_frame();  // 2.55/3.0: an active shield raised or lowered

    // 2.55/3.0 sideview swimming (upstream's sideswimming, sideswimattacking and sideswimhit)
    if(q30_is_side_swim() && (action==swimming || action==attacking || action==swimhit))
        q30_side_swim_tick();

    switch(action)
    {
    case gothit:
        if(attackclk)
            if(!doattack())
            {
                attackclk=spins=0;
                tapping=false;
            }
            
        break;
        
    case drowning:
        linkstep(); // maybe this line should be elsewhere?
        
        if(--drownclk==0)
        {
            action=none;
            int q30_damage = 0, q30_inv = 0;
            bool q30_warped = false;    // (a 2.55/3.0 warp pit: Link stays for its warp)
            const bool q30_drown = q30_player_drown_end(&q30_damage, &q30_inv, &q30_warped);

            if(!q30_warped)
            {
                x=entry_x;
                y=entry_y;
                warpx=x;
                warpy=y;
            }

            if(q30_drown)
            {
                // 2.55/3.0 quests (upstream): after the PLAYER_DROWN generic script event, the
                // water combo sets the damage and the invincibility; a pit's fall played as a
                // drowning took its damage already
                hclk=q30_inv;
                game->set_life(vbound(game->get_life()-q30_damage,0,game->get_maxlife()));
            }
            else
            {
                hclk=48;
                game->set_life(zc_max(game->get_life()-(zc_hp_per_heart()/4),0));
            }
            
            // 2.55/3.0 with the newer respawn points: upstream's go_respawn_point warps to the
            // point's own screen when it is on another one (an instant warp keeping Link there)
            if(!q30_warped && q30_new_respawn_points() && q30_respawn_dmap >= 0
               && (q30_respawn_dmap != currdmap || q30_respawn_scr != currscr))
                q30_respawn_warp(q30_respawn_dmap, q30_respawn_scr - DMaps[q30_respawn_dmap].xoff);
        }
        
        break;
        
    case swimhit:
    case freeze:
    case scrolling:
        break;
        
    case casting:
        if(magicitem==-1)
        {
            action=none;
        }
        
        break;
        
    case landhold1:
    case landhold2:
        if(--holdclk <= 0)
        {
            //restart music
            if(get_bit(quest_rules, qr_HOLDNOSTOPMUSIC) == 0 && (specialcave < GUYCAVE))
                playLevelMusic();
                
            action=none;
            q30_throw_generic_event(Z30EV_POST_COLLECT_ITEM);  // 2.55+ quests: the item held up is taken
        }
        else
            freeze_guys=true;
            
        break;
        
    case waterhold1:
    case waterhold2:
        diveclk=0;
        
        if(--holdclk <= 0)
        {
            //restart music
            if(get_bit(quest_rules, qr_HOLDNOSTOPMUSIC) == 0  && (specialcave < GUYCAVE))
                playLevelMusic();
                
            q30_set_swim();
            q30_throw_generic_event(Z30EV_POST_COLLECT_ITEM);  // 2.55+ quests: the item held up is taken
        }
        else
            freeze_guys=true;
            
        break;
        
    case hopping:
        if(DRIEDLAKE)
        {
            action = none;
            hopclk = 0;
            diveclk = 0;
            break;
        }
        
        do_hopping();
        break;
        
    case inwind:
    {
        int i=Lwpns.idFirst(wWind);

        if(q30_active() && !q30_quest_rule(Q30_QR_BUGGY_MULTIPLE_WIND))    // (upstream: the one that picked him up)
            i = q30_active_wind ? q30_sprite_index(Lwpns, i, q30_active_wind) : -1;
        
        if(i<0)
        {
            bool exit=false;
            int vl = 0, vt = 0, vr = 256, vb = 176;

            if(q30_region_on())     // (a 3.0 scrolling region: the camera's edges)
                q30_region_view_bounds(&vl, &vt, &vr, &vb);
            
            if(whirlwind==255)
            {
                exit=true;
            }
            else if(y<=vt && dir==up) y=vt-1;
            else if(y>=vb-16 && dir==down) y=vb-15;
            else if(x<=vl && dir==left) x=vl-1;
            else if(x>=vr-16 && dir==right) x=vr-15;
            else exit=true;
            
            if(exit)
            {
                action=none;
                xofs=0;
                whirlwind=0;
                lstep=0;
                dontdraw=false;
                entry_x=x;
                entry_y=y;
                q30_respawn_here();
            }
        }
        /*
              else if (((weapon*)Lwpns.spr(i))->dead==1)
              {
                whirlwind=255;
              }
        */
        else
        {
            x=Lwpns.spr(i)->x;
            y=Lwpns.spr(i)->y;
            dir=Lwpns.spr(i)->dir;
        }
    }
    break;
    
    case swimming:
        if(DRIEDLAKE)
        {
            action=none;
            hopclk=0;
            break;
        }
        
        if(frame&1)
            linkstep();
            
        // 2.55/3.0 qr_NO_HOPPING (upstream's animate, swimming): out of the water as soon as a
        // corner of his feet is on dry ground, unless the water he is in is solid
        if(q30_quest_rule(Q30_QR_NO_HOPPING) && !q30_is_side_swim()
           && !(_walkflag(x+7,y+(bigHitbox?6:11),1) || _walkflag(x+7,y+(bigHitbox?9:12),1) ||
                _walkflag(x+8,y+(bigHitbox?6:11),1) || _walkflag(x+8,y+(bigHitbox?9:12),1))
           && (!q30_ss_water(int(x)+4, int(y)+9) || !q30_ss_water(int(x)+4, int(y)+14) ||
               !q30_ss_water(int(x)+11, int(y)+9) || !q30_ss_water(int(x)+11, int(y)+14)))   // (as q30_drown_water)
        {
            hopclk = 0;
            q30_set_dive(0);
            action = none;
            hopdir = -1;
        }

        // fall through
        
    default:
        // (2.55/3.0: the liquid he swims in may hurt him, also while attacking in a sideview swim:
        // upstream's animate, swimming and sideswimattacking)
        if(q30_active() && (action == swimming || (action == attacking && q30_is_side_swim())))
        {
            auto px_int = [](double v) { return (int)(v < 0 ? ceil(v - 0.5) : floor(v + 0.5)); };
            const int wx = px_int(double(x)) + 7, wy = px_int(double(y)) + 12;
            q30_water_passive_damage(q30_ss_water(wx, wy), wx, wy, 3);
        }

        movelink();                                           // call the main movement routine
    }

    q30_slopes_snap_down();

    if(q30_shield_forcedir > -1 && action != rafting)   // 2.55/3.0: a raised shield's Lock Direction
        dir = q30_shield_forcedir;

    // check for ladder removal
    if(diagonalMovement||q30_no_gridlock())
    {
        if(ladderx+laddery)
        {
            if(ladderdir==up)
            {
                if((laddery-int(y)>=(16+(ladderstart==dir?ladderstart==down?1:0:0))) || (laddery-int(y)<=(-16-(ladderstart==dir?ladderstart==up?1:0:0))) || (abs(ladderx-int(x))>8))
                {
                    reset_ladder();
                }
            }
            else
            {
                if((abs(laddery-int(y))>8) || (ladderx-int(x)>=(16+(ladderstart==dir?ladderstart==right?1:0:0))) || (ladderx-int(x)<=(-16-(ladderstart==dir?ladderstart==left?1:0:0))))
                {
                    reset_ladder();
                }
            }
        }
    }
    else
    {
        if((abs(laddery-int(y))>=16) || (abs(ladderx-int(x))>=16))
        {
            reset_ladder();
        }
    }
    
    q30_keep_respawn_point();   // (after the ladder goes, as upstream: its point is kept across 1-tile gaps)

    if(ilswim)
        landswim++;
    else landswim=0;
    
    if(hopclk!=0xFF) ilswim=false;
    
    if((!loaded_guys) && (frame - newscr_clk >= 1))
    {
        if(tmpscr->room==rGANON)
        {
            ganon_intro();
        }
        else
        {
            loadguys();
        }
    }
    
    // (a 3.0 scrolling region: every screen in view loads its own)
    if((frame - newscr_clk >= 2) && !q30_region_load_enemies_in_view() && (!loaded_enemies))
    {
        loadenemies();
    }
    
    // check lots of other things
    checkscroll();
    
    if(action!=inwind && action!=drowning)
    {
        checkspecial();
        q30_region_enemies_gone();  // (a 3.0 scrolling region: the other screens' enemies)
        checkitems();

        if(!q30_aw_on)      // (3.0: not while he walks by himself)
        {
        checklocked(); //This has issues if Link's action is WALKING, in 8-way moveent. 
        checklockblock();
        checkbosslockblock();
        checkchest(cCHEST);
        checkchest(cLOCKEDCHEST);
        checkchest(cBOSSCHEST);
        checkpushblock();
        q30_trig_push();
        checkswordtap();
        }

        if(hookshot_frozen==false)
        {
            checkspecial2(&lsave);
            q30_trig_link_frame();
        }

        if(action==won)
        {
            return true;
        }
    }
    
    // Somehow Link was displaced from the fairy flag...
    if(fairyclk && action != freeze)
    {
        fairyclk = holdclk = refill_why = 0;
    }
    
    if((!activated_timed_warp) && (tmpscr->timedwarptics>0))
    {
        tmpscr->timedwarptics--;
        
        if(tmpscr->timedwarptics==0)
        {
            activated_timed_warp=true;
            
            if(tmpscr->flags4 & fTIMEDDIRECT)
            {
                didpit=true;
                pitx=x;
                pity=y;
            }
            
            int index2 = 0;
            
            if(tmpscr->flags5 & fRANDOMTIMEDWARP) index2=zc_game_rand()%4;
            
            sdir = dir;
            dowarp(1,index2);
        }
    }
    
    bool awarp = false;
    
    for(int i=0; i<176; i++)
    {
    
        int ind=0;
        
        if(!awarp && !q30_only_gentrig(tmpscr->data[i]))
        {
            if(combobuf[tmpscr->data[i]].type==cAWARPA)
            {
                awarp=true;
                ind=0;
            }
            else if(combobuf[tmpscr->data[i]].type==cAWARPB)
            {
                awarp=true;
                ind=1;
            }
            else if(combobuf[tmpscr->data[i]].type==cAWARPC)
            {
                awarp=true;
                ind=2;
            }
            else if(combobuf[tmpscr->data[i]].type==cAWARPD)
            {
                awarp=true;
                ind=3;
            }
            else if(combobuf[tmpscr->data[i]].type==cAWARPR)
            {
                awarp=true;
                ind=zc_game_rand()%4;
            }
            
            if(awarp)
            {
                if(tmpscr->flags5&fDIRECTAWARP)
                {
                    didpit=true;
                    pitx=x;
                    pity=y;
                }
                
                sdir = dir;
                dowarp(1,ind,q30_warp_sfx(tmpscr->data[i]));
            }
        }
        
    }
    
    // 2.55/3.0: auto warps on the layers (qr_AUTOCOMBO_LAYER_1, _2 and _ANY_LAYER)
    for(int lyr=1; lyr<=6 && !awarp && q30_active(); lyr++)
    {
        if(!q30_quest_rule(346) && (lyr>2 || !q30_quest_rule(lyr==1 ? 232 : 233)))
            continue;

        if(!tmpscr2[lyr-1].valid || tmpscr2[lyr-1].data.size()<176)
            continue;

        for(int i=0; i<176 && !awarp; i++)
        {
            const int cid = tmpscr2[lyr-1].data[i], ctype = combobuf[cid].type;

            if((ctype!=cAWARPA && ctype!=cAWARPB && ctype!=cAWARPC && ctype!=cAWARPD && ctype!=cAWARPR) || q30_only_gentrig(cid))
                continue;

            awarp = true;

            if(tmpscr->flags5&fDIRECTAWARP)
            {
                didpit=true;
                pitx=x;
                pity=y;
            }

            sdir = dir;
            dowarp(1, ctype==cAWARPR ? zc_game_rand()%4 : ctype==cAWARPD ? 3 : ctype==cAWARPC ? 2 : ctype==cAWARPB ? 1 : 0, q30_warp_sfx(cid));
        }
    }

    awarp=false;
    
    for(int i=0; i<tmpscr->ffc_count(); i++)
    {
        int ind=0;
        
        if(!awarp && !q30_only_gentrig(tmpscr->ffdata[i]))
        {
            if(combobuf[tmpscr->ffdata[i]].type==cAWARPA)
            {
                awarp=true;
                ind=0;
            }
            else if(combobuf[tmpscr->ffdata[i]].type==cAWARPB)
            {
                awarp=true;
                ind=1;
            }
            else if(combobuf[tmpscr->ffdata[i]].type==cAWARPC)
            {
                awarp=true;
                ind=2;
            }
            else if(combobuf[tmpscr->ffdata[i]].type==cAWARPD)
            {
                awarp=true;
                ind=3;
            }
            else if(combobuf[tmpscr->ffdata[i]].type==cAWARPR)
            {
                awarp=true;
                ind=zc_game_rand()%4;
            }
            
            if(awarp)
            {
                if(tmpscr->flags5&fDIRECTAWARP)
                {
                    didpit=true;
                    pitx=x;
                    pity=y;
                }
                
                sdir = dir;
                dowarp(1,ind);
            }
        }

    }

    q30_slopes_push();

    if(ffwarp)
    {
        if(ffpit)
        {
            ffpit=false;
            didpit=true;
            pitx=x;
            pity=y;
        }
        
        ffwarp=false;
        dowarp(1,0);
    }
    
    // walk through bombed doors and fake walls
    bool walk=false;
    int dtype=dBOMBED;
    
    if(pushing>=24) dtype=dWALK;
    
    if(isdungeon() && action!=freeze && loaded_guys && !inlikelike && !diveclk && action!=rafting)
    {
        if(((dtype==dBOMBED)?DrunkUp():dir==up) && ((diagonalMovement||q30_no_gridlock())?x>112&&x<128:x==120) && y<=32 && tmpscr->door[0]==dtype)
        {
            walk=true;
            dir=up;
        }
        
        if(((dtype==dBOMBED)?DrunkDown():dir==down) && ((diagonalMovement||q30_no_gridlock())?x>112&&x<128:x==120) && y>=128 && tmpscr->door[1]==dtype)
        {
            walk=true;
            dir=down;
        }
        
        if(((dtype==dBOMBED)?DrunkLeft():dir==left) && x<=32 && ((diagonalMovement||q30_no_gridlock())?y>72&&y<88:y==80) && tmpscr->door[2]==dtype)
        {
            walk=true;
            dir=left;
        }
        
        if(((dtype==dBOMBED)?DrunkRight():dir==right) && x>=208 && ((diagonalMovement||q30_no_gridlock())?y>72&&y<88:y==80) && tmpscr->door[3]==dtype)
        {
            walk=true;
            dir=right;
        }
    }
    
    if(q30_lift_no_scroll())
        walk=false;

    if(walk)
    {
        hclk=0;
        drawguys=false;
        
        if(dtype==dWALK)
        {
            sfx(tmpscr->secretsfx);

            // 2.55/3.0: a wall he walks through counts as an open door, on both sides (qr_WALKTHROUGHWALL_NO_DOORSTATE off)
            if(!q30_version_rule(426))
            {
                setmapflag(mDOOR_UP << (dir&3));
                const int di = nextscr(dir);

                if(di >= 0 && (di&0xFF) < 128)
                    setmapflag(di, mDOOR_UP << oppositeDir[dir&3]);
            }
        }
        
        action=none;
        stepforward(29, true);
        action=scrolling;
        pushing=false;
    }
    
    if(game->get_life()<=(zc_hp_per_heart()) && !(game->get_maxlife()<=(zc_hp_per_heart())))
    {
        if(heart_beep)
        {
            cont_sfx(WAV_ER);
        }
        else
        {
            if(heart_beep_timer==-1)
            {
                heart_beep_timer=70;
            }
            
            if(heart_beep_timer>0)
            {
                --heart_beep_timer;
                cont_sfx(WAV_ER);
            }
            else
            {
                stop_sfx(WAV_ER);
            }
        }
    }
    else
    {
        heart_beep_timer=-1;
        stop_sfx(WAV_ER);
    }
    
    bool q30_open_queued_subscreen();   // q30_scripts_sys.h: a 2.55/3.0 script's subscreendata->Open()
    bool q30_run_scripted_active_subscreen();   // q30_scripts_subscr.h: a DMap's active subscreen script

    if(q30_open_queued_subscreen())
        ;
    else if(rSbtn())
    {
        int tmp_subscr_clk = frame;

        switch(lsave)
        {
        case 0:
            if(q30_run_scripted_active_subscreen())     // (2.55/3.0, in place of the engine's)
                break;

            conveyclk=3;
            if(!q30_no_active_subscreen())
                dosubscr(&QMisc);
            newscr_clk += frame - tmp_subscr_clk;
            break;
            
        case 1:
            save_game((tmpscr->flags4&fSAVEROOM) != 0, 0);
            break;
            
        case 2:
            save_game((tmpscr->flags4&fSAVEROOM) != 0, 1);
            break;
        }
    }
    
    checkstab();
    
    check_conveyor();
    PhantomsCleanup();
    
    //Try to time the hammer pound so that Link can;t change direction while it occurs. 
    if(attack==wHammer)
    {
        if(attackclk==12 && q30_hz()==0 && sideviewhammerpound())
	{
		switch(dir) //Link's dir
		{
			case up:
			    decorations.add(new dHammerSmack(x-1, y-4, dHAMMERSMACK, 0));
			    break;
			    
			case down:
			    decorations.add(new dHammerSmack(x+8, y+28, dHAMMERSMACK, 0));
			    break;
			    
			case left:
			    decorations.add(new dHammerSmack(x-13, y+14, dHAMMERSMACK, 0));
			    break;
			    
			case right:
			    decorations.add(new dHammerSmack(x+21, y+14, dHAMMERSMACK, 0));
			    break;
		}
            
	}
	
    }

    q30_check_sv_ladder();      // (upstream checks again at the end of the Hero's frame)
    return false;
}

// A routine used exclusively by startwpn,
// to switch Link's weapon if his current weapon (bombs) was depleted.
void LinkClass::deselectbombs(int super)
{
    // 2.55/3.0 (upstream's deselectbombs): nothing moves under qr_NEVERDISABLEAMMOONSUBSCREEN or
    // while a script holds a bomb of the kind on A or B. Otherwise the button with the bomb
    // that was used moves left to an item it can hold: B, else X or Y, else A, and only one that
    // holds that kind of bomb (2.53 moves A whenever B doesn't have it; with counters checking the
    // buttons as they change, B may already have moved on).
    if(q30_active())
    {
        const int type = super ? itype_sbomb : itype_bomb;

        if(q30_quest_rule(161))     // qr_NEVERDISABLEAMMOONSUBSCREEN
            return;

        if((q30_forced_awpn >= 0 && getItemFamily(itemsbuf, q30_forced_awpn) == type) ||
           (q30_forced_bwpn >= 0 && getItemFamily(itemsbuf, q30_forced_bwpn) == type))
            return;

        // (with the newer subscreens each button moves on its own page: q30_btn_shift)
        const bool paged = q30_paged_buttons();

        if(getItemFamily(itemsbuf,Bwpn&0x0FFF)==type && (directWpn<0 || Bwpn==directWpn))
        {
            if(paged)
                q30_btn_shift(Q30_BTN_B, SEL_VERIFY_LEFT, true);
            else
            {
                int temp = selectWpn_new(SEL_VERIFY_LEFT, game->bwpn, game->awpn);
                Bwpn = Bweapon(temp);
                directItemB = directItem;
                game->bwpn = temp;
            }
        }
        else if(q30_use_x_button() && getItemFamily(itemsbuf,Xwpn&0x0FFF)==type && (directWpn<0 || Xwpn==directWpn))
        {
            if(paged)
                q30_btn_shift(Q30_BTN_X, SEL_VERIFY_LEFT, true);
            else
                q30_select_next_button_item(true, SEL_VERIFY_LEFT);
        }
        else if(q30_use_y_button() && getItemFamily(itemsbuf,Ywpn&0x0FFF)==type && (directWpn<0 || Ywpn==directWpn))
        {
            if(paged)
                q30_btn_shift(Q30_BTN_Y, SEL_VERIFY_LEFT, true);
            else
                q30_select_next_button_item(false, SEL_VERIFY_LEFT);
        }
        else if(getItemFamily(itemsbuf,Awpn&0x0FFF)==type && (directWpn<0 || Awpn==directWpn))
        {
            if(paged)
                q30_btn_shift(Q30_BTN_A, SEL_VERIFY_LEFT, true);
            else
            {
                int temp = selectWpn_new(SEL_VERIFY_LEFT, game->awpn, game->bwpn);
                Awpn = Bweapon(temp);
                directItemA = directItem;
                game->awpn = temp;
            }
        }

        return;
    }

    if(getItemFamily(itemsbuf,Bwpn&0x0FFF)==(super? itype_sbomb : itype_bomb) && (directWpn<0 || Bwpn==directWpn))
    {
        int temp = selectWpn_new(SEL_VERIFY_LEFT, game->bwpn, game->awpn);
        Bwpn = Bweapon(temp);
        directItemB = directItem;
        game->bwpn = temp;
    }
    else
    {
        int temp = selectWpn_new(SEL_VERIFY_LEFT, game->awpn, game->bwpn);
        Awpn = Bweapon(temp);
        directItemA = directItem;
        game->awpn = temp;
    }
}

int potion_life=0;
int potion_magic=0;

// 2.55/3.0: a Roc's Feather's jump (upstream do_jump): with its flag 1 ("Jump is Power/100") the
// power itself, which can be past the 255 itemdata keeps
static int q30_roc_jump_fall(int itemid)
{
    int power = itemsbuf[itemid].power;

    if(q30_active())
    {
        const Q30ItemRec *r = q30_item_rec(itemid);

        if(r && r->power > 255 && power == 255)     // (unless a script changed it)
            power = (int)r->power;

        if(itemsbuf[itemid].flags & ITEM_FLAG1)
            return power;
    }

    return FEATHERJUMP*(power+2);
}

// upstream's did_passive_jump: after a passive jump the feather's button use doesn't jump again
// that frame
static bool q30_did_passive_jump = false;

// 2.55/3.0, each frame before gravity (upstream's animate): on the ground his air jumps and coyote time
// start over; then the feather whose button is held, and a flag 6 feather's jump once it is let go of
void LinkClass::q30_jump_frame()
{
    if(fall == 0 && q30_is_standing())
    {
        q30_jump_count = q30_coyote = q30_hover_rest = 0;
        q30_hover_out = false;
    }
    else if(q30_coyote < 65535)
        ++q30_coyote;

    q30_rocs_held = q30_rocs_pressed();

    if(q30_rocs_jumped < 0)
        return;

    if(q30_rocs_jumped != q30_rocs_held)
        q30_rocs_released = true;

    if(!q30_rocs_released)
        return;

    if(fall < 0 && (itemsbuf[q30_rocs_jumped].flags & Q30_ITEM_FLAG6))
    {
        const int loss = (int)(itemsbuf[q30_rocs_jumped].misc6 / 100);  // 0: all of it
        fall = loss && fall + loss < 0 ? fall + loss : 0;
    }

    if(fall >= 0)
    {
        q30_rocs_jumped = -1;
        q30_rocs_released = false;
    }
}

// 2.55/3.0: upstream's do_jump, for a feather's button use and (passive, jumpid -1) from
// handle_passive_buttons before the item buttons: a Roc's Feather with buttons in its attribute 2
// jumps when one of them is pressed, whether it is on a button or not. He jumps from the ground, within
// the feather's coyote time after leaving it, or in the air while it has extra jumps left. Upstream
// checks the cooldown before it knows the feather, so a passive jump doesn't wait for it (it starts
// it); the item's script runs unless qr_ACTIVE_SHIELD_PASSIVE_ROC_NO_SCRIPT.
bool LinkClass::q30_do_jump(int jumpid, bool passive)
{
    if(passive)
        q30_did_passive_jump = false;
    else if(q30_did_passive_jump)
        return false;

    if(!q30_active() || q30_nomove_action() || q30_drown_water(true))
        return false;

    if(jumpid < 0)
        jumpid = current_item_id(itype_rocs);

    if(jumpid < 0 || (charging && !q30_quest_rule(590))     // qr_ALLOW_JUMP_WHILE_CHARGING
       || inlikelike || !q30_item_jinx_ok(jumpid, false))
        return false;

    const bool standing = q30_is_standing();
    const bool coyote = !standing && q30_coyote < zc_min(65535, (int)itemsbuf[jumpid].misc5);

    if(!standing && !coyote && q30_jump_count >= itemsbuf[jumpid].misc1)
        return false;

    if(!q30_bunny_allows(jumpid) || !checkmagiccost(jumpid))
    {
        q30_item_error();
        return false;
    }

    const byte intbtn = (byte)(itemsbuf[jumpid].misc2 & 0xFF);

    if(passive && (!intbtn || !q30_btn_pressed(intbtn)))
        return false;

    paymagiccost(jumpid);
    q30_start_cooldown(jumpid);

    if(itemsbuf[jumpid].flags & Q30_ITEM_FLAG6)
    {
        q30_rocs_jumped = jumpid;
        q30_rocs_released = false;
    }

    if(!standing)
    {
        if(!coyote)
            ++q30_jump_count;

        fall = 0;

        if(hoverclk)
        {
            q30_hover_rest = q30_hover_land_only() ? hoverclk : 0;
            hoverclk = 0;
        }
    }

    setFall(fall - q30_roc_jump_fall(jumpid));
    q30_coyote = 65535;     // jumped: no coyote time
    q30_set_sv_ladder(false);

    // Reset the ladder, unless on an unwalkable combo
    if((ladderx || laddery) && !(_walkflag(ladderx,laddery,0)))
        reset_ladder();

    if(itemsbuf[jumpid].usesound)
        sfx(itemsbuf[jumpid].usesound,pan(int(x)));

    if(passive)
    {
        q30_did_passive_jump = true;
        q30_btn_take(intbtn);

        if(!q30_shield_roc_no_script())
            q30_item_action_script(jumpid, true);
    }

    return true;
}

// 2.55/3.0's Note (277) and Refill (278) items (upstream's startwpn cases). False: it couldn't be
// used, with the error sound.
bool LinkClass::q30_use_note_refill(int itemid)
{
    const itemdata &it = itemsbuf[itemid];

    if(!checkmagiccost(itemid))
    {
        q30_item_error();
        return false;
    }

    if(q30_item_family(itemid) == 277)
    {
        if(!msg_active && q30_play_combo_string((int)it.misc1))
        {
            sfx(it.usesound);
            paymagiccost(itemid);
            q30_start_cooldown(itemid);
        }

        dowpn = -1;     // (its script doesn't run)
        return true;
    }

    // attributes 1 to 5: counters, 6 to 10: how much each gets (or loses)
    const long ctrs[5] = { it.misc1, it.misc2, it.misc3, it.misc4, it.misc5 };
    const long amounts[5] = { it.misc6, it.misc7, it.misc8, it.misc9, it.misc10 };
    bool did_something = false;

    if(it.flags & ITEM_FLAG1)   // cures the sword jinx
    {
        did_something = swordclk != 0;
        swordclk = 0;
        verifyAWpn();
    }

    for(int q = 0; q < 5; ++q)
    {
        if(ctrs[q] < 0 || ctrs[q] >= Q30_MAX_COUNTERS)
            continue;

        const byte ctr = (byte)ctrs[q];
        const int amount = zc_max(-32768, zc_min(32767, (int)amounts[q]));
        const int have = game->get_counter(ctr), draining = game->get_dcounter(ctr), full = game->get_maxcounter(ctr);

        // (nothing to do for a counter that is full, or empty when it takes away, or gets there by itself)
        if(!amount || (amount > 0 ? have + draining >= full : have + draining <= 0))
            continue;

        did_something = true;

        // flag 2: bit by bit; so too if only what is still draining leaves room
        if((it.flags & ITEM_FLAG2) || (amount > 0 ? have >= full : have <= 0))
            game->change_dcounter(amount, ctr);
        else
            game->change_counter(amount, ctr);
    }

    if(!did_something)
    {
        q30_item_error();
        return false;
    }

    paymagiccost(itemid);
    q30_start_cooldown(itemid);
    sfx(it.usesound);
    return true;
}

bool LinkClass::startwpn(int itemid)
{
    if(itemid < 0) return false;

    // 2.55/3.0: an item on cooldown does nothing (upstream startwpn; a sword's, wand's or cane's
    // cooldown is for its swing, which checks it)
    if(q30_active() && q30_on_cooldown(itemid) && (itemid >= MAXITEMS || (itemsbuf[itemid].family != itype_sword
       && itemsbuf[itemid].family != itype_wand && itemsbuf[itemid].family != itype_cbyrna)))
        return false;

    {
        int q30_used = q30_startwpn(itemid);

        if(q30_used == 2)   // 2.55/3.0: the bug net, swung like a sword (upstream's wBugNet)
        {
            if(action==attacking && attack==Q30W_BUGNET)
                return false;

            if(!checkmagiccost(itemid))     // (bunny included)
            {
                q30_item_error();
                return false;
            }

            paymagiccost(itemid);
            q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
            action=attacking;
            attack=Q30W_BUGNET;
            attackclk=0;
            q30_bugnet_start(itemid);
            return false;
        }

        if(q30_used >= 0)
            return q30_used != 0;
    }

    if(((dir==up && y<24) || (dir==down && y>128) ||
            (dir==left && x<32) || (dir==right && x>208)) && !(get_bit(quest_rules,qr_ITEMSONEDGES) || inlikelike))
        return false;
        
    int wx=x;
    int wy=y-q30_fz();
    int wz=z;
    bool ret = true;
    
    switch(dir)
    {
    case up:
        wy-=16;
        break;
        
    case down:
        wy+=16;
        break;
        
    case left:
        wx-=16;
        break;
        
    case right:
        wx+=16;
        break;
    }
    
    bool use_hookshot=true;
    
    switch(q30_item_switch_family(itemid))
    {
    case itype_potion:
        if(!checkmagiccost(itemid))
        {
            q30_item_error();   // (2.55/3.0: an item Link can't pay for or use sounds the error sound)
            return false;
        }
            
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        
        if(itemsbuf[itemid].misc1 || itemsbuf[itemid].misc2)
        {
            refill_what=REFILL_ALL;
            refill_why=itemid;
            StartRefill(REFILL_ALL);
            potion_life = game->get_life();
            potion_magic = game->get_magic();
            
            //add a quest rule or an item option that lets you specify whether or not to pause music during refilling
            //music_pause();
            while(refill())
            {
                put_passive_subscr(framebuf,&QMisc,0,passive_subscreen_offset,false,sspUP);
                advanceframe(true);
            }
            
            //add a quest rule or an item option that lets you specify whether or not to pause music during refilling
            //music_resume();
            ret = false;
        }
        
        break;
        
    case itype_rocs:
    {
        if(q30_active())    // 2.55/3.0: upstream's do_jump (no jump: the feather isn't used up)
        {
            if(!q30_do_jump(itemid, false))
                return false;
        }
        else if(!inlikelike && q30_hz()==0 && charging==0 && !(isSideview() && !ON_SIDEPLATFORM && !ladderx && !laddery) && hoverclk==0)
        {
            if(!checkmagiccost(itemid))
                return false;
                
            paymagiccost(itemid);
            fall -= FEATHERJUMP*(itemsbuf[itemid].power+2);
            
            // Reset the ladder, unless on an unwalkable combo
            if((ladderx || laddery) && !(_walkflag(ladderx,laddery,0)))
                reset_ladder();
                
            sfx(itemsbuf[itemid].usesound,pan(int(x)));
        }
        
        ret = false;
    }
    break;
    
    case itype_letter:
    {
        if(current_item(itype_letter)==i_letter &&
                tmpscr[currscr<128?0:1].room==rP_SHOP &&
                tmpscr[currscr<128?0:1].guy &&
                ((currscr<128&&!(DMaps[currdmap].flags&dmfGUYCAVES))||(currscr>=128&&DMaps[currdmap].flags&dmfGUYCAVES))
          )
        {
            int usedid = getItemID(itemsbuf, itype_letter,i_letter+1);
            
            if(usedid != -1)
                getitem(usedid, true);
                
            sfx(tmpscr[currscr<128?0:1].secretsfx);
            setupscreen();
            action=none;
            q30_start_cooldown(itemid);     // (2.55/3.0, upstream)
        }
        
        ret = false;
    }
    break;
    
    case itype_whistle:
    {
        bool whistleflag;
        
        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
            
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        sfx(itemsbuf[itemid].usesound);
        
        if(dir==up || dir==right)
            ++blowcnt;
        else
            --blowcnt;
            
        // 2.55/3.0 in a replay: no sound plays, so the wait is the sound's length in frames, as in
        // upstream's replays (hero.cpp: frames_to_wait = sound.get_len_frames())
        const int q30_whistle_frames = (q30_active() && replay_active()) ? q30_sfx_len_frames(itemsbuf[itemid].usesound) : -1;
        
        for(int q30_n = 0; q30_whistle_frames >= 0 ? q30_n < q30_whistle_frames : zc_session_value(SV_SOUND, sfx_allocated(itemsbuf[itemid].usesound))!=0; ++q30_n)
        {
            advanceframe(true);
            
            if(Quit)
                return false;
        }
        
        Lwpns.add(new weapon(x,y-q30_fz(),z,wWhistle,0,0,dir,itemid,getUID()));
        
        if(whistleflag=findentrance(x,y,mfWHISTLE,q30_quest_rule(Q30_QR_PERMANENT_WHISTLE_SECRETS)))
            didstuff |= did_whistle;
            
        if((didstuff&did_whistle && itemsbuf[itemid].flags&ITEM_FLAG1) || currscr>=128)
            return false;
            
        if(itemsbuf[itemid].flags&ITEM_FLAG1) didstuff |= did_whistle;
        
        if((tmpscr->flags&fWHISTLE) || (tmpscr->flags7 & fWHISTLEWATER)
                || (tmpscr->flags7&fWHISTLEPAL))
        {
            whistleclk=0;                                       // signal to start drying lake or doing other stuff
        }
        else
        {
            int where = itemsbuf[itemid].misc1;
            
            if(where>right) where=dir^1;

            int vl, vt, vr, vb;     // (a 3.0 scrolling region: from the camera's edge; the screen's elsewhere)
            q30_region_view_bounds(&vl, &vt, &vr, &vb);

            if(((DMaps[currdmap].flags&dmfWHIRLWIND && TriforceCount()) || DMaps[currdmap].flags&dmfWHIRLWINDRET) &&
                    itemsbuf[itemid].misc2 >= 0 && itemsbuf[itemid].misc2 <= 8 && !whistleflag)
                Lwpns.add(new weapon((fix)(where==left?vr-16:where==right?vl:x),(fix)(where==down?vt:where==up?vb-16:y),
                                     (fix)0,wWind,0,0,where,itemid,getUID()));
                                     
            whistleitem=itemid;
        }
        
        ret = false;
    }
    break;
    
    case itype_bomb:
    {
        //Remote detonation
        if(Lwpns.idCount(wLitBomb) >= zc_max(itemsbuf[itemid].misc2,1))
        {
            weapon *ew = (weapon*)(Lwpns.spr(Lwpns.idFirst(wLitBomb)));
            
            while(Lwpns.idCount(wLitBomb) && ew->misc == 0)
            {
		//If this ever needs a version check, in the future. -z
		if ( quest_header_zelda_version > 0x250 || ( quest_header_zelda_version == 0x250 && quest_header_zelda_build > 31 ) )
		{
			if ( ew->power > 1 ) //Don't reduce 1 to 0. -Z
				ew->power *= 0.5; //Remote bombs were dealing double damage. -Z
		}
                ew->misc=50;
                ew->clk=ew->misc-3;
                ew->id=wBomb;
                ew = (weapon*)(Lwpns.spr(Lwpns.idFirst(wLitBomb)));
            }
            
            if(itemsbuf[itemid].misc1 <= 0)     // 2.55/3.0: remote bombs' cooldown (upstream)
                q30_start_cooldown(itemid);

            deselectbombs(false);
            return false;
        }
        
        //Remote bombs:
        //Even if you have no bombs, the icon remains so that you can detonate laid bombs.
        //But the remaining code requires at least one bomb.
        // (2.55/3.0: upstream's checkmagiccost asks for the bomb's costs, one bomb and any magic,
        // and a bomb Link can't pay for sounds the quest's error sound: q30_item_error)
        // 2.55/3.0: the item's two costs alone, whichever counters they use (the reader gives an
        // old bomb item its one bomb as the second cost), paid as upstream's paymagiccost
        if(q30_active())
        {
            if(!q30_item_costs_payable(itemid))
            {
                q30_item_error();
                return false;
            }

            q30_pay_item_costs(itemid);
        }
        else
        {
        if(!game->get_bombs() && !current_item_power(itype_bombbag))
        {
            q30_item_error();
            return false;
        }

        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }

        paymagiccost(itemid);

        if(!get_debug() && !current_item_power(itype_bombbag))
            game->change_bombs(-1);
        }
            
        if(itemsbuf[itemid].misc1>0) // If not remote bombs
            q30_start_cooldown(itemid);     // (2.55/3.0, upstream)

        if(itemsbuf[itemid].misc1>0) // If not remote bombs
            deselectbombs(false);
            
        if(isdungeon())
        {
            wy=zc_max(wy,16);
        }
        
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wLitBomb,itemsbuf[itemid].fam_type,
                             itemsbuf[itemid].power*zc_hero_dmgmult(),dir,itemid,getUID()));
        sfx(WAV_PLACE,pan(wx));
    }
    break;
    
    case itype_sbomb:
    {
        //Remote detonation
        if(Lwpns.idCount(wLitSBomb) >= zc_max(itemsbuf[itemid].misc2,1))
        {
            weapon *ew = (weapon*)(Lwpns.spr(Lwpns.idFirst(wLitSBomb)));
            
            while(Lwpns.idCount(wLitSBomb) && ew->misc == 0)
            {
                ew->misc=50;
                ew->clk=ew->misc-3;
                ew->id=wSBomb;
                ew = (weapon*)(Lwpns.spr(Lwpns.idFirst(wLitSBomb)));
            }
            
            if(itemsbuf[itemid].misc1 <= 0)     // 2.55/3.0: remote bombs' cooldown (upstream)
                q30_start_cooldown(itemid);

            deselectbombs(true);
            return false;
        }
        
        //Remote bombs:
        //Even if you have no bombs, the icon remains so that you can detonate laid bombs.
        //But the remaining code requires at least one bomb.
        bool magicbag = (current_item_power(itype_bombbag)
                         && itemsbuf[current_item_id(itype_bombbag)].flags & ITEM_FLAG1);
                         
        if(q30_active())    // 2.55/3.0: the item's two costs, as for bombs
        {
            if(!q30_item_costs_payable(itemid))
            {
                q30_item_error();
                return false;
            }

            q30_pay_item_costs(itemid);
        }
        else
        {
        if(!game->get_sbombs() && !magicbag)
        {
            q30_item_error();   // (2.55/3.0, as for bombs)
            return false;
        }

        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }

        paymagiccost(itemid);

        if(!get_debug() && !magicbag)
            game->change_sbombs(-1);
        }
            
        if(itemsbuf[itemid].misc1>0) // If not remote bombs
            q30_start_cooldown(itemid);     // (2.55/3.0, upstream)

        if(itemsbuf[itemid].misc1>0) // If not remote bombs
            deselectbombs(true);
            
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wLitSBomb,itemsbuf[itemid].fam_type,itemsbuf[itemid].power*zc_hero_dmgmult(),dir, itemid,getUID()));
        sfx(WAV_PLACE,pan(wx));
    }
    break;
    
    case itype_wand:
    {
        // 2.55/3.0: the wand paid for this magic as it was swung (its flag 6), shot or not
        const bool q30_paid = (q30_paid_swing & Q30_PAID_WAND) != 0;

        if(Lwpns.idCount(wMagic))
        {
            q30_paid_swing &= ~Q30_PAID_WAND;
            return false;
        }
            
        int bookid = current_item_id(itype_book);

        if(q30_active() && bookid > -1 && q30_on_cooldown(bookid))     // (2.55/3.0: a book on cooldown adds nothing)
            bookid = -1;

        bool paybook = (bookid>-1 && checkmagiccost(bookid));
        
        if(!(itemsbuf[itemid].flags&ITEM_FLAG1) && !paybook)  //Can the wand shoot without the book?
        {
            q30_paid_swing &= ~Q30_PAID_WAND;
            return false;
        }
            
        if(q30_paid ? !q30_bunny_allows(itemid) : !checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
            
        if(Lwpns.idCount(wBeam))
            Lwpns.del(Lwpns.idFirst(wBeam));
            
        int type = -1; int pow = -1;
		if ( get_bit(quest_rules,qr_BROKENBOOKCOST) )
		{
			type = bookid != -1 ? current_item(itype_book) : itemsbuf[itemid].fam_type;
			pow = (bookid != -1 ? current_item_power(itype_book) : itemsbuf[itemid].power)*zc_hero_dmgmult();
		}
		else
		{
			type = (bookid != -1 && paybook) ? current_item(itype_book) : itemsbuf[itemid].fam_type;
			pow = ((bookid != -1 && paybook) ? current_item_power(itype_book) : itemsbuf[itemid].power)*zc_hero_dmgmult();
		}
        
        for(int i=(spins==1?up:dir); i<=(spins==1 ? right:dir); i++)
            if(dir!=(i^1))
                {
					weapon *magic = new weapon((fix)wx,(fix)wy,(fix)wz,wMagic,type,pow,i, itemid,getUID());
					if(paybook)magic->linkedItem = bookid;
						Lwpns.add(magic);
				}
                
        if(!q30_paid)
            paymagiccost(itemid);

        q30_paid_swing &= ~Q30_PAID_WAND;
        
        if(paybook)
            paymagiccost(q30_active() ? bookid : current_item_id(itype_book));

        if(paybook)
            q30_start_cooldown(bookid);     // 2.55/3.0: the book's cooldown (upstream; the wand's starts as it swings)
	//if ( quest_header_zelda_version < 0x250 || ( quest_header_zelda_version == 0x250 && quest_header_zelda_build < 32 ) )
	//{
	//	sfx(WAV_FIRE,pan(wx));
	//}
	//else
	//{
		if(q30_active())    // 2.55/3.0: the wand's own sound, or the book's attribute 2 with its flag 4
		{
		    if(bookid != -1 && (itemsbuf[bookid].flags & ITEM_FLAG4))
		        sfx((int)itemsbuf[bookid].misc2,pan(wx));
		    else
		        sfx(itemsbuf[itemid].usesound,pan(wx));
		}
		else if(bookid != -1)
		{
		    sfx(itemsbuf[bookid].usesound,pan(wx));
		}
		else
		{
		    sfx(itemsbuf[itemid].usesound,pan(wx));
		}
	//}
    }
    /*
    //    Fireball Wand
    Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wRefFireball,0,2*zc_hero_dmgmult(),dir));
    switch (dir)
    {
    case up:
      Lwpns.spr(Lwpns.Count()-1)->angle=-PI/2;
      Lwpns.spr(Lwpns.Count()-1)->dir=up;
      break;
    case down:
      Lwpns.spr(Lwpns.Count()-1)->angle=PI/2;
      Lwpns.spr(Lwpns.Count()-1)->dir=down;
      break;
    case left:
      Lwpns.spr(Lwpns.Count()-1)->angle=PI;
      Lwpns.spr(Lwpns.Count()-1)->dir=left;
      break;
    case right:
      Lwpns.spr(Lwpns.Count()-1)->angle=0;
      Lwpns.spr(Lwpns.Count()-1)->dir=right;
      break;
    }
    Lwpns.spr(Lwpns.Count()-1)->clk=16;
    ((weapon*)Lwpns.spr(Lwpns.Count()-1))->step=3.5;
    Lwpns.spr(Lwpns.Count()-1)->dummy_bool[0]=true; //homing
    */
    break;
    
    case itype_sword:
    {
        // 2.55/3.0: paid for as the sword was swung (its flag 6). Upstream asks only a bunny here, so
        // a beam Link can't pay for still flies and takes what he has left.
        const bool q30_paid = (q30_paid_swing & Q30_PAID_SWORD) != 0;

        if(q30_active() ? (!q30_bunny_allows(itemid) && (q30_paid || q30_item_costs_payable(itemid))) : !checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
            
        if((Lwpns.idCount(wBeam) && spins==0)||Lwpns.idCount(wMagic))
        {
            q30_paid_swing &= ~Q30_PAID_SWORD;
            return false;
        }
            
        if(!q30_paid)
            paymagiccost(itemid);

        q30_paid_swing &= ~Q30_PAID_SWORD;
        float temppower;
        
        if(itemsbuf[itemid].flags & ITEM_FLAG2)
        {
            temppower=zc_hero_dmgmult()*itemsbuf[itemid].power;
            temppower=temppower*itemsbuf[itemid].misc2;
            temppower=temppower/100;
        }
        else
        {
            temppower = zc_hero_dmgmult()*itemsbuf[itemid].misc2;
        }
        
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wBeam,itemsbuf[itemid].fam_type,int(temppower),dir,itemid,getUID()));
        sfx(q30_active() ? q30_item_usesound2(itemid) : WAV_BEAM,pan(wx));     // (2.55/3.0: its second use sound)
    }
    break;
    
    case itype_candle:
    {
        // 2.55/3.0: its uses a screen (attribute 3) are each candle's own, unless qr_CANDLES_SHARED_LIMIT,
        // and attribute 2 is how many fires there may be at once
        static std::map<int, int> q30_uses;
        const int q30_key = q30_version_rule(253) ? -1 : itemid;

        if(!(didstuff&did_candle))
            q30_uses.clear();

        if(itemsbuf[itemid].flags&ITEM_FLAG1 && (q30_active() ? q30_uses[q30_key] >= zc_max(1, itemsbuf[itemid].misc3) : (didstuff&did_candle) != 0))
        {
            return false;
        }
        
        if(Lwpns.idCount(wFire) >= (q30_active() && itemsbuf[itemid].misc2 >= 1 ? itemsbuf[itemid].misc2 : 2))
        {
            return false;
        }
        
        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
        
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        
        if(itemsbuf[itemid].flags&ITEM_FLAG1)
        {
            didstuff|=did_candle;
            ++q30_uses[q30_key];
        }
        
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wFire,
                             (itemsbuf[itemid].fam_type > 1), //To do with combo flags
                             itemsbuf[itemid].power*zc_hero_dmgmult(),dir,itemid,getUID()));
        sfx(itemsbuf[itemid].usesound,pan(wx));
        attack=wFire;
    }
    break;
    
    case itype_arrow:
    {
        // (2.55/3.0: attribute 2 is how many there may be, at least one; 2.53 allows one more)
        if(q30_active() ? Lwpns.idCount(wArrow) >= zc_max(1, (int)itemsbuf[itemid].misc2) : Lwpns.idCount(wArrow) > itemsbuf[itemid].misc2)
            return false;
            
        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
        
        // 2.55/3.0: the arrow or rupee is one of the item's own two costs, paid below (the reader
        // gives an old arrow its second one)
        if(q30_active())
            ;
        else if(get_bit(quest_rules,qr_TRUEARROWS) && !current_item_power(itype_quiver))
        {
            if(game->get_arrows()<=0)
                return false;
                
            game->change_arrows(-1);
        }
        else if(!current_item_power(itype_quiver) && !current_item_power(itype_wallet))
        {
            if(game->get_drupy()+game->get_rupies()<=0)
                return false;
                
            game->change_drupy(-1);
        }
        
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wArrow,itemsbuf[itemid].fam_type,zc_hero_dmgmult()*itemsbuf[itemid].power,dir,itemid,getUID()));
        ((weapon*)Lwpns.spr(Lwpns.Count()-1))->step*=(current_item_power(itype_bow)+1)/2;
        sfx(itemsbuf[itemid].usesound,pan(wx));
    }
    break;
    
    case itype_bait:
    {
        if(Lwpns.idCount(wBait)) //TODO: More than one Bait per screen?
            return false;
            
        const bool grumble = tmpscr->room==rGRUMBLE && (!getmapflag() || q30_below_returns());

        // 2.55/3.0's bait flags: 2 only for a hungry enemy, 3 kept when it is fed, 4 free anywhere else,
        // 5 anywhere else only asked for its cost
        const word q30_bait = (q30_active() && !grumble) ? itemsbuf[itemid].flags : 0;

        if((q30_active() && !q30_bunny_allows(itemid)) || (q30_bait & ITEM_FLAG2) || (!(q30_bait & ITEM_FLAG4) && !checkmagiccost(itemid)))
        {
            q30_item_error();
            return false;
        }
            
        if(!(q30_bait & (ITEM_FLAG4|ITEM_FLAG5)))
            paymagiccost(itemid);

        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        sfx(itemsbuf[itemid].usesound,pan(wx));
        
        if(grumble)
        {
            items.add(new item((fix)wx,(fix)wy,(fix)0,q30_active() ? itemid : iBait,ipDUMMY+ipFADE,0));
            fadeclk=66;
            dismissmsg();
            clear_bitmap(pricesdisplaybuf);
            set_clip_state(pricesdisplaybuf, 1);
            //    putscr(scrollbuf,0,0,tmpscr);
            setmapflag();

            if(!q30_active() || !(itemsbuf[itemid].flags & ITEM_FLAG3))
            {
                removeItemsOfFamily(game,itemsbuf,itype_bait);
                verifyBothWeapons();
            }

            sfx(tmpscr->secretsfx);
            return false;
        }
        
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wBait,0,0,dir,itemid,getUID()));
    }
    break;
        
    case itype_brang:
    {
        if(Lwpns.idCount(wBrang) > itemsbuf[itemid].misc2)
            return false;
            
        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
            
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        current_item_power(itype_brang);
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wBrang,itemsbuf[itemid].fam_type,(itemsbuf[itemid].power*zc_hero_dmgmult()),dir,itemid,getUID()));
    }
    break;
    
    case itype_hookshot:
        if(inlikelike || Lwpns.idCount(wHookshot))
            return false;

        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }

        if(!q30_switchhook_defer_cost(itemid))  // 2.55+ switch hook "Cost on Swap"
            paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0 (upstream: after the cost, paid or not)
        
        for(int i=-1; i<(q30_quest_rule(Q30_QR_HOOKSHOTALLLAYER)?6:2); i++)
        {
            if(dir==up)
            {
                if((combobuf[MAPCOMBO2(i,x,y-7)].type==cHSGRAB)||
                        (_walkflag(x+2,y+4,1) && !ishookshottable(int(x),int(y+4))))
                {
                    use_hookshot=false;
                }
            }
            else if(dir==down)
            {
                if((combobuf[MAPCOMBO2(i,x+12,y+23)].type==cHSGRAB))
                {
                    use_hookshot=false;
                }
            }
            else if(dir==left)
            {
                if((combobuf[MAPCOMBO2(i,x-7,y+12)].type==cHSGRAB))
                {
                    use_hookshot=false;
                }
            }
            else if(dir==right)
            {
                if((combobuf[MAPCOMBO2(i,x+23,y+12)].type==cHSGRAB))
                {
                    use_hookshot=false;
                }
            }
        }

        // 2.55/3.0: nor beside the other things it holds on to; the switch hook doesn't mind them
        if(q30_item_is_switchhook(itemid))
            use_hookshot = !(dir==up && _walkflag(x+2,y+4,1) && !ishookshottable(int(x),int(y+4)));
        else if(dir>right ? q30_hookshot_grabs((int)x + ((dir==r_down || dir==r_up) ? 9 : 6), (int)y + 13)
                : q30_hookshot_grabs((int)x + (dir==up ? 2 : dir==down ? 12 : dir==left ? -7 : 23),
                                     (int)y + (dir==up ? -7 : dir==down ? 23 : 12)))
            use_hookshot=false;

        q30_hookshot_let_go();
        
        if(use_hookshot)
        {
            int hookitem = itemsbuf[itemid].fam_type;
            int hookpower = itemsbuf[itemid].power;
            
            if(Lwpns.Count()>=Lwpns.getMax())   // 255, unless a 2.55/3.0 script set another
            {
                Lwpns.del(0);
            }

            if(Lwpns.Count()>=Lwpns.getMax()-1)
            {
                Lwpns.del(0);
            }
            
            if(dir==up)
            {
                hookshot_used=true;
                Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wHSHandle,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                Lwpns.add(new weapon((fix)wx,(fix)wy-4,(fix)wz,wHookshot,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                hs_startx=wx;
                hs_starty=wy-4;
            }
            
            if(dir==down)
            {
                int offset=get_bit(quest_rules,qr_HOOKSHOTDOWNBUG)?4:0;
                hookshot_used=true;
                Lwpns.add(new weapon((fix)wx,(fix)wy+offset,(fix)wz,wHSHandle,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                Lwpns.add(new weapon((fix)wx,(fix)wy+offset,(fix)wz,wHookshot,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                hs_startx=wx;
                hs_starty=wy;
            }
            
            if(dir==left)
            {
                hookshot_used=true;
                Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wHSHandle,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                Lwpns.add(new weapon((fix)(wx-4),(fix)wy,(fix)wz,wHookshot,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                hs_startx=wx-4;
                hs_starty=wy;
            }
            
            if(dir==right)
            {
                hookshot_used=true;
                Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wHSHandle,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                Lwpns.add(new weapon((fix)(wx+4),(fix)wy,(fix)wz,wHookshot,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                hs_startx=wx+4;
                hs_starty=wy;
            }

            if(q30_active() && dir>right && dir<=r_down)        // (a script turned him this way)
            {
                const int offset=(dir==r_down || dir==l_down) && get_bit(quest_rules,qr_HOOKSHOTDOWNBUG) ? 4 : 0;
                hookshot_used=true;
                Lwpns.add(new weapon((fix)wx,(fix)wy+offset,(fix)wz,wHSHandle,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                Lwpns.add(new weapon((fix)(wx+((dir==r_down || dir==r_up) ? 4 : -4)),(fix)wy+offset,(fix)wz,wHookshot,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                hs_startx=wx+4;
                hs_starty=wy;
            }
            
            hookshot_frozen=true;
        }
        
        break;
        
    case itype_dinsfire:
        if(q30_hz()!=0 || (isSideview() && !ON_SIDEPLATFORM && !q30_is_side_swim() && !q30_on_svladder))
            return false;
            
        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
            
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        action=casting;
        magicitem=itemid;
        break;
        
    case itype_faroreswind:
        if(q30_hz()!=0 || (isSideview() && !ON_SIDEPLATFORM && !q30_is_side_swim() && !q30_on_svladder))
            return false;
            
        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
            
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        action=casting;
        magicitem=itemid;
        break;
        
    case itype_nayruslove:
        if(q30_hz()!=0 || (isSideview() && !ON_SIDEPLATFORM && !q30_is_side_swim() && !q30_on_svladder))
            return false;
            
        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
            
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        action=casting;
        magicitem=itemid;
        break;
        
    case itype_cbyrna:
    {
        //Beams already deployed
        if(Lwpns.idCount(wCByrna))
        {
            stopCaneOfByrna();
            return false;
        }
        
        if(!checkmagiccost(itemid))
	{
		stop_sfx(itemsbuf[itemid].usesound); //if we can't pay the cost, kill the sound. 
		//last_cane_of_byrna_item_id = -1; //no, we'd do this in a byrna cleanup function. 
		return false;
	}
            
        paymagiccost(itemid);
	last_cane_of_byrna_item_id = itemid; 
        
        for(int i=0; i<itemsbuf[itemid].misc3; i++)
            Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wCByrna,i,itemsbuf[itemid].power*zc_hero_dmgmult(),dir,itemid,getUID()));
	if(!(Lwpns.idCount(wCByrna))) stop_sfx(itemsbuf[itemid].usesound); //If we can't create the beams, kill the sound. 
	
    }
    break;
    
    case itype_clock:
        ret = false;

        // 2.55/3.0: a clock with flag 1 is used from its button, with flag 2 not while time is stopped
        if(!q30_active() || !(itemsbuf[itemid].flags & ITEM_FLAG1) || ((itemsbuf[itemid].flags & ITEM_FLAG2) && watch))
            break;

        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }

        paymagiccost(itemid);
        q30_start_cooldown(itemid);
        setClock(watch=true);

        for(int i=0; i<eMAXGUYS; i++)
            clock_zoras[i]=0;

        clockclk=itemsbuf[itemid].misc1;
        sfx(itemsbuf[itemid].usesound);
        break;

    case itype_killem:
        ret = false;

        // 2.55/3.0: so is a Kill All Enemies item with flag 1, if there is an enemy to kill
        if(!q30_active() || !(itemsbuf[itemid].flags & ITEM_FLAG1))
            break;

        if(!checkmagiccost(itemid) || !q30_can_kill_em_all())
        {
            q30_item_error();
            return false;
        }

        paymagiccost(itemid);
        q30_start_cooldown(itemid);
        kill_em_all();
        sfx(itemsbuf[itemid].usesound);
        break;

    default:
        if(q30_active() && q30_item_family(itemid) >= 256 && q30_item_family(itemid) <= 266)
        {
            if(!q30_fire_custom_weapon(itemid, wx, wy, wz))
                return false;

            break;
        }

        ret = false;

        // 2.55/3.0: a refill item (278) fills counters, a note (277) shows a string
        if(q30_active() && (q30_item_family(itemid) == 277 || q30_item_family(itemid) == 278))
        {
            if(!q30_use_note_refill(itemid))
                return false;

            break;
        }

        // 2.55/3.0: other items start their cooldowns as they are used (upstream's default)
        if(q30_active() && q30_used_cooldown(itemid))
            q30_start_cooldown(itemid);
    }
    
    if(itemsbuf[itemid].flags & ITEM_DOWNGRADE)
    {
        game->set_item(itemid,false);
        
        // Maybe Item Override has allowed the same item in both slots?
        if(Bwpn == itemid)
        {
            Bwpn = 0;
            q30_forced_bwpn = -1;
            verifyBWpn();
        }

        if(Awpn == itemid)
        {
            Awpn = 0;
            q30_forced_awpn = -1;
            verifyAWpn();
        }

        q30_unforce_extra_buttons(itemid);   // (upstream: a forced X or Y holding it is checked again)
        q30_verify_extra_buttons();
    }
    
    return ret;
}

// 2.55/3.0: a charged spin attack or quake hammer is let go (upstream's doattack). A scroll with flag 1
// is paid for now instead of as it was charged, and gives nothing if Link can't (a spin attack takes it
// twice, as there). Without a scroll Link can still pay for, it is a plain swing.
void LinkClass::q30_charged_attack(bool super, int scroll, int scroll2)
{
    const int id = super ? scroll2 : scroll;
    const bool late = id > -1 && (itemsbuf[id].flags & ITEM_FLAG1) != 0;

    if(late)
    {
        if(!checkmagiccost(id))
            return;

        paymagiccost(id);
    }

    q30_spin_scroll = id;

    if(attack == wSword)
    {
        spins = (id > -1 ? (int)itemsbuf[id].misc1 * 4 : 0) + (super ? -3 : 1);
        attackclk = 1;
    }
    else
    {
        spins = 1;      //signifies the quake hammer
        quakeclk = id > -1 ? (int)itemsbuf[id].misc1 : 0;
    }

    if(id < 0)
        return;

    sfx(itemsbuf[id].usesound,pan(int(x)));

    if(attack == wSword)
    {
        if(late)
            paymagiccost(id);

        return;
    }

    // general area stun
    for(int i=0; i<GuyCount(); i++)
    {
        if(!isflier(GuyID(i)))
            StunGuy(i,(itemsbuf[id].misc2)-distance(x,y,GuyX(i),GuyY(i)));
    }

    // the combos it triggers ask for the hammer's level
    const int hammer = (directWpn>-1 && itemsbuf[directWpn].family==itype_hammer) ? directWpn : current_item_id(itype_hammer);
    q30_trig_quake(int(x), int(y), itemsbuf[id].misc2, hammer > -1 ? itemsbuf[hammer].fam_type : 1, super);
}

bool LinkClass::doattack()
{
    // 2.55/3.0: the bug net's swing lasts 24 frames (upstream's NET_CLK_TOTAL)
    if(attack==Q30W_BUGNET)
    {
        if(++attackclk >= 24)
            return false;

        q30_bugnet_frame(attackclk);
        return true;
    }

    //int s = BSZ ? 0 : 11;
    int s = (zinit.linkanimationstyle==las_bszelda) ? 0 : 11;
    
    // Abort attack if attackclk has run out and:
    // * the attack is not Hammer, Sword with Spin Scroll, Candle, or Wand, OR
    // * you aren't holding down the A button, you're not charging, and/or you're still spinning
    
    if(attackclk>=(spins>0?8:14) && attack!=wHammer &&
            (((attack!=wSword || !current_item(itype_spinscroll) || inlikelike) && attack!=wWand && attack!=wFire && attack!=wCByrna) || !((attack==wSword && isWpnPressed(itype_sword) && spins==0) || charging>0)))
    {
        tapping=false;
        return false;
    }
    
    if(attackclk>29)
    {
        tapping=false;
        return false;
    }
    
    int candleid = (directWpn>-1 && itemsbuf[directWpn].family==itype_candle) ? directWpn : current_item_id(itype_candle);
    int byrnaid = (directWpn>-1 && itemsbuf[directWpn].family==itype_cbyrna) ? directWpn : current_item_id(itype_cbyrna);
    
    // An attack can be "walked out-of" after 8 frames, unless it's:
    // * a sword stab
    // * a hammer pound
    // * a wand thrust
    // * a candle thrust
    // * a cane thrust
    // In which case it should continue.
    if((attack==wCatching && attackclk>4)||(attack!=wWand && attack!=wSword && attack!=wHammer
                                            && (attack!=wFire || (candleid!=-1 && !(itemsbuf[candleid].wpn)))
                                            && (attack!=wCByrna || (byrnaid!=-1 && !(itemsbuf[byrnaid].wpn))) && attackclk>7))
    {
        if(DrunkUp()||DrunkDown()||DrunkLeft()||DrunkRight())
        {
            lstep = s;
            return false;
        }
    }
    
    if(charging==0)
    {
        lstep=0;
    }
    
    // Work out the sword charge-up delay
    int magiccharge = 192, normalcharge = 64;
    int itemid = current_item_id(itype_chargering);
    
    if(itemid>=0)
    {
        // (2.55/3.0: only times that make sense)
        if(!q30_active() || itemsbuf[itemid].misc1 > 0)
            normalcharge = itemsbuf[itemid].misc1;

        if(!q30_active() || itemsbuf[itemid].misc2 > normalcharge)
            magiccharge = itemsbuf[itemid].misc2;
    }
    
    itemid = current_item_id(attack==wHammer ? itype_quakescroll : itype_spinscroll);

    // 2.55/3.0: the scrolls Link can use as this frame starts, before he pays for any (upstream)
    const int q30_scroll = q30_active() ? itemid : -1;
    const int q30_scroll2 = q30_active() ? current_item_id(attack==wHammer ? itype_quakescroll2 : itype_spinscroll2) : -1;
    
    bool doCharge=true;
    if(z!=0 && !q30_active())   // (2.55/3.0: he goes on charging in the air)
        doCharge=false;
    if(attack==wSword)
    {
        if(!(attackclk==SWORDCHARGEFRAME && isWpnPressed(itype_sword)))
            doCharge=false;
        else if(charging<=normalcharge)
        {
            if(itemid<0 || !checkmagiccost(itemid))
                doCharge=false;
        }
    }
    else if(attack==wHammer)
    {
        if(q30_active() && attackclk==HAMMERCHARGEFRAME && charging>=normalcharge && q30_hz()>0 && !q30_version_rule(591))
            ;   // 2.55/3.0: let go in the air, the hammer waits for the ground (qr_QUAKE_HAMMER_IN_AIR off)
        else if(!(attackclk==HAMMERCHARGEFRAME && isWpnPressed(itype_hammer)))
            doCharge=false;
        else if(charging<=normalcharge)
        {
            if(itemid<0 || !checkmagiccost(itemid))
                doCharge=false;
        }
    }
    else
        doCharge=false;
    
    // Now work out the magic cost
    itemid = current_item_id(attack==wHammer ? itype_quakescroll : itype_spinscroll);
    
    // charging up weapon...
    //
    if(doCharge)
    {
        // Increase charging while holding down button.
        if(spins==0 && charging<magiccharge)
            charging++;
            
        // Once a charging threshold is reached, play the sound.
        // (2.55/3.0: the scroll's second use sound, and one with flag 1 is paid for on release)
        if(charging==normalcharge)
        {
            if(!q30_active() || (itemid > -1 && !(itemsbuf[itemid].flags & ITEM_FLAG1)))
                paymagiccost(itemid);

            if(!q30_active())
                sfx(WAV_ZN1CHARGE,pan(int(x)));
            else if(itemid > -1)
                sfx(q30_item_usesound2(itemid),pan(int(x)));
        }
        else if(charging==magiccharge)
        {
            itemid = q30_active() ? q30_scroll2 : current_item_id(attack==wHammer ? itype_quakescroll2 : itype_spinscroll2);
            
            if(itemid>-1 && checkmagiccost(itemid))
            {
                if(!q30_active() || !(itemsbuf[itemid].flags & ITEM_FLAG1))
                    paymagiccost(itemid);

                charging++; // charging>magiccharge signifies a successful supercharge.
                sfx(q30_active() ? q30_item_usesound2(itemid) : WAV_ZN1CHARGE2,pan(int(x)));
            }
        }
    }
    else if(attack==wCByrna && byrnaid!=-1)
    {
        if(!(itemsbuf[byrnaid].wpn))
        {
            attack = wNone;
            return startwpn(attackid); // Beam if the Byrna stab animation WASN'T used.
        }
        
        bool beamcount = false;
        
        for(int i=0; i<Lwpns.Count(); i++)
        {
            weapon *w = ((weapon*)Lwpns.spr(i));
            
            if(w->id==wCByrna)
            {
                beamcount = true;
                break;
            }
        }
        
        // If beams already deployed, remove them
        if(!attackclk && beamcount)
        {
            return startwpn(attackid); // Remove beams instantly
        }
        
        // Otherwise, continue
        ++attackclk;
    }
    else
    {
        ++attackclk;
        
        if(attackclk==SWORDCHARGEFRAME && charging>0 && !tapping)  //Signifies a tapped enemy
        {
            ++attackclk; // Won't continue charging
            charging=0;
        }
        
        // Faster if spinning.
        if(spins>0)
            ++attackclk;
            
        // Even faster if hurricane spinning.
        if(spins>5)
            attackclk+=2;
            
        // If at a charging threshold, do a charged attack.
        if(charging>=normalcharge && (attack!=wSword || attackclk>=SWORDCHARGEFRAME) && !tapping)
        {
            if(q30_active())
            {
                if(attack==wSword || (attack==wHammer && sideviewhammerpound()))
                    q30_charged_attack(charging>magiccharge && q30_scroll2>-1, q30_scroll, q30_scroll2);
            }
            else if(attack==wSword)
            {
                spins=(charging>magiccharge ? (itemsbuf[current_item_id(itype_spinscroll2)].misc1*4)-3
                       : (itemsbuf[current_item_id(itype_spinscroll)].misc1*4)+1);
                attackclk=1;
                sfx(itemsbuf[current_item_id(spins>5 ? itype_spinscroll2 : itype_spinscroll)].usesound,pan(int(x)));
            }
            /*
            else if(attack==wWand)
            {
                //Not reachable.. yet
                spins=1;
            }
            */
            else if(attack==wHammer && sideviewhammerpound())
            {
                spins=1; //signifies the quake hammer
                bool super = (charging>magiccharge && current_item(itype_quakescroll2));
                sfx(itemsbuf[current_item_id(super ? itype_quakescroll2 : itype_quakescroll)].usesound,pan(int(x)));
                quakeclk=(itemsbuf[current_item_id(super ? itype_quakescroll2 : itype_quakescroll)].misc1);

                // general area stun
                for(int i=0; i<GuyCount(); i++)
                {
                    if(!isflier(GuyID(i)))
                    {
                        StunGuy(i,(itemsbuf[current_item_id(super ? itype_quakescroll2 : itype_quakescroll)].misc2)-
                                distance(x,y,GuyX(i),GuyY(i)));
                    }
                }
            }
        }
        else if(tapping && attackclk<SWORDCHARGEFRAME && charging<magiccharge)
            charging++;
            
        if(!isWpnPressed(attack==wFire ? itype_candle : attack==wCByrna ? itype_cbyrna : attack==wWand ? itype_wand : attack==wHammer ? itype_hammer : itype_sword))
            charging=0;
            
        if(attackclk>=SWORDCHARGEFRAME)
            tapping = false;
    }
    
    if(attackclk==1 && attack==wFire && candleid!=-1 && !(itemsbuf[candleid].wpn))
    {
        return startwpn(attackid); // Flame if the Candle stab animation WASN'T used.
    }
    
    int crossid = current_item_id(itype_crossscroll);  //has Cross Beams scroll
    
    if(attackclk==13 || (attackclk==7 && spins>1 && crossid >=0 && checkmagiccost(crossid)))
    {
    
        int wpnid = (directWpn>-1 && itemsbuf[directWpn].family==itype_sword) ? directWpn : current_item_id(itype_sword);
        int64_t templife = wpnid>=0? itemsbuf[wpnid].misc1 : 0;
        
        if(wpnid>=0 && itemsbuf[wpnid].flags & ITEM_FLAG1)
        {
            templife=templife*game->get_maxlife();
            templife=templife/100;
        }
        else
        {
            templife*=zc_hp_per_heart();
        }
        
        bool normalbeam = (game->get_life()+(get_bit(quest_rules,qr_QUARTERHEART)?((zc_hp_per_heart()/4)-1):((zc_hp_per_heart()/2)-1))>=templife);
        int perilid = current_item_id(itype_perilscroll);
        bool perilbeam = (perilid>=0 && wpnid>=0 && game->get_life()<=itemsbuf[perilid].misc1*zc_hp_per_heart()
                          && checkmagiccost(perilid)
                          // Must actually be able to shoot sword beams
                          && ((itemsbuf[wpnid].flags & ITEM_FLAG1)
                              || itemsbuf[wpnid].misc1 <= game->get_maxlife()/zc_hp_per_heart()));
                              
        if(attack==wSword && !tapping && (perilbeam || normalbeam))
        {
            if(attackclk==7)
                paymagiccost(crossid); // Pay the Cross Beams magic cost.
                
            if(perilbeam && !normalbeam)
                paymagiccost(perilid); // Pay the Peril Beam magic cost.
                
            // TODO: Something that would be cheap but disgraceful to hack in at this point is
            // a way to make the peril/cross beam item's power stat influence the strength
            // of the peril/cross beam...
            startwpn(attackid);
        }
        else if(attack==wSword && !tapping)
            q30_paid_swing &= ~Q30_PAID_SWORD;  // (2.55/3.0: no beam came of this swing)
        
        if(attack==wWand)
            startwpn(attackid); // Flame if the Wand stab animation WAS used (it always is).
            
        if(attack==wFire && candleid!=-1 && itemsbuf[candleid].wpn) // Flame if the Candle stab animation WAS used.
            startwpn(attackid);
            
        if(attack==wCByrna && byrnaid!=-1 && itemsbuf[byrnaid].wpn) // Beam if the Byrna stab animation WAS used.
            startwpn(attackid);
    }
    
    if(attackclk==14)
        lstep = s;
        
    return true;
}

bool LinkClass::can_attack()
{
    if(q30_link_stunned() || q30_using_active_shield(-1))    // (2.55/3.0: not with a shield raised)
        return false;

if(action==hopping || (action==swimming && !q30_is_side_swim()) || action==freeze ||
            (action==attacking && (attack!=wSword || attack!=wWand || !get_bit(quest_rules,qr_QUICKSWORD)) && charging!=0) || spins>0)
    {
        return false;
    }
    
    int r = (isdungeon()) ? 16 : 0;
    int r2 = get_bit(quest_rules, qr_NOBORDER) ? 0 : 8;
    
    if(!get_bit(quest_rules, qr_ITEMSONEDGES)) switch(dir)
        {
        case up:
        case down:
            return !(y<(r2+r) || y>(160-r-r2));
            
        case left:
        case right:
            return !(x<(r2+r) || x>(240-r-r2));
        }
        
    return true;
}

bool isRaftFlag(int flag)
{
    return (flag==mfRAFT || flag==mfRAFT_BRANCH || flag==mfRAFT_BOUNCE);
}

void do_lens()
{
	if ( QHeader.zelda_version <= 0x210 ){
		do_210_lens();
		return;
	}
	
    int wpnPressed = getWpnPressed(itype_lens);
	int itemid = lensid >= 0 ? lensid : wpnPressed>0 ? wpnPressed : Link.getLastLensID()>0 ? Link.getLastLensID() : current_item_id(itype_lens);
	
	if(q30_active() && lensid < 0 && itemid >= 0 && q30_on_cooldown(itemid))  // (2.55/3.0, upstream)
	    itemid = -1;

	if(itemid<0)
	return;
	
	// (2.55/3.0: a lens immune to jinxes works through them)
	const bool q30_jinxed = q30_active() ? !q30_item_jinx_ok(itemid, false) : LinkItemClk() != 0;

	if(isWpnPressed(itype_lens) && !q30_jinxed && !lensclk && checkmagiccost(itemid))
	{
		if(lensid<0)
		{
		    lensid=itemid;
		    if(itemsbuf[itemid].family == itype_lens)
			Link.setLastLensID(itemid);
		    if(get_bit(quest_rules,qr_MORESOUNDS)) sfx(itemsbuf[itemid].usesound);
		}
		
		paymagiccost(itemid, true);     // (2.55/3.0: its cost's timer is how often it's paid, below)
		
		if(itemid>=0 && itemsbuf[itemid].script != 0 && !did_scriptl && !q30_item_script_busy(itemid))
		{
		    q30_use_item_script(itemid);
		    did_scriptl=true;
		}
		
		const Q30ItemRec *q30_rec = q30_active() ? q30_item_rec(itemid) : NULL;
		lensclk = (q30_rec && q30_rec->magiccosttimer[0]) ? q30_rec->magiccosttimer[0] : 12;
	}
	else
	{
		did_scriptl=false;
		
		// (2.55/3.0: what was paid for is used up first: it goes off as its clock runs out)
		if(lensid>-1 && (q30_active() ? !lensclk : !(isWpnPressed(itype_lens) && !LinkItemClk() && checkmagiccost(itemid))))
		{
		    q30_start_cooldown(lensid);    // (2.55/3.0: as it goes off, upstream)
		    lensid=-1;
		    lensclk = 0;
		    
		    if(get_bit(quest_rules,qr_MORESOUNDS)) sfx(WAV_ZN1LENSOFF);
		}
	}
}

void do_210_lens()
{
    int itemid = lensid >= 0 ? lensid : directWpn>-1 ? directWpn : current_item_id(itype_lens);
    
    if(itemid<0)
        return;
        
    if(isWpnPressed(itype_lens) && !LinkItemClk() && !lensclk && checkmagiccost(itemid))
    {
        if(lensid<0)
        {
            lensid=itemid;
            
            if(get_bit(quest_rules,qr_MORESOUNDS)) sfx(itemsbuf[itemid].usesound);
        }
        
        paymagiccost(itemid);
        
        if(itemid>=0 && itemsbuf[itemid].script != 0 && !did_scriptl && !q30_item_script_busy(itemid))
        {
            q30_use_item_script(itemid);
            did_scriptl=true;
        }
        
        lensclk = 12;
    }
    else
    {
        did_scriptl=false;
        
        if(lensid>-1 && !(isWpnPressed(itype_lens) && !LinkItemClk() && checkmagiccost(itemid)))
        {
            lensid=-1;
            lensclk = 0;
            
            if(get_bit(quest_rules,qr_MORESOUNDS)) sfx(WAV_ZN1LENSOFF);
        }
    }
}

void LinkClass::do_hopping()
{
    do_lens();
    
    if(hopclk==0xFF) //|| (diagonalMovement && hopclk >= 0xFF) ))                                         // swimming
			//Possible fix for exiting water in diagonal movement. -Z
    {
        if(q30_active())
            q30_tick_diving();      // 2.55/3.0: the flippers' button and dive length
        else if(diveclk>0)
            --diveclk;
        else if(DrunkrAbtn())
        {
            bool global_diving=q30_no_diving();     // (2.55/3.0: the flippers' flag 1)
            bool screen_diving=(tmpscr->flags5&fTOGGLEDIVING) != 0;
            
            if(global_diving==screen_diving)
                diveclk=80;
        }
        
        if((!(int(x)&7) && !(int(y)&7)) || diagonalMovement || q30_no_gridlock())
        {
            q30_set_swim();
            hopclk = 0;

            if(!q30_is_side_swim())
            {
                charging = attackclk = 0;
                tapping = false;
            }
        }
        else
        {
            linkstep();
            
            if(diveclk<=30 || (frame&1))
            {
                switch(dir)
                {
                case up:
                    y -= 1;
                    break;
                    
                case down:
                    y += 1;
                    break;
                    
                case left:
                    x -= 1;
                    break;
                    
                case right:
                    x += 1;
                    break;
                }
            }
        }
    }
    else                                                      // hopping in or out (need to separate the cases...)
    {
        // (2.55/3.0's quick solid water hops go at Link's walking speed: in every 100 frames the
        // step rate's number of pixels, animated once a frame; any other hop a pixel a frame)
        int q30_hop_steps = 1;

        if(q30_fast_water_hops())
        {
            const int rate = q30_steprate + q30_step_boost, f = (frame - q30_game_frame_base) % 100;
            q30_hop_steps = ((f + 1) * rate) / 100 - (f * rate) / 100;
        }

        if(diagonalMovement||q30_no_gridlock())
        for(int q30_hop = 0; q30_hop < q30_hop_steps; ++q30_hop)
        {
            auto linkstep = [&]() { if(!q30_hop) this->linkstep(); };

            if(hopclk==1) //hopping out
		    //>= 1 possible fix for getting stuck on land edges. 
		//No, this is not a clock. it's a type. 1 == out, 2 == in. 
            {
                if(hopdir!=-1) dir=hopdir;
                
                landswim=0;
                
                if(dir==up)
                {
                    linkstep();
                    linkstep();
                    int sidestep=0;
                    
                    if(iswater(MAPCOMBO(x,y+(bigHitbox?0:8)-1)) && !iswater(MAPCOMBO(x+8,y+(bigHitbox?0:8)-1)) && !iswater(MAPCOMBO(x+15,y+(bigHitbox?0:8)-1)))
                        sidestep=1;
                    else if(!iswater(MAPCOMBO(x,y+(bigHitbox?0:8)-1)) && !iswater(MAPCOMBO(x+7,y+(bigHitbox?0:8)-1)) && iswater(MAPCOMBO(x+15,y+(bigHitbox?0:8)-1)))
                        sidestep=2;
                        
                    if(sidestep==1) x++;
                    else if(sidestep==2) x--;
                    else y--;
                    
                    if(!iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&!iswater(MAPCOMBO(int(x),int(y)+15)))
                    {
                        hopclk=0;
                        diveclk=0;
                        action=none;
                        hopdir=-1;
                    }
                }
                
                if(dir==down)
                {
                    linkstep();
                    linkstep();
                    int sidestep=0;
                    
                    if(iswater(MAPCOMBO(x,y+16)) && !iswater(MAPCOMBO(x+8,y+16)) && !iswater(MAPCOMBO(x+15,y+16)))
                        sidestep=1;
                    else if(!iswater(MAPCOMBO(x,y+16)) && !iswater(MAPCOMBO(x+7,y+16)) && iswater(MAPCOMBO(x+15,y+16)))
                        sidestep=2;
                        
                    if(sidestep==1) x++;
                    else if(sidestep==2) x--;
                    else y++;
                    
                    if(!iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&!iswater(MAPCOMBO(int(x),int(y)+15)))
                    {
                        hopclk=0;
                        diveclk=0;
                        action=none;
                        hopdir=-1;
                    }
                }
                
                if(dir==left)
                {
                    linkstep();
                    linkstep();
                    int sidestep=0;
                    
                    if(iswater(MAPCOMBO(x-1,y+(bigHitbox?0:8))) && !iswater(MAPCOMBO(x-1,y+(bigHitbox?8:12))) && !iswater(MAPCOMBO(x-1,y+15)))
                        sidestep=1;
                    else if(!iswater(MAPCOMBO(x-1,y+(bigHitbox?0:8))) && !iswater(MAPCOMBO(x-1,y+(bigHitbox?7:11))) && iswater(MAPCOMBO(x-1,y+15)))
                        sidestep=2;
                        
                    if(sidestep==1) y++;
                    else if(sidestep==2) y--;
                    else x--;
                    
                    if(!iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&!iswater(MAPCOMBO(int(x)+15,int(y)+8)))
                    {
                        hopclk=0;
                        diveclk=0;
                        action=none;
                        hopdir=-1;
                    }
                }
                
                if(dir==right)
                {
                    linkstep();
                    linkstep();
                    int sidestep=0;
                    
                    if(iswater(MAPCOMBO(x+16,y+(bigHitbox?0:8))) && !iswater(MAPCOMBO(x+16,y+(bigHitbox?8:12))) && !iswater(MAPCOMBO(x+16,y+15)))
                        sidestep=1;
                    else if(!iswater(MAPCOMBO(x+16,y+(bigHitbox?0:8))) && !iswater(MAPCOMBO(x+16,y+(bigHitbox?7:11))) && iswater(MAPCOMBO(x+16,y+15)))
                        sidestep=2;
                        
                    if(sidestep==1) y++;
                    else if(sidestep==2) y--;
                    else x++;
                    
                    if(!iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&!iswater(MAPCOMBO(int(x)+15,int(y)+8)))
                    {
                        hopclk=0;
                        diveclk=0;
                        action=none;
                        hopdir=-1;
                    }
                }
            }
            
            if(hopclk==2) //hopping in
            {
                landswim=0;
                
                if(dir==up)
                {
                    linkstep();
                    linkstep();
                    int sidestep=0;
                    
                    if(!iswater(MAPCOMBO(x,y+(bigHitbox?0:8)-1)) && iswater(MAPCOMBO(x+8,y+(bigHitbox?0:8)-1)) && iswater(MAPCOMBO(x+15,y+(bigHitbox?0:8)-1)))
                        sidestep=1;
                    else if(iswater(MAPCOMBO(x,y+(bigHitbox?0:8)-1)) && iswater(MAPCOMBO(x+7,y+(bigHitbox?0:8)-1)) && !iswater(MAPCOMBO(x+15,y+(bigHitbox?0:8)-1)))
                        sidestep=2;
                        
                    if(sidestep==1) x++;
                    else if(sidestep==2) x--;
                    else y--;
                    
                    if(iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&iswater(MAPCOMBO(int(x),int(y)+15)))
                    {
                        hopclk=0xFF;
                        diveclk=0;
                        q30_set_swim();
                    }
                }
                
                if(dir==down)
                {
                    linkstep();
                    linkstep();
                    int sidestep=0;
                    
                    if(!iswater(MAPCOMBO(x,y+16)) && iswater(MAPCOMBO(x+8,y+16)) && iswater(MAPCOMBO(x+15,y+16)))
                        sidestep=1;
                    else if(iswater(MAPCOMBO(x,y+16)) && iswater(MAPCOMBO(x+7,y+16)) && !iswater(MAPCOMBO(x+15,y+16)))
                        sidestep=2;
                        
                    if(sidestep==1) x++;
                    else if(sidestep==2) x--;
                    else y++;
                    
                    if(iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&iswater(MAPCOMBO(int(x),int(y)+15)))
                    {
                        hopclk=0xFF;
                        diveclk=0;
                        reset_swordcharge();
                        q30_set_swim();
                    }
                }
                
                if(dir==left)
                {
                    linkstep();
                    linkstep();
                    int sidestep=0;
                    
                    if(!iswater(MAPCOMBO(x-1,y+(bigHitbox?0:8))) && iswater(MAPCOMBO(x-1,y+(bigHitbox?8:12))) && iswater(MAPCOMBO(x-1,y+15)))
                        sidestep=1;
                    else if(iswater(MAPCOMBO(x-1,y+(bigHitbox?0:8))) && iswater(MAPCOMBO(x-1,y+(bigHitbox?7:11))) && !iswater(MAPCOMBO(x-1,y+15)))
                        sidestep=2;
                        
                    if(sidestep==1) y++;
                    else if(sidestep==2) y--;
                    else x--;
                    
                    if(iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&iswater(MAPCOMBO(int(x)+15,int(y)+8)))
                    {
                        hopclk=0xFF;
                        diveclk=0;
                        q30_set_swim();
                    }
                }
                
                if(dir==right)
                {
                    linkstep();
                    linkstep();
                    
                    int sidestep=0;
                    
                    if(!iswater(MAPCOMBO(x+16,y+(bigHitbox?0:8))) && iswater(MAPCOMBO(x+16,y+(bigHitbox?8:12))) && iswater(MAPCOMBO(x+16,y+15)))
                        sidestep=1;
                    else if(iswater(MAPCOMBO(x+16,y+(bigHitbox?0:8))) && iswater(MAPCOMBO(x+16,y+(bigHitbox?7:11))) && !iswater(MAPCOMBO(x+16,y+15)))
                        sidestep=2;
                        
                    if(sidestep==1) y++;
                    else if(sidestep==2) y--;
                    else x++;
                    
                    if(iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&iswater(MAPCOMBO(int(x)+15,int(y)+8)))
                    {
                        hopclk=0xFF;
                        diveclk=0;
                        q30_set_swim();
                    }
                }
            }
            
        }
        else
        {
            if(dir<left ? !(int(x)&7) && !(int(y)&15) : !(int(x)&15) && !(int(y)&7))
            {
                action = none;
                hopclk = 0;
                diveclk = 0;
                
                if(iswater(MAPCOMBO(int(x),int(y)+8)))
                {
                    // hopped in
                    attackclk = charging = spins = 0;
                    q30_set_swim();
                }
            }
            else
            {
                linkstep();
                linkstep();
                
                if(++link_count>(16*link_animation_speed))
                    link_count=0;
                    
                int xofs2 = int(x)&15;
                int yofs2 = int(y)&15;
                int s = 1 + (frame&1);
                
                switch(dir)
                {
                case up:
                    if(yofs2<3 || yofs2>13) --y;
                    else y-=s;
                    
                    break;
                    
                case down:
                    if(yofs2<3 || yofs2>13) ++y;
                    else y+=s;
                    
                    break;
                    
                case left:
                    if(xofs2<3 || xofs2>13) --x;
                    else x-=s;
                    
                    break;
                    
                case right:
                    if(xofs2<3 || xofs2>13) ++x;
                    else x+=s;
                    
                    break;
                }
            }
        }
    }
}

void LinkClass::do_rafting()
{
    int q30_raft_px = 1;    // pixels a step

    if(toogam)
    {
        action=none;
        return;
    }
    
    do_lens();
    
    linkstep();

    if(q30_active())    // 2.55/3.0: the raft's attribute 1 is its speed
    {
        const int raft = current_item_id(itype_raft);
        int step = raft < 0 ? 1 : vbound((int)itemsbuf[raft].misc1, -8, 5);
        const int every = step < 0 ? 1 << -step : 1;    // negative: a pixel each 2, 4, 8, ... frames

        if(step < 0)
            step = 1;

        if(step > 1)    // 2, 4, 8 or 16 pixels a frame, in places that far apart
        {
            q30_raft_px = 1 << (step - 1);
            x = int(x) & ~(q30_raft_px - 1);
            y = int(y) & ~(q30_raft_px - 1);
        }

        q30_raft_clk = (q30_raft_clk + 1) & 255;

        if(!step || q30_raft_clk % every)
            return;
    }
    
    if(!(int(x)&15) && !(int(y)&15))
    {
        // this sections handles switching to raft branches
        if((MAPFLAG(x,y)==mfRAFT_BRANCH||MAPCOMBOFLAG(x,y)==mfRAFT_BRANCH))
        {
            if(dir!=down && DrunkUp() && (isRaftFlag(nextflag(x,y,up,false))||isRaftFlag(nextflag(x,y,up,true))))
            {
                dir = up;
                goto skip;
            }
            
            if(dir!=up && DrunkDown() && (isRaftFlag(nextflag(x,y,down,false))||isRaftFlag(nextflag(x,y,down,true))))
            {
                dir = down;
                goto skip;
            }
            
            if(dir!=right && DrunkLeft() && (isRaftFlag(nextflag(x,y,left,false))||isRaftFlag(nextflag(x,y,left,true))))
            {
                dir = left;
                goto skip;
            }
            
            if(dir!=left && DrunkRight() && (isRaftFlag(nextflag(x,y,right,false))||isRaftFlag(nextflag(x,y,right,true))))
            {
                dir = right;
                goto skip;
            }
        }
        else if((MAPFLAG(x,y)==mfRAFT_BOUNCE||MAPCOMBOFLAG(x,y)==mfRAFT_BOUNCE))
        {
            if(dir == left) dir = right;
            else if(dir == right) dir = left;
            else if(dir == up) dir = down;
            else if(dir == down) dir = up;
        }
        
        
        if(!isRaftFlag(nextflag(x,y,dir,false))&&!isRaftFlag(nextflag(x,y,dir,true)))
        {
            if(dir<left) //going up or down
            {
                if((isRaftFlag(nextflag(x,y,right,false))||isRaftFlag(nextflag(x,y,right,true))))
                    dir=right;
                else if((isRaftFlag(nextflag(x,y,left,false))||isRaftFlag(nextflag(x,y,left,true))))
                    dir=left;
                else if(y>0 && y<160)
                    action=none;
            }
            else //going left or right
            {
                if((isRaftFlag(nextflag(x,y,down,false))||isRaftFlag(nextflag(x,y,down,true))))
                    dir=down;
                else if((isRaftFlag(nextflag(x,y,up,false))||isRaftFlag(nextflag(x,y,up,true))))
                    dir=up;
                else if(x>0 && x<240)
                    action=none;
            }
        }
    }
    
skip:

    switch(dir)
    {
    case up:
        if(int(x)&15)
        {
            if(int(x)&8)
                x++;
            else x--;
        }
        else	y -= q30_raft_px;
        
        break;
        
    case down:
        if(int(x)&15)
        {
            if(int(x)&8)
                x++;
            else x--;
        }
        else y += q30_raft_px;
        
        break;
        
    case left:
        if(int(y)&15)
        {
            if(int(y)&8)
                y++;
            else y--;
        }
        else x -= q30_raft_px;
        
        break;
        
    case right:
        if(int(y)&15)
        {
            if(int(y)&8)
                y++;
            else y--;
        }
        else x += q30_raft_px;
        
        break;
    }
}

// 2.55/3.0 (upstream's newmove_slide): his step of dx, dy (0 and 0 with no way held) on icy floor, which it
// changes to the slide's. False: he isn't on ice, or hasn't qr_NEW_HERO_MOVEMENT2's walk, the only one that slides.
bool LinkClass::q30_ice_step(double dx, double dy, int push)
{
    if(!q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) || !q30_ice_slide(dx, dy, (q30_steprate + q30_step_boost) / 100.0))
        return false;

    if(!dx && !dy)
        return true;

    if(action != swimming)
    {
        linkstep();

        if(charging == 0 && spins == 0 && q30_hz() == 0 && action == none && !(isSideview() && !ON_SIDEPLATFORM && !q30_on_svladder))
            action = walking;

        if(++link_count > (16 * link_animation_speed))
            link_count = 0;
    }
    else if(!(frame & 1))
        linkstep();

    if(charging != 0 && attack == wHammer)
        return true;

    if(!q30_move_xy(dx, dy, true))
        pushing = push + 1;

    x = fix(floor(double(x) * 10000 + 0.5) / 10000);
    y = fix(floor(double(y) * 10000 + 0.5) / 10000);
    return true;
}

// ... in a frame he can't walk in, an attack's or a stunned one (upstream's movehero(false)): he slides on, unless
// qr_PAUSE_ICE_SLIDING_WHILE_ATTACKING holds him while he attacks
void LinkClass::q30_slide_on(int push)
{
    if(q30_active() && q30_ice_sliding() && action != rafting && !(action == attacking && q30_quest_rule(573)))
        q30_ice_step(0, 0, push);
}

// Where Link got off the raft last (upstream's raftwarpx and raftwarpy; -1: he has left it since): a dock there
// doesn't take him in another direction again (qr_BETTER_RAFT)
static int g_raft_x = -1, g_raft_y = -1;

void LinkClass::movelink()
{
    int xoff=int(x)&7;
    int yoff=int(y)&7;
    if(q30_no_gridlock())
    {
        xoff=0;
        yoff=0;
    }
    int push=pushing;
    int oldladderx=-1000, oldladdery=-1000; // moved here because linux complains "init crosses goto ~Koopa
    pushing=0;

    if(q30_active() && !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))
        q30_ice_stop();

    if(q30_autowalk_frame() || q30_conv_walk())     // (3.0: a "Cutscene Effects" combo walks him; 2.55/3.0: a flag 6 conveyor)
    {
        q30_ice_stop();
        return;
    }

    if(q30_link_stunned())
    {
        q30_slide_on(push);
        return;
    }

    if(q30_pit_slide())     // 2.55/3.0 pits: the fall, or a pull he can't fight (upstream's pitslide)
        return;

    if(q30_active())
        q30_tick_diving();          // 2.55/3.0: the flippers' button and dive length
    else if(diveclk>0)
    {
        --diveclk;
    }
    else if(action==swimming && !q30_can_side_swim())
    {
        bool global_diving=q30_no_diving();     // (2.55/3.0: the flippers' flag 1)
        bool screen_diving=(tmpscr->flags5&fTOGGLEDIVING) != 0;
        
        if(DrunkrAbtn()&&(global_diving==screen_diving))
        {
            diveclk=80;
        }
    }
    
    if(action==rafting)
    {
        do_rafting();
        
        if(action==rafting)
        {
            return;
        }
        
        g_raft_x = int(x);
        g_raft_y = int(y);
        setEntryPoints(x,y);
    }
    
    int olddirectwpn = directWpn; // To be reinstated if startwpn() fails
    int btnwpn = -1;
    
    //&0xFFF removes the "bow & arrows" bitmask
    //The Quick Sword is allowed to interrupt attacks.
    // (2.55/3.0: the Quick Sword is the swinging sword's or wand's flag 5)
    if((!attackclk && action!=attacking) || ((attack==wSword || attack==wWand) &&
        q30_quick_sword((directWpn>-1 && (itemsbuf[directWpn].family==itype_sword || itemsbuf[directWpn].family==itype_wand))
                        ? directWpn : current_item_id(attack==wSword ? itype_sword : itype_wand))))
    {
        if(DrunkrBbtn())
        {
            btnwpn=getItemFamily(itemsbuf,Bwpn&0xFFF);
            dowpn = Bwpn&0xFFF;
            directWpn = directItemB;
        }
        else if(DrunkrAbtn())
        {
            btnwpn=getItemFamily(itemsbuf,Awpn&0xFFF);
            dowpn = Awpn&0xFFF;
            directWpn = directItemA;
        }
        else if(q30_use_x_button() && Xwpn > 0 && rEx1btn())
        {
            btnwpn=getItemFamily(itemsbuf,Xwpn&0xFFF);
            dowpn = Xwpn&0xFFF;
            directWpn = directItemX;
        }
        else if(q30_use_y_button() && Ywpn > 0 && rEx2btn())
        {
            btnwpn=getItemFamily(itemsbuf,Ywpn&0xFFF);
            dowpn = Ywpn&0xFFF;
            directWpn = directItemY;
        }
        
        if(directWpn > 255) directWpn = 0;

        // 2.55/3.0: an item "disabled in sideview water" acts as if its button wasn't pressed
        if(btnwpn > -1 && q30_is_side_swim() && q30_item_flag(directWpn > -1 ? directWpn : dowpn, 1UL << 25))
        {
            directWpn = olddirectwpn;
            btnwpn = -1;
            dowpn = -1;
        }

        // 2.55/3.0: so does an item on cooldown (upstream's can_be_used)
        if(btnwpn > -1 && q30_active() && q30_on_cooldown(directWpn > -1 ? directWpn : dowpn > -1 ? dowpn : current_item_id(btnwpn)))
        {
            directWpn = olddirectwpn;
            btnwpn = -1;
            dowpn = -1;
            did_scriptb = false;
        }

        // The Quick Sword only allows repeated sword or wand swings.
        if(action==attacking && ((attack==wSword && btnwpn!=itype_sword) || (attack==wWand && btnwpn!=itype_wand)))
            btnwpn=-1;
    }
    
    // (2.55/3.0: an item flagged immune to jinxes works through them, upstream's checkitem_jinx)
    if(can_attack() && (directWpn>-1 ? itemsbuf[directWpn].family==itype_sword : current_item(itype_sword)) && q30_item_jinx_ok(directWpn>-1 ? directWpn : current_item_id(itype_sword), true) && btnwpn==itype_sword && charging==0)
    {
        
        attackid=directWpn>-1 ? directWpn : current_item_id(itype_sword);
	if(q30_active() ? !q30_swing_refused(attackid, Q30_PAID_SWORD) : (checkmagiccost(attackid) || (get_bit(extra_rules, er_MAGICCOSTSWORD) == 0)))
		//2.50.2 quests may have had a magic cost only on sword beams. Need to add this to the Item Editor in 2.54+ 
		//as a flag on sword class items (Beams Use Magic, Sword Blade Uses Magic)
	{
		action=attacking;
		attack=wSword;
		attackclk=0;
		q30_start_cooldown(attackid);    // (2.55/3.0: the sword's cooldown starts as it swings, upstream)
		sfx(itemsbuf[(q30_active() || directWpn>-1) ? attackid : current_item_id(itype_sword)].usesound, pan(int(x)));
        
		if(dowpn>-1 && itemsbuf[dowpn].script!=0 && !did_scripta && !q30_item_script_busy(dowpn))
		{
			if(!checkmagiccost(dowpn))
				q30_item_error();	// (2.55/3.0)
			else
			{
				q30_use_item_script(dowpn);
				did_scripta=true;
			}
		}
	}
    }
    else
    {
        did_scripta=false;
    }
    
    int wx=x;
    int wy=y-q30_fz();
    
    switch(dir)
    {
    case up:
        wy-=16;
        break;
        
    case down:
        wy+=16;
        break;
        
    case left:
        wx-=16;
        break;
        
    case right:
        wx+=16;
        break;
    }
    
    do_lens();
    
    WalkflagInfo info;
    
    if(can_attack() && (btnwpn>itype_sword ? q30_item_jinx_ok(directWpn>-1 ? directWpn : current_item_id(btnwpn), false) : itemclk==0) && btnwpn>itype_sword && charging==0 && btnwpn!=itype_rupee) // This depends on item 0 being a rupee...
    {
        bool paidmagic = false;
        
        if(btnwpn==itype_wand && (directWpn>-1 ? (!item_disabled(directWpn) ? itemsbuf[directWpn].family==itype_wand : false) : current_item(itype_wand)))
        {
            attackid=directWpn>-1 ? directWpn : current_item_id(itype_wand);

            if(!q30_swing_refused(attackid, Q30_PAID_WAND))
            {
                action=attacking;
                attack=wWand;
                attackclk=0;
                q30_start_cooldown(attackid);   // (2.55/3.0, upstream)
            }
        }
        else if((btnwpn==itype_hammer)&&!(action==attacking && attack==wHammer)
                && (directWpn>-1 ? (!item_disabled(directWpn) ? itemsbuf[directWpn].family==itype_hammer : false) : current_item(itype_hammer)) && !checkmagiccost(dowpn) && q30_active())
            q30_item_error();   // (2.55/3.0: a hammer Link can't pay for isn't used otherwise)
        else if((btnwpn==itype_hammer)&&!(action==attacking && attack==wHammer)
                && (directWpn>-1 ? (!item_disabled(directWpn) ? itemsbuf[directWpn].family==itype_hammer : false) : current_item(itype_hammer)) && checkmagiccost(dowpn))
        {
            paymagiccost(dowpn);
            q30_start_cooldown(dowpn);      // (2.55/3.0, upstream)
            paidmagic = true;
            action=attacking;
            attack=wHammer;
            attackid=directWpn>-1 ? directWpn : current_item_id(itype_hammer);
            attackclk=0;
        }
        else if((btnwpn==itype_candle)&&!(action==attacking && attack==wFire)
                && (directWpn>-1 ? (!item_disabled(directWpn) ? itemsbuf[directWpn].family==itype_candle : false) : current_item(itype_candle)))
        {
            action=attacking;
            attack=wFire;
            attackid=directWpn>-1 ? directWpn : current_item_id(itype_candle);
            attackclk=0;
        }
        else if((btnwpn==itype_cbyrna)&&!(action==attacking && attack==wCByrna)
                && (directWpn>-1 ? (!item_disabled(directWpn) ? itemsbuf[directWpn].family==itype_cbyrna : false) : current_item(itype_cbyrna)))
        {
            attackid=directWpn>-1 ? directWpn : current_item_id(itype_cbyrna);

            if(!q30_swing_refused(attackid, Q30_PAID_BYRNA))
            {
                action=attacking;
                attack=wCByrna;
                attackclk=0;
            }
        }
        else
        {
            paidmagic = startwpn(directWpn>-1 ? directWpn : current_item_id(btnwpn));
            
            if(paidmagic)
            {
                if(action==casting || action==drowning)
                {
                    ;
                }
                else
                {
                    action=attacking;
                    attackclk=0;
                    attack=none;
                    
                    if(btnwpn==itype_brang)
                    {
                        attack=wBrang;
                    }
                }
            }
            else
            {
                // Weapon not started: directWpn should be reset to prev. value.
                directWpn = olddirectwpn;
            }
        }
        
        if(dowpn>-1 && itemsbuf[dowpn].script!=0 && !did_scriptb && !paidmagic && !checkmagiccost(dowpn) && !q30_item_script_busy(dowpn))
            q30_item_error();   // (2.55/3.0)
        else if(dowpn>-1 && itemsbuf[dowpn].script!=0 && !did_scriptb && (paidmagic || checkmagiccost(dowpn)) && !q30_item_script_busy(dowpn))
        {
            // Only charge for magic if item's magic cost wasn't already charged
            // for the item's main use.
            if(!paidmagic && attack!=wWand)
                paymagiccost(dowpn);

            q30_use_item_script(dowpn);
            did_scriptb=true;
        }
        
        if(action==casting || action==drowning)
        {
            return;
        }
    }
    else
    {
        did_scriptb=false;
    }
    
    // 2.55/3.0: up or down onto a sideview ladder (upstream's movehero; a 2.53 quest never asks,
    // as the drunk inputs draw random numbers)
    if(q30_active() && action!=swimming && !q30_is_side_swim() && !q30_on_svladder)
    {
        if(DrunkUp() && q30_can_sv_ladder())
            q30_set_sv_ladder(true);
        else if(DrunkDown() && q30_can_sv_ladder(true))
        {
            y+=1;
            q30_set_sv_ladder(true);
        }
    }

    q30_conv_face();    // (2.55/3.0: a flag 3 conveyor's facing)

    if(attackclk || action==attacking)
    {
        q30_conv_face();
        bool attacked = doattack();
        
        // This section below interferes with script-setting Link->Dir, so it comes after doattack
        if(q30_active() && q30_conv_forcedir > -1 && !spins)
            q30_conv_face();
        else if(!inlikelike && attackclk>4 && (attackclk&3)==0 && charging==0 && spins==0 && !q30_is_side_swim())
        {
            if((xoff==0)||diagonalMovement)
            {
                if(DrunkUp()) dir=up;
                
                if(DrunkDown()) dir=down;
            }
            
            if((yoff==0)||diagonalMovement)
            {
                if(DrunkLeft()) dir=left;
                
                if(DrunkRight()) dir=right;
            }
        }
        
        if(attacked && (charging==0 && spins<=5) && jumping<1 && !q30_is_side_swim())
        {
            q30_slide_on(push);
            return;
        }
        else if(!(attacked))
        {
            // Spin attack - change direction
            if(spins>1)
            {
                spins--;
                
                if(spins%5==0)
                {
                    const int q30_id = (q30_active() && q30_spin_scroll > -1) ? q30_spin_scroll
                                       : current_item_id(spins >5 ? itype_spinscroll2 : itype_spinscroll);

                    if(!q30_active() || q30_id > -1)
                        sfx(itemsbuf[q30_id].usesound,pan(int(x)));
                }
                    
                attackclk=1;
                
                switch(dir)
                {
                case up:
                    dir=left;
                    break;
                    
                case right:
                    dir=up;
                    break;
                    
                case down:
                    dir=right;
                    break;
                    
                case left:
                    dir=down;
                    break;
                }
                
                q30_slide_on(push);
                return;
            }
            else
            {
                spins=0;
            }
            
            action = q30_is_side_swim() ? swimming : none;
            attackclk=0;
            charging=0;
        }
    }

    if(action==walking) //still walking
    {
        if(!DrunkUp() && !DrunkDown() && !DrunkLeft() && !DrunkRight() && !autostep)
        {
            action=(attackclk>0 ? attacking : none);
            link_count=-1;

            if(q30_active())    // 2.55/3.0 ice: he slides on
                q30_ice_step(0, 0, push);

            return;
        }
        
        autostep=false;
        
        if(!diagonalMovement)
        {
            // 2.55/3.0 without qr_NEW_HERO_MOVEMENT: off the grid upstream looks ahead by
            // hero_newstep (1.5 to start; whole pixels as zfix's getInt), trying less where that's
            // blocked and keeping the step that fit; the step itself stays 2.53's
            if(q30_active() && !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT) && !q30_is_side_swim()
               && ((yoff && (dir==up || dir==down)) || (xoff && (dir==left || dir==right))))
            {
                auto px = [](double v) { return (int)(v < 0 ? ceil(v - 0.5) : floor(v + 0.5)); };
                double ts = q30_hero_newstep, tx = double(x), ty = double(y);

                while(true)
                {
                    if(dir==up)
                    {
                        info = walkflag(px(tx), px(ty+(bigHitbox?0:8)-ts), 2, up);
                        if(blockmoving)
                            info = info || walkflagMBlock(px(tx+8), px(ty+(bigHitbox?0:8)-ts));
                    }
                    else if(dir==down)
                    {
                        info = walkflag(px(tx), px(ty+15+ts), 2, down);
                        if(blockmoving)
                            info = info || walkflagMBlock(px(tx+8), px(ty+15+ts));
                    }
                    else if(dir==left)
                        info = walkflag(px(tx-ts), px(ty+(bigHitbox?0:8)), 1, left) || walkflag(px(tx-ts), px(ty+8), 1, left);
                    else
                        info = walkflag(px(tx+15+ts), px(ty+(bigHitbox?0:8)), 1, right) || walkflag(px(tx+15+ts), px(ty+8), 1, right);

                    execute(info);

                    if(!info.isUnwalkable())
                    {
                        q30_hero_newstep = ts;
                        x = tx;
                        y = ty;
                        move(dir);
                        return;
                    }

                    double &tc = (dir==up || dir==down) ? ty : tx;

                    if(tc != (int)tc)
                        tc = floor(tc);
                    else if(ts > 1)
                        ts = (ts != (int)ts) ? floor(ts) : ts - 1;
                    else
                    {
                        action=none;
                        return;
                    }
                }
            }

            if(dir==up&&yoff)
            {
                info = walkflag(x,y+(bigHitbox?0:8)-int(lsteps[int(y)&7]),2,up);
                if(blockmoving)
                    info = info || walkflagMBlock(x+8,y+(bigHitbox?0:8)-int(lsteps[int(y)&7]));
                execute(info);
                
                if(!info.isUnwalkable())
                {
                    move(up);
                }
                else
                {
                    action=none;
                }
                
                return;
            }
            
            if(dir==down&&yoff)
            {
                info = walkflag(x,y+15+int(lsteps[int(y)&7]),2,down);
                if(blockmoving)
                    info = info || walkflagMBlock(x+8,y+15+int(lsteps[int(y)&7]));
                execute(info);
                
                if(!info.isUnwalkable())
                {
                    move(down);
                }
                else
                {
                    action=none;
                }
                
                return;
            }
            
            if(dir==left&&xoff)
            {
                info = walkflag(x-int(lsteps[int(x)&7]),y+(bigHitbox?0:8),1,left) || walkflag(x-int(lsteps[int(x)&7]),y+8,1,left);
                execute(info);
                
                if(!info.isUnwalkable())
                {
                    move(left);
                }
                else
                {
                    action=none;
                }
                
                return;
            }
            
            if(dir==right&&xoff)
            {
                info = walkflag(x+15+int(lsteps[int(x)&7]),y+(bigHitbox?0:8),1,right) || walkflag(x+15+int(lsteps[int(x)&7]),y+8,1,right);
                execute(info);
                
                if(!info.isUnwalkable())
                {
                    move(right);
                }
                else
                {
                    action=none;
                }
                
                return;
            }
        }
	
    } // endif (action==walking)
    
    if((action!=swimming)&&(action!=casting)&&(action!=drowning) && charging==0 && spins==0 && jumping<1 && !q30_is_side_swim())
    {
        action=none;
    }

    if(q30_is_side_swim())      // 2.55/3.0 sideview swimming
    {
        q30_side_swim_move(push);
        return;
    }

    // (with diagonal movement upstream's moveheroOld never looks at the gridlock rule, so
    // qr_NEW_HERO_MOVEMENT alone already means moveOld2's walk at the hero's step rate)
    // (upstream's movehero, or moveheroOld's moveOld2 under qr_NEW_HERO_MOVEMENT, takes a
    // swimming Link too; without either rule he swims as in 2.53)
    if((q30_no_gridlock() || (diagonalMovement && q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT)))
       && (action!=swimming || q30_new_hero_movement()) && action!=casting && action!=drowning && (!(ladderx+laddery) || q30_new_hero_movement()))
    {
        q30_free_walk(push);

        if(q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))
            q30_conv_face();    // (upstream's newmove_slide)

        return;
    }

    if(diagonalMovement)
    {
        switch(holddir)
        {
        case up:
            if(!Up())
            {
                holddir=-1;
            }
            
            break;
            
        case down:
            if(!Down())
            {
                holddir=-1;
            }
            
            break;
            
        case left:
            if(!Left())
            {
                holddir=-1;
            }
            
            break;
            
        case right:
            if(!Right())
            {
                holddir=-1;
            }
            
            break;
            
        default:
            break;
        } //end switch
        
        if(DrunkUp()&&(holddir==-1||holddir==up))
        {
            if(isdungeon() && (x<=26 || x>=214) && !get_bit(quest_rules,qr_FREEFORM) && !toogam)
            {
            }
            else
            {
                if(charging==0 && spins==0)
                {
                    dir=up;
                }
                
                holddir=up;
                
                if(DrunkRight()&&shiftdir!=left)
                {
                    shiftdir=right;
                }
                else if(DrunkLeft()&&shiftdir!=right)
                {
                    shiftdir=left;
                }
                else
                {
                    shiftdir=-1;
                }
                
                //walkable if Ladder can be placed or is already placed vertically
                // (2.55/3.0: a ladder he only carries doesn't count, qr_OLD_LADDER_ITEM_SIDEVIEW off)
                if(isSideview() && !toogam && !((can_deploy_ladder() && (!q30_active() || q30_quest_rule(283))) || (ladderx && laddery && ladderdir==up)) && !q30_on_svladder)
                {
                    walkable=false;
                }
                else
                {
                    info = walkflag(x,y+(bigHitbox?0:8)-z3step,2,up);
                    
                    if(int(x) & 7)
                        info = info || walkflag(x+16,y+(bigHitbox?0:8)-z3step,1,up);
                    else if(blockmoving)
                        info = info || walkflagMBlock(x+16, y+(bigHitbox?0:8)-z3step);
                        
                    execute(info);
                    
                    if(info.isUnwalkable())
                    {
                        if(z3step==2)
                        {
                            z3step=1;
                            info = walkflag(x,y+(bigHitbox?0:8)-z3step,2,up);
                            
                            if(int(x)&7)
                                info = info || walkflag(x+16,y+(bigHitbox?0:8)-z3step,1,up);
                            else if(blockmoving)
                                info = info || walkflagMBlock(x+16, y+(bigHitbox?0:8)-z3step);
                                
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                walkable = false;
                            }
                            else
                            {
                                walkable=true;
                            }
                        }
                        else
                        {
                            walkable=false;
                        }
                    }
                    else
                    {
                        walkable = true;
                    }
                }
                
                int s=shiftdir;
                
                if(isdungeon() && (y<=26 || y>=134) && !get_bit(quest_rules,qr_FREEFORM))
                {
                    shiftdir=-1;
                }
                else
                {
                    if(s==left)
                    {
                        info = (walkflag(x-1,y+(bigHitbox?0:8),1,left)||walkflag(x-1,y+15,1,left));
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x-1,y+(bigHitbox?0:8)-1,1,left);
                            execute(info);
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                    else if(s==right)
                    {
                        info = walkflag(x+16,y+(bigHitbox?0:8),1,right)||walkflag(x+16,y+15,1,right);
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x+16,y+(bigHitbox?0:8)-1,1,right);
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                }
                
                move(up);
                shiftdir=s;
                
                if(!walkable)
                {
                    if(shiftdir==-1)
                    {
                        if(!_walkflag(x,   y+(bigHitbox?0:8)-1,1) &&
                                !_walkflag(x+8, y+(bigHitbox?0:8)-1,1) &&
                                _walkflag(x+15,y+(bigHitbox?0:8)-1,1))
                        {
                            if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x+15,y+(bigHitbox?0:8)-1))
                                sprite::move((fix)-1,(fix)0);
                        }
                        else
                        {
                            if(_walkflag(x,   y+(bigHitbox?0:8)-1,1) &&
                                    !_walkflag(x+7, y+(bigHitbox?0:8)-1,1) &&
                                    !_walkflag(x+15,y+(bigHitbox?0:8)-1,1))
                            {
                                if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x,y+(bigHitbox?0:8)-1))
                                    sprite::move((fix)1,(fix)0);
                            }
                            else
                            {
                                pushing=push+1;
                            }
                        }
                        
                        z3step=2;
                    }
                    else
                    {
                        pushing=push+1; // L: This makes solid damage combos and diagonal-triggered Armoses work.
                        z3step=2;
                    }
                }
                
                return;
            }
        }
        
        if(DrunkDown()&&(holddir==-1||holddir==down))
        {
            if(isdungeon() && (x<=26 || x>=214) && !get_bit(quest_rules,qr_FREEFORM) && !toogam)
            {
            }
            else
            {
                if(charging==0 && spins==0)
                {
                    dir=down;
                }
                
                holddir=down;
                
                if(DrunkRight()&&shiftdir!=left)
                {
                    shiftdir=right;
                }
                else if(DrunkLeft()&&shiftdir!=right)
                {
                    shiftdir=left;
                }
                else
                {
                    shiftdir=-1;
                }
                
                //bool walkable;
                if(isSideview() && !toogam && !q30_on_svladder)
                {
                    walkable=false;
                }
                else
                {
                    info = walkflag(x,y+15+z3step,2,down);
                    
                    if(int(x)&7)
                        info = info || walkflag(x+16,y+15+z3step,1,down);
                    else if(blockmoving)
                        info = info || walkflagMBlock(x+16, y+15+z3step);
                    
                    execute(info);
                    
                    if(info.isUnwalkable())
                    {
                        if(z3step==2)
                        {
                            z3step=1;
                            info = walkflag(x,y+15+z3step,2,down);
                            
                            if(int(x)&7)
                                info = info || walkflag(x+16,y+15+z3step,1,down);
                            else if(blockmoving)
                                info = info || walkflagMBlock(x+16, y+15+z3step);
                                
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                walkable = false;
                            }
                            else
                            {
                                walkable=true;
                            }
                        }
                        else
                        {
                            walkable=false;
                        }
                    }
                    else
                    {
                        walkable = true;
                    }
                }
                
                int s=shiftdir;
                
                if(isdungeon() && (y<=26 || y>=134) && !get_bit(quest_rules,qr_FREEFORM))
                {
                    shiftdir=-1;
                }
                else
                {
                    if(s==left)
                    {
                        info = walkflag(x-1,y+(bigHitbox?0:8),1,left)||walkflag(x-1,y+15,1,left);
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x-1,y+16,1,left);
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                    else if(s==right)
                    {
                        info = walkflag(x+16,y+(bigHitbox?0:8),1,right)||walkflag(x+16,y+15,1,right);
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x+16,y+16,1,right);
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                }
                
                move(down);
                shiftdir=s;
                
                if(!walkable)
                {
                    if(shiftdir==-1)
                    {
                        if(!_walkflag(x,   y+15+1,1)&&
                                !_walkflag(x+8, y+15+1,1)&&
                                _walkflag(x+15,y+15+1,1))
                        {
                            if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x+15,y+15+1))
                                sprite::move((fix)-1,(fix)0);
                        }
                        else if(_walkflag(x,   y+15+1,1)&&
                                !_walkflag(x+7, y+15+1,1)&&
                                !_walkflag(x+15,y+15+1,1))
                        {
                            if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x,y+15+1))
                                sprite::move((fix)1,(fix)0);
                        }
                        else //if(shiftdir==-1)
                        {
                            pushing=push+1;
                            
                            if(action!=swimming)
                            {
                            }
                        }
                        
                        z3step=2;
                    }
                    else
                    {
                        pushing=push+1; // L: This makes solid damage combos and diagonal-triggered Armoses work.
                        
                        if(action!=swimming)
                        {
                        }
                        
                        z3step=2;
                    }
                }
                
                return;
            }
        }
        
        if(DrunkLeft()&&(holddir==-1||holddir==left))
        {
            if(isdungeon() && (y<=26 || y>=134) && !get_bit(quest_rules,qr_FREEFORM) && !toogam)
            {
            }
            else
            {
                if(charging==0 && spins==0)
                {
                    dir=left;
                }
                
                holddir=left;
                
                if(DrunkUp()&&shiftdir!=down)
                {
                    shiftdir=up;
                }
                else if(DrunkDown()&&shiftdir!=up)
                {
                    shiftdir=down;
                }
                else
                {
                    shiftdir=-1;
                }
                
                //bool walkable;
                info = walkflag(x-z3step,y+(bigHitbox?0:8),1,left)||walkflag(x-z3step,y+8,1,left);
                
                if(int(y)&7)
                    info = info || walkflag(x-z3step,y+16,1,left);
                    
                execute(info);
                
                if(info.isUnwalkable())
                {
                    if(z3step==2)
                    {
                        z3step=1;
                        info = walkflag(x-z3step,y+(bigHitbox?0:8),1,left)||walkflag(x-z3step,y+8,1,left);
                        
                        if(int(y)&7)
                            info = info || walkflag(x-z3step,y+16,1,left);
                            
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            walkable = false;
                        }
                        else
                        {
                            walkable=true;
                        }
                    }
                    else
                    {
                        walkable=false;
                    }
                }
                else
                {
                    walkable = true;
                }
                
                int s=shiftdir;
                
                if((isdungeon() && (x<=26 || x>=214) && !get_bit(quest_rules,qr_FREEFORM)) || (isSideview() && !q30_on_svladder))
                {
                    shiftdir=-1;
                }
                else
                {
                    if(s==up)
                    {
                        info = walkflag(x,y+(bigHitbox?0:8)-1,2,up)||walkflag(x+15,y+(bigHitbox?0:8)-1,1,up);
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x-1,y+(bigHitbox?0:8)-1,1,up);
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                    else if(s==down)
                    {
                        info = walkflag(x,y+16,2,down)||walkflag(x+15,y+16,1,down);
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x-1,y+16,1,down);
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                }
                
                move(left);
                shiftdir=s;
                
                if(!walkable)
                {
                    if(shiftdir==-1)
                    {
                        int v1=bigHitbox?0:8;
                        int v2=bigHitbox?8:12;
                        
                        if(!_walkflag(x-1,y+v1,1)&&
                                !_walkflag(x-1,y+v2,1)&&
                                _walkflag(x-1,y+15,1))
                        {
                            if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x-1,y+15))
                                sprite::move((fix)0,(fix)-1);
                        }
                        else if(_walkflag(x-1,y+v1,  1)&&
                                !_walkflag(x-1,y+v2-1,1)&&
                                !_walkflag(x-1,y+15,  1))
                        {
                            if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x-1,y+v1))
                                sprite::move((fix)0,(fix)1);
                        }
                        else //if(shiftdir==-1)
                        {
                            pushing=push+1;
                            
                            if(action!=swimming)
                            {
                            }
                        }
                        
                        z3step=2;
                    }
                    else
                    {
                        pushing=push+1; // L: This makes solid damage combos and diagonal-triggered Armoses work.
                        
                        if(action!=swimming)
                        {
                        }
                        
                        z3step=2;
                    }
                }
                
                return;
            }
        }
        
        if(DrunkRight()&&(holddir==-1||holddir==right))
        {
            if(isdungeon() && (y<=26 || y>=134) && !get_bit(quest_rules,qr_FREEFORM) && !toogam)
            {
            }
            else
            {
                if(charging==0 && spins==0)
                {
                    dir=right;
                }
                
                holddir=right;
                
                if(DrunkUp()&&shiftdir!=down)
                {
                    shiftdir=up;
                }
                else if(DrunkDown()&&shiftdir!=up)
                {
                    shiftdir=down;
                }
                else
                {
                    shiftdir=-1;
                }
                
                //bool walkable;
                info = walkflag(x+15+z3step,y+(bigHitbox?0:8),1,right)||walkflag(x+15+z3step,y+8,1,right);
                
                if(int(y)&7)
                    info = info || walkflag(x+15+z3step,y+16,1,right);
                    
                execute(info);
                
                if(info.isUnwalkable())
                {
                    if(z3step==2)
                    {
                        z3step=1;
                        info = walkflag(x+15+z3step,y+(bigHitbox?0:8),1,right)||walkflag(x+15+z3step,y+8,1,right);
                        
                        if(int(y)&7)
                            info = info || walkflag(x+15+z3step,y+16,1,right);
                            
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            walkable = false;
                        }
                        else
                        {
                            walkable=true;
                        }
                    }
                    else
                    {
                        walkable=false;
                    }
                }
                else
                {
                    walkable = true;
                }
                
                int s=shiftdir;
                
                if((isdungeon() && (x<=26 || x>=214) && !get_bit(quest_rules,qr_FREEFORM)) || (isSideview() && !q30_on_svladder))
                {
                    shiftdir=-1;
                }
                else
                {
                    if(s==up)
                    {
                        info = walkflag(x,y+(bigHitbox?0:8)-1,2,up)||walkflag(x+15,y+(bigHitbox?0:8)-1,1,up);
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x+16,y+(bigHitbox?0:8)-1,1,up);
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                    else if(s==down)
                    {
                        info = walkflag(x,y+16,2,down)||walkflag(x+15,y+16,1,down);
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x+16,y+16,1,down);
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                }
                
                move(right);
                shiftdir=s;
                
                if(!walkable)
                {
                    if(shiftdir==-1)
                    {
                        int v1=bigHitbox?0:8;
                        int v2=bigHitbox?8:12;
                        
                        info = !walkflag(x+16,y+v1,1,right)&&
                               !walkflag(x+16,y+v2,1,right)&&
                               walkflag(x+16,y+15,1,right);
                               
                        //do NOT execute these
                        if(info.isUnwalkable())
                        {
                            if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x+16,y+15))
                                sprite::move((fix)0,(fix)-1);
                        }
                        else
                        {
                            info = walkflag(x+16,y+v1,  1,right)&&
                                   !walkflag(x+16,y+v2-1,1,right)&&
                                   !walkflag(x+16,y+15,  1,right);
                                   
                            if(info.isUnwalkable())
                            {
                                if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x+16,y+v1))
                                    sprite::move((fix)0,(fix)1);
                            }
                            else //if(shiftdir==-1)
                            {
                                pushing=push+1;
                                z3step=2;
                                
                                if(action!=swimming)
                                {
                                }
                            }
                        }
                        
                        z3step=2;
                    }
                    else
                    {
                        pushing=push+1; // L: This makes solid damage combos and diagonal-triggered Armoses work.
                        
                        if(action!=swimming)
                        {
                        }
                        
                        z3step=2;
                    }
                }
                
                return;
            }
        }
        
        bool wtry  = iswater(MAPCOMBO(x,y+15));
        bool wtry8 = iswater(MAPCOMBO(x+15,y+15));
        bool wtrx = iswater(MAPCOMBO(x,y+(bigHitbox?0:8)));
        bool wtrx8 = iswater(MAPCOMBO(x+15,y+(bigHitbox?0:8)));
        
        if(can_use_item(itype_flippers,i_flippers)&&!(ladderx+laddery)&&q30_hz()==0)
        {
            if(wtrx&&wtrx8&&wtry&&wtry8 && !DRIEDLAKE)
            {
                //action=swimming;
                if(action !=none && action != swimming)
                {
                    hopclk = 0xFF;
                }
            }
        }
        
        return;
    } //endif (LTTPWALK)
    
    if(isdungeon() && (x<=26 || x>=214) && !get_bit(quest_rules,qr_FREEFORM) && !toogam)
    {
        goto LEFTRIGHT;
    }
    
    // make it easier to get in left & right doors
    
    //ignore ladder for this part. sigh sigh sigh -DD
    oldladderx = ladderx;
    oldladdery = laddery;
    info = walkflag(x-int(lsteps[int(x)&7]),y+(bigHitbox?0:8),1,left) ||
           walkflag(x-int(lsteps[int(x)&7]),y+8,1,left);
    
    if(isdungeon() && DrunkLeft() && x==32 && y==80 && !info.isUnwalkable())
    {
        //ONLY process the side-effects of the above walkflag if Link will actually move
        //sigh sigh sigh... walkflag is a horrible mess :-/ -DD
        execute(info);
        move(left);
        return;
    }
    
    info = walkflag(x+15+int(lsteps[int(x)&7]),y+(bigHitbox?0:8),1,right) ||
           walkflag(x+15+int(lsteps[int(x)&7]),y+8,1,right);
    
    if(isdungeon() && DrunkRight() && x==208 && y==80 && !info.isUnwalkable())
    {
        execute(info);
        move(right);
        return;
    }
    
    ladderx = oldladderx;
    laddery = oldladdery;
    
    if(DrunkUp())
    {
        if(xoff && !is_on_conveyor && action != swimming && jumping<1)
        {
            if(dir!=up && dir!=down)
            {
                if(xoff>2&&xoff<6)
                {
                    move(dir);
                }
                else if(xoff>=6)
                {
                    move(right);
                }
                else if(xoff>=1)
                {
                    move(left);
                }
            }
            else
            {
                if(xoff>=4)
                {
                    move(right);
                }
                else if(xoff<4)
                {
                    move(left);
                }
            }
        }
        else
        {
            if(action==swimming)
            {
                info = walkflag(x,y+(bigHitbox?0:8)-int(lsteps[int(y)&7]),2,up);
                
                if(_walkflag(x+15, y+(bigHitbox?0:8)-int(lsteps[int(y)&7]), 1) &&
                        !(iswater(MAPCOMBO(x, y+(bigHitbox?0:8)-int(lsteps[int(y)&7]))) &&
                          iswater(MAPCOMBO(x+15, y+(bigHitbox?0:8)-int(lsteps[int(y)&7])))))
                    info.setUnwalkable(true);
            }
            else
            {
                info = walkflag(x,y+(bigHitbox?0:8)-int(lsteps[int(y)&7]),2,up);
                if(blockmoving)
                    info = info || walkflagMBlock(x+8,y+(bigHitbox?0:8)-int(lsteps[int(y)&7]));
            }
            
            execute(info);
            
            if(!info.isUnwalkable())
            {
                move(up);
                return;
            }
            
            if(!DrunkLeft() && !DrunkRight())
            {
                pushing=push+1;
                
                if(charging==0 && spins==0)
                {
                    dir=up;
                }
                
                if(action!=swimming)
                {
                    linkstep();
                }
                
                return;
            }
            else
            {
                goto LEFTRIGHT;
            }
        }
        
        return;
    }
    
    if(DrunkDown())
    {
        if(xoff && !is_on_conveyor && action != swimming && jumping<1)
        {
            if(dir!=up && dir!=down)
            {
                if(xoff>2&&xoff<6)
                {
                    move(dir);
                }
                else if(xoff>=6)
                {
                    move(right);
                }
                else if(xoff>=1)
                {
                    move(left);
                }
            }
            else
            {
                if(xoff>=4)
                {
                    move(right);
                }
                else if(xoff<4)
                {
                    move(left);
                }
            }
        }
        else
        {
            if(action==swimming)
            {
                info=walkflag(x,y+15+int(lsteps[int(y)&7]),2,down);
                
                if(_walkflag(x+15, y+15+int(lsteps[int(y)&7]), 1) &&
                        !(iswater(MAPCOMBO(x, y+15+int(lsteps[int(y)&7]))) &&
                          iswater(MAPCOMBO(x+15, y+15+int(lsteps[int(y)&7])))))
                    info.setUnwalkable(true);
            }
            else
            {
                info=walkflag(x,y+15+int(lsteps[int(y)&7]),2,down);
                if(blockmoving)
                     info = info || walkflagMBlock(x+8,y+15+int(lsteps[int(y)&7]));
            }
            
            execute(info);
            
            if(!info.isUnwalkable())
            {
                move(down);
                return;
            }
            
            if(!DrunkLeft() && !DrunkRight())
            {
                pushing=push+1;
                
                if(charging==0 && spins==0)
                {
                    dir=down;
                }
                
                if(action!=swimming)
                {
                    linkstep();
                }
                
                return;
            }
            else goto LEFTRIGHT;
        }
        
        return;
    }
    
LEFTRIGHT:

    if(isdungeon() && (y<=26 || y>=134) && !get_bit(quest_rules,qr_FREEFORM) && !toogam)
    {
        return;
    }
    
    if(DrunkLeft())
    {
        if(yoff && !is_on_conveyor && action != swimming && jumping<1)
        {
            if(dir!=left && dir!=right)
            {
                if(yoff>2&&yoff<6)
                {
                    move(dir);
                }
                else if(yoff>=6)
                {
                    move(down);
                }
                else if(yoff>=1)
                {
                    move(up);
                }
            }
            else
            {
                if(yoff>=4)
                {
                    move(down);
                }
                else if(yoff<4)
                {
                    move(up);
                }
            }
        }
        else
        {
            info = walkflag(x-int(lsteps[int(x)&7]),y+(bigHitbox?0:8),1,left) ||
                   walkflag(x-int(lsteps[int(x)&7]),y+(isSideview() ?0:8), 1,left);
            execute(info);
            
            if(!info.isUnwalkable())
            {
                move(left);
                return;
            }
            
            if(!DrunkUp() && !DrunkDown())
            {
                pushing=push+1;
                
                if(charging==0 && spins==0)
                {
                    dir=left;
                }
                
                if(action!=swimming)
                {
                    linkstep();
                }
                
                return;
            }
        }
        
        return;
    }
    
    if(DrunkRight())
    {
        if(yoff && !is_on_conveyor && action != swimming && jumping<1)
        {
            if(dir!=left && dir!=right)
            {
                if(yoff>2&&yoff<6)
                {
                    move(dir);
                }
                else if(yoff>=6)
                {
                    move(down);
                }
                else if(yoff>=1)
                {
                    move(up);
                }
            }
            else
            {
                if(yoff>=4)
                {
                    move(down);
                }
                else if(yoff<4)
                {
                    move(up);
                }
            }
        }
        else
        {
            info = walkflag((int)x+15+(lsteps[int(x)&7]),y+(bigHitbox?0:8),1,right) || walkflag((int)x+15+(lsteps[int(x)&7]),y+(isSideview() ?0:8),             1,right);
            execute(info);
            
            if(!info.isUnwalkable())
            {
                move(right);
                return;
            }
            
            if(!DrunkUp() && !DrunkDown())
            {
                pushing=push+1;
                
                if(charging==0 && spins==0)
                {
                    dir=right;
                }
                
                if(action!=swimming)
                {
                    linkstep();
                }
                
                return;
            }
        }
    }
}

// ---- 2.55+ free movement ----------------------------------------------------------
//
// qr_NEW_HERO_MOVEMENT2 and qr_DISABLE_4WAY_GRIDLOCK: Link moves by fractions of a pixel
// with no half-tile grid, and is nudged round corners ("shoved"). This is upstream's
// movehero / movexy / scr_canmove for walking on land. Swimming and ladders stay on the
// 2.53 path, which is what deploys them: when a step is blocked, walkflag() is asked as
// well, so water and ladder entry keep working.

// upstream's zfix_round as scr_walkflag uses it: ROUND_TRUNC. Rounding to nearest made
// y+15.9999 land on the row below, so Link standing on a floor couldn't walk sideways.
static inline int q30_round(double v)
{
    return (int)(v + (v < 0 ? -0.00001 : 0.00001));
}

static bool q30_ffc_solid_at(int wx, int wy, int cnt);     // (with LinkClass::walkflag)

static inline int q30_ss_int(double v);     // (below, with the sideview swimming)

// what the stepladder may lie over at a point: water, a pit (its item's flag 1) or a ladder combo
static bool q30_ladder_wet(int px, int py)
{
    return q30_ss_water(px, py) != 0 || q30_pitfall_at(px, py) != 0;
}

bool LinkClass::q30_walk_solid(double wx, double wy, int d2, int *canladder)
{
    if(toogam)
        return false;

    int ix = q30_round(wx), iy = q30_round(wy);

    // (a "Cutscene Effects" combo walks him through anything; upstream still looks for the ladder)
    if(q30_aw_on)
    {
        if(action != swimming && !q30_is_side_swim())
            q30_ladder_look(ix, iy, d2, false, canladder);

        return false;
    }

    // (a 3.0 scrolling region: upstream's y is the region's, so only its top row of screens is blocked)
    if(blockpath && iy + q30_region_offset_y() < (bigHitbox ? 80 : 88))
        return true;

    if(blockmoving && mblock2.hit(ix, iy, 0, 1, 1, 1))
        return true;

    if(q30_ffc_solid_at(ix, iy, 1))     // solid FFCs (upstream's solid objects)
        return true;

    bool freeform = get_bit(quest_rules, qr_FREEFORM) != 0;

    if(isdungeon() && currscr < 128 && iy < (bigHitbox ? 32 : 40) && (x <= 112 || x >= 128 || _walkflag(120, 24, 2)) && !freeform)
        return true;

    bool solid = _walkflag(ix, iy, 1);

    if(isdungeon() && currscr < 128 && !freeform && iy < 40 && iy >= 32 &&
       ((ix >= 112 && ix < 120) || (ix >= 136 && ix < 144)))
        solid = true;

    // 2.55/3.0 top-down swimming under the new movement rules (upstream's scr_walkflag while
    // swimming): solid water lets Link through, dry ground stops him until he has pushed at it a
    // while (landswim; at once with qr_DROWN, qr_NO_HOPPING or 4-way movement), and with qr_DROWN
    // he walks out unless the 2.53 walkflag just saw him push at it
    if(action == swimming && !q30_is_side_swim())
    {
        const bool wet = q30_ss_water(ix, iy) != 0;

        if(solid)
            solid = !wet;
        else
        {
            const bool drown = get_bit(quest_rules, qr_DROWN) != 0;

            if(landswim < q30_hop_out_delay() && ix >= 0 && iy >= 0 && ix < 256 && iy < 176 && !(drown && !ilswim))
                solid = !wet;
        }
    }

    // 2.55/3.0 sideview swimming (upstream's scr_walkflag while swimming): solid water lets Link
    // through, and without qr_DROWN he can't leave the water
    if(q30_is_side_swim())
    {
        const bool wet = q30_ss_water(ix, iy) != 0;

        if(solid)
            solid = !wet;
        else if(landswim < q30_hop_out_delay() && ix >= 0 && iy >= 0 && ix < 256 && iy < 176 && !(get_bit(quest_rules, qr_DROWN) && !ilswim))
            solid = !wet;
    }

    if(action != swimming && !q30_is_side_swim() && q30_active())
        solid = q30_ladder_look(ix, iy, d2, solid, canladder);

    return solid;
}

// The stepladder's part of upstream's scr_walkflag: what it makes of a point that is solid or not. On the
// ladder, along it is open and (a level 1 ladder) off its side isn't; without one, canladder says
// whether it can come out here (qr_NEW_HERO_MOVEMENT2's walk; the older ones ask walkflag()).
bool LinkClass::q30_ladder_look(int ix, int iy, int d2, bool solid, int *canladder)
{
    const bool drown = get_bit(quest_rules, qr_DROWN) != 0;

    if(ladderx + laddery)
    {
        if(canladder)
            *canladder = 0;

        // (moveheroOld's walkflag: over water he could drown in, from where he is)
        if(!q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) && drown && iswater(MAPCOMBO(x + 4, y + 11)) && !_walkflag(x + 4, y + 11, 1))
        {
            ix = int(x);
            iy = int(y);
        }

        if(ladderdir == up)
        {
            if(abs(iy - (laddery + 8)) <= 8)
            {
                if(abs(ix - (ladderx + 8)) <= 8)
                    return false;

                if(current_item_power(itype_ladder) < 2 && (d2 == left || d2 == right) && !isSideview())
                    return true;
            }
        }
        else if(abs(ix - (ladderx + 8)) <= 8)
        {
            if(abs(iy - (laddery + (bigHitbox ? 8 : 12))) <= (bigHitbox ? 8 : 4))
                return false;

            if(current_item_power(itype_ladder) < 2 && (d2 == up || d2 == down))
                return true;

            if(abs(iy - laddery + 8) <= 8 && d2 <= down)
                return false;
        }

        return solid;
    }

    if(!canladder || !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) || !(solid || isSideview() || drown) || !can_deploy_ladder())
        return solid;

    const bool flippers = current_item(itype_flippers) != 0;
    const int water = q30_ss_water(ix, iy);
    bool unwalkable = drown ? !q30_ss_water(q30_round(double(x) + 4), q30_round(double(y) + 11)) : _walkflag(ix, iy, 1) != 0;

    // (water he can swim in isn't the ladder's)
    if(flippers && q30_hz() == 0 && water && !q30_ss_drowns(water))
        unwalkable = false;

    const bool pits = (q30_item_data(current_item_id(itype_ladder)).flags & ITEM_FLAG1) != 0;
    const bool bridge = q30_has_bridge_above(ix, iy, 0);
    bool over = water && !bridge;

    if(over)
    {
        if(isSideview())
            over = !_walkflag(ix, iy + 8, 1) && !_walkflag(ix, iy, 1) && dir != down;
        else if(!q30_quest_rule(276) && flippers)       // (qr_OLD_210_WATER)
            over = isstepable(MAPCOMBO(ix, iy)) && unwalkable;
    }
    else
    {
        if(pits)
        {
            const int pit = q30_pitfall_at(ix, iy);
            const Q30Combo *pc = pit ? q30_combo(pit) : NULL;
            over = pc && (pc->usrflags & 0x8);
        }

        if(!pits || !over || isSideview())
        {
            const int type = combobuf[MAPCOMBO(ix, iy)].type;
            over = type == cLADDERONLY || type == cLADDERHOOKSHOT;
        }
    }

    if(bridge)
        over = false;

    if(!over && solid)
        *canladder = 0;

    if(over && d2 == dir)
    {
        bool out = true;

        // (not where the whole of it would lie on water he can swim in)
        if(d2 >= left && flippers && q30_hz() == 0)
        {
            const int ofs = q30_region_offset_x(), lx = ((ix + ofs) & 0xF0) - ofs, iy0 = q30_ss_int(double(y));
            const int mid = q30_ss_water(lx + 8, iy0 + 8);
            const Q30Combo *mc = mid ? q30_combo(mid) : NULL;

            if(current_item(itype_flippers) >= (mc ? mc->attributes[8] / 10000 : 0))
                out = !(q30_ss_water(lx, iy0) && q30_ss_water(lx + 15, iy0) && q30_ss_water(lx, iy0 + 15) && q30_ss_water(lx + 15, iy0 + 15));
        }

        if(out && *canladder == -1)
            *canladder = 1;
    }

    if(solid && *canladder == 1)
        *canladder = 2;

    return solid;
}

// A step d goes through and the ladder may lie there (upstream's movexy, ladderstuff 1): it comes out at
// the half tile ahead of him, or the one after, where both his sides are over water or a pit
void LinkClass::q30_ladder_out(double d, bool horiz)
{
    const int first = d < 0 ? 15 : 0, more = d < 0 ? -8 : 8;

    if(horiz)
    {
        const int ahead = q30_ss_int(d < 0 ? double(x) + d : double(x) + 8 + d);
        const int y1 = q30_ss_int(double(y) + 9), y2 = q30_ss_int(double(y) + 15);
        ladderx = ahead & ~7;
        laddery = (int)double(y);

        if(!(q30_ladder_wet(ladderx + first, y1) && q30_ladder_wet(ladderx + first, y2)))
        {
            if(!(q30_ladder_wet(ladderx + first + more, y1) && q30_ladder_wet(ladderx + first + more, y2)))
            {
                ladderx = laddery = 0;
                return;
            }

            ladderx = (ahead + more) & ~7;
        }

        ladderdir = left;
    }
    else
    {
        const int ahead = q30_ss_int(d < 0 ? double(y) + (bigHitbox ? 0 : 8) + d : double(y) + 8 + d);
        const int x1 = q30_ss_int(double(x) + 4), x2 = q30_ss_int(double(x) + 11);
        ladderx = (int)double(x);
        laddery = ahead & ~7;

        if(!(q30_ladder_wet(x1, laddery + first) && q30_ladder_wet(x2, laddery + first)))
        {
            if(!(q30_ladder_wet(x1, laddery + first + more) && q30_ladder_wet(x2, laddery + first + more)))
            {
                ladderx = laddery = 0;
                return;
            }

            laddery = (ahead + more) & ~7;
        }

        ladderdir = up;
    }

    ladderstart = dir;
}

// A step d is blocked by what the ladder can lie over: it comes out just ahead of him and he steps on it
void LinkClass::q30_ladder_on(double d, bool horiz)
{
    if(horiz)
    {
        ladderx = q30_ss_int(d < 0 ? double(x) - 12 : double(x) + 20) & ~7;
        laddery = (int)double(y);
        ladderdir = left;
        x = fix(double(x) + d);
    }
    else
    {
        ladderx = (int)double(x);
        laddery = q30_ss_int(d < 0 ? double(y) - (bigHitbox ? 12 : 4) : double(y) + 20) & ~7;
        ladderdir = up;
        y = fix(double(y) + d);
    }

    ladderstart = dir;
}

// While a script moves Link: his CanMove functions only look (upstream's movexy with earlyret),
// and ignore_sideview lets him go up and down in a sideview screen
static bool q30_move_test = false, q30_move_ign_sv = false;

// Hero->CanMove: whether the whole move would go through, a step at a time with its corner
// shoves; Link stays where he is (upstream's handle_movestate)
bool LinkClass::q30_script_can_move(double dx, double dy, bool ign_sv, bool shove)
{
    const fix ox = x, oy = y;
    const int lx = ladderx, ly = laddery, ld = ladderdir, ls = ladderstart;
    q30_move_test = true;
    const bool ret = q30_script_move_xy(dx, dy, ign_sv, shove);
    q30_move_test = false;
    x = ox;
    y = oy;
    ladderx = lx;
    laddery = ly;
    ladderdir = ld;
    ladderstart = ls;
    return ret;
}

bool LinkClass::q30_script_move_xy(double dx, double dy, bool ign_sv, bool shove)
{
    q30_move_ign_sv = ign_sv;
    const bool ret = q30_move_xy(dx, dy, shove);
    q30_move_ign_sv = false;
    return ret;
}

bool LinkClass::q30_can_move(double dx, double dy, int *canladder)
{
    if(toogam || (dx == 0 && dy == 0))
        return true;

    bool ret = true;    // (with canladder every point is looked at)

    double bx = double(x), by = double(y) + (bigHitbox ? 0 : 8);
    double rx = double(x) + 15.9999, ry = double(y) + 15.9999;

    if(dx != 0)
    {
        double mx = dx < 0 ? bx + dx : rx + dx;
        int d2 = dx < 0 ? left : right;

        for(double t = 0; by + t < ry; t += 8)
            if(q30_walk_solid(mx, by + t, d2, canladder))
            {
                if(!canladder)
                    return false;

                ret = false;
            }

        return !q30_walk_solid(mx, ry, d2, canladder) && ret;
    }

    double my = dy < 0 ? by + dy : ry + dy;
    int d2 = dy < 0 ? up : down;

    for(double t = 0; bx + t < rx; t += 8)
        if(q30_walk_solid(bx + t, my, d2, canladder))
        {
            if(!canladder)
                return false;

            ret = false;
        }

    return !q30_walk_solid(rx, my, d2, canladder) && ret;
}

// The nearest clear coordinate from (tx,ty) in direction sdir, no further than earlyterm,
// given back as Link's own x or y. False if none, or if Link could not step from it.
// Upstream's get_solid_coord: a binary search in zfix steps (1/10000 pixel), so the edge it
// finds is exact. (Stepping a whole pixel at a time from a fractional start missed it: Link
// half a pixel off a 16-pixel corridor could never be shoved into it.)
bool LinkClass::q30_solid_coord(double tx, double ty, int sdir, int mdir, double earlyterm, double &out, bool doladder)
{
    const bool vert = (sdir == up || sdir == down);
    const bool toward_lower = (sdir == up || sdir == left);     // searching down from the start
    int b1 = (int)floor((vert ? ty : tx) * 10000 + 0.5), b2 = (int)floor(earlyterm * 10000 + 0.5);

    if(b2 < b1)
    {
        const int t = b1;
        b1 = b2;
        b2 = t;
    }

    int len = b2 - b1, ret = -9990000;
    bool running = true;

    while(running)      // (upstream's binary_search_zfix)
    {
        int val;

        if(len <= 0)
        {
            running = false;
            val = b1;
        }
        else
            val = b1 + len / 2;

        const double v = val / 10000.0;
        int ladder = -1;
        const bool solid = vert ? q30_walk_solid(tx, v, mdir, &ladder) : q30_walk_solid(v, ty, mdir, &ladder);
        const bool clear = !solid || (doladder && ladder > 0);

        if(clear)
            ret = val;

        if(toward_lower ? clear : !clear)     // on toward the higher end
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

    double found = -999;

    if(ret > -9990000)
        found = ret / 10000.0 - (toward_lower ? 15.9999 : sdir == down ? (bigHitbox ? 0 : 8) : 0);

    if(found <= -999)
        return false;

    fix oldx = x, oldy = y;

    if(sdir == left || sdir == right)
        x = fix(found);
    else
        y = fix(found);

    double nudge = (mdir == left || mdir == up) ? -0.0001 : 0.0001;
    int ladder = -1;
    bool valid = (mdir == left || mdir == right) ? q30_can_move(nudge, 0, &ladder) : q30_can_move(0, nudge, &ladder);
    valid = valid || ladder > 0;
    x = oldx;
    y = oldy;

    if(valid)
        out = found;

    return valid;
}

// upstream's movexy when a step d (x if horiz, else y) is blocked: whole pixels while they
// are clear (a step over 1 pixel), then the largest clear part of the rest below 1 pixel, by
// its binary_search_zfix in 1/10000 pixel steps (none clear: Link stays)
void LinkClass::q30_stop_step(double d, bool horiz)
{
    const int sign = d < 0 ? -1 : 1;
    int dz = (int)floor(d * 10000 + 0.5);

    if(abs(dz) > 10000)
    {
        while(horiz ? q30_can_move(sign, 0) : q30_can_move(0, sign))
        {
            if(horiz)
                x = fix(double(x) + sign);
            else
                y = fix(double(y) + sign);

            dz -= sign * 10000;
        }
    }

    if(!dz)
        return;

    dz = vbound(dz, -9999, 9999);
    int b1 = dz < 0 ? dz : 1, b2 = dz < 0 ? -1 : dz;
    int len = b2 - b1, found = 0;

    for(bool running = true; running;)
    {
        int val;

        if(len <= 0)
        {
            running = false;
            val = b1;
        }
        else
            val = b1 + len / 2;

        const bool clear = horiz ? q30_can_move(val / 10000.0, 0) : q30_can_move(0, val / 10000.0);

        if(clear)
            found = val;

        if(clear == (val >= 0))     // on away from 0 when clear, toward it when not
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

    if(horiz)
        x = fix(double(x) + found / 10000.0);
    else
        y = fix(double(y) + found / 10000.0);
}

// upstream's onWater(drownonly): the water Link stands in (and would drown in) (0 for none)
int LinkClass::q30_drown_water(bool drownonly)
{
    if(action == inwind || ladderx || laddery || hoverclk || action == rafting || inlikelike || DRIEDLAKE || q30_hz() != 0 || fall < 0 || fakefall < 0
       || (q30_has_platform() && !isSideview()))
        return 0;

    // (whole pixels as zfix's getInt: the nearest, halves away from 0)
    auto px_int = [](double v) { return (int)(v < 0 ? ceil(v - 0.5) : floor(v + 0.5)); };
    const int x1 = px_int(double(x) + 4), x2 = px_int(double(x) + 11);
    const int y1 = px_int(double(y) + 9), y2 = px_int(double(y) + 14);
    const int mx = (x1 + x2) / 2, my = (y1 + y2) / 2;
    int cid = 0;

    if(q30_quest_rule(217))     // qr_SMARTER_WATER
    {
        if(q30_ss_water(x1, y1) && q30_ss_water(x1, y2) && q30_ss_water(x2, y1) && q30_ss_water(x2, y2))
            cid = q30_ss_water(mx, my);
    }
    else
    {
        const int px[5] = { x1, x1, x2, x2, mx }, py[5] = { y1, y2, y1, y2, my };
        bool all = true;
        // (a 3.0 scrolling region: a point past the screen's edge reads the region's screen there)
        auto water = [](int qx, int qy, void *) -> int { return combo_class_buf[MAPFFCOMBO(qx, qy) ? FFCOMBOTYPE(qx, qy) : COMBOTYPE(qx, qy)].water != 0; };
        auto combo = [](int qx, int qy, void *) -> int { return MAPFFCOMBO(qx, qy) ? MAPFFCOMBO(qx, qy) : MAPCOMBO(qx, qy); };

        for(int i = 0; i < 5 && all; ++i)
            all = q30_region_at(px[i], py[i], water) != 0;

        if(all)
            cid = q30_region_at(mx, my, combo);
    }

    return cid > 0 && (!drownonly || q30_ss_drowns(cid)) ? cid : 0;
}

// q30_free_walk's step for upstream's moveheroOld (every walk but qr_NEW_HERO_MOVEMENT2's), which
// moves Link itself, not through movexy
static bool q30_old_walk_step = false;

// upstream's movexy check_drown_fall: off a ladder, on water Link would drown in or fully over
// pits (walking through walls never drowns, a97a39fb9)
bool LinkClass::q30_drown_fall()
{
    return !q30_old_walk_step && !ladderx && !laddery && (q30_pit_fully_over() || (!toogam && q30_drown_water() > 0));
}

bool LinkClass::q30_move_xy(double dx, double dy, bool shove)
{
    bool ret = true;

    // (no walking up or down in a sideview screen; swimming there goes every way)
    if(!q30_move_ign_sv && isSideview() && !(ladderx && laddery && ladderdir == up) && !q30_on_svladder
       && !(q30_is_side_swim() && (action == swimming || action == swimhit || action == attacking)))
        dy = 0;

    if(dx != 0 && dy != 0)
        shove = false;

    const double scl = 2;

    while(fabs(dx) > scl || fabs(dy) > scl)
    {
        if(fabs(dx) > fabs(dy))
        {
            double t = dx < 0 ? -scl : scl;

            if(q30_move_xy(t, 0, shove))
                dx -= t;
            else
            {
                dx = t;
                ret = false;
            }
        }
        else
        {
            double t = dy < 0 ? -scl : scl;

            if(q30_move_xy(0, t, shove))
                dy -= t;
            else
            {
                dy = t;
                ret = false;
            }
        }

        if(q30_drown_fall())
            return false;
    }

    const double shove_offset = q30_hero_shove / 10000.0;     // (Hero->ShoveOffset, upstream's 6.5 to start)
    bool sensitive = q30_quest_rule(Q30_QR_SENSITIVE_SOLID_DAMAGE);
    bool skipdmg = q30_move_test || hclk || (q30_hz() > 0 && !(tmpscr->flags2 & fAIRCOMBOS)) ||
                   q30_quest_rule(Q30_QR_LENIENT_SOLID_DAMAGE) || get_bit(quest_rules, qr_NOSOLIDDAMAGECOMBOS);

    int ladderstuff = -1;       // (upstream's; stays -1 or 0 without qr_NEW_HERO_MOVEMENT2)

    if(dx != 0)
    {
        if(q30_can_move(dx, 0, &ladderstuff))
        {
            if(ladderstuff == 1)
                q30_ladder_out(dx, true);

            x = fix(double(x) + dx);
        }
        else
        {
            bool stopped = true, shoved = false;

            if(shove)
            {
                double tx = dx < 0 ? double(x) - 4 : double(x) + 20;
                double ly = double(y) + (bigHitbox ? 0 : 8), ry = double(y) + 15.9999;
                int mdir = dx < 0 ? left : right;
                const bool on_ladder = ladderx + laddery && ladderdir != up;
                int on1 = -1, on2 = -1;
                bool top = q30_walk_solid(tx, ly, mdir, &on1), bottom = q30_walk_solid(tx, ry, mdir, &on2);

                // (a side the ladder would let him on isn't in the way, unless the other is clear anyway)
                if(on1 > 0 && on2 > 0)
                    top = bottom = false;
                else if(on1 > 0)
                    top = !bottom;
                else if(on2 > 0)
                    bottom = !top;

                if(top != bottom)
                {
                    double target;

                    if(on_ladder && !q30_walk_solid(tx, bottom ? double(y) + 9.9999 : ly + 6, mdir))     // back onto the ladder
                    {
                        y = fix(double(y) + (bottom ? -1 : 1));
                        shoved = true;
                    }
                    else if(bottom) // shove up
                    {
                        if((skipdmg || !checkdamagecombos(int(tx), int(y) + (sensitive ? 15 : 11))) &&
                           q30_solid_coord(tx, ry, up, mdir, ry - shove_offset, target, !(on2 > 0 && on1 <= 0)))
                        {
                            double d = target - double(y);

                            if(d < -1)
                                d = -1;

                            if(d != 0)
                            {
                                shoved = true;
                                q30_move_xy(0, d, false);
                            }
                        }
                    }
                    else if((skipdmg || !checkdamagecombos(int(tx), int(y) + (bigHitbox ? 0 : 8) + (sensitive ? 0 : 4))) &&
                            q30_solid_coord(tx, ly, down, mdir, ly + shove_offset, target, !(on1 > 0 && on2 <= 0))) // shove down
                    {
                        double d = target - double(y);

                        if(d > 1)
                            d = 1;

                        if(d != 0)
                        {
                            shoved = true;
                            q30_move_xy(0, d, false);
                        }
                    }

                    if(shoved && q30_can_move(dx, 0))
                    {
                        if(q30_drown_fall())
                            return false;

                        x = fix(double(x) + dx);
                        stopped = false;
                    }
                }
            }

            if(stopped && ladderstuff > 0 && !shoved)
                q30_ladder_on(dx, true);
            else if(stopped)
            {
                ret = false;
                q30_stop_step(dx, true);
            }
        }
    }

    // upstream's check_drown_fall: on water he would drown in, or fully over pits, Link takes no
    // step down or up (only across), and the drowning or the fall comes next
    if(q30_drown_fall())
        return false;

    ladderstuff = -1;

    if(dy != 0)
    {
        if(q30_can_move(0, dy, &ladderstuff))
        {
            if(ladderstuff == 1)
                q30_ladder_out(dy, false);

            y = fix(double(y) + dy);
        }
        else
        {
            bool stopped = true, shoved = false;

            if(shove)
            {
                double ty = dy < 0 ? double(y) + (bigHitbox ? 0 : 8) - 4 : double(y) + 20;
                double lx = double(x), rx = double(x) + 15.9999;
                int mdir = dy < 0 ? up : down;
                const bool on_ladder = ladderx + laddery && ladderdir == up;
                int on1 = -1, on2 = -1;
                bool lhit = q30_walk_solid(lx, ty, mdir, &on1), rhit = q30_walk_solid(rx, ty, mdir, &on2);

                if(on1 > 0 && on2 > 0)
                    lhit = rhit = false;
                else if(on1 > 0)
                    lhit = !rhit;
                else if(on2 > 0)
                    rhit = !lhit;

                if(lhit != rhit)
                {
                    double target;

                    if(on_ladder && !q30_walk_solid(rhit ? lx + 9.9999 : lx + 6, ty, mdir))      // back onto the ladder
                    {
                        x = fix(double(x) + (rhit ? -1 : 1));
                        shoved = true;
                    }
                    else if(rhit) // shove left
                    {
                        if((skipdmg || !checkdamagecombos(int(x) + (sensitive ? 15 : 11), int(ty))) &&
                           q30_solid_coord(rx, ty, left, mdir, rx - shove_offset, target, !(on2 > 0 && on1 <= 0)))
                        {
                            double d = target - double(x);

                            if(d < -1)
                                d = -1;

                            if(d != 0)
                            {
                                shoved = true;
                                q30_move_xy(d, 0, false);
                            }
                        }
                    }
                    else if((skipdmg || !checkdamagecombos(int(x) + (sensitive ? 0 : 4), int(ty))) &&
                            q30_solid_coord(lx, ty, right, mdir, lx + shove_offset, target, !(on1 > 0 && on2 <= 0))) // shove right
                    {
                        double d = target - double(x);

                        if(d > 1)
                            d = 1;

                        if(d != 0)
                        {
                            shoved = true;
                            q30_move_xy(d, 0, false);
                        }
                    }

                    if(shoved && q30_can_move(0, dy))
                    {
                        if(q30_drown_fall())
                            return false;

                        y = fix(double(y) + dy);
                        stopped = false;
                    }
                }
            }

            if(stopped && ladderstuff > 0 && !shoved)
                q30_ladder_on(dy, false);
            else if(stopped)
            {
                ret = false;
                q30_stop_step(dy, false);
            }
        }
    }

    return ret;
}

// upstream's moveheroOld walkflag checks before a moveOld2 step: walking way d by s ends in a
// wall at the side Link walks into (its two corners and its middle). With cd >= 0 only the one
// corner a diagonal step reaches, where Link would also have walked way cd by cs. (Its walkflag
// takes whole pixels: zfix's getInt, the nearest, halves away from 0, not cut off as
// scr_walkflag's; so x.5 looks at the pixel after.)
static inline double q30_walk_px(double v)
{
    return v < 0 ? ceil(v - 0.5) : floor(v + 0.5);
}

bool LinkClass::q30_step_blocked(int d, double s, int cd, double cs)
{
    const double bx = double(x), by = double(y), top = by + (bigHitbox ? 0 : 8);
    double hx = d == left ? -s : d == right ? s : 0, hy = d == up ? -s : d == down ? s : 0;

    if(cd >= 0)
    {
        hx += cd == left ? -cs : cd == right ? cs : 0;
        hy += cd == up ? -cs : cd == down ? cs : 0;
        const int h = (d == left || d == right) ? d : cd, v = (d == up || d == down) ? d : cd;
        return q30_walk_solid(q30_walk_px(bx + hx + (h == right ? 15 : 0)), q30_walk_px((v == up ? top : by + 15) + hy), d);
    }

    if(d == left || d == right)
    {
        const double ex = q30_walk_px(bx + hx + (d == right ? 15 : 0));
        return q30_walk_solid(ex, q30_walk_px(top), d) || q30_walk_solid(ex, q30_walk_px(by + 8), d) || q30_walk_solid(ex, q30_walk_px(by + 15), d);
    }

    const double ey = q30_walk_px((d == up ? top : by + 15) + hy);
    return q30_walk_solid(q30_walk_px(bx), ey, d) || q30_walk_solid(q30_walk_px(bx + 8), ey, d) || q30_walk_solid(q30_walk_px(bx + 15), ey, d);
}

// The step moveheroOld leaves moveOld2 for way d (hero_newstep, or hero_newstep_diag across):
// while it would end in a wall, Link's position on that axis is rounded (half away from 0, as
// zfix's doRound), then the step floored, then cut by a pixel while it is over 1. False if it
// is still blocked then (upstream drops a blocked shift, shiftdir -1).
bool LinkClass::q30_fit_step(int d, double &step, int cd, double cs)
{
    for(;;)
    {
        if(!q30_step_blocked(d, step, cd, cs))
            return true;

        fix &pos = (d == left || d == right) ? x : y;
        const double p = double(pos);

        if(p != floor(p))
            pos = fix(p < 0 ? ceil(p - 0.5) : floor(p + 0.5));
        else if(step > 1)
            step = step != floor(step) ? floor(step) : step - 1;
        else
            return false;
    }
}

// Swimming under qr_NEW_HERO_MOVEMENT's walk: what moveheroOld asks walkflag() about a step, way d by s (cd
// and cs: the way across it, already cleared), and does with the answer: he pushes against land, or hops out.
void LinkClass::q30_swim_step_info(int d, double s, int cd, double cs)
{
    const double bx = double(x), by = double(y), top = by + (bigHitbox ? 0 : 8);
    const bool horz = d == left || d == right;
    WalkflagInfo info;

    if(cd >= 0)     // (the corner both steps lead to)
    {
        const int h = horz ? d : cd, v = horz ? cd : d;
        const double hs = horz ? s : cs, vs = horz ? cs : s;
        info = walkflag(int(q30_walk_px(h == left ? bx - hs : bx + 15 + hs)), int(q30_walk_px(v == up ? top - vs : by + 15 + vs)), 1, d);
    }
    else if(horz)
    {
        const int ex = int(q30_walk_px(d == left ? bx - s : bx + 15 + s));
        info = walkflag(ex, int(q30_walk_px(top)), 1, d) || walkflag(ex, int(q30_walk_px(by + 8)), 1, d)
            || walkflag(ex, int(q30_walk_px(by + 15)), 1, d);
    }
    else
    {
        const int ey = int(q30_walk_px(d == up ? top - s : by + 15 + s));
        info = walkflag(int(q30_walk_px(bx)), ey, 2, d) || walkflag(int(q30_walk_px(bx + 15)), ey, 1, d);
    }

    execute(info);
}

bool q30_effect_square(int x, int y);     // (zc_sprite.cpp)

static inline int q30_ss_int(double v);     // (below, with the sideview swimming)

// How many frames Link pushes toward land before he can get out of the water (upstream's hop_out_delay).
int LinkClass::q30_hop_out_delay()
{
    return ((get_bit(quest_rules, qr_DROWN) && isSwimming()) || !diagonalMovement || q30_quest_rule(Q30_QR_NO_HOPPING)) ? 1 : 22;
}

// Upstream's newer_move_water_hop: what walkflag() does to hop into and out of water, for
// qr_NEW_HERO_MOVEMENT2's walk, unless qr_BROKEN_NEWER_MOVEMENT_WATER_HOPS (493) leaves it out. Pushing
// against solid water with the flippers hops Link in, pushing against land while he swims hops him out.
// True if it took this frame's movement (a hop starts, or he slides to line up with a gap).
bool LinkClass::q30_water_hop(double dx, double dy)
{
    if(toogam || q30_version_rule(493))
        return false;

    auto solid = [](int px, int py) { return _walkflag(px, py, 1); };
    auto water = [](int px, int py) { return q30_ss_water(px, py); };
    // solid things other than combos, which walkflag() also looks at before any water
    auto blocked = [&](int px, int py) {
        return (blockpath && py + q30_region_offset_y() < (bigHitbox ? 80 : 88))
            || (blockmoving && mblock2.hit(px, py, 0, 1, 1, 1))
            || q30_ffc_solid_at(px, py, 1);
    };

    const int ix = q30_ss_int(double(x)), iy = q30_ss_int(double(y));
    const int left_x = ix, right_x = ix + 15;
    const int top_y = iy + (bigHitbox ? 0 : 8), bottom_y = iy + 15;
    // the two rows walkflag() looks at in the middle of Link's left and right sides
    const int mid_y1 = iy + (bigHitbox ? 6 : 11), mid_y2 = iy + (bigHitbox ? 9 : 12);

    const bool in_water = action == swimming || q30_is_side_swim();

    if(in_water)
    {
        // with hopping off he walks out of walkable water, and only hops out of solid water
        const bool in_solid = solid(ix + 7, mid_y1) || solid(ix + 7, mid_y2) || solid(ix + 8, mid_y1) || solid(ix + 8, mid_y2);

        if(!in_solid && (q30_quest_rule(Q30_QR_NO_HOPPING) || q30_can_side_swim()))
            return false;
    }
    else if(!current_item(itype_flippers) || q30_hz() != 0 || ladderx || laddery)
        return false;

    int bl, bt, br, bb;
    q30_region_bounds(&bl, &bt, &br, &bb);      // 0, 0, 256, 176 outside regions

    if(!q30_show_bottom_8px())
        bb -= 8;

    int dirs[2], num_dirs = 0;

    if(dx != 0) dirs[num_dirs++] = dx < 0 ? left : right;
    if(dy != 0) dirs[num_dirs++] = dy < 0 ? up : down;

    for(int i = 0; i < num_dirs; ++i)
    {
        const int d2 = dirs[i];
        const bool vertical = d2 == up || d2 == down;
        // just past the edge of Link's hit box, that way
        const int edge_x = d2 == left ? left_x - 1 : right_x + 1;
        const int edge_y = d2 == up ? top_y - 1 : bottom_y + 1;

        if(in_water)
        {
            if(dir != d2 && shiftdir != d2)
                continue;

            // only the middle of the edge has to reach land: the hop sidesteps him the rest of the way
            auto land = [&](int px, int py) {
                return px >= bl && px < br && py >= bt && py < bb && !water(px, py) && !solid(px, py) && !blocked(px, py);
            };

            if(vertical ? !land(ix + 7, edge_y) || !land(ix + 8, edge_y) : !land(edge_x, mid_y1) || !land(edge_x, mid_y2))
                continue;

            // one corner against a wall: slide to the open side first, so the hop doesn't end with
            // him partly in the wall
            auto wall = [&](int px, int py) { return !water(px, py) && (solid(px, py) || blocked(px, py)); };
            const bool wall1 = vertical ? wall(left_x, edge_y) : wall(edge_x, top_y);
            const bool wall2 = vertical ? wall(right_x, edge_y) : wall(edge_x, bottom_y);

            if(wall1 && wall2)
                continue;   // the gap is too narrow for him

            if(wall1 || wall2)
            {
                const int step = wall1 ? 1 : -1;

                if(!q30_move_xy(vertical ? step : 0, vertical ? 0 : step, false))
                    continue;

                ilswim = true;
                return true;
            }

            if(landswim >= q30_hop_out_delay())
            {
                hopclk = 1;
                hopdir = d2;
                return true;
            }

            ilswim = true;
            return false;
        }

        // in sideview he can't sink into water he stands on, as with walkflag()
        if(dir != d2 || (vertical && isSideview()))
            continue;

        // in, if every point just past that edge is water he can swim in and some of it is solid
        // (walkable water he just walks into)
        const int px[3] = { vertical ? left_x : edge_x, vertical ? ix + 8 : edge_x, vertical ? right_x : edge_x };
        const int py[3] = { vertical ? edge_y : top_y, vertical ? edge_y : iy + 8, vertical ? edge_y : bottom_y };
        bool all_water = true, any_solid = false;

        for(int q = 0; q < 3 && all_water; ++q)
        {
            const int cid = water(px[q], py[q]);
            all_water = cid && !blocked(px[q], py[q]) && !q30_ss_drowns(cid);
            any_solid = any_solid || solid(px[q], py[q]);
        }

        if(!all_water || !any_solid)
            continue;

        if(landswim >= q30_hop_in_delay())
        {
            hopclk = 2;
            return true;
        }

        ilswim = true;
        return false;
    }

    return false;
}

// upstream's slow_movement combos (mod_steps, moveheroOld and moveOld2)
bool LinkClass::q30_slow_combo(bool new_movement)
{
    bool slowcombo = (combo_class_buf[combobuf[MAPCOMBO(x+7,y+8)].type].slow_movement && (q30_hz() == 0 || (tmpscr->flags2 & fAIRCOMBOS))) ||
                     (isSideview() && (ON_SIDEPLATFORM || q30_on_svladder) && combo_class_buf[combobuf[MAPCOMBO(x+7,y+8)].type].slow_movement);

    // (the new movement rules' walk, upstream's mod_steps and moveOld2: only on the combo's effect square)
    if(slowcombo && new_movement && !q30_effect_square(x+7, y+8))
        slowcombo = false;

    return slowcombo;
}

bool LinkClass::q30_slow_charge()
{
    return charging > 0 &&     // (2.55/3.0: the sword's flag 10)
        q30_slow_charging((directWpn>-1 && itemsbuf[directWpn].family==itype_sword) ? directWpn : current_item_id(itype_sword));
}

// upstream's mod_steps: the combos' speed modifiers first (only qr_NEW_HERO_MOVEMENT2's
// movehero reads them; moveheroOld, which every other quest uses, never does), then
// swimming's multiplier and divisor, or the slow combo / slow charge: pix / div * mult
double LinkClass::q30_mod_step(double step, bool swim, bool slowcombo, bool slowcharging)
{
    step = q30_walk_speed_scale(int(x), int(y), int(z), step);
    int mult = 1, div = 1;

    if(swim)
    {
        const bool fast = zinit.link_swim_speed > 60;   // (init data before v34)
        mult = q30_swim_mult >= 0 ? q30_swim_mult : fast ? 2 : 1;
        div = q30_swim_div >= 0 ? q30_swim_div : fast ? 3 : 2;
    }
    else if(slowcharging && slowcombo)
        div = 2;
    else if(slowcharging || slowcombo)
    {
        mult = 2;
        div = 3;
    }

    if(!div)
        div = 1;

    return mult != 1 || div != 1 ? step / div * mult : step;
}

// ---- 3.0: "Cutscene Effects" combos that walk Link somewhere -------------------------
// (upstream's start_auto_walk, autowalk_move and finish_auto_walk. He goes straight there, through
// walls, over water and pits; until then his own code sees no button, and nothing hits him. Only
// qr_NEW_HERO_MOVEMENT2's movement walks him: without it he just stands there, as in upstream.)
bool LinkClass::q30_autowalking() { return q30_aw_on; }

void LinkClass::q30_start_autowalk(int to_x, int to_y)
{
    reset_hookshot();
    q30_aw_x = to_x;
    q30_aw_y = to_y;
    q30_aw_on = true;
    q30_no_control = q30_in_animate;
}

void LinkClass::q30_finish_autowalk()
{
    static bool ending = false;     // (a trigger's warp ends it too)

    if(!q30_aw_on || ending)
        return;

    ending = true;
    q30_autowalk_causes();
    ending = false;
    q30_aw_on = q30_no_control = false;     // (after them: another walk they started is dropped, as in upstream)
}

// a frame of it; true: this was Link's movement
bool LinkClass::q30_autowalk_frame()
{
    if(!q30_aw_on || !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))
        return false;

    pushing = 0;

    if(q30_pit_check_slide() > -1)
        q30_try_hover();

    q30_conv_face();
    const bool swim = action == swimming;

    if(!swim)
    {
        linkstep();

        if(charging == 0 && spins == 0 && q30_hz() == 0 && !(isSideview() && !ON_SIDEPLATFORM && !q30_on_svladder))
            action = walking;

        if(++link_count > (16 * link_animation_speed))
            link_count = 0;
    }
    else if(!(frame & 1))
        linkstep();

    const int ox = q30_region_offset_x() * 10000, oy = q30_region_offset_y() * 10000;
    const int fx = q30_raw(x) + ox, fy = q30_raw(y) + oy, gx = q30_aw_x, gy = q30_aw_y;

    if(fx == gx && fy == gy)
    {
        q30_finish_autowalk();
        return true;
    }

    int speed = q30_autowalk_speed();

    if(!speed)
    {
        const double own = q30_mod_step(q30_shield_step((q30_steprate + q30_step_boost) / 100.0), swim, q30_slow_combo(true), q30_slow_charge());
        speed = (int)(own * 10000);

        if(!speed)      // (or he'd never get there)
            speed = 10000;
    }

    // (upstream's numbers: the cosine and sine cut to four decimals first)
    const double angle = q30_atan2((gy - fy) / 10000.0, (gx - fx) / 10000.0);
    int dx = fx != gx ? (int)((int64_t)speed * (int)(q30_cos(angle) * 10000) / 10000) : 0;
    int dy = fy != gy ? (int)((int64_t)speed * (int)(q30_sin(angle) * 10000) / 10000) : 0;

    // reaching it, or going past it: just there
    if(q30_sign(gx - fx) != q30_sign(gx - fx - dx))
        dx = gx - fx;

    if(q30_sign(gy - fy) != q30_sign(gy - fy - dy))
        dy = gy - fy;

    // (upstream takes the step as a walk first, for what comes with one: the ladder)
    q30_move_ign_sv = q30_move_test = true;
    q30_move_xy(dx / 10000.0, dy / 10000.0, false);
    q30_move_ign_sv = q30_move_test = false;

    x = (fix)((fx + dx - ox) / 10000.0);
    y = (fix)((fy + dy - oy) / 10000.0);

    if(dx || dy)
    {
        if(abs(dx) > abs(dy))
            dir = dx < 0 ? left : right;
        else
            dir = dy < 0 ? up : down;
    }

    if(fx + dx == gx && fy + dy == gy)
        q30_finish_autowalk();

    return true;
}

// upstream's zfix::getInt: the nearest whole pixel, halves away from 0
static inline int q30_near(double v)
{
    return (int)(v < 0 ? ceil(v - 0.5) : floor(v + 0.5));
}

void LinkClass::q30_free_walk(int push)
{
    bool du = DrunkUp(), dd = DrunkDown(), dl = DrunkLeft(), dr = DrunkRight();
    bool freeform = get_bit(quest_rules, qr_FREEFORM) != 0;
    bool nohorz = isdungeon() && (y <= 26 || y >= 134) && !freeform && !toogam;
    bool novert = isdungeon() && (x <= 26 || x >= 214) && !freeform && !toogam;
    int movedir = -1;

    if(diagonalMovement)
    {
        if((holddir == up && !Up()) || (holddir == down && !Down()) ||
           (holddir == left && !Left()) || (holddir == right && !Right()))
            holddir = -1;

        bool can_turn = charging == 0 && spins == 0;

        if(du && (holddir == -1 || holddir == up) && !novert)
        {
            if(can_turn) dir = up;

            movedir = holddir = up;
            shiftdir = (dr && shiftdir != left && !nohorz) ? right : (dl && shiftdir != right && !nohorz) ? left : -1;
        }
        else if(dd && (holddir == -1 || holddir == down) && !novert)
        {
            if(can_turn) dir = down;

            movedir = holddir = down;
            shiftdir = (dr && shiftdir != left && !nohorz) ? right : (dl && shiftdir != right && !nohorz) ? left : -1;
        }
        else if(dl && (holddir == -1 || holddir == left) && !nohorz)
        {
            if(can_turn) dir = left;

            movedir = holddir = left;
            shiftdir = (du && shiftdir != down && !novert) ? up : (dd && shiftdir != up && !novert) ? down : -1;
        }
        else if(dr && (holddir == -1 || holddir == right) && !nohorz)
        {
            if(can_turn) dir = right;

            movedir = holddir = right;
            shiftdir = (du && shiftdir != down && !novert) ? up : (dd && shiftdir != up && !novert) ? down : -1;
        }
    }
    else
    {
        shiftdir = -1;
        holddir = -1;

        if(!novert && du) movedir = holddir = dir = up;
        else if(!novert && dd) movedir = holddir = dir = down;
        else if(!nohorz && dl) movedir = holddir = dir = left;
        else if(!nohorz && dr) movedir = holddir = dir = right;
    }

    if(movedir < 0 || inlikelike)
    {
        q30_ice_step(0, 0, push);
        return;
    }

    if(diagonalMovement && q30_new_hero_movement())    // (the way a sideview swim will face)
    {
        if(movedir == left || movedir == right)
            q30_ss_dir = movedir;
        else if(shiftdir == left || shiftdir == right)
            q30_ss_dir = shiftdir;
    }

    // Under the new movement rules Link walks (steprate + tmp_step_boost) / 100 pixels a frame
    // (upstream's moveOld2 and get_move); otherwise upstream's moveOld, about 1.5.
    const bool new_movement = q30_new_hero_movement();
    // (top-down swimming comes here only under the new movement rules: upstream's movehero, or
    // moveOld2)
    const bool swim = action == swimming;
    double step = new_movement ? q30_shield_step((q30_steprate + q30_step_boost) / 100.0) : 1.5;
    const bool slowcombo = q30_slow_combo(new_movement), slowcharging = q30_slow_charge();

    if(q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))
        step = q30_mod_step(step, swim, slowcombo, slowcharging);
    else if(swim)   // (moveOld2: 2/3 with a swim speed over 60, else 1/2; no slow combos)
        step = zinit.link_swim_speed > 60 ? step / 3 * 2 : step / 2;
    else if(slowcombo && slowcharging)
        step /= 2;
    else if(slowcombo || slowcharging)
        step = step * 2 / 3;

    double diag = (diagonalMovement && shiftdir != -1) ? step * 0.7071 : step;
    double dx = 0, dy = 0;
    double side = diag;     // the step across movedir, when Link walks diagonally
    bool still = false;     // moveOld2 with nowhere to go: it returns before the walk animation

    // moveheroOld and moveOld2: the step is fitted to the walls first (q30_fit_step, with last
    // frame's hero_newstep), then hero_newstep (_diag) is capped at the full step,
    // (steprate + tmp_step_boost) / 100, neither part of the step goes past it, and it becomes
    // the full step again. A shift that can't clear is dropped (shiftdir -1), and then the
    // step along movedir isn't cut to a diagonal one.
    // (upstream's moveheroOld: in sideview, up or down off a sideview ladder isn't walkable at all)
    const bool sv_block = new_movement && !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) && isSideview() && !toogam
                          && (movedir == up || movedir == down) && !q30_on_svladder && !(ladderx && laddery && ladderdir == up)
                          && !q30_is_side_swim();

    // upstream's moveheroOld with diagonal movement (moveOld2): blocked the way Link faces, he is
    // shoved round a corner by moveheroOld's own rule below, not movehero's shove (only
    // qr_NEW_HERO_MOVEMENT2's walk has that). Inside a 3.0 scrolling region as well.
    const bool q30_old_diag = diagonalMovement && new_movement && !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2);
    bool q30_old_blocked = false;
    bool q30_old_unwalkable = false;    // (moveOld2: no step along movedir then, only the shift)

    // (the walks before qr_NEW_HERO_MOVEMENT2: upstream's moveheroOld asks walkflag ahead of him first,
    // which puts the ladder out)
    if(q30_active() && !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) && !swim && !sv_block && !(ladderx + laddery) && can_deploy_ladder())
    {
        // (upstream's walkflag takes the nearest pixel)
        const double lx = double(x), ly = double(y), feet = ly + (bigHitbox ? 0 : 8);

        switch(movedir)
        {
        case up: walkflag(q30_near(lx), q30_near(feet - step), 2, up); break;
        case down: walkflag(q30_near(lx), q30_near(ly + 15 + step), 2, down); break;
        case left: walkflag(q30_near(lx - step), q30_near(feet), 1, left); break;
        default: walkflag(q30_near(lx + 15 + step), q30_near(feet), 1, right); break;
        }
    }

    if(new_movement && !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))
    {
        const double movepix = q30_shield_step((q30_steprate + q30_step_boost) / 100.0);
        const bool walkable = !sv_block && q30_fit_step(movedir, q30_hero_newstep, -1, 0);
        still = !walkable;

        if(swim)
            q30_swim_step_info(movedir, q30_hero_newstep, -1, 0);

        q30_old_blocked = !walkable && q30_old_diag && !sv_block;
        q30_old_unwalkable = !walkable;

        if(shiftdir >= 0 && diagonalMovement)
        {
            bool clear = q30_fit_step(shiftdir, q30_hero_newstep_diag, -1, 0);

            if(swim)
                q30_swim_step_info(shiftdir, q30_hero_newstep_diag, -1, 0);

            if(clear && walkable)
            {
                clear = q30_fit_step(shiftdir, q30_hero_newstep_diag, movedir, q30_hero_newstep);

                if(swim)
                    q30_swim_step_info(shiftdir, q30_hero_newstep_diag, movedir, q30_hero_newstep);
            }

            if(!clear)
            {
                side = 0;
                diag = step;
            }
            else
                still = false;
        }

        q30_hero_newstep = zc_min(q30_hero_newstep, movepix);
        q30_hero_newstep_diag = zc_min(q30_hero_newstep_diag, movepix);
        diag = zc_min(diag, q30_hero_newstep);
        side = zc_min(side, q30_hero_newstep_diag);
        q30_hero_newstep = q30_hero_newstep_diag = movepix;
    }

    switch(movedir)
    {
    case up: dy = -diag; break;
    case down: dy = diag; break;
    case left: dx = -diag; break;
    default: dx = diag; break;
    }

    // (upstream's moveOld2 takes the step along movedir only while moveheroOld found it walkable;
    // its walkflag can block where movexy's scr_walkflag wouldn't, e.g. a guy's room's top)
    if(q30_old_unwalkable && q30_active())
    {
        if(movedir == up || movedir == down)
            dy = 0;
        else
            dx = 0;
    }

    if(movedir == up || movedir == down)
    {
        if(shiftdir == left) dx = -side;
        else if(shiftdir == right) dx = side;
    }
    else
    {
        if(shiftdir == up) dy = -side;
        else if(shiftdir == down) dy = side;
    }

    if(q30_ice_step(dx, dy, push))      // (ice: he slides instead)
        return;

    // a step of 0 (Hero->Step = 0, or a combo that stops him) isn't walking: Link stands as he is
    // (upstream's new_engine_move and moveOld2 return at once)
    if(new_movement && !still && dx == 0 && dy == 0)
        return;

    if(q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) && q30_water_hop(dx, dy))
        return;

    if(swim)   // (upstream's new_engine_move: a swimming Link steps every other frame)
    {
        if(!(frame & 1) && !still && (dx != 0 || dy != 0))
            linkstep();
    }
    else if(!still)
    {
        linkstep();

        if(charging == 0 && spins == 0 && q30_hz() == 0 && !(isSideview() && !ON_SIDEPLATFORM && !q30_on_svladder))
            action = walking;

        if(++link_count > (16 * link_animation_speed))
            link_count = 0;
    }

    if(charging != 0 && attack == wHammer)
        return;

    static FILE *walk_dbg = getenv("ZC_WALK_DEBUG") ? fopen(getenv("ZC_WALK_DEBUG"), "w") : NULL;  // diagnostics

    if(walk_dbg)
    {
        const int py = movedir == up ? int(y) + 7 : movedir == down ? int(y) + 17 : int(y) + 8;
        const int px = movedir == left ? int(x) - 2 : movedir == right ? int(x) + 17 : int(x);
        fprintf(walk_dbg, "%d dir %d dx %.4f dy %.4f at %.4f,%.4f walkable %d gridlock %d diag %d drown %d oldwarp %d nhm2 %d smarter %d action %d | %d,%d:", frame, movedir, dx, dy, double(x), double(y), still ? 0 : 1,
                q30_no_gridlock() ? 0 : 1, diagonalMovement ? 1 : 0, get_bit(quest_rules, qr_DROWN) ? 1 : 0, get_bit(quest_rules, qr_OLDSTYLEWARP) ? 1 : 0,
                q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) ? 1 : 0, q30_quest_rule(217) ? 1 : 0, int(action), px, py);

        for(int i = 0; i < 3; ++i)
        {
            const int qx = (movedir == up || movedir == down) ? px + i * 8 - (i == 2 ? 1 : 0) : px, qy = (movedir == up || movedir == down) ? py : py + i * 4;

            if(qx >= 0 && qx < 256 && qy >= 0 && qy < 176)
            {
                const int cid = MAPCOMBO(qx, qy);
                const Q30Combo *qc = q30_combo(cid);
                fprintf(walk_dbg, " [%d,%d cid %d type %d walk %x usr %lx wf %d]", qx, qy, cid, combobuf[cid].type, qc ? qc->walk : combobuf[cid].walk,
                        qc ? (unsigned long)qc->usrflags : 0UL, _walkflag(qx, qy, 1) ? 1 : 0);
            }
        }

        fprintf(walk_dbg, " items ladder %d flippers %d\n", current_item(itype_ladder), current_item(itype_flippers));
        fflush(walk_dbg);
    }
    q30_old_walk_step = !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2);
    bool moved;

    // (upstream's moveOld2, qr_NEW_HERO_MOVEMENT's walk, moves Link by the fitted step itself,
    // sprite::move: moveheroOld's walkflag already said where he may go)
    if(q30_active() && new_movement && !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) && !isSideview())
    {
        x = fix(double(x) + dx);
        y = fix(double(y) + dy);
        moved = !q30_old_unwalkable;

        // (moveOld2 then looks 4 pixels up from there, whichever way he went: he may hop in, or the ladder comes out)
        execute(walkflag(q30_near(double(x)), q30_near(double(y)) + (bigHitbox ? 0 : 8) - 4, 2, up));
    }
    else
        moved = q30_move_xy(dx, dy, !q30_old_diag) && !(q30_old_unwalkable && q30_active());   // (moveheroOld: !walkable)

    q30_old_walk_step = false;

    // upstream keeps Link's position in 1/10000 pixels (zfix); a 2.55 step doesn't fit 1/65536
    // pixels, so put him back on that grid each step, or the error grows until a position
    // upstream has at .5 lands under it (and rounds the other way, e.g. the camera)
    x = fix(floor(double(x) * 10000 + 0.5) / 10000);
    y = fix(floor(double(y) * 10000 + 0.5) / 10000);

    // upstream's corner-shove after an unwalkable step with diagonal movement: whole pixels, a
    // pixel round a corner he clips, else pushing (only the sideview case is upstream's here)
    if(sv_block)
    {
        if(diagonalMovement && shiftdir == -1)
            q30_side_swim_blocked(movedir, push, true);
        else if(diagonalMovement)
            pushing = push + 1;

        return;
    }

    if(q30_old_blocked && !moved)
        q30_side_swim_blocked(movedir, push, shiftdir == -1);  // (moveheroOld's corner-shove, else a push)
    else if(moved)
        return;
    else
        pushing = push + 1;

    // (qr_NEW_HERO_MOVEMENT2's walk has the ladder in q30_move_xy)
    if(q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))
        return;

    // Blocked: let 2.53's walkflag start a hop into water or put the ladder down.
    int top = int(y) + (bigHitbox ? 0 : 8);
    WalkflagInfo info;

    switch(movedir)
    {
    case up: info = walkflag(int(x), top - 2, 2, up); break;
    case down: info = walkflag(int(x), int(y) + 17, 2, down); break;
    case left: info = walkflag(int(x) - 2, top, 1, left); break;
    default: info = walkflag(int(x) + 17, top, 1, right); break;
    }

    // (qr_NEW_HERO_MOVEMENT2's walk hops into and out of water by q30_water_hop alone, and a swimming
    // step of qr_NEW_HERO_MOVEMENT's has been seen to: q30_swim_step_info)
    if(!q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) && !(swim && new_movement))
        execute(info);
}

// ---- 2.55/3.0 sideview swimming: each frame's upkeep and the movement ------------------
// (upstream's hero.cpp; the state and SetSwim are at the top of this file)

// zfix keeps four decimals, cut off: its products and quotients, for the swim steps
static inline double q30_ss_zfix(double v)
{
    return (v < 0 ? ceil(v * 10000) : floor(v * 10000)) / 10000;
}

// upstream's zfix::getInt, which its whole-pixel look-ups here go through: the nearest pixel,
// halves away from 0 (not cut off, as the free walk's q30_round)
static inline int q30_ss_int(double v)
{
    return (int)(v < 0 ? ceil(v - 0.5) : floor(v + 0.5));
}

// upstream keeps Link's position in 1/10000 pixels; put him back on that grid after a step
static inline fix q30_ss_grid(double v)
{
    return fix(floor(v * 10000 + 0.5) / 10000);
}

// Each frame Link swims, attacks or is hit in a sideview screen's water (animate's
// sideswimming, sideswimattacking and sideswimhit case): once any of his four points is out of
// the water he stops swimming, and gravity has him again.
void LinkClass::q30_side_swim_tick()
{
    if(DRIEDLAKE)
    {
        if(action != swimming)      // (the swimming case does this for itself)
        {
            action = none;
            hopclk = 0;
        }

        q30_ss = false;
        return;
    }

    if(action == attacking && (frame & 1))     // (so does it step)
        linkstep();

    const int ix = q30_ss_int(double(x)), iy = q30_ss_int(double(y));

    // in solid water Link hops out, as in any water
    if(_walkflag(x + 7, y + (bigHitbox ? 6 : 11), 1) || _walkflag(x + 7, y + (bigHitbox ? 9 : 12), 1) ||
       _walkflag(x + 8, y + (bigHitbox ? 6 : 11), 1) || _walkflag(x + 8, y + (bigHitbox ? 9 : 12), 1))
        return;

    // (y + 14 as the check that starts the swim, q30_drown_water: a pixel lower, he stopped and started
    // it again every frame at the water's bottom edge and couldn't swim out)
    if(!iswater(MAPCOMBO(ix + 4, iy + 9)) || !iswater(MAPCOMBO(ix + 4, iy + 14)) ||
       !iswater(MAPCOMBO(ix + 11, iy + 9)) || !iswater(MAPCOMBO(ix + 11, iy + 14)))
    {
        hopclk = 0;
        diveclk = 0;

        if(action != attacking)
            action = none;

        hopdir = -1;
        q30_ss = false;
    }
}

// Sideview gravity's part: no falling in the water. With no direction held Link drifts by the
// swim gravity (down when positive) while that way is open.
void LinkClass::q30_side_swim_float()
{
    fall = hoverclk = jumping = 0;
    q30_hover_rest = 0;
    q30_hover_out = false;      // (upstream's hoverflags: his boots work again when he jumps out)

    if(DrunkUp() || DrunkDown() || DrunkLeft() || DrunkRight() || autostep)
        return;

    const int ix = q30_ss_int(double(x));
    const int above = q30_ss_int(double(y) + (bigHitbox ? 0 : 8) - 2);
    WalkflagInfo info = q30_ss_grav < 0 ? walkflag(ix, above, 2, up) : walkflag(ix, q30_ss_int(double(y) + 15 + 2), 2, down);

    execute(info);

    if(!info.isUnwalkable() && (q30_ss_grav > 0 || iswater(MAPCOMBO(ix, above))))
        y = q30_ss_grid(double(y) + q30_ss_grav / 10000.0);
}

// The way Link faces after a swim step d2 (moveOld2's and get_move's): not turned by an attack,
// and under qr_SIDESWIMDIR only ever left or right.
void LinkClass::q30_side_swim_face(int d2)
{
    const bool swimdir = q30_quest_rule(245);
    const bool vert = d2 == up || d2 == down;

    if((charging == 0 || attack == wHammer) && spins == 0 && (attackclk != HAMMERCHARGEFRAME || q30_quest_rule(491))
       && action != attacking && !(swimdir && vert))
        dir = d2;
    else if(swimdir && vert && (shiftdir == left || shiftdir == right) && charging == 0 && spins == 0)
        dir = shiftdir;
}

// Swimming up through the surface: the init data's jump throws Link out of the water (he stops
// swimming); with none he is put back by the step dy he took.
void LinkClass::q30_side_swim_surface(double dy)
{
    if(q30_ss_jump != 0)
    {
        fall = fix(-(FEATHERJUMP * (q30_ss_jump / 10000.0)));
        sfx(WAV_ZN1SPLASH, int(x));
        hopclk = 0;
        action = (charging || spins) ? attacking : none;
        q30_ss = false;
    }
    else
        y = q30_ss_grid(double(y) - dy);
}

// upstream's moveOld2 for the sideview swimming actions: a step at the init data's up, side or
// down rate. d2 is the way; walkable and shiftdir are as moveheroOld left them.
void LinkClass::q30_side_swim_step(int d2)
{
    if(inlikelike)
        return;

    const double movepix = (q30_steprate + q30_step_boost) / 100.0;
    const int top = bigHitbox ? 0 : 8;
    double steps[4];    // up, down, left, right
    double dx = 0, dy = 0;
    bool checkladder = false;

    steps[up] = q30_ss_up / -100.0;
    steps[down] = q30_ss_down / 100.0;
    steps[left] = q30_ss_side / -100.0;
    steps[right] = q30_ss_side / 100.0;

    // (a top-down swim's 2/3 or 1/2 speed isn't this swim's; charging and slow combos still slow it)
    const bool slowcombo = (combo_class_buf[combobuf[MAPCOMBO(x+7,y+8)].type].slow_movement && (q30_hz() == 0 || (tmpscr->flags2 & fAIRCOMBOS))) ||
                           (isSideview() && (ON_SIDEPLATFORM || q30_on_svladder) && combo_class_buf[combobuf[MAPCOMBO(x+7,y+8)].type].slow_movement);
    const bool slowcharging = charging > 0 &&
        q30_slow_charging((directWpn>-1 && itemsbuf[directWpn].family==itype_sword) ? directWpn : current_item_id(itype_sword));

    for(int i = 0; i < 4; ++i)
    {
        if(slowcharging != slowcombo)
            steps[i] = q30_ss_zfix(q30_ss_zfix(steps[i] / 3.0) * 2);
        else if(slowcharging && slowcombo)
            steps[i] = q30_ss_zfix(steps[i] / 2);
    }

    if(diagonalMovement)
    {
        const bool vert = d2 == up || d2 == down;
        const bool across = vert ? (shiftdir == left || shiftdir == right) : (shiftdir == up || shiftdir == down);

        if(across && q30_hero_newstep > 0 && q30_hero_newstep_diag > 0)
            for(int i = 0; i < 4; ++i)
                steps[i] = q30_ss_zfix(steps[i] * 0.7071);

        const bool surface = !iswater(MAPCOMBO(q30_ss_int(double(x)), q30_ss_int(double(y) + top + floor(steps[up]))));

        if(vert)
        {
            if(across)
                dx = steps[shiftdir];

            if(walkable)
            {
                dy = steps[d2];
                checkladder = d2 == up && surface;
            }
        }
        else
        {
            if(across)
            {
                dy = steps[shiftdir];
                checkladder = shiftdir == up && surface;
            }

            if(walkable)
                dx = steps[d2];
        }
    }
    else if(d2 == up || d2 == down)
        dy = steps[d2];
    else
        dx = steps[d2];

    q30_hero_newstep = q30_hero_newstep_diag = movepix;
    q30_side_swim_face(d2);

    if(dx == 0 && dy == 0)
        return;

    if(!(frame & 1))
        linkstep();

    if(charging != 0 && attack == wHammer)
        return;

    x = q30_ss_grid(double(x) + dx);
    y = q30_ss_grid(double(y) + dy);

    const double head = double(y) + top - 4;
    WalkflagInfo info = walkflag(q30_ss_int(double(x)), q30_ss_int(head), 2, up);

    execute(info);

    if(checkladder && !info.isUnwalkable() && head > 0)
        q30_side_swim_surface(dy);
}

// moveheroOld's wall checks with diagonal movement: the step s the way d from where Link is,
// along his way (main) or across it.
LinkClass::WalkflagInfo LinkClass::q30_side_swim_probe(int d, double s, bool main)
{
    const double bx = double(x), by = double(y);
    const int top = bigHitbox ? 0 : 8;
    WalkflagInfo info;

    if(d == up)
    {
        const double ty = by - s;
        const int py = q30_ss_int(top + ty);

        info = walkflag(q30_ss_int(bx), py, 2, up) || walkflag(q30_ss_int(bx + 15), py, 1, up);

        if(ty < 0 && !bigHitbox)    // (the screen above)
        {
            info = info || walkflag(q30_ss_int(bx), 0, 2, up);
            info = info || walkflag(q30_ss_int(bx + 15), 0, 1, up);
        }

        info = info || walkflagMBlock(q30_ss_int(bx + 15), py);
    }
    else if(d == down)
    {
        const int py = q30_ss_int(15 + by + s);

        info = walkflag(q30_ss_int(bx), py, 2, down);

        if(int(floor(bx)) & 7)
            info = info || walkflag(q30_ss_int(bx + 15), py, 1, down);
        else
            info = info || walkflagMBlock(q30_ss_int(bx + 15), py);
    }
    else
    {
        const int px = q30_ss_int(d == left ? bx - s : bx + 15 + s);

        info = walkflag(px, q30_ss_int(by + top), 1, d);

        if(main)
            info = info || walkflag(px, q30_ss_int(by + 8), 1, d);

        info = info || walkflag(px, q30_ss_int(by + 15), 1, d);
    }

    return info;
}

// Blocked the way d with nothing held across it: Link is put on whole pixels and nudged round a
// corner he only clips, else he pushes. (With diagonal movement always; with four ways only
// off the half-tile grid, shove false otherwise.)
void LinkClass::q30_side_swim_blocked(int d, int push, bool shove)
{
    if(!shove)
    {
        pushing = push + 1;
        return;
    }

    x = q30_ss_int(double(x));
    y = q30_ss_int(double(y));

    const int ix = int(x), iy = int(y), top = bigHitbox ? 0 : 8;
    const bool sensitive = q30_quest_rule(Q30_QR_SENSITIVE_SOLID_DAMAGE);
    const bool no_damage = hclk || q30_quest_rule(Q30_QR_LENIENT_SOLID_DAMAGE) || get_bit(quest_rules, qr_NOSOLIDDAMAGECOMBOS) ||
                           (q30_hz() > 0 && !(tmpscr->flags2 & fAIRCOMBOS));

    if(d == up || d == down)
    {
        const int py = d == up ? iy + top - 1 : iy + 16;

        if(!_walkflag(ix, py, 1) && !_walkflag(ix + 8, py, 1) && _walkflag(ix + 15, py, 1))
        {
            if(no_damage || !checkdamagecombos(ix + (sensitive ? 15 : 11), py))
                x = ix - 1;
        }
        else if(_walkflag(ix, py, 1) && !_walkflag(ix + 7, py, 1) && !_walkflag(ix + 15, py, 1))
        {
            if(no_damage || !checkdamagecombos(ix + (sensitive ? 0 : 4), py))
                x = ix + 1;
        }
        else
            pushing = push + 1;
    }
    else
    {
        const int px = d == left ? ix - 1 : ix + 16, v2 = bigHitbox ? 8 : 12;

        if(!_walkflag(px, iy + top, 1) && !_walkflag(px, iy + v2, 1) && _walkflag(px, iy + 15, 1))
        {
            if(no_damage || !checkdamagecombos(px, iy + (sensitive ? 15 : 11)))
                y = iy - 1;
        }
        else if(_walkflag(px, iy + top, 1) && !_walkflag(px, iy + v2 - 1, 1) && !_walkflag(px, iy + 15, 1))
        {
            if(no_damage || !checkdamagecombos(px, iy + top + (sensitive ? 0 : 4)))
                y = iy + 1;
        }
        else
            pushing = push + 1;
    }
}

// Link's movement while he swims in a sideview screen's water: upstream's moveheroOld (its
// qr_NEW_HERO_MOVEMENT walk, which this swim always takes) or, under qr_NEW_HERO_MOVEMENT2,
// movehero with get_move and movexy.
void LinkClass::q30_side_swim_move(int push)
{
    const bool du = DrunkUp(), dd = DrunkDown(), dl = DrunkLeft(), dr = DrunkRight();
    const bool freeform = get_bit(quest_rules, qr_FREEFORM) != 0;
    const bool can_turn = charging == 0 && spins == 0;
    const bool swimdir = q30_quest_rule(245);       // qr_SIDESWIMDIR: Link only faces left or right
    const bool edge_x = isdungeon() && (x <= 26 || x >= 214) && !freeform;
    const bool edge_y = isdungeon() && (y <= 26 || y >= 134) && !freeform;
    const int top = bigHitbox ? 0 : 8;
    WalkflagInfo info;

    if(diagonalMovement && ((holddir == up && !Up()) || (holddir == down && !Down()) ||
                            (holddir == left && !Left()) || (holddir == right && !Right())))
        holddir = -1;

    const bool go_up = du && (holddir == -1 || holddir == up), go_down = dd && (holddir == -1 || holddir == down);
    const bool go_left = dl && (holddir == -1 || holddir == left), go_right = dr && (holddir == -1 || holddir == right);

    if(q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))
    {
        const bool nohorz = edge_y && !toogam, novert = edge_x && !toogam;
        int movedir = -1;

        if(!diagonalMovement)
        {
            shiftdir = holddir = -1;

            if(!novert && du) movedir = up;
            else if(!novert && dd) movedir = down;
            else if(!nohorz && dl) movedir = left;
            else if(!nohorz && dr) movedir = right;

            if(movedir >= 0)
                holddir = dir = movedir;
        }
        else if((go_up || go_down) && !novert)
        {
            movedir = holddir = go_up ? up : down;

            if(can_turn && action != attacking && !swimdir)
                dir = movedir;

            shiftdir = (dr && shiftdir != left && !nohorz) ? right : (dl && shiftdir != right && !nohorz) ? left : -1;

            if(shiftdir >= 0 && can_turn)
            {
                if(swimdir)
                    dir = shiftdir;

                q30_ss_dir = shiftdir;
            }
        }
        else if((go_left || go_right) && !nohorz)
        {
            movedir = holddir = go_left ? left : right;

            if(can_turn && action != attacking)
                dir = movedir;

            q30_ss_dir = movedir;
            shiftdir = (du && shiftdir != down && !novert) ? up : (dd && shiftdir != up && !novert) ? down : -1;
        }

        if(movedir < 0 || inlikelike)
            return;

        const bool vert = movedir == up || movedir == down;
        const double scale = (diagonalMovement && shiftdir >= 0) ? 0.7071 : 1;
        const double up_step = q30_ss_zfix(q30_ss_up / -100.0 * scale), down_step = q30_ss_zfix(q30_ss_down / 100.0 * scale);
        const double side_step = q30_ss_zfix(q30_ss_side / 100.0 * scale);
        const int hd = vert ? shiftdir : movedir, vd = vert ? movedir : shiftdir;
        const double dx = hd == left ? -side_step : hd == right ? side_step : 0;
        const double dy = vd == up ? up_step : vd == down ? down_step : 0;

        q30_side_swim_face(movedir);

        if(q30_water_hop(dx, dy))
            return;

        if(!(frame & 1))
            linkstep();

        if(charging != 0 && attack == wHammer)
            return;

        const bool moved = q30_move_xy(dx, dy, true);

        x = q30_ss_grid(double(x));
        y = q30_ss_grid(double(y));

        if(dy < 0 && !iswater(MAPCOMBO(q30_ss_int(double(x)), q30_ss_int(double(y) + top - 2)))
           && q30_can_move(0, -2) && double(y) + top - 4 > 0)
        {
            if(q30_ss_jump != 0)
                q30_side_swim_surface(0);
            else
                q30_move_xy(0, -dy, false);
        }

        if(!moved)
            pushing = push + 1;

        return;
    }

    if(diagonalMovement)
    {
        int d = -1;

        walkable = false;

        if(go_up && !(edge_x && !toogam)) d = up;
        else if(go_down && !(edge_x && !toogam)) d = down;
        else if(go_left && !(edge_y && !toogam)) d = left;
        else if(go_right && !(edge_y && !toogam)) d = right;

        if(d < 0)
            return;

        const bool vert = d == up || d == down;

        holddir = d;

        if(vert)
        {
            if(can_turn && action != attacking && !swimdir)
                dir = d;

            shiftdir = (dr && shiftdir != left) ? right : (dl && shiftdir != right) ? left : -1;

            if(shiftdir >= 0 && can_turn)
            {
                if(swimdir)
                    dir = shiftdir;

                q30_ss_dir = shiftdir;
            }
        }
        else
        {
            if(can_turn && action != attacking)
                dir = d;

            q30_ss_dir = d;
            shiftdir = (du && shiftdir != down) ? up : (dd && shiftdir != up) ? down : -1;
        }

        // the step along d: while it ends in a wall Link's position is rounded, then the step cut
        for(;;)
        {
            info = q30_side_swim_probe(d, q30_hero_newstep, true);
            execute(info);

            if(!info.isUnwalkable())
            {
                walkable = true;
                break;
            }

            fix &pos = vert ? y : x;
            const double p = double(pos);

            if(p != floor(p))
                pos = fix(p < 0 ? ceil(p - 0.5) : floor(p + 0.5));
            else if(q30_hero_newstep > 1)
                q30_hero_newstep = q30_hero_newstep != floor(q30_hero_newstep) ? floor(q30_hero_newstep) : q30_hero_newstep - 1;
            else
                break;
        }

        // the step across it, and the corner both lead to; a blocked one is dropped for this frame
        const int s = shiftdir;

        if(vert ? edge_y : edge_x)
            shiftdir = -1;

        while(shiftdir != -1)
        {
            info = q30_side_swim_probe(s, q30_hero_newstep_diag, false);
            execute(info);

            if(!info.isUnwalkable())
            {
                if(!walkable)
                    break;

                const double hs = vert ? q30_hero_newstep_diag : q30_hero_newstep, vs = vert ? q30_hero_newstep : q30_hero_newstep_diag;
                const int h = vert ? s : d, v = vert ? d : s;
                const int px = q30_ss_int(h == left ? double(x) - hs : double(x) + 15 + hs);
                const int py = q30_ss_int(v == up ? top + double(y) - vs : double(y) + 15 + vs);

                info = walkflag(px, py, 1, s);
                execute(info);

                if(!info.isUnwalkable())
                    break;
            }

            fix &pos = vert ? x : y;
            const double p = double(pos);

            if(p != floor(p))
                pos = fix(p < 0 ? ceil(p - 0.5) : floor(p + 0.5));
            else if(q30_hero_newstep_diag > 1)
                q30_hero_newstep_diag = q30_hero_newstep_diag != floor(q30_hero_newstep_diag) ? floor(q30_hero_newstep_diag) : q30_hero_newstep_diag - 1;
            else
                shiftdir = -1;
        }

        q30_side_swim_step(d);
        shiftdir = s;

        if(!walkable)
        {
            if(shiftdir == -1)
                q30_side_swim_blocked(d, push, true);
            else
                pushing = push + 1;
        }

        return;
    }

    // Four ways: up or down first, then left or right when that is blocked or not held.
    if(!(edge_x && !toogam) && (du || dd))
    {
        const int d = du ? up : down;
        double tx = double(x), ty = double(y), ts = q30_hero_newstep;

        for(;;)
        {
            const int py = q30_ss_int(d == up ? ty + top - ts : ty + 15 + ts);

            info = walkflag(q30_ss_int(tx), py, 2, d);

            // the far corner in a wall counts, unless both corners are (solid) water
            if(_walkflag(int(tx + 15), int(d == up ? ty + top - ts : ty + 15 + ts), 1) && !(iswater(MAPCOMBO(q30_ss_int(tx), py)) && iswater(MAPCOMBO(q30_ss_int(tx + 15), py))))
                info.setUnwalkable(true);

            if(!info.isUnwalkable())
                break;

            if(ty != floor(ty))
                ty = floor(ty);
            else if(ts > 1)
                ts = ts != floor(ts) ? floor(ts) : ts - 1;
            else
                break;
        }

        execute(info);

        if(!info.isUnwalkable())
        {
            x = fix(tx);
            y = fix(ty);
            q30_hero_newstep = ts;
            q30_side_swim_step(d);
            return;
        }

        if(!dl && !dr)
        {
            q30_side_swim_blocked(d, push, q30_no_gridlock());

            if(can_turn)
                dir = d;

            return;
        }
    }

    if(edge_y && !toogam)
        return;

    if(dl || dr)
    {
        const int d = dl ? left : right;
        double tx = double(x), ty = double(y), ts = q30_hero_newstep;

        for(;;)
        {
            const int px = q30_ss_int(d == left ? tx - ts : tx + 15 + ts);

            info = walkflag(px, q30_ss_int(ty + top), 1, d) || walkflag(px, q30_ss_int(ty), 1, d);

            if(q30_ss_int(double(y)) & 7)
                info = info || walkflag(px, q30_ss_int(ty + 16), 1, d);

            if(!info.isUnwalkable())
                break;

            if(tx != floor(tx))
                tx = floor(tx);
            else if(ts > 1)
                ts = ts != floor(ts) ? floor(ts) : ts - 1;
            else
                break;
        }

        execute(info);

        if(!info.isUnwalkable())
        {
            x = fix(tx);
            y = fix(ty);
            q30_hero_newstep = ts;
            q30_side_swim_step(d);
            return;
        }

        if(!du && !dd)
        {
            q30_side_swim_blocked(d, push, q30_no_gridlock());

            if(can_turn)
                dir = d;
        }
    }
}

// qr_BETTER_RAFT: a dock whose raft path doesn't lead the way Link faces can still start
// the raft along whichever direction does have a raft flag.
// ---- 2.55+ slopes: upstream's hero.cpp slope handling ------------------------------
// Every function returns at once on a screen without slopes, so 2.53 quests never get here.
// Positions are zfix raw values (1/10000 pixel), as in q30_triggers.cpp's slope code.

void LinkClass::q30_slope_box(int yofs, int &bx, int &by, int &bw, int &bh)
{
    bx = q30_raw(x);
    by = q30_raw(y) + (bigHitbox ? 0 : 80000) + yofs;
    bw = 160000;
    bh = bigHitbox ? 160000 : 80000;
}

// The start of Link's frame: upstream's old_x and old_y.
// Test aids for 2.55+ quests: ZC_SLOPE_TEST="dmap,screen,x,y" warps there on the first frame
// of play (the Goto cheat's way) and puts Link at x,y; ZC_SLOPE_TRACE=file logs Link on
// screens with slopes.
void LinkClass::q30_slopes_begin()
{
    static int test = -1, tdmap = 0, tscr = 0, tx = 0, ty = 0;

    q30_platformfell = false;

    if(!q30_active())
        return;

    if(test < 0)
    {
        const char *t = getenv("ZC_SLOPE_TEST");
        test = (t && sscanf(t, "%d,%d,%d,%d", &tdmap, &tscr, &tx, &ty) == 4) ? 1 : 0;

        if(test)
        {
            cheat_goto_dmap = tdmap;
            cheat_goto_screen = tscr;
            do_cheat_goto = true;
        }

        const char *tr = getenv("ZC_SLOPE_TRACE");
        q30_slope_trace = tr ? fopen(tr, "w") : NULL;
    }
    else if(test == 1 && currdmap == tdmap)
    {
        x = tx;
        y = ty;
        fall = 0;
        test = 2;

        // more test aids: ZC_TEST_ITEMS="id,id" gives items, ZC_TEST_BITEM=id puts one on B,
        // ZC_TEST_LIFE / ZC_TEST_RUPEES set those, ZC_TEST_BOTTLE="slot,type" fills a bottle slot
        if(const char *gi = getenv("ZC_TEST_ITEMS"))
            for(const char *p = gi; *p;)
            {
                int id = atoi(p);

                if(id > 0 && id < q30_items_end())
                    getitem(id, true);

                while(*p && *p != ',')
                    ++p;

                if(*p)
                    ++p;
            }

        if(const char *gb = getenv("ZC_TEST_BITEM"))
            Bwpn = directItemB = atoi(gb);

        if(const char *gl = getenv("ZC_TEST_LIFE"))
            game->set_life((word)atoi(gl));

        if(const char *gr = getenv("ZC_TEST_RUPEES"))
            game->set_rupies((word)atoi(gr));

        int bslot = 0, btype = 0, did = 0, dx = 0, dy = 0;

        if(const char *gd = getenv("ZC_TEST_DROP"))     // "id,x,y": an item on the ground
            if(sscanf(gd, "%d,%d,%d", &did, &dx, &dy) == 3 && did > 0 && did < q30_items_end())
                additem(dx, dy, did, 0);

        if(const char *gs = getenv("ZC_TEST_BOTTLE"))
            if(sscanf(gs, "%d,%d", &bslot, &btype) == 2)
                q30_set_bottle_slot(bslot, btype);

        // the screen's solidity by quarter tiles: # solid, / slope, . open
        for(int r = 0; q30_slope_trace && r < 22; ++r)
        {
            char row[33];

            for(int c = 0; c < 32; ++c)
            {
                bool sl = q30_check_slope((c * 8) * 10000, (r * 8) * 10000, 80000, 80000, false, false) != 0;
                row[c] = sl ? '/' : _walkflag(c * 8 + 4, r * 8 + 4, 1) ? '#' : '.';
            }

            row[32] = 0;
            fprintf(q30_slope_trace, "map %2d %s\n", r * 8, row);
        }
    }

    static FILE *link_trace = getenv("ZC_LINK_TRACE") ? fopen(getenv("ZC_LINK_TRACE"), "w") : NULL;  // diagnostics

    if(link_trace)
    {
        fprintf(link_trace, "%d scr %d x %.4f y %.4f dir %d action %d keys %d%d%d%d ctype %d conv %d\n", frame, currscr, double(x), double(y), dir, int(action),
                Up(), Down(), Left(), Right(), COMBOTYPE(x+7,y+(bigHitbox?8:12)), is_on_conveyor ? 1 : 0);
        fprintf(link_trace, "    lstep %d pushing %d attackclk %d link_count %d style %d\n", int(lstep), int(pushing), int(attackclk), int(link_count), int(zinit.linkanimationstyle));
        fflush(link_trace);
    }

    if(q30_slope_trace && getenv("ZC_TEST_ITEMS") && test == 2)
    {
        fprintf(q30_slope_trace, "%d scr %d x %.1f y %.1f life %d rupies %d action %d bottles %d %d %d %d B %d keys %d%d%d%d\n", frame, currscr, double(x), double(y),
                game->get_life(), game->get_rupies(), int(action), q30_bottle_slot(0), q30_bottle_slot(1), q30_bottle_slot(2), q30_bottle_slot(3), Bwpn,
                Up(), Down(), Left(), Right());
        fflush(q30_slope_trace);
    }
    else if(q30_slope_trace && q30_slopes_here())
    {
        fprintf(q30_slope_trace, "%d scr %d x %.4f y %.4f fall %d jump %d slopeid %d onplat %d action %d keys %d%d%d%d\n", frame, currscr,
                double(x), double(y), int(fall), jumping, q30_slopeid, q30_onplatid, int(action), Up(), Down(), Left(), Right());
        fflush(q30_slope_trace);
    }

    q30_slope_ox = q30_raw(x);
    q30_slope_oy = q30_raw(y) + (bigHitbox ? 0 : 80000);
}

// Standing on a slope in sideview (the slope test of upstream's on_sideview_solid_oldpos).
bool LinkClass::q30_slope_under(int yofs, bool fallthrough)
{
    if(!q30_slopes_here() || !isSideview())
        return false;

    int bx, by, bw, bh;
    q30_slope_box(yofs + 1, bx, by, bw, bh);
    return q30_check_new_slope(bx, by, bw, bh, q30_slope_ox, q30_slope_oy, fallthrough, true, q30_slopeid) < 0;
}

// upstream's platform_fallthrough
bool LinkClass::q30_fallthrough_input()
{
    if(!(q30_quest_rule(181) ? DrunkDown() : Down()))
        return false;

    if(q30_quest_rule(180))     // qr_DOWN_FALL_THROUGH_SIDEVIEW_PLATFORMS
        return true;

    if(jumping < 0 && q30_quest_rule(183))
        return true;

    // about to step onto a slope: a full 16x16 box at Link's own position
    int hx = q30_raw(x), hy = q30_raw(y), oy = q30_slope_oy - (bigHitbox ? 0 : 80000);

    if(q30_check_new_slope(hx, hy + 1, 160000, 160000, q30_slope_ox, oy, false, true, 0) < 0)
        return false;

    return q30_check_new_slope(hx, hy + 10001, 160000, 160000, q30_slope_ox, oy, false, true, 0) < 0
        || q30_check_new_slope(hx, hy + 20001, 160000, 160000, q30_slope_ox, oy, false, true, 0) < 0;
}

// upstream's on_sideview_solid_oldpos: misc 1 leaves slopes out, 2 tests only slopes, 3 lets
// slopes marked to fall through be fallen through.
bool LinkClass::q30_sideview_solid(int yofs, bool ignore_fallthrough, int misc)
{
    int bx, by, bw, bh;
    q30_slope_box(yofs + 1, bx, by, bw, bh);

    if(misc != 1 && q30_check_new_slope(bx, by, bw, bh, q30_slope_ox, q30_slope_oy, misc == 3, true, q30_slopeid) < 0)
        return true;

    if(misc == 2)
        return false;

    double fy = double(y) + yofs / 10000.0;
    int ix = q30_round(double(x)), iy = q30_round(fy);     // truncated, as upstream's zfix_round

    if(_walkflag(ix + 4, iy + 16, 1) || _walkflag(ix + 12, iy + 16, 1))
        return true;

    if(q30_solid_ffc_point(double(x) + 4, fy + 16) || q30_solid_ffc_point(double(x) + 12, fy + 16))     // (to the 1/10000 pixel)
        return true;

    if(fy >= 160 && currscr >= 0x70 && !(tmpscr->flags2 & wfDOWN))
        return true;

    if(!ignore_fallthrough && q30_fallthrough_input())
        return false;

    if(misc != 1 && q30_check_new_slope(bx, by, bw, bh, q30_slope_ox, q30_slope_oy, false, true, q30_slopeid) < 0)
        return true;

    // a sideview platform or a sideview ladder's top right under him, standing on the tile's edge
    // (upstream's checkSVLadderPlatform, which takes whole pixels as zfix's getInt: the nearest,
    // halves away from 0, not cut off as _walkflag's)
    const int rx = q30_ss_int(double(x)), ry = q30_ss_int(fy);
    return ry % 16 == 0 && (q30_sideview_platform_at(rx + 4, ry + 16) || q30_sideview_platform_at(rx + 12, ry + 16));
}

// upstream's isStanding(true) (Hero->Standing): on the ground, in sideview on something solid
// or a ladder (so not swimming in sideview water), not hovering, and not in an action that
// holds Link still (upstream's nomove_action; a pit's fall is a drowning here).
bool LinkClass::q30_is_standing()
{
    if(q30_hz() != 0)
        return false;

    if(isSideview() && !q30_sideview_solid(0, false, 0) && !ladderx && !laddery && !q30_on_svladder && !q30_on_platform())
        return false;

    if(hoverclk)
        return false;

    return !q30_nomove_action();
}

// upstream's nomove_action: an action that holds Link still
bool LinkClass::q30_nomove_action()
{
    switch(action)
    {
    case gothit: case drowning: case freeze: case scrolling: case casting: case landhold1: case landhold2:
    case waterhold1: case waterhold2: case hopping: case inwind:
        return true;

    default:
        return false;
    }
}

// upstream's set_dive(max(diveclk, 2)) under a "dive under" combo (q30_standing_update): the
// dive goes on while he is under it (here a dive is under water while diveclk is over 30).
void LinkClass::q30_keep_diving()
{
    if(diveclk < 32)
        diveclk = 32;
}

// 2.55/3.0 quests: upstream's set_dive and tick_diving. Upstream counts a dive's frames left
// (diveclk > 0), then its cool-down (diveclk < 0); here diveclk stays 2.53's: diving while it is
// over 30 (30 + the frames left), and 1..30 through the cool-down, whose frames left are in
// q30_dive_cool (it can be longer than 30).
static int q30_dive_cool = 0;

void LinkClass::q30_set_dive(int d)
{
    q30_dive_cool = d < 0 ? -d : 0;
    diveclk = d > 0 ? 30 + d : d < 0 ? zc_min(-d, 30) : 0;
}

// The flippers' attribute 3 holds the buttons that dive (button bits, A 1, B 2, L 4, R 8, Ex1-4
// 16-128), attribute 1 the dive's length and 2 the cool-down; flag 2 lets the button end a dive
// early. With no flippers a dive is 50 frames and the cool-down 30 (no button starts one then).
void LinkClass::q30_tick_diving()
{
    if(diveclk && q30_can_side_swim())
        diveclk = q30_dive_cool = 0;

    int d = diveclk > 30 ? diveclk - 30 : diveclk > 0 ? -(q30_dive_cool > 0 ? q30_dive_cool : diveclk) : 0;
    const int fid = current_item_id(itype_flippers);
    const byte btn = fid >= 0 ? byte(itemsbuf[fid].misc3 & 0xFF) : 0;
    const bool pressed = btn && q30_btn_pressed(btn);
    bool eat = false;

    if(d > 0)
    {
        --d;
        bool cool = d == 0;

        if(!cool && fid >= 0 && q30_item_flag(fid, ITEM_FLAG2) && pressed)    // ended by the button
            cool = eat = true;

        if(cool)
            d = fid >= 0 ? -itemsbuf[fid].misc2 : -30;
    }
    else if(d < 0)
        ++d;
    else if((action == swimming || action == hopping) && !q30_can_side_swim() && pressed
            && q30_no_diving() == ((tmpscr->flags5 & fTOGGLEDIVING) != 0))
    {
        d = fid < 0 ? 50 : itemsbuf[fid].misc1;
        eat = true;
    }

    if(eat)
        q30_btn_take(btn);

    q30_set_dive(d);
}

// ---- 2.55/3.0: sideview ladders (the "Sideview Ladder" flag, 161) ------------------------------
// Up or down where one is puts Link on it (upstream's movehero): no gravity there, and he walks
// up and down it as he walks along. He lets go once he can no longer hold it (off its side, or
// its top reached: the top is a platform), when he jumps, or a fall starts.

bool LinkClass::q30_sv_ladder() { return q30_on_svladder; }

// upstream's setOnSideviewLadder
void LinkClass::q30_set_sv_ladder(bool on)
{
    if(on)
        fall = hoverclk = jumping = 0;

    q30_on_svladder = on;
}

// upstream's canSideviewLadderRemote: x + 4 and + 12 are where sideview platforms are looked
// for under him, y + 0 / + 8 his top half (big / small hit box), y + 15 whether he is on one at
// all, y + 16 (going down) one he stands on
bool LinkClass::q30_can_sv_ladder_at(int wx, int wy, bool down)
{
    if(!isSideview() || jumping < 0 || !q30_active())
        return false;

    if(down && q30_quest_rule(182))     // qr_DOWN_DOESNT_GRAB_LADDERS
    {
        const bool solid = q30_sideview_solid(0, true, 0);
        return (q30_sideview_ladder_at(wx + 4, wy + 16) && (!q30_sideview_ladder_at(wx + 4, wy) || solid))
            || (q30_sideview_ladder_at(wx + 12, wy + 16) && (!q30_sideview_ladder_at(wx + 12, wy) || solid));
    }

    const int top = bigHitbox ? 0 : 8;
    return q30_sideview_ladder_at(wx + 4, wy + top) || q30_sideview_ladder_at(wx + 12, wy + top)
        || q30_sideview_ladder_at(wx + 4, wy + 15) || q30_sideview_ladder_at(wx + 12, wy + 15)
        || (down && (q30_sideview_ladder_at(wx + 4, wy + 16) || q30_sideview_ladder_at(wx + 12, wy + 16)));
}

// upstream's canSideviewLadder: the same where Link is, and not down onto a slope
bool LinkClass::q30_can_sv_ladder(bool down)
{
    if(!isSideview() || jumping < 0 || !q30_active())
        return false;

    if(down && q30_slopes_here()
       && q30_check_new_slope(q30_raw(x), q30_raw(y) + 1, 160000, 160000, q30_slope_ox, q30_slope_oy, true, false, 0) != 0)
        return false;

    return q30_can_sv_ladder_at(int(x), int(y), down);
}

// upstream's trySideviewLadder: after a warp, a scroll or a respawn, onto a ladder he is at
void LinkClass::q30_try_sv_ladder()
{
    if(q30_can_sv_ladder() && !q30_sideview_solid(0, false, 0))
        q30_set_sv_ladder(true);
}

// animate, before gravity and at the end: off it when he can't hold it or is falling or jumping;
// on it (with qr_SIDEVIEWLADDER_FACEUP) he faces up while he stands or walks
void LinkClass::q30_check_sv_ladder()
{
    if(!q30_on_svladder)
        return;

    if(!q30_can_sv_ladder() || jumping < 0 || fall != 0)
        q30_set_sv_ladder(false);
    else if(q30_quest_rule(Q30_QR_SIDEVIEWLADDER_FACEUP) && dir != up && (action == walking || action == none))
        dir = up;
}

// upstream's sprite::handle_termv, before and after the gravity step: a 2.55/3.0 quest without
// qr_OLD_TERMINAL_VELOCITY (463; compat rules before 87 turn it on) never falls faster than the
// terminal velocity, where the old way let one more step of gravity past it.
void LinkClass::q30_handle_termv()
{
    extern dword q255_compat_rule_version;

    if(!q30_active() || q30_quest_rule(463) || q255_compat_rule_version < 87)
        return;

    const int termv = q30_hero_terminalv();

    if(fall > termv)
        fall = termv;

    if(fakefall > long(termv) * 10000)
        fakefall = long(termv) * 10000;
}

// upstream's push_move: a pixel at a time, stopping at solid combos. Bit 1: x was blocked, 2: y.
int LinkClass::q30_push_move(int dx, int dy)
{
    int ret = 0;

    for(int guard = 0; (dx || dy) && guard < 4096; ++guard)
    {
        if(!q30_version_rule(586) && q30_pit_fully_over())      // (qr_BROKEN_PLAYER_SOLIDPUSH off)
            break;

        if(dy)
        {
            int cy = abs(dy) >= 10000 ? q30_sign(dy) * 10000 : dy;
            dy -= cy;

            if(q30_can_move(0, cy / 10000.0))
                y = fix(double(y) + cy / 10000.0);
            else
            {
                dy = 0;
                ret |= 2;
            }
        }

        if(dx)
        {
            int cx = abs(dx) >= 10000 ? q30_sign(dx) * 10000 : dx;
            dx -= cx;

            if(q30_can_move(cx / 10000.0, 0))
                x = fix(double(x) + cx / 10000.0);
            else
            {
                dx = 0;
                ret |= 1;
            }
        }
    }

    return ret;
}

// Sideview: a slope marked to fall through lets go when Down is held.
void LinkClass::q30_slope_fall_through()
{
    if(!q30_slopes_here() || toogam)
        return;

    if(q30_sideview_solid(0, true, 3) && !q30_sideview_solid(0, false, 3))
    {
        y += 1;

        if(fall < 0)
            fall = 0;

        if(jumping < 0)
            jumping = 0;

        q30_platformfell = true;
    }
}

// Sideview, after walking: follow a slope down rather than step off it into the air.
void LinkClass::q30_slopes_snap_down()
{
    if(!q30_slopes_here() || !isSideview() || !q30_slopeid || toogam || q30_aw_on)
        return;

    if(hoverclk >= 1 || fall != 0 || q30_sideview_solid(0, false, 0))
        return;

    int dy = 0;

    for(int q = 0; q <= 4; ++q)
        if(q30_sideview_solid(q * 10000, false, 0))
        {
            dy = q * 10000;
            break;
        }

    // upstream's binary_search_zfix for the nearest offset that stands
    int b1 = 0, b2 = dy, ret = 0, len = dy;

    for(bool running = true; running;)
    {
        int val = b1 + len / 2;

        if(len <= 0)
        {
            running = false;
            val = b1;
        }

        if(q30_sideview_solid(val, false, 0))
        {
            ret = val;

            if(b2 == val)
                break;

            b2 = val;
        }
        else
        {
            if(b1 == val)
                break;

            b1 = val;
        }

        len = b2 - b1;
    }

    if(ret)
        q30_push_move(0, ret);
}

// After moving: ride a moving or slippery slope, then get out of any slope Link walked into.
void LinkClass::q30_slopes_push()
{
    if(!q30_slopes_here() || q30_aw_on)
        return;

    bool sv = isSideview();
    int bx, by, bw, bh, dx = 0, dy = 0;

    if(sv && !toogam && !q30_sideview_solid(0, false, 1) && q30_sideview_solid(0, false, 2))
    {
        q30_slope_box(0, bx, by, bw, bh);

        if(q30_slide_slope(bx, by, bw, bh, dx, dy, q30_slopeid))
        {
            q30_onplatid = 1;

            if(dx || dy)
                q30_push_move(dx, dy);
        }
    }

    if(q30_onplatid <= 0)
        q30_slopeid = 0;
    else
        --q30_onplatid;

    if(toogam)
        return;

    bool onplatform = q30_sideview_solid(0, false, 1) && !Up();

    for(int q = 0; q < 2; ++q)
    {
        q30_slope_box(0, bx, by, bw, bh);

        if(!q30_check_new_slope(bx, by, bw, bh, q30_slope_ox, q30_slope_oy, false, false, 0))
            break;

        int slot = q30_get_new_slope(bx, by, bw, bh, q30_slope_ox, q30_slope_oy);
        int sl = q30_slope_value(slot);
        bool staircheck = (sl != q30_slopeid && q30_slopeid) || onplatform;
        dx = dy = 0;
        q30_slope_push(slot, bx, by, bw, bh, sv, dx, dy, staircheck, q30_platformfell);

        if(!dx && !dy)
            continue;

        if(q30_slope_trace)
            fprintf(q30_slope_trace, "  push slot %d dx %d dy %d\n", slot, dx, dy);

        // upstream's reset_hookshot leaves a walking Link walking; 2.53's doesn't
        actiontype was = action;
        reset_hookshot();

        if(was == walking)
            action = walking;

        int pushret = q30_push_move(dx, dy);
        onplatform = q30_sideview_solid(0, false, 1) && !Up();

        if(onplatform)
            staircheck = true;

        if(sv && q30_slopeid)
            q30_onplatid = 0;

        if(pushret == 1)
        {
            q30_slope_box(0, bx, by, bw, bh);
            dx = -10000;
            dy = 0;
            q30_slope_push(slot, bx, by, bw, bh, sv, dx, dy, staircheck, false);
            q30_push_move(0, dy);
        }

        if(pushret == 2)
        {
            q30_slope_box(0, bx, by, bw, bh);
            dx = 0;
            dy = -10000;
            q30_slope_push(slot, bx, by, bw, bh, sv, dx, dy, staircheck, false);
            q30_push_move(dx, 0);
        }
    }
}

// The sound of setting off on the raft: the screen's secret sound, or the raft's own (qr_RAFT_SOUND)
static void q30_raft_sfx(int x)
{
    const int raft = q30_quest_rule(332) ? current_item_id(itype_raft) : -1;

    if(raft >= 0)
        sfx(itemsbuf[raft].usesound, pan(x));
    else
        sfx(tmpscr->secretsfx);
}

static bool q30_just_landed(int x, int y)
{
    const bool low = q30_quest_rule(331);
    return g_raft_x != -1 && g_raft_y != -1 && x >= g_raft_x-8 && x <= g_raft_x+7
           && y >= g_raft_y-(low ? 12 : 8) && y <= g_raft_y+(low ? 3 : 7);
}

// qr_BETTER_RAFT_2: a dock counts by two points in the lower part of Link's box
void LinkClass::q30_dock(int tx, int ty)
{
    if(!current_item(itype_raft) || action==rafting || action==swimhit || action==gothit || q30_hz()!=0
            || (!combo_class_buf[COMBOTYPE(tx+8,ty+11)].dock && !combo_class_buf[combobuf[MAPFFCOMBO(tx+8,ty+11)].type].dock))
        return;

    const int f1[3] = { MAPFLAG(tx+6,ty+11), MAPCOMBOFLAG(tx+6,ty+11), MAPFFCOMBOFLAG(tx+6,ty+11) };
    const int f2[3] = { MAPFLAG(tx+9,ty+11), MAPCOMBOFLAG(tx+9,ty+11), MAPFFCOMBOFLAG(tx+9,ty+11) };

    for(int i=0; i<3 && action!=rafting; i++)
    {
        if(f1[i]!=f2[i] || (f1[i]!=mfRAFT && f1[i]!=mfRAFT_BRANCH))
            continue;

        if(isRaftFlag(nextflag(tx,ty+11,dir,false))||isRaftFlag(nextflag(tx,ty+11,dir,true)))
        {
            reset_swordcharge();
            action=rafting;
            q30_raft_clk=0;
            q30_raft_sfx(int(x));
        }
        else if(q30_quest_rule(Q30_QR_BETTER_RAFT))
            q30_board_raft(tx,ty+3);
    }
}

void LinkClass::q30_board_raft(int tx, int ty)
{
    if(q30_just_landed(int(x), int(y)))
        return;

    int cx = (tx+8)&0xF0, cy = (ty+8)&0xF0;

    for(int i=0; i<4; i++)
    {
        if(isRaftFlag(nextflag(cx,cy,i,false))||isRaftFlag(nextflag(cx,cy,i,true)))
        {
            reset_swordcharge();
            action=rafting;
            q30_raft_clk=0;
            q30_raft_sfx(int(x));
            dir=i;
            break;
        }
    }
}

// qr_BUSHESONLAYERS1AND2: the sword cuts bushes, flowers and grass on layers 1 and 2.
void LinkClass::q30_slash_layer(int bx, int by, int layer)
{
    if(!q30_quest_rule(Q30_QR_BUSHESONLAYERS1AND2) || attack != wSword)
        return;

    if(q30_hz() > 8 || attackclk == SWORDCHARGEFRAME || (attackclk > SWORDTAPFRAME && tapping))
        return;

    bx = vbound(bx, 0, 255);
    by = vbound(by, 0, 175);
    int fx = bx, fy = by;
    bx &= 0xF0;
    by &= 0xF0;

    mapscr *s = &tmpscr2[layer - 1];
    int i = (bx >> 4) + by;

    if(!s->valid || s->data.empty() || i > 175)
        return;

    int cid = s->data[i];
    int type = q30_cut_only_gentrig(cid) ? (int)cNONE : combobuf[cid].type;

    if(get_bit(q30_layer_grid[layer - 1], i) || !isCuttableType(type))
        return;

    if(!q30_cut_old_bridges() && q30_has_bridge_above(fx, fy, layer))
        return;

    int flag = s->sflag[i], flag2 = combobuf[cid].flag;

    if(!isTouchyType(type) && !q30_quest_rule(275))     // qr_CONT_SWORD_TRIGGERS
        set_bit(q30_layer_grid[layer - 1], i, 1);

    if(isCuttableNextType(type))
        s->data[i]++;
    else
    {
        s->data[i] = s->undercombo;
        s->cset[i] = s->undercset;
        s->sflag[i] = 0;
    }

    if((flag == mfARMOS_ITEM || flag2 == mfARMOS_ITEM) && (!getmapflag() || q30_below_returns()))
    {
        items.add(new item((fix)bx, (fix)by, (fix)0, tmpscr->catchall, (ipONETIME2 + ipBIGRANGE + ipHOLDUP) | q30_item_secret_flag(), 0));
        sfx(tmpscr->secretsfx);
    }
    else if(isCuttableItemType(type))
        q30_hero_cut_drop(cid, bx, by, false);      // the combo's own drop, sound and decoration

    q30_hero_cut_fx(cid, type, fx, fy, bx, bx, by);
}

// qr_POUNDLAYERS1AND2: the hammer pounds stakes on layers 1 and 2.
void LinkClass::q30_pound_layer(int bx, int by, int layer)
{
    if(!q30_quest_rule(Q30_QR_POUNDLAYERS1AND2) || q30_hz() > 8)
        return;

    bx = vbound(bx, 0, 255) & 0xF0;
    by = vbound(by, 0, 175) & 0xF0;

    mapscr *s = &tmpscr2[layer - 1];
    int i = (bx >> 4) + by;

    if(!s->valid || s->data.empty() || i > 175)
        return;

    if(combobuf[s->data[i]].type != cPOUND || get_bit(q30_layer_grid[layer - 1], i))
        return;

    set_bit(q30_layer_grid[layer - 1], i, 1);
    s->data[i]++;

    if(get_bit(quest_rules, qr_MORESOUNDS))
        sfx(WAV_ZN1HAMMERPOST, int(bx));
}

void LinkClass::move(int d2)
{
//al_trace("%s\n",d2==up?"up":d2==down?"down":d2==left?"left":d2==right?"right":"?");
    static bool totalskip = false;
    
    if(inlikelike)
        return;
        
    int dx=0,dy=0;
    int xstep=lsteps[int(x)&7];
    int ystep=lsteps[int(y)&7];
    int z3skip=0;
    int z3diagskip=0;
    bool slowcombo = (combo_class_buf[combobuf[MAPCOMBO(x+7,y+8)].type].slow_movement && (q30_hz()==0 || tmpscr->flags2&fAIRCOMBOS)) ||
                     (isSideview() && (ON_SIDEPLATFORM || q30_on_svladder) && combo_class_buf[combobuf[MAPCOMBO(x+7,y+8)].type].slow_movement);
    bool slowcharging = charging>0 &&       // (2.55/3.0: the sword's flag 10)
        q30_slow_charging((directWpn>-1 && itemsbuf[directWpn].family==itype_sword) ? directWpn : current_item_id(itype_sword));
    bool is_swimming = (action == swimming);
    
    //slow walk combo, or charging, moves at 2/3 speed
    if(
        (!is_swimming && (slowcharging ^ slowcombo))||
        (is_swimming && (zinit.link_swim_speed>60))
    )
    {
        totalskip = false;
        
        if(diagonalMovement)
        {
            skipstep=(skipstep+1)%6;
            
            if(skipstep%2==0) z3skip=1;
            else z3skip=0;
            
            if(skipstep%3==0) z3diagskip=1;
            else z3diagskip=0;
        }
        else
        {
            if(d2<left)
            {
                if(ystep>1)
                {
                    skipstep^=1;
                    ystep=skipstep;
                }
            }
            else
            {
                if(xstep>1)
                {
                    skipstep^=1;
                    xstep=skipstep;
                }
            }
        }
    }
//  else if(is_swimming || (slowcharging && slowcombo))
    else if(
        (is_swimming && (zinit.link_swim_speed<60))||
        (slowcharging && slowcombo)
    )
    {
        //swimming, or charging on a slow combo, moves at 1/2 speed
        totalskip = !totalskip;
        
        if(diagonalMovement)
        {
            skipstep=0;
        }
    }
    else
    {
        totalskip = false;
        
        if(diagonalMovement)
        {
            skipstep=0;
        }
    }
    
    if(!totalskip)
    {
        if(diagonalMovement)
        {
            switch(d2)
            {
            case up:
                if(shiftdir==left)
                {
                    if(walkable)
                    {
                        dy-=1-z3diagskip;
                        dx-=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dx-=1-z3diagskip;
                        z3step=2;
                    }
                }
                else if(shiftdir==right)
                {
                    if(walkable)
                    {
                        dy-=1-z3diagskip;
                        dx+=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dx+=1-z3diagskip;
                        z3step=2;
                    }
                }
                else
                {
                    if(walkable)
                    {
                        dy-=z3step-z3skip;
                        z3step=(z3step%2)+1;
                    }
                }
                
                break;
                
            case down:
                if(shiftdir==left)
                {
                    if(walkable)
                    {
                        dy+=1-z3diagskip;
                        dx-=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dx-=1-z3diagskip;
                        z3step=2;
                    }
                }
                else if(shiftdir==right)
                {
                    if(walkable)
                    {
                        dy+=1-z3diagskip;
                        dx+=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dx+=1-z3diagskip;
                        z3step=2;
                    }
                }
                else
                {
                    if(walkable)
                    {
                        dy+=z3step-z3skip;
                        z3step=(z3step%2)+1;
                    }
                }
                
                break;
                
            case right:
                if(shiftdir==up)
                {
                    if(walkable)
                    {
                        dy-=1-z3diagskip;
                        dx+=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dy-=1-z3diagskip;
                        z3step=2;
                    }
                }
                else if(shiftdir==down)
                {
                    if(walkable)
                    {
                        dy+=1-z3diagskip;
                        dx+=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dy+=1-z3diagskip;
                        z3step=2;
                    }
                }
                else
                {
                    if(walkable)
                    {
                        dx+=z3step-z3skip;
                        z3step=(z3step%2)+1;
                    }
                }
                
                break;
                
            case left:
                if(shiftdir==up)
                {
                    if(walkable)
                    {
                        dy-=1-z3diagskip;
                        dx-=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dy-=1-z3diagskip;
                        z3step=2;
                    }
                }
                else if(shiftdir==down)
                {
                    if(walkable)
                    {
                        dy+=1-z3diagskip;
                        dx-=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dy+=1-z3diagskip;
                        z3step=2;
                    }
                }
                else
                {
                    if(walkable)
                    {
                        dx-=z3step-z3skip;
                        z3step=(z3step%2)+1;
                    }
                }
                
                break;
            }
        }
        else
        {
            switch(d2)
            {
            case up:
                if(!isSideview() || (ladderx && laddery && ladderdir==up) || q30_on_svladder) dy-=ystep;
                
                break;
                
            case down:
                if(!isSideview() || (ladderx && laddery && ladderdir==up) || q30_on_svladder) dy+=ystep;
                
                break;
                
            case left:
                dx-=xstep;
                break;
                
            case right:
                dx+=xstep;
                break;
            }
        }
    }
    
    if((charging==0 || attack==wHammer) && spins==0 && attackclk!=HAMMERCHARGEFRAME)
    {
        dir=d2;
    }
    
    if(action != swimming)
    {
        linkstep();
        
        //ack... don't walk if in midair! -DD
        if(charging==0 && spins==0 && q30_hz()==0 && !(isSideview() && !ON_SIDEPLATFORM && !q30_on_svladder))
            action = walking;
            
        if(++link_count > (16*link_animation_speed))
            link_count=0;
    }
    else if(!(frame & 1))
    {
        linkstep();
    }
    
    // (2.55/3.0: upstream's moveOld doesn't read the combos' speed modifiers either; only
    // qr_NEW_HERO_MOVEMENT2's walk does, in q30_free_walk)
    if(charging==0 || attack!=wHammer)
    {
        sprite::move((fix)dx,(fix)dy);
    }
}

// 2.55/3.0: an FFC with the "solid" flag (upstream's ffc_solid; scripts set it with
// Flags[FFCF_SOLID]) stops Link like a wall, over its hit box, with or without a combo of its
// own (a script may draw it). Changers never are (upstream's ffcdata::setSolid). The points are
// walkflag's: cnt of them, 8 apart. Older quests never get here.
static bool q30_ffc_solid_at(int wx, int wy, int cnt)
{
    return quest_header_zelda_version >= 0x255 && q30_solid_ffc_box(wx, wy, (cnt - 1) * 8 + 1, 1);
}

LinkClass::WalkflagInfo LinkClass::walkflag(int wx,int wy,int cnt,byte d2)
{
    WalkflagInfo ret;

    if(toogam)
    {
        ret.setUnwalkable(false);
        return ret;
    }

    if(blockpath && wy + q30_region_offset_y() < (bigHitbox?80:88))   // (region y in a 3.0 scrolling region, as upstream)
    {
        ret.setUnwalkable(true);
        return ret;
    }

    if(blockmoving && mblock2.hit(wx,wy,0,1,1,1))
    {
        ret.setUnwalkable(true);
        return ret;
    }

    if(q30_ffc_solid_at(wx, wy, cnt))
    {
        ret.setUnwalkable(true);
        return ret;
    }

    if(isdungeon() && currscr<128 && wy<(bigHitbox?32:40) && (((diagonalMovement||q30_no_gridlock())?(x<=112||x>=128):x!=120) || _walkflag(120,24,2))
            && !get_bit(quest_rules,qr_FREEFORM))
    {
        ret.setUnwalkable(true);
        return ret;
    }
    
    bool wf = _walkflag(wx,wy,cnt);
    
    if(isdungeon() && currscr<128 && !get_bit(quest_rules,qr_FREEFORM))
    {
        if(diagonalMovement)
        {
            if(wx>=112&&wx<120&&wy<40&&wy>=32) wf=true;
            
            if(wx>=136&&wx<144&&wy<40&&wy>=32) wf=true;
        }
    }
    //All problems related to exiting water are probably here. -Z
    if(action==swimming || q30_is_side_swim())
    {
        // 2.55/3.0 sideview swimming, or qr_NO_HOPPING: Link never hops out, unless the water he
        // is in is solid
        const bool q30_no_hopping = q30_quest_rule(Q30_QR_NO_HOPPING);
        const bool q30_nohop = (q30_can_side_swim() || q30_no_hopping) &&
            !(_walkflag(x+7,y+(bigHitbox?6:11),1) || _walkflag(x+7,y+(bigHitbox?9:12),1) ||
              _walkflag(x+8,y+(bigHitbox?6:11),1) || _walkflag(x+8,y+(bigHitbox?9:12),1));

        if(!wf)
        {
            if(landswim>= (get_bit(quest_rules,qr_DROWN) && isSwimming() ? 1
                           : (!diagonalMovement) ? 1 : q30_no_hopping ? 1 : 22))
            {
                //Check for out of bounds for swimming
                bool changehop = true;
                
                if(diagonalMovement)
                {
                    if(wx<0||wy<0)
                        changehop = false;
                    else if(wx>248)
                        changehop = false;
                    else if(wx>240&&cnt==2)
                        changehop = false;
                    else if(wy>zc_field_h())
                        changehop = false;
                }
                //This may be where the hang-up for exiting water exists. -Z
                // hop out of the water
                if(changehop && !q30_nohop)
                    ret.setHopClk(1);
            }
            else
            {
                if(!q30_nohop && (dir==d2 || shiftdir==d2))
                {
                    //int vx=((int)x+4)&0xFFF8;
                    //int vy=((int)y+4)&0xFFF8;
                    if(d2==left)
                    {
                        if(!iswater(MAPCOMBO(x-1,y+(bigHitbox?6:11))) &&
                           !iswater(MAPCOMBO(x-1,y+(bigHitbox?9:12))) &&
                           !_walkflag(x-1,y+(bigHitbox?6:11),1) &&
                           !_walkflag(x-1,y+(bigHitbox?9:12),1))
                        {
                            ret.setHopDir(d2);
                            ret.setIlswim(true);
                        }
                        else ret.setIlswim(false);
                    }
                    else if(d2==right)
                    {
                        if(!iswater(MAPCOMBO(x+16,y+(bigHitbox?6:11))) &&
                           !iswater(MAPCOMBO(x+16,y+(bigHitbox?9:12))) &&
                           !_walkflag(x+16,y+(bigHitbox?6:11),1) &&
                           !_walkflag(x+16,y+(bigHitbox?9:12),1))
                        {
                            ret.setHopDir(d2);
                            ret.setIlswim(true);
                        }
                        else ret.setIlswim(false);
                    }
                    else if(d2==up)
                    {
                        if(!iswater(MAPCOMBO(x+7,y+(bigHitbox?0:8)-1)) &&
                           !iswater(MAPCOMBO(x+8,y+(bigHitbox?0:8)-1)) &&
                           !_walkflag(x+7,y+(bigHitbox?0:8)-1,1) &&
                           !_walkflag(x+8,y+(bigHitbox?0:8)-1,1))
                        {
                            ret.setHopDir(d2);
                            ret.setIlswim(true);
                        }
                        else ret.setIlswim(false);
                    }
                    else if(d2==down)
                    {
                        if(!iswater(MAPCOMBO(x+7,y+16)) &&
                           !iswater(MAPCOMBO(x+8,y+16)) &&
                           !_walkflag(x+7,y+16,1) &&
                           !_walkflag(x+8,y+16,1))
                        {
                            ret.setHopDir(d2);
                            ret.setIlswim(true);
                        }
                        else ret.setIlswim(false);
                    }
                }
                
                if(wx<0||wy<0);
                else if(wx>248);
                else if(wx>240&&cnt==2);
                else if(wy>zc_field_h());
                else if(get_bit(quest_rules, qr_DROWN) && !ilswim);
                else if(iswater(MAPCOMBO(wx,wy)) && iswater(MAPCOMBO(wx,wy)))
                {
                    ret.setUnwalkable(false);
                    return ret;
                }
                else
                {
                    ret.setUnwalkable(true);
                    return ret;
                }
            }
        }
        else
        {
            bool wtrx  = iswater(MAPCOMBO(wx,wy));
            bool wtrx8 = iswater(MAPCOMBO(x+8,wy));
            
            if(!q30_quest_rule(Q30_QR_NO_SOLID_SWIM) && ((d2>=left && wtrx) || (d2<=down && wtrx && wtrx8)))
            {
                ret.setUnwalkable(false);
                return ret;
            }
        }
    }
    else if(ladderx+laddery)                                  // ladder is being used
    {
        int lx = !(get_bit(quest_rules, qr_DROWN)&&iswater(MAPCOMBO(x+4,y+11))&&!_walkflag(x+4,y+11,1)) ? wx : x;
        int ly = !(get_bit(quest_rules, qr_DROWN)&&iswater(MAPCOMBO(x+4,y+11))&&!_walkflag(x+4,y+11,1)) ? wy : y;
        
        if(diagonalMovement)
        {
            if(ladderdir==up)
            {
                if(abs(ly-(laddery+8))<=8) // ly is between laddery (laddery+8-8) and laddery+16 (laddery+8+8)
                {
                    bool temp = false;
                    
                    if(!(abs(lx-(ladderx+8))<=8))
                        temp = true;
                        
                    if(cnt==2)
                        if(!(abs((lx+8)-(ladderx+8))<=8))
                            temp=true;
                            
                    if(!temp)
                    {
                        ret.setUnwalkable(false);
                        return ret;
                    }
                    
                    if(current_item_power(itype_ladder)<2 && (d2==left || d2==right) && !isSideview())
                    {
                        ret.setUnwalkable(true);
                        return ret;
                    }
                }
            }
            else
            {
                if(abs(lx-(ladderx+8))<=8)
                {
                    if(abs(ly-(laddery+(bigHitbox?8:12)))<=(bigHitbox?8:4))
                    {
                        ret.setUnwalkable(false);
                        return ret;
                    }
                    
                    if(current_item_power(itype_ladder)<2 && (d2==up || d2==down))
                    {
                        ret.setUnwalkable(true);
                        return ret;
                    }
                    
                    if((abs(ly-laddery+8)<=8) && d2<=down)
                    {
                        ret.setUnwalkable(false);
                        return ret;
                    }
                }
            }
        } // diagonalMovement
        else
        {
            if((d2&2)==ladderdir)                                    // same direction
            {
                switch(d2)
                {
                case up:
                    if(int(y)<=laddery)
                    {
                        ret.setUnwalkable(_walkflag(ladderx,laddery-8,1) ||
                                          _walkflag(ladderx+8,laddery-8,1));
                        return ret;
                        
                    }
                    
                    // no break
                case down:
                    if((wy&0xF0)==laddery)
                    {
                        ret.setUnwalkable(false);
                        return ret;
                    }
                    
                    break;
                    
                default:
                    if((wx&0xF0)==ladderx)
                    {
                        ret.setUnwalkable(false);
                        return ret;
                    }
                }
                
                if(d2<=down)
                {
                    ret.setUnwalkable(_walkflag(ladderx,wy,1) || _walkflag(ladderx+8,wy,1));
                    return ret;
                }
                
                ret.setUnwalkable(_walkflag((wx&0xF0),wy,1) || _walkflag((wx&0xF0)+8,wy,1));
                return ret;
            }
            
            // different dir
            if(current_item_power(itype_ladder)<2 && !(isSideview() && (d2==left || d2==right)))
            {
                ret.setUnwalkable(true);
                return ret;
            }
            
            if(wy>=laddery && wy<=laddery+16 && d2<=down)
            {
                ret.setUnwalkable(false);
                return ret;
            }
        }
    }
    else if(wf || isSideview() || get_bit(quest_rules, qr_DROWN))
    {
        // see if it's a good spot for the ladder or for swimming
        bool unwalkablex  = _walkflag(wx,wy,1); //will be used later for the ladder -DD
        bool unwalkablex8 = _walkflag(x+8,wy,1);
        
        if(get_bit(quest_rules, qr_DROWN))
        {
            // Drowning changes the following attributes:
            // * Dangerous water is also walkable, so ignore the previous
            // definitions of unwalkablex and unwalkablex8.
            // * Instead, prevent the ladder from being used in the
            // one frame where Link has landed on water before drowning.
            unwalkablex = unwalkablex8 = !iswater(MAPCOMBO(x+4,y+11));
        }
        
        // check if he can swim
        if(current_item(itype_flippers) && q30_hz()==0)
        {
            bool wtrx  = iswater(MAPCOMBO(wx,wy));
            bool wtrx8 = iswater(MAPCOMBO(x+8,wy));
            //ladder ignores water combos that are now walkable thanks to flippers -DD
            unwalkablex = unwalkablex && !wtrx;
            unwalkablex8 = unwalkablex8 && !wtrx8;
            
            if(landswim >= (wf ? q30_hop_in_delay() : 22))
            {
                ret.setHopClk(2);
                ret.setUnwalkable(false);
                return ret;
            }
            else if((d2>=left && wtrx) || (d2<=down && wtrx && wtrx8))
            {
                if(!diagonalMovement)
                {
                    ret.setHopClk(2);
                    
                    if(charging || spins>5)
                    {
                        //if Link is charging, he might be facing the wrong direction (we want him to
                        //hop into the water, not in the facing direction)
                        ret.setDir(d2);
                        //moreover Link can't charge in the water -DD
                        ret.setChargeAttack();
                    }
                    
                    ret.setUnwalkable(false);
                    return ret;
                }
                else if(dir==d2)
                {
                    ret.setIlswim(true);
                    ladderx = 0;
                    laddery = 0;
                }
            }
        }
        
        // check if he can use the ladder
        // "Allow Ladder Anywhere" is toggled by fLADDER
        if(can_deploy_ladder())
            // laddersetup
        {
            // Check if there's water to use the ladder over
            bool wtrx = iswater(MAPCOMBO(wx,wy));
            bool wtrx8 = iswater(MAPCOMBO(x+8,wy));
            // (2.55/3.0: not under a bridge, and over pits if the ladder's flag 1 says so)
            const bool q30_bridge = q30_active() && q30_has_bridge_above(wx, wy, 0), q30_bridge8 = q30_active() && q30_has_bridge_above(wx+8, wy, 0);
            const bool q30_pits = q30_active() && (q30_item_data(current_item_id(itype_ladder)).flags & ITEM_FLAG1);

            if(q30_bridge)
                wtrx = false;

            if(q30_bridge8)
                wtrx8 = false;
            
            if(wtrx || wtrx8)
            {
                if(isSideview())
                {
                    wtrx  = !_walkflag(wx, wy+8, 1) && !_walkflag(wx, wy, 1) && dir!=down;
                    wtrx8 = !_walkflag(wx+8, wy+8, 1) && !_walkflag(wx+8, wy, 1) && dir!=down;
                }
                // * walk on half-water using the ladder instead of using flippers.
                // * otherwise, walk on ladder(+hookshot) combos.
                else if(wtrx==wtrx8 && (isstepable(MAPCOMBO(wx, wy)) || isstepable(MAPCOMBO(wx+8,wy)) || wtrx==true))
                {
                    if(!q30_quest_rule(276))    // (qr_OLD_210_WATER)
                    {
                    //if Link could swim on a tile instead of using the ladder,
                    //refuse to use the ladder to step over that tile. -DD
                    wtrx  = isstepable(MAPCOMBO(wx, wy)) && unwalkablex;
                    wtrx8 = isstepable(MAPCOMBO(wx+8,wy)) && unwalkablex8;
                    }
                }
            }
            // No water; how about ladder combos?
            else
            {
                if(q30_pits)
                {
                    const Q30Combo *pc = q30_combo(q30_pitfall_at(wx, wy)), *pc8 = q30_combo(q30_pitfall_at(int(x)+8, wy));
                    wtrx = q30_pitfall_at(wx, wy) && pc && (pc->usrflags & 0x8);
                    wtrx8 = q30_pitfall_at(int(x)+8, wy) && pc8 && (pc8->usrflags & 0x8);
                }

                if(!q30_pits || !(wtrx || wtrx8) || isSideview())
                {
                int combo=combobuf[MAPCOMBO(wx, wy)].type;
                wtrx=(combo==cLADDERONLY || combo==cLADDERHOOKSHOT);
                combo=combobuf[MAPCOMBO(wx+8, wy)].type;
                wtrx8=(combo==cLADDERONLY || combo==cLADDERHOOKSHOT);
                }
            }

            if(q30_bridge)
                wtrx = false;

            if(q30_bridge8)
                wtrx8 = false;
            
            bool walkwater = get_bit(quest_rules, qr_DROWN) && !iswater(MAPCOMBO(wx,wy));
            
            if(diagonalMovement)
            {
                if(d2==dir)
                {
                    int c = walkwater ? 0:8;
                    int b = walkwater ? 8:0;
                    
                    if(d2>=left)
                    {
                        // If the difference between wy and y is small enough
                        if(abs((wy)-(int(y+c)))<=(b) && wtrx)
                        {
                            // Don't activate the ladder if it would be entirely
                            // over water and Link has the flippers. This isn't
                            // a good way to do this, but it's too risky
                            // to make big changes to this stuff.
                            bool deployLadder=true;
                            int lx=wx&0xF0;
                            if(current_item(itype_flippers) && q30_hz()==0)
                            {
                                if(iswater(MAPCOMBO(lx, y)) && iswater(MAPCOMBO(lx+15, y)) &&
                                  iswater(MAPCOMBO(lx, y+15)) && iswater(MAPCOMBO(lx+15, y+15)))
                                    deployLadder=false;
                            }
                            if(deployLadder)
                            {
                                ladderx = wx&0xF0;
                                laddery = y;
                                ladderdir = left;
                                ladderstart = d2;
                                ret.setUnwalkable(laddery!=int(y));
                                return ret;
                            }
                        }
                    }
                    else if(d2<=down)
                    {
                        // If the difference between wx and x is small enough
                        if(abs((wx)-(int(x+c)))<=(b) && wtrx)
                        {
                            ladderx = x;
                            laddery = wy&0xF0;
                            ladderdir = up;
                            ladderstart = d2;
                            ret.setUnwalkable(ladderx!=int(x));
                            return ret;
                        }
                        
                        if(cnt==2)
                        {
                            if(abs((wx+8)-(int(x+c)))<=(b) && wtrx8)
                            {
                                ladderx = x;
                                laddery = wy&0xF0;
                                ladderdir = up;
                                ladderstart = d2;
                                ret.setUnwalkable(ladderx!=int(x));
                                return ret;
                            }
                        }
                    }
                }
            }
            else
            {
                bool flgx  = _walkflag(wx,wy,1) && !wtrx; // Solid, and not steppable
                bool flgx8 = _walkflag(x+8,wy,1) && !wtrx8; // Solid, and not steppable
                
                if((d2>=left && wtrx)
                        // Deploy the ladder vertically even if Link is only half on water.
                        || (d2<=down && ((wtrx && !flgx8) || (wtrx8 && !flgx))))
                {
                    if(((int(y)+15) < wy) || ((int(y)+8) > wy))
                        ladderdir = up;
                    else
                        ladderdir = left;
                        
                    if(ladderdir==up)
                    {
                        ladderx = int(x)&0xF8;
                        laddery = wy&0xF0;
                    }
                    else
                    {
                        ladderx = wx&0xF0;
                        laddery = int(y)&0xF8;
                    }
                    
                    ret.setUnwalkable(false);
                    return ret;
                }
            }
        }
    }
    
    ret.setUnwalkable(wf);
    return ret;
}

// Only checks for moving blocks. Apparently this is a thing we need.
LinkClass::WalkflagInfo LinkClass::walkflagMBlock(int wx,int wy)
{
    WalkflagInfo ret;
    ret.setUnwalkable(blockmoving && mblock2.hit(wx,wy,0,1,1,1));
    return ret;
}

void LinkClass::checkpushblock()
{
    if(toogam) return;
    
    if(q30_hz()!=0) return;
    
    // Return early in some cases..
    bool earlyReturn=false;
    
    if(!(diagonalMovement||q30_no_gridlock()) || dir==left)
        if(int(x)&15) earlyReturn=true;
        
    // if(y<16) return;
    if(isSideview() && !ON_SIDEPLATFORM) return;
    
    int bx = int(x)&0xF0;
    int by = (int(y)&0xF0);
    
    switch(dir)
    {
    case up:
        if(y<16)
        {
            earlyReturn=true;
            break;
        }
        
        if(!((int)y&15)&&y!=0) by-=bigHitbox ? 16 : 0;
        
        if((int)x&8) bx+=16;
        
        break;
        
    case down:
        if(y>128)
        {
            earlyReturn=true;
            break;
        }
        else
        {
            by+=16;
            
            if((int)x&8) bx+=16;
        }
        
        break;
        
    case left:
        if(x<32)
        {
            earlyReturn=true;
            break;
        }
        else
        {
            bx-=16;
            
            if(int(y)&8)
            {
                by+=16;
            }
        }
        
        break;
        
    case right:
        if(x>208)
        {
            earlyReturn=true;
            break;
        }
        else
        {
            bx+=16;
            
            if(int(y)&8)
            {
                by+=16;
            }
        }
        
        break;
    }
    
    // In sideview, we still have to check for damage combos.
    if(earlyReturn && !isSideview())
        return;
    
    int f = MAPFLAG(bx,by);
    int f2 = MAPCOMBOFLAG(bx,by);
    int t = combobuf[MAPCOMBO(bx,by)].type;
    
    // Unlike push blocks, damage combos should be tested on layers 2 and under
    for(int i=(get_bit(quest_rules,qr_DMGCOMBOLAYERFIX) ? 2 : 0); i>=0; i--)
    {
        t = combobuf[i==0 ? MAPCOMBO(bx,by) : MAPCOMBO2(i-1,bx,by)].type;
        
        // Solid damage combos use pushing>0, hence the code is here.
        // (2.55+ with qr_LESS_AWFUL_SIDESPIKES: in sideview not down, nor up off a ladder; the spikes below are)
        if(combo_class_buf[t].modify_hp_amount && _walkflag(bx,by,1) && pushing>0 && hclk<1 && action!=casting && !get_bit(quest_rules, qr_NOSOLIDDAMAGECOMBOS)
           && !(q30_active() && q30_quest_rule(Q30_QR_LESS_AWFUL_SIDESPIKES) && isSideview() && (dir == down || (dir == up && !q30_on_svladder))))
        {
            // Bite Link
            checkdamagecombos(bx+8-(tmpscr->csensitive),
                              bx+8+(zc_max(tmpscr->csensitive-1,0)),
                              by+(bigHitbox?8:12)-(bigHitbox?tmpscr->csensitive:(tmpscr->csensitive+1)/2),
                              by+zc_max((bigHitbox?tmpscr->csensitive:(tmpscr->csensitive+1)/2)-1,0), i-1, true);
            return;
        }
        if(isSideview() && !(q30_active() && q30_quest_rule(361)) && // Check for sideview damage combos (2.55+: not with qr_NO_SIDEVIEW_SOLID_DAMAGE)
                hclk<1 && action!=casting) // ... but only if Link could be hurt
        {

		// 2.55/3.0 with qr_LESS_AWFUL_SIDESPIKES (upstream): spikes under Link hurt him only when
		// both his feet are on them (standing, and not on a sideview ladder unless pressing down),
		// and spikes his body overlaps do
		if(q30_active() && q30_quest_rule(Q30_QR_LESS_AWFUL_SIDESPIKES))
		{
			if(q30_sideview_solid(0, false, 0) && (!q30_on_svladder || DrunkDown()))
			{
				if(checkdamagecombos(x+4, x+4, y+16, y+18, i-1, false, false) && checkdamagecombos(x+12, x+12, y+16, y+18, i-1, false, false))
				{
					if(checkdamagecombos(x+4, x+12, y+16, y+18, i-1))
						return;
				}
			}

			if(checkdamagecombos(x+4, x+12, y+8, y+15, i-1))
				return;
		}
		//old 2.50.2-ish code for 2.50.0 sideview quests for er_OLDSIDEVIEWSPIKES
		else if ( get_bit(quest_rules, qr_OLDSIDEVIEWSPIKES ) )
		{
			checkdamagecombos(x+8-(fix)(tmpscr->csensitive),
                                         x+8+(zc_max(tmpscr->csensitive-1,0)),
                                         y+17-(get_bit(quest_rules,qr_LTTPCOLLISION)?tmpscr->csensitive:(tmpscr->csensitive+1)/2),
                                         y+17+zc_max((get_bit(quest_rules,qr_LTTPCOLLISION)?tmpscr->csensitive:(tmpscr->csensitive+1)/2)-1,0), i-1, true);
			return;
		}
		else //2.50.1 and later
		{
			if(checkdamagecombos(x+4, x+12, y+16, y+24))
				return;		
		}
            
        }
    }
    
    if(earlyReturn)
        return;

    // 2.55+: push blocks on layers 2 to 0. A bracelet with flag 1 moves as many blocks on a screen as its
    // attribute 3 says, at least one (upstream's usecounts, cleared where didstuff is)
    if(q30_active())
    {
        static std::map<int, int> uses;

        if(!(didstuff&did_glove))
            uses.clear();

        const int glove = current_item_id(itype_bracelet);
        const bool limited = glove>=0 && (itemsbuf[glove].flags & ITEM_FLAG1);
        const bool spent = limited && uses[glove] >= zc_max(1, (int)itemsbuf[glove].misc3);

        if(q30_push_blocks(bx,by,dir,pushing,glove,spent,int(x)) && limited)
        {
            didstuff|=did_glove;
            ++uses[glove];
        }

        return;
    }

    int itemid=current_item_id(itype_bracelet);
    
    if((t==cPUSH_WAIT || t==cPUSH_HW || t==cPUSH_HW2) && (pushing<16 || hasMainGuy())) return;
    
    if((t==cPUSH_HW || t==cPUSH_HEAVY || t==cPUSH_HEAVY2 || t==cPUSH_HW2)
            && (itemid<0 || itemsbuf[itemid].power<((t==cPUSH_HEAVY2 || t==cPUSH_HW2)?2:1) ||
                ((itemid>=0 && itemsbuf[itemid].flags & ITEM_FLAG1) && (didstuff&did_glove)))) return;
                
    if(get_bit(quest_rules,qr_HESITANTPUSHBLOCKS)&&(pushing<4)) return;
    
    bool doit=false;
    bool changeflag=false;
    bool changecombo=false;
    
    if(((f==mfPUSHUD || f==mfPUSHUDNS|| f==mfPUSHUDINS) && dir<=down) ||
            ((f==mfPUSHLR || f==mfPUSHLRNS|| f==mfPUSHLRINS) && dir>=left) ||
            ((f==mfPUSHU || f==mfPUSHUNS || f==mfPUSHUINS) && dir==up) ||
            ((f==mfPUSHD || f==mfPUSHDNS || f==mfPUSHDINS) && dir==down) ||
            ((f==mfPUSHL || f==mfPUSHLNS || f==mfPUSHLINS) && dir==left) ||
            ((f==mfPUSHR || f==mfPUSHRNS || f==mfPUSHRINS) && dir==right) ||
            f==mfPUSH4 || f==mfPUSH4NS || f==mfPUSH4INS)
    {
        changeflag=true;
        doit=true;
    }
    
    if((((f2==mfPUSHUD || f2==mfPUSHUDNS|| f2==mfPUSHUDINS) && dir<=down) ||
            ((f2==mfPUSHLR || f2==mfPUSHLRNS|| f2==mfPUSHLRINS) && dir>=left) ||
            ((f2==mfPUSHU || f2==mfPUSHUNS || f2==mfPUSHUINS) && dir==up) ||
            ((f2==mfPUSHD || f2==mfPUSHDNS || f2==mfPUSHDINS) && dir==down) ||
            ((f2==mfPUSHL || f2==mfPUSHLNS || f2==mfPUSHLINS) && dir==left) ||
            ((f2==mfPUSHR || f2==mfPUSHRNS || f2==mfPUSHRINS) && dir==right) ||
            f2==mfPUSH4 || f2==mfPUSH4NS || f2==mfPUSH4INS)&&(f!=mfPUSHED))
    {
        changecombo=true;
        doit=true;
    }

    if(get_bit(quest_rules,qr_SOLIDBLK))
    {
        switch(dir)
        {
        case up:
            if(_walkflag(bx,by-8,2)&&!(MAPFLAG(bx,by-8)==mfBLOCKHOLE||MAPCOMBOFLAG(bx,by-8)==mfBLOCKHOLE))    doit=false;
            
            break;
            
        case down:
            if(_walkflag(bx,by+24,2)&&!(MAPFLAG(bx,by+24)==mfBLOCKHOLE||MAPCOMBOFLAG(bx,by+24)==mfBLOCKHOLE))   doit=false;
            
            break;
            
        case left:
            if(_walkflag(bx-16,by+8,2)&&!(MAPFLAG(bx-16,by+8)==mfBLOCKHOLE||MAPCOMBOFLAG(bx-16,by+8)==mfBLOCKHOLE)) doit=false;
            
            break;
            
        case right:
            if(_walkflag(bx+16,by+8,2)&&!(MAPFLAG(bx+16,by+8)==mfBLOCKHOLE||MAPCOMBOFLAG(bx+16,by+8)==mfBLOCKHOLE)) doit=false;
            
            break;
        }
    }
    
    switch(dir)
    {
    case up:
        if((MAPFLAG(bx,by-8)==mfNOBLOCKS||MAPCOMBOFLAG(bx,by-8)==mfNOBLOCKS))       doit=false;
        
        break;
        
    case down:
        if((MAPFLAG(bx,by+24)==mfNOBLOCKS||MAPCOMBOFLAG(bx,by+24)==mfNOBLOCKS))     doit=false;
        
        break;
        
    case left:
        if((MAPFLAG(bx-16,by+8)==mfNOBLOCKS||MAPCOMBOFLAG(bx-16,by+8)==mfNOBLOCKS)) doit=false;
        
        break;
        
    case right:
        if((MAPFLAG(bx+16,by+8)==mfNOBLOCKS||MAPCOMBOFLAG(bx+16,by+8)==mfNOBLOCKS)) doit=false;
        
        break;
    }
    
    if(doit)
    {
        if(itemid>=0 && itemsbuf[itemid].flags & ITEM_FLAG1) didstuff|=did_glove;
        
        //   for(int i=0; i<1; i++)
        if(!blockmoving)
        {
            if(changeflag)
            {
                tmpscr->sflag[(by&0xF0)+(bx>>4)]=0;
            }
            
            //if (changecombo)
            //{
            //++tmpscr->data[(by&0xF0)+(bx>>4)];
            //}
            if(mblock2.clk<=0)
            {
                mblock2.push((fix)bx,(fix)by,dir,f);
                
                if(get_bit(quest_rules,qr_MORESOUNDS))
                    sfx(WAV_ZN1PUSHBLOCK,(int)x);
                    
                //       break;
            }
        }
    }
}

// 2.55/3.0: the lock block combo in front of Link: layer 0's (unless a locked door is over it), then
// layers 1 and 2's, the left or upper one first
bool islockeddoor(int x, int y, int lock);

static int q30_front_lock(int bx, int bx2, int by, int type, int door)
{
    const int c1 = MAPCOMBO(bx,by), c2 = MAPCOMBO(bx2,by);

    if(combobuf[c1].type==type && !(isdungeon() && islockeddoor(bx,by,door))) return c1;
    if(combobuf[c2].type==type && !(isdungeon() && islockeddoor(bx2,by,door))) return c2;

    for(int i=0; i<2; i++)
    {
        const int l1 = MAPCOMBO2(i,bx,by), l2 = MAPCOMBO2(i,bx2,by);

        if(combobuf[l1].type==type) return l1;
        if(combobuf[l2].type==type) return l2;
    }

    return c1;
}

bool usekey()
{
    int itemid = current_item_id(itype_magickey);
    
    if(itemid<0 ||
            (itemsbuf[itemid].flags & ITEM_FLAG1 ? itemsbuf[itemid].power<dlevel
             : itemsbuf[itemid].power!=dlevel))
    {
        if(game->lvlkeys[dlevel]!=0)
        {
            game->lvlkeys[dlevel]--;
            return true;
        }
        
        if(game->get_keys()==0)
            return false;
            
        game->change_keys(-1);
    }
    
    return true;
}

bool islockeddoor(int x, int y, int lock)
{
    int mc = (y&0xF0)+(x>>4);
    bool ret = (((mc==7||mc==8||mc==23||mc==24) && tmpscr->door[up]==lock)
                || ((mc==151||mc==152||mc==167||mc==168) && tmpscr->door[down]==lock)
                || ((mc==64||mc==65||mc==80||mc==81) && tmpscr->door[left]==lock)
                || ((mc==78||mc==79||mc==94||mc==95) && tmpscr->door[right]==lock));
    return ret;
}

bool q30_new_lockblocks();                                      // q30_triggers.cpp
bool q30_open_old_lockblock(int cid, int first, bool boss);

void LinkClass::checklockblock()
{
    if(toogam) return;
    if(q30_new_lockblocks()) return;    // (2.55/3.0: upstream's collision, in q30_trig_buttons)
    
    int bx = int(x)&0xF0;
    int bx2 = int(x+8)&0xF0;
    int by = int(y)&0xF0;
    
    switch(dir)
    {
    case up:
        if(!((int)y&15)&&y!=0) by-=bigHitbox ? 16 : 0;
        
        break;
        
    case down:
        by+=16;
        break;
        
    case left:
        if((((int)x)&0x0F)<8)
            bx-=16;
        
        if(int(y)&8)
        {
            by+=16;
        }
        
        bx2=bx;
        break;
        
    case right:
        bx+=16;
        
        if(int(y)&8)
        {
            by+=16;
        }
        
        bx2=bx;
        break;
    }
    
    bool found=false;
    
    // Layer 0 is overridden by Locked Doors
    if((combobuf[MAPCOMBO(bx,by)].type==cLOCKBLOCK && !islockeddoor(bx,by,dLOCKED))||
            (combobuf[MAPCOMBO(bx2,by)].type==cLOCKBLOCK && !islockeddoor(bx2,by,dLOCKED)))
    {
        found=true;
    }
    
    // Layers
    if(!found)
    {
        for(int i=0; i<2; i++)
        {
            if((combobuf[MAPCOMBO2(i,bx,by)].type==cLOCKBLOCK)||
                    (combobuf[MAPCOMBO2(i,bx2,by)].type==cLOCKBLOCK))
            {
                found=true;
                break;
            }
        }
    }
    
    if(!found || pushing<8)
    {
        return;
    }
    
    if(q30_active())    // 2.55/3.0: the lock is the combo's own
    {
        q30_open_old_lockblock(q30_front_lock(bx, bx2, by, cLOCKBLOCK, dLOCKED), MAPCOMBO(bx,by), false);
        return;
    }

    if(!usekey()) return;
    
    setmapflag(mLOCKBLOCK);
    remove_lockblocks((currscr>=128)?1:0);
    sfx(WAV_DOOR);
}

void LinkClass::checkbosslockblock()
{
    if(toogam) return;
    if(q30_new_lockblocks()) return;
    
    int bx = int(x)&0xF0;
    int bx2 = int(x+8)&0xF0;
    int by = int(y)&0xF0;
    
    switch(dir)
    {
    case up:
        if(!((int)y&15)&&y!=0) by-=bigHitbox ? 16 : 0;
        
        break;
        
    case down:
        by+=16;
        break;
        
    case left:
        if((((int)x)&0x0F)<8)
            bx-=16;
        
        if(int(y)&8)
        {
            by+=16;
        }
        
        bx2=bx;
        break;
        
    case right:
        bx+=16;
        
        if(int(y)&8)
        {
            by+=16;
        }
        
        bx2=bx;
        break;
    }
    
    bool found=false;
    
    if((combobuf[MAPCOMBO(bx,by)].type==cBOSSLOCKBLOCK && !islockeddoor(bx,by,dBOSS))||
            (combobuf[MAPCOMBO(bx2,by)].type==cBOSSLOCKBLOCK && !islockeddoor(bx,by,dBOSS)))
    {
        found=true;
    }
    
    if(!found)
    {
        for(int i=0; i<2; i++)
        {
            if((combobuf[MAPCOMBO2(i,bx,by)].type==cBOSSLOCKBLOCK)||
                    (combobuf[MAPCOMBO2(i,bx2,by)].type==cBOSSLOCKBLOCK))
            {
                found=true;
                break;
            }
        }
    }
    
    if(!found || pushing<8)
    {
        return;
    }
    
    if(q30_active())
    {
        q30_open_old_lockblock(q30_front_lock(bx, bx2, by, cBOSSLOCKBLOCK, dBOSS), MAPCOMBO(bx,by), true);
        return;
    }

    if(!(game->lvlitems[dlevel]&liBOSSKEY)) return;
    
    setmapflag(mBOSSLOCKBLOCK);
    remove_bosslockblocks((currscr>=128)?1:0);
    sfx(WAV_DOOR);
}

void LinkClass::checkchest(int type)
{
    // chests aren't affected by tmpscr->flags2&fAIRCOMBOS
    if(toogam || q30_hz()>0) return;
    if(q30_new_chests()) return;    // (2.55/3.0: upstream's collision, in q30_trig_buttons)
    
    int bx = int(x)&0xF0;
    int bx2 = int(x+8)&0xF0;
    int by = int(y)&0xF0;
    
    switch(dir)
    {
    case up:
        if(isSideview()) return;
        
        if(!((int)y&15)&&y!=0) by-=bigHitbox ? 16 : 0;
        
        break;
        
    case left:
    case right:
        if(isSideview()) break;
        
    case down:
        return;
    }
    
    bool found=false;
    bool itemflag=false;
    
    if((combobuf[MAPCOMBO(bx,by)].type==type)||
            (combobuf[MAPCOMBO(bx2,by)].type==type))
    {
        found=true;
    }
    
    if(!found)
    {
        for(int i=0; i<2; i++)
        {
            if((combobuf[MAPCOMBO2(i,bx,by)].type==type)||
                    (combobuf[MAPCOMBO2(i,bx2,by)].type==type))
            {
                found=true;
                break;
            }
        }
    }
    
    if(!found || pushing<8)
    {
        return;
    }
    
    switch(type)
    {
    case cLOCKEDCHEST:
        if(!usekey()) return;
        
        setmapflag(mLOCKEDCHEST);
        break;
        
    case cCHEST:
        setmapflag(mCHEST);
        break;
        
    case cBOSSCHEST:
        if(!(game->lvlitems[dlevel]&liBOSSKEY)) return;
        
        setmapflag(mBOSSCHEST);
        break;
    }
    
    itemflag |= MAPCOMBOFLAG(bx,by)==mfARMOS_ITEM;
    itemflag |= MAPCOMBOFLAG(bx2,by)==mfARMOS_ITEM;
    itemflag |= MAPFLAG(bx,by)==mfARMOS_ITEM;
    itemflag |= MAPFLAG(bx2,by)==mfARMOS_ITEM;
    itemflag |= MAPCOMBOFLAG(bx,by)==mfARMOS_ITEM;
    itemflag |= MAPCOMBOFLAG(bx2,by)==mfARMOS_ITEM;
    
    if(!itemflag)
    {
        for(int i=0; i<2; i++)
        {
            itemflag |= MAPFLAG2(i,bx,by)==mfARMOS_ITEM;
            itemflag |= MAPFLAG2(i,bx2,by)==mfARMOS_ITEM;
            itemflag |= MAPCOMBOFLAG2(i,bx,by)==mfARMOS_ITEM;
            itemflag |= MAPCOMBOFLAG2(i,bx2,by)==mfARMOS_ITEM;
        }
    }
    
    if(itemflag && (!getmapflag() || q30_below_returns()))
    {
        items.add(new item(x, y,(fix)0, tmpscr->catchall, (ipONETIME2 + ipBIGRANGE + ipHOLDUP) | q30_item_secret_flag(), 0));
    }
}

void LinkClass::checklocked()
{
    if(toogam) return; //Walk through walls. 
    
    if(!isdungeon()) return;
    
    if( !diagonalMovement && !q30_no_gridlock() && pushing!=8) return;
	/*This is required to allow the player to open a door, while sliding along a wall (pressing in the direction of the door, and sliding left or right)
	*/
	if ( (diagonalMovement||q30_no_gridlock()) && pushing < 8 ) return; //Allow wall walking Should I add a quest rule for this? -Z
    
	
	bool found = false;
	for ( int q = 0; q < 4; q++ ) {
		if ( tmpscr->door[q] == dLOCKED || tmpscr->door[q] == dBOSS ) { found = true; }
	}
	
    if ( !found ) return;
    
    int si = (currmap<<7) + currscr;
    int di;
    
    
	
	if ( diagonalMovement || q30_no_gridlock() ) 
	{
		//Up door
		if ( y <= 32 && x >= 112 && x <= 128 )
		{
			if (
				dir == up || dir == l_up || dir == r_up //|| Up() || ( Up()&&Left()) || ( Up()&&Right()) 
				
			)
			{
				di = nextscr(up);
				if(tmpscr->door[0]==dLOCKED)
				{
				    if(usekey())
				    {
					putdoor(scrollbuf,0,up,dUNLOCKED);
					tmpscr->door[0]=dUNLOCKED;
					setmapflag(si, mDOOR_UP);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_DOWN);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;
				}
				else if(tmpscr->door[0]==dBOSS)
				{
				    if(game->lvlitems[dlevel]&liBOSSKEY)
				    {
					putdoor(scrollbuf,0,up,dOPENBOSS);
					tmpscr->door[0]=dOPENBOSS;
					setmapflag(si, mDOOR_UP);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_DOWN);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;

				}
					
			}
		}
		//Down
		if ( y >= 128 && x >= 112 && x <= 128 ) 
		{
			if ( dir == down || dir == l_down || dir == r_down ) //|| Down() || ( Down()&&Left()) || ( Down()&&Right()))
			{
				di = nextscr(down);
				if(tmpscr->door[1]==dLOCKED)
				{
				    if(usekey())
				    {
					putdoor(scrollbuf,0,down,dUNLOCKED);
					tmpscr->door[1]=dUNLOCKED;
					setmapflag(si, mDOOR_DOWN);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_UP);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;
				}
				else if(tmpscr->door[1]==dBOSS)
				{
				    if(game->lvlitems[dlevel]&liBOSSKEY)
				    {
					putdoor(scrollbuf,0,down,dOPENBOSS);
					tmpscr->door[1]=dOPENBOSS;
					setmapflag(si, mDOOR_DOWN);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_UP);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;
				}
			}
		}
		//left
		if ( y > 72 && y < 88 && x <= 32 )
		{
			if ( dir == left || dir == l_up || dir == l_down )//|| Left()  || ( Up()&&Left()) || ( Down()&&Left() ) )
			{
				di = nextscr(left);
				if(tmpscr->door[2]==dLOCKED)
				{
				    if(usekey())
				    {
					putdoor(scrollbuf,0,left,dUNLOCKED);
					tmpscr->door[2]=dUNLOCKED;
					setmapflag(si, mDOOR_LEFT);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_RIGHT);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;
				}
				else if(tmpscr->door[2]==dBOSS)
				{
				    if(game->lvlitems[dlevel]&liBOSSKEY)
				    {
					putdoor(scrollbuf,0,left,dOPENBOSS);
					tmpscr->door[2]=dOPENBOSS;
					setmapflag(si, mDOOR_LEFT);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_RIGHT);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;
				}
			}
		}
		
		
		//right
		if ( ( y > 72 && y < 88 ) && x >= 208 )
			//!( (y<=72||y>=88) && x<206 ) )
			//y<=72||y>=88):y!=80) || x<208)
		{
			if ( dir == right || dir == r_up || dir == r_down ) //|| Right()  || ( Down()&&Right() ) || ( Up()&&Right()))
			{
				di  = nextscr(right);
				if(tmpscr->door[right]==dLOCKED)
				{
				    if(usekey())
				    {
					putdoor(scrollbuf,0,right,dUNLOCKED);
					tmpscr->door[3]=dUNLOCKED;
					setmapflag(si, mDOOR_RIGHT);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_LEFT);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;
				}
				else if(tmpscr->door[right]==dBOSS)
				{
				    if(game->lvlitems[dlevel]&liBOSSKEY)
				    {
					putdoor(scrollbuf,0,right,dOPENBOSS);
					tmpscr->door[3]=dOPENBOSS;
					setmapflag(si, mDOOR_RIGHT);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_LEFT);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;
				}
			
			}
		}
	}
	else
	{
		//orthogonal movement
		//Up door
		if ( y<=32 && x == 120 )
			//!( y>32 && (x!=120) ))
		{
			switch ( dir ) 
			{
				case up:
				case r_up:
				case l_up:
				{
					di  = nextscr(up);
					if(tmpscr->door[0]==dLOCKED)
					{
					    if(usekey())
					    {
						putdoor(scrollbuf,0,up,dUNLOCKED);
						tmpscr->door[0]=dUNLOCKED;
						setmapflag(si, mDOOR_UP);
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_DOWN);
						sfx(WAV_DOOR);
						markBmap(-1);
					    }
					    else return;
					}
					else if(tmpscr->door[0]==dBOSS)
					{
					    if(game->lvlitems[dlevel]&liBOSSKEY)
					    {
						putdoor(scrollbuf,0,up,dOPENBOSS);
						tmpscr->door[0]=dOPENBOSS;
						setmapflag(si, mDOOR_UP);
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_DOWN);
						sfx(WAV_DOOR);
						markBmap(-1);
					    }
					    else return;
					}
					break;
				}
				default: break;
					
			}
		}
		//Down
		if ( y >= 128 && x == 120 )
			//!(y<128 && (x!=120) ) )
		{
			switch(dir)
			{
				case down:
				case l_down:
				case r_down:
				{
					di  = nextscr(down);
					
					if(tmpscr->door[1]==dLOCKED)
					{
					    if(usekey())
					    {
						putdoor(scrollbuf,0,down,dUNLOCKED);
						tmpscr->door[1]=dUNLOCKED;
						setmapflag(si, mDOOR_DOWN);
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_UP);
						sfx(WAV_DOOR);
						markBmap(-1);
					    }
					    else return;
					}
					else if(tmpscr->door[1]==dBOSS)
					{
					    if(game->lvlitems[dlevel]&liBOSSKEY)
					    {
						putdoor(scrollbuf,0,down,dOPENBOSS);
						tmpscr->door[1]=dOPENBOSS;
						setmapflag(si, mDOOR_DOWN);
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_UP);
						sfx(WAV_DOOR);
						markBmap(-1);
					    }
					    else return;
					}
					break;
				}
				default: break;
			}
		}
		//left
		if ( y == 80 && x <= 32 )
			//!( (y!=80) && x>32 ) )
		{
			switch(dir)
			{
				case left:
				case l_up:
				case l_down:
				{
					di  = nextscr(left);
					if(tmpscr->door[2]==dLOCKED)
					{
					    if(usekey())
					    {
						putdoor(scrollbuf,0,left,dUNLOCKED);
						tmpscr->door[2]=dUNLOCKED;
						setmapflag(si, mDOOR_LEFT);
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_RIGHT);
						sfx(WAV_DOOR);
						markBmap(-1);
					    }
					    else return;
					}
					else if(tmpscr->door[2]==dBOSS)
					{
					    if(game->lvlitems[dlevel]&liBOSSKEY)
					    {
						putdoor(scrollbuf,0,left,dOPENBOSS);
						tmpscr->door[2]=dOPENBOSS;
						setmapflag(si, mDOOR_LEFT);
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_RIGHT);
						sfx(WAV_DOOR);
						markBmap(-1);
					    }
					    else return;
					}
					
					break;	
					
				}
				default: break;
			}
		}
		//right
		if ( y == 80 && x >= 208 )
			//!((y!=80) && x<208 ) )
		{
			switch(dir)
			{
				case right:
				case r_down:
				case r_up:
				{
					di  = nextscr(right);
					if(tmpscr->door[3]==dLOCKED)
					{
					    if(usekey())
					    {
						putdoor(scrollbuf,0,right,dUNLOCKED);
						tmpscr->door[3]=dUNLOCKED;
						setmapflag(si, mDOOR_RIGHT);
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_LEFT);
						sfx(WAV_DOOR);
						markBmap(-1);
					    }
					    else return;
					}
					else if(tmpscr->door[3]==dBOSS)
					{
					    if(game->lvlitems[dlevel]&liBOSSKEY)
					    {
						putdoor(scrollbuf,0,right,dOPENBOSS);
						tmpscr->door[3]=dOPENBOSS;
						setmapflag(si, mDOOR_RIGHT);
						
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_LEFT);
						sfx(WAV_DOOR);
						markBmap(-1);

					    }
					    else return;
					}
					
					
					break;
				}
				default: break;
				
			}
		}
	}
	
	
		

    
    
}

void LinkClass::checkswordtap()
{
    if(attack!=wSword || charging<=0 || pushing<8) return;
    
    int bx=x;
    int by=y+8;
    
    switch(dir)
    {
    case up:
        if(!Up()) return;
        
        by-=16;
        break;
        
    case down:
        if(!Down()) return;
        
        by+=16;
        bx+=8;
        break;
        
    case left:
        if(!Left()) return;
        
        bx-=16;
        by+=8;
        break;
        
    case right:
        if(!Right()) return;
        
        bx+=16;
        by+=8;
        break;
    }
    
    if(!_walkflag(bx,by,0)) return;
    
    attackclk=SWORDTAPFRAME;
    pushing=-8; //16 frames between taps
    tapping=true;
    
    int type = COMBOTYPE(bx,by);
    
    if(!isCuttableType(type))
    {
        bool hollow = (MAPFLAG(bx,by) == mfBOMB || MAPCOMBOFLAG(bx,by) == mfBOMB ||
                       MAPFLAG(bx,by) == mfSBOMB || MAPCOMBOFLAG(bx,by) == mfSBOMB);
                       
        // Layers
        for(int i=0; i < 6; i++)
            hollow = (hollow || MAPFLAG2(i,bx,by) == mfBOMB || MAPCOMBOFLAG2(i,bx,by) == mfBOMB ||
                      MAPFLAG2(i,bx,by) == mfSBOMB || MAPCOMBOFLAG2(i,bx,by) == mfSBOMB);
                      
        for(int i=0; i<4; i++)
            if(tmpscr->door[i]==dBOMB && i==dir)
                switch(i)
                {
                case up:
                case down:
                    if(bx>=112 && bx<144 && (by>=144 || by<=32)) hollow=true;
                    
                    break;
                    
                case left:
                case right:
                    if(by>=72 && by<104 && (bx>=224 || bx<=32)) hollow=true;
                    
                    break;
                }
                
        int tap = 0;

        // 2.55/3.0: a combo's own tapping sound, the top layer's first
        for(int i=6; q30_active() && i>=0 && !tap; i--)
        {
            const Q30Combo *c = q30_combo(i ? MAPCOMBO2(i-1,bx,by) : MAPCOMBO(bx,by));
            tap = c ? c->sfx_tap : 0;
        }

        if(tap)
            sfx(tap,pan(int(x)));
        else    // (qr_SEPARATE_BOMBABLE_TAPPING_SFX off: nothing sounds hollow)
            sfx(hollow && q30_version_rule(432) ? WAV_ZN1TAP2 : WAV_ZN1TAP,pan(int(x)));
    }
    
}

void LinkClass::fairycircle(int type)
{
    if(fairyclk==0)
    {
        switch(type)
        {
        case REFILL_LIFE:
            if(didstuff&did_fairy) return;
            
            didstuff|=did_fairy;
            break;
            
        case REFILL_MAGIC:
            if(didstuff&did_magic) return;
            
            didstuff|=did_magic;
            break;
            
        case REFILL_ALL:
            if(didstuff&did_all) return;
            
            didstuff|=did_all;
        }
        
        refill_what=type;
        refill_why=REFILL_FAIRY;
        StartRefill(type);
        action=freeze;
        holdclk=0;
        hopclk=0;
    }
    
    ++fairyclk;
    
    if(refilling!=REFILL_FAIRYDONE)
    {
        if(!refill())
            refilling=REFILL_FAIRYDONE;
    }
    
    else if(++holdclk>80)
    {
        reset_swordcharge();
        attackclk=0;
        action=none;
        fairyclk=0;
        holdclk=0;
        refill_why = 0;
        refilling=REFILL_NONE;
        map_bkgsfx(true);
    }
}

int touchcombo(int x,int y)
{
    // (2.55/3.0: not one that only triggers use, nor one under a bridge)
    if(q30_active() && (q30_only_gentrig(MAPCOMBO(x,y)) || q30_has_bridge_at(x,y,1) || q30_has_bridge_at(x,y,2)))
        return 0;

    switch(combobuf[MAPCOMBO(x,y)].type)
    {
    case cBSGRAVE:
    case cGRAVE:
        if(MAPFLAG(x,y)||MAPCOMBOFLAG(x,y))
        {
            break;
        }
        
        // fall through
    case cARMOS:
    {
        return combobuf[MAPCOMBO(x,y)].type;
    }
    }
    
    return 0;
}

void LinkClass::checktouchblk()
{
    if(toogam) return;
    
    if(!pushing)
        return;
        
    int tdir = dir; //Bad hack #2. _L_, your welcome to fix this properly. ;)
    
    if(charging > 0 || spins > 0) //if not I probably will at some point...
    {
        if(Up()&&Left())tdir = (charging%2)*2;
        else if(Up()&&Right())tdir = (charging%2)*3;
        else if(Down()&&Left())tdir = 1+(charging%2)*1;
        else if(Down()&&Right())tdir = 1+(charging%2)*2;
        else
        {
            if(Up())tdir=0;
            else if(Down())tdir=1;
            else if(Left())tdir=2;
            else if(Right())tdir=3;
        }
    }
    
    int tx=0,ty=-1;
    // 2.55/3.0 without qr_BROKEN_ARMOS_GRAVE_BIGHITBOX_COLLISION: with the large hitbox the combo above
    // his head counts, and both of those beside him
    const bool q30_big = bigHitbox && !q30_version_rule(467);
    const int topofs = q30_big ? -1 : (bigHitbox?0:7);

    if(q30_active())
    {
        if(getAction() == hopping && !isSideview())
            return;

        int xs[2], ys[2], n = 2;

        if(tdir == up || tdir == down)
        {
            xs[0] = x;
            xs[1] = x + 8;
            ys[0] = ys[1] = tdir == up ? int(y) + topofs : int(y) + 16;
        }
        else if(tdir == left || tdir == right)
        {
            xs[0] = xs[1] = tdir == left ? int(x) - 1 : int(x) + 16;
            ys[0] = y + 15;
            ys[1] = y + 7;
            n = q30_big ? 2 : 1;
        }
        else
            return;

        q30_touch_armos(xs, ys, n, tdir);
        return;
    }
    
    switch(tdir)
    {
    case up:
        if(touchcombo(x,y+topofs))
        {
            tx=x;
            ty=y+topofs;
        }
        else if(touchcombo(x+8,y+topofs))
        {
            tx=x+8;
            ty=y+topofs;
        }
        
        break;
        
    case down:
        if(touchcombo(x,y+16))
        {
            tx=x;
            ty=y+16;
        }
        else if(touchcombo(x+8,y+16))
        {
            tx=x+8;
            ty=y+16;
        }
        
        break;
        
    case left:
        if(touchcombo(x-1,y+15))
        {
            tx=x-1;
            ty=y+15;
        }
        else if(q30_big && touchcombo(x-1,y+7))
        {
            tx=x-1;
            ty=y+7;
        }
        
        break;
        
    case right:
        if(touchcombo(x+16,y+15))
        {
            tx=x+16;
            ty=y+15;
        }
        else if(q30_big && touchcombo(x+16,y+7))
        {
            tx=x+16;
            ty=y+7;
        }
        
        break;
    }
    
    if(ty>=0)
    {
        ty&=0xF0;
        tx&=0xF0;
        int di = ty+(tx>>4);
        int gc=0;
        int eclk=-14;
        
        for(int i=0; i<guys.Count(); ++i)
        {
            if(((enemy*)guys.spr(i))->mainguy)
            {
                ++gc;
            }
        }
        
        if(di<176 && !guygrid[di] && gc<11)
        {
            if((getAction() != hopping || isSideview()))
            {
                guygrid[di]=61; //Note: not 60.
                int id2=0;
                const bool q30_armos = combobuf[MAPCOMBO(tx,ty)].type==cARMOS;
                const int q30_own = q30_armos_enemy(MAPCOMBO(tx,ty));   // (2.55/3.0: the combo's own enemy, else -1)
                
                switch(combobuf[MAPCOMBO(tx,ty)].type)
                {
                case cARMOS: //id2=eARMOS; break;
                    for(int i=0; i<eMAXGUYS; i++)
                    {
                        if(guysbuf[i].flags2&cmbflag_armos)
                        {
                            id2=i;
                            
                            // This is mostly for backwards-compatability
                            if(guysbuf[i].family==eeWALK && guysbuf[i].misc9==e9tARMOS)
                            {
                                eclk=0;
                            }
                            
                            break;
                        }
                    }
                    
                    break;
                    
                case cBSGRAVE:
                    tmpscr->data[di]++;
                    
                    //fall through
                case cGRAVE:
                    for(int i=0; i<eMAXGUYS; i++)
                    {
                        if(guysbuf[i].flags2&cmbflag_ghini)
                        {
                            id2=i;
                            eclk=0; // This is mostly for backwards-compatability
                            break;
                        }
                    }
                    
                    //id2=eGHINI2;
                    break;
                }
                
                if(q30_own>=0)
                {
                    id2=q30_own<eMAXGUYS ? q30_own : 0;
                    eclk=-14;
                }

                if(!addenemy(tx,ty+3,id2,eclk) && q30_active())
                    return;

                ((enemy*)guys.spr(guys.Count()-1))->did_armos=false;

                if(q30_active() && q30_armos)   // (it takes the armos away, whatever enemy it is)
                    ((enemy*)guys.spr(guys.Count()-1))->flags2|=cmbflag_armos;
            }
        }
    }
}

extern int q255_header_version[3];      // q255_basic.cpp: a 2.55/3.0 quest's header version
extern int q255_region_mapping;         // q255_init.cpp: the init data's region mapping (0 full, 1 physical)
void q30_mark_visited(int sc);          // zc_subscr.cpp: upstream's mark_visited (2.55/3.0 only)

// A position on the screen next to Link's, toward cdir, whose coordinate along cdir is already
// on that screen: a 3.0 quest keeps the other coordinate on the screen too (upstream ad25219,
// 350e7cdfc and 6fc5c5906's next_screen_xy). Link straddling two screens of a scrolling region
// (or put off the screen by a script) read the wrong side of the next screen, or outside it.
// Link's coordinates here are already those of the screen under his centre (the region
// hand-off goes by it). 2.55 quests only stop at a position before the first combo (2.55.18
// d3d3c07b9); 2.53 quests are as they always were.
static void next_screen_xy(int &cx, int &cy, int cdir)
{
    if(!q30_active() || q255_header_version[0] < 3)
        return;

    if(cdir == up || cdir == down)
        cx = zc_max(0, zc_min(cx, 255));
    else
        cy = zc_max(0, zc_min(cy, 175));
}

int LinkClass::nextcombo(int cx, int cy, int cdir)
{
    switch(cdir)
    {
    case up:
        cy-=16;
        break;
        
    case down:
        cy+=16;
        break;
        
    case left:
        cx-=16;
        break;
        
    case right:
        cx+=16;
        break;
    }
    
    // off the screen
    if(cx<0 || cy<0 || cx>255 || cy>175)
    {
        int ns = nextscr(cdir);
        
        if(ns==0xFFFF) return 0;
        
        // want actual screen index, not game->maps[] index
        ns = (ns&127) + (ns>>7)*MAPSCRS;
        
        switch(cdir)
        {
        case up:
            cy=160;
            break;
            
        case down:
            cy=0;
            break;
            
        case left:
            cx=240;
            break;
            
        case right:
            cx=0;
            break;
        }
        
        next_screen_xy(cx, cy, cdir);

        // from MAPCOMBO()
        int cmb = (cy&0xF0)+(cx>>4);
        
        if(cmb>175 || (cmb<0 && q30_active()))
            return 0;
            
        return TheMaps[ns].data[cmb];                           // entire combo code
    }
    
    return MAPCOMBO(cx,cy);
}

int LinkClass::nextflag(int cx, int cy, int cdir, bool comboflag)
{
    switch(cdir)
    {
    case up:
        cy-=16;
        break;
        
    case down:
        cy+=16;
        break;
        
    case left:
        cx-=16;
        break;
        
    case right:
        cx+=16;
        break;
    }
    
    // off the screen
    if(cx<0 || cy<0 || cx>255 || cy>175)
    {
        int ns = nextscr(cdir);
        
        if(ns==0xFFFF) return 0;
        
        // want actual screen index, not game->maps[] index
        ns = (ns&127) + (ns>>7)*MAPSCRS;
        
        switch(cdir)
        {
        case up:
            cy=160;
            break;
            
        case down:
            cy=0;
            break;
            
        case left:
            cx=240;
            break;
            
        case right:
            cx=0;
            break;
        }
        
        next_screen_xy(cx, cy, cdir);

        // from MAPCOMBO()
        int cmb = (cy&0xF0)+(cx>>4);
        
        if(cmb>175 || (cmb<0 && q30_active()))
            return 0;
            
        if(!comboflag)
        {
            return TheMaps[ns].sflag[cmb];                          // flag
        }
        else
        {
            return combobuf[TheMaps[ns].data[cmb]].flag;                          // flag
        }
    }
    
    if(comboflag)
    {
        return MAPCOMBOFLAG(cx,cy);
    }
    
    return MAPFLAG(cx,cy);
}

bool did_secret;
bool q30_no_enemies_noreset();       // q30_scripts_data.h

void LinkClass::checkspecial(bool q30_other)
{
    if(!q30_other)
        checktouchblk();

    q30_region_tag_sprites();   // a 3.0 scrolling region: new sprites belong to this screen
    
    bool hasmainguy = hasMainGuy();                           // calculate it once

    if(!(loaded_enemies && !hasmainguy))
        did_secret=false;
    else
    {
        // after beating enemies
        q30_trig_enemies_killed();

        // 2.55/3.0's "Chain 'Enemies->' Triggers" (fENEMY_WAVES): what they set off may have brought new enemies
        if(q30_active() && (tmpscr->flags9 & 0x40))
            hasmainguy = hasMainGuy();
    }

    if(loaded_enemies && !hasmainguy)
    {
        // if room has traps, guys don't come back
        for(int i=0; i<eMAXGUYS; i++)
        {
            if(guysbuf[i].family==eeTRAP&&guysbuf[i].misc2)
                if(guys.idCount(i))
                    setmapflag(mTMPNORET);
        }
        
        // item (not one that waits for the secrets: 2.55/3.0's hasitem 8)
        if(hasitem&(4|2|1))
        {
            int Item=mapscr_item(tmpscr);   // (256 and up in a 2.55/3.0 quest)

            //if(getmapflag())
            //  Item=0;
            if((!getmapflag(mITEM) || q30_item_returns()) && (tmpscr->hasitem != 0))
            {
                if(hasitem==1)
                    sfx(WAV_CLEARED);
                    
                items.add(new item((fix)tmpscr->itemx,
                                   (tmpscr->flags7&fITEMFALLS && isSideview()) ? (fix)-170 : (fix)tmpscr->itemy+1,
                                   (tmpscr->flags7&fITEMFALLS && !isSideview()) ? (fix)170 : (fix)0,
                                   Item,ipONETIME+ipBIGRANGE+((itemsbuf[Item].family==itype_triforcepiece ||
                                           (tmpscr->flags3&fHOLDITEM)) ? ipHOLDUP : 0) | q30_item_secret_flag(),0));
            }

            hasitem &= ~(4|2|1);
        }
        
        // clear enemies and open secret
        if(!did_secret && (tmpscr->flags2&fCLEARSECRET))
        {
            hidden_entrance(0,true,q30_compat_rule(Q30_QR_ENEMIES_SECRET_ONLY_16_31),-2);
            
            if(tmpscr->flags4&fENEMYSCRTPERM && !isdungeon())
            {
                if(!(tmpscr->flags5&fTEMPSECRETS)) setmapflag(mSECRET);
            }
            
            sfx(tmpscr->secretsfx);
            did_secret=true;
        }

        // 2.55/3.0's "Enemies->Stay Dead" (fENEMIES_STAY_DEAD)
        if(q30_active() && (tmpscr->flags9 & 0x80) && !getmapflag(0x10000))
            setmapflag(0x10000);
    }

    if(q30_other)
        return;
    
    // doors
    for(int i=0; i<4; i++)
        if(tmpscr->door[i]==dSHUTTER)
        {
            if(opendoors==0 && loaded_enemies)
            {
                if(!(tmpscr->flags&fSHUTTERS) && !hasmainguy)
                    opendoors=12;
            }
            else if(opendoors<0)
                ++opendoors;
            else if((--opendoors)==0)
                openshutters();
                
            break;
        }
        
    // set boss flag when boss is gone
    if(loaded_enemies && tmpscr->enemyflags&efBOSS && !hasmainguy)
    {
        game->lvlitems[dlevel]|=liBOSS;
        stop_sfx(tmpscr->bosssfx);
    }
    
    if(getmapflag(mCHEST))              // if special stuff done before
    {
        remove_chests((currscr>=128)?1:0);
    }
    
    if(getmapflag(mLOCKEDCHEST))              // if special stuff done before
    {
        remove_lockedchests((currscr>=128)?1:0);
    }
    
    if(getmapflag(mBOSSCHEST))              // if special stuff done before
    {
        remove_bosschests((currscr>=128)?1:0);
    }

    // 2.55/3.0 (fSECRETITEM): the screen's item appears once its secrets have been triggered
    if((hasitem&8) && q30_secrets_triggered())
    {
        int Item=mapscr_item(tmpscr);   // (256 and up in a 2.55/3.0 quest)

        if((!getmapflag(mITEM) || q30_item_returns()) && (tmpscr->hasitem != 0))
        {
            if(getenv("ZC_EVENTLOG"))
                al_trace("q30 pickup: the screen's item %d appears with the secrets\n", Item);

            items.add(new item((fix)tmpscr->itemx,
                               (tmpscr->flags7&fITEMFALLS && isSideview()) ? (fix)-170 : (fix)tmpscr->itemy+1,
                               (tmpscr->flags7&fITEMFALLS && !isSideview()) ? (fix)170 : (fix)0,
                               Item,ipONETIME+ipBIGRANGE+((itemsbuf[Item].family==itype_triforcepiece ||
                                       (tmpscr->flags3&fHOLDITEM)) ? ipHOLDUP : 0) | q30_item_secret_flag(),0));
        }

        hasitem &= ~8;
    }
}

// Upstream runs the generic Step-> triggers inside checkspecial2, after its early returns: not while
// walking through walls, not off the 8-pixel grid with old-style warps, and not while Link stands on
// the warp he just came out of (2.55/3.0; q30_trig_link_frame asks).
bool LinkClass::q30_on_sv_ground(bool &platforms)
{
    platforms = int(fall) >= 0 && !q30_fallthrough_input();
    return isSideview() && !q30_on_svladder;
}

bool LinkClass::q30_step_blocked()
{
    if(get_bit(quest_rules,qr_OLDSTYLEWARP) && !diagonalMovement && ((int(y)&7) || (int(x)&7)))
        return true;

    if(toogam)
        return true;

    return int(y)>=warpy-8 && int(y)<=warpy+7 && warpy!=-1 && int(x)>=warpx-8 && int(x)<=warpx+7 && warpx!=-1;
}

void LinkClass::checkspecial2(int *ls)
{
    // 2.10 quests: the arrival spot only stays safe while Link stands exactly on it.
    // Any step off it, aligned or not, ends the protection (2.10 checked this before
    // its alignment test).
    const bool warp210 = quest_header_zelda_version <= 0x210 || q30_quest_rule(281);    // (qr_210_WARPRETURN)
    const bool on_warp210 = warp210 && warpy!=-1 && warpx!=-1
                            && (int(y)&0xF8)==warpy && x==warpx;
    if(warp210 && !on_warp210 && !toogam)
        warpy=255;

    if(q30_active())
    {
        // (upstream: not with qr_DISABLE_4WAY_GRIDLOCK either, nor while a fairy circle heals;
        // whole pixels as zfix's getInt, the nearest)
        if(get_bit(quest_rules,qr_OLDSTYLEWARP) && !(diagonalMovement || q30_no_gridlock()) && !fairyclk)
        {
            if(q30_ss_int(double(y))&7)
                return;

            if(q30_ss_int(double(x))&7)
                return;
        }
    }
    else if(get_bit(quest_rules,qr_OLDSTYLEWARP) && !diagonalMovement)
    {
        if(int(y)&7)
            return;

        if(int(x)&7)
            return;
    }

    if(toogam) return;
    
    bool didstrig = false;
    
    for(int i=bigHitbox?0:8; i<16; i+=bigHitbox?15:7)
    {
        for(int j=0; j<16; j+=15) for(int k=0; k<2; k++)
        {
            const int q30_scid = k>0 ? MAPFFCOMBO(x+j,y+i) : MAPCOMBO(x+j,y+i);
            int stype = combobuf[q30_scid].type;
            const int q30_ssfx = q30_warp_sfx(q30_scid);

            if(q30_only_gentrig(q30_scid) || (k==0 && q30_bridge_covered(x+j,y+i)))
                continue;
            
            if(stype==cSWARPA)
            {
                if(tmpscr->flags5&fDIRECTSWARP)
                {
                    didpit=true;
                    pitx=x;
                    pity=y;
                }
                
                sdir=dir;
                dowarp(0,0,q30_ssfx);
                return;
            }
            
            if(stype==cSWARPB)
            {
                if(tmpscr->flags5&fDIRECTSWARP)
                {
                    didpit=true;
                    pitx=x;
                    pity=y;
                }
                
                sdir=dir;
                dowarp(0,1,q30_ssfx);
                return;
            }
            
            if(stype==cSWARPC)
            {
                if(tmpscr->flags5&fDIRECTSWARP)
                {
                    didpit=true;
                    pitx=x;
                    pity=y;
                }
                
                sdir=dir;
                dowarp(0,2,q30_ssfx);
                return;
            }
            
            if(stype==cSWARPD)
            {
                if(tmpscr->flags5&fDIRECTSWARP)
                {
                    didpit=true;
                    pitx=x;
                    pity=y;
                }
                
                sdir=dir;
                dowarp(0,3,q30_ssfx);
                return;
            }
            
            if(stype==cSWARPR)
            {
                if(tmpscr->flags5&fDIRECTSWARP)
                {
                    didpit=true;
                    pitx=x;
                    pity=y;
                }
                
                sdir=dir;
                dowarp(0,zc_game_rand()%4,q30_ssfx);
                return;
            }
            
            if((stype==cSTRIGNOFLAG || stype==cSTRIGFLAG) && stepsecret!=MAPCOMBO(x+j,y+i))
            {
                // (2.55/3.0, upstream's canPermSecret: in dungeons too with qr_DUNGEON_DMAPS_PERM_SECRETS)
                if(stype==cSTRIGFLAG && (!isdungeon() || q30_quest_rule(Q30_QR_DUNGEON_DMAPS_PERM_SECRETS)))
                {
                    if(!didstrig)
                    {
                        stepsecret = ((int)(y+i)&0xF0)+((int)(x+j)>>4);
                        
                        if(!(tmpscr->flags5&fTEMPSECRETS))
                        {
                            setmapflag(mSECRET);
                        }

                        if(q30_ssfx > 0)
                            sfx(q30_ssfx,pan(int(x)));
                        
                        hidden_entrance(0,true,false);
                        didstrig = true;
                    }
                }
                else
                {
                    if(!didstrig)
                    {
                        stepsecret = ((int)(y+i)&0xF0)+((int)(x+j)>>4);
                        hidden_entrance(0,true,q30_compat_rule(Q30_QR_STEPTEMP_SECRET_ONLY_16_31));
                        didstrig = true;

                        if(q30_ssfx > 0)
                            sfx(q30_ssfx,pan(int(x)));
                    }
                }
            }
        }
    }
    
    if(!q30_just_landed(int(x), int(y)))
        g_raft_x = g_raft_y = -1;

    const bool low_dock = q30_quest_rule(331);  // (qr_BETTER_RAFT_2: a dock counts on a spot he just warped to too, unless he faces up)

    // check if he's standing on a warp he just came out of
    if(warp210)
    {
        if(on_warp210)
        {
            if(low_dock && dir!=up)
                q30_dock(int(x), int(y));

            return;
        }
    }
    else if(((int)y>=warpy-8&&(int)y<=warpy+7)&&warpy!=-1)
    {
        if(((int)x>=warpx-8&&(int)x<=warpx+7)&&warpx!=-1)
        {
            if(low_dock && dir!=up)
                q30_dock(int(x), int(y));

            return;
        }
    }
    
    warpy=255;
    int tx=x;
    int ty=y;
    
    int flag=0;
    int flag2=0;
    int flag3=0;
    int type=0;
    bool water=false;
    int q30_water_cid = 0;  // (2.55/3.0: the water combo, upstream's onWater)
    int index = 0;
    
    //bool gotpit=false;
    
    int x1,x2,y1,y2;
    x1 = tx;
    x2 = tx+15;
    y1 = ty;
    y2 = ty+15;
    
    // (2.55/3.0: upstream looks at the inset corners with no gridlock too)
    if(diagonalMovement || (q30_active() && q30_no_gridlock()))
    {
        x1 = tx+4;
        x2 = tx+11;
        y1 = ty+4;
        y2 = ty+11;
    }
    
    int types[4];
    types[0]=types[1]=types[2]=types[3]=-1;
    int q30_cids[4] = { 0, 0, 0, 0 }, q30_warpsfx = 0;      // 2.55/3.0: the combos there, and the warp's sound
    const bool q30_covered[4] = { q30_bridge_covered(x1,y1), q30_bridge_covered(x1,y2), q30_bridge_covered(x2,y1), q30_bridge_covered(x2,y2) };
    
    //
    // First, let's find flag1 (combo flag), flag2 (inherent flag) and flag3 (FFC flag)...
    //
    types[0] = q30_covered[0] ? 0 : MAPFLAG(x1,y1);
    types[1] = q30_covered[1] ? 0 : MAPFLAG(x1,y2);
    types[2] = q30_covered[2] ? 0 : MAPFLAG(x2,y1);
    types[3] = q30_covered[3] ? 0 : MAPFLAG(x2,y2);
    
    if(types[0]==types[1]&&types[2]==types[3]&&types[1]==types[2])
        flag = types[0];
        
    // 2.10 compatibility...
    else if(int(y)%16==8 && types[0]==types[2] && (types[0]==mfFAIRY || types[0]==mfMAGICFAIRY || types[0]==mfALLFAIRY))
        flag = types[0];
        
        
    types[0] = q30_covered[0] ? 0 : MAPCOMBOFLAG(x1,y1);
    types[1] = q30_covered[1] ? 0 : MAPCOMBOFLAG(x1,y2);
    types[2] = q30_covered[2] ? 0 : MAPCOMBOFLAG(x2,y1);
    types[3] = q30_covered[3] ? 0 : MAPCOMBOFLAG(x2,y2);
    
    if(types[0]==types[1]&&types[2]==types[3]&&types[1]==types[2])
        flag2 = types[0];
    else if(!q30_version_rule(418) && int(y)%16==8 && types[0]==types[2] && (types[0]==mfFAIRY || types[0]==mfMAGICFAIRY || types[0]==mfALLFAIRY))
        flag2 = types[0];     // (2.55/3.0: these flags half a tile off too)
        
    types[0] = MAPFFCOMBOFLAG(x1,y1);
    types[1] = MAPFFCOMBOFLAG(x1,y2);
    types[2] = MAPFFCOMBOFLAG(x2,y1);
    types[3] = MAPFFCOMBOFLAG(x2,y2);
    
    if(types[0]==types[1]&&types[2]==types[3]&&types[1]==types[2])
        flag3 = types[0];
    else if(!q30_version_rule(418) && int(y)%16==8 && types[0]==types[2] && (types[0]==mfFAIRY || types[0]==mfMAGICFAIRY || types[0]==mfALLFAIRY))
        flag3 = types[0];     // (2.55/3.0: these flags half a tile off too)
        
    //
    // Now, let's check for warp combos...
    //
    types[0] = COMBOTYPE(x1,y1);
    
    if(MAPFFCOMBO(x1,y1))
        types[0] = FFCOMBOTYPE(x1,y1);
        
    types[1] = COMBOTYPE(x1,y2);
    
    if(MAPFFCOMBO(x1,y2))
        types[1] = FFCOMBOTYPE(x1,y2);
        
    types[2] = COMBOTYPE(x2,y1);
    
    if(MAPFFCOMBO(x2,y1))
        types[2] = FFCOMBOTYPE(x2,y1);
        
    types[3] = COMBOTYPE(x2,y2);
    
    if(MAPFFCOMBO(x2,y2))
        types[3] = FFCOMBOTYPE(x2,y2);
        
    q30_special_corners(types,q30_cids,x1,x2,y1,y2);

    // (2.55/3.0: all of him walks on step effect combos)
    bool q30_stepfx = q30_active() && action==walking && (!msg_active || !get_bit(quest_rules,qr_MSGFREEZE));

    for(int i=0; i<4; i++)
        if(q30_cids[i]<0 || q30_combo_type(q30_cids[i])!=Q30C_STEPSFX)
            q30_stepfx = false;

    // Change B, C and D warps into A, for the comparison below...
    for(int i=0; i<4; i++)
    {
        if(types[i]==cCAVE)
        {
            index=0;
        }
        else if(types[i]==cCAVEB)
        {
            types[i]=cCAVE;
            index=1;
        }
        else if(types[i]==cCAVEC)
        {
            types[i]=cCAVE;
            index=2;
        }
        else if(types[i]==cCAVED)
        {
            types[i]=cCAVE;
            index=3;
        }
        
        if(types[i]==cPIT) index=0;
        else if(types[i]==cPITB)
        {
            types[i]=cPIT;
            index=1;
        }
        else if(types[i]==cPITC)
        {
            types[i]=cPIT;
            index=2;
        }
        else if(types[i]==cPITD)
        {
            types[i]=cPIT;
            index=3;
        }
        else if(types[i]==cPITR)
        {
            types[i]=cPIT;
            index=zc_game_rand()%4;
        }
        
        if(types[i]==cSTAIR)
        {
            index=0;
        }
        else if(types[i]==cSTAIRB)
        {
            types[i]=cSTAIR;
            index=1;
        }
        else if(types[i]==cSTAIRC)
        {
            types[i]=cSTAIR;
            index=2;
        }
        else if(types[i]==cSTAIRD)
        {
            types[i]=cSTAIR;
            index=3;
        }
        else if(types[i]==cSTAIRR)
        {
            types[i]=cSTAIR;
            index=zc_game_rand()%4;
        }
        
        if(types[i]==cCAVE2)
        {
            index=0;
        }
        else if(types[i]==cCAVE2B)
        {
            types[i]=cCAVE2;
            index=1;
        }
        else if(types[i]==cCAVE2C)
        {
            types[i]=cCAVE2;
            index=2;
        }
        else if(types[i]==cCAVE2D)
        {
            types[i]=cCAVE2;
            index=3;
        }
        
        if(types[i]==cSWIMWARP) index=0;
        else if(types[i]==cSWIMWARPB)
        {
            types[i]=cSWIMWARP;
            index=1;
        }
        else if(types[i]==cSWIMWARPC)
        {
            types[i]=cSWIMWARP;
            index=2;
        }
        else if(types[i]==cSWIMWARPD)
        {
            types[i]=cSWIMWARP;
            index=3;
        }
        
        if(types[i]==cDIVEWARP) index=0;
        else if(types[i]==cDIVEWARPB)
        {
            types[i]=cDIVEWARP;
            index=1;
        }
        else if(types[i]==cDIVEWARPC)
        {
            types[i]=cDIVEWARP;
            index=2;
        }
        else if(types[i]==cDIVEWARPD)
        {
            types[i]=cDIVEWARP;
            index=3;
        }
        
        if(types[i]==cSTEP) ;
        else if(types[i]==cSTEPSAME) types[i]=cSTEP;
        else if(types[i]==cSTEPALL) types[i]=cSTEP;

        // (2.55/3.0: the sound of the last of them)
        if(types[i]==cCAVE || types[i]==cCAVE2 || types[i]==cPIT || types[i]==cSTAIR || types[i]==cSWIMWARP || types[i]==cDIVEWARP
           || types[i]==cSTEP)
            q30_warpsfx = q30_warp_sfx(q30_cids[i]);
    }
    
    // Special case for step combos; otherwise, they act oddly in some cases
    if((types[0]==types[1]&&types[2]==types[3]&&types[1]==types[2])||(types[1]==cSTEP&&types[3]==cSTEP))
    {
        if(action!=freeze&&(!msg_active || !get_bit(quest_rules,qr_MSGFREEZE)))
            type = types[1];
    }
    
    //
    // Now, let's check for Save combos...
    //
    x1 = tx+4;
    x2 = tx+11;
    y1 = ty+4;
    y2 = ty+11;
    
    types[0] = COMBOTYPE(x1,y1);
    
    if(MAPFFCOMBO(x1,y1))
        types[0] = FFCOMBOTYPE(x1,y1);
        
    types[1] = COMBOTYPE(x1,y2);
    
    if(MAPFFCOMBO(x1,y2))
        types[1] = FFCOMBOTYPE(x1,y2);
        
    types[2] = COMBOTYPE(x2,y1);
    
    if(MAPFFCOMBO(x2,y1))
        types[2] = FFCOMBOTYPE(x2,y1);
        
    types[3] = COMBOTYPE(x2,y2);
    
    if(MAPFFCOMBO(x2,y2))
        types[3] = FFCOMBOTYPE(x2,y2);
        
    q30_special_corners(types,q30_cids,x1,x2,y1,y2);

    bool setsave=false;
    
    for(int i=0; i<4; i++)
    {
        if(types[i]==cSAVE) setsave=true;
        
        if(types[i]==cSAVE2) setsave=true;
    }
    
    if(types[0]==types[1]&&types[2]==types[3]&&types[1]==types[2])
        if(setsave)
        {
            type = types[0];
        }
        
        
    //
    // Now, let's check for Drowning combos...
    //
    if(get_bit(quest_rules,qr_DROWN) || q30_can_side_swim())
    {
        y1 = ty+9;
        y2 = ty+15;

        if(q30_active())    // (2.55/3.0, upstream's onWater: the bottom edge a pixel in, like the top)
            y2 = ty+14;
        types[0] = COMBOTYPE(x1,y1);
        
        if(MAPFFCOMBO(x1,y1))
            types[0] = FFCOMBOTYPE(x1,y1);
            
        types[1] = COMBOTYPE(x1,y2);
        
        if(MAPFFCOMBO(x1,y2))
            types[1] = FFCOMBOTYPE(x1,y2);
            
        types[2] = COMBOTYPE(x2,y1);
        
        if(MAPFFCOMBO(x2,y1))
            types[2] = FFCOMBOTYPE(x2,y1);
            
        types[3] = COMBOTYPE(x2,y2);
        
        if(MAPFFCOMBO(x2,y2))
            types[3] = FFCOMBOTYPE(x2,y2);
            
        if(combo_class_buf[types[0]].water && combo_class_buf[types[1]].water &&
                combo_class_buf[types[2]].water && combo_class_buf[types[3]].water)
            water = true;

        // 2.55/3.0: upstream's onWater, the middle point too; with qr_SMARTER_WATER the water on
        // layers, and solid water Link can't swim (or shallow, flag 4) is no water (q30_ss_water)
        if(q30_active())
        {
            const int mx = (x1+x2)/2, my = (y1+y2)/2;

            if(q30_quest_rule(217))
                q30_water_cid = (q30_ss_water(x1,y1) && q30_ss_water(x1,y2) && q30_ss_water(x2,y1) && q30_ss_water(x2,y2))
                                ? q30_ss_water(mx,my) : 0;
            else
            {
                q30_water_cid = MAPFFCOMBO(mx,my) ? MAPFFCOMBO(mx,my) : MAPCOMBO(mx,my);
                if(!water || !combo_class_buf[MAPFFCOMBO(mx,my) ? FFCOMBOTYPE(mx,my) : COMBOTYPE(mx,my)].water)
                    q30_water_cid = 0;
            }

            water = q30_water_cid > 0;
        }

        // 2.55/3.0 (upstream's checkspecial2): on the dive's last frame, a Link that would come up
        // under something solid he dives under (water there only while he is down) stays under
        if(water && diveclk == 31 && q30_quest_rule(217))
        {
            q30_ignore_dive_under = true;
            const bool open = q30_ss_water(x1,y1) && q30_ss_water(x1,y2) && q30_ss_water(x2,y1) && q30_ss_water(x2,y2)
                              && q30_ss_water((x1+x2)/2,(y1+y2)/2);
            q30_ignore_dive_under = false;

            if(!open)
                diveclk = 32;
        }
    }
    
    // Pits have a bigger 'hitbox' than stairs...
    x1 = tx+7;
    x2 = tx+8;
    y1 = ty+7+(bigHitbox?0:4);
    y2 = ty+8+(bigHitbox?0:4);
    
    types[0] = COMBOTYPE(x1,y1);
    
    if(MAPFFCOMBO(x1,y1))
        types[0] = FFCOMBOTYPE(x1,y1);
        
    types[1] = COMBOTYPE(x1,y2);
    
    if(MAPFFCOMBO(x1,y2))
        types[1] = FFCOMBOTYPE(x1,y2);
        
    types[2] = COMBOTYPE(x2,y1);
    
    if(MAPFFCOMBO(x2,y1))
        types[2] = FFCOMBOTYPE(x2,y1);
        
    types[3] = COMBOTYPE(x2,y2);
    
    if(MAPFFCOMBO(x2,y2))
        types[3] = FFCOMBOTYPE(x2,y2);
        
    q30_special_corners(types,q30_cids,x1,x2,y1,y2);

    for(int i=0; i<4; i++)
    {
        if(types[i]==cPIT) index=0;
        else if(types[i]==cPITB)
        {
            types[i]=cPIT;
            index=1;
        }
        else if(types[i]==cPITC)
        {
            types[i]=cPIT;
            index=2;
        }
        else if(types[i]==cPITD)
        {
            types[i]=cPIT;
            index=3;
        }

        if(types[i]==cPIT)
            q30_warpsfx = q30_warp_sfx(q30_cids[i]);
    }
    
    if(types[0]==cPIT||types[1]==cPIT||types[2]==cPIT||types[3]==cPIT)
        if(action!=freeze&& (!msg_active || !get_bit(quest_rules,qr_MSGFREEZE)))
            type=cPIT;
            
    //
    // Time to act on our results for type, flag, flag2 and flag3...
    //
    if(type==cSAVE&&currscr<128)
        *ls=1;
        
    if(type==cSAVE2&&currscr<128)
        *ls=2;
        
    if(refilling==REFILL_LIFE || flag==mfFAIRY||flag2==mfFAIRY||flag3==mfFAIRY)
    {
        fairycircle(REFILL_LIFE);
        
        if(fairyclk!=0) return;
    }
    
    if(refilling==REFILL_MAGIC || flag==mfMAGICFAIRY||flag2==mfMAGICFAIRY||flag3==mfMAGICFAIRY)
    {
        fairycircle(REFILL_MAGIC);
        
        if(fairyclk!=0) return;
    }
    
    if(refilling==REFILL_ALL || flag==mfALLFAIRY||flag2==mfALLFAIRY||flag3==mfALLFAIRY)
    {
        fairycircle(REFILL_ALL);
        
        if(fairyclk!=0) return;
    }
    
    // Just in case Link was moved off of the fairy flag
    if(refilling==REFILL_FAIRYDONE)
    {
        fairycircle(REFILL_NONE);
        
        if(fairyclk!=0) return;
    }
    
    if(flag==mfZELDA||flag2==mfZELDA||flag3==mfZELDA || combo_class_buf[type].win_game)
    {
	
	    attackclk = 0; //get rid of Link's sword if it was stuck out, charged. 
	 
        saved_Zelda();
        return;
    }
    
    if(q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS))
        return;
        
    if((type==cTRIGNOFLAG || type==cTRIGFLAG))
    {
        if((((ty+8)&0xF0)+((tx+8)>>4))!=stepsecret || get_bit(quest_rules,qr_TRIGGERSREPEAT))
        {
            stepsecret = (((ty+8)&0xF0)+((tx+8)>>4));

            if(q30_warp_sfx(MAPCOMBO(tx+8,ty+8)) > 0)
                sfx(q30_warp_sfx(MAPCOMBO(tx+8,ty+8)),pan(int(x)));
            
            if(type==cTRIGFLAG && (!isdungeon() || q30_quest_rule(Q30_QR_DUNGEON_DMAPS_PERM_SECRETS)))
            {
                if(!(tmpscr->flags5&fTEMPSECRETS)) setmapflag(mSECRET);
                
                hidden_entrance(0,true,false);
            }
            else
                hidden_entrance(0,true,q30_compat_rule(Q30_QR_STEPTEMP_SECRET_ONLY_16_31));
        }
    }
    else if(!didstrig)
    {
        stepsecret = -1;
    }
    
    // Drown if:
    // * Water (obviously walkable),
    // * Quest Rule allows it,
    // * Not on stepladder,
    // * Not jumping,
    // * Not hovering,
    // * Not rafting,
    // * Not swimming,
    // * Not swallowed,
    // * Not a dried lake.
    // (2.55/3.0, upstream: a swimming Link drowns too, in water his flippers aren't good for or
    // without them, e.g. one put to swimming by a warp into water)
    if(water && (get_bit(quest_rules,qr_DROWN) || q30_can_side_swim()) && q30_hz()==0  && fall>=0 && !ladderx && !hoverclk && action!=rafting
       && (q30_active() || !isSwimming()) && !inlikelike && !DRIEDLAKE)
    {
        // (2.55/3.0 sideview swimming: upstream's drown_check, by the water Link is in)
        if(q30_active() ? q30_ss_drowns(q30_water_cid) : !current_item(itype_flippers))
        {
            // (2.55/3.0: the water's own drowning sound, its attribute 12)
            const Q30Combo *q30_wc = action==drowning || ladderx || laddery ? NULL : q30_combo(q30_water_cid);
            Drown();

            if(q30_wc && q30_wc->attributes[12] >= 10000)
                sfx((int)(q30_wc->attributes[12]/10000),pan(int(x)));

            return;
        }

        if(!isSwimming())   // (2.55/3.0: one swimming already, in water he can swim, goes on)
        {
            q30_set_swim();

            if(!q30_is_side_swim())     // (a sideview swim keeps Link's attack)
                attackclk = charging = spins = 0;

            landswim=0;
            return;
        }
    }
    
    if(type==cSTEP)
    {
        if((((ty+8)&0xF0)+((tx+8)>>4))!=stepnext)
        {
            stepnext=((ty+8)&0xF0)+((tx+8)>>4);
            
            if(COMBOTYPE(tx+8,ty+8)==cSTEP && q30_step_on(MAPCOMBO(tx+8,ty+8),int(x)))
            {
                tmpscr->data[stepnext]++;
            }
            
            if(COMBOTYPE(tx+8,ty+8)==cSTEPSAME && q30_step_on(MAPCOMBO(tx+8,ty+8),int(x)))
            {
                int stepc = tmpscr->data[stepnext];
                
                for(int k=0; k<176; k++)
                {
                    if(tmpscr->data[k]==stepc)
                    {
                        tmpscr->data[k]++;
                    }
                }
            }
            
            if(COMBOTYPE(tx+8,ty+8)==cSTEPALL && q30_step_on(MAPCOMBO(tx+8,ty+8),int(x)))
            {
                for(int k=0; k<176; k++)
                {
                    if(
                        (combobuf[tmpscr->data[k]].type==cSTEP)||
                        (combobuf[tmpscr->data[k]].type==cSTEPSAME)||
                        (combobuf[tmpscr->data[k]].type==cSTEPALL)||
                        (combobuf[tmpscr->data[k]].type==cSTEPCOPY)
                    )
                    {
                        tmpscr->data[k]++;
                    }
                }
            }
        }
    }
    else if(q30_stepfx)
        q30_step_effect_here(((ty+8)&0xF0)+((tx+8)>>4));
    else stepnext = -1;
    
    detail_int[0]=tx;
    detail_int[1]=ty;
    
    if(!((type==cCAVE || type==cCAVE2) && q30_hz()==0) && type!=cSTAIR &&
            type!=cPIT && type!=cSWIMWARP && type!=cRESET &&
            !(type==cDIVEWARP && diveclk>30))
    {
        if(low_dock)
            q30_dock(tx,ty);

        switch(flag)
        {
        case mfDIVE_ITEM:
            if(diveclk>30 && (!getmapflag() || q30_below_returns()))
            {
                additem(x, y, tmpscr->catchall,
                        (ipONETIME2 + ipBIGRANGE + ipHOLDUP + ipNODRAW) | q30_item_secret_flag());
                sfx(tmpscr->secretsfx);
            }
            
            return;
            
        case mfRAFT:
        case mfRAFT_BRANCH:
        
            //        if(current_item(itype_raft) && action!=rafting && action!=swimhit && action!=gothit && type==cOLD_DOCK)
            if(!low_dock && current_item(itype_raft) && action!=rafting && action!=swimhit && action!=gothit && q30_hz()==0 && combo_class_buf[type].dock)
            {
                if(isRaftFlag(nextflag(tx,ty,dir,false))||isRaftFlag(nextflag(tx,ty,dir,true)))
                {
                    reset_swordcharge();
                    action=rafting;
                    q30_raft_clk=0;
                    q30_raft_sfx(int(x));
                }
                else if(q30_quest_rule(Q30_QR_BETTER_RAFT))
                    q30_board_raft(tx,ty);
            }
            
            return;
            
        default:
            break;
            //return;
        }
        
        switch(flag2)
        {
        case mfDIVE_ITEM:
            if(diveclk>30 && (!getmapflag() || q30_below_returns()))
            {
                additem(x, y, tmpscr->catchall,
                        (ipONETIME2 + ipBIGRANGE + ipHOLDUP + ipNODRAW) | q30_item_secret_flag());
                sfx(tmpscr->secretsfx);
            }
            
            return;
            
        case mfRAFT:
        case mfRAFT_BRANCH:
        
            //        if(current_item(itype_raft) && action!=rafting && action!=swimhit && action!=gothit && type==cOLD_DOCK)
            if(!low_dock && current_item(itype_raft) && action!=rafting && action!=swimhit && action!=gothit && q30_hz()==0 && combo_class_buf[type].dock)
            {
                if((isRaftFlag(nextflag(tx,ty,dir,false))||isRaftFlag(nextflag(tx,ty,dir,true))))
                {
                    reset_swordcharge();
                    action=rafting;
                    q30_raft_clk=0;
                    q30_raft_sfx(int(x));
                }
                else if(q30_quest_rule(Q30_QR_BETTER_RAFT))
                    q30_board_raft(tx,ty);
            }
            
            return;
            
        default:
            break;
            //return;
        }
        
        switch(flag3)
        {
        case mfDIVE_ITEM:
            if(diveclk>30 && (!getmapflag() || q30_below_returns()))
            {
                additem(x, y, tmpscr->catchall,
                        (ipONETIME2 + ipBIGRANGE + ipHOLDUP + ipNODRAW) | q30_item_secret_flag());
                sfx(tmpscr->secretsfx);
            }
            
            return;
            
        case mfRAFT:
        case mfRAFT_BRANCH:
        
            //      if(current_item(itype_raft) && action!=rafting && action!=swimhit && action!=gothit && type==cOLD_DOCK)
            if(!low_dock && current_item(itype_raft) && action!=rafting && action!=swimhit && action!=gothit && q30_hz()==0 && combo_class_buf[type].dock)
            {
                if((isRaftFlag(nextflag(tx,ty,dir,false))||isRaftFlag(nextflag(tx,ty,dir,true))))
                {
                    reset_swordcharge();
                    action=rafting;
                    q30_raft_clk=0;
                    q30_raft_sfx(int(x));
                }
                else if(q30_quest_rule(Q30_QR_BETTER_RAFT))
                    q30_board_raft(tx,ty);
            }
            
            return;
            
        default:
            return;
        }
    }
    
    int t=(currscr<128)?0:1;
    
    if((type==cCAVE || type==cCAVE2) && (tmpscr[t].tilewarptype[index]==wtNOWARP)) return;
    
    //don't do this for canceled warps -DD
    //I have no idea why we do this skip, but I'll dutifully propagate it to all cases below...
    /*if(tmpscr[t].tilewarptype[index] != wtNOWARP)
    {
    	draw_screen(tmpscr);
    	advanceframe(true);
    }*/
    
    bool skippedaframe=false;
    
    if(type==cCAVE || type==cCAVE2 || type==cSTAIR)
    {
        // Stop music only if:
        // * entering a Guy Cave
        // * warping to a DMap whose music is different.
        
        int tdm = tmpscr[t].tilewarpdmap[index];
        
        if(tmpscr[t].tilewarptype[index]<=wtPASS)
        {
            if((DMaps[currdmap].flags&dmfCAVES) && tmpscr[t].tilewarptype[index] == wtCAVE)
                music_stop();
        }
        else
        {
            if(zcmusic!=NULL)
            {
                if(strcmp(zcmusic->filename, DMaps[tdm].tmusic) != 0 ||
                        zcmusic->track!=DMaps[tdm].tmusictrack)
                    music_stop();
            }
            else if(DMaps[tmpscr->tilewarpdmap[index]].midi != (currmidi-ZC_MIDI_COUNT+4) &&
                    TheMaps[(DMaps[tdm].map*MAPSCRS + (tmpscr[t].tilewarpscr[index] + DMaps[tdm].xoff))].screen_midi != (currmidi-ZC_MIDI_COUNT+4))
                music_stop();
        }
        
        stop_sfx(WAV_ER);
        bool opening = (tmpscr[t].tilewarptype[index]<=wtPASS && !(DMaps[currdmap].flags&dmfCAVES && tmpscr[t].tilewarptype[index]==wtCAVE)
                        ? false : COOLSCROLL);
                        
        q30_warp_script_check();    // 2.55/3.0 quests' scripts get this frame too (upstream)
        draw_screen(tmpscr);
        advanceframe(true);
        
        skippedaframe=true;
        
        if(type==cCAVE2) walkup2(opening);
        else if(type==cCAVE) walkdown(opening);
    }
    
    if(type==cPIT)
    {
        didpit=true;
        pitx=x;
        pity=y;
    }
    
    if(DMaps[currdmap].flags&dmf3STAIR && (currscr==129 || !(DMaps[currdmap].flags&dmfGUYCAVES))
            && tmpscr[specialcave > 0 && DMaps[currdmap].flags&dmfGUYCAVES ? 1:0].room==rWARP && type==cSTAIR)
    {
        if(!skippedaframe)
        {
            q30_warp_script_check();    // 2.55/3.0 quests' scripts get this frame too (upstream)
            draw_screen(tmpscr);
            advanceframe(true);
        }
        
        // "take any road you want"
        int dw = x<112 ? 1 : (x>136 ? 3 : 2);
        int code = WARPCODE(currdmap,homescr,dw);
        
        if(code>-1)
        {
            currdmap = code>>8;
            dlevel  = DMaps[currdmap].level;
            currmap = DMaps[currdmap].map;
            homescr = (code&0xFF) + DMaps[currdmap].xoff;
            init_dmap();
            
            if(!isdungeon())
                setmapflag(mSECRET);
        }
        
        if(specialcave==STAIRCAVE) exitcave();
        
        return;
    }
    
    if(type==cRESET)
    {
        if(!skippedaframe)
        {
            q30_warp_script_check();    // 2.55/3.0 quests' scripts get this frame too (upstream)
            draw_screen(tmpscr);
            advanceframe(true);
        }
        
        if(!(tmpscr->noreset&mSECRET)) unsetmapflag(mSECRET);
        
        if(!(tmpscr->noreset&mITEM)) unsetmapflag(mITEM);
        
        if(!(tmpscr->noreset&mBELOW)) unsetmapflag(mBELOW);
        
        if(!(tmpscr->noreset&mNEVERRET)) unsetmapflag(mNEVERRET);
        
        if(!(tmpscr->noreset&mCHEST)) unsetmapflag(mCHEST);
        
        if(!(tmpscr->noreset&mLOCKEDCHEST)) unsetmapflag(mLOCKEDCHEST);
        
        if(!(tmpscr->noreset&mBOSSCHEST)) unsetmapflag(mBOSSCHEST);
        
        if(!(tmpscr->noreset&mLOCKBLOCK)) unsetmapflag(mLOCKBLOCK);
        
        if(!(tmpscr->noreset&mBOSSLOCKBLOCK)) unsetmapflag(mBOSSLOCKBLOCK);
        
        if(isdungeon())
        {
            if(!(tmpscr->noreset&mDOOR_LEFT)) unsetmapflag(mDOOR_LEFT);
            
            if(!(tmpscr->noreset&mDOOR_RIGHT)) unsetmapflag(mDOOR_RIGHT);
            
            if(!(tmpscr->noreset&mDOOR_DOWN)) unsetmapflag(mDOOR_DOWN);
            
            if(!(tmpscr->noreset&mDOOR_UP)) unsetmapflag(mDOOR_UP);
        }

        if(q30_active())    // (upstream's list has these too)
        {
            if(!(tmpscr->noreset&mTMPNORET)) unsetmapflag(mTMPNORET);

            if(!(tmpscr->noreset&mVISITED)) unsetmapflag(mVISITED);

            if(!(tmpscr->noreset&0x8000)) unsetmapflag(0x8000);     // mLIGHTBEAM

            if(!q30_no_enemies_noreset()) unsetmapflag(0x10000);    // mNO_ENEMIES_RETURN
        }
        
        didpit=true;
        pitx=x;
        pity=y;
        sdir=dir;
        dowarp(4,0,q30_warpsfx);
    }
    else
    {
        if(!skippedaframe && (tmpscr[t].tilewarptype[index]!=wtNOWARP))
        {
            q30_warp_script_check();    // 2.55/3.0 quests' scripts get this frame too (upstream)
            draw_screen(tmpscr);
            advanceframe(true);
        }
        
        sdir = dir;
        dowarp(0,index,q30_warpsfx);
    }
}

int selectWlevel(int d)
{
    if(TriforceCount()==0)
        return 0;
        
    word l = game->get_wlevel();
    
    do
    {
        if(d==0 && (game->lvlitems[l+1] & liTRIFORCE))
            break;
        else if(d<0)
            l = (l==0) ? 7 : l-1;
        else
            l = (l==7) ? 0 : l+1;
    }
    while(!(game->lvlitems[l+1] & liTRIFORCE));
    
    game->set_wlevel(l);
    return l;
}

// Would someone tell the Dodongos to shut their yaps?!
void kill_enemy_sfx()
{
    for(int i=0; i<guys.Count(); i++)
    {
        if(((enemy*)guys.spr(i))->bgsfx)
            stop_sfx(((enemy*)guys.spr(i))->bgsfx);
    }
    
    if(tmpscr->room==rGANON)
        stop_sfx(WAV_ROAR);
}

// 2.55/3.0 quests with upstream's newer respawn points (its HeroClass::set_respawn_point, run
// each frame): a fall or a drowning puts Link back on the last safe ground he stood on, not
// where he came on the screen. As upstream, the point is kept only where he stands or walks on
// the ground, clear of pits, water, the ladder, ice, conveyors, damage combos and "unsafe
// ground" flags. (Upstream's return to another screen's point isn't done: a screen's entry
// is always a point here.)
void LinkClass::q30_keep_respawn_point()
{
    if(!q30_new_respawn_points() || currscr >= 0x80 || (action != none && action != walking))
        return;

    const fix oldx = x, oldy = y;

    if(x < (fix)0) x = 0;
    if(x > (fix)240) x = 240;
    if(y < (fix)0) y = 0;
    if(y > (fix)160) y = 160;

    if(q30_quest_rule(585))     // qr_RESPAWN_POINTS_HALF_GRID
    {
        x = (fix)(((int)floor(double(x)) + 4) & ~7);
        y = (fix)(((int)floor(double(y)) + 4) & ~7);
    }

    bool safe = !(q30_hz() > 0 || hoverclk || (ladderx + laddery) || inlikelike || pull_link || is_on_conveyor || q30_aw_on);

    if(safe && isSideview() && !q30_sideview_solid(0, true, 0))    // in the air
        safe = false;

    if(safe && q30_drown_water(false))    // upstream's onWater(false): water on any layer as Link's drowning finds it (not under a bridge)
        safe = false;

    if(safe)
    {
        const int cs = tmpscr->csensitive, cy = int(y) + (bigHitbox ? 8 : 12);
        const int dx[2] = { int(x) + 8 - cs, int(x) + 8 + (cs - 1) };
        const int dy[2] = { cy - (bigHitbox ? cs : (cs + 1) / 2), cy + (bigHitbox ? cs - 1 : ((cs + 1) / 2) - 1) };

        for(int lyr = get_bit(quest_rules, qr_DMGCOMBOLAYERFIX) ? 1 : -1; lyr >= -1 && safe; --lyr)
            for(int i = 0; i < 4 && safe; ++i)
                switch(combobuf[lyr > -1 ? MAPCOMBO2(lyr, dx[i >> 1], dy[i & 1]) : MAPCOMBO(dx[i >> 1], dy[i & 1])].type)
                {
                case cDAMAGE1: case cDAMAGE2: case cDAMAGE3: case cDAMAGE4: case cDAMAGE5: case cDAMAGE6: case cDAMAGE7:
                    safe = false;
                }
    }

    if(safe && !q30_respawn_unsafe(int(x), int(y)))
    {
        entry_x = x;
        entry_y = y;
        q30_respawn_here();
    }

    x = oldx;
    y = oldy;
}

// The game's start (upstream's init_game: Hero.init, then the start position, then
// set_respawn_point): the respawn point stays where Hero.init put it (the screen's arrival
// square) unless Link starts on safe ground, so a fall into a pit he starts on brings him back
// there, not to where he started.
void LinkClass::q30_start_respawn_point()
{
    warpx = x;
    warpy = y;

    if(!q30_respawn_forced())
        q30_keep_respawn_point();
}

void LinkClass::setEntryPoints(int x2, int y2)
{
    // 2.55/3.0 with the newer respawn points: upstream's set_respawn_point sets the warp point,
    // then the respawn point only where every frame's check (q30_keep_respawn_point) finds it safe
    if(q30_new_respawn_points() && !q30_respawn_forced())
    {
        warpx = x2;
        warpy = y2;
        const fix ox = x, oy = y;
        x = x2;
        y = y2;
        q30_keep_respawn_point();
        x = ox;
        y = oy;
        return;
    }

    if(q30_respawn_forced() || q30_unsafe_ground(x2, y2))
        return;

entry_x=warpx=x2;
    entry_y=warpy=y2;
    q30_respawn_here();
}

const char *roomtype_string[rMAX] =
{
    "(None)","Special Item","Pay for Info","Secret Money","Gamble",
    "Door Repair","Red Potion or Heart Container","Feed the Goriya","Level 9 Entrance",
    "Potion Shop","Shop","More Bombs","Leave Money or Life","10 Rupees",
    "3-Stair Warp","Ganon","Zelda", "-<item pond>", "1/2 Magic Upgrade", "Learn Slash", "More Arrows","Take One Item"
};

extern int q30_warpex_flags, q30_warpex_sound;     // q30_scripts_cmds.h
extern sprite_list particles;                      // zelda.cpp
void q30_warp_dmap_scripts(int flags);             // q30_scripts_engine.h
static bool q30_no_stepforward = false;

// A WarpEx that keeps the sprites (its flag 0x100): the rest of ALLOFF, and what its other flags clear (upstream's AlloffLimited)
static void q30_alloff_limited(int flags)
{
    clear_bitmap(msgdisplaybuf);
    set_clip_state(msgdisplaybuf, 1);

    if(q30_msg_engine())
        q30_msg_clear_display();

    clear_bitmap(pricesdisplaybuf);
    set_clip_state(pricesdisplaybuf, 1);

    if(items.idCount(iPile))
        loadlvlpal(DMaps[currdmap].color);

    if(flags & 0x200) items.clear();
    if(flags & 0x400) guys.clear();
    if(flags & 0x800) Lwpns.clear();
    if(flags & 0x1000) Ewpns.clear();
    if(flags & 0x2000)
    {
        chainlinks.clear();
        Link.reset_hookshot();
    }
    if(flags & 0x4000) decorations.clear();
    if(flags & 0x8000) particles.clear();
    clearScriptHelperData();
}

// (2.55/3.0: q30_sfx is the warp combo's own sound, played once the warp has stopped the others;
// q30_trig: a trigger set the combo off, whose sound upstream also plays for an entrance or exit)
bool LinkClass::dowarp(int type, int index, int q30_sfx, bool q30_trig)
{
    if(index<0)
        return false;

    q30_finish_autowalk();      // (3.0: a warp ends his walk)

    // 2.55/3.0: a script's WarpEx (upstream's warp_player), with its flags; -1: any other warp
    const int wflags = type==1 && index==0 ? q30_warpex_flags : -1;
    const bool script_warp = wflags >= 0, keep_music = script_warp && (wflags & 0x200);
    q30_warpex_flags = -1;

    if(script_warp && (wflags & 0x10000))
        q30_no_stepforward = true;
        
    word wdmap=0;
    byte wscr=0,wtype=0,t=0;
    bool overlay=false;
    t=(currscr<128)?0:1;
    int wrindex = 0;
    //int lastent_org = lastentrance;
    //int lastdmap_org = lastentrance_dmap;
    bool wasSideview = q30_sideview_gravity(&tmpscr[t]) && !ignoreSideview;     // (with its DMap's sideview, as upstream)
    
    // Drawing commands probably shouldn't carry over...
    if(!script_warp || !(wflags & 0x1))
        q30_clear_script_draws();
    else
        q30_run_offscreen_draws();
    
    
    switch(type)
    {
    case 0:                                                 // tile warp
        wtype = tmpscr[t].tilewarptype[index];
        wdmap = tmpscr[t].tilewarpdmap[index];
        wscr = tmpscr[t].tilewarpscr[index];
        overlay = get_bit(&tmpscr[t].tilewarpoverlayflags,index)?1:0;
        wrindex=(tmpscr->warpreturnc>>(index*2))&3;
        break;
        
    case 1:                                                 // side warp
        wtype = tmpscr[t].sidewarptype[index];
        wdmap = tmpscr[t].sidewarpdmap[index];
        wscr = tmpscr[t].sidewarpscr[index];
        overlay = get_bit(&tmpscr[t].sidewarpoverlayflags,index)?1:0;
        wrindex=(tmpscr->warpreturnc>>(8+(index*2)))&3;
        break;
        
    case 2:                                                 // whistle warp
    {
        wtype = wtWHISTLE;
        int wind = whistleitem>-1 ? itemsbuf[whistleitem].misc2 : 8;
        
        // 2.55/3.0, as upstream (aa30a0f29): the whistle's warp ring is an item attribute, which
        // a quest or script can set to anything.
        if(q30_active() && unsigned(wind) >= 9)
            wind = 8;
            
        int level=0;
        
        if(blowcnt==0)
            level = selectWlevel(0);
        else
        {
            for(int i=0; i<abs(blowcnt); i++)
                level = selectWlevel(blowcnt);
        }
        
        if(level > QMisc.warp[wind].size && QMisc.warp[wind].size>0)
        {
            level %= QMisc.warp[wind].size;
            game->set_wlevel(level);
        }
        
        wdmap = QMisc.warp[wind].dmap[level];
        wscr = QMisc.warp[wind].scr[level];
    }
    break;
    
    case 3:
        wtype = wtIWARP;
        wdmap = cheat_goto_dmap;
        wscr = cheat_goto_screen;
        break;
        
    case 4:
        wtype = wtIWARP;
        wdmap = currdmap;
        wscr = homescr-DMaps[currdmap].xoff;
        break;
    }

    // A small DMap's negative map offset can put a warp's screen before its map. On any map
    // but the first that reads the previous map's screen, as every version did; on the first
    // it would read outside the maps, so the warp is cancelled (upstream 001bfee cancels all
    // of them). Caves never use the screen.
    if(wtype != wtCAVE && wdmap < MAXDMAPS && DMaps[wdmap].map * MAPSCRS + wscr + DMaps[wdmap].xoff < 0)
    {
        al_trace("Warp to screen 0x%02X of DMap %d is outside its map (DMap offset %d). Cancelling the warp.\n",
                 (int)wscr, (int)wdmap, (int)DMaps[wdmap].xoff);
        didpit=false;
        update_subscreens();
        return false;
    }

    // A 3.0 quest's warp to a screen off either edge of its map is cancelled, on any map (upstream
    // 001bfee44); a 2.55 quest's only when it would read past the last map. Cancel Warps never
    // use the screen (unless they are 1.92-style insta-warps).
    if(q30_active() && wtype != wtCAVE && (wtype != wtNOWARP || q30_192b163_warps()) && wdmap < MAXDMAPS)
    {
        const int dest_screen = wscr + DMaps[wdmap].xoff;

        if((q255_header_version[0] >= 3 && (unsigned)dest_screen >= MAPSCRS)
           || DMaps[wdmap].map * MAPSCRS + dest_screen >= (int)TheMaps.size())
        {
            // (an auto warp combo tries again every frame, so only a new destination is logged)
            static int last_logged_dest = -1;
            const int dest = wdmap * 0x100 + wscr;

            if(dest != last_logged_dest)
            {
                last_logged_dest = dest;
                al_trace("Warp to screen 0x%02X of DMap %d is outside its map (DMap offset %d). Cancelling the warp.\n",
                         (int)wscr, (int)wdmap, (int)DMaps[wdmap].xoff);
            }

            didpit=false;
            update_subscreens();
            return false;
        }
    }

    bool intradmap = (wdmap == currdmap);
    rehydratelake(type!=wtSCROLL);
    
    switch(wtype)
    {
    case wtCAVE:
    {
        // cave/item room
        ALLOFF();
        homescr=currscr;
        currscr=0x80;
        
        if(DMaps[currdmap].flags&dmfCAVES)                                         // cave
        {
            if(tmpscr->room==rWARP)
            {
                currscr=0x81;
                specialcave = STAIRCAVE;
            }
            else specialcave = GUYCAVE;
            
            // (qr_SCREEN80_OWN_MUSIC: the cave plays its own screen's music, which goes on if it plays already)
            if(!q30_quest_rule(240) || !q30_screen_music_is_playing(wdmap, currscr))
                music_stop();

            kill_sfx();
            
            //lighting(2,dir);
            lighting(false, true);
            loadlvlpal(10);
            bool b2 = COOLSCROLL&&
                      ((combobuf[MAPCOMBO(x,y-16)].type==cCAVE)||(combobuf[MAPCOMBO(x,y-16)].type==cCAVE2)||
                       (combobuf[MAPCOMBO(x,y-16)].type==cCAVEB)||(combobuf[MAPCOMBO(x,y-16)].type==cCAVE2B)||
                       (combobuf[MAPCOMBO(x,y-16)].type==cCAVEC)||(combobuf[MAPCOMBO(x,y-16)].type==cCAVE2C)||
                       (combobuf[MAPCOMBO(x,y-16)].type==cCAVED)||(combobuf[MAPCOMBO(x,y-16)].type==cCAVE2D));
            blackscr(30,b2?false:true);
            loadscr(0,wdmap,currscr,up,false);
            loadscr(1,wdmap,homescr,up,false);
            //preloaded freeform combos
            ffscript_engine(true);
            putscr(scrollbuf,0,0,tmpscr);
            putscrdoors(scrollbuf,0,0,tmpscr);
            dir=up;
            x=112;
            y=160;
            
            if(didpit)
            {
                didpit=false;
                x=pitx;
                y=pity;
            }
            
            reset_hookshot();
            stepforward(diagonalMovement?5:6, false);
        }
        else                                                  // item room
        {
            specialcave = ITEMCELLAR;
            map_bkgsfx(false);
            kill_enemy_sfx();
            draw_screen(tmpscr,false);
            
            //unless the room is already dark, fade to black
            if(!darkroom)
            {
                darkroom = true;
                fade(DMaps[currdmap].color,true,false);
            }
            
            blackscr(30,true);
            loadscr(0,wdmap,currscr,down,false);
            loadscr(1,wdmap,homescr,-1,false);
            dontdraw=true;
            draw_screen(tmpscr);
            fade(11,true,true);
            darkroom = false;
            dir=down;
            x=48;
            y=0;
            
            // is this didpit check necessary?
            if(didpit)
            {
                didpit=false;
                x=pitx;
                y=pity;
            }
            
            reset_hookshot();
            lighting(false, true);
            dontdraw=false;
            stepforward(diagonalMovement?16:18, false);
        }
        
        if(q30_quest_rule(240))
            playLevelMusic();

        break;
    }
    
    case wtPASS:                                            // passageway
    {
        map_bkgsfx(false);
        kill_enemy_sfx();
        ALLOFF();

        if(q30_sfx > 0)
            sfx(q30_sfx,pan(int(x)));

        homescr=currscr;
        currscr=0x81;
        specialcave = PASSAGEWAY;
        byte warpscr2 = wscr + DMaps[wdmap].xoff;
        draw_screen(tmpscr,false);
        
        if(!darkroom)
            fade(DMaps[currdmap].color,true,false);
            
        darkroom=true;
        blackscr(30,true);
        loadscr(0,wdmap,currscr,down,false);
        loadscr(1,wdmap,homescr,-1,false);
        //preloaded freeform combos
        ffscript_engine(true);
        dontdraw=true;
        draw_screen(tmpscr);
        lighting(false, true);
        dir=down;
        x=48;
        
        if((homescr&15) > (warpscr2&15))
        {
            x=192;
        }
        
        if((homescr&15) == (warpscr2&15))
        {
            if((currscr>>4) > (warpscr2>>4))
            {
                x=192;
            }
        }
        
        // is this didpit check necessary?
        if(didpit)
        {
            didpit=false;
            x=pitx;
            y=pity;
        }
        
        setEntryPoints(x,y=0);
        reset_hookshot();
        dontdraw=false;
        stepforward(diagonalMovement?16:18, false);
        newscr_clk=frame;
        activated_timed_warp=false;
        stepoutindex=index;
        stepoutscr = warpscr2;
        stepoutdmap = wdmap;
        stepoutwr=wrindex;

        if(q30_quest_rule(240))
            playLevelMusic();
    }
    break;
    
    case wtEXIT: // entrance/exit
    {
        ALLOFF();

        if(!script_warp || (wflags & 0x4))
            music_stop();

        if(!script_warp || !(wflags & 0x2))
            kill_sfx();

        if(script_warp && q30_warpex_sound > 0)
            sfx(q30_warpex_sound);
        else if(q30_trig && q30_sfx > 0)
            sfx(q30_sfx);

        blackscr(30,false);
        currdmap = wdmap;
        dlevel=DMaps[currdmap].level;
        currmap=DMaps[currdmap].map;
        init_dmap();
        update_subscreens(wdmap);
        loadfullpal();
        ringcolor(false);
        loadlvlpal(DMaps[currdmap].color);
        //lastentrance_dmap = currdmap;
        homescr = currscr = wscr + DMaps[currdmap].xoff;
        loadscr(0,currdmap,currscr,-1,overlay);
        
        if((tmpscr->flags&fDARK) && !q30_new_darkroom())   // (2.55/3.0: not with qr_NEW_DARKROOM)
        {
            if(get_bit(quest_rules,qr_FADE))
            {
                interpolatedfade();
            }
            else
            {
                loadfadepal((DMaps[currdmap].color)*pdLEVEL+poFADE3);
            }
            
            darkroom=naturaldark=true;
        }
        else
        {
            darkroom=naturaldark=false;
        }
        
        int wrx,wry;
        
        if(get_bit(quest_rules,qr_NOARRIVALPOINT))
        {
            wrx=tmpscr->warpreturnx[0];
            wry=tmpscr->warpreturny[0];
        }
        else
        {
            wrx=tmpscr->warparrivalx;
            wry=tmpscr->warparrivaly;
        }
        
        if(((wrx>0||wry>0)||(get_bit(quest_rules,qr_WARPSIGNOREARRIVALPOINT)))&&(!(tmpscr->flags6&fNOCONTINUEHERE)))
        {
            if(dlevel)
            {
                lastentrance = currscr;
            }
            else
            {
                lastentrance = DMaps[currdmap].cont + DMaps[currdmap].xoff;
            }
            
            lastentrance_dmap = wdmap;
        }
        
        if(dlevel)
        {
            if(get_bit(quest_rules,qr_NOARRIVALPOINT))
            {
                x=tmpscr->warpreturnx[wrindex];
                y=tmpscr->warpreturny[wrindex];
            }
            else
            {
                x=tmpscr->warparrivalx;
                y=tmpscr->warparrivaly;
            }
        }
        else
        {
            x=tmpscr->warpreturnx[wrindex];
            y=tmpscr->warpreturny[wrindex];
        }
        
        if(didpit)
        {
            didpit=false;
            x=pitx;
            y=pity;
        }
        
        dir=down;
        
        if(x==0)   dir=right;
        
        if(x==240) dir=left;
        
        if(y==0)   dir=down;
        
        if(y==160) dir=up;
        
        if(dlevel)
        {
            // reset enemy kill counts
            for(int i=0; i<128; i++)
            {
                game->guys[(currmap*MAPSCRSNORMAL)+i] = 0;
                game->maps[(currmap*MAPSCRSNORMAL)+i] &= ~mTMPNORET;
            }
        }
        
        markBmap(dir^1);
        //preloaded freeform combos
        ffscript_engine(true);
        reset_hookshot();
        
        if(isdungeon())
        {
            openscreen();
            if(get_bit(extra_rules, er_SHORTDGNWALK)==0)
                stepforward(diagonalMovement?11:12, false);
            else
                // Didn't walk as far pre-1.93, and some quests depend on that
                stepforward(8, false);
        }
        else
        {
            if(!COOLSCROLL)
                openscreen();
                
            int type1 = combobuf[MAPCOMBO(x,y-16)].type; // Old-style blue square placement
            int type2 = combobuf[MAPCOMBO(x,y)].type;
            int type3 = combobuf[MAPCOMBO(x,y+16)].type; // More old-style blue square placement
            
            if((type1==cCAVE)||(type1>=cCAVEB && type1<=cCAVED) || (type2==cCAVE)||(type2>=cCAVEB && type2<=cCAVED))
            {
                reset_pal_cycling();
                putscr(scrollbuf,0,0,tmpscr);
                putscrdoors(scrollbuf,0,0,tmpscr);
                walkup(COOLSCROLL);
            }
            else if((type3==cCAVE2)||(type3>=cCAVE2B && type3<=cCAVE2D) || (type2==cCAVE2)||(type2>=cCAVE2B && type2<=cCAVE2D))
            {
                reset_pal_cycling();
                putscr(scrollbuf,0,0,tmpscr);
                putscrdoors(scrollbuf,0,0,tmpscr);
                walkdown2(COOLSCROLL);
            }
            else if(COOLSCROLL)
            {
                openscreen();
            }
        }
        
        show_subscreen_life=true;
        show_subscreen_numbers=true;
        if(!keep_music) playLevelMusic();
        currcset=DMaps[currdmap].color;
        dointro();
        setEntryPoints(x,y);
        
        for(int i=0; i<6; i++)
            visited[i]=-1;
            
        break;
    }
    
    case wtSCROLL:                                          // scrolling warp
    {
        int c = DMaps[currdmap].color;
        currmap = DMaps[wdmap].map;
	update_subscreens(wdmap);
	
	dlevel = DMaps[wdmap].level;
	    //check if Link has the map for the new location before updating the subscreen. ? -Z
	    //This works only in one direction, if Link had a map, to not having one.
	    //If Link does not have a map, and warps somewhere where he does, then the map still briefly shows. 
	update_subscreens(wdmap);
	    
	if ( has_item(itype_map, dlevel) && !q30_active() )   // (2.55/3.0: upstream dropped this hack)
	{
		//Blank the map during an intra-dmap scrolling warp. 
		dlevel = -1; //a hack for the minimap. This works!! -Z
	}
	    
        // fix the scrolling direction, if it was a tile or instant warp
        if(type==0 || type>=3)
        {
            sdir = dir;
        }
        
        scrollscr(sdir, wscr+DMaps[wdmap].xoff, wdmap);
	dlevel = DMaps[wdmap].level; //Fix dlevel and draw the map (end hack). -Z
	
        reset_hookshot();
        
        if(!intradmap)
        {
            currdmap = wdmap;
            dlevel = DMaps[currdmap].level;
            homescr = currscr = wscr + DMaps[wdmap].xoff;
            init_dmap();
            
            int wrx,wry;
            
            if(get_bit(quest_rules,qr_NOARRIVALPOINT))
            {
                wrx=tmpscr->warpreturnx[0];
                wry=tmpscr->warpreturny[0];
            }
            else
            {
                wrx=tmpscr->warparrivalx;
                wry=tmpscr->warparrivaly;
            }
            
            if(((wrx>0||wry>0)||(get_bit(quest_rules,qr_WARPSIGNOREARRIVALPOINT)))&&(!get_bit(quest_rules,qr_NOSCROLLCONTINUE))&&(!(tmpscr->flags6&fNOCONTINUEHERE)))
            {
                if(dlevel)
                {
                    lastentrance = currscr;
                }
                else
                {
                    lastentrance = DMaps[currdmap].cont + DMaps[currdmap].xoff;
                }
                
                lastentrance_dmap = wdmap;
            }
        }
        
        if(DMaps[currdmap].color != c)
        {
            lighting(false, true);
        }
        
        if(!keep_music) playLevelMusic();
        currcset=DMaps[currdmap].color;
        dointro();
    }
    break;
    
    case wtWHISTLE:                                         // whistle warp
    {
        currmap = DMaps[wdmap].map;
        scrollscr(index, wscr+DMaps[wdmap].xoff, wdmap);
        reset_hookshot();
        currdmap=wdmap;
        dlevel=DMaps[currdmap].level;
        lighting(false, true);
        init_dmap();
        
        if(!keep_music) playLevelMusic();
        currcset=DMaps[currdmap].color;
        dointro();
        action=inwind;
        int wry;
        
        if(get_bit(quest_rules,qr_NOARRIVALPOINT))
            wry=tmpscr->warpreturny[0];
        else wry=tmpscr->warparrivaly;
        
        int wrx;
        
        if(get_bit(quest_rules,qr_NOARRIVALPOINT))
            wrx=tmpscr->warpreturnx[0];
        else wrx=tmpscr->warparrivalx;

        // (a 3.0 scrolling region: from the edge of the view around the arrival point, as upstream)
        int vl = 0, vt = 0, vr = 256, vb = 176;

        if(q30_region_on() && q30_viewport_mode() == 2)
            q30_region_view_bounds(&vl, &vt, &vr, &vb);
        else if(q30_region_on())
        {
            int rl, rt, rr, rb;
            q30_region_bounds(&rl, &rt, &rr, &rb);
            vl = wrx + 8 - 128;
            vt = wry + 8 - q30_view_h() / 2;

            if(q30_viewport_mode() == 0)
            {
                vl = vbound(vl, rl, rr - 256);
                vt = vbound(vt, rt, rb - q30_view_h());
            }

            vr = vl + 256;
            vb = vt + q30_view_h();
            q30_region_look_at(vl, vt);     // (the camera stays there while the wind brings him, as upstream)
        }

        Lwpns.add(new weapon((fix)(index==left?vr-16:index==right?vl:wrx),(fix)(index==down?vt:index==up?vb-16:wry),
                             (fix)0,wWind,1,0,index,whistleitem,getUID()));
        q30_active_wind = Lwpns.spr(Lwpns.Count()-1)->getUID();
        whirlwind=255;
        whistleitem=-1;
    }
    break;
    
    case wtIWARP:
    case wtIWARPBLK:
    case wtIWARPOPEN:
    case wtIWARPZAP:
    case wtIWARPWAVE:                                       // insta-warps
    {
	bool old_192 = false;
	if ( q30_192b163_warps() )
	{
		if ( wtype == wtIWARPWAVE )
		{
			wtype = wtIWARPWAVE;
			old_192 = true;
		}
		if ( old_192 )
		{
			al_trace("Encountered a warp in a 1.92b163 style quest, that was set as a Wave Warp.\n %s\n", "Trying to redirect it into a Cancel Effect");
			didpit=false;
			update_subscreens();
			return false;
		}
	}
        //for determining whether to exit cave
        int type1 = combobuf[MAPCOMBO(x,y-16)].type;
        int type2 = combobuf[MAPCOMBO(x,y)].type;
        int type3 = combobuf[MAPCOMBO(x,y+16)].type;
        
        bool cavewarp = ((type1==cCAVE)||(type1>=cCAVEB && type1<=cCAVED) || (type2==cCAVE)||(type2>=cCAVEB && type2<=cCAVED)
                         ||(type3==cCAVE2)||(type3>=cCAVE2B && type3<=cCAVE2D) || (type2==cCAVE2)||(type2>=cCAVE2B && type2<=cCAVE2D));
                         
        if(script_warp || !(tmpscr->flags3&fIWARPFULLSCREEN))
        {
            //ALLOFF kills the action, but we want to preserve Link's action if he's swimming or diving -DD
            bool wasswimming = (action == swimming);
            int olddiveclk = diveclk;     // (2.55/3.0 dives can be longer than a byte holds)

            if(script_warp && (wflags & 0x100))
                q30_alloff_limited(wflags);
            else
                ALLOFF();
            
            if(wasswimming)
            {
                q30_set_swim();
                diveclk = olddiveclk;
            }
            
            if(script_warp && (wflags & 0x4))
                music_stop();

            if(!script_warp || !(wflags & 0x2))
                kill_sfx();

            if(script_warp && q30_warpex_sound > 0)
                sfx(q30_warpex_sound);
        }

        if(q30_sfx > 0)
            sfx(q30_sfx,pan(int(x)));
        
        if(wtype==wtIWARPZAP)
        {
            zapout();
        }
        else if(wtype==wtIWARPWAVE)
        {
            //only draw Link if he's not in a cave -DD
            wavyout(!cavewarp);
        }
        else if(wtype!=wtIWARP)
        {
            bool b2 = COOLSCROLL&&cavewarp;
            blackscr(30,b2?false:true);
        }
        
        int c = DMaps[currdmap].color;
        currdmap = wdmap;
        dlevel = DMaps[currdmap].level;
        currmap = DMaps[currdmap].map;
        init_dmap();
        update_subscreens(wdmap);
        
        ringcolor(false);
        
        if(DMaps[currdmap].color != c)
            loadlvlpal(DMaps[currdmap].color);
            
        homescr = currscr = wscr + DMaps[currdmap].xoff;
        
        lightingInstant(); // Also sets naturaldark
        
        loadscr(0,currdmap,currscr,-1,overlay);
        
        x = tmpscr->warpreturnx[wrindex];
        y = tmpscr->warpreturny[wrindex];
        
        if(didpit)
        {
            didpit=false;
            x=pitx;
            y=pity;
        }
        
        type1 = combobuf[MAPCOMBO(x,y-16)].type;
        type2 = combobuf[MAPCOMBO(x,y)].type;
        type3 = combobuf[MAPCOMBO(x,y+16)].type;
        
        if(x==0)   dir=right;
        
        if(x==240) dir=left;
        
        if(y==0)   dir=down;
        
        if(y==160) dir=up;
        
        markBmap(dir^1);
        
        if(iswater(MAPCOMBO(x,y+8)) && _walkflag(x,y+8,0) && current_item(itype_flippers))
        {
            hopclk=0xFF;
            attackclk = charging = spins = 0;
            q30_set_swim();
        }
        else
            action = none;
            
        //preloaded freeform combos
        ffscript_engine(true);
        
        putscr(scrollbuf,0,0,tmpscr);
        putscrdoors(scrollbuf,0,0,tmpscr);
        
        if((type1==cCAVE)||(type1>=cCAVEB && type1<=cCAVED) || (type2==cCAVE)||(type2>=cCAVEB && type2<=cCAVED))
        {
            reset_pal_cycling();
            putscr(scrollbuf,0,0,tmpscr);
            putscrdoors(scrollbuf,0,0,tmpscr);
            walkup(COOLSCROLL);
        }
        else if((type3==cCAVE2)||(type3>=cCAVE2B && type3<=cCAVE2D) || (type2==cCAVE2)||(type2>=cCAVE2B && type2<=cCAVE2D))
        {
            reset_pal_cycling();
            putscr(scrollbuf,0,0,tmpscr);
            putscrdoors(scrollbuf,0,0,tmpscr);
            walkdown2(COOLSCROLL);
        }
        else if(wtype==wtIWARPZAP)
        {
            zapin();
        }
        else if(wtype==wtIWARPWAVE)
        {
            wavyin();
        }
        else if(wtype==wtIWARPOPEN)
        {
            openscreen();
        }
        
        show_subscreen_life=true;
        show_subscreen_numbers=true;
        if(!keep_music) playLevelMusic();
        currcset=DMaps[currdmap].color;
        dointro();
        setEntryPoints(x,y);
    }
    break;
    
    
    case wtNOWARP:
    {
	bool old_192 = false;
	if ( q30_192b163_warps() )
	{
		wtype = wtIWARPWAVE;
		old_192 = true;
	}
	if ( old_192 )
	{
		al_trace("Encountered a warp in a 1.92b163 style quest, that was set as a Cancel Warp.\n %s\n", "Trying to redirect it into a Wave Effect");
		//for determining whether to exit cave
		int type1 = combobuf[MAPCOMBO(x,y-16)].type;
		int type2 = combobuf[MAPCOMBO(x,y)].type;
		int type3 = combobuf[MAPCOMBO(x,y+16)].type;
		
		bool cavewarp = ((type1==cCAVE)||(type1>=cCAVEB && type1<=cCAVED) || (type2==cCAVE)||(type2>=cCAVEB && type2<=cCAVED)
				 ||(type3==cCAVE2)||(type3>=cCAVE2B && type3<=cCAVE2D) || (type2==cCAVE2)||(type2>=cCAVE2B && type2<=cCAVE2D));
				 
		if(!(tmpscr->flags3&fIWARPFULLSCREEN))
		{
		    //ALLOFF kills the action, but we want to preserve Link's action if he's swimming or diving -DD
		    bool wasswimming = (action == swimming);
		    byte olddiveclk = diveclk;
		    ALLOFF();
		    
		    if(wasswimming)
		    {
			q30_set_swim();
			diveclk = olddiveclk;
		    }
		    
		    kill_sfx();
		}

		if(q30_sfx > 0)
		    sfx(q30_sfx,pan(int(x)));
			
		if(wtype==wtIWARPZAP)
		{
		    zapout();
		}
		else if(wtype==wtIWARPWAVE)
		{
		    //only draw Link if he's not in a cave -DD
		    wavyout(!cavewarp);
		}
		else if(wtype!=wtIWARP)
		{
		    bool b2 = COOLSCROLL&&cavewarp;
		    blackscr(30,b2?false:true);
		}
		
		int c = DMaps[currdmap].color;
		currdmap = wdmap;
		dlevel = DMaps[currdmap].level;
		currmap = DMaps[currdmap].map;
		init_dmap();
		update_subscreens(wdmap);
		
		ringcolor(false);
		
		if(DMaps[currdmap].color != c)
		    loadlvlpal(DMaps[currdmap].color);
		    
		homescr = currscr = wscr + DMaps[currdmap].xoff;
		
		lightingInstant(); // Also sets naturaldark
		
		loadscr(0,currdmap,currscr,-1,overlay);
		
		x = tmpscr->warpreturnx[wrindex];
		y = tmpscr->warpreturny[wrindex];
		
		if(didpit)
		{
		    didpit=false;
		    x=pitx;
		    y=pity;
		}
			
		type1 = combobuf[MAPCOMBO(x,y-16)].type;
		type2 = combobuf[MAPCOMBO(x,y)].type;
		type3 = combobuf[MAPCOMBO(x,y+16)].type;
		
		if(x==0)   dir=right;
		
		if(x==240) dir=left;
		
		if(y==0)   dir=down;
		
		if(y==160) dir=up;
		
		markBmap(dir^1);
		
		if(iswater(MAPCOMBO(x,y+8)) && _walkflag(x,y+8,0) && current_item(itype_flippers))
		{
		    hopclk=0xFF;
		    attackclk = charging = spins = 0;
		    q30_set_swim();
		}
		else
		    action = none;
		    
		//preloaded freeform combos
		ffscript_engine(true);
		
		putscr(scrollbuf,0,0,tmpscr);
		putscrdoors(scrollbuf,0,0,tmpscr);
		
		if((type1==cCAVE)||(type1>=cCAVEB && type1<=cCAVED) || (type2==cCAVE)||(type2>=cCAVEB && type2<=cCAVED))
		{
		    reset_pal_cycling();
		    putscr(scrollbuf,0,0,tmpscr);
		    putscrdoors(scrollbuf,0,0,tmpscr);
		    walkup(COOLSCROLL);
		}
		else if((type3==cCAVE2)||(type3>=cCAVE2B && type3<=cCAVE2D) || (type2==cCAVE2)||(type2>=cCAVE2B && type2<=cCAVE2D))
		{
		    reset_pal_cycling();
		    putscr(scrollbuf,0,0,tmpscr);
		    putscrdoors(scrollbuf,0,0,tmpscr);
		    walkdown2(COOLSCROLL);
		}
		else if(wtype==wtIWARPZAP)
		{
		    zapin();
		}
		else if(wtype==wtIWARPWAVE)
		{
		    wavyin();
		}
		else if(wtype==wtIWARPOPEN)
		{
		    openscreen();
		}
			
		show_subscreen_life=true;
		show_subscreen_numbers=true;
		if(!keep_music) playLevelMusic();
		currcset=DMaps[currdmap].color;
		dointro();
		setEntryPoints(x,y);
		break;
	}
	else
	{
		didpit=false;
		update_subscreens();
		return false;
	}
	
    }
    default:
        didpit=false;
        update_subscreens();
        return false;
    }
    
    // Stop Link from drowning!
    if(action==drowning)
    {
        drownclk=0;
        action=none;
    }
    
    // But keep him swimming if he ought to be!
    // (2.55/3.0, upstream: the water under his feet, flippers or not; without them he drowns
    // once off the arrival square)
    const int q30_wy = int(y) + (bigHitbox ? 8 : 12);

    if(q30_active() ? (action!=rafting && action!=inwind && q30_ss_water(int(x), q30_wy) && (_walkflag(int(x),q30_wy,0) || get_bit(quest_rules,qr_DROWN)))
                    : (action!=rafting && iswater(MAPCOMBO(x,y+8)) && (_walkflag(x,y+8,0) || get_bit(quest_rules,qr_DROWN))
                       && (current_item(itype_flippers)) && (action!=inwind)))
    {
        hopclk=0xFF;
        q30_set_swim();
    }
    
    newscr_clk=frame;
    activated_timed_warp=false;
    eat_buttons();
    
    if(wtype!=wtIWARP)
        attackclk=0;
        
    didstuff=0;
    map_bkgsfx(true);
    loadside=dir^1;
    whistleclk=-1;
    
    if((z>0 || fakez>0) && isSideview())
    {
        y-=z;
        y-=q30_fz();
        z=0;
        fakez=0;
    }
    else if(!isSideview())
    {
        fall=0;
        fakefall=0;
    }
    
    // If warping between top-down and sideview screens,
    // fix enemies that are carried over by Full Screen Warp
    const bool tmpscr_is_sideview = isSideview();
    
    if(!wasSideview && tmpscr_is_sideview)
    {
        for(int i=0; i<guys.Count(); i++)
        {
            if(guys.spr(i)->z > 0 || guys.spr(i)->fakez > 0)
            {
                guys.spr(i)->y -= guys.spr(i)->z;
                guys.spr(i)->y -= guys.spr(i)->q30_fz();
                guys.spr(i)->z = 0;
                guys.spr(i)->fakez = 0;
            }
            
            if(((enemy*)guys.spr(i))->family!=eeTRAP && ((enemy*)guys.spr(i))->family!=eeSPINTILE)
                guys.spr(i)->yofs += 2;
        }
    }
    else if(wasSideview && !tmpscr_is_sideview)
    {
        for(int i=0; i<guys.Count(); i++)
        {
            if(((enemy*)guys.spr(i))->family!=eeTRAP && ((enemy*)guys.spr(i))->family!=eeSPINTILE)
                guys.spr(i)->yofs -= 2;
        }
    }
    
    // (a WarpEx moves the continue point and the last entrance only as its flags say, or as an entrance)
    if(script_warp)
    {
        if(wtype==wtEXIT || (wflags & 0x8)) lastentrance = currscr;
        if(wtype==wtEXIT || (wflags & 0x10)) lastentrance_dmap = currdmap;
        if(wtype==wtEXIT || (wflags & 0x20)) game->set_continue_scrn(currscr);
        if(wtype==wtEXIT || (wflags & 0x40)) game->set_continue_dmap(currdmap);
    }
    else if((DMaps[currdmap].type&dmfCONTINUE) || (currdmap==0 && q30_compat_rule(Q30_QR_DMAP_0_CONTINUE_BUG)))
    {
        if(dlevel)
        {
            int wrx,wry;
            
            if(get_bit(quest_rules,qr_NOARRIVALPOINT))
            {
                wrx=tmpscr->warpreturnx[0];
                wry=tmpscr->warpreturny[0];
            }
            else
            {
                wrx=tmpscr->warparrivalx;
                wry=tmpscr->warparrivaly;
            }
            
            if((wtype == wtEXIT)
                    || (((wtype == wtSCROLL) && !intradmap) && ((wrx>0 || wry>0)||(get_bit(quest_rules,qr_WARPSIGNOREARRIVALPOINT)))))
            {
                if(!(wtype==wtSCROLL)||!(get_bit(quest_rules,qr_NOSCROLLCONTINUE)))
                {
                    game->set_continue_scrn(homescr);
                    //Z_message("continue_scrn = %02X e/e\n",game->get_continue_scrn());
                }
                else if(currdmap != game->get_continue_dmap())
                {
                    game->set_continue_scrn(DMaps[currdmap].cont + DMaps[currdmap].xoff);
                }
            }
            else
            {
                if(currdmap != game->get_continue_dmap())
                {
                    game->set_continue_scrn(DMaps[currdmap].cont + DMaps[currdmap].xoff);
                    //Z_message("continue_scrn = %02X dlevel\n",game->get_continue_scrn());
                }
            }
        }
        else
        {
            game->set_continue_scrn(DMaps[currdmap].cont + DMaps[currdmap].xoff);
            //Z_message("continue_scrn = %02X\n !dlevel\n",game->get_continue_scrn());
        }
        
        game->set_continue_dmap(currdmap);
        lastentrance_dmap = currdmap;
        lastentrance = game->get_continue_scrn();
        //Z_message("continue_map = %d\n",game->get_continue_dmap());
    }
    
    if(tmpscr->flags4&fAUTOSAVE)
    {
        save_game(true,0);
    }
    
    if(tmpscr->flags6&fCONTINUEHERE)
    {
        lastentrance_dmap = currdmap;
        lastentrance = homescr;
    }
    
    update_subscreens();
    verifyBothWeapons();
    
    if(wtype==wtCAVE)
    {
        if(DMaps[currdmap].flags&dmfGUYCAVES)
            Z_eventlog("Entered %s containing %s.\n",DMaps[currdmap].flags&dmfCAVES ? "Cave" : "Item Cellar",
                       roomtype_string[tmpscr[1].room]);
        else
            Z_eventlog("Entered %s.",DMaps[currdmap].flags&dmfCAVES ? "Cave" : "Item Cellar");
    }
    else Z_eventlog("Warped to DMap %d: %s, screen %d, via %s.\n", currdmap, DMaps[currdmap].name,currscr,
                        wtype==wtPASS ? "Passageway" :
                        wtype==wtEXIT ? "Entrance/Exit" :
                        wtype==wtSCROLL ? "Scrolling Warp" :
                        wtype==wtWHISTLE ? "Whistle Warp" :
                        "Insta-Warp");
                        
    eventlog_mapflags();
    q30_try_sv_ladder();        // (2.55/3.0: onto a sideview ladder he came in at)
    q30_warp_dmap_scripts(wflags);
    q30_no_stepforward = false;
    
    // 2.55/3.0: upstream's dowarp ends with GAMEFLAG_RESET_GAME_LOOP unless qr_SCROLLWARP_NO_RESET_FRAME
    // (on before compat rules 44), as the scroll's end does: the game loop starts the next frame at once
    if(q30_active() && !q30_compat_rule(412))
        q30_reset_game_frame = true;
        
    return true;
}

void LinkClass::exitcave()
{
    stop_sfx(WAV_ER);
    currscr=homescr;
    loadscr(0,currdmap,currscr,255,false);                                   // bogus direction
    x = tmpscr->warpreturnx[0];
    y = tmpscr->warpreturny[0];
    
    if(didpit)
    {
        didpit=false;
        x=pitx;
        y=pity;
    }
    
    if(x+y == 0)
        x = y = 80;
        
    int type1 = combobuf[MAPCOMBO(x,y-16)].type;
    int type2 = combobuf[MAPCOMBO(x,y)].type;
    int type3 = combobuf[MAPCOMBO(x,y+16)].type;
    bool b = COOLSCROLL &&
             ((type1==cCAVE) || (type1>=cCAVEB && type1<=cCAVED) ||
              (type2==cCAVE) || (type2>=cCAVEB && type2<=cCAVED) ||
              (type3==cCAVE2) || (type3>=cCAVE2B && type3<=cCAVE2D) ||
              (type2==cCAVE2) || (type2>=cCAVE2B && type2<=cCAVE2D));
    ALLOFF();
    blackscr(30,b?false:true);
    ringcolor(false);
    loadlvlpal(DMaps[currdmap].color);
    lighting(false, true);
    music_stop();
    kill_sfx();
    putscr(scrollbuf,0,0,tmpscr);
    putscrdoors(scrollbuf,0,0,tmpscr);
    
    if((type1==cCAVE)||(type1>=cCAVEB && type1<=cCAVED) || (type2==cCAVE)||(type2>=cCAVEB && type2<=cCAVED))
    {
        walkup(COOLSCROLL);
    }
    else if((type3==cCAVE2)||(type3>=cCAVE2B && type3<=cCAVE2D) || (type2==cCAVE2)||(type2>=cCAVE2B && type2<=cCAVE2D))
    {
        walkdown2(COOLSCROLL);
    }
    
    show_subscreen_life=true;
    show_subscreen_numbers=true;
    playLevelMusic();
    currcset=DMaps[currdmap].color;
    dointro();
    newscr_clk=frame;
    activated_timed_warp=false;
    dir=down;
    setEntryPoints(x,y);
    eat_buttons();
    didstuff=0;
    map_bkgsfx(true);
    loadside=dir^1;
}


void LinkClass::stepforward(int steps, bool adjust)
{
    if(q30_active() && q30_hero_nostep)      // (Hero->NoStepForward)
        return;

    if(q30_no_stepforward)      // (a WarpEx with "no step forward")
    {
        q30_no_stepforward = false;
        return;
    }

    // 2.55/3.0: upstream's stepforward. Under qr_NEW_HERO_MOVEMENT or qr_NEW_HERO_MOVEMENT2
    // (upstream's NEW_MOVEMENT) each step counts 1.5 pixels, and under qr_NEW_HERO_MOVEMENT
    // Link walks exactly 1.5 a frame (moveOld2's forced rate); otherwise he takes 2.53's steps
    // (moveOld). Neither reads the combos' speed modifiers. He starts and ends on a whole pixel.
    if(q30_active())
    {
        const bool newmove = q30_new_hero_movement();
        const bool forced = q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT);
        int tx=x, ty=y;
        double s=0;
        z3step=2;
        int sh=shiftdir;
        shiftdir=-1;
        
        for(int i=steps; i>0; --i)
        {
            int tstep=0;
            
            if(newmove)
            {
                s+=1.5;
                continue;
            }
            else if(diagonalMovement)
            {
                tstep=z3step;
                z3step=(z3step%2)+1;
            }
            else
            {
                tstep=lsteps[((dir<left)?ty:tx)&7];
                
                if(dir==up) ty-=tstep;
                else if(dir==down) ty+=tstep;
                else if(dir==left) tx-=tstep;
                else if(dir==right) tx+=tstep;
            }
            
            s+=tstep;
        }
        
        z3step=2;
        x=int(x);
        y=int(y);
        
        while(s>=0)
        {
            bool nudge=false;   // a pixel onto the grid instead of a step
            
            if((dir<left?int(x)&7:int(y)&7)&&adjust)
            {
                const int tdir=dir<left?(int(x)&8?left:right):(int(y)&8?down:up);
                walkable=false;
                
                if(diagonalMovement && !newmove)
                    shiftdir=tdir;
                else
                {
                    nudge=true;
                    x+=(tdir==left)?-1:(tdir==right)?1:0;
                    y+=(tdir==up)?-1:(tdir==down)?1:0;
                }
            }
            else
            {
                s-=newmove?1.5:diagonalMovement?z3step:lsteps[int(dir<left?y:x)&7];
                
                if(diagonalMovement)
                    walkable=true;
            }
            
            if(!nudge && !forced)
                move(dir);
            else if(!nudge && !inlikelike)
            {
                // moveOld2's forced rate: 1.5 pixels the way Link faces
                if(action != swimming)
                {
                    linkstep();
                    
                    if(charging==0 && spins==0 && q30_hz()==0 && !(isSideview() && !ON_SIDEPLATFORM))
                        action = walking;
                        
                    if(++link_count > (16*link_animation_speed))
                        link_count=0;
                }
                else if(!(frame & 1))
                    linkstep();
                    
                if(charging==0 || attack!=wHammer)
                    sprite::move(fix(dir==left?-1.5:dir==right?1.5:0.0), fix(dir==up?-1.5:dir==down?1.5:0.0));

                // moveOld2 ends every step with hero_newstep (_diag) = the full step, so after
                // a step-in Link's first free step is a full one, not a new game's first 1.5
                q30_hero_newstep = q30_hero_newstep_diag = (q30_steprate + q30_step_boost) / 100.0;
            }
            
            if(diagonalMovement)
                shiftdir=-1;
                
            if(s<0)
            {
                // as 2.53's below: entering the screen, or leaving it. Upstream tests Link's
                // position in region pixels, so in a scrolling region "leaving" means the region's
                // edges (q30_region_origin_x/y: 0 outside one)
                const int rx = q30_region_origin_x(), ry = q30_region_origin_y();

                switch(dir)
                {
                case up: if(y+ry<8) y+=s; else y-=s; break;
                case down: if(y+ry>152) y-=s; else y+=s; break;
                case left: if(x+rx<8) x+=s; else x-=s; break;
                case right: if(x+rx>=232) x-=s; else x+=s; break;
                }
            }
            
            draw_screen(tmpscr);
            advanceframe(true);
            
            if(Quit)
                return;
        }
        
        x=int(x);
        y=int(y);
        setEntryPoints(x,y);
        draw_screen(tmpscr);
        eat_buttons();
        shiftdir=sh;
        return;
    }
    
    int tx=x;           //temp x
    int ty=y;           //temp y
    int tstep=0;        //temp single step distance
    int s=0;            //calculated step distance for all steps
    z3step=2;
    int sh=shiftdir;
    shiftdir=-1;
    
    for(int i=steps; i>0; --i)
    {
        if(diagonalMovement)
        {
            tstep=z3step;
            z3step=(z3step%2)+1;
        }
        else
        {
            tstep=lsteps[int((dir<left)?ty:tx)&7];
            
            switch(dir)
            {
            case up:
                ty-=tstep;
                break;
                
            case down:
                ty+=tstep;
                break;
                
            case left:
                tx-=tstep;
                break;
                
            case right:
                tx+=tstep;
                break;
            }
        }
        
        s+=tstep;
    }
    
    z3step=2;
    
    while(s>=0)
    {
        if(diagonalMovement)
        {
            if((dir<left?int(x)&7:int(y)&7)&&adjust==true)
            {
                walkable=false;
                shiftdir=dir<left?(int(x)&8?left:right):(int(y)&8?down:up);
            }
            else
            {
                s-=z3step;
                walkable=true;
            }
            
            move(dir);
            shiftdir=-1;
        }
        else
        {
            if(dir<left)
            {
                s-=lsteps[int(y)&7];
            }
            else
            {
                s-=lsteps[int(x)&7];
            }
            
            move(dir);
        }
        
        if(s<0)
        {
            // Not quite sure how this is actually supposed to work.
            // There have to be two cases for each direction or Link
            // either walks too far onto the screen or may get stuck
            // going through walk-through walls.
            switch(dir)
            {
            case up:
                if(y<8) // Leaving the screen
                    y+=s;
                else // Entering the screen
                    y-=s;
                    
                break;
                
            case down:
                if(y>152)
                    y-=s;
                else
                    y+=s;
                    
                break;
                
            case left:
                if(x<8)
                    x+=s;
                else
                    x-=s;
                    
                break;
                
            case right:
                if(x>=232)
                    x-=s;
                else
                    x+=s;
                    
                break;
            }
        }
        
        draw_screen(tmpscr);
        advanceframe(true);
        
        if(Quit)
            return;
    }
    
    setEntryPoints(x,y);
    draw_screen(tmpscr);
    eat_buttons();
    shiftdir=sh;
}

void LinkClass::walkdown(bool opening) //entering cave
{
    if(opening)
    {
        close_black_opening(x+8, y+8+playing_field_offset, false);
    }
    
    hclk=0;
    stop_item_sfx(itype_brang);
    sfx(WAV_STAIRS,pan(int(x)));
    clk=0;
    //  int cmby=(int(y)&0xF0)+16;
    // Fix Link's position to the grid
    y=int(y)&0xF0;
    action=climbcoverbottom;
    attack=wNone;
    attackid=-1;
    reset_swordcharge();
    climb_cover_x=int(x)&0xF0;
    climb_cover_y=(int(y)&0xF0)+16;
    
    guys.clear();
    chainlinks.clear();
    Lwpns.clear();
    Ewpns.clear();
    items.clear();
    
    for(int i=0; i<64; i++)
    {
        linkstep();
        
        if(zinit.linkanimationstyle==las_zelda3 || zinit.linkanimationstyle==las_zelda3slow)
            link_count=(link_count+1)%16;
            
        if((i&3)==3)
            ++y;
            
        draw_screen(tmpscr);
        advanceframe(true);
        
        if(Quit)
            break;
    }
    
    action=none;
}

void LinkClass::walkdown2(bool opening) //exiting cave 2
{
    int type = combobuf[MAPCOMBO(x,y)].type;
    
    if((type==cCAVE2)||(type>=cCAVE2B && type<=cCAVE2D))
        y-=16;
        
    dir=down;
    // Fix Link's position to the grid
    y=int(y)&0xF0;
    z=fall=0;
    fakez=fakefall=0;
    
    if(opening)
    {
        open_black_opening(x+8, y+8+playing_field_offset+16, false);
    }
    
    hclk=0;
    stop_item_sfx(itype_brang);
    sfx(WAV_STAIRS,pan(int(x)));
    clk=0;
    //  int cmby=int(y)&0xF0;
    action=climbcovertop;
    attack=wNone;
    attackid=-1;
    reset_swordcharge();
    climb_cover_x=int(x)&0xF0;
    climb_cover_y=int(y)&0xF0;
    
    guys.clear();
    chainlinks.clear();
    Lwpns.clear();
    Ewpns.clear();
    items.clear();
    
    for(int i=0; i<64; i++)
    {
        linkstep();
        
        if(zinit.linkanimationstyle==las_zelda3 || zinit.linkanimationstyle==las_zelda3slow)
            link_count=(link_count+1)%16;
            
        if((i&3)==3)
            ++y;
            
        draw_screen(tmpscr);
        advanceframe(true);
        
        if(Quit)
            break;
    }
    
    action=none;
}

void LinkClass::walkup(bool opening) //exiting cave
{
    int type = combobuf[MAPCOMBO(x,y)].type;
    
    if((type==cCAVE)||(type>=cCAVEB && type<=cCAVED))
        y+=16;
        
    // Fix Link's position to the grid
    y=int(y)&0xF0;
    z=fall=0;
    fakez=fakefall=0;
    
    if(opening)
    {
        open_black_opening(x+8, y+8+playing_field_offset-16, false);
    }
    
    hclk=0;
    stop_item_sfx(itype_brang);
    sfx(WAV_STAIRS,pan(int(x)));
    dir=down;
    clk=0;
    //  int cmby=int(y)&0xF0;
    action=climbcoverbottom;
    attack=wNone;
    attackid=-1;
    reset_swordcharge();
    climb_cover_x=int(x)&0xF0;
    climb_cover_y=int(y)&0xF0;
    
    guys.clear();
    chainlinks.clear();
    Lwpns.clear();
    Ewpns.clear();
    items.clear();
    
    for(int i=0; i<64; i++)
    {
        linkstep();
        
        if(zinit.linkanimationstyle==las_zelda3 || zinit.linkanimationstyle==las_zelda3slow)
            link_count=(link_count+1)%16;
            
        if((i&3)==0)
            --y;
            
        draw_screen(tmpscr);
        advanceframe(true);
        
        if(Quit)
            break;
    }
    
    map_bkgsfx(true);
    loadside=dir^1;
    action=none;
}

void LinkClass::walkup2(bool opening) //entering cave2
{
    if(opening)
    {
        close_black_opening(x+8, y+8+playing_field_offset, false);
    }
    
    hclk=0;
    stop_item_sfx(itype_brang);
    sfx(WAV_STAIRS,pan(int(x)));
    dir=up;
    clk=0;
    //  int cmby=int(y)&0xF0;
    action=climbcovertop;
    attack=wNone;
    attackid=-1;
    reset_swordcharge();
    climb_cover_x=int(x)&0xF0;
    climb_cover_y=(int(y)&0xF0)-16;
    
    guys.clear();
    chainlinks.clear();
    Lwpns.clear();
    Ewpns.clear();
    items.clear();
    
    for(int i=0; i<64; i++)
    {
        linkstep();
        
        if(zinit.linkanimationstyle==las_zelda3 || zinit.linkanimationstyle==las_zelda3slow)
            link_count=(link_count+1)%16;
            
        if((i&3)==0)
            --y;
            
        draw_screen(tmpscr);
        advanceframe(true);
        
        if(Quit)
            break;
    }
    
    map_bkgsfx(true);
    loadside=dir^1;
    action=none;
}

void LinkClass::stepout() // Step out of item cellars and passageways
{
    int sc = specialcave; // This gets erased by ALLOFF()
    ALLOFF();
    stop_sfx(WAV_ER);
    map_bkgsfx(false);
    kill_enemy_sfx();
    draw_screen(tmpscr,false);
    fade(sc>=GUYCAVE?10:11,true,false);
    blackscr(30,true);
    ringcolor(false);
    
    if(sc==PASSAGEWAY && abs(x-warpx)>16) // How did Link leave the passageway?
    {
        currdmap=stepoutdmap;
        currmap=DMaps[currdmap].map;
        dlevel=DMaps[currdmap].level;
        
        //we might have just left a passage, so be sure to update the CSet record -DD
        currcset=DMaps[currdmap].color;
        
        init_dmap();
        homescr=stepoutscr;
    }
    
    currscr=homescr;
    loadscr(0,currdmap,currscr,255,false);                                   // bogus direction
    draw_screen(tmpscr,false);
    
    if((tmpscr->flags&fDARK) == 0 || q30_new_darkroom())   // (2.55/3.0: lit with qr_NEW_DARKROOM)
    {
        darkroom = naturaldark = false;
        fade(DMaps[currdmap].color,true,true);
    }
    else
    {
        darkroom = naturaldark = true;
        
        if(get_bit(quest_rules,qr_FADE))
        {
            interpolatedfade();
        }
        else
        {
            loadfadepal((DMaps[currdmap].color)*pdLEVEL+poFADE3);
        }
    }
    
    x = tmpscr->warpreturnx[stepoutwr];
    y = tmpscr->warpreturny[stepoutwr];
    
    if(didpit)
    {
        didpit=false;
        x=pitx;
        y=pity;
    }
    
    if(x+y == 0)
        x = y = 80;
        
    dir=down;
    
    setEntryPoints(x,y);
    
    // Let's use the 'exit cave' animation if we entered this cellar via a cave combo.
    int type = combobuf[MAPCOMBO(tmpscr->warpreturnx[stepoutwr],tmpscr->warpreturny[stepoutwr])].type;
    
    if((type==cCAVE)||(type>=cCAVEB && type<=cCAVED))
    {
        walkup(false);
    }
    else if((type==cCAVE2)||(type>=cCAVE2B && type<=cCAVE2D))
    {
        walkdown2(false);
    }
    
    newscr_clk=frame;
    activated_timed_warp=false;
    didstuff=0;
    eat_buttons();
    markBmap(-1);
    map_bkgsfx(true);
    
    if(get_bit(quest_rules, qr_CAVEEXITNOSTOPMUSIC) == 0)
    {
        music_stop();
        playLevelMusic();
    }
    else if(q30_quest_rule(240))    // the cave had its own music
        playLevelMusic();
    
    loadside=dir^1;
}

bool LinkClass::nextcombo_wf(int d2)
{
    if(toogam || action!=swimming || hopclk==0)
        return false;
        
    // assumes Link is about to scroll screens
    
    int ns = nextscr(d2);
    
    if(ns==0xFFFF)
        return false;
        
    // want actual screen index, not game->maps[] index
    ns = (ns&127) + (ns>>7)*MAPSCRS;
    
    int cx = x;
    int cy = y;
    
    switch(d2)
    {
    case up:
        cy=160;
        break;
        
    case down:
        cy=0;
        break;
        
    case left:
        cx=240;
        break;
        
    case right:
        cx=0;
        break;
    }
    
    // check lower half of combo
    cy += 8;
    
    next_screen_xy(cx, cy, d2);

    // from MAPCOMBO()
    int cmb = (cy&0xF0)+(cx>>4);
    
    if(cmb>175 || (cmb<0 && q30_active()))
        return true;
        
    newcombo c = combobuf[TheMaps[ns].data[cmb]];
    bool dried = iswater_type(c.type) && DRIEDLAKE;
    bool swim = iswater_type(c.type) && (current_item(itype_flippers)) && !dried;
    int b=1;
    
    if(cx&8) b<<=2;
    
    if(cy&8) b<<=1;
    
    if((c.walk&b) && !dried && !swim)
        return true;
        
    // next block (i.e. cnt==2)
    if(!(cx&8))
    {
        b<<=2;
    }
    else
    {
        // there is no combo after the last one (2.55.18 / 3.0 ad25219)
        if(cmb == 175 && q30_active())
            return false;

        c = combobuf[TheMaps[ns].data[++cmb]];
        dried = iswater_type(c.type) && DRIEDLAKE;
        swim = iswater_type(c.type) && (current_item(itype_flippers)) && !dried;
        b=1;
        
        if(cy&8)
        {
            b<<=1;
        }
    }
    
    return (c.walk&b) ? !dried && !swim : false;
}

bool LinkClass::nextcombo_solid(int d2)
{
    if(toogam || currscr>=128)
        return false;
        
    // assumes Link is about to scroll screens
    
    int ns = nextscr(d2);
    
    if(ns==0xFFFF)
        return false;
        
    // want actual screen index, not game->maps[] index
    ns = (ns&127) + (ns>>7)*MAPSCRS;
    
    int cx = x;
    int cy = y;
    
    switch(d2)
    {
    case up:
        cy=160;
        break;
        
    case down:
        cy=0;
        break;
        
    case left:
        cx=240;
        break;
        
    case right:
        cx=0;
        break;
    }
    
    if(d2==up) cy += 8;
    
    if(d2==left||d2==right) cy+=bigHitbox?0:8;
    
    // qr_SMARTER_SMART_SCROLL: look at Link's whole width and at layers 1 and 2, so he
    // can't be scrolled onto something solid.
    if(q30_quest_rule(Q30_QR_SMARTER_SMART_SCROLL))
    {
        int initcx = cx, initcy = cy;
        int imax = (bigHitbox && !(d2==up || d2==down)) ? ((initcy&7) ? 2 : 1) : ((initcy&7) ? 1 : 0);
        int kmax = (initcx&7) ? 2 : 1;

        for(int i=0; i<=imax; cy+=(cy%2)?7:8, i++)
        {
            cx = initcx;

            for(int k=0; k<=kmax && cx<256; cx+=(cx%2)?7:8, k++)
            {
                int cmb = (cy&0xF0)+(cx>>4);

                if(cmb>175)
                    return true;

                newcombo const &c = combobuf[TheMaps[ns].data[cmb]];
                int b=1;

                if(cx&8) b<<=2;

                if(cy&8) b<<=1;

                int walk = c.walk&0xF;

                for(int m=0; m<2; m++)
                {
                    int lm = TheMaps[ns].layermap[m];

                    if(lm<=0)
                        continue;

                    mapscr const &ls = TheMaps[(lm-1)*MAPSCRS + TheMaps[ns].layerscreen[m]];

                    if(ls.data.empty())
                        continue;

                    int lc = ls.data[cmb];
                    const Q30Combo *qc = q30_combo(lc);

                    if(qc && qc->type==Q30C_BRIDGE)
                    {
                        int eff = (qc->walk&0xF0)>>4, solid = qc->walk&0xF;
                        walk = ((solid|walk)&~eff)|(solid&eff);
                    }
                    else
                        walk |= combobuf[lc].walk&0xF;
                }

                bool dried = iswater_type(c.type) && DRIEDLAKE;
                bool swim = iswater_type(c.type) && (current_item(itype_flippers) || action==rafting) && !dried;

                if((walk&b) && !dried && !swim)
                    return true;
            }
        }

        return false;
    }

    // from MAPCOMBO()
    
    for(int i=0; i<=((bigHitbox&&!(d2==up||d2==down))?((cy&7)?2:1):((cy&7)?1:0)); cy+=8,i++)
    {
        int cmb = (cy&0xF0)+(cx>>4);
        
        if(cmb>175)
        {
            return true;
        }
        
        newcombo c = combobuf[TheMaps[ns].data[cmb]];
        bool dried = iswater_type(c.type) && DRIEDLAKE;
        bool swim = iswater_type(c.type) && (current_item(itype_flippers) || action==rafting) && !dried;
        int b=1;
        
        if(cx&8) b<<=2;
        
        if(cy&8) b<<=1;
        
        if((c.walk&b) && !dried && !swim)
        {
            return true;
        }
        
#if 0
        
        // next block (i.e. cnt==2)
        if(!(cx&8))
        {
            b<<=2;
        }
        else
        {
            c = combobuf[TheMaps[ns].data[++cmb]];
            dried = iswater_type(c.type) && DRIEDLAKE;
            swim = iswater_type(c.type) && (current_item(itype_flippers));
            b=1;
            
            if(cy&8)
            {
                b<<=1;
            }
        }
        
        if((c.walk&b) && !dried && !swim)
        {
            return true;
        }
        
        cx+=8;
        
        if(cx&7)
        {
            if(!(cx&8))
            {
                b<<=2;
            }
            else
            {
                c = combobuf[TheMaps[ns].data[++cmb]];
                dried = iswater_type(c.type) && DRIEDLAKE;
                swim = iswater_type(c.type) && (current_item(itype_flippers) || action==rafting);
                b=1;
                
                if(cy&8)
                {
                    b<<=1;
                }
            }
            
            if((c.walk&b) && !dried && !swim)
                return true;
        }
        
#endif
    }
    
    return false;
}

// 2.55/3.0 quests (upstream's check_prescroll, 7f5820d59 and e778e4e4b): past the edge of the
// screen (or of its scrolling region) over water he would drown in or a pit he would fall into,
// Link drowns or falls at the edge instead of scrolling; he stays put at the edge. Quests before
// the fix keep the scroll (qr_BROKEN_SCROLL_INSTEAD_OF_DROWN_FALL: 3.0 quests before compat rule
// 81, 2.55 quests before 2.55.10, as upstream's readrules).
bool LinkClass::q30_check_prescroll()
{
    if(!q30_active() || action == inwind || toogam)
        return true;

    extern dword q255_compat_rule_version;
    const int *v = q255_header_version;
    const bool before_255_10 = v[0] < 2 || (v[0] == 2 && (v[1] < 55 || (v[1] == 55 && v[2] < 10)));

    if(q30_quest_rule(452) || (v[0] >= 3 ? q255_compat_rule_version < 81 : before_255_10))
        return true;

    int l, t, r, b;
    q30_region_bounds(&l, &t, &r, &b);

    if(x <= fix(r - 16) && x >= fix(l) && y <= fix(b - 16) && y >= fix(t))
        return true;

    const fix tx = x, ty = y, tz = z;

    if(x < fix(l)) x = fix(l);
    else if(x > fix(r - 16)) x = fix(r - 16);

    if(y < fix(t)) y = fix(t);
    else if(y > fix(b - 16)) y = fix(b - 16);

    // (the gate Link's drowning has: water can't drown him without these)
    const bool can_drown = get_bit(quest_rules, qr_DROWN) || q30_can_side_swim();

    if((can_drown && q30_drown_water(true)) || drownclk)
        return false;

    if(q30_pit_slide() || q30_pit_falling())
        return false;

    x = tx;
    y = ty;
    z = tz;
    return true;
}

// ---- 2.55/3.0: mazes with options (upstream's maze_state) ------------------------------------
// A maze screen that is loopy (flags10 0x02: his way out of it but by the exit is in again at the
// other side, with no scroll), can get him lost (0x01: once he has gone some other way, the exit
// only finds the way back), has a transition wipe, or is in a scrolling region. The maze goes on
// from when its screen loads, or he steps onto it in a region, until he is out; other mazes stay
// with scrollscr.
struct Q30Maze
{
    bool active, lost, can_get_lost, loopy;
    int wipe;               // 1 and up: openscreen's shape + 1
    int last_x, last_y;     // where he last tried an edge: the next try is 16 pixels off, or after he was inside
    int enter_dir;          // the side he came in from, inside a region; -1 none
};

static Q30Maze q30_maze = { false, false, false, false, 0, 0, 0, -1 };
static int q30_maze_solved = 0;     // the screen of this region whose path he has walked
static int q30_maze_from = -1;      // the screen he was on before this one, inside a region

int q30_screen_maze_wipe(int index);        // q30_scripts_data.h

static bool q30_advanced_maze(const mapscr *scr)
{
    return q30_active() && ((scr->flags10 & 3) || q30_region_on() || q30_screen_maze_wipe(currmap*MAPSCRS+currscr));
}

static int q30_screen_towards(int scr, int dir)
{
    return dir==up ? scr-16 : dir==down ? scr+16 : dir==left ? scr-1 : dir==right ? scr+1 : scr;
}

// (ALLOFF ends a maze, as upstream's)
void q30_maze_stop()
{
    q30_maze.active = false;
}

bool q30_maze_active()
{
    return q30_maze.active;
}

// Whether a region shows the loopy maze again in place of its screen (sdx, sdy) screens from it:
// all around it but past the exit, and past the side he came in from, until he is lost
bool q30_maze_repeats(int sdx, int sdy)
{
    if(!q30_maze.active || !q30_maze.loopy)
        return false;

    if(q30_maze.lost)
        return true;

    const int h = sdx==1 ? right : sdx==-1 ? left : -1, v = sdy==1 ? down : sdy==-1 ? up : -1;
    const int exitdir = tmpscr->exitdir, from = q30_maze.enter_dir;
    return h!=exitdir && v!=exitdir && (from<0 || (h!=from && v!=from));
}

void LinkClass::q30_maze_begin()
{
    if(!q30_active() || q30_maze.active || !(tmpscr->flags&fMAZE) || currscr==q30_maze_solved || !q30_advanced_maze(tmpscr))
        return;

    q30_maze.active = true;
    q30_maze.lost = false;
    q30_maze.can_get_lost = (tmpscr->flags10&1)!=0;
    q30_maze.loopy = (tmpscr->flags10&2)!=0;
    q30_maze.wipe = q30_screen_maze_wipe(currmap*MAPSCRS+currscr);
    q30_maze.last_x = q30_ss_int(double(x));
    q30_maze.last_y = q30_ss_int(double(y));
    q30_maze.enter_dir = -1;

    if(q30_maze.loopy && q30_region_on() && q30_maze_from>=0)
        for(int d=0; d<4; d++)
            if(q30_screen_towards(currscr, d)==q30_maze_from)
                q30_maze.enter_dir = d;
}

// A screen has loaded (not a step inside a region)
void LinkClass::q30_maze_screen_loaded()
{
    q30_maze_solved = 0;
    q30_maze_from = -1;
    q30_maze_begin();
}

void LinkClass::q30_maze_inside()
{
    if(x<0) x = 0;
    else if(x>240) x = 240;

    if(y<0) y = 0;
    else if(y>160) y = 160;
}

// What the maze does with Link at its edges (upstream's checkscroll); true: that is all for now
bool LinkClass::q30_maze_check()
{
    if(action==inwind && whirlwind==0)      // the whistle's wind takes him out of here (checkscroll's warp)
        return false;

    q30_maze_begin();

    if(!q30_maze.active)
        return false;

    if(action==inwind)
    {
        q30_maze.active = false;
        return true;
    }

    Q30Maze &m = q30_maze;
    const int x0 = q30_ss_int(double(x)), y0 = q30_ss_int(double(y)), exitdir = tmpscr->exitdir;

    if(!m.lost)
    {
        // (inside a region: his next frame goes on to that screen)
        const int on = q30_region_screen_at(x0, y0);

        if(on==q30_screen_towards(currscr, exitdir) || (m.enter_dir>=0 && on==q30_maze_from))
        {
            m.active = false;
            return true;
        }
    }

    const int advance = y0<0 ? up : y0>160 ? down : x0<0 ? left : x0>240 ? right : -1;

    if(advance<0)
        m.last_x = m.last_y = -10000;
    else
    {
        const bool again = abs(m.last_x-x0)>=16 || abs(m.last_y-y0)>=16;
        const fix tx = x, ty = y;

        if(again)
        {
            m.last_x = x0;
            m.last_y = y0;
            q30_maze_inside();      // (a warp, like a scroll, starts from inside the screen here)

            if(maze_enabled_sizewarp(advance))
            {
                m.active = false;
                return true;
            }

            x = tx;
            y = ty;
        }

        if(!m.lost && (lastdir[3]==exitdir || lastdir[3]==m.enter_dir))
        {
            // the way out: the edge below, as on any screen
        }
        else if(again && q30_maze_path_done())
        {
            const int here = currscr, dest = q30_screen_towards(here, advance);
            m.last_x = x0;
            m.last_y = y0;
            m.enter_dir = -1;

            sfx(tmpscr->secretsfx);

            if(q30_region_has_neighbour(advance))
                q30_maze_solved = here;
            else if(advance==up ? here>=16 : advance==down ? here<112 : advance==left ? (here&15)>0 : (here&15)<15)
            {
                q30_maze_inside();
                scrollscr(advance, dest);
            }

            m.active = false;
        }
        else if(again && m.loopy)
        {
            if(m.wipe)
                closescreen(m.wipe-1);

            // in again at the other side, inside the screen or the region
            const int ox = q30_region_offset_x(), oy = q30_region_offset_y();

            if(advance==left || advance==right)
            {
                x += advance==left ? 256 : -256;

                if(x<-ox) x = -ox;
                else if(x>q30_region_width()-ox-16) x = q30_region_width()-ox-16;
            }
            else
            {
                y += advance==up ? 176 : -176;

                if(y<-oy) y = -oy;
                else if(y>q30_region_height()-oy-16) y = q30_region_height()-oy-16;
            }

            m.last_x = q30_ss_int(double(x));
            m.last_y = q30_ss_int(double(y));
            m.enter_dir = -1;

            if(m.can_get_lost)
                m.lost = advance!=exitdir;

            if(m.wipe)
                openscreen(m.wipe-1);
        }
        else if(!m.loopy)
        {
            if(m.wipe)
                closescreen(m.wipe-1);

            // the screen starts over, and he is in at the other side
            q30_trig_screen_unload();
            loadscr(0,currdmap,currscr,-1,false);
            const Q30Maze keep = m;
            ALLOFF();
            m = keep;
            putscr(scrollbuf,0,0,tmpscr);
            putscrdoors(scrollbuf,0,0,tmpscr);

            if(advance==left) x = 240;
            else if(advance==right) x = 0;
            else if(advance==up) y = 160;
            else y = 0;

            if(m.can_get_lost)
                m.lost = advance!=exitdir;

            if(m.wipe)
                openscreen(m.wipe-1);
        }
    }

    return m.active && (m.lost || advance!=exitdir);
}

// The secret path alone, whatever the exit (upstream's checkmaze_ignore_exit)
bool LinkClass::q30_maze_path_done()
{
    for(int i=0; i<4; i++)
        if(lastdir[i]!=tmpscr->path[i])
            return false;

    return true;
}

void LinkClass::checkscroll()
{
    //DO NOT scroll if Link is vibrating due to Farore's Wind effect -DD
    if(action == casting)
        return;
        
    if(!q30_check_prescroll())  // (2.55/3.0: he drowns or falls at the edge instead)
        return;

    // 2.55/3.0: the whistle's wind takes him away at the edge of the view, also inside a scrolling region
    if(q30_active() && action==inwind && whirlwind==0)
    {
        int vl, vt, vr, vb, out = -1;
        q30_region_view_bounds(&vl, &vt, &vr, &vb);

        if(x>vr-16)
        {
            x=vr-16;
            out=right;
        }
        else if(x<vl)
        {
            x=vl;
            out=left;
        }
        else if(y>vb-16)
        {
            y=vb-16;
            out=down;
        }
        else if(y<vt)
        {
            y=vt;
            out=up;
        }

        if(out<0)
            return;

        if(currscr>=128)
        {
            if(specialcave >= GUYCAVE)
                exitcave();
            else stepout();
        }
        else if(DMaps[currdmap].flags&dmfWHIRLWINDRET)
        {
            action=none;
            restart_level();
        }
        else dowarp(2,out);

        return;
    }

    if(q30_active() && q30_maze_check())    // (2.55/3.0: a maze with options)
        return;
    // 3.0 scrolling region: once Link's centre is past a border inside it, he goes on to that
    // screen with no scroll at the start of the next frame (animate; q30_regions.h); its other
    // borders scroll as usual
    if(q30_region_on())
    {
        int ndx, ndy;

        if(q30_region_crossed(int(x), int(y), &ndx, &ndy) >= 0)
            return;
    }
    
    if(toogam)
    {
        if(x<0 && (currscr&15)==0) x=0;
        
        if(y<0 && currscr<16) y=0;
        
        if(x>240 && (currscr&15)==15) x=240;
        
        if(y>160 && currscr>=112) y=160;
    }
    
    if(y<0 && !q30_region_has_neighbour(up))
    {
        bool doit=!(q30_quest_rule(Q30_QR_NO_SCROLL_WHILE_IN_AIR) && (q30_hz()>0 || stomping)) && !q30_lift_no_scroll();
        y=0;
        
        if(nextcombo_wf(up))
            doit=false;
            
        if(get_bit(quest_rules, qr_SMARTSCREENSCROLL)&&(!(tmpscr->flags&fMAZE))&&action!=inwind &&action!=scrolling && !(tmpscr->flags2&wfUP))
        {
            if(nextcombo_solid(up))
                doit=false;
        }
        
        if(doit || action==inwind)
        {
            q30_finish_autowalk();      // (3.0: a scroll ends his walk)

            if(currscr>=128)
            {
                if(specialcave >= GUYCAVE)
                    exitcave();
                else stepout();
            }
            else if(action==inwind)
            {
                if(DMaps[currdmap].flags&dmfWHIRLWINDRET)
                {
                    action=none;
                    restart_level();
                }
                else
                {
                    dowarp(2,up);
                }
            }
            else if(tmpscr->flags2&wfUP && (!(tmpscr->flags8&fMAZEvSIDEWARP) || checkmaze(tmpscr,false)))
            {
                sdir=up;
                dowarp(1,(tmpscr->sidewarpindex)&3);
            }
            else if(!edge_of_dmap(up))
            {
                scrollscr(up);
                
                if(tmpscr->flags4&fAUTOSAVE)
                {
                    save_game(true,0);
                }
                
                if(tmpscr->flags6&fCONTINUEHERE)
                {
                    lastentrance_dmap = currdmap;
                    lastentrance = homescr;
                }
            }
        }
    }
    
    if(y>160 && !q30_region_has_neighbour(down))
    {
        bool doit=!(q30_quest_rule(Q30_QR_NO_SCROLL_WHILE_IN_AIR) && (q30_hz()>0 || stomping)) && !q30_lift_no_scroll();
        y=160;
        
        if(nextcombo_wf(down))
            doit=false;
            
        if(get_bit(quest_rules, qr_SMARTSCREENSCROLL)&&(!(tmpscr->flags&fMAZE))&&action!=inwind &&action!=scrolling &&!(tmpscr->flags2&wfDOWN))
        {
            if(nextcombo_solid(down))
                doit=false;
        }
        
        if(doit || action==inwind)
        {
            q30_finish_autowalk();      // (3.0: a scroll ends his walk)

            if(currscr>=128)
            {
                if(specialcave >= GUYCAVE)
                    exitcave();
                else stepout();
            }
            else if(action==inwind)
            {
                if(DMaps[currdmap].flags&dmfWHIRLWINDRET)
                {
                    action=none;
                    restart_level();
                }
                else
                {
                    dowarp(2,down);
                }
            }
            else if(tmpscr->flags2&wfDOWN && (!(tmpscr->flags8&fMAZEvSIDEWARP) || checkmaze(tmpscr,false)))
            {
                sdir=down;
                dowarp(1,(tmpscr->sidewarpindex>>2)&3);
            }
            else if(!edge_of_dmap(down))
            {
                scrollscr(down);
                
                if(tmpscr->flags4&fAUTOSAVE)
                {
                    save_game(true,0);
                }
                
                if(tmpscr->flags6&fCONTINUEHERE)
                {
                    lastentrance_dmap = currdmap;
                    lastentrance = homescr;
                }
            }
        }
    }
    
    if(x<0 && !q30_region_has_neighbour(left))
    {
        bool doit=!(q30_quest_rule(Q30_QR_NO_SCROLL_WHILE_IN_AIR) && (q30_hz()>0 || stomping)) && !q30_lift_no_scroll();
        x=0;
        
        if(nextcombo_wf(left))
            doit=false;
            
        if(get_bit(quest_rules, qr_SMARTSCREENSCROLL)&&(!(tmpscr->flags&fMAZE))&&action!=inwind &&action!=scrolling &&!(tmpscr->flags2&wfLEFT))
        {
            if(nextcombo_solid(left))
                doit=false;
        }
        
        if(doit || action==inwind)
        {
            q30_finish_autowalk();      // (3.0: a scroll ends his walk)

            // (2.53 and 2.55 go on to scroll the screen Link stepped out to; upstream 3.0's
            // do_scroll_direction stops after the cave's exit, for every quest)
            const bool q30_cave_exit = q30_active() && currscr>=128;
            
            if(currscr>=128)
            {
                if(specialcave >= GUYCAVE)
                    exitcave();
                else stepout();
            }
            
            if(q30_cave_exit)
            {
            }
            else if(action==inwind)
            {
                if(DMaps[currdmap].flags&dmfWHIRLWINDRET)
                {
                    action=none;
                    restart_level();
                }
                else
                {
                    dowarp(2,left);
                }
            }
            else if(tmpscr->flags2&wfLEFT && (!(tmpscr->flags8&fMAZEvSIDEWARP) || checkmaze(tmpscr,false)))
            {
                sdir=left;
                dowarp(1,(tmpscr->sidewarpindex>>4)&3);
            }
            else if(!edge_of_dmap(left))
            {
                scrollscr(left);
                
                if(tmpscr->flags4&fAUTOSAVE)
                {
                    save_game(true,0);
                }
                
                if(tmpscr->flags6&fCONTINUEHERE)
                {
                    lastentrance_dmap = currdmap;
                    lastentrance = homescr;
                }
            }
        }
    }
    
    if(x>240 && !q30_region_has_neighbour(right))
    {
        bool doit=!(q30_quest_rule(Q30_QR_NO_SCROLL_WHILE_IN_AIR) && (q30_hz()>0 || stomping)) && !q30_lift_no_scroll();
        x=240;
        
        if(nextcombo_wf(right))
            doit=false;
            
        if(get_bit(quest_rules, qr_SMARTSCREENSCROLL)&&(!(tmpscr->flags&fMAZE))&&action!=inwind &&action!=scrolling &&!(tmpscr->flags2&wfRIGHT))
        {
            if(nextcombo_solid(right))
                doit=false;
        }
        
        if(doit || action==inwind)
        {
            q30_finish_autowalk();      // (3.0: a scroll ends his walk)

            // (2.53 and 2.55 go on to scroll the screen Link stepped out to; upstream 3.0's
            // do_scroll_direction stops after the cave's exit, for every quest)
            const bool q30_cave_exit = q30_active() && currscr>=128;
            
            if(currscr>=128)
            {
                if(specialcave >= GUYCAVE)
                    exitcave();
                else stepout();
            }
            
            if(q30_cave_exit)
            {
            }
            else if(action==inwind)
            {
                if(DMaps[currdmap].flags&dmfWHIRLWINDRET)
                {
                    action=none;
                    restart_level();
                }
                else
                {
                    dowarp(2,right);
                }
            }
            else if(tmpscr->flags2&wfRIGHT && (!(tmpscr->flags8&fMAZEvSIDEWARP) || checkmaze(tmpscr,false)))
            {
                sdir=right;
                dowarp(1,(tmpscr->sidewarpindex>>6)&3);
            }
            else if(!edge_of_dmap(right))
            {
                scrollscr(right);
                
                if(tmpscr->flags4&fAUTOSAVE)
                {
                    save_game(true,0);
                }
                
                if(tmpscr->flags6&fCONTINUEHERE)
                {
                    lastentrance_dmap = currdmap;
                    lastentrance = homescr;
                }
            }
        }
    }
}

// assumes current direction is in lastdir[3]
// compares directions with scr->path and scr->exitdir
bool LinkClass::checkmaze(mapscr *scr, bool sound)
{
    if(!(scr->flags&fMAZE))
        return true;
        
    if(lastdir[3]==scr->exitdir)
        return true;
        
    for(int i=0; i<4; i++)
        if(lastdir[i]!=scr->path[i])
            return false;
            
    if(sound)
        sfx(scr->secretsfx);
        
    return true;
}

bool LinkClass::edge_of_dmap(int side)
{
    if(!q30_advanced_maze(tmpscr) && checkmaze(tmpscr,false)==false)
        return false;
        
    // needs fixin'
    // should check dmap style
    switch(side)
    {
    case up:
        return currscr<16;
        
    case down:
        return currscr>=112;
        
    case left:
        if((currscr&15)==0)
            return true;
            
        if((DMaps[currdmap].type&dmfTYPE)!=dmOVERW)
            //    if(dlevel)
            return (((currscr&15)-DMaps[currdmap].xoff)<=0);
            
        break;
        
    case right:
        if((currscr&15)==15)
            return true;
            
        if((DMaps[currdmap].type&dmfTYPE)!=dmOVERW)
            //    if(dlevel)
            return (((currscr&15)-DMaps[currdmap].xoff)>=7);
            
        break;
    }
    
    return false;
}

bool LinkClass::lookaheadraftflag(int d2)
{
    // Helper for scrollscr that gets next combo on next screen.
    // Can use destscr for scrolling warps,
    // but assumes currmap is correct.
    
    int cx = x;
    int cy = y + 8;
	
	bound(cx, 0, 240); //Fix crash during screen scroll when Link is moving too quickly through a corner - DarkDragon
	bound(cy, 0, 168); //Fix crash during screen scroll when Link is moving too quickly through a corner - DarkDragon
	//y+8 could be 168  //Attempt to fix a frash where scrolling through the lower-left corner could crassh ZC as reported by Lut. -Z
	//Applying this here, too. -Z
    
    switch(d2)
    {
    case up:
        cy=160;
        break;
        
    case down:
        cy=0;
        break;
        
    case left:
        cx=240;
        break;
        
    case right:
        cx=0;
        break;
    }
    
    int combo = (cy&0xF0)+(cx>>4);
    
    if(combo>175)
        return 0;
    return ( isRaftFlag(combobuf[tmpscr[0].data[combo]].flag) || isRaftFlag(tmpscr[0].sflag[combo]));
    
}

int LinkClass::lookahead(int d2)                       // Helper for scrollscr that gets next combo on next screen.
{
    // Can use destscr for scrolling warps,
    // but assumes currmap is correct.
    
	int cx = x;
    int cy = y + 8;
	bound(cx, 0, 240); //Fix crash during screen scroll when Link is moving too quickly through a corner - DarkDragon
	bound(cy, 0, 168); //Fix crash during screen scroll when Link is moving too quickly through a corner - DarkDragon
	//y+8 could be 168 //Attempt to fix a frash where scrolling through the lower-left corner could crassh ZC as reported by Lut. -Z
    switch(d2)
    {
    case up:
        cy=160;
        break;
        
    case down:
        cy=0;
        break;
        
    case left:
        cx=240;
        break;
        
    case right:
        cx=0;
        break;
    }
    
    int combo = (cy&0xF0)+(cx>>4);
    
    if(combo>175)
        return 0;
        
    return tmpscr[0].data[combo];            // entire combo code
}

int LinkClass::lookaheadflag(int d2)
{
    // Helper for scrollscr that gets next combo on next screen.
    // Can use destscr for scrolling warps,
    // but assumes currmap is correct.
    
    int cx = x;
    int cy = y + 8;
	
	bound(cx, 0, 240); //Fix crash during screen scroll when Link is moving too quickly through a corner - DarkDragon
	bound(cy, 0, 168); //Fix crash during screen scroll when Link is moving too quickly through a corner - DarkDragon
	//y+8 could be 168  //Attempt to fix a frash where scrolling through the lower-left corner could crassh ZC as reported by Lut. -Z
	//Applying this here, too. -Z
    
    switch(d2)
    {
    case up:
        cy=160;
        break;
        
    case down:
        cy=0;
        break;
        
    case left:
        cx=240;
        break;
        
    case right:
        cx=0;
        break;
    }
    
    int combo = (cy&0xF0)+(cx>>4);
    
    if(combo>175)
        return 0;
        
    if(!tmpscr[0].sflag[combo])
    {
        return combobuf[tmpscr[0].data[combo]].flag;           // flag
    }
    
    return tmpscr[0].sflag[combo];           // flag
}

// 2.55/3.0: the scroll loop's Waitdraw pass, also without a global script waiting (upstream runs
// the other scripts' Waitdraw halves each frame of it)
static bool q30_scroll_waitdraw_pass = false;

// 2.55/3.0: a stage of the generic scripts around a scroll's frames. They see Link scrolling and,
// once the scroll moves, his place counted from the view's top-left (upstream's USE_COMPAT_HERO_POS);
// what they do to it then doesn't last.
void LinkClass::q30_scroll_stage(int timing, bool waiting)
{
    const fix storex = x, storey = y;
    const actiontype last = action;
    action = scrolling;

    if(!waiting)
    {
        int ox, oy;
        q30_scroll_offset(&ox, &oy);
        x -= ox + q30_region_origin_x();    // (Link->X adds the current screen's place in its region)
        y -= oy + q30_region_origin_y();
    }

    q30_scroll_generic(timing);
    action = last;

    if(!waiting)
    {
        x = storex;
        y = storey;
    }
}

// 2.55/3.0: upstream's run_scrolling_script. The generic stage before the scripts sees Link where
// q30_scroll_stage has him, the scripts see him where he will come in on the new region, in its pixels:
// just outside its edge, and (without "Broken Hero Position Exposed To Scripts When Scrolling") no
// further out than the view shows.
void LinkClass::q30_run_scrolling_script(int scrolldir, int cx, int sx, int sy, bool end_frames, bool waitdraw, bool waiting)
{
    enum { QR_BROKEN_SCRIPTS_SCROLLING_HERO_POSITION = 481 };
    const fix storex = x, storey = y;
    const actiontype last = action;

    q30_scroll_stage(waitdraw ? Z30T_WAITDRAW : Z30T_POST_POLL_INPUT, waiting);

    const bool broken = q30_quest_rule(QR_BROKEN_SCRIPTS_SCROLLING_HERO_POSITION);
    int w, h, nx, ny, vh, ox = 0, oy = 0;
    q30_scroll_target(&w, &h, &nx, &ny, &vh);

    if(!waiting)
    {
        q30_scroll_offset(&ox, &oy);

        int vx, vy;     // (upstream's sx and sy count from the old region's top-left)
        q30_scroll_view_start(&vx, &vy);
        sx += vx;
        sy += vy;
    }

    // where upstream has him now: from the view's top-left, or in the region's pixels before the
    // scroll moves
    const fix px = waiting ? x + q30_region_origin_x() : x - ox, py = waiting ? y + q30_region_origin_y() : y - oy;
    fix tx = nx + x, ty = ny + y;

    switch(scrolldir)
    {
    case up:
        if(broken ? py < h - 16 : py <= h - 16) ty = h;
        else if(broken && cx > 0 && !end_frames) ty = sy + h - 20;
        else ty = h - 16;
        
        break;
        
    case down:
        if(broken ? py > 0 : py >= 0) ty = -16;
        else if(broken && cx > 0 && !end_frames) ty = sy - 172;
        else ty = 0;
        
        break;
        
    case left:
        if(broken ? px < w - 16 : px <= w - 16) tx = w;
        else if(broken && cx > 0) tx = sx + w - 20;
        else tx = w - 16;
        
        break;
        
    case right:
        if(broken ? px > 0 : px >= 0) tx = -16;
        else if(broken && cx > 0) tx = sx - 252;
        else tx = 0;
        
        break;
    }

    q30_scroll_script_view(true);

    if(!broken)
    {
        int vx, vy;
        q30_region_viewport(&vx, &vy);

        if(scrolldir == left || scrolldir == right)
        {
            if(tx > vx + 256 - 16) tx = vx + 256 - 16;

            if(tx < vx) tx = vx;
        }
        else
        {
            if(ty > vy + vh - 16) ty = vy + vh - 16;

            if(ty < vy) ty = vy;
        }
    }

    x = tx - q30_region_origin_x();
    y = ty - q30_region_origin_y();
    action = scrolling;
    q30_scroll_script_frame(waitdraw);
    q30_scroll_script_view(false);
    x = storex;
    y = storey;
    action = last;
}

//Bit of a messy kludge to give the correct Link->X/Link->Y in the script
void LinkClass::run_scrolling_script(int scrolldir, int cx, int sx, int sy, bool end_frames)
{
    if(q30_active())
    {
        q30_run_scrolling_script(scrolldir, cx, sx, sy, end_frames, q30_scroll_waitdraw_pass, false);
        return;
    }

    fix storex = x, storey = y;
    
    switch(scrolldir)
    {
    case up:
        if(y < 160) y = 176;
        else if(cx > 0 && !end_frames) y = sy + 156;
        else y = 160;
        
        break;
        
    case down:
        if(y > 0) y = -16;
        else if(cx > 0 && !end_frames) y = sy - 172;
        else y = 0;
        
        break;
        
    case left:
        if(x < 240) x = 256;
        else if(cx > 0) x = sx + 236;
        else x = 240;
        
        break;
        
    case right:
        if(x > 0) x = -16;
        else if(cx > 0)	x = sx - 252;
        else x = 0;
        
        break;
    }
    
    if(g_doscript)
        ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_GAME);

    x = storex, y = storey;
}

//Has solving the maze enabled a side warp?
//Only used just before scrolling screens
// Note: since scrollscr() calls this, and dowarp() calls scrollscr(),
// return true to abort the topmost scrollscr() call. -L
bool LinkClass::maze_enabled_sizewarp(int scrolldir)
{
    for(int i = 0; i < 3; i++) lastdir[i] = lastdir[i+1];
    
    lastdir[3] = tmpscr->flags&fMAZE ? scrolldir : 0xFF;
    
    if(tmpscr->flags8&fMAZEvSIDEWARP && tmpscr->flags&fMAZE && scrolldir != tmpscr->exitdir)
    {
        switch(scrolldir)
        {
        case up:
            if(tmpscr->flags2&wfUP && checkmaze(tmpscr,true))
            {
                lastdir[3] = 0xFF;
                sdir=up;
                dowarp(1,(tmpscr->sidewarpindex)&3);
                return true;
            }
            
            break;
            
        case down:
            if(tmpscr->flags2&wfDOWN && checkmaze(tmpscr,true))
            {
                lastdir[3] = 0xFF;
                sdir=down;
                dowarp(1,(tmpscr->sidewarpindex>>2)&3);
                return true;
            }
            
            break;
            
        case left:
            if(tmpscr->flags2&wfLEFT && checkmaze(tmpscr,true))
            {
                lastdir[3] = 0xFF;
                sdir=left;
                dowarp(1,(tmpscr->sidewarpindex>>4)&3);
                return true;
            }
            
            break;
            
        case right:
            if(tmpscr->flags2&wfRIGHT && checkmaze(tmpscr,true))
            {
                lastdir[3] = 0xFF;
                sdir=right;
                dowarp(1,(tmpscr->sidewarpindex)&3);
                return true;
            }
            
            break;
        }
    }
    
    return false;
}

int LinkClass::get_scroll_step(int scrolldir)
{
	// For side-scrollers, where the relative speed of 'fast' scrolling is a bit slow.
	if(get_bit(quest_rules, qr_VERYFASTSCROLLING))
		return 16;

    if(get_bit(quest_rules, qr_SMOOTHVERTICALSCROLLING) != 0)
    {
        return (isdungeon() && !get_bit(quest_rules,qr_FASTDNGN)) ? 2 : 4;
    }
    else
    {
        if(scrolldir == up || scrolldir == down)
        {
            return 8;
        }
        else
        {
            return (isdungeon() && !get_bit(quest_rules,qr_FASTDNGN)) ? 2 : 4;
        }
    }
}

int LinkClass::get_scroll_delay(int scrolldir)
{
    if(get_bit(quest_rules, qr_NOSCROLL))
        return 0;
        
	if( (get_bit(quest_rules, qr_VERYFASTSCROLLING) != 0) ||
		(get_bit(quest_rules, qr_SMOOTHVERTICALSCROLLING) != 0) )
    {
        return 1;
    }
    else
    {
        if(scrolldir == up || scrolldir == down)
        {
            return (isdungeon() && !get_bit(quest_rules,qr_FASTDNGN)) ? 4 : 2;
        }
        else
        {
            return 1;
        }
    }
}

bool q30_layer_is_bg(const mapscr *scr, int layer);    // maps.cpp: layer 2 or 3 is a background layer
bool q30_bg_xor(bool flag, int layer);                 // maps.cpp: that flag, flipped by the DMap's

void LinkClass::scrollscr(int scrolldir, int destscr, int destdmap)
{
    enum { QR_FIXSCRIPTSDURINGSCROLLING = 164 };

    if(action==freeze)
    {
        return;
    }
    
    bool overlay = false;
    
    if(scrolldir >= 0 && scrolldir <= 3)
    {
        overlay = get_bit(&tmpscr[(currscr < 128) ? 0 : 1].sidewarpoverlayflags, scrolldir) ? true : false;
    }
    
    if(destdmap == -1)
    {
        if(ZCMaps[currmap].tileWidth  != ZCMaps[DMaps[currdmap].map].tileWidth
                || ZCMaps[currmap].tileHeight != ZCMaps[DMaps[currdmap].map].tileHeight)
            return;
    }
    else
    {
        if(ZCMaps[currmap].tileWidth  != ZCMaps[DMaps[destdmap].map].tileWidth
                || ZCMaps[currmap].tileHeight != ZCMaps[DMaps[destdmap].map].tileHeight)
            return;
    }
    
    // (2.55/3.0: a maze with options has done this in checkscroll)
    if(!q30_advanced_maze(tmpscr) && maze_enabled_sizewarp(scrolldir))  // dowarp() was called
        return;
        
    kill_enemy_sfx();
    stop_sfx(WAV_ER);
    screenscrolling = true;
    
    tmpscr[1] = tmpscr[0];
    
    const int _mapsSize = ZCMaps[currmap].tileWidth * ZCMaps[currmap].tileHeight;
    tmpscr[1].data.resize(_mapsSize, 0);
    tmpscr[1].sflag.resize(_mapsSize, 0);
    tmpscr[1].cset.resize(_mapsSize, 0);
    
    for(int i = 0; i < 6; i++)
    {
        tmpscr3[i] = tmpscr2[i];
        tmpscr3[1].data.resize(_mapsSize, 0);
        tmpscr3[1].sflag.resize(_mapsSize, 0);
        tmpscr3[1].cset.resize(_mapsSize, 0);
    }
    
    conveyclk = 2;
    
    mapscr *newscr = &tmpscr[0];
    mapscr *oldscr = &tmpscr[1];
    
    //scroll x, scroll y, old screen x, old screen y, new screen x, new screen y
    int sx = 0, sy = 0, tx = 0, ty = 0, tx2 = 0, ty2 = 0;
    int cx = 0;
    int step = get_scroll_step(scrolldir);
    int delay = get_scroll_delay(scrolldir);
    
    int scx = get_bit(quest_rules,qr_FASTDNGN) ? 30 : 0;
    if(get_bit(quest_rules, qr_VERYFASTSCROLLING)) //just a minor adjustment.

	  scx = 32; //for sideview very fast screolling. 
  
    actiontype lastaction = action;
    ALLOFF(false, false);
    // for now, restore Link's previous action
    action = lastaction;
    
    lstep = (lstep + 6) % 12;
    cx = scx;

    // 2.50.0 and 2.50.1 (build < 29) left a pending post-Waitdraw part of the global
    // script to the scroll loop below, which runs it on the new screen and keeps
    // global_wait set until the frame after the scroll. 2.50.2 ran it here, on the old screen.
    const bool waitdraw_old250 = quest_header_zelda_version == 0x250 && quest_header_zelda_build < 29;

    if(q30_active())
    {
        q30_scroll_wind_out(action == inwind && whirlwind == 0);
        action = scrolling;
        q30_scroll_generic(Z30T_WAITDRAW);  // (2.55/3.0: the generic scripts' stage before it, as upstream)
        action = lastaction;
    }

    if(global_wait && !waitdraw_old250 && !q30_game_suspended(Z30SUS_GLOBALGAME))
    {
        ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_GAME);
        global_wait=false;
    }

    q30_scroll_start_waitdraw();    // 2.55/3.0: the other scripts' Waitdraw halves still pending

    // 2.55/3.0: the generic scripts keep running through these frames, and every other script a scroll
    // runs does with "Fix Scripts Running During Scrolling" (upstream's scrollscr)
    // (upstream switches that rule off for 2.55 quests older than build 44, as it reads them)
    const bool q30_scroll_run = q30_active();
    const bool q30_scroll_fix = q30_quest_rule(QR_FIXSCRIPTSDURINGSCROLLING)
                                && !(quest_header_zelda_version == 0x255 && quest_header_zelda_build < 44);

    do
    {
        if(q30_scroll_run && cx != scx)
        {
            if(q30_scroll_fix)
            {
                q30_scroll_clear_draws();
                q30_scroll_wait_draws();
            }

            q30_scroll_stage(Z30T_START_FRAME, true);

            if(q30_scroll_fix)
            {
                q30_run_scrolling_script(scrolldir, cx, 0, 0, false, false, true);
                q30_run_scrolling_script(scrolldir, cx, 0, 0, false, true, true);
            }
        }

        // (these two stages are the drawing's own: he isn't scrolling to them, as upstream)
        if(q30_scroll_run)
            q30_scroll_generic(Z30T_PRE_DRAW);

        draw_screen(tmpscr);
        
        if(q30_scroll_run)
            q30_scroll_generic(Z30T_POST_DRAW);

        if(cx == scx)
            rehydratelake(false);
            
        if(q30_scroll_run)
            q30_scroll_stage(Z30T_END_FRAME, true);

        advanceframe(true);
        
        if(Quit)
        {
            if(q30_scroll_run)
                q30_scroll_reset();

            screenscrolling = false;
            return;
        }
        
        // (Game->Scrolling says where it goes from here on)
        if(q30_scroll_run && cx == scx)
        {
            int scr = currscr;

            if(destscr != -1)
                scr = destscr;
            else if(checkmaze(oldscr, false) && !edge_of_dmap(scrolldir))
                scr += scrolldir == up ? -16 : scrolldir == down ? 16 : scrolldir == left ? -1 : 1;

            q30_scroll_wait_begin(scrolldir, destdmap >= 0 ? destdmap : currdmap, scr);
        }

        ++cx;
    }
    while(cx < 32);

    if(q30_scroll_run)
    {
        q30_scroll_clear_draws();
        q30_scroll_stage(Z30T_START_FRAME, true);
    }
    else if(!waitdraw_old250)
        script_drawing_commands.Clear();

    // 2.55/3.0: Game->Scrolling and the region camera follow this scroll (nothing for 2.53)
    q30_scroll_begin(scrolldir);

    if(q30_active())
    {
        // 2.55/3.0: upstream's scrollscr charts the side left by on dungeons (without classic
        // charting) and overworlds too (zc_subscr.cpp)
        switch(DMaps[currdmap].type&dmfTYPE)
        {
        case dmDNGN:
            if(!q30_classic_dungeon_charting())
                markBmap(scrolldir);
            break;

        case dmOVERW:
        case dmBSOVERW:
            if(q30_no_overworld_charting())
                break;
            markBmap(scrolldir);
            break;

        case dmCAVE:
            markBmap(scrolldir);
            break;
        }
    }
    else if((DMaps[currdmap].type&dmfTYPE)==dmCAVE)
        markBmap(scrolldir);
        
        
    if(fixed_door)
    {
        unsetmapflag(mSECRET);
        fixed_door = false;
    }
    
    const int q30_from = currmap * MAPSCRS + currscr;

    switch(scrolldir)
    {
    case up:
    {
        if(destscr != -1)
            currscr = destscr;
        else if(checkmaze(oldscr,true) && !edge_of_dmap(scrolldir))
            currscr -= 16;
            
        loadscr(0,destdmap,currscr,scrolldir,overlay);
        blit(scrollbuf,scrollbuf,0,0,0,176,256,176);
        putscr(scrollbuf,0,0,newscr);
        putscrdoors(scrollbuf,0,0,newscr);
        sy=176;
        
        if(get_bit(quest_rules, qr_SMOOTHVERTICALSCROLLING) == 0)
            sy+=3;
            
        cx=176/step;
    }
    break;
    
    case down:
    {
        if(destscr != -1)
            currscr = destscr;
        else if(checkmaze(oldscr,true) && !edge_of_dmap(scrolldir))
            currscr += 16;
            
        loadscr(0,destdmap,currscr,scrolldir,overlay);
        putscr(scrollbuf,0,176,newscr);
        putscrdoors(scrollbuf,0,176,newscr);
        sy = 0;
        
        if(get_bit(quest_rules, qr_SMOOTHVERTICALSCROLLING) == 0)
            sy+=3;
            
        cx = 176 / step;
    }
    break;
    
    case left:
    {
        if(destscr!=-1)
            currscr = destscr;
        else if(checkmaze(oldscr,true) && !edge_of_dmap(scrolldir))
            --currscr;
            
        loadscr(0,destdmap,currscr,scrolldir,overlay);
        blit(scrollbuf,scrollbuf,0,0,256,0,256,176);
        putscr(scrollbuf,0,0,newscr);
        putscrdoors(scrollbuf,0,0,newscr);
        sx = 256;
        cx = 256 / step;
    }
    break;
    
    case right:
    {
        if(destscr != -1)
            currscr = destscr;
        else if(checkmaze(oldscr,true) && !edge_of_dmap(scrolldir))
            ++currscr;
            
        loadscr(0,destdmap,currscr,scrolldir,overlay);
        putscr(scrollbuf,256,0,newscr);
        putscrdoors(scrollbuf,256,0,tmpscr);
        sx = 0;
        cx = 256 / step;
    }
    break;
    }

    struct Q30ScrollScreens { ~Q30ScrollScreens() { q30_scroll_screens(-1, -1); } } q30_scroll_screens_end;     // (however it ends)
    q30_scroll_screens(q30_from, (destdmap >= 0 && destdmap < MAXDMAPS ? DMaps[destdmap].map : currmap) * MAPSCRS + currscr);
    q30_scroll_loaded(delay != 0);  // the new screen is in: Game->Scrolling says where it scrolls
    cx += q30_scroll_extra_steps(step);     // (2.55/3.0 up/down into or out of a tall view: further)

    // change Link's state if entering water
    int ahead = lookahead(scrolldir);
    int aheadflag = lookaheadflag(scrolldir);

    bool nowinwater = false;

    if(lastaction != inwind)
    {
        if(lastaction == rafting )
		//&& isRaftFlag(aheadflag))
        {
		if ( lookaheadraftflag(scrolldir) )
			action = rafting, q30_raft_clk = 0;
        }
        else if(iswater(ahead) && (current_item(itype_flippers)))
        {
            if(lastaction==swimming || (q30_ss && (lastaction==swimhit || lastaction==attacking || lastaction==casting || lastaction==waterhold1 || lastaction==waterhold2)))
            {
                q30_set_swim();
                hopclk = 0xFF;
                nowinwater = true;
            }
            else
            {
                action = hopping;
                hopclk = 2;
                nowinwater = true;
            }
        }
        else
        {
            action = none;
        }
    }
    
    // The naturaldark state can be read/set by an FFC script before
    // fade() or lighting() is called.
    naturaldark = ((TheMaps[currmap*MAPSCRS+currscr].flags & fDARK) != 0);
    
    if(newscr->oceansfx != oldscr->oceansfx)	adjust_sfx(oldscr->oceansfx, 128, false);
    
    if(newscr->bosssfx != oldscr->bosssfx)	adjust_sfx(oldscr->bosssfx, 128, false);
    
    //Preloaded ffc scripts
    if(destdmap >= 0)
    {
        long dmap = currdmap; // Kludge
        currdmap = destdmap;
        ffscript_engine(true);
        currdmap = dmap;
    }
    else
        ffscript_engine(true);
        
    // There are two occasions when scrolling must be darkened:
    // 1) When scrolling into a dark room.
    // 2) When scrolling between DMaps of different colours.
    if(destdmap != -1 && DMaps[destdmap].color != currcset)
    {
fade((specialcave > 0) ? (specialcave >= GUYCAVE) ? 10 : 11 : currcset, true, false);
        darkroom = true;
    }
    else if(!darkroom)
        lighting(false, false); // NES behaviour: fade to dark before scrolling
        
    if(action != rafting)  // Is this supposed to be here?!
    
        cx++; //This was the easiest way to re-arrange the loop so drawing is in the middle
        
    cx *= delay; //so we can have drawing re-done every frame,
    //previously it was for(0 to delay) advanceframes at end of loop
    int no_move = 0;
    bool end_frames = false;
    
    // 2.55/3.0: upstream's scroll loop runs on the destination DMap (cur_dmap = new_dmap), so the
    // HUD shows the new DMap's title and map from the scroll's first frame; the old DMap comes
    // back after the loop until the scroll's end switches for good
    const int q30_scroll_old_dmap = currdmap;
    const bool q30_scroll_new_dmap = q30_active() && destdmap >= 0;
    
    if(q30_scroll_new_dmap)
        currdmap = destdmap;
    
    // (a 3.0 scroll may go on after the scroll to line the camera up: q30_scroll_align_pending)
    for(word i = 0; (cx >= 0 && delay != 0) || q30_scroll_align_pending(); i++, cx--) //Go!
    {
        if(Quit)
        {
            q30_scroll_end();
            screenscrolling = false;
            return;
        }
        
        if(!q30_scroll_run)     // (2.55/3.0: after the frame before was shown, below)
            script_drawing_commands.Clear();
        
        // For rafting (and possibly other esoteric things)
        // Link's action should remain unchanged while scrolling,
        // but for the sake of scripts, here's an eye-watering kludge.
        lastaction = action;
        action = scrolling;
        ZScriptVersion::RunScrollingScript(scrolldir, cx, sx, sy, end_frames);
        action = lastaction;
        
        if(no_move > 0)
            no_move--;
            
        //Don't want to move things on the first or last iteration, or between delays
        //(nor while a 3.0 scroll lines the camera up first)
        if(i == 0 || cx == 0 || cx % delay != 0 || q30_scroll_align_first())
            no_move++;
            
        if(scrolldir == up || scrolldir == down)
        {
            if(!get_bit(quest_rules, qr_SMOOTHVERTICALSCROLLING))
            {
                //Add a few extra frames if on the second loop and cool scrolling is not set
                if(i == 1)
                {
                    cx += (scrolldir == down) ? 3 : 2;
                    no_move += (scrolldir == down) ? 3 : 2;
                }
            }
            else
            {
                //4 frames after we've finished scrolling of being still
                //(not while a 2.55/3.0 playing field offset change waits: upstream's pfo_counter)
                if(cx == 0 && !end_frames && !q30_scroll_pfo_pending())
                {
                    cx += 4;
                    no_move += 4;
                    end_frames = true;
                }
            }
        }
        
        // 3.0 scrolling regions: the view lines up with the new region's camera on the other
        // axis, 4 pixels a frame, before the scroll (which waits) or after it (upstream's
        // secondary_axis_alignment_amount). Nothing for 2.53 quests.
        // (and the playing field offset changes with the view's height: upstream's pfo_counter)
        {
            const int q30step = q30_scroll_align_step(cx >= 0 && delay != 0);

            if(q30step & 1)
                cx++;

            if(q30step & 2)
                no_move = 1;
        }

        //Move Link and the scroll position
        if(!no_move)
        {
            switch(scrolldir)
            {
            case up:
                sy -= step;
                y += step;
                break;
                
            case down:
                sy += step;
                y -= step;
                break;
                
            case left:
                sx -= step;
                x += step;
                break;
                
            case right:
                sx += step;
                x -= step;
                break;
            }
            
            //bound Link when me move him off the screen in the last couple of frames of scrolling
            //(2.55/3.0 up/down with a tall view: to the view, upstream's clamp)
            int q30lo, q30hi;

            if(q30_scroll_run && (scrolldir == left || scrolldir == right))
            {
                // (2.55/3.0: only along the scroll, and to the view)
                q30_scroll_offset(&q30lo, &q30hi);

                if(x > q30lo + 240) x = q30lo + 240;

                if(x < q30lo) x = q30lo;
            }
            else if(q30_scroll_link_bounds(&q30lo, &q30hi))
            {
                if(y > q30hi) y = q30hi;

                if(y < q30lo) y = q30lo;
            }
            else
            {
                if(y > 160) y = 160;

                if(y < 0)   y = 0;
            }
            
            if(!q30_scroll_run)
            {
                if(x > 240) x = 240;

                if(x < 0)   x = 0;
            }
            
            if(ladderx > 0 || laddery > 0)
            {
                // If the ladder moves on both axes, the player can
                // gradually shift it by going back and forth
                if(scrolldir==up || scrolldir==down)
                    laddery = int(y);
                else
                    ladderx = int(x);
            }
        }
        
        // 2.55/3.0: Game->Scrolling's view-relative entries and Viewport->X/Y for this frame
        q30_scroll_view(sx, sy);

        if(global_wait || q30_active())
        {
            // And now to injure your other eye
            lastaction = action;
            action = scrolling;
            q30_scroll_waitdraw_pass = true;
            ZScriptVersion::RunScrollingScript(scrolldir, cx, sx, sy, end_frames);
            q30_scroll_waitdraw_pass = false;
            action = lastaction;

            if(!waitdraw_old250 && !q30_game_suspended(Z30SUS_GLOBALGAME))
                global_wait=false;
        }

        if(q30_scroll_run)
            q30_scroll_stage(Z30T_PRE_DRAW, false);

        //Drawing
        tx = sx;
        ty = sy;
        tx2 = sx;
        ty2 = sy;
        
        switch(scrolldir)
        {
        case right:
            tx -= 256;
            break;
            
        case down:
            ty -= 176;
            break;
            
        case left:
            tx2 -= 256;
            break;
            
        case up:
            ty2 -= 176;
            break;
        }
        
        // 3.0 scrolling regions: the view's offset on the other axis (0 otherwise)
        int q30ox, q30oy;
        q30_scroll_offset(&q30ox, &q30oy);
        tx += q30ox;
        ty += q30oy;
        tx2 += q30ox;
        ty2 += q30oy;

        // (the whistle's wind in a region: the new screen where the camera will be)
        int q30mx, q30my;
        q30_scroll_new_moved(&q30mx, &q30my);
        tx -= q30mx;
        ty -= q30my;

        clear_bitmap(scrollbuf);
        clear_bitmap(framebuf);
        
        switch(scrolldir)
        {
        case up:
            if(q30_layer_is_bg(newscr, 2)) do_layer(scrollbuf,1, newscr, 0, playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 2)) do_layer(scrollbuf,1, oldscr, 0, -176+playing_field_offset, 3);
            
            if(q30_layer_is_bg(newscr, 3)) do_layer(scrollbuf,2, newscr, 0, playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 3)) do_layer(scrollbuf,2, oldscr, 0, -176+playing_field_offset, 3);
            
            // Draw both screens' background layer primitives together, after both layers' combos.
            // Not ideal, but probably good enough for all realistic purposes.
            if(q30_bg_xor((newscr->flags7&fLAYER2BG) || (oldscr->flags7&fLAYER2BG), 2)) do_primitives(scrollbuf, 2, newscr, sx+q30ox, sy+q30oy);
            
            if(q30_bg_xor((newscr->flags7&fLAYER3BG) || (oldscr->flags7&fLAYER3BG), 3)) do_primitives(scrollbuf, 3, newscr, sx+q30ox, sy+q30oy);
            
            putscr(scrollbuf, 0, 0, newscr);
            putscr(scrollbuf, 0, 176, oldscr);
            break;
            
        case down:
            if(q30_layer_is_bg(newscr, 2)) do_layer(scrollbuf,1, newscr, 0, -176+playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 2)) do_layer(scrollbuf,1, oldscr, 0, playing_field_offset, 3);
            
            if(q30_layer_is_bg(newscr, 3)) do_layer(scrollbuf,2, newscr, 0, -176+playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 3)) do_layer(scrollbuf,2, oldscr, 0, playing_field_offset, 3);
            
            if(q30_bg_xor((newscr->flags7&fLAYER2BG) || (oldscr->flags7&fLAYER2BG), 2)) do_primitives(scrollbuf, 2, newscr, sx+q30ox, sy+q30oy);
            
            if(q30_bg_xor((newscr->flags7&fLAYER3BG) || (oldscr->flags7&fLAYER3BG), 3)) do_primitives(scrollbuf, 3, newscr, sx+q30ox, sy+q30oy);
            
            putscr(scrollbuf, 0, 0, oldscr);
            putscr(scrollbuf, 0, 176, newscr);
            break;
            
        case left:
            if(q30_layer_is_bg(newscr, 2)) do_layer(scrollbuf,1, newscr, 0, playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 2)) do_layer(scrollbuf,1, oldscr, -256, playing_field_offset, 3);
            
            if(q30_layer_is_bg(newscr, 3)) do_layer(scrollbuf,2, newscr, 0, playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 3)) do_layer(scrollbuf,2, oldscr, -256, playing_field_offset, 3);
            
            if(q30_bg_xor((newscr->flags7&fLAYER2BG) || (oldscr->flags7&fLAYER2BG), 2)) do_primitives(scrollbuf, 2, newscr, sx+q30ox, sy+q30oy);
            
            if(q30_bg_xor((newscr->flags7&fLAYER3BG) || (oldscr->flags7&fLAYER3BG), 3)) do_primitives(scrollbuf, 3, newscr, sx+q30ox, sy+q30oy);
            
            putscr(scrollbuf, 0, 0, newscr);
            putscr(scrollbuf, 256, 0, oldscr);
            break;
            
        case right:
            if(q30_layer_is_bg(newscr, 2)) do_layer(scrollbuf,1, newscr, -256, playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 2)) do_layer(scrollbuf,1, oldscr, 0, playing_field_offset, 3);
            
            if(q30_layer_is_bg(newscr, 3)) do_layer(scrollbuf,2, newscr, -256, playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 3)) do_layer(scrollbuf,2, oldscr, 0, playing_field_offset, 3);
            
            if(q30_bg_xor((newscr->flags7&fLAYER2BG) || (oldscr->flags7&fLAYER2BG), 2)) do_primitives(scrollbuf, 2, newscr, sx+q30ox, sy+q30oy);
            
            if(q30_bg_xor((newscr->flags7&fLAYER3BG) || (oldscr->flags7&fLAYER3BG), 3)) do_primitives(scrollbuf, 3, newscr, sx+q30ox, sy+q30oy);
            
            putscr(scrollbuf, 0, 0, oldscr);
            putscr(scrollbuf, 256, 0, newscr);
            break;
        }
        
        // (3.0 scrolling regions: with the screens beside them, through the view's offset)
        if(!q30_scroll_blit_lower(scrollbuf, framebuf, sx, sy))
            blit(scrollbuf, framebuf, sx, sy, 0, playing_field_offset, 256, zc_field_h());
        do_primitives(framebuf, 0, newscr, 0, playing_field_offset);
        
        // Each layer of the old and the new screen, and of the region screens beside them
        // that a 3.0 scroll's view shows (q30_scroll_layer, nothing otherwise).
        if(q30_active())
        {
            // (2.55/3.0: a layer of every screen, then that layer's script drawing, as upstream)
            q30_scroll_clip(framebuf, 1, sx, sy);
            do_layer(framebuf, 0, oldscr, tx2, ty2, 3);
            q30_scroll_layer(framebuf, 0, false, tx2, ty2, false);
            q30_scroll_clip(framebuf, 2, sx, sy);
            do_layer(framebuf, 0, newscr, tx, ty, 2);
            q30_scroll_layer(framebuf, 0, true, tx, ty, false);
            q30_scroll_clip(framebuf, 0, sx, sy);
            q30_layer_draws(framebuf, 0, newscr);
            
            q30_scroll_clip(framebuf, 1, sx, sy);
            if(!q30_layer_is_bg(oldscr, 2)) do_layer(framebuf,1, oldscr, tx2, ty2, 3);
            q30_scroll_layer(framebuf, 1, false, tx2, ty2, false);
            q30_scroll_clip(framebuf, 2, sx, sy);
            if(!q30_layer_is_bg(newscr, 2)) do_layer(framebuf,1, newscr, tx, ty, 2);
            q30_scroll_layer(framebuf, 1, true, tx, ty, false);
            q30_scroll_clip(framebuf, 0, sx, sy);
            if(!q30_layer_is_bg(newscr, 2) && !(oldscr->flags7&fLAYER2BG)) q30_layer_draws(framebuf, 1, newscr);
        }
        else
        {
        do_layer(framebuf, 0, oldscr, tx2, ty2, 3);
        q30_scroll_layer(framebuf, 0, false, tx2, ty2, false);
        
        if(!q30_layer_is_bg(oldscr, 2)) do_layer(framebuf,1, oldscr, tx2, ty2, 3);
        q30_scroll_layer(framebuf, 1, false, tx2, ty2, false);
        
        do_layer(framebuf, 0, newscr, tx, ty, 2, false, true);
        q30_scroll_layer(framebuf, 0, true, tx, ty, false);
        
        if(!q30_layer_is_bg(newscr, 2)) do_layer(framebuf,1, newscr, tx, ty, 2, false, !(oldscr->flags7&fLAYER2BG));
        q30_scroll_layer(framebuf, 1, true, tx, ty, false);
        }
        
        q30_scroll_clip(framebuf, 1, sx, sy);
        do_layer(framebuf, -2, oldscr, tx2, ty2, 3); //push blocks
        q30_scroll_clip(framebuf, 2, sx, sy);
        do_layer(framebuf, -2, newscr, tx, ty, 2);
        q30_scroll_clip(framebuf, 0, sx, sy);
        
        do_walkflags(framebuf, oldscr, tx2, ty2,3); //show walkflags if the cheat is on
        do_walkflags(framebuf, newscr, tx, ty,2);
        
        if(get_bit(quest_rules, qr_FFCSCROLL))
        {
            do_layer(framebuf, -3, oldscr, tx2, ty2, 3, true); //ffcs
            do_layer(framebuf, -3, newscr, tx, ty, 2, true);
            q30_scroll_layer(framebuf, -3, false, tx2, ty2, true);
            q30_scroll_layer(framebuf, -3, true, tx, ty, true);
        }
        
        q30_scroll_clip(framebuf, 1, sx, sy);
        putscrdoors(framebuf, 0-tx2, 0-ty2+playing_field_offset, oldscr);
        q30_scroll_clip(framebuf, 2, sx, sy);
        putscrdoors(framebuf, 0-tx,  0-ty+playing_field_offset, newscr);
        q30_scroll_clip(framebuf, 0, sx, sy);
        // (3.0: no step on the frame the scroll ends while the view still lines up, as upstream's
        // "if(!align_counter || scroll_counter) herostep()")
        if(!q30_scroll_aligning() || cx != 0)
            linkstep();
        
        // (Link, through a 3.0 scroll's offset on the other axis)
        q30_draw_cam_x = q30ox;
        q30_draw_cam_y = q30oy - q30_scroll_pfo_shift();   // (sprites keep the old offset)

        if(q30_hz() > 0 && (!get_bit(quest_rules,qr_SHADOWSFLICKER) || frame&1))
        {
            drawshadow(framebuf, get_bit(quest_rules, qr_TRANSSHADOWS) != 0);
        }
        
        if(!isdungeon() || get_bit(quest_rules,qr_FREEFORM))
        {
            draw_under(framebuf); //draw the ladder or raft
            decorations.draw2(framebuf, true);
            draw(framebuf); //Link
            decorations.draw(framebuf,  true);
        }
        
        q30_draw_cam_x = q30_draw_cam_y = 0;

        if(q30_active())
        {
            // (2.55/3.0: as below, each layer of both screens before its script drawing)
            q30_scroll_clip(framebuf, 1, sx, sy);
            if(!q30_layer_is_bg(oldscr, 3)) do_layer(framebuf,2, oldscr, tx2, ty2, 3);
            q30_scroll_layer(framebuf, 2, false, tx2, ty2, false);
            q30_scroll_clip(framebuf, 2, sx, sy);
            if(!q30_layer_is_bg(newscr, 3)) do_layer(framebuf,2, newscr, tx, ty, 2);
            q30_scroll_layer(framebuf, 2, true, tx, ty, false);
            q30_scroll_clip(framebuf, 0, sx, sy);
            if(!q30_layer_is_bg(newscr, 3)) q30_layer_draws(framebuf, 2, newscr);    // (unlike layer 2, whatever the old screen's flag)
            
            const int q30_upper[5] = { 3, -1, 4, -4, 5 };
            
            for(int k = 0; k < 5; ++k)
            {
                const int t = q30_upper[k];
                q30_scroll_clip(framebuf, 1, sx, sy);
                do_layer(framebuf, t, oldscr, tx2, ty2, 3, t == -4);
                q30_scroll_layer(framebuf, t, false, tx2, ty2, t == -4);
                q30_scroll_clip(framebuf, 2, sx, sy);
                do_layer(framebuf, t, newscr, tx, ty, 2, t == -4);
                q30_scroll_layer(framebuf, t, true, tx, ty, t == -4);
                q30_scroll_clip(framebuf, 0, sx, sy);
                
                if(t >= 0)
                    q30_layer_draws(framebuf, t, newscr);
            }
        }
        else
        {
        if(!q30_layer_is_bg(oldscr, 3)) do_layer(framebuf,2, oldscr, tx2, ty2, 3);
        q30_scroll_layer(framebuf, 2, false, tx2, ty2, false);
        
        do_layer(framebuf, 3, oldscr, tx2, ty2, 3); //layer 3
        do_layer(framebuf,-1, oldscr, tx2, ty2, 3); //overhead combos
        do_layer(framebuf, 4, oldscr, tx2, ty2, 3); //layer 4
        do_layer(framebuf,-4, oldscr, tx2, ty2, 3, true); //overhead FFCs
        do_layer(framebuf, 5, oldscr, tx2, ty2, 3); //layer 5
        q30_scroll_layer(framebuf, 3, false, tx2, ty2, false);
        q30_scroll_layer(framebuf, -1, false, tx2, ty2, false);
        q30_scroll_layer(framebuf, 4, false, tx2, ty2, false);
        q30_scroll_layer(framebuf, -4, false, tx2, ty2, true);
        q30_scroll_layer(framebuf, 5, false, tx2, ty2, false);
        
        if(!q30_layer_is_bg(newscr, 3)) do_layer(framebuf,2, newscr, tx, ty, 2, false, !q30_layer_is_bg(oldscr, 3));
        q30_scroll_layer(framebuf, 2, true, tx, ty, false);
        
        do_layer(framebuf, 3, newscr, tx, ty, 2, false, true); //layer 3
        do_layer(framebuf,-1, newscr, tx, ty, 2); //overhead combos
        do_layer(framebuf, 4, newscr, tx, ty, 2, false, true); //layer 4
        do_layer(framebuf,-4, newscr, tx, ty, 2, true); //overhead FFCs
        do_layer(framebuf, 5, newscr, tx, ty, 2, false, true); //layer 5
        q30_scroll_layer(framebuf, 3, true, tx, ty, false);
        q30_scroll_layer(framebuf, -1, true, tx, ty, false);
        q30_scroll_layer(framebuf, 4, true, tx, ty, false);
        q30_scroll_layer(framebuf, -4, true, tx, ty, true);
        q30_scroll_layer(framebuf, 5, true, tx, ty, false);
        }

        // 2.55/3.0 new dark rooms over both screens (nothing for 2.53 quests): here with
        // qr_NEWDARK_L6, else after the subscreen and layer 7's drawing, as upstream
        q30_draw_scroll_darkness(framebuf, sx, sy, false);

        if(msgdisplaybuf->clip == 0)
            masked_blit(msgdisplaybuf, framebuf, tx2, ty2, 0, playing_field_offset, 256, zc_field_h());
            
        put_passive_subscr(framebuf, &QMisc, 0, passive_subscreen_offset, false, sspUP);
        
        if(get_bit(quest_rules,qr_SUBSCREENOVERSPRITES))
            do_primitives(framebuf, 7, newscr, 0, playing_field_offset);
            
        q30_draw_scroll_darkness(framebuf, sx, sy, true);
        
        //end drawing
        if(q30_scroll_run)
            q30_scroll_stage(Z30T_END_FRAME, false);    // 2.55/3.0: the rest of the frame's generic stages

        advanceframe(true);

        // 2.55/3.0: the next frame starts here (upstream). The last frame's drawing stays for the
        // steps into a dungeon room, unless "Fix Scripts Running During Scrolling" is on.
        if(q30_scroll_run && !Quit)
        {
            if(cx > 0 || q30_scroll_fix)
                q30_scroll_clear_draws();

            q30_scroll_stage(Z30T_START_FRAME, false);
        }
    }//end main scrolling loop (2 spaces tab width makes me sad =( )
    
    if(q30_scroll_new_dmap)
        currdmap = q30_scroll_old_dmap;
    
    // (2.55/3.0 up/down: Link on the new screen's edge, upstream's new_hero_y; the scroll may end a
    // step short after the field offset changed first)
    if(q30_scroll_link_edge(scrolldir))
        y = scrolldir == down ? 0 : 160;
    else if(q30_scroll_wind())
        x = scrolldir == right ? 0 : 240;

    q30_scroll_end();   // 2.55/3.0: Game->Scrolling[DIR] is -1 again

    clear_bitmap(msgdisplaybuf);
    set_clip_state(msgdisplaybuf, 1);

    if(q30_msg_engine())
        q30_msg_clear_display();    // 2.55/3.0: the string's own display buffers (upstream clear_display_bmps)
    
    //Move link to the other side of the screen if scrolling's not turned on
    if(get_bit(quest_rules, qr_NOSCROLL))
    {
        switch(scrolldir)
        {
        case up:
            y = 160;
            break;
            
        case down:
            y = 0;
            break;
            
        case left:
            x = 240;
            break;
            
        case right:
            x = 0;
            break;
        }
    }
    
    if((z > 0 || fakez > 0) && isSideview())
    {
        y -= z;
        y -= q30_fz();
        z = 0;
        fakez = 0;
    }
    
    // 2.55/3.0 with the newer respawn points: upstream's set_respawn_point(false) keeps the
    // point only on safe ground; otherwise it stays where it was, on the screen he came from
    if(q30_new_respawn_points())
        q30_keep_respawn_point();
    else
    {
        entry_x = x;
        entry_y = y;
    }
    q30_try_sv_ladder();        // (2.55/3.0: onto a sideview ladder he scrolled in on)
    warpx   = -1;
    warpy   = -1;
    
    screenscrolling = false;
    
    if(destdmap != -1)
        currdmap = destdmap;
        
    //if Link is going from non-water to water, and we set his animation to "hopping" above, we must now
    //change it to swimming - since we have manually moved Link onto the first tile, the hopping code
    //will get confused and try to hop Link onto the next (possibly nonexistant) water tile in his current
    //direction. -DD
    
    if(nowinwater)
    {
        q30_set_swim();
        hopclk = 0xFF;
    }
    
    // NES behaviour: Fade to light after scrolling
    lighting(false, false); // No, we don't need to set naturaldark...
    
    homescr=currscr;
    q30_scroll_screens(-1, -1);
    init_dmap();
    putscr(scrollbuf,0,0,newscr);
    putscrdoors(scrollbuf,0,0,newscr);
    
    // Check for raft flags
    if((q30_version_rule(413) || lastaction==rafting)   // (2.55/3.0: only when he came rafting, qr_BROKEN_RAFT_SCROLL off)
       && action!=rafting && hopclk==0 && !toogam)
    {
        if(MAPFLAG(x,y)==mfRAFT||MAPCOMBOFLAG(x,y)==mfRAFT)
        {
            sfx(tmpscr->secretsfx);
            action=rafting, q30_raft_clk=0;
        }
        
        // Half a tile off?
        else if((dir==left || dir==right) && (MAPFLAG(x,y+8)==mfRAFT||MAPCOMBOFLAG(x,y+8)==mfRAFT))
        {
            sfx(tmpscr->secretsfx);
            action=rafting, q30_raft_clk=0;
        }
    }
    
    opendoors=0;
    markBmap(-1);
    
    // 2.55/3.0: a side the quest left with no dungeon door at all (dNONE, read here as a wall):
    // upstream's scrollscr only turns Link the scroll's way there, he takes no steps in
    std::map<long, byte>::const_iterator q30_dn = g_q30_door_none.find(long(currmap) * MAPSCRS + currscr);
    const bool q30_no_door = q30_active() && currscr < 128 && tmpscr->door[scrolldir^1] == dWALL
                             && q30_dn != g_q30_door_none.end() && ((q30_dn->second >> (scrolldir^1)) & 1);
    
    if(isdungeon() && q30_no_door)
        dir = scrolldir;
    else if(isdungeon())
    {
        switch(tmpscr->door[scrolldir^1])
        {
        case dOPEN:
        case dUNLOCKED:
        case dOPENBOSS:
            dir = scrolldir;
            
            if(action!=rafting)
                stepforward(diagonalMovement?11:12, false);
                
            break;
            
        case dSHUTTER:
        case d1WAYSHUTTER:
            dir = scrolldir;
            
            if(action!=rafting)
                stepforward(diagonalMovement?21:24, false);
                
            putdoor(scrollbuf,0,scrolldir^1,tmpscr->door[scrolldir^1]);
            opendoors=-4;
            sfx(WAV_DOOR);
            break;
            
        default:
            dir = scrolldir;
            
            if(action!=rafting)
                stepforward(diagonalMovement?21:24, false);
        }
    }
    
    if(action == scrolling)
        action = none;
        
    if(action != attacking)
    {
        charging = 0;
        tapping = false;
    }
    
    map_bkgsfx(true);
    
    if(newscr->flags2&fSECRET)
    {
        sfx(newscr->secretsfx);
    }
    
    playLevelMusic();
    
    newscr_clk = frame;
    activated_timed_warp=false;
    loadside = scrolldir^1;
    eventlog_mapflags();
    decorations.animate(); //continue to animate tall grass during scrolling

    // 2.55/3.0: the scripts run once more after the scroll with "Fix Scripts Running During
    // Scrolling", unless it changed the DMap (upstream)
    if(q30_scroll_fix && (destdmap < 0 || destdmap == q30_scroll_old_dmap))
        q30_run_scrolling_script(scrolldir, cx, sx, sy, end_frames, false, true);

    // 2.55/3.0: upstream's scrollscr ends with GAMEFLAG_RESET_GAME_LOOP unless
    // qr_SCROLLWARP_NO_RESET_FRAME (on before compat rules 44): the game loop starts the next frame
    // at once (game_loop), so Link takes his next step a frame sooner than 2.53's leftover frame
    if(q30_active() && !q30_compat_rule(412))
        q30_reset_game_frame = true;
}

// Where the sprite with this uid is in the list now: at `index` still, elsewhere, or gone (-1).
static int q30_sprite_index(sprite_list &list, int index, long uid)
{
    if(index >= 0 && index < list.Count() && list.spr(index)->getUID() == uid)
        return index;

    for(int i = 0; i < list.Count(); ++i)
        if(list.spr(i)->getUID() == uid)
            return i;

    return -1;
}

// 2.55+ quests: the HERO_HIT_1 and HERO_HIT_2 generic script events around a hit on Link, with
// the Game->EventData upstream gives them (hero.cpp try_ewpn_hit and friends). `dmg` is the damage
// before rings, and `ring` says whether rings reduce it. Returns -1 when no script listens (the
// caller then runs 2.53's damage code, unchanged), 0 when a script nullified the hit, or 1 when
// the damage the scripts left was applied (unless Nayru's Love); hdir and iframes come back as
// the scripts left them. `peril`: whether the Peril Ring helps (-1: as the ring). q30_hit_nokb
// comes back set if he isn't knocked back.
int LinkClass::q30_hit_events(int dmg, bool ring, int &hdir, int &iframes, int objtype, long objuid, int peril)
{
    q30_hit_nokb = q30_invincible(true);
    q30_hit_safe = q30_invincible(false);

    if(!q30_generic_listening(Z30EV_HERO_HIT_1) && !q30_generic_listening(Z30EV_HERO_HIT_2))
        return -1;

    const long nayru = q30_invincible(false) ? 10000 : 0;
    const bool peril_ring = peril < 0 ? ring : peril != 0;
    // damage, hit dir, nullify, invincible, iframes, object type, object, type 2 (none), object 2, invincible (knockback)
    long ev[10] = { dmg * 10000L, hdir * 10000L, 0, nayru, iframes * 10000L, objtype * 10000L, objuid, -10000L, 0, q30_hit_nokb ? 10000 : 0 };

    q30_throw_generic_event(Z30EV_HERO_HIT_1, ev, 10);

    if(ev[2])
        return 0;

    ev[0] = ((ring || peril_ring) ? ringpower(ev[0] / 10000, !peril_ring, !ring) : ev[0] / 10000) * 10000L;
    q30_throw_generic_event(Z30EV_HERO_HIT_2, ev, 10);

    if(ev[2])
        return 0;

    if(!ev[3])
        game->set_life(zc_max(game->get_life() - ev[0] / 10000, 0));

    static const bool trace = getenv("ZC_Q30_TRACE") != NULL;

    if(trace)
        al_trace("q30: Link hit by %d %ld for %d (%d before rings and scripts), life now %d\n", objtype, objuid, (int)(ev[0] / 10000), dmg, game->get_life());

    hdir = ev[1] / 10000;
    iframes = ev[4] / 10000;
    q30_hit_nokb = ev[9] != 0;
    q30_hit_safe = ev[3] != 0;
    return 1;
}

// Whether a hit doesn't hurt Link, or (knockback) doesn't knock him back either (upstream's
// active_invincibility_spell). Nayru's Love keeps him from harm, and in 2.55/3.0 its item's flag 5
// from being knocked back; so does a Cane of Byrna with flag 2, and flag 5, while its beams are out.
bool LinkClass::q30_invincible(bool knockback)
{
    if(NayrusLoveShieldClk > 0 && (!knockback || (q30_active() && nayruitem > -1 && itemsbuf[nayruitem].family == itype_nayruslove
                                                  && (itemsbuf[nayruitem].flags & ITEM_FLAG5))))
        return true;

    if(!q30_active() || last_cane_of_byrna_item_id < 0)
        return false;

    const itemdata &cane = itemsbuf[last_cane_of_byrna_item_id];
    return cane.family == itype_cbyrna && (cane.flags & ITEM_FLAG2) && (!knockback || (cane.flags & ITEM_FLAG5));
}

// 2.55+ quests: upstream's rings (HeroClass::ringpower). A ring with item flag 2 multiplies by
// its power as a percentage instead of dividing by it (a "Dummy" ring of 100% leaves the damage
// as it is, where 2.53's sum divides by 100), and a negative power adds damage. Quest rule 211
// (qr_BROKEN_RING_POWER) keeps the older sums.
static int q30_ringpower(int dmg, bool no_peril, bool no_ring)
{
    if(dmg < 0)
        return dmg;     // healing isn't reduced

    const bool broken = q30_quest_rule(211);
    double divisor = 1, percentage = 1;
    bool usering = false;

    for(int r = 0; r < 2; ++r)     // the ring, then the peril ring
    {
        const int itemid = current_item_id(r ? itype_perilring : itype_ring);

        if(itemid < 0 || (r ? no_peril : no_ring))
            continue;

        if(r == 1 && !(game->get_life() <= itemsbuf[itemid].misc1*zc_hp_per_heart() && checkmagiccost(itemid)))
            continue;

        usering = true;
        paymagiccost(itemid);
        const int power = itemsbuf[itemid].power;

        if(q30_item_flag(itemid, ITEM_FLAG2))    // "Divisor is Percentage Multiplier"
        {
            double perc = power / 100.0;
            if(!broken && perc < 0)
                perc = -perc + 1;   // a negative percentage: that much more damage
            percentage *= perc;
        }
        else if(!broken && power < 0)
            divisor /= -power;
        else
            divisor *= broken ? (double)power : power;
    }

    if(usering && (divisor == 0 || percentage == 0))
        return 0;

    if(broken)
    {
        float perc = (float)percentage;
        if(perc < 0)
            perc = -perc + 1;
        if(divisor < 0)
            return int(dmg * perc * (int(divisor) * -1));
        return int(dmg * perc / int(divisor));
    }

    return int(dmg * percentage / divisor);
}

// How much to reduce Link's damage, taking into account various rings.
// (no_peril, no_ring: 2.55/3.0's damage combos, which one of them may not help against)
int LinkClass::ringpower(int dmg, bool no_peril, bool no_ring)
{
    if(q30_active())
        return q30_ringpower(dmg, no_peril, no_ring);

    int result = 1;
    int itemid = current_item_id(itype_ring);
    bool usering = false;
    
    if(itemid>-1)  // current_item_id checks magic cost for rings
    {
        usering = true;
        paymagiccost(itemid);
        result *= itemsbuf[itemid].power;
    }
    
    /* Now for the Peril Ring */
    itemid = current_item_id(itype_perilring);
    
    if(itemid>-1 && game->get_life()<=itemsbuf[itemid].misc1*zc_hp_per_heart() && checkmagiccost(itemid))
    {
        usering = true;
        paymagiccost(itemid);
        result *= itemsbuf[itemid].power;
    }
    
    // Ring divisor of 0 = no damage. -L
    if(usering && result<=0)
        return 0;
        
    return dmg/zc_max(result, 1); // well, better safe...
}

// Should swinging the hammer make the 'pound' sound?
// Or is Link just hitting air?
bool LinkClass::sideviewhammerpound()
{
    int wx=0,wy=0;
    
    switch(dir)
    {
    case up:
        wx=-1;
        wy=-15;
        
        if(isSideview())  wy+=8;
        
        break;
        
    case down:
        wx=8;
        wy=28;
        
        if(isSideview())  wy-=8;
        
        break;
        
    case left:
        wx=-8;
        wy=14;
        
        if(isSideview()) wy+=8;
        
        break;
        
    case right:
        wx=21;
        wy=14;
        
        if(isSideview()) wy+=8;
        
        break;
    }
    
    if(!isSideview())
    {
        return (COMBOTYPE(x+wx,y+wy)!=cSHALLOWWATER && !iswater(MAPCOMBO(x+wx,y+wy)));
    }
    
    if(_walkflag(x+wx,y+wy,0)) return true;
    
    if(dir==left || dir==right)
    {
        wx+=16;
        
        if(_walkflag(x+wx,y+wy,0)) return true;
    }
    
    return false;
}

/************************************/
/********  More Items Code  *********/
/************************************/

// The following are only used for Link damage. Damage is in quarter hearts.
int enemy_dp(int index)
{
    return (((enemy*)guys.spr(index))->dp)*zc_ene_dmgmult();     // (upstream's game->get_ene_dmgmult())
}

int ewpn_dp(int index)
{
    return (((weapon*)Ewpns.spr(index))->power)*zc_ene_dmgmult();     // (upstream's game->get_ene_dmgmult())
}

int lwpn_dp(int index)
{
    return (((weapon*)Lwpns.spr(index))->power)*zc_ene_dmgmult();     // (upstream's game->get_ene_dmgmult())
}

bool checkmagiccost(int itemid)
{
    if(itemid < 0)
    {
        return false;
    }
    else if(!q30_bunny_allows(itemid))  // 2.55/3.0: a bunny can't use it (upstream pairs checkbunny with this)
    {
        return false;
    }
    else if(q30_active())   // 2.55/3.0: both of its costs, from any counters (upstream's checkmagiccost)
    {
        return q30_item_costs_payable(itemid);
    }
    else if(itemsbuf[itemid].flags & ITEM_RUPEE_MAGIC)
    {
	if (current_item_power(itype_wallet)) return true; //Infinite wallet.
        return (game->get_rupies()+game->get_drupy()>=itemsbuf[itemid].magic);
    }
    else if(get_bit(quest_rules,qr_ENABLEMAGIC))
    {
        return (((current_item_power(itype_magicring) > 0)
                 ? game->get_maxmagic()
                 : game->get_magic()+game->get_dmagic())>=itemsbuf[itemid].magic*game->get_magicdrainrate());
    }
    
    return 1;
}

void paymagiccost(int itemid, bool ignore_timer)
{
    if(itemid < 0)
        return;
        
    if(q30_active())    // 2.55/3.0: upstream's paymagiccost
    {
        q30_pay_item_costs(itemid, ignore_timer);
        return;
    }

    if(itemsbuf[itemid].magic <= 0)
        return;
        
    if(itemsbuf[itemid].flags & ITEM_RUPEE_MAGIC)
    {
	if (current_item_power(itype_wallet)) return; //Infinite wallet.
        game->change_drupy(-itemsbuf[itemid].magic);
        return;
    }
    
    if(current_item_power(itype_magicring) > 0)
        return;
        
    game->change_magic(-(itemsbuf[itemid].magic*game->get_magicdrainrate()));
}

int Bweapon(int pos)
{
    if(pos < 0 || current_subscreen_active == NULL)
    {
        return 0;
    }
    
    int p=-1;
    
    for(int i=0; current_subscreen_active->objects[i].type!=ssoNULL; ++i)
    {
        if(current_subscreen_active->objects[i].type==ssoCURRENTITEM && current_subscreen_active->objects[i].d3==pos)
        {
            p=i;
            break;
        }
    }
    
    if(p==-1)
    {
        return 0;
    }
    
    int actualItem = current_subscreen_active->objects[p].d8;
    //int familyCheck = actualItem ? itemsbuf[actualItem].family : current_subscreen_active->objects[p].d1
    int family = -1;
    bool bow = false;

    // 2.55/3.0: a slot for an item class 2.53 has no family for (the bug net, the Moon Pearl...
    // all kept as itype_misc) holds the item upstream's slot shows, used directly; 2.53's lookup
    // would hand over its best misc item instead, whichever class it is
    {
        extern bool q30_subscreen_item(const subscreen_object &o, int *id);
        int q30_id;

        if(!actualItem && current_subscreen_active->objects[p].d10 > 0 &&
           q30_subscreen_item(current_subscreen_active->objects[p], &q30_id))
        {
            directItem = q30_id;
            return q30_id < 0 ? 0 : q30_id;
        }
    }

    if(actualItem)
    {
        bool select = false;
        
        switch(itemsbuf[actualItem-1].family)
        {
        case itype_bomb:
            // 2.55/3.0: as the slot shows it (upstream's check_bomb: qr_NEVERDISABLEAMMOONSUBSCREEN,
            // the bag, then the bombs or the item's costs, then a remote bomb out)
            if(q30_active())
                select = q30_bomb_slot_usable(actualItem-1, false);
            else if((game->get_bombs() ||
                    // Remote Bombs: the bomb icon can still be used when an undetonated bomb is onscreen.
                    (actualItem-1>-1 && itemsbuf[actualItem-1].misc1==0 && Lwpns.idCount(wLitBomb)>0)) ||
                    current_item_power(itype_bombbag))
            {
                select=true;
            }
            
            break;
            
        case itype_bowandarrow:
        case itype_arrow:
            if(actualItem-1>-1 && current_item_id(itype_bow)>-1)
            {
                //bow=(current_subscreen_active->objects[p].d1==itype_bowandarrow);
                select=true;
            }
            
            break;
            
        case itype_letterpotion:
            /*if(current_item_id(itype_potion)>-1)
            {
              select=true;
            }
            else if(current_item_id(itype_letter)>-1)
            {
              select=true;
            }*/
            break;
            
        case itype_sbomb:
        {
            int bombbagid = current_item_id(itype_bombbag);

            if(q30_active())    // 2.55/3.0: upstream's check_sbomb, as for bombs above
                select = q30_bomb_slot_usable(actualItem-1, true);
            else if((game->get_sbombs() ||
                    // Remote Bombs: the bomb icon can still be used when an undetonated bomb is onscreen.
                    (actualItem-1>-1 && itemsbuf[actualItem-1].misc1==0 && Lwpns.idCount(wLitSBomb)>0)) ||
                    (current_item_power(itype_bombbag) && bombbagid>-1 && (itemsbuf[bombbagid].flags & ITEM_FLAG1)))
            {
                select=true;
            }
            
            break;
        }
        
        case itype_sword:
        {
            if(!get_bit(quest_rules,qr_SELECTAWPN))
                break;
                
            select=true;
        }
        break;
        
        default:
            select=true;
        }
        
        if(!item_disabled(actualItem-1) && game->get_item(actualItem-1) && select)
        {
            directItem = actualItem-1;
            
            if(directItem>-1 && itemsbuf[directItem].family == itype_arrow) bow=true;
            
            return actualItem-1+(bow?0xF000:0);
        }
        else return 0;
    }
    
    directItem = -1;
    
    switch(current_subscreen_active->objects[p].d1)
    {
    case itype_bomb:
    {
        int bombid = current_item_id(itype_bomb);

        if(q30_active())    // 2.55/3.0: upstream's check_bomb for the class (see above)
        {
            if(q30_bomb_slot_usable(-1, false))
                family=itype_bomb;
        }
        else if((game->get_bombs() ||
                // Remote Bombs: the bomb icon can still be used when an undetonated bomb is onscreen.
                (bombid>-1 && itemsbuf[bombid].misc1==0 && Lwpns.idCount(wLitBomb)>0)) ||
                current_item_power(itype_bombbag))
        {
            family=itype_bomb;
        }

        break;
    }
    
    case itype_bowandarrow:
    case itype_arrow:
        if(current_item_id(itype_bow)>-1 && current_item_id(itype_arrow)>-1)
        {
            bow=(current_subscreen_active->objects[p].d1==itype_bowandarrow);
            family=itype_arrow;
        }
        
        break;
        
    case itype_letterpotion:
        if(current_item_id(itype_potion)>-1)
        {
            family=itype_potion;
        }
        else if(current_item_id(itype_letter)>-1)
        {
            family=itype_letter;
        }
        
        break;
        
    case itype_sbomb:
    {
        int bombbagid = current_item_id(itype_bombbag);
        int sbombid = current_item_id(itype_sbomb);

        if(q30_active())    // 2.55/3.0: upstream's check_sbomb for the class
        {
            if(q30_bomb_slot_usable(-1, true))
                family=itype_sbomb;
        }
        else if((game->get_sbombs() ||
                // Remote Bombs: the bomb icon can still be used when an undetonated bomb is onscreen.
                (sbombid>-1 && itemsbuf[sbombid].misc1==0 && Lwpns.idCount(wLitSBomb)>0)) ||
                (current_item_power(itype_bombbag) && bombbagid>-1 && (itemsbuf[bombbagid].flags & ITEM_FLAG1)))
        {
            family=itype_sbomb;
        }
        
        break;
    }
    
    case itype_sword:
    {
        if(!get_bit(quest_rules,qr_SELECTAWPN))
            break;
            
        family=itype_sword;
    }
    break;
    
    default:
        family=current_subscreen_active->objects[p].d1;
    }
    
    if(family==-1)
        return 0;
        
    for(int j=0; j<q30_items_end(); j++)
    {
        // Find the item that matches this subscreen object.
        if(itemsbuf[j].family==family && j == current_item_id(family,false) && !item_disabled(j))
        {
            return j+(bow?0xF000:0);
        }
    }
    
    return 0;
}

void stopCaneOfByrna()
{
	for(int i=0; i<Lwpns.Count(); i++)
	{
		weapon *w = ((weapon*)Lwpns.spr(i));
		if(w->id==wCByrna)
			w->dead=1;
	}
}

//Check if there are no beams, kill sfx, and reset last_cane_of_byrna_item_id
void LinkClass::cleanupByrna()
{
	if ( last_cane_of_byrna_item_id > -1 )
	{
		//al_trace("Last cane id is: %d\n", last_cane_of_byrna_item_id);
		if ( !(Lwpns.idCount(wCByrna)) )
		{
			stop_sfx(itemsbuf[last_cane_of_byrna_item_id].usesound);
			q30_start_cooldown(last_cane_of_byrna_item_id);     // (2.55/3.0: as its beams end, upstream)
			last_cane_of_byrna_item_id = -1; 
		}
	}
}

// Used to find out if an item family is attached to one of the buttons currently pressed.
bool isWpnPressed(int wpn)
{
    if((wpn==getItemFamily(itemsbuf,Bwpn&0xFFF)) && DrunkcBbtn()) return true;
    
    if((wpn==getItemFamily(itemsbuf,Awpn&0xFFF)) && DrunkcAbtn()) return true;

    if(q30_use_x_button() && Xwpn > 0 && (wpn==getItemFamily(itemsbuf,Xwpn&0xFFF)) && cEx1btn()) return true;

    if(q30_use_y_button() && Ywpn > 0 && (wpn==getItemFamily(itemsbuf,Ywpn&0xFFF)) && cEx2btn()) return true;

    return false;
}

int getWpnPressed(int itype)
{
    if((itype==getItemFamily(itemsbuf,Bwpn&0xFFF)) && DrunkcBbtn()) return Bwpn;

    if((itype==getItemFamily(itemsbuf,Awpn&0xFFF)) && DrunkcAbtn()) return Awpn;

    if(q30_use_x_button() && Xwpn > 0 && (itype==getItemFamily(itemsbuf,Xwpn&0xFFF)) && cEx1btn()) return Xwpn;

    if(q30_use_y_button() && Ywpn > 0 && (itype==getItemFamily(itemsbuf,Ywpn&0xFFF)) && cEx2btn()) return Ywpn;

    return -1;
}

bool q30_old_subscreens();      // q255_basic.cpp
bool q30_sub_new_format();      // q30_scripts_subscr.h
bool q30_dmap_has_active_subscreen();
bool q30_old_btn_page();
int q30_old_btn_movepos(int dir, int start, int f1, int f2, int f3);
int q30_classic_movepos(int dir, int startp, int fp, int fp2, int fp3);   // (older subscreens)
int q30_old_btn_item(int pos);

// A 2.55/3.0 quest under qr_OLD_SUBSCR with the newer subscreens and an active subscreen on the
// dmap: its item buttons start, are checked and move as upstream's do, by movepos_legacy on the
// shown page (init_game, verifyWpn, selectNextBTNWpn), each keeping clear of the others' slots.
// Upstream sets and checks no button without an active subscreen.
bool q30_old_movepos_buttons()
{
    return q30_old_subscreens() && q30_sub_new_format() && q30_dmap_has_active_subscreen() && q30_old_btn_page();
}

// The other buttons' slots as upstream's checks keep clear of them (COND_AWPN, COND_XWPN,
// COND_YWPN): none for a button not in use. X's and Y's are read from the save, where they are
// kept (so the checks before init_game sets them see the save's, as upstream's).
static int q30_saved_extra_pos(bool x);

static int q30_old_cond_a()
{
    return get_bit(quest_rules,qr_SELECTAWPN) ? game->awpn : 0xFF;
}

static int q30_old_cond_x()
{
    return q30_use_x_button() ? q30_saved_extra_pos(true) : 0xFF;
}

static int q30_old_cond_y()
{
    return q30_use_y_button() ? q30_saved_extra_pos(false) : 0xFF;
}

// upstream's verifyWpn (dir SEL_VERIFY_RIGHT) and selectNextBTNWpn for one button under
// q30_old_movepos_buttons: its slot pos moves to the next slot f1-f3 don't hold (an empty one stays
// empty under qr_NO_BUTTON_VERIFY), and wpn and direct take that slot's item.
static void q30_old_btn_check(int dir, int &pos, int &wpn, int &direct, int f1, int f2, int f3)
{
    if(pos == 0xFF && q30_quest_rule(424))  // qr_NO_BUTTON_VERIFY: "intentional nothingness"
        return;

    pos = q30_old_btn_movepos(dir, pos, f1, f2, f3);
    wpn = pos == 0xFF ? 0 : q30_old_btn_item(pos);
    direct = pos == 0xFF ? -1 : directItem;
}

void selectNextAWpn(int type)
{
    if(!get_bit(quest_rules,qr_SELECTAWPN))
        return;

    if(q30_paged_buttons())     // 2.55/3.0, the newer subscreens: on A's own page
    {
        q30_btn_shift(Q30_BTN_A, type, false);
        return;
    }

    if(q30_old_movepos_buttons())
    {
        int pos = game->awpn;
        q30_old_btn_check(type, pos, Awpn, directItemA, game->bwpn, q30_old_cond_x(), q30_old_cond_y());
        game->awpn = pos;
        return;
    }

    int ret = selectWpn_new(type, game->awpn, game->bwpn);
    Awpn = Bweapon(ret);
    directItemA = directItem;
    game->awpn = ret;
}

void selectNextBWpn(int type)
{
    if(q30_paged_buttons())     // 2.55/3.0, the newer subscreens: on B's own page
    {
        q30_btn_shift(Q30_BTN_B, type, false);
        return;
    }

    if(q30_old_movepos_buttons())
    {
        int pos = game->bwpn;
        q30_old_btn_check(type, pos, Bwpn, directItemB, q30_old_cond_a(), q30_old_cond_x(), q30_old_cond_y());
        game->bwpn = pos;
        return;
    }

    int ret = selectWpn_new(type, game->bwpn, game->awpn);
    Bwpn = Bweapon(ret);
    directItemB = directItem;
    game->bwpn = ret;
}

static void q30_btn_verify(int b);

void verifyAWpn()
{
    if(q30_forced_awpn != -1)   // a script's Hero->ItemA (newer quests)
        return;

    if(!get_bit(quest_rules,qr_SELECTAWPN))
    {
        Awpn = selectSword();
        game->awpn = 0xFF;

        if(q30_paged_buttons())
            q30_btn[Q30_BTN_A] = 255;
    }
    else if(q30_paged_buttons())    // 2.55/3.0, the newer subscreens: on A's own page
        q30_btn_verify(Q30_BTN_A);
    else if(q30_old_movepos_buttons())
    {
        int pos = game->awpn;
        q30_old_btn_check(SEL_VERIFY_RIGHT, pos, Awpn, directItemA, game->bwpn, q30_old_cond_x(), q30_old_cond_y());
        game->awpn = pos;
    }
    else
    {
        // some newer quests let a button stay empty on purpose
        if(game->awpn == 255 && q30_quest_rule(424))
            return;

        game->awpn = selectWpn_new(SEL_VERIFY_RIGHT, game->awpn, game->bwpn);
        Awpn = Bweapon(game->awpn);
        directItemA = directItem;
    }
}

void verifyBWpn()
{
    if(q30_forced_bwpn != -1)   // a script's Hero->ItemB (newer quests)
        return;

    if(q30_paged_buttons())     // 2.55/3.0, the newer subscreens: on B's own page
    {
        q30_btn_verify(Q30_BTN_B);
        return;
    }

    if(q30_old_movepos_buttons())
    {
        int pos = game->bwpn;
        q30_old_btn_check(SEL_VERIFY_RIGHT, pos, Bwpn, directItemB, q30_old_cond_a(), q30_old_cond_x(), q30_old_cond_y());
        game->bwpn = pos;
        return;
    }

    if(game->bwpn == 255 && q30_quest_rule(424))
        return;

    game->bwpn = selectWpn_new(SEL_VERIFY_RIGHT, game->bwpn, game->awpn);
    Bwpn = Bweapon(game->bwpn);
    directItemB = directItem;
}

// ZC_Q30_BTNSEL=1 (2.55/3.0 quests): logs the active subscreen's item slots and each change of
// the A and B buttons' slots and items
void q30_btnsel_trace(const char *where)
{
    static const bool on = getenv("ZC_Q30_BTNSEL") != NULL;
    static const subscreen_group *dumped = NULL;
    static int last[4] = { -2, -2, -2, -2 };

    if(!on || !q30_active() || !game)
        return;

    if(!strcmp(where, "init_game"))     // each new game logs its slots and buttons again
    {
        dumped = NULL;
        last[0] = -2;
    }

    if(current_subscreen_active && dumped != current_subscreen_active)
    {
        dumped = current_subscreen_active;

        for(int i = 0; current_subscreen_active->objects[i].type != ssoNULL; ++i)
        {
            const subscreen_object &o = current_subscreen_active->objects[i];

            if(o.type == ssoCURRENTITEM)
                al_trace("q30 btnsel: slot object %d at %d,%d class %d item %d (owned %d) pos %d (up %d down %d left %d right %d) invisible %d\n",
                         i, o.x, o.y, o.d1, o.d8 - 1, o.d8 > 0 ? (int)game->get_item(o.d8 - 1) : -1, o.d3, o.d4, o.d5, o.d6, o.d7, o.d2);
        }

        for(int i = 0; current_subscreen_passive && current_subscreen_passive->objects[i].type != ssoNULL; ++i)
        {
            const subscreen_object &o = current_subscreen_passive->objects[i];

            if(o.type == ssoBUTTONITEM)
                al_trace("q30 btnsel: passive button item object %d at %d,%d button %d\n", i, o.x, o.y, o.d1);
        }

        for(int i = 0; i < q30_items_end(); ++i)
        {
            if(itemsbuf[i].family == itype_bomb || itemsbuf[i].family == itype_sbomb)
                al_trace("q30 btnsel: %s item %d owned %d level %d remote %d magic %d, cost counters %d %d (payable %d)\n",
                         itemsbuf[i].family == itype_bomb ? "bomb" : "super bomb", i, (int)game->get_item(i), itemsbuf[i].fam_type,
                         itemsbuf[i].misc1 == 0 ? 1 : 0, itemsbuf[i].magic, q30_item_cost_counter(i, 0), q30_item_cost_counter(i, 1),
                         q30_item_costs_payable(i) ? 1 : 0);
        }
    }

    const int now[4] = { game->awpn, game->bwpn, Awpn, Bwpn };
    static int last_slots[4] = { -2, -2, -2, -2 };     // (newer subscreens: the slots by page)
    static int last_xy[4] = { -2, -2, -2, -2 };        // (X and Y: pos and item)
    const int xy[4] = { q30_xpos, q30_ypos, Xwpn, Ywpn };
    const bool paged = q30_paged_buttons();

    if(memcmp(now, last, sizeof(now)) || (paged && memcmp(q30_btn, last_slots, sizeof(last_slots))) || memcmp(xy, last_xy, sizeof(xy)))
    {
        memcpy(last, now, sizeof(now));
        memcpy(last_slots, q30_btn, sizeof(last_slots));
        memcpy(last_xy, xy, sizeof(xy));
        al_trace("q30 btnsel: %s frame %d: A pos %d item %d, B pos %d item %d (forced %d %d; bombs %d, super bombs %d)\n", where, frame,
                 game->awpn, Awpn, game->bwpn, Bwpn, q30_forced_awpn, q30_forced_bwpn, game->get_bombs(), game->get_sbombs());

        if(paged)
            al_trace("q30 btnsel: slots by page A 0x%04x B 0x%04x X 0x%04x Y 0x%04x (X item %d, Y item %d)\n", q30_btn[0], q30_btn[1],
                     q30_btn[2], q30_btn[3], Xwpn, Ywpn);
        else if(q30_use_x_button() || q30_use_y_button())
            al_trace("q30 btnsel: X pos %d item %d, Y pos %d item %d\n", q30_xpos, Xwpn, q30_ypos, Ywpn);
    }
}

void verifyBothWeapons()
{
    verifyAWpn();
    verifyBWpn();
    q30_verify_extra_buttons();
    q30_btnsel_trace("verify");
}

// gamedata's set_counter and change_counter, in a 2.55/3.0 quest: upstream's flush the item cache
// (flushItemCache(true)), which checks the buttons' items again, so a bomb slot that needs bombs
// is chosen as they come (a cheat, a script, a pickup) and left as the last one goes. Only while
// a game is being played, with its subscreen loaded (upstream's verify needs an active subscreen),
// under qr_OLD_SUBSCR or with the newer subscreens, whose buttons are checked each on its own page
// (q30_btn).
void q30_counter_changed()
{
    void q30_flush_item_cost_cache();   // zc_sys.cpp

    if(q30_active())
        q30_flush_item_cost_cache();

    if(!(q30_old_subscreens() || q30_paged_buttons()) || !game || !Playing || !current_subscreen_active)
        return;

    verifyBothWeapons();
}

// put_passive_subscr, as it draws subscreen g, with the newer subscreens (also under qr_OLD_SUBSCR):
// upstream checks the buttons' items again whenever it draws a button item (SW_ButtonItem::draw,
// in play and from replay version 19), so in effect every frame the passive subscreen shows one.
// An empty button is filled that way, the moment an item it can hold turns up (rule 424 aside).
// A 2.55 quest whose subscreens are in 2.53's format is no exception: upstream reads them into its
// newer subscreens, button items and all (a new game's B, put on the first slot, moves on to an
// item the first frame).
bool q30_sub_object_shown(const subscreen_group *g, int i);    // q30_scripts_subscr.h

void q30_button_items_drawn(const subscreen_group *g)
{
    const bool newer = q30_paged_buttons() || q30_old_movepos_buttons();

    if(!(newer || (q30_active() && current_subscreen_active)) || !g || !show_subscreen_items || !game || !Playing)
        return;

    for(int i = 0; i < MAXSUBSCREENITEMS && g->objects[i].type != ssoNULL; ++i)
    {
        const subscreen_object &o = g->objects[i];

        if(o.type == ssoBUTTONITEM && o.d1 >= 0 && o.d1 < 4 && q30_sub_object_shown(g, i))
        {
            verifyBothWeapons();
            return;
        }
    }
}

// ---- the X and Y item buttons of newer quests ----------------------------------------------------
// Their subscreen positions live in two spare generic slots of the save, which 2.53 never uses.
enum { Q30_QR_SET_X_ITEMS = 216, Q30_QR_SET_Y_ITEMS = 226, Q30_GEN_XPOS = 254, Q30_GEN_YPOS = 255, Q30_NO_POS = 255 };

int Xwpn = 0, Ywpn = 0, directItemX = -1, directItemY = -1, q30_xpos = Q30_NO_POS, q30_ypos = Q30_NO_POS;

bool q30_use_x_button()
{
    return q30_quest_rule(Q30_QR_SET_X_ITEMS);
}

bool q30_use_y_button()
{
    return q30_quest_rule(Q30_QR_SET_Y_ITEMS);
}

static int q30_saved_extra_pos(bool x)
{
    return (game->get_generic(x ? Q30_GEN_XPOS : Q30_GEN_YPOS) + 255) & 0xFF;
}

static void q30_store_extra_buttons()
{
    // stored one higher, so a save that has never held them reads as empty
    game->set_generic((byte)(q30_xpos + 1), Q30_GEN_XPOS);
    game->set_generic((byte)(q30_ypos + 1), Q30_GEN_YPOS);
}

// ---- 2.55/3.0 with the newer subscreens: the item buttons' slots by page -------------------------
// Upstream (without qr_OLD_SUBSCR) keeps each item button as a slot of the active subscreen,
// pos << 8 | page with page 255 for none (game->awpn..ywpn), and checks and moves each one on its
// own page (hero.cpp verifyWpn, selectNextBTNWpn, deselectbombsWPN). q30_btn holds them for A, B,
// X and Y; game->awpn, game->bwpn, q30_xpos and q30_ypos keep the pos alone (255 for none), as
// 2.53's save and the code that knows one page read them. They are kept with the game's states
// (q30_triggers.cpp), 2.53's save having no room for the page. 2.53 quests, and newer ones under
// qr_OLD_SUBSCR, never use them.
int q30_btn[4] = { 255, 255, 255, 255 };
static int q30_forced_xwpn = -1, q30_forced_ywpn = -1;  // a script's X or Y item (q30_set_button_item)

bool q30_passive_on_top();      // q255_basic.cpp: a 2.55/3.0 quest with the newer subscreens
bool q30_sub_new_format();      // q30_scripts_subscr.h
int q30_btn_pages();
int q30_btn_curpage();
int q30_btn_default(int b);
int q30_btn_item(int w);
bool q30_btn_move(int dir, int &w, int f1, int f2, int f3, int &item, bool deselect);
bool q30_saved_button_slots(int w[4]);  // q30_triggers.cpp
void q30_restore_buttons();

bool q30_paged_buttons()
{
    return q30_active() && q30_passive_on_top() && q30_sub_new_format();
}

// Button b takes slot w (and the pos alone where 2.53 keeps it).
static void q30_btn_put(int b, int w)
{
    w &= 0xFFFF;
    q30_btn[b] = w;
    const int pos = (w & 0xFF) == 0xFF ? 255 : (w >> 8) & 0xFF;

    switch(b)
    {
    case Q30_BTN_A: game->awpn = pos; break;
    case Q30_BTN_B: game->bwpn = pos; break;
    case Q30_BTN_X: q30_xpos = pos; q30_store_extra_buttons(); break;
    case Q30_BTN_Y: q30_ypos = pos; q30_store_extra_buttons(); break;
    }
}

// Button b shows item (Bweapon's form), directItem the one it uses directly.
static void q30_btn_take_item(int b, int item)
{
    switch(b)
    {
    case Q30_BTN_A: Awpn = item; directItemA = directItem; break;
    case Q30_BTN_B: Bwpn = item; directItemB = directItem; break;
    case Q30_BTN_X: Xwpn = item; directItemX = directItem; break;
    case Q30_BTN_Y: Ywpn = item; directItemY = directItem; break;
    }
}

// Upstream's COND_AWPN..COND_YWPN: a button's slot, as the others see it (A only with
// qr_SELECTAWPN, X and Y only when the quest uses them).
static int q30_btn_cond(int b)
{
    switch(b)
    {
    case Q30_BTN_A: return get_bit(quest_rules,qr_SELECTAWPN) ? q30_btn[Q30_BTN_A] : 255;
    case Q30_BTN_B: return q30_btn[Q30_BTN_B];
    case Q30_BTN_X: return q30_use_x_button() ? q30_btn[Q30_BTN_X] : 255;
    default:        return q30_use_y_button() ? q30_btn[Q30_BTN_Y] : 255;
    }
}

// The buttons each one may not take (upstream passes them in this order).
static const int q30_btn_others[4][3] =
{
    { Q30_BTN_B, Q30_BTN_X, Q30_BTN_Y },    // A
    { Q30_BTN_A, Q30_BTN_X, Q30_BTN_Y },    // B
    { Q30_BTN_B, Q30_BTN_A, Q30_BTN_Y },    // X
    { Q30_BTN_B, Q30_BTN_X, Q30_BTN_A }     // Y
};

// Button b moves dir on its own page (verify: SEL_VERIFY_RIGHT; deselect: upstream's
// deselectbombsWPN). Only while a game is being played, its buttons set up (init_game).
static void q30_btn_move_one(int b, int dir, bool deselect)
{
    if(!Playing || !game)
        return;

    int w = q30_btn[b], item = 0;
    const int *o = q30_btn_others[b];
    const bool moved = q30_btn_move(dir, w, q30_btn_cond(o[0]), q30_btn_cond(o[1]), q30_btn_cond(o[2]), item, deselect);

    static const bool trace = getenv("ZC_Q30_BTNSEL") != NULL;     // diagnostics only
    if(trace && w != q30_btn[b])
        al_trace("q30 btnsel: button %d dir %d moves from slot 0x%04x to 0x%04x (item %d; others 0x%04x 0x%04x 0x%04x; page %d of %d)\n", b, dir,
                 q30_btn[b], w, item, q30_btn_cond(o[0]), q30_btn_cond(o[1]), q30_btn_cond(o[2]), q30_btn_curpage(), q30_btn_pages());

    if(w != q30_btn[b])
        q30_btn_put(b, w);

    if(moved)
        q30_btn_take_item(b, item);
}

static void q30_btn_verify(int b)
{
    q30_btn_move_one(b, SEL_VERIFY_RIGHT, false);
}

void q30_btn_shift(int b, int dir, bool deselect)
{
    q30_btn_move_one(b, dir, deselect);
}

// The subscreen loop (dosubscr): button b takes button from's slot, or slot pos of the page shown
// (255: none). Set from the subscreen, A or B no longer holds a script's item (upstream clears
// forced_awpn / forced_bwpn there).
void q30_btn_copy(int b, int from)
{
    if(q30_paged_buttons())
        q30_btn_put(b, q30_btn[from]);
}

void q30_btn_here(int b, int pos)
{
    // (upstream clears forced_awpn..forced_ywpn for whatever subscreen sets the button; the
    // buttons' checks run each frame for every 2.55/3.0 quest. 2.53 quests force none.)
    if(b == Q30_BTN_A)
        q30_forced_awpn = -1;
    else if(b == Q30_BTN_B)
        q30_forced_bwpn = -1;
    else if(b == Q30_BTN_X)
        q30_forced_xwpn = -1;
    else
        q30_forced_ywpn = -1;

    if(!q30_paged_buttons())
        return;

    q30_btn_put(b, (pos < 0 || pos >= 255) ? 255 : (pos << 8) | q30_btn_curpage());
}

// init_game (upstream's): a new game's buttons start on the active subscreen's default slots; a
// loaded one's where its save had them (a save from before the pages were kept: its slots on
// the first page, as upstream reads a save from before pages, and the items kept with the
// states). Each button shows what its slot holds now, with no search for another: A is the
// sword without qr_SELECTAWPN, and an empty default stays empty. The checks that follow
// (verifyBothWeapons) move them as upstream's do.
void q30_init_paged_buttons(bool firstplay)
{
    int w[4];
    bool old_save = false;

    q30_forced_awpn = q30_forced_bwpn = q30_forced_xwpn = q30_forced_ywpn = -1;

    if(firstplay)
    {
        for(int b = 0; b < 4; ++b)
            w[b] = q30_btn_default(b);
    }
    else if(!q30_saved_button_slots(w))
    {
        const int pos[4] =
        {
            game->awpn, game->bwpn, (game->get_generic(Q30_GEN_XPOS) + 255) & 0xFF, (game->get_generic(Q30_GEN_YPOS) + 255) & 0xFF
        };

        for(int b = 0; b < 4; ++b)
            w[b] = pos[b] == 255 ? 255 : pos[b] << 8;

        old_save = true;
    }

    if(getenv("ZC_Q30_BTNSEL"))     // diagnostics only
        al_trace("q30 btnsel: init, %s: slots 0x%04x 0x%04x 0x%04x 0x%04x\n", firstplay ? "new game (defaults)" :
                 old_save ? "loaded, no slots kept (older save)" : "loaded, slots kept", w[0], w[1], w[2], w[3]);

    for(int b = 0; b < 4; ++b)
        q30_btn_put(b, w[b]);

    if(get_bit(quest_rules,qr_SELECTAWPN))
        q30_btn_take_item(Q30_BTN_A, q30_btn_item(w[Q30_BTN_A]));
    else
    {
        directItem = -1;
        directItemA = -1;
        Awpn = selectSword();
    }

    for(int b = Q30_BTN_B; b <= Q30_BTN_Y; ++b)
        q30_btn_take_item(b, q30_btn_item(w[b]));

    if(old_save)
        q30_restore_buttons();
}

// With the newer subscreens a script's X or Y item holds until the subscreen sets the button
// (upstream's forced_xwpn / forced_ywpn: the checks leave it alone), and the button takes the
// slot holding it, on any page, none if no slot does (get_page_pos).
// A script put item 0 on button A, B, X, Y (the buttons hold 0 when empty too; upstream's empty is -1).
bool q30_btn_item0[4] = { false, false, false, false };

void q30_set_button_item(bool x, int wpn)
{
    // (as upstream's Hero->ItemX / ItemY, 10fb133b6: neither -1 nor an item is refused; -1
    // empties the button, which holds 0 then, as A and B do; an item newly put there is enabled)
    if(wpn < -1 || wpn >= q30_items_end())
    {
        al_trace("Tried to write an invalid item ID to Hero->Item%c: %d\n", x ? 'X' : 'Y', wpn);
        return;
    }

    const bool changed = (x ? Xwpn : Ywpn) != wpn || (wpn == 0 && !q30_btn_item0[x ? 2 : 3]);

    if(wpn >= 0 && wpn < MAXITEMS && changed)  // (items_off holds 2.53's 256)
        game->items_off[wpn] = 0;

    (x ? Xwpn : Ywpn) = wpn < 0 ? 0 : wpn;
    q30_btn_item0[x ? 2 : 3] = wpn == 0;
    (x ? directItemX : directItemY) = wpn < 0 ? -1 : wpn;

    if(q30_paged_buttons())
    {
        int q30_btn_find_item(int id);  // q30_scripts_subscr.h
        const int keep = directItem;

        if(wpn >= 0)
            q30_btn_put(x ? Q30_BTN_X : Q30_BTN_Y, q30_btn_find_item(wpn));

        directItem = keep;
        (x ? q30_forced_xwpn : q30_forced_ywpn) = wpn >= 0 ? wpn : -1;
    }
    else if(changed)    // (any subscreen: the buttons' checks leave a script's item alone, as upstream's)
    {
        (x ? q30_forced_xwpn : q30_forced_ywpn) = wpn >= 0 ? wpn : -1;

        // the slot holding it, else none (upstream's get_page_pos, as q30_set_ab_item does), so
        // the other buttons' checks aren't kept off the slot it had
        if(wpn >= 0 && current_subscreen_active && q30_active())
        {
            const int keep = directItem;
            int found = Q30_NO_POS;

            for(int pos = 0; wpn > 0 && pos < 0xFF; ++pos)
            {
                if(Bweapon(pos) == wpn)
                {
                    found = pos;
                    break;
                }
            }

            (x ? q30_xpos : q30_ypos) = found;
            q30_store_extra_buttons();
            directItem = keep;
        }
    }
}

// upstream's item downgrade: a button holding the item is checked again, forced or not
void q30_unforce_extra_buttons(int itemid)
{
    if(q30_forced_xwpn != -1 && Xwpn == itemid)
        q30_forced_xwpn = -1;

    if(q30_forced_ywpn != -1 && Ywpn == itemid)
        q30_forced_ywpn = -1;
}

// 2.55/3.0 scripts: Hero->ItemA / ItemB put an item on the button whether Link owns it or not
// (upstream's forced_awpn / forced_bwpn). The button keeps it until the item is lost: verifyAWpn
// and verifyBWpn leave a forced button alone. -1 when nothing is forced (always, for 2.53 quests).
int q30_forced_awpn = -1, q30_forced_bwpn = -1;

void q30_set_ab_item(bool a, int val)
{
    if(val < -1 || val >= q30_items_end())
    {
        al_trace("Tried to write an invalid item ID to Hero->Item%c: %d\n", a ? 'A' : 'B', val);
        return;
    }

    // (upstream: the item already on the button changes nothing but the direct item; the button
    // isn't forced then, and its subscreen checks go on moving it)
    const int held = a ? Awpn : Bwpn;

    if((held == 0 && !q30_btn_item0[a ? 0 : 1] ? -1 : held) == val)
    {
        (a ? directItemA : directItemB) = val;
        return;
    }

    (a ? Awpn : Bwpn) = val < 0 ? 0 : val;
    q30_btn_item0[a ? 0 : 1] = val == 0;

    // the subscreen slot that holds it, if one does (upstream's get_page_pos); with the newer
    // subscreens on any page, and none if no slot does
    if(val >= 0 && q30_paged_buttons())
    {
        int q30_btn_find_item(int id);  // q30_scripts_subscr.h
        const int keep = directItem;
        q30_btn_put(a ? Q30_BTN_A : Q30_BTN_B, q30_btn_find_item(val));
        directItem = keep;
    }
    else if(val >= 0 && current_subscreen_active)
    {
        // (upstream's get_page_pos: a slot holding that item, else none; an empty slot, whose
        // Bweapon is 0 here, never holds item 0)
        const int keep = directItem;
        int found = 255;

        for(int pos = 0; val > 0 && pos < 0xFF; ++pos)
        {
            if(Bweapon(pos) == val)
            {
                found = pos;
                break;
            }
        }

        (a ? game->awpn : game->bwpn) = found;
        directItem = keep;
    }

    if(val >= 0 && val < MAXITEMS)  // (items_off holds 2.53's 256; items past it aren't in it)
        game->items_off[val] = 0;

    (a ? q30_forced_awpn : q30_forced_bwpn) = val;
    (a ? directItemA : directItemB) = val;
}

// Hero->SetItemSlot(item, slot, force) in 2.55/3.0 scripts (upstream's SETITEMSLOT): the item goes
// on button slot (0 B, 1 A, 2 X, 3 Y) forced, the button keeping no subscreen slot. force is
// upstream's flags: 1 only an item Link has, 2 A only under qr_SELECTAWPN; others do nothing.
// (As upstream, Y's unconditional form sets the X button's direct item.)
// cont_game (2.55/3.0): upstream's continue empties the buttons (init_game_vars) and only those the
// subscreen fills come back (verifyBWpn and the rest); one a script forced stays empty, as its
// forced item makes those checks leave it alone.
void q30_continue_buttons()
{
    if(!q30_active())
        return;

    if(q30_forced_bwpn != -1)
    {
        Bwpn = 0;
        directItemB = -1;
        q30_btn_item0[1] = false;
    }

    if(q30_forced_awpn != -1)
    {
        Awpn = 0;
        directItemA = -1;
        q30_btn_item0[0] = false;
    }
}

void q30_set_item_slot(int itm, int slot, int force)
{
    if(force < 0 || force > 3)
        return;

    if((force & 1) && !(itm >= 0 && game->get_item(itm)))
        return;

    if(slot == 1 && (force & 2) && !get_bit(quest_rules, qr_SELECTAWPN))
        return;

    if(itm > -1 && itm < MAXITEMS)  // (items_off holds 2.53's 256)
        game->items_off[itm] = 0;

    static const int btn[4] = { Q30_BTN_B, Q30_BTN_A, Q30_BTN_X, Q30_BTN_Y };

    if(slot < 0 || slot > 3)
        return;

    if(q30_paged_buttons())
        q30_btn_put(btn[slot], 255);

    switch(slot)
    {
    case 0: Bwpn = itm < 0 ? 0 : itm; game->bwpn = 255; q30_forced_bwpn = itm; directItemB = itm; break;
    case 1: Awpn = itm < 0 ? 0 : itm; game->awpn = 255; q30_forced_awpn = itm; directItemA = itm; break;
    case 2: Xwpn = itm; q30_xpos = 255; q30_store_extra_buttons(); q30_forced_xwpn = itm; directItemX = itm; break;
    case 3: Ywpn = itm; q30_ypos = 255; q30_store_extra_buttons(); q30_forced_ywpn = itm; directItemY = itm; break;
    }
}

// A script's Hero->Equipment (upstream's LINKEQUIP), with the newer subscreens: the two items go
// on A and B forced, as Hero->ItemA and ItemB put them, and neither button keeps a slot. False
// for other quests, which keep 2.53's (each item id taken as a slot too).
bool q30_set_equipment(int seta, int setb)
{
    if(!q30_paged_buttons())
        return false;

    Awpn = seta;
    q30_btn_put(Q30_BTN_A, 255);
    q30_forced_awpn = seta;
    game->items_off[seta] = 0;
    directItemA = seta;

    Bwpn = setb;
    q30_btn_put(Q30_BTN_B, 255);
    q30_forced_bwpn = setb;
    game->items_off[setb] = 0;
    directItemB = setb;
    return true;
}

void q30_set_button_slot(bool x, int wpn, int pos, int direct, int slot)
{
    (x ? Xwpn : Ywpn) = wpn;
    (x ? q30_xpos : q30_ypos) = pos;
    (x ? directItemX : directItemY) = direct;
    q30_store_extra_buttons();

    // (newer subscreens: the slot by page, as given, or pos on the page shown)
    if(slot < 0)
        q30_btn_here(x ? Q30_BTN_X : Q30_BTN_Y, pos);
    else if(q30_paged_buttons())
        q30_btn_put(x ? Q30_BTN_X : Q30_BTN_Y, slot);
}

// An item that is gone or upgraded takes the button's slot with it, as the other two buttons do.
// (With the newer subscreens each moves on its own page as upstream's verifyXWpn/verifyYWpn.)
void q30_verify_extra_buttons()
{
    if(!q30_use_x_button() && !q30_use_y_button())
        return;

    if(q30_paged_buttons())
    {
        if(q30_use_x_button() && q30_forced_xwpn == -1)
            q30_btn_verify(Q30_BTN_X);

        if(q30_use_y_button() && q30_forced_ywpn == -1)
            q30_btn_verify(Q30_BTN_Y);

        return;
    }

    if(q30_old_movepos_buttons())   // (upstream's verifyXWpn, verifyYWpn)
    {
        // the save's slots (before init_game sets them, as upstream's game->xwpn and ywpn); each
        // is kept there at once, for the next check to keep clear of
        q30_xpos = q30_saved_extra_pos(true);
        q30_ypos = q30_saved_extra_pos(false);

        if(q30_use_x_button() && q30_forced_xwpn == -1)
        {
            q30_old_btn_check(SEL_VERIFY_RIGHT, q30_xpos, Xwpn, directItemX, game->bwpn, q30_old_cond_a(), q30_old_cond_y());
            q30_store_extra_buttons();
        }

        if(q30_use_y_button() && q30_forced_ywpn == -1)
        {
            q30_old_btn_check(SEL_VERIFY_RIGHT, q30_ypos, Ywpn, directItemY, game->bwpn, q30_old_cond_x(), q30_old_cond_a());
            q30_store_extra_buttons();
        }

        return;
    }

    // 2.55/3.0 older subscreens (read before SUBS version 8), which upstream makes a page: X and Y
    // are checked as A and B are (verifyXWpn, verifyYWpn): a button with no slot takes the next
    // item to the right, unless qr_NO_BUTTON_VERIFY keeps it empty, and one whose item is gone
    // moves on, never onto another button's slot.
    if(q30_active() && !q30_sub_new_format() && current_subscreen_active)
    {
        const int cond_a = get_bit(quest_rules,qr_SELECTAWPN) ? game->awpn : 0xFF;

        if(q30_use_x_button() && q30_forced_xwpn == -1)
        {
            if(!(q30_xpos == Q30_NO_POS && q30_quest_rule(424)))
                q30_xpos = q30_classic_movepos(SEL_VERIFY_RIGHT, q30_xpos, game->bwpn, cond_a, q30_use_y_button() ? q30_ypos : 0xFF);

            Xwpn = q30_xpos == Q30_NO_POS ? 0 : Bweapon(q30_xpos);
            directItemX = q30_xpos == Q30_NO_POS ? -1 : directItem;
        }

        if(q30_use_y_button() && q30_forced_ywpn == -1)
        {
            if(!(q30_ypos == Q30_NO_POS && q30_quest_rule(424)))
                q30_ypos = q30_classic_movepos(SEL_VERIFY_RIGHT, q30_ypos, game->bwpn, q30_use_x_button() ? q30_xpos : 0xFF, cond_a);

            Ywpn = q30_ypos == Q30_NO_POS ? 0 : Bweapon(q30_ypos);
            directItemY = q30_ypos == Q30_NO_POS ? -1 : directItem;
        }

        q30_store_extra_buttons();
        return;
    }

    if(q30_xpos != Q30_NO_POS)
    {
        Xwpn = Bweapon(q30_xpos);
        directItemX = directItem;
    }

    if(q30_ypos != Q30_NO_POS)
    {
        Ywpn = Bweapon(q30_ypos);
        directItemY = directItem;
    }
}

// init_game: the X and Y buttons (2.55/3.0, the quest rules that use them) take the save's slots.
// (Under q30_old_movepos_buttons, q30_old_init_buttons sets all four instead.)
void q30_load_extra_buttons()
{
    q30_forced_awpn = q30_forced_bwpn = q30_forced_xwpn = q30_forced_ywpn = -1;
    Xwpn = Ywpn = 0;
    directItemX = directItemY = -1;
    q30_xpos = q30_ypos = Q30_NO_POS;

    if(!q30_use_x_button() && !q30_use_y_button())
        return;

    q30_xpos = (game->get_generic(Q30_GEN_XPOS) + 255) & 0xFF;
    q30_ypos = (game->get_generic(Q30_GEN_YPOS) + 255) & 0xFF;

    const int keep = directItem;    // (init_game reads B's directItem after this)
    q30_verify_extra_buttons();
    directItem = keep;
}

// init_game under q30_old_movepos_buttons (upstream's, with qr_OLD_SUBSCR): each button starts on
// its saved slot (a new game's on none) or the next slot movepos_legacy finds that the buttons set
// before it don't hold; without the X and Y buttons, B takes A's slot when it finds none. Nothing is
// checked yet, so a button left on none shows slot 0's item until it is (upstream's
// get_item_pos(0xFF >> 8)).
void q30_old_init_buttons(bool firstplay, bool usesaved)
{
    const bool use_x = q30_use_x_button(), use_y = q30_use_y_button(), sel_a = get_bit(quest_rules, qr_SELECTAWPN) != 0;
    const int sa = usesaved ? game->awpn : 0xFF, sb = usesaved ? game->bwpn : 0xFF;
    // (a new game's X and Y are on none first, whatever the checks before this did; init_game
    // sets its A and B so)
    const int sx = usesaved && !firstplay ? q30_saved_extra_pos(true) : 0xFF;
    const int sy = usesaved && !firstplay ? q30_saved_extra_pos(false) : 0xFF;
    int apos = 0xFF, bpos;

    q30_forced_awpn = q30_forced_bwpn = q30_forced_xwpn = q30_forced_ywpn = -1;
    Xwpn = Ywpn = 0;
    directItemX = directItemY = -1;
    q30_xpos = q30_ypos = Q30_NO_POS;

    if(sel_a)
        apos = q30_old_btn_movepos(SEL_VERIFY_RIGHT, sa, 0xFF, 0xFF, 0xFF);

    bpos = q30_old_btn_movepos(SEL_VERIFY_RIGHT, sb, apos, 0xFF, 0xFF);

    if(use_x || use_y)
    {
        if(use_x)
            q30_xpos = q30_old_btn_movepos(SEL_VERIFY_RIGHT, sx, apos, bpos, 0xFF);

        if(use_y)
            q30_ypos = q30_old_btn_movepos(SEL_VERIFY_RIGHT, sy, apos, bpos, q30_xpos);
    }
    else if(sel_a && bpos == 0xFF)
    {
        bpos = apos;
        apos = 0xFF;
    }

    if(sel_a)
    {
        Awpn = q30_old_btn_item(apos == 0xFF ? 0 : apos);
        directItemA = directItem;
    }
    else
    {
        directItem = -1;
        directItemA = -1;
        Awpn = selectSword();
    }

    game->awpn = apos;
    game->bwpn = bpos;

    if(use_x)
    {
        Xwpn = q30_old_btn_item(q30_xpos == 0xFF ? 0 : q30_xpos);
        directItemX = directItem;
    }

    if(use_y)
    {
        Ywpn = q30_old_btn_item(q30_ypos == 0xFF ? 0 : q30_ypos);
        directItemY = directItem;
    }

    if(use_x || use_y)
        q30_store_extra_buttons();

    Bwpn = q30_old_btn_item(bpos == 0xFF ? 0 : bpos);
    directItemB = directItem;

    if(getenv("ZC_Q30_BTNSEL"))     // diagnostics only
        al_trace("q30 btnsel: old init (dmap %d active subscreen %d): A pos %d, B pos %d, X pos %d, Y pos %d\n",
                 get_currdmap(), (int)DMaps[get_currdmap()].active_subscreen, game->awpn, game->bwpn, q30_xpos, q30_ypos);
}

void q30_select_next_button_item(bool x, int type)
{
    if(!(x ? q30_use_x_button() : q30_use_y_button()))
        return;

    if(q30_paged_buttons())     // (newer subscreens: on its own page, upstream's selectNextXWpn)
    {
        q30_btn_shift(x ? Q30_BTN_X : Q30_BTN_Y, type, false);
        return;
    }

    if(q30_old_movepos_buttons())   // (upstream's selectNextXWpn, selectNextYWpn)
    {
        q30_xpos = q30_saved_extra_pos(true);
        q30_ypos = q30_saved_extra_pos(false);

        if(x)
            q30_old_btn_check(type, q30_xpos, Xwpn, directItemX, game->bwpn, q30_old_cond_a(), q30_old_cond_y());
        else
            q30_old_btn_check(type, q30_ypos, Ywpn, directItemY, game->bwpn, q30_old_cond_x(), q30_old_cond_a());

        q30_store_extra_buttons();
        return;
    }

    const int ret = selectWpn_new(type, x ? q30_xpos : q30_ypos, game->bwpn);
    q30_set_button_slot(x, Bweapon(ret), ret, directItem);
}

bool q30_sub_object_shown(const subscreen_group *g, int i);    // q30_scripts_subscr.h

int selectWpn_new(int type, int startpos, int forbiddenpos, bool any_stop)
{
    //what will be returned when all else fails.
    //don't return the forbiddenpos... no matter what -DD
    
    int failpos(0);
    
    if(startpos == forbiddenpos)
        failpos = 0xFF;
    else failpos = startpos;
    
    // verify startpos
    if(startpos < 0 || startpos >= 0xFF)
        startpos = 0;
        
    if(current_subscreen_active == NULL)
        return failpos;
        
    if(type==SEL_VERIFY_RIGHT || type==SEL_VERIFY_LEFT)
    {
        int wpn = Bweapon(startpos);
        
        if(wpn != 0 && startpos != forbiddenpos)
        {
            return startpos;
        }
    }
    
    int p=-1;
    int curpos = startpos;
    int firstValidPos=-1;
    
    for(int i=0; current_subscreen_active->objects[i].type!=ssoNULL; ++i)
    {
        if(current_subscreen_active->objects[i].type==ssoCURRENTITEM)
        {
            if(firstValidPos==-1 && current_subscreen_active->objects[i].d3>=0)
            {
                firstValidPos=i;
            }
            
            if(current_subscreen_active->objects[i].d3==curpos)
            {
                p=i;
                break;
            }
        }
    }
    
    if(p == -1)
    {
        //can't find the current position
        // Switch to a valid weapon if there is one; otherwise,
        // the selector can simply disappear
        if(firstValidPos>=0)
        {
            return current_subscreen_active->objects[firstValidPos].d3;
        }
        //FAILURE
        else
        {
            return failpos;
        }
    }
    
    //remember we've been here
    set<int> oldPositions;
    oldPositions.insert(curpos);
    
    //1. Perform any shifts required by the above
    //2. If that's not possible, go to position 1 and reset the b weapon.
    //2a.  -if we arrive at a position we've already visited, give up and stay there
    //3. Get the weapon at the new slot
    //4. If it's not possible, go to step 1.
    
    for(;;)
    {
        //shift
        switch(type)
        {
        case SEL_LEFT:
        case SEL_VERIFY_LEFT:
            curpos = current_subscreen_active->objects[p].d6;
            break;
            
        case SEL_RIGHT:
        case SEL_VERIFY_RIGHT:
            curpos = current_subscreen_active->objects[p].d7;
            break;
            
        case SEL_DOWN:
            curpos = current_subscreen_active->objects[p].d5;
            break;
            
        case SEL_UP:
            curpos = current_subscreen_active->objects[p].d4;
            break;
        }
        
        //find our new position
        p = -1;
        
        for(int i=0; current_subscreen_active->objects[i].type!=ssoNULL; ++i)
        {
            if(current_subscreen_active->objects[i].type==ssoCURRENTITEM)
            {
                if(current_subscreen_active->objects[i].d3==curpos)
                {
                    p=i;
                    break;
                }
            }
        }
        
        if(p == -1)
        {
            //can't find the current position
            //FAILURE
            return failpos;
        }
        
        //if we've already been here, give up
        if(oldPositions.find(curpos) != oldPositions.end())
        {
            return failpos;
        }
        
        //else, remember we've been here
        oldPositions.insert(curpos);
        
        //see if this weapon is acceptable
        //(a 3.0 widget whose display conditions don't hold isn't a stop: q30_sub_object_shown)
        if((Bweapon(curpos) != 0 || any_stop) && curpos != forbiddenpos && q30_sub_object_shown(current_subscreen_active, p))
            return curpos;
            
        //keep going otherwise
    }
}

// Select the sword for the A button if the 'select A button weapon' quest rule isn't set.
int selectSword()
{
    int ret = current_item_id(itype_sword);
    
    if(ret == -1)
        ret = 0;
        
    return ret;
}

// Used for the 'Pickup Hearts' item pickup condition.
bool canget(int id)
{
    return id>=0 && (game->get_maxlife()>=(itemsbuf[id].pickup_hearts*zc_hp_per_heart()));
}

void dospecialmoney(int index)
{
    int tmp=currscr>=128?1:0;
    int priceindex = ((item*)items.spr(index))->PriceIndex;
    
    switch(tmpscr[tmp].room)
    {
    case rINFO:                                             // pay for info
        if(prices[priceindex]!=100000 ) // 100000 is a placeholder price for free items
        {
            if (game->get_spendable_rupies() < abs(prices[priceindex]) && !current_item_power(itype_wallet))
                return;
                
            if(!current_item_power(itype_wallet))
	    {
                game->change_drupy(-abs(prices[priceindex]));
	    }
	    if ( current_item_power(itype_wallet)>0 )
	    {
		 game->change_drupy(0);   
	    }
        }
        rectfill(msgdisplaybuf, 0, 0, msgdisplaybuf->w, 80, 0);
        donewmsg(q30_room_info(tmpscr[tmp].catchall).str[priceindex]);
        q30_msg_from_return_screen();
        clear_bitmap(pricesdisplaybuf);
        set_clip_state(pricesdisplaybuf, 1);
        items.del(0);
        
        for(int i=0; i<items.Count(); i++)
            ((item*)items.spr(i))->pickup=ipDUMMY;
            
        // Prevent the prices from being displayed anymore
        for(int i=0; i<3; i++)
        {
            prices[i] = 0;
        }
        
        break;
        
    case rMONEY:                                            // secret money
    {
        ((item*)items.spr(0))->pickup = ipDUMMY;

        prices[0] = tmpscr[tmp].catchall;
        if (!current_item_power(itype_wallet))
            game->change_drupy(prices[0]);

        putprices(false);
        setmapflag();
        break;
    }
        
    case rGAMBLE:                                           // gamble
    {
        if(game->get_spendable_rupies()<10 && !current_item_power(itype_wallet)) return;
        
        unsigned si=(zc_game_rand()%24)*3;
        
        for(int i=0; i<3; i++)
            prices[i]=gambledat[si++];
            
        game->change_drupy(prices[priceindex]);
        putprices(true);
        
        for(int i=1; i<4; i++)
            ((item*)items.spr(i))->pickup=ipDUMMY;
    }
    break;
    
    case rBOMBS:
	{
        if(game->get_spendable_rupies()<abs(tmpscr[tmp].catchall) && !current_item_power(itype_wallet))
            return;
        
		int price = -abs(tmpscr[tmp].catchall);
		int wmedal = current_item_id(itype_wealthmedal);
		if(wmedal >= 0)
		{
			if(itemsbuf[wmedal].flags & ITEM_FLAG1)
				price*=(itemsbuf[wmedal].misc1/100.0);
			else
				price+=itemsbuf[wmedal].misc1;
		}
		
        game->change_drupy(price);
        setmapflag();
        game->change_maxbombs(4);
        game->set_bombs(game->get_maxbombs());
        {
            int div = zinit.bomb_ratio;
            
            if(div > 0)
                game->change_maxcounter(4/div, 6);
        }
        
        //also give Link an actual Bomb item
        for(int i=0; i<q30_items_end(); i++)
        {
            if(itemsbuf[i].family == itype_bomb && itemsbuf[i].fam_type == 1)
                getitem(i, true);
        }
        
        ((item*)items.spr(index))->pickup=ipDUMMY+ipFADE;
        fadeclk=66;
        dismissmsg();
        clear_bitmap(pricesdisplaybuf);
        set_clip_state(pricesdisplaybuf, 1);
        //    putscr(scrollbuf,0,0,tmpscr);
        verifyBothWeapons();
        break;
	}
        
    case rARROWS:
	{
        if(game->get_spendable_rupies()<abs(tmpscr[tmp].catchall) && !current_item_power(itype_wallet))
            return;
            
        int price = -abs(tmpscr[tmp].catchall);
		int wmedal = current_item_id(itype_wealthmedal);
		if(wmedal >= 0)
		{
			if(itemsbuf[wmedal].flags & ITEM_FLAG1)
				price*=(itemsbuf[wmedal].misc1/100.0);
			else
				price+=itemsbuf[wmedal].misc1;
		}
		
        game->change_drupy(price);
        setmapflag();
        game->change_maxarrows(10);
        game->set_arrows(game->get_maxarrows());
        ((item*)items.spr(index))->pickup=ipDUMMY+ipFADE;
        fadeclk=66;
        dismissmsg();
        clear_bitmap(pricesdisplaybuf);
        set_clip_state(pricesdisplaybuf, 1);
        //    putscr(scrollbuf,0,0,tmpscr);
        verifyBothWeapons();
        break;
	}
        
    case rSWINDLE:
        if(items.spr(index)->id==iRupy)
        {
            if(game->get_spendable_rupies()<abs(tmpscr[tmp].catchall) && !current_item_power(itype_wallet))
                return;
                
            game->change_drupy(-abs(tmpscr[tmp].catchall));
        }
        else
        {
            if(game->get_maxlife()<=zc_hp_per_heart())
                return;
                
            game->set_life(zc_max(game->get_life()-zc_hp_per_heart(),0));
            game->set_maxlife(zc_max(game->get_maxlife()-zc_hp_per_heart(),(zc_hp_per_heart())));
        }
        
        setmapflag();
        ((item*)items.spr(0))->pickup=ipDUMMY+ipFADE;
        ((item*)items.spr(1))->pickup=ipDUMMY+ipFADE;
        fadeclk=66;
        dismissmsg();
        clear_bitmap(pricesdisplaybuf);
        set_clip_state(pricesdisplaybuf, 1);
        //    putscr(scrollbuf,0,0,tmpscr);
        break;
    }
}

// ZC_Q30_ITEMDUMP=1: where a newer quest uses its items 256 and up (screens, special item rooms,
// shops, drop sets, subscreen slots), those items, and screens placing items that have their own
// sprite sizes, logged as the quest loads (q255_core.cpp)
void q30_high_items_survey()
{
    if(!getenv("ZC_Q30_ITEMDUMP") || quest_header_zelda_version < 0x255)
        return;

    al_trace("q30 itemdump: items end %d\n", q30_items_end());

    // items with a passive script; a starting one's resetItems leaves to start with the game
    // (q30_getitem_starting)
    for(int id = 0; id < q30_items_end(); ++id)
    {
        const std::vector<int> &high = q30_init_high_items();
        const bool starting = id < MAXITEMS ? zinit.items[id] != 0 : std::find(high.begin(), high.end(), id) != high.end();

        if(q30_item_has_passive_script(id))
            al_trace("q30 itemdump: passive script item %d '%s' script %d%s\n", id, q30_item_name(id), (int)itemsbuf[id].script,
                     (starting && (itemsbuf[id].flags & ITEM_GAMEDATA)) ? " (a starting item)" : "");
    }

    for(int id = MAXITEMS; id < q30_items_end(); ++id)
    {
        const itemdata &it = itemsbuf[id];
        long pickup = 0;
        int mode = 0, pstr = 0, psf = 0;
        q30_item_pickup_info(id, &pickup, &mode, &pstr, &psf);

        if(q30_item_name(id)[0] || it.tile)
            al_trace("q30 itemdump: item %d '%s' family %ld level %d flags %x counter %d amount %x setmax %d max %d script %d collect %d pstring %d tile %ld\n",
                     id, q30_item_name(id), q30_item_family(id), it.fam_type, it.flags, (int)it.count, it.amount, it.setmax, it.max,
                     it.script, it.collect_script, pstr, (long)it.tile);
    }

    for(size_t n = 0; n < TheMaps.size(); ++n)
    {
        const mapscr &m = TheMaps[n];

        if(!(m.valid & mVALID))
            continue;

        if(m.hasitem && mapscr_item(&m) >= MAXITEMS)
            al_trace("q30 itemdump: map %d screen 0x%02X item %d hasitem %d\n", (int)(n / MAPSCRS) + 1, (int)(n % MAPSCRS), mapscr_item(&m), m.hasitem);

        bool q30_item_has_size(int item);   // q30_triggers.cpp

        if(m.hasitem && q30_item_has_size(mapscr_item(&m)))
        {
            int dm = 0;     // a DMap showing that map, to start a test there

            while(dm < MAXDMAPS - 1 && DMaps[dm].map != (int)(n / MAPSCRS))
                ++dm;

            al_trace("q30 itemdump: map %d screen 0x%02X sized item %d at %d,%d (dmap %d xoff %d)\n", (int)(n / MAPSCRS) + 1, (int)(n % MAPSCRS),
                     mapscr_item(&m), m.itemx, m.itemy, dm, DMaps[dm].xoff);
        }

        if((m.room == rSP_ITEM || m.room == rGRUMBLE) && m.catchall >= MAXITEMS)
            al_trace("q30 itemdump: map %d screen 0x%02X room %d item %d\n", (int)(n / MAPSCRS) + 1, (int)(n % MAPSCRS), m.room, m.catchall);
    }

    for(int s = 0; s < 256; ++s)
        for(int j = 0; j < 3; ++j)
            if(q30_shop_item(s, j) >= MAXITEMS)
                al_trace("q30 itemdump: shop %d slot %d item %d price %d\n", s, j, q30_shop_item(s, j), QMisc.shop[s].price[j]);

    for(int d = 0; d < MAXITEMDROPSETS; ++d)
        for(int j = 0; j < 10; ++j)
            if(item_drop_sets[d].item[j] >= MAXITEMS && item_drop_sets[d].chance[j + 1])
                al_trace("q30 itemdump: dropset %d slot %d item %d chance %d\n", d, j, item_drop_sets[d].item[j], item_drop_sets[d].chance[j + 1]);

    for(int n = 0; n < MAXCUSTOMSUBSCREENS; ++n)
        for(int m = 0; m < MAXSUBSCREENITEMS && custom_subscreen[n].objects[m].type; ++m)
        {
            const subscreen_object &o = custom_subscreen[n].objects[m];

            if(o.type == ssoCURRENTITEM && o.d8 > MAXITEMS)
                al_trace("q30 itemdump: subscreen %d object %d slot item %d\n", n, m, o.d8 - 1);

            // a slot naming a bomb or super bomb item (q30_subscreen_item's check_bomb), with the
            // rules that decide when it shows
            if(o.type == ssoCURRENTITEM && o.d8 > 0 && o.d8 <= q30_items_end() &&
               (q30_item_family(o.d8 - 1) == itype_bomb || q30_item_family(o.d8 - 1) == itype_sbomb))
                al_trace("q30 itemdump: subscreen %d object %d bomb slot item %d at %d,%d (broken ammo costs %d, never disable ammo %d)\n",
                         n, m, o.d8 - 1, o.x, o.y, q30_compat_rule(433) ? 1 : 0, q30_quest_rule(161) ? 1 : 0);
            else if((o.type == ssoCOUNTER || o.type == ssoCOUNTERS) && o.d10 >= MAXITEMS)
                al_trace("q30 itemdump: subscreen %d object %d counter infinite item %d\n", n, m, o.d10);
        }
}

// resetItems (init.cpp) gives the starting items through here: getitem(id, true), but a 2.55/3.0
// item's passive script doesn't run yet, as upstream's resetItems asks getitem(id, true, false).
// A new game's zasm30_items_init starts it with the game (in play, the item engine's next turn),
// once the script RAM is set up. Only that item waits: the items a starting bundle hands over
// run theirs, as upstream's bundle asks getitem(id, true, true). 2.53 quests run no passive
// scripts, so for them this is getitem(id, true).
static bool q30_starting_item = false;     // read and cleared as getitem starts

void q30_getitem_starting(int id)
{
    q30_starting_item = true;
    getitem(id, true);
    q30_starting_item = false;
}

// A 2.55/3.0 quest's items numbered 256 and up at a new game (resetItems, init.cpp), as
// upstream's resetItems treats every item: a starting one that sets the game's data is got
// (getitem: its counters, its class's lower levels), every other one isn't owned.
void q30_reset_high_items(gamedata *g)
{
    const std::vector<int> &ids = q30_init_high_items();

    for(int id = MAXITEMS; id < q30_items_end(); ++id)
    {
        const bool starting = std::find(ids.begin(), ids.end(), id) != ids.end();

        if(starting && (itemsbuf[id].flags & ITEM_GAMEDATA))
        {
            if(!g->get_item(id))
                q30_getitem_starting(id);

            static const bool trace = getenv("ZC_Q30_TRACE") != NULL;
            const itemdata &it = itemsbuf[id];
            if(trace)
                al_trace("q30 items: starting item %d '%s': counter %d (now %d, drain %d, max %d), amount %x\n", id, q30_item_name(id),
                     (int)it.count, it.count >= 0 ? (int)g->get_counter(it.count) : 0, it.count >= 0 ? (int)g->get_dcounter(it.count) : 0,
                     it.count >= 0 ? (int)g->get_maxcounter(it.count) : 0, (unsigned)it.amount);
        }
        else
            g->set_item_no_flush(id, false);
    }
}

// What an item he already has becomes when it's one that combines: the next of its class (with
// qr_ITEMCOMBINE_CONTINUOUS, up to the first he hasn't got).
static int q30_combined_item(int id)
{
    while((itemsbuf[id].flags & ITEM_COMBINE) && game->get_item(id))
    {
        const long family = q30_item_family(id);
        int next = -1;

        for(int i = 0; i < q30_items_end(); ++i)
            if(q30_item_family(i) == family && itemsbuf[i].fam_type > itemsbuf[id].fam_type
                    && (next < 0 || itemsbuf[i].fam_type <= itemsbuf[next].fam_type))
                next = i;

        if(next < 0)
            break;

        id = next;

        if(!q30_quest_rule(260))
            break;
    }

    return id;
}

// The level a level key is for (upstream: with flag 1 the one in attribute 1).
static int q30_key_level(int id)
{
    return (q30_active() && (itemsbuf[id].flags & ITEM_FLAG1)) ? vbound((int)itemsbuf[id].misc1, 0, MAXLEVELS-1) : dlevel;
}

void getitem(int id, bool nosound)
{
    const bool run_passive = !q30_starting_item;   // false: a starting item (q30_getitem_starting)
    q30_starting_item = false;                      // (a bundle's items below are got as usual)

    if(id<0)
    {
        return;
    }

    if(q30_quest_rule(261))     // qr_SCC_ITEM_COMBINES_ITEMS: whatever gives it, not only a pickup
        id = q30_combined_item(id);

    // A newer quest's bottle filler pours its bottle type (misc1) into an empty bottle.
    if(q30_active() && q30_item_family(id) == 271 && itemsbuf[id].misc1)
        q30_fill_bottle((int)itemsbuf[id].misc1);

    // A progressive item in a newer quest gives the first of its items that he hasn't got.
    if(q30_active() && q30_item_family(id) == 276)
    {
        const int next = q30_progressive_item(id);

        if(next > -1)
            getitem(next, nosound);
    }

    q30_ambush_item(id, true, int(Link.getX()), int(Link.getY()));

    // A bundle in a newer quest hands over each item it lists.
    if(q30_item_family(id) == 275)
    {
        static int depth = 0;       // bundles can list bundles, and a quest could make a loop

        if(depth < 8)
        {
            const itemdata &bundle = itemsbuf[id];
            const long ids[10] = { bundle.misc1, bundle.misc2, bundle.misc3, bundle.misc4, bundle.misc5,
                                   bundle.misc6, bundle.misc7, bundle.misc8, bundle.misc9, bundle.misc10 };
            ++depth;

            for(int q = 0; q < 10; ++q)
            {
                if(ids[q] < 0 || ids[q] >= q30_items_end())
                    continue;

                if((bundle.flags & ITEM_FLAG1) && itemsbuf[ids[q]].collect_script)
                    q30_run_collect_script(ids[q]);

                getitem(ids[q], true);
            }

            --depth;
        }
    }

    if(itemsbuf[id].family!=0xFF)
    {
        // (2.55/3.0: a Triforce piece with flag 8 is kept as equipment)
        if((q30_active() && itemsbuf[id].family == itype_triforcepiece) ? (itemsbuf[id].flags & Q30_ITEM_FLAG8) != 0
           : (itemsbuf[id].flags & ITEM_GAMEDATA && itemsbuf[id].family != itype_triforcepiece))
        {
            // Fix boomerang sounds.
            int itemid = current_item_id(itemsbuf[id].family);
            
            if(itemid>=0 && (itemsbuf[id].family == itype_brang || itemsbuf[id].family == itype_nayruslove
                             || itemsbuf[id].family == itype_hookshot || itemsbuf[id].family == itype_cbyrna)
                    && sfx_allocated(itemsbuf[itemid].usesound)
                    && itemsbuf[id].usesound != itemsbuf[itemid].usesound)
            {
                stop_sfx(itemsbuf[itemid].usesound);
                cont_sfx(itemsbuf[id].usesound);
            }
            
            // (2.55/3.0's qr_KEEPOLD_APPLIES_RETROACTIVELY: not under a better one that doesn't keep the old ones)
            if(!q30_quest_rule(267) || itemid<0 || itemsbuf[itemid].fam_type<=itemsbuf[id].fam_type || (itemsbuf[itemid].flags & ITEM_KEEPOLD))
            {
                game->set_item(id,true);
                q30_passive_item_script(id, run_passive);
            }

            if(!(itemsbuf[id].flags & ITEM_KEEPOLD))
            {
                // (2.55/3.0: lower ones always go, unless qr_BROKEN_KEEPOLD_FLAG)
                if(!q30_version_rule(266) || current_item(itemsbuf[id].family)<itemsbuf[id].fam_type)
                {
                    removeLowerLevelItemsOfFamily(game,itemsbuf,itemsbuf[id].family, itemsbuf[id].fam_type);
                }
            }
            
            // NES consistency: replace all flying boomerangs with the current boomerang.
            if(itemsbuf[id].family==itype_brang)
                for(int i=0; i<Lwpns.Count(); i++)
                {
                    weapon *w = ((weapon*)Lwpns.spr(i));
                    
                    if(w->id==wBrang)
                    {
                        w->LOADGFX(itemsbuf[id].wpn);
                    }
                }
        }
        
        if(itemsbuf[id].count!=-1)
        {
            if(itemsbuf[id].setmax)
            {
                // Bomb bags are a special case; they may be set not to increase super bombs
                if(itemsbuf[id].family==itype_bombbag && itemsbuf[id].count==2 && (itemsbuf[id].flags&16)==0)
                {
                    int max = game->get_maxbombs();
                    
                    if(max<itemsbuf[id].max) max=itemsbuf[id].max;
                    
                    game->set_maxbombs(zc_min(game->get_maxbombs()+itemsbuf[id].setmax,max), false);
                }
                else
                {
                    int max = game->get_maxcounter(itemsbuf[id].count);
                    
                    if(max<itemsbuf[id].max) max=itemsbuf[id].max;
                    
                    game->set_maxcounter(zc_min(game->get_maxcounter(itemsbuf[id].count)+itemsbuf[id].setmax,max), itemsbuf[id].count);
                }
            }
            
            // Amount is an unsigned short, but the range is -9999 to 16383
            // -1 is actually 16385 ... -9999 is 26383, and 0x8000 means use the drain counter
            if(itemsbuf[id].amount&0x3FFF)
            {
                if(itemsbuf[id].amount&0x8000)
                    game->set_dcounter(
                        game->get_dcounter(itemsbuf[id].count)+((itemsbuf[id].amount&0x4000)?-(itemsbuf[id].amount&0x3FFF):itemsbuf[id].amount&0x3FFF), itemsbuf[id].count);
                else
                {
                    if(itemsbuf[id].amount>=16385 && game->get_counter(0)<=itemsbuf[id].amount-16384)
                        game->set_counter(0, itemsbuf[id].count);
                    else
                        // This is too confusing to try and change...
                        game->set_counter(zc_min(game->get_counter(itemsbuf[id].count)+((itemsbuf[id].amount&0x4000)?-(itemsbuf[id].amount&0x3FFF):itemsbuf[id].amount&0x3FFF),game->get_maxcounter(itemsbuf[id].count)), itemsbuf[id].count);
                }
            }
        }
    }
    
    // 2.55/3.0: the level items (map, compass, boss key, ...) an item of any class gives, on a level of its own
    if(q30_active() && q30_item_rec(id) && q30_item_rec(id)->pickup_litems)
    {
        const Q30ItemRec *rec = q30_item_rec(id);
        const int lvl = rec->pickup_litem_level < 0 ? dlevel : zc_min((int)rec->pickup_litem_level, MAXLEVELS-1);
        q30_set_level_items(lvl, q30_level_items(lvl) | rec->pickup_litems);
    }

    if(itemsbuf[id].playsound&&!nosound)
    {
        sfx(itemsbuf[id].playsound);
    }
    
    //add lower-level items
    if(itemsbuf[id].flags&ITEM_GAINOLD)
    {
        for(int i=itemsbuf[id].fam_type-1; i>0; i--)
        {
            int potid = getItemID(itemsbuf, itemsbuf[id].family, i);
            
            if(potid != -1)
            {
                game->set_item(potid, true);
            }
        }
    }
    
    switch(itemsbuf[id].family)
    {
    case itype_clock:
    {
        // (2.55/3.0: flag 1, only used from a button; flag 2, not while one runs)
        if(q30_active() && ((itemsbuf[id].flags & ITEM_FLAG1) || ((itemsbuf[id].flags & ITEM_FLAG2) && clockclk)))
            break;

        setClock(watch=true);
        
        for(int i=0; i<eMAXGUYS; i++)
            clock_zoras[i]=0;
            
        clockclk=itemsbuf[id].misc1;

        if(q30_active())
            sfx(itemsbuf[id].usesound);
    }
    break;
    
    case itype_lkey:
    {
        const int lvl = q30_key_level(id);

        if(game->lvlkeys[lvl]<255) game->lvlkeys[lvl]++;
        
        break;
    }
        
    case itype_ring:
    case itype_magicring:
        if((get_bit(quest_rules,qr_OVERWORLDTUNIC) != 0) || (currscr<128 || dlevel))
        {
            ringcolor(false);
        }
        
        break;
        
    case itype_whispring:
    {
        if(itemsbuf[id].flags & ITEM_FLAG1)
        {
            if(LinkSwordClk()==-1) setSwordClk(150);  // Let's not bother applying the divisor.
            
            if(LinkItemClk()==-1) setItemClk(150);  // Let's not bother applying the divisor.
        }
        
        if(itemsbuf[id].power==0)
        {
            setSwordClk(0);
            setItemClk(0);

            if(q30_active())
                q30_shield_jinx_reset(true);
        }
        
        break;
    }
    
    
    case itype_map:
        game->lvlitems[dlevel]|=liMAP;
        break;
        
    case itype_compass:
        game->lvlitems[dlevel]|=liCOMPASS;
        break;
        
    case itype_bosskey:
        game->lvlitems[dlevel]|=liBOSSKEY;
        break;
        
    case itype_fairy:
    
        game->set_life(zc_min(game->get_life()+(itemsbuf[id].flags&ITEM_FLAG1 ?(int)(game->get_maxlife()*(itemsbuf[id].misc1/100.0)):((itemsbuf[id].misc1*zc_hp_per_heart()))),game->get_maxlife()));
        game->set_magic(zc_min(game->get_magic()+(itemsbuf[id].flags&ITEM_FLAG2 ?(int)(game->get_maxmagic()*(itemsbuf[id].misc2/100.0)):((itemsbuf[id].misc2*zc_mp_per_block()))),game->get_maxmagic()));
        break;
        
    case itype_heartpiece:
        game->change_HCpieces(1);
        
        if(game->get_HCpieces()<game->get_hcp_per_hc())
            break;
            
        game->set_HCpieces(0);
        
        for(int i=0; i<q30_items_end(); i++)
        {
            if(itemsbuf[i].family == itype_heartcontainer)
            {
                getitem(i);
                break;
            }
        }
        
        break;
        
    case itype_killem:
        if(q30_active() && (itemsbuf[id].flags & ITEM_FLAG1))   // 2.55/3.0: only used from a button
            break;

        kill_em_all();

        if(q30_active())
            sfx(itemsbuf[id].usesound);

        break;
    }
    
    update_subscreens();
    load_Sitems(&QMisc);
    verifyBothWeapons();
}

void takeitem(int id)
{
    if(q30_active())
    {
        if(id < 0)
            return;

        // 2.55/3.0: with a bundle go the items it lists, with a progressive item the last one he got of it
        static int depth = 0;       // (as in getitem)

        if(depth < 8 && (q30_item_family(id) == 275 || q30_item_family(id) == 276))
        {
            const itemdata &it = itemsbuf[id];
            long ids[10] = { it.misc1, it.misc2, it.misc3, it.misc4, it.misc5, it.misc6, it.misc7, it.misc8, it.misc9, it.misc10 };
            const bool bundle = q30_item_family(id) == 275;

            if(!bundle)
                ids[0] = q30_progressive_item(id, true);

            ++depth;

            for(int q = 0; q < (bundle ? 10 : 1); ++q)
                if(ids[q] >= 0 && ids[q] < q30_items_end())
                    takeitem((int)ids[q]);

            --depth;
        }
    }

    game->set_item(id, false);
    
    /* Lower the counters! */
    if(itemsbuf[id].count!=-1)
    {
        if(itemsbuf[id].setmax)
        {
            game->set_maxcounter(game->get_maxcounter(itemsbuf[id].count)-itemsbuf[id].setmax, itemsbuf[id].count);
        }
        
        if(itemsbuf[id].amount&0x3FFF)
        {
            if(itemsbuf[id].amount&0x8000)
                game->set_dcounter(game->get_dcounter(itemsbuf[id].count)-((itemsbuf[id].amount&0x4000)?-(itemsbuf[id].amount&0x3FFF):itemsbuf[id].amount&0x3FFF), itemsbuf[id].count);
            else game->set_counter(game->get_counter(itemsbuf[id].count)-((itemsbuf[id].amount&0x4000)?-(itemsbuf[id].amount&0x3FFF):itemsbuf[id].amount&0x3FFF), itemsbuf[id].count);
        }
    }
    
    switch(itemsbuf[id].family)
    {
        // NES consistency: replace all flying boomerangs with the current boomerang.
    case itype_brang:
        if(current_item(itype_brang) && (!q30_active() || current_item_id(itype_brang) > -1)) for(int i=0; i<Lwpns.Count(); i++)
            {
                weapon *w = ((weapon*)Lwpns.spr(i));
                
                if(w->id==wBrang)
                {
                    w->LOADGFX(q30_item_data(current_item_id(itype_brang)).wpn);
                }
            }
            
        break;
        
    case itype_heartpiece:
        if(game->get_maxlife()>zc_hp_per_heart())
        {
            if(game->get_HCpieces()==0)
            {
                game->set_HCpieces(game->get_hcp_per_hc());

                if(q30_active())    // (upstream's heart_container_id: the quest's first one)
                {
                    int hc = 0;

                    while(hc < q30_items_end() && itemsbuf[hc].family != itype_heartcontainer)
                        ++hc;

                    if(hc < q30_items_end())
                        takeitem(hc);
                }
                else
                    takeitem(iHeartC);
            }
            
            game->change_HCpieces(-1);
        }
        
        break;
        
    case itype_map:
        game->lvlitems[dlevel]&=~liMAP;
        break;
        
    case itype_compass:
        game->lvlitems[dlevel]&=~liCOMPASS;
        break;
        
    case itype_bosskey:
        game->lvlitems[dlevel]&=~liBOSSKEY;
        break;
        
    case itype_lkey:
        if(game->lvlkeys[q30_key_level(id)]) game->lvlkeys[q30_key_level(id)]--;
        
        break;

    case itype_ring:
        if(q30_active() && ((get_bit(quest_rules,qr_OVERWORLDTUNIC) != 0) || (currscr<128 || dlevel)))
            ringcolor(false);

        break;
    }
}

void q30_autograb_take();      // q30_triggers.cpp: the triggers' auto-grabbed items

// Attempt to pick up an item. (-1 = check items touching Link.)
void LinkClass::checkitems(int index)
{
    int tmp=currscr>=128?1:0;

    if(index==-1)
    {
        q30_autograb_take();    // (2.55/3.0: those first, as upstream's force-grabbed items)

        int ibx, iby, ibw, ibh;

        if(q30_item_box(bigHitbox, &ibx, &iby, &ibw, &ibh))     // newer quests: Link's item box
        {
            index=items.hit(x+ibx,y-q30_fz()+iby,z,ibw,ibh,1);
        }
        else if(diagonalMovement)
        {
            index=items.hit(x,y+(bigHitbox?0:8)-q30_fz(),z,6,6,1);
        }
        else index=items.hit(x,y+(bigHitbox?0:8)-q30_fz(),z,1,1,1);
    }
    
    if(index==-1 || q30_item_in_pit(items.spr(index)))
        return;
        
    // if (tmpscr[tmp].room==rSHOP && boughtsomething==true)
    //   return;
    
    int pickup = ((item*)items.spr(index))->pickup;
    int PriceIndex = ((item*)items.spr(index))->PriceIndex;
    int id2 = ((item*)items.spr(index))->id;
    // The room the item is in. In a 3.0 scrolling region that is the item's own screen (upstream's
    // item_scr): a shop's wares belong to the region's top-left screen, wherever Link stands.
    mapscr *q30_item_scr = &tmpscr[tmp];
    
    if(tmp==0)
    {
        int ox, oy;
        q30_item_scr = q30_region_sprite_home(items.spr(index)->getUID(), &ox, &oy);
    }

    if(getenv("ZC_EVENTLOG"))   // which item Link touched, where, and its hit box
    {
        const sprite *s = items.spr(index);
        al_trace("q30 pickup: item %d at %d,%d (box %d,%d %dx%d) pickup 0x%x, Link at %d,%d (frame %d)\n", id2, int(s->x), int(s->y),
                 int(s->hxofs), int(s->hyofs), int(s->hxsz), int(s->hysz), pickup, int(x), int(y), frame);
    }

    int q30_held = -1;          // 2.55/3.0: a progressive item is taken as the item it gives now

    if(q30_active() && q30_item_family(id2) == 276)
    {
        q30_held = q30_progressive_item(id2);

        if(q30_held > -1)
            id2 = q30_held;
    }

    // 2.55/3.0: the string it shows (a script may have given this one another)
    Q30PickupString q30_pstr = q30_item_string(id2, q30_held > -1 ? 0 : items.spr(index)->getUID());
    int q30_shop = -1;
    const bool q30_bottle_buy = (pickup&ipCHECK) && PriceIndex > -1 && q30_bottle_shop_here(&q30_shop);

    // 2.55+ bottle fillers, and what a bottle shop sells, need an empty bottle to go in
    if((q30_bottle_buy || (q30_active() && q30_item_family(id2) == 271)) && !q30_has_bottle(0))
        return;

    if((pickup&ipTIMER) && (((item*)items.spr(index))->clk2 < q30_item_spawn_flicker()) && !(q30_active() && (pickup&8192)))
        if((items.spr(index)->id!=iFairyMoving)&&(items.spr(index)->id!=iFairyMoving))
            // wait for it to stop flashing, doesn't check for other items yet
            return;
            
    if(pickup&ipENEMY)                                        // item was being carried by enemy
        if(more_carried_items()<=1)  // 1 includes this own item.
            hasitem &= ~2;
            
    if(pickup&ipDUMMY)                                        // dummy item (usually a rupee)
    {
        if(pickup&ipMONEY)
            dospecialmoney(index);
            
        return;
    }
    
    if(get_bit(quest_rules,qr_HEARTSREQUIREDFIX) && !canget(id2))
        return;
        
    // (2.55/3.0: with qr_ITEMCOMBINE_CONTINUOUS up to the first one he hasn't got)
    for(bool again = true; again && (itemsbuf[id2].flags & ITEM_COMBINE) && (q30_active() ? game->get_item(id2) : current_item(itemsbuf[id2].family)==itemsbuf[id2].fam_type); )
        // Item upgrade routine.
    {
        int nextitem = -1;
        
        for(int i=0; i<q30_items_end(); i++)
        {
            // Find the item which is as close to this item's fam_type as possible.
            if(itemsbuf[i].family==itemsbuf[id2].family && itemsbuf[i].fam_type>itemsbuf[id2].fam_type
                    && (nextitem>-1 ? itemsbuf[i].fam_type<=itemsbuf[nextitem].fam_type : true))
            {
                nextitem = i;
            }
        }
        
        again = nextitem>-1 && q30_quest_rule(260);

        if(nextitem>-1)
        {
            id2 = nextitem;

            if(q30_quest_rule(259))     // qr_ITEMCOMBINE_NEW_PSTR
                q30_pstr = q30_item_string(id2, 0);
        }
    }
    
    if(pickup&ipCHECK)                                        // check restrictions
        switch(q30_item_scr->room)
        {
        case rSP_ITEM:                                        // special item
            if(!canget(id2)) // These ones always need the Hearts Required check
                return;
                
            break;
            
        case rP_SHOP:                                         // potion shop
            if(msg_active)
                return;
                
        case rSHOP:                                           // shop
            if(prices[PriceIndex]!=100000) // 100000 is a placeholder price for free items
            {
                if(game->get_spendable_rupies()<abs(prices[PriceIndex]) && !current_item_power(itype_wallet))
                    return;
                
                if(!current_item_power(itype_wallet))
		{
                    game->change_drupy(-abs(prices[PriceIndex]));
		}
		 if(current_item_power(itype_wallet))
		{
                    game->change_drupy(0);
		}
            }
            boughtsomething=true;
            //make the other shop items untouchable after
            //you buy something
            int count = 0;
            
            for(int i=0; i<3; i++)
            {
                if(q30_room_shop(q30_item_scr->catchall).hasitem[i] != 0)
                {
                    ++count;
                }
            }
            
            for(int i=0; i<items.Count(); i++)
            {
                if(((item*)items.spr(i))->PriceIndex >-1 && i!=index)
                    ((item*)items.spr(i))->pickup=ipDUMMY+ipFADE;
            }

            break;
        }

    // 2.55+ bottle shop: pay, fill an empty bottle, and hold that bottle up (upstream's bottledummy)
    if(q30_bottle_buy)
    {
        if(prices[PriceIndex]!=100000) // 100000 is a placeholder price for free items
        {
            if(game->get_spendable_rupies()<abs(prices[PriceIndex]) && !current_item_power(itype_wallet))
                return;

            if(!current_item_power(itype_wallet))
                game->change_drupy(-abs(prices[PriceIndex]));
        }

        boughtsomething=true;

        for(int i=0; i<items.Count(); i++)
        {
            if(((item*)items.spr(i))->PriceIndex >-1 && i!=index)
                ((item*)items.spr(i))->pickup=ipDUMMY+ipFADE;
        }

        const Q30BottleShop *bs = q30_bottle_shop(q30_shop);
        int bottle = q30_bottle_item_for_slot(q30_fill_bottle(bs ? bs->fill[PriceIndex] : 0));

        if(bottle >= 0)
        {
            id2 = bottle;
            items.spr(index)->id = bottle;
        }

        pickup |= ipHOLDUP;
        q30_pstr.str = 0;       // upstream: no pickup string for a bottle bought
    }

    // 2.55+ quests: the COLLECT_ITEM generic script event (upstream HeroClass::checkitems). The
    // scripts it wakes may change the item and its pickup flags, or cancel the pickup.
    if(q30_generic_listening(Z30EV_COLLECT_ITEM))
    {
        const long uid = items.spr(index)->getUID();
        // item id, pickup flags, pickup string, string flags, nullify, the itemsprite, how (collected), the lweapon
        long ev[8] = { id2 * 10000L, pickup * 10000L, q30_pstr.str * 10000L, q30_pstr.flags * 10000L, 0, uid, 0, 0 };

        q30_throw_generic_event(Z30EV_COLLECT_ITEM, ev, 8);

        if(ev[4] || (index = q30_sprite_index(items, index, uid)) < 0)
            return;     // nullified, or the item is gone

        if(ev[0] / 10000 >= 0 && ev[0] / 10000 < q30_items_end())
            id2 = ev[0] / 10000;

        pickup = (pickup & (ipCHECK|ipDUMMY)) | (ev[1] / 10000);
        q30_pstr.str = ev[2] / 10000;
        q30_pstr.flags = ev[3] / 10000;
    }

    // (a 3.0 scrolling region: the state is its own screen's, as upstream's screen_spawned)
    const int q30_home = homescr;

    if(index >= 0 && index < items.Count() && q30_region_sprite_screen(items.spr(index)->getUID()) >= 0)
        homescr = q30_region_sprite_screen(items.spr(index)->getUID());

    if(pickup&ipONETIME)    // set mITEM for one-time-only items
    {
		setmapflag(mITEM);

		// WARNING - Item pickups are very volatile due to crazy compatability hacks, eg., supporting
		// broken behavior from early ZC versions. If you change things here please comment on it's purpose.

		// some old quests need picking up a screen item to also disable the BELOW flag (for hunger rooms, etc)
		// What is etc?! We need to check for every valid state here. ~Gleeok
		if(get_bit(quest_rules, qr_ITEMPICKUPSETSBELOW))
		{
			// Most older quests need one-time-pickups to not remove special items, etc.
			if(tmpscr->room==rGRUMBLE)
			{
				setmapflag(mBELOW);
			}
		}
    }
    else if(pickup&ipONETIME2)                                // set mBELOW flag for other one-time-only items
        setmapflag();

    homescr = q30_home;
    q30_item_pickup_secrets(pickup);    // 2.55/3.0: an item that triggers secrets when picked up

    if(itemsbuf[id2].collect_script)
    {
        q30_run_collect_script(id2);
    }

    q30_item_collected(items.spr(index)->getUID());
    getitem(id2, q30_item_quiet(items.spr(index)->getUID(), false));    // (2.55/3.0: itemsprite->NoSound)

    if(pickup&ipHOLDUP)
    {
        attackclk=0;
        reset_swordcharge();
        
        if(action!=swimming && !q30_is_side_swim())
            reset_hookshot();

        if(msg_onscreen)
        {
            dismissmsg();
        }
        
        clear_bitmap(pricesdisplaybuf);
        
        if(get_bit(quest_rules, qr_OLDPICKUP) || ((q30_item_scr->room==rSP_ITEM || q30_item_scr->room==rRP_HC || q30_item_scr->room==rTAKEONE) && (pickup&ipONETIME2))
           || (q30_quest_rule(301) && (q30_item_scr->room==rSHOP || (pickup&ipCHECK && q30_bottle_buy)) && (pickup&ipCHECK)))    // (qr_SHOP_ITEMS_VANISH)
        {
            fadeclk=66;
        }
        
        if(id2!=iBombs || (action==swimming && !q30_is_side_swim()) || get_bit(quest_rules,qr_BOMBHOLDFIX))
        {
            // don't hold up bombs unless swimming or the bomb hold fix quest rule is on
            if(action==swimming || q30_is_side_swim())     // (2.55/3.0: upstream's sidewaterhold)
            {
                action=waterhold1;
            }
            else
            {
                action=landhold1;
            }
            
            if(((item*)items.spr(index))->twohand)
            {
                if(action==waterhold1)
                {
                    action=waterhold2;
                }
                else
                {
                    action=landhold2;
                }
            }
            
            holdclk=130;
            
            //restart music
            if(get_bit(quest_rules, qr_HOLDNOSTOPMUSIC) == 0)
                music_stop();
                
            holditem=q30_held > -1 ? q30_held : ((item*)items.spr(index))->id; // NES consistency: when combining blue potions, hold up the blue potion.
            freeze_guys=true;

            // 2.55/3.0: the shop's string for what was bought, then the item's pickup string
            int q30_shop_str = 0;

            if(PriceIndex > -1 && PriceIndex < 3)
            {
                if(q30_item_scr->room == rSHOP)
                    q30_shop_str = q30_shop_string(q30_item_scr->catchall, PriceIndex);
                else if(q30_bottle_buy && q30_bottle_shop(q30_shop))
                    q30_shop_str = q30_bottle_shop(q30_shop)->str[PriceIndex];
            }

            q30_item_pickup_string(q30_pstr, id2, true, q30_shop_str);
        }
        
        if(itemsbuf[id2].family!=itype_triforcepiece || !(itemsbuf[id2].flags & ITEM_GAMEDATA))
        {
            if(!q30_item_quiet(items.spr(index)->getUID(), true))   // (2.55/3.0: itemsprite->NoHoldSound)
                sfx(tmpscr[0].holdupsfx);
        }
        
        items.del(index);
        
        for(int i=0; i<Lwpns.Count(); i++)
        {
            weapon *w = (weapon*)Lwpns.spr(i);
            
            if(w->dragging==index)
            {
                w->dragging=-1;
            }
            else if(w->dragging>index)
            {
                w->dragging-=1;
            }
        }
        
        // clear up shop stuff
        if((isdungeon()==0)&&(index!=0))
        {
            if(boughtsomething)
            {
                fadeclk=66;
                
                if(((item*)items.spr(0))->id == iRupy && ((item*)items.spr(0))->pickup & ipDUMMY)
                    items.del(0);
                    
                for(int i=0; i<Lwpns.Count(); i++)
                {
                    weapon *w = (weapon*)Lwpns.spr(i);
                    
                    if(w->dragging==0)
                    {
                        w->dragging=-1;
                    }
                    else if(w->dragging>0)
                    {
                        w->dragging-=1;
                    }
                }
            }
            
            if(msg_onscreen)
            {
                dismissmsg();
            }
            
            clear_bitmap(pricesdisplaybuf);
            set_clip_state(pricesdisplaybuf, 1);
        }
        
        //   items.del(index);
    }
    else
    {
        items.del(index);
        
        for(int i=0; i<Lwpns.Count(); i++)
        {
            weapon *w = (weapon*)Lwpns.spr(i);
            
            if(w->dragging==index)
            {
                w->dragging=-1;
            }
            else if(w->dragging>index)
            {
                w->dragging-=1;
            }
        }
        
        if(msg_onscreen)
        {
            dismissmsg();
        }

        // 2.55/3.0: a shop's string for what was bought, then the item's pickup string
        q30_item_pickup_string(q30_pstr, id2, false,
                               (tmpscr[tmp].room == rSHOP && PriceIndex >= 0 && PriceIndex < 3) ? q30_shop_string(tmpscr[tmp].catchall, PriceIndex) : 0);

        clear_bitmap(pricesdisplaybuf);
        set_clip_state(pricesdisplaybuf, 1);
    }

    if(q30_active())
        q30_handle_triforce(id2, 0);
    else if(itemsbuf[id2].family==itype_triforcepiece)
    {
        if(itemsbuf[id2].misc2==1)
            getTriforce(id2);
        else
            getBigTri(id2);
    }

    if(!holdclk)
        q30_throw_generic_event(Z30EV_POST_COLLECT_ITEM);  // 2.55+ quests (upstream checkitems)
}

// 2.55/3.0 (upstream's StartRefill): a potion or Triforce piece cures the jinxes its item flags 3
// (sword), 4 (items) and 5 (shield) name; a fairy those the quest's rules do, each by its own.
void LinkClass::q30_refill_cures()
{
    bool cure_sword = false, cure_items = false, cure_shield = false;

    if(refill_why >= 0)
    {
        const int family = itemsbuf[refill_why].family;

        if(family == itype_potion || family == itype_triforcepiece)
        {
            cure_sword = q30_item_flag(refill_why, ITEM_FLAG3);
            cure_items = q30_item_flag(refill_why, ITEM_FLAG4);
            cure_shield = q30_item_flag(refill_why, ITEM_FLAG5);
        }
    }
    else if(refill_why == REFILL_FAIRY)
    {
        cure_sword = !get_bit(quest_rules, qr_NONBUBBLEFAIRIES);
        cure_items = get_bit(quest_rules, qr_ITEMBUBBLE) != 0;
        cure_shield = q30_quest_rule(690);   // qr_SHIELDBUBBLE
    }

    if(cure_sword)
    {
        swordclk = 0;
        verifyAWpn();
    }

    if(cure_items)
        itemclk = 0;

    if(cure_shield)
        q30_shield_jinx_reset(true);
}

void LinkClass::StartRefill(int refillWhat)
{
    if(!refilling)
    {
        refillclk=21;
        stop_sfx(WAV_ER);
        sfx(WAV_REFILL,128,true);
        refilling=refillWhat;
        
        // (upstream asks the version it was last saved in, not a rule: older quests keep 2.53's cures)
        if(q30_active() && quest_header_zelda_version >= 0x255)
        {
            q30_refill_cures();
            return;
        }

        if(refill_why>=0) // Item index
        {
            if((itemsbuf[refill_why].family==itype_potion)&&(!get_bit(quest_rules,qr_NONBUBBLEMEDICINE)))
            {
                swordclk=0;
                
                if(get_bit(quest_rules,qr_ITEMBUBBLE)) itemclk=0;
            }
            
            if((itemsbuf[refill_why].family==itype_triforcepiece)&&(!get_bit(quest_rules,qr_NONBUBBLETRIFORCE)))
            {
                swordclk=0;
                
                if(get_bit(quest_rules,qr_ITEMBUBBLE)) itemclk=0;
            }
        }
        else if((refill_why==REFILL_FAIRY)&&(!get_bit(quest_rules,qr_NONBUBBLEFAIRIES)))
        {
            swordclk=0;
            
            if(get_bit(quest_rules,qr_ITEMBUBBLE)) itemclk=0;
        }
    }
}

bool LinkClass::refill()
{
    if(refilling==REFILL_NONE || refilling==REFILL_FAIRYDONE)
        return false;
        
    ++refillclk;
    int speed = get_bit(quest_rules,qr_FASTFILL) ? 6 : 22;
    int refill_heart_stop=game->get_maxlife();
    int refill_magic_stop=game->get_maxmagic();
    
    if(refill_why>=0 && itemsbuf[refill_why].family==itype_potion)
    {
        refill_heart_stop=zc_min(potion_life+(itemsbuf[refill_why].flags & ITEM_FLAG1 ?int(game->get_maxlife()*(itemsbuf[refill_why].misc1 /100.0)):((itemsbuf[refill_why].misc1 *zc_hp_per_heart()))),game->get_maxlife());
        refill_magic_stop=zc_min(potion_magic+(itemsbuf[refill_why].flags & ITEM_FLAG2 ?int(game->get_maxmagic()*(itemsbuf[refill_why].misc2 /100.0)):((itemsbuf[refill_why].misc2 *zc_mp_per_block()))),game->get_maxmagic());
    }
    
    if(refillclk%speed == 0)
    {
        //   game->life&=0xFFC;
        switch(refill_what)
        {
        case REFILL_LIFE:
            game->set_life(zc_min(refill_heart_stop, (game->get_life()+zc_max(1, zc_hp_per_heart()/2))));
            
            if(game->get_life()>=refill_heart_stop)
            {
                game->set_life(refill_heart_stop);
                kill_sfx();
                sfx(WAV_MSG);
                refilling=REFILL_NONE;
                return false;
            }
            
            break;
            
        case REFILL_MAGIC:
            game->set_magic(zc_min(refill_magic_stop, (game->get_magic()+zc_max(1, zc_mp_per_block()/4))));
            
            if(game->get_magic()>=refill_magic_stop)
            {
                game->set_magic(refill_magic_stop);
                kill_sfx();
                sfx(WAV_MSG);
                refilling=REFILL_NONE;
                return false;
            }
            
            break;
            
        case REFILL_ALL:
            game->set_life(zc_min(refill_heart_stop, (game->get_life()+zc_max(1, zc_hp_per_heart()/2))));
            game->set_magic(zc_min(refill_magic_stop, (game->get_magic()+zc_max(1, zc_mp_per_block()/4))));
            
            if((game->get_life()>=refill_heart_stop)&&(game->get_magic()>=refill_magic_stop))
            {
                game->set_life(refill_heart_stop);
                game->set_magic(refill_magic_stop);
                kill_sfx();
                sfx(WAV_MSG);
                refilling=REFILL_NONE;
                return false;
            }
            
            break;
        }
    }
    
    return true;
}

// upstream's handle_triforce: a Triforce piece's cutscene, also for one that came in a bundle
void LinkClass::q30_handle_triforce(int id, int depth)
{
    if(id < 0 || id >= q30_items_end())
        return;

    if(q30_item_family(id) == 275 && depth < 8)
    {
        const itemdata &it = itemsbuf[id];
        const long ids[10] = { it.misc1, it.misc2, it.misc3, it.misc4, it.misc5, it.misc6, it.misc7, it.misc8, it.misc9, it.misc10 };

        for(int q = 0; q < 10; ++q)
            q30_handle_triforce((int)ids[q], depth + 1);
    }
    else if(q30_item_family(id) == itype_triforcepiece)
    {
        if(itemsbuf[id].misc2 > 0)
            getTriforce(id);
        else
            getBigTri(id);
    }
}

void q30_continue_item_script(int id);      // q30_scripts_engine.h

// 2.55/3.0, a Triforce piece's flag 13: its action script runs when it is taken, and through the whole scene unless
// flag 10 has it wait (it goes on after the scene as any item's)
static void q30_triforce_script(int id, dword flags)
{
    if(!(flags & 0x100000) || !itemsbuf[id].script)
        return;

    if(!q30_item_script_busy(id))
        q30_use_item_script(id);
    else if(!(flags & Q30_ITEM_FLAG10))
        q30_continue_item_script(id);
}

void LinkClass::getTriforce(int id2)
{
    // 2.55/3.0: the piece's flags 9 (messages stay), 11 (the music plays on), 12 (no cutscene), 14 (plays
    // the sound in attribute 3) and 15 (no MIDI), and in attributes 4 and 5 the frames the cutscene
    // lasts and the one that fills hearts and magic
    const dword q30_tf = q30_active() ? q30_item_flags(id2) : 0;
    const bool q30_tf_msgs = (q30_tf & Q30_ITEM_FLAG9) != 0, q30_tf_music = (q30_tf & Q30_ITEM_FLAG11) != 0,
               q30_tf_none = (q30_tf & 0x80000) != 0, q30_tf_nomidi = (q30_tf & 0x400000) != 0;
    const int q30_tf_len = (q30_active() && itemsbuf[id2].misc4 > 0) ? (int)itemsbuf[id2].misc4 : 408;
    const int q30_tf_refill = (q30_active() && itemsbuf[id2].misc5 > 0) ? (int)itemsbuf[id2].misc5 : 88;

    PALETTE flash_pal;
    
    for(int i=0; i<256; i++)
    {
        flash_pal[i] = get_bit(quest_rules,qr_FADE) ? _RGB(63,63,0) : _RGB(63,63,63);
    }
    
    //get rid off all sprites but Link
    guys.clear();
    items.clear();
    Ewpns.clear();
    Lwpns.clear();
    Sitems.clear();
    chainlinks.clear();
    
    //decorations.clear();
    if(!COOLSCROLL && !q30_tf_none)
    {
        show_subscreen_items=false;
    }
    
    sfx(itemsbuf[id2].playsound);

    if(!q30_tf_music)
        music_stop();

    if(q30_tf & 0x200000)       // (flag 14)
        sfx((byte)itemsbuf[id2].misc3);
    
    if(q30_tf_nomidi)
    {
    }
    else if(itemsbuf[id2].misc1)
        jukebox(itemsbuf[id2].misc1+ZC_MIDI_COUNT-1);
    else
        try_zcmusic((char*)"zelda.nsf",5, ZC_MIDI_TRIFORCE);
        
    if(itemsbuf[id2].flags & ITEM_GAMEDATA)
    {
        game->lvlitems[dlevel]|=liTRIFORCE;
    }

    if(q30_tf_none)
    {
        q30_triforce_script(id2, q30_tf);
        return;
    }
    
    int f=0;
    int x2=0;
    int curtain_x=0;
    int c=0;
    
    do
    {
        q30_triforce_script(id2, q30_tf);

        if(f==40)
        {
            actiontype oldaction = action;
            ALLOFF(!q30_tf_msgs, false);
            action=oldaction;                                      // have to reset this flag
        }
        
        if(f>=40 && f<88)
        {
            // (2.55/3.0: every 8th frame, and never with flash reduction or qr_EPILEPSY on, as upstream 3.0)
            const bool q30_flash = q30_active() ? !(epilepsyFlashReduction || q30_quest_rule(169)) && (f&7)==0
                                   : (f&((epilepsyFlashReduction) ? 6 : 3))==0;

            if(get_bit(quest_rules,qr_FADE))
            {
                if(q30_flash)
                {
                    fade_interpolate(RAMpal,flash_pal,RAMpal,42,0,CSET(6)-1);
                    refreshpal=true;
                }
                
                if((f&3)==2)
                {
                    loadpalset(0,0);
                    loadpalset(1,1);
                    loadpalset(5,5);
                    
                    if(currscr<128) loadlvlpal(DMaps[currdmap].color);
                    else loadlvlpal(0xB); // TODO: Cave/Item Cellar distinction?
                }
            }
            else
            {
                if(q30_active() ? q30_flash : (f&((epilepsyFlashReduction) ? 10 : 7))==0)
                {
                    for(int cs2=2; cs2<5; cs2++)
                    {
                        for(int i=1; i<16; i++)
                        {
                            RAMpal[CSET(cs2)+i]=flash_pal[CSET(cs2)+i];
                        }
                    }
                    
                    refreshpal=true;
                }
                
                if((f&7)==4)
                {
                    if(currscr<128) loadlvlpal(DMaps[currdmap].color);
                    else loadlvlpal(0xB);
                    
                    loadpalset(5,5);
                }
            }
        }
        
        if(itemsbuf[id2].flags & ITEM_GAMEDATA)
        {
            if(f==q30_tf_refill)
            {
                refill_what=REFILL_ALL;
                refill_why=id2;
                StartRefill(REFILL_ALL);
                refill();
            }
            
            if(f==q30_tf_refill+1)
            {
                if(refill())
                {
                    --f;
                }
            }
        }
        
        if(itemsbuf[id2].flags & ITEM_FLAG1) // Warp out flag
        {
            if(f>=208 && f<288)
            {
                ++x2;
                
                switch(++c)
                {
                case 5:
                    c=0;
                    
                case 0:
                case 2:
                case 3:
                    ++x2;
                    break;
                }
            }
            
            do_dcounters();
            
            if(f<288)
            {
                curtain_x=x2&0xF8;
                draw_screen_clip_rect_x1=curtain_x;
                draw_screen_clip_rect_x2=255-curtain_x;
                draw_screen_clip_rect_y1=0;
                draw_screen_clip_rect_y2=zc_view_h-1;
                //draw_screen_clip_rect_show_link=true;
                //draw_screen(tmpscr);
            }
        }
        
        draw_screen(tmpscr);
        //this causes bugs
        //the subscreen appearing over the curtain effect should now be fixed in draw_screen
        //so this is not necessary -DD
        //put_passive_subscr(framebuf,&QMisc,0,passive_subscreen_offset,false,false);
        
        advanceframe(true);
        ++f;
    }
    while(f<q30_tf_len || zc_session_value(SV_TUNE, (!q30_tf_nomidi && midi_pos > 0) || (!q30_tf_music && zcmusic!=NULL && zcmusic->position<800))!=0);   // 800 may not be just right, but it works
    
    action=none;
    holdclk=0;
    draw_screen_clip_rect_x1=0;
    draw_screen_clip_rect_x2=255;
    draw_screen_clip_rect_y1=0;
    draw_screen_clip_rect_y2=zc_view_h-1;
    //draw_screen_clip_rect_show_link=true;
    show_subscreen_items=true;
    
    //Warp Link out of item cellars, in 2.10 and earlier quests. -Z ( 16th January, 2019 )
    // (2.55/3.0: with qr_SIDEVIEWTRIFORCECELLAR)
    if(itemsbuf[id2].flags & ITEM_FLAG1 && ( (q30_active() ? q30_quest_rule(167) : quest_header_zelda_version < 0x250) ? ( currscr < MAPSCRS192b136 ) : (currscr < MAPSCRSNORMAL) ) )
    {
        sdir=dir;
        dowarp(1,0); //side warp
    }
    else if(!q30_tf_music)
        playLevelMusic();
}

// The death tint's grey level the way the x64 build has always computed it: /fp:fast factors
// r*0.4 + g*0.6 + b*0.4 into (r+b)*0.4 + g*0.6, each product rounded on its own. The volatile
// temps hold every compiler and CPU to that (GCC/Clang would add the three products as written,
// and ARM64 would fuse a product into the add), so the tint is the same everywhere.
static int red_shift_level(const RGB &c)
{
    volatile double rb = (c.r + c.b) * 0.4;
    volatile double g = c.g * 0.6;
    const int level = int(rb + g)>>1;
    return zc_min(level,31);
}

void red_shift()
{
    int tnum=176;
    
    // set up the new palette
    for(int i=CSET(2); i < CSET(4); i++)
    {
        int r = (i-CSET(2)) << 1;
        RAMpal[i+tnum].r = r;
        RAMpal[i+tnum].g = r >> 3;
        RAMpal[i+tnum].b = r >> 4;
    }
    
    // color scale the game screen (the rows shown: 168, or 176 with the 232-row picture)
    for(int y=0; y<zc_field_h(); y++)
    {
        for(int x=0; x<256; x++)
        {
            int c = framebuf->line[y+playing_field_offset][x];
            int r = red_shift_level(RAMpal[c]);
            framebuf->line[y+playing_field_offset][x] = (c ? (r+tnum+CSET(2)) : 0);
        }
    }
    
    refreshpal = true;
}



void setup_red_screen_old()
{
    clear_bitmap(framebuf);
    rectfill(scrollbuf, 0, 0, 255, 167, 0);
    
    if(tmpscr->flags7&fLAYER2BG) do_layer(scrollbuf,1, tmpscr, 0, playing_field_offset, 2);
    
    if(tmpscr->flags7&fLAYER3BG) do_layer(scrollbuf,2, tmpscr, 0, playing_field_offset, 2);
    
    putscr(scrollbuf, 0, 0, tmpscr);
    putscrdoors(scrollbuf,0,0,tmpscr);
    blit(scrollbuf, framebuf, 0, 0, 0, playing_field_offset, 256, 168);
    do_layer(framebuf,0, tmpscr, 0, 0, 2);
    
    if(!(tmpscr->flags7&fLAYER2BG)) do_layer(framebuf,1, tmpscr, 0, 0, 2);
    
    do_layer(framebuf,-2, tmpscr, 0, 0, 2);
    
    if(!(msgdisplaybuf->clip))
    {
        masked_blit(msgdisplaybuf, framebuf,0,0,0,playing_field_offset, 256,168);
    }
    
    if(!(pricesdisplaybuf->clip))
    {
        masked_blit(pricesdisplaybuf, framebuf,0,0,0,playing_field_offset, 256,168);
    }
    
    //red shift
    // color scale the game screen
    for(int y=0; y<168; y++)
    {
        for(int x=0; x<256; x++)
        {
            int c = framebuf->line[y+playing_field_offset][x];
            int r = red_shift_level(RAMpal[c]);
            framebuf->line[y+playing_field_offset][x] = (c ? (r+CSET(2)) : 0);
        }
    }
    
    //  Link->draw(framebuf);
    blit(framebuf,scrollbuf, 0, playing_field_offset, 256, playing_field_offset, 256, 168);
    
    clear_bitmap(framebuf);
    
    if(!((tmpscr->layermap[2]==0||(tmpscr->flags7&fLAYER3BG))
            && tmpscr->layermap[3]==0
            && tmpscr->layermap[4]==0
            && tmpscr->layermap[5]==0
            && !overheadcombos(tmpscr)))
    {
        if(!(tmpscr->flags7&fLAYER3BG)) do_layer(framebuf,2, tmpscr, 0, 0, 2);
        
        do_layer(framebuf,3, tmpscr, 0, 0, 2);
        do_layer(framebuf,-1, tmpscr, 0, 0, 2);
        do_layer(framebuf,4, tmpscr, 0, 0, 2);
        do_layer(framebuf,5, tmpscr, 0, 0, 2);
        
        //do an AND masked blit for messages on top of layers
        if(!(msgdisplaybuf->clip) || !(pricesdisplaybuf->clip))
        {
            for(int y=0; y<168; y++)
            {
                for(int x=0; x<256; x++)
                {
                    int c1 = framebuf->line[y+playing_field_offset][x];
                    int c2 = msgdisplaybuf->line[y][x];
                    int c3 = pricesdisplaybuf->line[y][x];
                    
                    if(c1 && c3)
                    {
                        framebuf->line[y+playing_field_offset][x] = c3;
                    }
                    else if(c1 && c2)
                    {
                        framebuf->line[y+playing_field_offset][x] = c2;
                    }
                }
            }
        }
        
        //red shift
        // color scale the game screen
        for(int y=0; y<168; y++)
        {
            for(int x=0; x<256; x++)
            {
                int c = framebuf->line[y+playing_field_offset][x];
                int r = red_shift_level(RAMpal[c]);
                framebuf->line[y+playing_field_offset][x] = r+CSET(2);
            }
        }
    }
    
    blit(framebuf,scrollbuf, 0, playing_field_offset, 0, playing_field_offset, 256, 168);
    
    // set up the new palette
    for(int i=CSET(2); i < CSET(4); i++)
    {
        int r = (i-CSET(2)) << 1;
        RAMpal[i].r = r;
        RAMpal[i].g = r >> 3;
        RAMpal[i].b = r >> 4;
    }
    
    refreshpal = true;
}



void slide_in_color(int color)
{
    for(int i=1; i<16; i+=3)
    {
        RAMpal[CSET(2)+i+2] = RAMpal[CSET(2)+i+1];
        RAMpal[CSET(2)+i+1] = RAMpal[CSET(2)+i];
        RAMpal[CSET(2)+i]   = NESpal(color);
    }
    
    refreshpal=true;
}

void LinkClass::gameover()
{
    int f=0;
    // 2.55/3.0 without qr_HARDCODED_ENEMY_ANIMS (upstream heroDeathAnimation): Link's dying sprite
    // plays its own animation, however long it is
    const bool sprite_death = q30_active() && !q30_compat_rule(242);
    int deathclk = 0, deathfrm = 0;

    // (2.55/3.0: q30_dead_fall, set as Link dies, keeps a pit fall's sprite through it)
    action=none;
    Playing=false;
    
    if(!debug_enabled)
    {
        Paused=false;
    }
    
    game->set_deaths(zc_min(game->get_deaths()+1,999));
    dir=down;
    music_stop();
    kill_sfx();
    attackclk=hclk=superman=0;
    scriptcoldet = 1;
    
    for(int i=0; i<16; i++) miscellaneous[i] = 0;
    
    //get rid off all sprites but Link
    guys.clear();
    items.clear();
    Ewpns.clear();
    Lwpns.clear();
    Sitems.clear();
    chainlinks.clear();
    decorations.clear();
    
    playing_field_offset=original_playing_field_offset; // otherwise, red_shift() may go past the bottom of the screen
    quakeclk=wavy=0;
    
    //in original Z1, Link marker vanishes at death.
    //code in subscr.cpp, put_passive_subscr checks the following value.
    //color 255 is a GUI color, so quest makers shouldn't be using this value.
    //Also, subscreen is static after death in Z1.
    int tmp_link_dot = QMisc.colors.link_dot;
    QMisc.colors.link_dot = 255;
    //doesn't work
    //scrollbuf is tampered with by draw_screen()
    //put_passive_subscr(scrollbuf, &QMisc, 256, passive_subscreen_offset, false, false);//save this and reuse it.
    BITMAP *subscrbmp = create_bitmap_ex(8, framebuf->w, framebuf->h);
    clear_bitmap(subscrbmp);
    put_passive_subscr(subscrbmp, &QMisc, 0, passive_subscreen_offset, false, sspUP);
    QMisc.colors.link_dot = tmp_link_dot;
    
    do
    {
        if(f<254)
        {
            if(f<=32)
            {
                hclk=(32-f);
            }
            
            if(f>=62 && f<138)
            {
                switch((f-62)%20)
                {
                case 0:
                    dir=right;
                    break;
                    
                case 5:
                    dir=up;
                    break;
                    
                case 10:
                    dir=left;
                    break;
                    
                case 15:
                    dir=down;
                    break;
                }
                
                linkstep();
            }
            
            if(f>=194 && f<208)
            {
                if(f==194)
                    action = dying;
                    
                extend = 0;
                cs = wpnsbuf[iwDeath].csets&15;
                tile = wpnsbuf[iwDeath].tile;
                
                if(sprite_death)    // 2.55/3.0 (upstream): the death sprite's own frames and speed
                {
                    tile += deathfrm;
                    f = 206;
                    
                    if(++deathclk >= wpnsbuf[iwDeath].speed)
                    {
                        deathclk = 0;
                        
                        if(++deathfrm >= wpnsbuf[iwDeath].frames)
                        {
                            f = 208;
                            deathfrm = 0;
                        }
                    }
                }
                else if(BSZ)
                {
                    tile += (f-194)/3;
                }
                else if(f>=204)
                {
                    ++tile;
                }
            }
            
            if(f==208)
                dontdraw = true;
                
            if(get_bit(quest_rules,qr_FADE))
            {
                if(f < 170)
                {
                    if(f<60)
                    {
                        draw_screen(tmpscr);
                        //reuse our static subscreen
                        set_clip_rect(framebuf, 0, 0, framebuf->w, framebuf->h);
                        blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
                    }
                    
                    if(f==60)
                    {
                        red_shift();
                        create_rgb_table_range(&rgb_table, RAMpal, 208, 239, NULL);
                        create_zc_trans_table(&trans_table, RAMpal, 128, 128, 128);
                        memcpy(&trans_table2, &trans_table, sizeof(COLOR_MAP));
                        
                        for(int q=0; q<PAL_SIZE; q++)
                        {
                            trans_table2.data[0][q] = q;
                            trans_table2.data[q][q] = q;
                        }
                    }
                    
                    if(f>=60 && f<=169)
                    {
                        draw_screen(tmpscr);
                        //reuse our static subscreen
                        blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
                        red_shift();
                        
                    }
                    
                    if(f>=139 && f<=169)//fade from red to black
                    {
                        fade_interpolate(RAMpal,black_palette,RAMpal, (f-138)<<1, 224, 255);
                        create_rgb_table_range(&rgb_table, RAMpal, 208, 239, NULL);
                        create_zc_trans_table(&trans_table, RAMpal, 128, 128, 128);
                        memcpy(&trans_table2, &trans_table, sizeof(COLOR_MAP));
                        
                        for(int q=0; q<PAL_SIZE; q++)
                        {
                            trans_table2.data[0][q] = q;
                            trans_table2.data[q][q] = q;
                        }
                        
                        refreshpal=true;
                    }
                }
                else //f>=170
                {
                    if(f==170)//make Link grayish
                    {
                        fade_interpolate(RAMpal,black_palette,RAMpal,64, 224, 255);
                        
                        for(int i=CSET(6); i < CSET(7); i++)
                        {
                            int g = (RAMpal[i].r + RAMpal[i].g + RAMpal[i].b)/3;
                            RAMpal[i] = _RGB(g,g,g);
                        }
                        
                        refreshpal = true;
                    }
                    
                    //draw only link. otherwise black layers might cover him.
                    rectfill(framebuf,0,playing_field_offset,255,zc_field_h()-1+playing_field_offset,0);
                    draw(framebuf);
                    blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
                }
            }
            else //!qr_FADE
            {
                if(f==58)
                {
                    for(int i = 0; i < 96; i++)
                        tmpscr->cset[i] = 3;
                        
                    for(int j=0; j<6; j++)
                        if(tmpscr->layermap[j]>0)
                            for(int i=0; i<96; i++)
                                tmpscr2[j].cset[i] = 3;
                }
                
                if(f==59)
                {
                    for(int i = 96; i < 176; i++)
                        tmpscr->cset[i] = 3;
                        
                    for(int j=0; j<6; j++)
                        if(tmpscr->layermap[j]>0)
                            for(int i=96; i<176; i++)
                                tmpscr2[j].cset[i] = 3;
                }
                
                if(f==60)
                {
                    for(int i=0; i<176; i++)
                    {
                        tmpscr->cset[i] = 2;
                    }
                    
                    for(int j=0; j<6; j++)
                        if(tmpscr->layermap[j]>0)
                            for(int i=0; i<176; i++)
                                tmpscr2[j].cset[i] = 2;
                                
                    for(int i=1; i<16; i+=3)
                    {
                        RAMpal[CSET(2)+i]   = NESpal(0x17);
                        RAMpal[CSET(2)+i+1] = NESpal(0x16);
                        RAMpal[CSET(2)+i+2] = NESpal(0x26);
                    }
                    
                    refreshpal=true;
                }
                
                if(f==139)
                    slide_in_color(0x06);
                    
                if(f==149)
                    slide_in_color(0x07);
                    
                if(f==159)
                    slide_in_color(0x0F);
                    
                if(f==169)
                {
                    slide_in_color(0x0F);
                    slide_in_color(0x0F);
                }
                
                if(f==170)
                {
                    for(int i=1; i<16; i+=3)
                    {
                        RAMpal[CSET(6)+i]   = NESpal(0x10);
                        RAMpal[CSET(6)+i+1] = NESpal(0x30);
                        RAMpal[CSET(6)+i+2] = NESpal(0x00);
                        refreshpal = true;
                    }
                }
                
                if(f < 169)
                {
                    draw_screen(tmpscr);
                    //reuse our static subscreen
                    blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
                }
                else
                {
                    //draw only link. otherwise black layers might cover him.
                    rectfill(framebuf,0,playing_field_offset,255,zc_field_h()-1+playing_field_offset,0);
                    draw(framebuf);
                    blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
                }
            }
        }
        else if(f<350)//draw 'GAME OVER' text
        {
            // 2.55/3.0 (upstream 3.0): instant reload or continue on death, else GAME OVER in the
            // game over screen's text colour on its background
            const bool newer = q30_active();
            const bool respawn = newer && q30_quest_rule(207), cont = newer && q30_quest_rule(224);   // qr_INSTANT_RESPAWN, qr_INSTANT_CONTINUE
            
            if(respawn != cont)
            {
                Quit = respawn ? qRELOAD : qCONT;
                skipcont = 1;
                clear_bitmap(framebuf);
                blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
            }
            else if(newer)
            {
                clear_to_color(framebuf,q30_gameover_screen_setting(0));
                blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
                textout_ex(framebuf,zfont,"GAME OVER",96,playing_field_offset+80,q30_gameover_screen_setting(1),-1);
            }
            else
            {
                clear_bitmap(framebuf);
                blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
                textout_ex(framebuf,zfont,"GAME OVER",96,playing_field_offset+80,1,-1);
            }
        }
        else
        {
            clear_bitmap(framebuf);
        }
        
        //SFX... put them all here
        switch(f)
        {
        case   0:
            sfx(q30_hero_hurt_sfx(),pan(int(x)));
            break;
            
        case  60:
            sfx(WAV_SPIRAL);
            break;
            
        case 194:
            sfx(WAV_MSG);
            break;
        }
        
        advanceframe(true);
        ++f;
    }
    while(f<353 && !Quit);
    
    destroy_bitmap(subscrbmp);
    action=none;
    dontdraw=false;
    q30_dead_fall = 0;
}


void LinkClass::ganon_intro()
{
    /*
    ************************
    * GANON INTRO SEQUENCE *
    ************************
    -25 DOT updates
    -24 LINK in
    0 TRIFORCE overhead - code begins at this point (f == 0)
    47 GANON in
    58 LIGHT step
    68 LIGHT step
    78 LIGHT step
    255 TRIFORCE out
    256 TRIFORCE in
    270 TRIFORCE out
    271 GANON out, LINK face up
    */
    loaded_guys=true;
    loaditem();
    
    if(game->lvlitems[dlevel]&liBOSS)
    {
        return;
    }
    
    dir=down;
    if ( !isSideview() )
    {
	fall = 0; //Fix midair glitch on holding triforce. -Z
	z = 0;
	fakez = fakefall = 0;
    }
    action=landhold2;
    holditem=getItemID(itemsbuf,itype_triforcepiece, 1);
    //not good, as this only returns the highest level that Link possesses. -DD
    //getHighestLevelOfFamily(game, itemsbuf, itype_triforcepiece, false));
    
    for(int f=0; f<271 && !Quit; f++)
    {
        if(f==47)
        {
            music_stop();
            stop_sfx(WAV_ROAR);
            sfx(WAV_GASP);
            sfx(WAV_GANON);
            int Id=0;
            
            for(int i=0; i<eMAXGUYS; i++)
            {
                if(guysbuf[i].flags2&eneflag_ganon)
                {
                    Id=i;
                    break;
                }
            }
            
            if(current_item(itype_ring))
            {
                addenemy(160,96,Id,0);
            }
            else
            {
                addenemy(80,32,Id,0);
            }
        }
        
        if(f==48)
        {
            lighting(true,true); // Hmm. -L
            f += 30;
        }
        
        //NES Z1, the triforce vanishes for one frame in two cases
        //while still showing Link's two-handed overhead sprite.
        if(f==255 || f==270)
        {
            holditem=-1;
        }
        
        if(f==256)
        {
            holditem=getItemID(itemsbuf,itype_triforcepiece,1);
        }
        
        draw_screen(tmpscr);
        advanceframe(true);
        
        if(rSbtn())
        {
            conveyclk=3;
            int tmp_subscr_clk = frame;
            if(!q30_no_active_subscreen())
                dosubscr(&QMisc);
            newscr_clk += frame - tmp_subscr_clk;
        }
        
    }
    
    action=none;
    dir=up;
    
    if((!getmapflag() || q30_below_returns()) && (tunes[MAXMIDIS-1].data))
        jukebox(MAXMIDIS-1);
    else
        playLevelMusic();
        
    currcset=DMaps[currdmap].color;
    if ( !get_bit(quest_rules, qr_NOGANONINTRO) ) 
    {
	    dointro();
    }
    cont_sfx(WAV_ROAR);
}

void LinkClass::saved_Zelda()
{
	
    Playing=Paused=false;
    action=won;
    Quit=qWON;
    hclk=0;
    x = 136;
    y = (isdungeon() && currscr<128) ? 75 : 73;
    z = fall = spins = 0;
    dir=left;
}

void LinkClass::reset_swordcharge()
{
    charging=spins=tapping=0;
}

void LinkClass::reset_hookshot()
{
    // (2.55/3.0: upstream leaves a walking Link walking, so a script turning him each frame
    // doesn't stop his walk animation)
    if(action!=rafting && action!=landhold1 && action!=landhold2 && !(action==walking && q30_active()))
    {
        action=none;
    }
    
    hookshot_frozen=false;
    hookshot_used=false;
    pull_link=false;
    add_chainlink=false;
    del_chainlink=false;
    hs_fix=false;
    Lwpns.del(Lwpns.idFirst(wHSHandle));
    Lwpns.del(Lwpns.idFirst(wHookshot));
    chainlinks.clear();
    int index=directItem>-1 ? directItem : current_item_id(itype_hookshot);
    
    if(index>=0)
    {
        stop_sfx(itemsbuf[index].usesound);
    }
    
    hs_xdist=0;
    hs_ydist=0;
}


bool LinkClass::can_deploy_ladder()
{
    bool ladderallowed = ((!get_bit(quest_rules,qr_LADDERANYWHERE) && tmpscr->flags&fLADDER) || isdungeon()
                          || (get_bit(quest_rules,qr_LADDERANYWHERE) && !(tmpscr->flags&fLADDER)));
    return (current_item_id(itype_ladder)>-1 && ladderallowed && !ilswim && q30_hz()==0 && !(hoverclk && q30_active()) &&
            (!isSideview() || ON_SIDEPLATFORM));
}

void LinkClass::reset_ladder()
{
    const bool was = ladderx || laddery;
    ladderx=laddery=0;

    if(was && q30_aw_on && q30_pit_check_slide() != -1)     // (3.0: a cutscene's walk goes on over the pit)
        q30_try_hover();
}

// ---- 2.55/3.0 conveyors (upstream HeroClass::check_conveyor) ------------------------------------------
// Custom speeds (fractional, every attribute-8th frame of newconveyorclk), flag 1 stuns Link while it moves
// him, flag 3 turns him its way, flag 5 lets the heavy boots stand still on it, flag 7 moves him in the
// air; upstream's is_on_conveyor counts the custom rate down (2.53's flag is true while it does).
bool q30_heavy_boots()
{
    for(int q = 0; q < MAXITEMS; ++q)
        if(game->get_item(q) && itemsbuf[q].family == itype_boots && (itemsbuf[q].flags & ITEM_FLAG2))
            return true;

    return false;
}

// zfix's getInt (rounds half away from zero), as upstream's hookshot start takes a step
static int q30_conv_round(fix f)
{
    const double d = double(f);
    return (int)(d < 0 ? d - 0.5 : d + 0.5);
}

void LinkClass::q30_check_conveyor()
{
    ++q30_newconveyorclk;

    if(q30_conveyor_stun > 0)
        --q30_conveyor_stun;

    if(q30_conv_on > 0 && !--q30_conv_on)
        q30_conv_forcedir = -1;

    is_on_conveyor = q30_conv_on != 0;

    if((action == rafting && !q30_quest_rule(692)) || action == casting || action == drowning)    // qr_BROKEN_CONVEYORS
    {
        q30_conveyor_stun = 0;
        return;
    }

    if(inlikelike || pull_link || toogam || q30_aw_on)     // (upstream: and the walk-through-walls cheat, and autowalking)
    {
        q30_conveyor_stun = 0;
        return;
    }

    const int py = int(y) + (bigHitbox ? 8 : 12);
    int cid = q30_get_conveyor(int(x) + 7, py, true);

    if(cid < 0 && !q30_quest_rule(576) && isSideview() && ON_SIDEPLATFORM)  // qr_BROKEN_SV_SOLID_CONVEYORS
        for(int xo = 0; xo < 16 && cid < 0; xo += 4)
            cid = q30_get_conveyor(int(x) + xo, int(y) + 16, true);

    if(cid < 0)
    {
        if(conveyclk <= 0 && q30_conv_on < 0)
        {
            q30_conv_on = 0;
            q30_conv_forcedir = -1;
            q30_conveyor_stun = 0;
        }

        is_on_conveyor = q30_conv_on != 0;
        return;
    }

    const Q30Combo *qc = q30_combo(cid);
    dword usr = qc ? qc->usrflags : 0;

    if(q30_hz() > 0 && !((tmpscr->flags2 & fAIRCOMBOS) || (usr & 0x40)))
    {
        q30_conv_on = 0;
        q30_conv_forcedir = -1;
        q30_conveyor_stun = 0;
        is_on_conveyor = false;
        return;
    }

    bool custom_spd = (usr & 0x2) != 0;
    fix deltax, deltay;

    if(custom_spd)
    {
        deltax = fix(qc->attributes[0] / 10000.0);
        deltay = fix(qc->attributes[1] / 10000.0);
    }
    else
    {
        deltax = combo_class_buf[combobuf[cid].type].conveyor_x_speed;
        deltay = combo_class_buf[combobuf[cid].type].conveyor_y_speed;
    }

    if(deltax == 0 && deltay == 0 && q30_quest_rule(576) && isSideview() && ON_SIDEPLATFORM)
    {
        cid = q30_get_conveyor(int(x) + 8, int(y) + 16, true);

        if(cid < 0)
            return;

        qc = q30_combo(cid);
        usr = qc ? qc->usrflags : 0;
        custom_spd = (usr & 0x2) != 0;

        if(custom_spd)
        {
            deltax = fix(qc->attributes[0] / 10000.0);
            deltay = fix(qc->attributes[1] / 10000.0);
        }
        else
        {
            deltax = combo_class_buf[combobuf[cid].type].conveyor_x_speed;
            deltay = combo_class_buf[combobuf[cid].type].conveyor_y_speed;
        }
    }

    if(deltax == 0 && deltay == 0)
        return;

    if((usr & 0x10) && q30_heavy_boots())
        return;

    const int rate = custom_spd ? zc_max((int)(qc->attributes[8] / 10000), 1) : 3;

    if(custom_spd ? (q30_newconveyorclk % rate) != 0 : conveyclk > 0)
        return;

    q30_conv_on = custom_spd ? rate : -1;
    is_on_conveyor = true;
    q30_conv_forcedir = -1;
    q30_conveyor_stun = 0;

    if((usr & 0x20) && q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))     // flag 6: the conveyor walks Link
    {
        q30_conveyor_stun = rate;

        if(usr & 0x4)
        {
            const fix ady0 = deltay < 0 ? -deltay : deltay, adx0 = deltax < 0 ? -deltax : deltax;
            q30_conv_forcedir = dir = (adx0 > ady0) ? ((deltax > 0) ? right : left) : ((deltay > 0) ? down : up);
        }

        q30_convey_forcex = double(deltax);
        q30_convey_forcey = double(deltay);
        return;
    }

    bool movedx = false, movedy = false;
    WalkflagInfo info;
    const fix ady = deltay < 0 ? -deltay : deltay, adx = deltax < 0 ? -deltax : deltax;
    const bool gridfree = diagonalMovement || q30_no_gridlock();

    // flag 4, smart corners: a push one way that is blocked lines Link up with the conveyor's row
    // (column), a pixel a frame, when he could go on from there (upstream's scr_canmove test after
    // the blocked try; the plain move then tries again)
    if(usr & 0x8)
    {
        const int cx = (int(x) + 7) & ~15, cy = (int(y) + (bigHitbox ? 8 : 12)) & ~15;

        if(deltax != 0 && deltay == 0)
        {
            const int d = deltax > 0 ? right : left;
            const int px = deltax > 0 ? int(x) + 15 + 2 : int(x) - int(lsteps[int(x) & 7]);

            if(walkflag(px, y + 8 - (bigHitbox ? 8 : 0), 1, d).isUnwalkable())
            {
                const fix oy = y;
                y = fix(cy);
                const bool validpush = !walkflag(px, y + 8 - (bigHitbox ? 8 : 0), 1, d).isUnwalkable();
                y = oy;

                if(validpush)
                    y = (y <= fix(cy - 1)) ? y + 1 : (y >= fix(cy + 1)) ? y - 1 : fix(cy);
            }
        }

        if(deltay != 0 && deltax == 0)
        {
            const int d = deltay > 0 ? down : up;
            const fix py2 = deltay > 0 ? y + 15 + 2 : y + 8 - (bigHitbox * 8) - 2;

            if(walkflag(x, py2, 2, d).isUnwalkable())
            {
                const fix ox = x;
                x = fix(cx);
                const bool validpush = !walkflag(x, py2, 2, d).isUnwalkable();
                x = ox;

                if(validpush)
                    x = (x <= fix(cx - 1)) ? x + 1 : (x >= fix(cx + 1)) ? x - 1 : fix(cx);
            }
        }
    }

    if(deltay < 0)
    {
        info = walkflag(x, y + 8 - (bigHitbox * 8) - 2, 2, up);
        execute(info);

        if(!info.isUnwalkable())
        {
            movedy = true;
            fix step = fix(0);

            if((DrunkRight() || DrunkLeft()) && dir != left && dir != right && !gridfree)
                while(step < ady * (isSideview() ? 2 : 1) && ((int(y - step)) & 7))
                    step += 1;
            else
                step = ady;

            y = y - step;
            hs_starty -= q30_conv_round(step);

            for(int j = 0; j < chainlinks.Count(); j++)
                chainlinks.spr(j)->y -= step;

            if(Lwpns.idFirst(wHookshot) > -1)
                Lwpns.spr(Lwpns.idFirst(wHookshot))->y -= step;

            if(Lwpns.idFirst(wHSHandle) > -1)
                Lwpns.spr(Lwpns.idFirst(wHSHandle))->y -= step;
        }
        else checkdamagecombos(x, y + 8 - (bigHitbox ? 8 : 0) - 2);
    }
    else if(deltay > 0)
    {
        info = walkflag(x, y + 15 + 2, 2, down);
        execute(info);

        if(!info.isUnwalkable())
        {
            movedy = true;
            fix step = fix(0);

            if((DrunkRight() || DrunkLeft()) && dir != left && dir != right && !gridfree)
                while(step < ady && ((int(y + step)) & 7))
                    step += 1;
            else
                step = ady;

            y = y + step;
            hs_starty += q30_conv_round(step);

            for(int j = 0; j < chainlinks.Count(); j++)
                chainlinks.spr(j)->y += step;

            if(Lwpns.idFirst(wHookshot) > -1)
                Lwpns.spr(Lwpns.idFirst(wHookshot))->y += step;

            if(Lwpns.idFirst(wHSHandle) > -1)
                Lwpns.spr(Lwpns.idFirst(wHSHandle))->y += step;
        }
        else checkdamagecombos(x, y + 15);
    }

    if(deltax < 0)
    {
        info = walkflag(x - int(lsteps[int(x) & 7]), y + 8 - (bigHitbox ? 8 : 0), 1, left);
        execute(info);

        if(!info.isUnwalkable())
        {
            movedx = true;
            fix step = fix(0);

            if((DrunkUp() || DrunkDown()) && dir != up && dir != down && !gridfree)
                while(step < adx && ((int(x - step)) & 7))
                    step += 1;
            else
                step = adx;

            x = x - step;
            hs_startx -= q30_conv_round(step);

            for(int j = 0; j < chainlinks.Count(); j++)
                chainlinks.spr(j)->x -= step;

            if(Lwpns.idFirst(wHookshot) > -1)
                Lwpns.spr(Lwpns.idFirst(wHookshot))->x -= step;

            if(Lwpns.idFirst(wHSHandle) > -1)
                Lwpns.spr(Lwpns.idFirst(wHSHandle))->x -= step;
        }
        else checkdamagecombos(x - int(lsteps[int(x) & 7]), y + 8 - (bigHitbox ? 8 : 0));
    }
    else if(deltax > 0)
    {
        info = walkflag(x + 15 + 2, y + 8 - (bigHitbox ? 8 : 0), 1, right);
        execute(info);

        if(!info.isUnwalkable())
        {
            movedx = true;
            fix step = fix(0);

            if((DrunkUp() || DrunkDown()) && dir != up && dir != down && !gridfree)
                while(step < adx && ((int(x + step)) & 7))
                    step += 1;
            else
                step = adx;

            x = x + step;
            hs_startx += q30_conv_round(step);

            for(int j = 0; j < chainlinks.Count(); j++)
                chainlinks.spr(j)->x += step;

            if(Lwpns.idFirst(wHookshot) > -1)
                Lwpns.spr(Lwpns.idFirst(wHookshot))->x += step;

            if(Lwpns.idFirst(wHSHandle) > -1)
                Lwpns.spr(Lwpns.idFirst(wHSHandle))->x += step;
        }
        else checkdamagecombos(x + 15 + 2, y + 8 - (bigHitbox ? 8 : 0));
    }

    if(movedx || movedy)
    {
        if(usr & 0x1)       // stunned while moving
            q30_conveyor_stun = rate;

        if(usr & 0x4)       // force direction (upstream's conv_forcedir: kept while he walks on it)
        {
            if(adx > ady)
                q30_conv_forcedir = dir = (deltax > 0) ? right : left;
            else
                q30_conv_forcedir = dir = (deltay > 0) ? down : up;
        }
    }
}

// upstream's premove / movehero: the facing a flag 3 conveyor forces while it has Link
void LinkClass::q30_conv_face()
{
    if(q30_active() && q30_conv_forcedir > -1 && !spins)
        dir = q30_conv_forcedir;
}

// flag 6 under qr_NEW_HERO_MOVEMENT2 (upstream's movehero with is_conveyor_stunned): the conveyor's
// push this frame is Link's walk (dx, dy), each part fitted to the walls, with the walk animation
bool LinkClass::q30_conv_walk()
{
    if(!q30_active() || q30_conveyor_stun <= 0 || (q30_convey_forcex == 0 && q30_convey_forcey == 0))
        return false;

    const double dx = q30_convey_forcex, dy = q30_convey_forcey;
    q30_convey_forcex = q30_convey_forcey = 0;

    if(dy != 0)
    {
        double s = dy < 0 ? -dy : dy;
        if(q30_fit_step(dy < 0 ? up : down, s, -1, 0))
            y = y + fix(dy < 0 ? -s : s);
    }

    if(dx != 0)
    {
        double s = dx < 0 ? -dx : dx;
        if(q30_fit_step(dx < 0 ? left : right, s, -1, 0))
            x = x + fix(dx < 0 ? -s : s);
    }

    if(action != walking)
        action = walking;

    q30_conv_face();
    return true;
}

void LinkClass::check_conveyor()
{
    if(q30_active())
    {
        q30_check_conveyor();
        return;
    }

    if(action==casting||action==drowning||inlikelike||pull_link||(q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)))
    {
        return;
    }
    
    WalkflagInfo info;
    int xoff,yoff;
    int deltax=0, deltay=0;
    
    if(conveyclk<=0)
    {
        is_on_conveyor=false;
        int ctype;
        ctype=(combobuf[MAPCOMBO(x+7,y+(bigHitbox?8:12))].type);
        for(int q30l = q30_quest_rule(Q30_QR_CONVEYORS_ALL_LAYERS) ? 6 : (q30_quest_rule(Q30_QR_CONVEYORS_L1_L2) ? 2 : 0); q30l > 0; --q30l)
        {
            int q30t = combobuf[MAPCOMBO2(q30l-1,x+7,y+(bigHitbox?8:12))].type;
            if(combo_class_buf[q30t].conveyor_x_speed || combo_class_buf[q30t].conveyor_y_speed) { ctype = q30t; break; }
        }
        deltax=combo_class_buf[ctype].conveyor_x_speed;
        deltay=combo_class_buf[ctype].conveyor_y_speed;
        
        if((deltax==0&&deltay==0)&&(isSideview() && ON_SIDEPLATFORM))
        {
            ctype=(combobuf[MAPCOMBO(x+8,y+16)].type);
            deltax=combo_class_buf[ctype].conveyor_x_speed;
            deltay=combo_class_buf[ctype].conveyor_y_speed;
        }
        
        if(deltax!=0||deltay!=0)
        {
            is_on_conveyor=true;
        }
        
        if(deltay<0)
        {
            info = walkflag(x,y+8-(bigHitbox*8)-2,2,up);
            execute(info);
            
            if(!info.isUnwalkable())
            {
                int step=0;
                
                if((DrunkRight()||DrunkLeft())&&dir!=left&&dir!=right&&!diagonalMovement)
                {
                    while(step<(abs(deltay)*(isSideview()?2:1)))
                    {
                        yoff=((int)y-step)&7;
                        
                        if(!yoff) break;
                        
                        step++;
                    }
                }
                else
                {
                    step=abs(deltay);
                }
                
                y=y-step;
                hs_starty-=step;
                
                for(int j=0; j<chainlinks.Count(); j++)
                {
                    chainlinks.spr(j)->y-=step;
                }
                
                if(Lwpns.idFirst(wHookshot)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHookshot))->y-=step;
                }
                
                if(Lwpns.idFirst(wHSHandle)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHSHandle))->y-=step;
                }
            }
            else checkdamagecombos(x,y+8-(bigHitbox ? 8 : 0)-2);
        }
        else if(deltay>0)
        {
            info = walkflag(x,y+15+2,2,down);
            execute(info);
            
            if(!info.isUnwalkable())
            {
                int step=0;
                
                if((DrunkRight()||DrunkLeft())&&dir!=left&&dir!=right&&!diagonalMovement)
                {
                    while(step<abs(deltay))
                    {
                        yoff=((int)y+step)&7;
                        
                        if(!yoff) break;
                        
                        step++;
                    }
                }
                else
                {
                    step=abs(deltay);
                }
                
                y=y+step;
                hs_starty+=step;
                
                for(int j=0; j<chainlinks.Count(); j++)
                {
                    chainlinks.spr(j)->y+=step;
                }
                
                if(Lwpns.idFirst(wHookshot)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHookshot))->y+=step;
                }
                
                if(Lwpns.idFirst(wHSHandle)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHSHandle))->y+=step;
                }
            }
            else checkdamagecombos(x,y+15);
        }
        
        if(deltax<0)
        {
            info = walkflag(x-int(lsteps[int(x)&7]),y+8-(bigHitbox ? 8 : 0),1,left);
            execute(info);
            
            if(!info.isUnwalkable())
            {
                int step=0;
                
                if((DrunkUp()||DrunkDown())&&dir!=up&&dir!=down&&!diagonalMovement)
                {
                    while(step<abs(deltax))
                    {
                        xoff=((int)x-step)&7;
                        
                        if(!xoff) break;
                        
                        step++;
                    }
                }
                else
                {
                    step=abs(deltax);
                }
                
                x=x-step;
                hs_startx-=step;
                
                for(int j=0; j<chainlinks.Count(); j++)
                {
                    chainlinks.spr(j)->x-=step;
                }
                
                if(Lwpns.idFirst(wHookshot)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHookshot))->x-=step;
                }
                
                if(Lwpns.idFirst(wHSHandle)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHSHandle))->x-=step;
                }
            }
            else checkdamagecombos(x-int(lsteps[int(x)&7]),y+8-(bigHitbox ? 8 : 0));
        }
        else if(deltax>0)
        {
            info = walkflag(x+15+2,y+8-(bigHitbox ? 8 : 0),1,right);
            execute(info);
            
            if(!info.isUnwalkable())
            {
                int step=0;
                
                if((DrunkUp()||DrunkDown())&&dir!=up&&dir!=down&&!diagonalMovement)
                {
                    while(step<abs(deltax))
                    {
                        xoff=((int)x+step)&7;
                        
                        if(!xoff) break;
                        
                        step++;
                    }
                }
                else
                {
                    step=abs(deltax);
                }
                
                x=x+step;
                hs_startx+=step;
                
                for(int j=0; j<chainlinks.Count(); j++)
                {
                    chainlinks.spr(j)->x+=step;
                }
                
                if(Lwpns.idFirst(wHookshot)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHookshot))->x+=step;
                }
                
                if(Lwpns.idFirst(wHSHandle)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHSHandle))->x+=step;
                }
            }
            else checkdamagecombos(x+15+2,y+8-(bigHitbox ? 8 : 0));
        }
    }
}

void LinkClass::setNayrusLoveShieldClk(int newclk)
{
    NayrusLoveShieldClk=newclk;
    
    if(decorations.idCount(dNAYRUSLOVESHIELD)==0)
    {
        decoration *dec;
        decorations.add(new dNayrusLoveShield(LinkX(), LinkY(), dNAYRUSLOVESHIELD, 0));
        decorations.spr(decorations.Count()-1)->misc=0;
        decorations.add(new dNayrusLoveShield(LinkX(), LinkY(), dNAYRUSLOVESHIELD, 0));
        dec=(decoration *)decorations.spr(decorations.Count()-1);
        decorations.spr(decorations.Count()-1)->misc=1;
    }
}

int LinkClass::getNayrusLoveShieldClk()
{
    return NayrusLoveShieldClk;
}

int LinkClass::getHoverClk()
{
    return hoverclk;
}

int LinkClass::getHoldClk()
{
    return holdclk;
}

int LinkClass::getLastLensID(){
	return last_lens_id;
}

void LinkClass::setLastLensID(int p_item){
	last_lens_id = p_item;
}

void LinkClass::execute(LinkClass::WalkflagInfo info)
{
    int flags = info.getFlags();
    
    if(flags & WalkflagInfo::CLEARILSWIM)
        ilswim =false;
    else if(flags & WalkflagInfo::SETILSWIM)
        ilswim = true;
        
    if(flags & WalkflagInfo::CLEARCHARGEATTACK)
    {
        charging = 0;
        attackclk = 0;
    }
    
    if(flags & WalkflagInfo::SETDIR)
    {
        dir = info.getDir();
    }
    
    if(flags & WalkflagInfo::SETHOPCLK)
    {
        hopclk = info.getHopClk();
    }
    
    if(flags & WalkflagInfo::SETHOPDIR)
    {
        hopdir = info.getHopDir();
    }
    
}

LinkClass::WalkflagInfo LinkClass::WalkflagInfo::operator ||(LinkClass::WalkflagInfo other)
{
    LinkClass::WalkflagInfo ret;
    ret.newhopclk = newhopclk;
    ret.newdir = newdir;
    ret.newhopdir = (other.newhopdir >-1 ? other.newhopdir : newhopdir);
    
    int flags1 = (flags & ~UNWALKABLE) & (other.flags & ~UNWALKABLE);
    int flags2 = (flags & UNWALKABLE) | (other.flags & UNWALKABLE);
    ret.flags = flags1 | flags2;
    return ret;
}

LinkClass::WalkflagInfo LinkClass::WalkflagInfo::operator &&(LinkClass::WalkflagInfo other)
{
    LinkClass::WalkflagInfo ret;
    ret.newhopclk = newhopclk;
    ret.newdir = newdir;
    ret.newhopdir = (other.newhopdir >-1 ? other.newhopdir : newhopdir);
    
    ret.flags = flags & other.flags;
    return ret;
}

LinkClass::WalkflagInfo LinkClass::WalkflagInfo::operator !()
{
    LinkClass::WalkflagInfo ret;
    ret.newhopclk = newhopclk;
    ret.newdir = newdir;
    ret.newhopdir = newhopdir;
    
    ret.flags = flags ^ UNWALKABLE;
    return ret;
}

// A 3.0 scrolling region (q30_regions.h): Link's centre is past a border inside it, so he goes
// on to that screen at once, as upstream walks between a region's screens. This engine keeps
// one screen live: that screen is loaded and Link's position moves into its coordinates.
// Enemies, items and enemy weapons of the screen he left go, as they would on a scroll; his
// own weapons and the effects come along.
extern sprite_list particles;
void q30_portals_shift(int dx, int dy);     // q30_scripts_sys.h: scripts' portals

void LinkClass::q30_region_handoff(int ndx, int ndy)
{
    const int shx = ndx * 256, shy = ndy * 176;
    const int sdir = ndy < 0 ? up : ndy > 0 ? down : ndx < 0 ? left : right;
    q30_maze_from = currscr;


    q30_region_keep_current();      // the screen he leaves stays drawn as he left it
    q30_region_tag_sprites();       // its enemies, items and enemy weapons stay its own
    q30_region_save_screen_state();
    // (a shop's prices stay up: upstream's update_current_screen leaves them, and they belong to the
    // region's top-left screen whichever screen Link is on)

    // every sprite lives on (upstream keeps a region's sprites in region-wide coordinates):
    // moved into the next screen's coordinates
    sprite_list *moved[] = { &Lwpns, &chainlinks, &decorations, &particles, &guys, &items, &Ewpns };

    for(int k = 0; k < 7; ++k)
        for(int i = 0; i < moved[k]->Count(); ++i)
        {
            moved[k]->spr(i)->x -= shx;
            moved[k]->spr(i)->y -= shy;
        }

    q30_portals_shift(-shx, -shy);

    // and the other places they keep (a trap's home, a jumping enemy's floor, a Lanmola's trail),
    // where the hookshot was fired from and a ladder Link has out
    for(int i = 0; i < guys.Count(); ++i)
        ((enemy *)guys.spr(i))->q30_region_shift(-shx, -shy);

    hs_startx -= shx;
    hs_starty -= shy;

    if(ladderx > 0 || laddery > 0)
    {
        ladderx -= shx;
        laddery -= shy;
    }

    for(int i = 0; i < 176; ++i)
        guygrid[i] = 0;

    q30_armos_reset();

    loaded_guys = loaded_enemies = blockpath = false;
    sle_clk = 0;

    if(fixed_door)
    {
        unsetmapflag(mSECRET);
        fixed_door = false;
    }

    // The region's screens are all live (q30_regions.h): the next one, as it is, becomes the
    // current screen and this one keeps running in its slot, so nothing on either starts over,
    // as walking over a border inside a region is in upstream. Else it loads as any screen.
    const int next = currscr + ndx + ndy * 16;
    const bool live = q30_region_go_live(next);

    if(!live)
    {
        currscr = next;
        homescr = currscr;
        loadscr(0, currdmap, currscr, sdir, false);
    }

    x -= shx;
    y -= shy;

    // a screen visited before in this stay keeps its enemies (alive or killed) and item state;
    // a new one loads them as on any screen change
    if(!q30_region_restore_screen_state())
        did_secret = false;
    entry_x = x;
    entry_y = y;
    q30_respawn_here();
    warpx = warpy = -1;

    naturaldark = ((TheMaps[currmap * MAPSCRS + currscr].flags & fDARK) != 0);

    if(!live)
        ffscript_engine(true);  // (a live screen's FFC scripts are running already)

    // (opendoors: this screen's own shutter count, from q30_region_restore_screen_state)
    markBmap(-1);
    if(q255_region_mapping == 1)    // REGION_MAPPING_PHYSICAL: upstream's update_heroscr marks each screen stepped on
        q30_mark_visited(currscr);
    map_bkgsfx(true);
    playLevelMusic();

    if(!live)
        newscr_clk = frame;     // (live screens: nothing was loaded, as walking on in upstream's region)

    activated_timed_warp = false;
    loadside = sdir ^ 1;

    if(getenv("ZC_EVENTLOG"))
        al_trace("q30 region: Link went on to screen 0x%02X at %d,%d, with %d enemies, %d items, %d enemy weapons\n", currscr, int(x), int(y), guys.Count(), items.Count(), Ewpns.Count());
}

/*** end of link.cpp ***/
