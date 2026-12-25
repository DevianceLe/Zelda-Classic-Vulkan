// link_local.h: what the files of Link's class share among themselves (link.cpp, link_draw.cpp, link_combat.cpp,
// link_move.cpp, link_warp.cpp, link_items.cpp). Nothing else includes it: link.h is what the rest of the game sees.

#ifndef _LINK_LOCAL_H_
#define _LINK_LOCAL_H_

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

// ---- types

// 2.55/3.0 (upstream's LF_PAID_SWORD_COST, LF_PAID_WAND_COST and LF_PAID_CBYRNA_COST): a sword or wand
// with flag 6 has been paid for as it was swung, so its beam or magic isn't paid for again. (The
// cane's is set by its first swing and nothing takes it back, so later swings are free there.)
enum { Q30_PAID_SWORD = 1, Q30_PAID_WAND = 2, Q30_PAID_BYRNA = 4 };

// ---- variables (in link.cpp where nothing else is said)
extern long q30_active_wind;
extern int link_count;
extern int link_animation_speed;
extern int z3step;
extern bool did_scripta;
extern bool did_scriptb;
extern bool did_scriptl;
extern int dowpn;
extern int directItem;
extern int directItemA;
extern int directItemB;
extern int directWpn;
extern int whistleitem;
extern word g_doscript;
extern byte lsteps[8];
extern long q30_hero_shove;
extern word quest_header_zelda_version;
extern int q255_header_version[3];      // q255_basic.cpp: a 2.55/3.0 quest's header version
extern int q30_steprate;
extern int q30_step_boost;
extern int q30_swim_mult, q30_swim_div;
extern int q30_game_frame_base;     // zelda.cpp (upstream's global_frame = frame - this during the frame)
extern double q30_hero_newstep, q30_hero_newstep_diag;
extern bool q30_ss;
extern bool q30_ss_drown;
extern bool q30_ss_draw;
extern int q30_dead_fall;
extern int q30_ss_dir;
extern long q30_ss_up, q30_ss_side, q30_ss_down;
extern long q30_ss_jump, q30_ss_grav;
extern bool q30_on_svladder;
extern byte q30_layer_grid[2][22];
extern bool q30_ignore_dive_under;
extern bool q30_water_nohero;
extern int q30_mc_x, q30_mc_y, q30_mc_combo;
extern int q30_slope_ox, q30_slope_oy;
extern int q30_slopeid;
extern int q30_onplatid;
extern bool q30_platformfell;
extern FILE *q30_slope_trace;
extern int q30_paid_swing;
extern int q30_spin_scroll;
extern int q30_raft_clk;
extern bool q30_hit_nokb;
extern bool q30_hit_safe;
extern int q30_jump_count;
extern int q30_coyote;
extern int q30_rocs_held;
extern int q30_rocs_jumped;
extern bool q30_rocs_released;
extern int q30_hover_rest;
extern bool q30_hover_out;
extern bool q30_aw_on;
extern int q30_aw_x, q30_aw_y;
extern bool q30_no_control;
extern bool q30_in_animate;
extern int q30_conv_on;
extern int q30_conv_forcedir;
extern double q30_convey_forcex, q30_convey_forcey;
extern int q30_hero_kill;    // link_draw.cpp
extern bool q30_hero_nostep;    // link_draw.cpp
extern int potion_life;    // link_combat.cpp
extern int potion_magic;    // link_combat.cpp
extern int g_raft_x, g_raft_y;    // link_move.cpp
extern int q255_region_mapping;         // q255_init.cpp: the init data's region mapping (0 full, 1 physical)
extern bool did_secret;    // link_warp.cpp
extern sprite_list particles;                      // zelda.cpp
extern int q30_maze_from;    // link_warp.cpp
extern int Xwpn, Ywpn, directItemX, directItemY, q30_xpos, q30_ypos;    // link_items.cpp
extern bool q30_btn_item0[4];    // link_items.cpp
extern int q30_forced_awpn, q30_forced_bwpn;    // link_items.cpp

// ---- functions (likewise)
void q30_respawn_here();
void playLevelMusic();
bool q30_classic_dungeon_charting();    // zc_subscr.cpp: 2.55/3.0 rules 213 and 212 (with readrules' compat)
bool q30_no_overworld_charting();
bool q30_fast_water_hops();
int q30_hop_in_delay();
bool q30_new_hero_movement();
int q30_ss_water(int x, int y, bool shallow = false);
bool q30_ss_drowns(int cid);
bool is_moving();
bool q30_shield_jinxed();            // q30_scripts_regs.h: a newer quest's script jinxed the shield
bool q30_item_jinx_ok(int item, bool sword);
long q30_live_state(int what, bool write, long value);  // q30_triggers.cpp (12: Hero->LiftFlags)
bool q30_on_cooldown(int itm);
void q30_start_cooldown(int itm);
bool q30_stomp_breaks(long bits, const weapon *w);
bool q30_swing_refused(int item, int paid);
bool q30_used_cooldown(int itemid);
bool q30_fire_custom_weapon(int itemid, int wx, int wy, int wz);
int q30_rocs_pressed();
int q30_hero_gravity(double vfall);
int q30_hero_terminalv();
bool q30_hover_land_only();
bool q30_using_active_shield(int itm);
int q30_current_shield(bool require_active);
bool q30_shield_roc_no_script();
bool q30_item_action_script(int itemid, bool paid_magic);
bool q30_shield_covers(int wdir, int itm);
double q30_shield_step(double step);
void q30_shield_jinx_reset(bool all);
void q30_bubble_shield_jinx(int guy, int dm7, int divisor, bool ringflag1);   // (q30_scripts_regs.h)
bool isRaftFlag(int flag);
int q30_warp_sfx(int cid);    // link_combat.cpp
bool q30_step_on(int cid, int px);    // link_combat.cpp
bool q30_bridge_covered(int px, int py);    // link_combat.cpp
void q30_special_corners(int *types, int *cids, int x1, int x2, int y1, int y2);    // link_combat.cpp
void do_lens();    // link_combat.cpp
void q30_raft_sfx(int x);    // link_move.cpp
bool q30_just_landed(int x, int y);    // link_move.cpp
void q30_mark_visited(int sc);          // zc_subscr.cpp: upstream's mark_visited (2.55/3.0 only)
void next_screen_xy(int &cx, int &cy, int cdir);    // link_move.cpp
bool q30_maze_active();    // link_warp.cpp
int q30_sprite_index(sprite_list &list, int index, long uid);    // link_combat.cpp
int enemy_dp(int index);    // link_items.cpp
int ewpn_dp(int index);    // link_items.cpp
int lwpn_dp(int index);    // link_items.cpp
bool checkmagiccost(int itemid);    // link_items.cpp
void paymagiccost(int itemid, bool ignore_timer);    // link_items.cpp
int Bweapon(int pos);    // link_items.cpp
void stopCaneOfByrna();    // link_items.cpp
bool isWpnPressed(int wpn);    // link_items.cpp
int getWpnPressed(int itype);    // link_items.cpp
void selectNextAWpn(int type);    // link_items.cpp
void selectNextBWpn(int type);    // link_items.cpp
void verifyAWpn();    // link_items.cpp
void verifyBWpn();    // link_items.cpp
void verifyBothWeapons();    // link_items.cpp
bool q30_use_x_button();    // link_items.cpp
bool q30_use_y_button();    // link_items.cpp
bool q30_paged_buttons();    // link_items.cpp
void q30_btn_shift(int b, int dir, bool deselect);    // link_items.cpp
void q30_unforce_extra_buttons(int itemid);    // link_items.cpp
void q30_verify_extra_buttons();    // link_items.cpp
void q30_select_next_button_item(bool x, int type);    // link_items.cpp
int selectWpn_new(int type, int startpos, int forbiddenpos, bool any_stop);    // link_items.cpp
void getitem(int id, bool nosound);    // link_items.cpp
bool q30_heavy_boots();    // link_move.cpp

// ---- small ones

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

// 2.55+ movement rules: no snap to the half-tile grid while walking.
static inline bool q30_no_gridlock()
{
    return q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) || q30_quest_rule(Q30_QR_DISABLE_4WAY_GRIDLOCK);
}

static inline int q30_mapcombo(int x, int y)
{
    q30_mc_x = x;
    q30_mc_y = y;
    return q30_mc_combo = q30_link_mapcombo(x, y);
}

static inline bool q30_iswater(int combo)
{
    const bool noted = combo == q30_mc_combo;

    q30_mc_combo = -1;
    return noted && q30_active() ? q30_ss_water(q30_mc_x, q30_mc_y) != 0 : (iswater)(combo);
}

static inline int q30_raw(fix v)
{
    return (int)floor(double(v) * 10000 + 0.5);
}

static inline int q30_sign(int v)
{
    return v < 0 ? -1 : 1;
}

// upstream's zfix::getInt, which its whole-pixel look-ups here go through: the nearest pixel,
// halves away from 0 (not cut off, as the free walk's q30_round)
static inline int q30_ss_int(double v)
{
    return (int)(v < 0 ? ceil(v - 0.5) : floor(v + 0.5));
}


#define MAPCOMBO(x, y) q30_mapcombo((x), (y))
#define iswater(c) q30_iswater(c)

#undef ON_SIDEPLATFORM
#define ON_SIDEPLATFORM (_walkflag(x+4,y+16,0) || (y>=160 && currscr>=0x70 && !(tmpscr->flags2&wfDOWN)) || q30_slope_under(0, false))

#endif
