// guys_local.h: what the files of the enemies share among themselves (guys.cpp and guys_*.cpp). Nothing else
// includes it: guys.h is what the rest of the game sees.

#ifndef _GUYS_LOCAL_H_
#define _GUYS_LOCAL_H_


#include "precompiled.h" //always first

#include "port/game/q30_scripts.h"
#include "port/game/zc_rng.h"       // the game's random numbers (2.55/3.0: upstream's generators)
#include "port/game/q30_math.h"     // zc_sin & co.: upstream's deterministic trig for 2.55/3.0 quests
#include "port/game/q30_triggers.h"
#include "port/game/q30_regions.h"

#include <string.h>
#include <stdio.h>
#include "zc_alleg.h"
#include "guys.h"
#include "zelda.h"
#include "zsys.h"
#include "maps.h"
#include "link.h"
#include "subscr.h"
#include "ffscript.h"
#include "gamedata.h"
#include "defdata.h"
#include "mem_debug.h"
#include "zscriptversion.h"

#undef ON_SIDEPLATFORM
#define ON_SIDEPLATFORM (q30_active() ? q30_on_sv_platform() : (_walkflag(x+4,y+16,0) || (y>=160 && currscr>=0x70 && !(tmpscr->flags2&wfDOWN))))

// If an enemy is this far out of the playing field, just remove it.
// (In a 3.0 scrolling region the playing field is the region: q30_region_bounds.)
#define OUTOFBOUNDS q30_out_of_bounds(int(x), int(y), (q30_sideview_gravity(tmpscr) && canfall(id)) != 0)
#define q30_rock_x() q30_region_rock_x(getUID())
#define q30_rock_top() q30_region_rock_top()
#define q30_rock_bottom() q30_region_rock_bottom()

// ---- types
// an orbiter of the reworked Patra (upstream's esPatra: its own fire clocks)
class esPatra30 : public esPatra
{
public:
    int clk4, clk5;
    esPatra30(fix X, fix Y, int Id, int Clk) : esPatra(X, Y, Id, Clk), clk4(0), clk5(0) {}
};
class ePatra30 : public ePatra
{
public:
    long dmisc16, dmisc17, dmisc18, dmisc19, dmisc20, dmisc21, dmisc22, dmisc23, dmisc24, dmisc25, dmisc26,
         dmisc27, dmisc28, dmisc29, dmisc30, dmisc31, dmisc32;
    int clk4, clk5, clk6, clk7;

    ePatra30(fix X, fix Y, int Id, int Clk);
    virtual bool animate(int index);
    virtual void draw(BITMAP *dest);
    void FirePatraWeapon();
    bool IsBigAnim() const { return anim == a4FRM8DIRB || anim == a2FRMB; }
    weapon *last_ewpn() { return Ewpns.Count() > 0 ? (weapon *)Ewpns.spr(Ewpns.Count() - 1) : NULL; }
    bool add_ewpn(int ax, int ay, int az, int adir)
    {
        const int before = Ewpns.Count();
        addEwpn(ax, ay, az, wpn, 3, wdp, adir, getUID(), q30_fz_px());
        return Ewpns.Count() > before;
    }
};

// ---- variables (in guys.cpp where nothing else is said)
extern LinkClass   Link;
extern sprite_list  guys, items, Ewpns, Lwpns, Sitems, chainlinks, decorations;
extern zinitdata    zinit;
extern int repaircharge;
extern bool adjustmagic;
extern bool learnslash;
extern int wallm_load_clk;
extern int sle_x, sle_y, sle_cnt, sle_clk;
extern int vhead;
extern int guycarryingitem;
extern byte emulation_patches[emuLAST];
extern word quest_header_zelda_version;
extern word quest_header_zelda_build;
extern int q255_header_build;           // q255_basic.cpp: a 2.55/3.0 quest's header build
extern int q255_region_mapping;         // q255_init.cpp: the init data's region mapping (0 full, 1 physical)
extern dword q255_compat_rule_version;      // q255_core.cpp
extern int q30_game_frame_base;             // zelda.cpp (upstream's global_frame = frame - this during the frame)
extern int q255_guys_version;                // q255_guys.cpp: the GUY section's version
extern int g_q30_ask;
extern bool g_q30_kb;
extern bool g_q30_turn_old;    // guys_move.cpp
extern enemy *q30_patra_parent;    // guys_bosses.cpp

// ---- functions (likewise)
void q30_mark_visited(int sc);          // zc_subscr.cpp: upstream's mark_visited (2.55/3.0 only)
bool quest_192_210();
bool quest_250_before_build29();
void playLevelMusic();
bool q30_slopes_here();
int q30_check_slope(int tx, int ty, int tw, int th, bool fallthrough, bool platformonly);
bool q30_npc_jump_step(enemy *e, double dy);    // q30_scripts_cmds.h
void q30_weapon_no_pitfall(weapon *w);          // q30_weapon_fx.h
bool q30_out_of_bounds(int x, int y, bool falls);
int random_layer_enemy();    // guys_spawn.cpp
int count_layer_enemies();    // guys_spawn.cpp
bool q30_active();
void q30_kill_minions(enemy *e);    // guys_spawn.cpp
int q30_summon_enemy(enemy *e, int id, int count, int limit, bool random_count);    // guys_spawn.cpp
bool q30_uses_fakez(enemy *e);    // guys_spawn.cpp
int q30_summon_layered_enemies(enemy *e, int count, int limit, bool random_count);    // guys_spawn.cpp
int q30_npc_knockback(sprite *e, bool *no_slide);   // q30_scripts_engine.h: 2.55/3.0, as a script left it
int q30_flash_frame();
const Q30GuyData *q30_guy_data(int guy);     // q30_scripts_data.h: what the 2.55/3.0 reader kept, or NULL
int fire_sfx(enemy *e, int w, bool secondary = false);
int fire_sfx_or(enemy *e, int dflt);
void q30_shot_fakez(const sprite *e);
int link_on_wall();
bool tooclose(int x,int y,int d);
bool groundblocked(int dx, int dy);
bool flyerblocked(int dx, int dy, int special);
bool m_walkflag(int dx,int dy,int special, int x=-1000, int y=-1000);
bool q30_flyerblocked(dword mf, int dx, int dy, int special, bool kb);
bool q30_pit4(int dx, int dy);
bool q30_home_place(enemy *e);
bool q30_out_of_hp(enemy *e);
bool q30_enemy_death_event(long uid);
long q30_zf(fix f);    // guys_move.cpp
bool q30_eflag5(int id);    // guys_move.cpp
int wpnsfx(int wpn);    // guys_enemies.cpp
void addEwpn(int x,int y,int z,int id,int type,int power,int dir, int parentid, int fakez);    // guys_spawn.cpp
void additem(int x,int y,int id,int pickup);    // guys_spawn.cpp
void additem(int x,int y,int id,int pickup,int clk);    // guys_spawn.cpp
void kill_em_all();    // guys_spawn.cpp
void movefairy2(fix x,fix y,int misc);    // guys_spawn.cpp
int addenemy(int x,int y,int id,int clk);    // guys_spawn.cpp
int addenemy(int x,int y,int z,int id,int clk);    // guys_spawn.cpp
bool isflier(int id);    // guys_spawn.cpp
bool canfall(int id);    // guys_spawn.cpp
void never_return(int index);    // guys_spawn.cpp
void setupscreen();    // guys_text.cpp
bool q30_patra_reworked(int id);    // guys_bosses.cpp (a file it includes)

// ---- small ones

// Falling rocks and boulders in a 3.0 scrolling region (upstream's eRock / eBoulder): they rain in
// the column of the screen they came from, from the top of the viewport to its bottom. Anywhere
// else: 0, 0 and 176, as ever.
// A position snapped to the 16 (8) pixel grid: 2.53 masks it into the screen (& 0xF0); in a 3.0
// scrolling region positions run past 255 and below 0 on the other screens, and it is rounded down
// where it is (upstream's TRUNCATE_TILE).
static inline int q30_tile16(int v) { return q30_region_on() ? (v & ~15) : (v & 0xF0); }


struct Q30Ask
{
    const int was;
    Q30Ask(dword mf, bool kb) : was(g_q30_ask) { g_q30_ask = ((mf & 0x1000) ? 1 : 0) | (((mf & 0x70) || (kb && (mf & 0x08))) ? 2 : 0); }
    ~Q30Ask() { g_q30_ask = was; }
};


struct Q30KnockbackMove
{
    Q30KnockbackMove() { g_q30_kb = true; }
    ~Q30KnockbackMove() { g_q30_kb = false; }
};

#endif
