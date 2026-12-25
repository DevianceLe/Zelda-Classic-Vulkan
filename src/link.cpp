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

#include "link_local.h"

// 2.55/3.0 with the newer respawn points: the DMap and screen of the respawn point (entry_x,
// entry_y), upstream's respawn_dmap / respawn_scr. A scroll onto unsafe ground keeps the point
// on the screen Link came from, and a drowning or a fall warps him back to it (go_respawn_point).
long q30_active_wind = 0;        // upstream's active_wind: the whirlwind that has Link (its UID)
static int q30_respawn_dmap = -1, q30_respawn_scr = -1;
void q30_respawn_here()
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

byte lsteps[8] = { 1, 1, 2, 1, 1, 2, 1, 1 };     // (2.55/3.0 scripts can change it: Hero->Steps[])
long q30_hero_shove = 65000;    // 2.55/3.0: Hero->ShoveOffset in 1/10000ths (upstream's shove_offset, 6.5 to start)


// 2.55/3.0: upstream's _walkflag takes Link's position cut off to whole pixels (zfix_round's
// ROUND_TRUNC) where 2.53's fix goes to the nearest. With the fractions of a pixel Link stops on
// in those quests (the swim steps, for one) that decides whether his head meets a ceiling.
extern int q255_header_build;           // q255_basic.cpp: a 2.55 quest's build

// 2.55/3.0: a tall grass or shallow water combo names the sprite drawn over Link's feet
// (upstream's attribytes[6]). 0 keeps iwTallGrass / iwRipples; 2.53 quests always get 0.
static int q30_deco_sprite(int cx, int cy, bool grass, bool any_water = false)
{
    int cid = q30_link_mapcombo(cx, cy);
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

// 2.55+ Hero step rate, in 1/100 pixel per frame (upstream's steprate, tmp_step_boost and
// zinit.heroStep). It sets the walking speed only under qr_NEW_HERO_MOVEMENT or
// qr_NEW_HERO_MOVEMENT2; 2.53 quests never read it.
static int q30_zinit_hero_step = 150;   // zinit.heroStep: the init data, or what a script last wrote
int q30_steprate = 150;
int q30_step_boost = 0;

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
int q30_swim_mult = 2, q30_swim_div = 3;

void q30_set_init_swim_step(int mult, int div)
{
    q30_swim_mult = mult;
    q30_swim_div = div;
}

// Upstream's fast_solid_water_hops and hop_in_delay: with 'Disable LA_HOPPING', and without
// qr_SLOW_SOLID_WATER_HOPS (494), Link hops into solid water as soon as he pushes against it, and hops
// in and out at walking speed. Otherwise he pushes for 22 frames first.

bool q30_fast_water_hops()
{
    return q30_quest_rule(Q30_QR_NO_HOPPING) && !q30_version_rule(494);
}

int q30_hop_in_delay()
{
    return q30_fast_water_hops() ? 1 : 22;
}

bool q30_new_hero_movement()
{
    return q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT) || q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2);
}

// upstream's hero_newstep and hero_newstep_diag (moveOld2, the qr_NEW_HERO_MOVEMENT walk without
// qr_NEW_HERO_MOVEMENT2): the most a step may move, the full step after every step but 1.5 at a
// new game's start, so a game's first step is at most 1.5 pixels.
double q30_hero_newstep = 1.5, q30_hero_newstep_diag = 1.5;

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
bool q30_ss = false;
bool q30_ss_drown = false;       // the drowning under way is upstream's sidedrowning
bool q30_ss_draw = false;        // LinkClass::draw: Link is drawn from the sideswim sets
int q30_dead_fall = 0;           // gameover: the fall's clock when Link died falling into a pit (upstream's fallclk stays)
int q30_ss_dir = right;          // upstream's sideswimdir
// The init data's steps (1/100 pixel a frame), jump out of the water and swim gravity (1/10000).
long q30_ss_up = 150, q30_ss_side = 100, q30_ss_down = 75;
long q30_ss_jump = 0, q30_ss_grav = 5;
// 2.55/3.0: Link is on a sideview ladder (upstream's on_sideview_ladder; only ever set where a
// sideview ladder flag is, so never in a 2.53 quest)
bool q30_on_svladder = false;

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
byte q30_layer_grid[2][22];

// 2.55+ slopes are ground in sideview. q30_slope_under is false at once on a screen with none.
// Water for a sideview swim: upstream's iswaterex (maps.cpp) as Link asks it at a point. Besides
// the screen's own combo it is water put on layers 1 and 2 (qr_WATER_ON_LAYER_1 and _2); a bridge
// combo over it, solid water under qr_NO_SOLID_SWIM, and solid water Link can't swim (not enough
// flippers, or lava without the flippers' flag 3) are not water. Returns the combo, 0 for none.
// shallow: shallow water counts too (upstream's ShallowCheck: the combo type, or water with its flag 4).
bool q30_ignore_dive_under = false;  // (the water as it would be with Link at the surface)
bool q30_water_nohero = false;       // (a sprite's water: upstream's iswaterex with hero false)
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

int q30_ss_water(int x, int y, bool shallow)
{
    int q30_r;  // (a 3.0 scrolling region: past the screen's edge, the region's screen there)

    if(q30_region_look(x, y, [](int px, int py, void *s) -> int { return q30_ss_water(px, py, s != NULL); }, shallow ? &q30_r : NULL, &q30_r))
        return q30_r;

    x = vbound(x, 0, 255);
    y = vbound(y, 0, 175);

    if(!q30_quest_rule(217))    // without qr_SMARTER_WATER: the screen's combo alone (an FFC's there, for q30_water_ffc: FFORCOMBO)
    {
        const int ffc = q30_water_ffc ? q30_ffc_index_at(x, y) : -1;
        const int cid = ffc >= 0 ? int(tmpscr->ffdata[ffc]) : q30_link_mapcombo(x, y), b = ((x & 8) ? 2 : 0) + ((y & 8) ? 1 : 0);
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

    if(!(ffc >= 0 ? int(tmpscr->ffdata[ffc]) : q30_link_mapcombo(x, y)))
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
bool q30_ss_drowns(int cid)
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
int q30_mc_x = 0, q30_mc_y = 0, q30_mc_combo = -1;

// Link's slope state (upstream keeps these in the sprite): where his box was when this
// frame began, the gradient of the slope he stands on, and how long that holds.
int q30_slope_ox = 0, q30_slope_oy = 0;
int q30_slopeid = 0;
int q30_onplatid = 0;
bool q30_platformfell = false;
FILE *q30_slope_trace = NULL;     // ZC_SLOPE_TRACE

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
int q30_paid_swing = 0;

// 2.55/3.0: the scroll the current spin attack or quake hammer was made with (upstream's
// currentscroll; -1 none): its power counts to the end, whatever Link can still pay for
int q30_spin_scroll = -1;

int q30_raft_clk = 0;            // upstream's raftclk: frames on the raft, for slow ones

// 2.55/3.0: the hit that q30_hit_events looked at last doesn't knock Link back (upstream's divprot_kb)
bool q30_hit_nokb = false;
bool q30_hit_safe = false;       // nor does it hurt him (upstream's divineprot)

// 2.55/3.0: whether Stomp Boots landing on the enemy weapon break it: their attribute 2 has the
// shields' bits, one for each kind of weapon (upstream's sh_check in EwpnHit)
bool q30_stomp_breaks(long bits, const weapon *w)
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
bool q30_swing_refused(int item, int paid)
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
bool q30_used_cooldown(int itemid)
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
bool q30_fire_custom_weapon(int itemid, int wx, int wy, int wz)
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
int q30_jump_count = 0;          // extra_jump_count: jumps made in the air since he last stood
int q30_coyote = 0;              // coyotetime: frames since he last stood, 65535 once he jumps
int q30_rocs_held = -1;          // last_rocs_id: the feather whose button is held this frame
int q30_rocs_jumped = -1;        // current_rocs_jump_id: a flag 6 feather's jump, while he rises
bool q30_rocs_released = false;  // released_jump_button
int q30_hover_rest = 0;          // the hover time an air jump put off (upstream's negative hoverclk)
bool q30_hover_out = false;      // HOV_OUT: flag 1 hover boots used up until he lands
static bool q30_pit_hover_out = false;  // HOV_PITFALL_OUT: used up over a pit, until he is off it

// a "Cutscene Effects" combo walks him to this place (region pixels, 1/10000: upstream's autowalk_dest_x / _y)
bool q30_aw_on = false;
int q30_aw_x = 0, q30_aw_y = 0;
bool q30_no_control = false;            // (q30_triggers.h)
bool q30_in_animate = false;     // LinkClass::animate runs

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
int q30_rocs_pressed()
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

int q30_hero_gravity(double vfall)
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

int q30_hero_terminalv()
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
bool q30_hover_land_only()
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
bool q30_shield_roc_no_script()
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
bool q30_item_action_script(int itemid, bool paid_magic)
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
bool q30_shield_covers(int wdir, int itm)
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
double q30_shield_step(double step)
{
    const int s = q30_current_shield(true);

    if(s < 0 || !q30_item_flag(s, Q30_ITEM_FLAG10))
        return step;

    double perc = itemsbuf[s].misc7 / 100.0;

    if(perc < 0)
        perc = -perc + 1;

    return step * perc + itemsbuf[s].misc8 / 100.0;
}
void q30_shield_jinx_tick();

// 2.55/3.0 conveyors: upstream's newconveyorclk, is_conveyor_stunned and is_on_conveyor start over
// (HeroClass::init and resetflags); q30_check_conveyor counts them
int q30_conv_on = 0;
// upstream's conv_forcedir (flag 3: the way Link faces while the conveyor has him, even walking)
// and convey_forcex / convey_forcey (flag 6 under qr_NEW_HERO_MOVEMENT2: the conveyor walks him)
int q30_conv_forcedir = -1;
double q30_convey_forcex = 0, q30_convey_forcey = 0;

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
