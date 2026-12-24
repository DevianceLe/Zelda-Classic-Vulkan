// The ZScript engine for 2.55 and 3.0 quests: every script type 2.53 has no slot for.
//
// All of this is keyed beside 2.53's own structures (sprite uid, script slot, combo
// position), and is empty for a 2.53 quest, so nothing here reaches a 2.53 quest's behaviour.

#ifndef ZC_Q30_SCRIPTS_H
#define ZC_Q30_SCRIPTS_H

#include <map>
#include <string>
#include <vector>

#include "q30.h"

// Script types past 2.53's (see SCRIPT_* in ffscript.h: global, ffc, screen, link, item, lwpn,
// npc, subscreen, ewpn are 0..8).
enum
{
    SCRIPT_DMAP = 9, SCRIPT_ITEMSPRITE, SCRIPT_ACTIVESUB, SCRIPT_PASSIVESUB, SCRIPT_COMBO,
    SCRIPT_ONMAP, SCRIPT_GENERIC, SCRIPT_GENERICFROZEN, SCRIPT_ENGINESUB
};

// How many slots each table has; upstream's limits.
enum
{
    Q30_GLOBAL_SLOTS = 8, Q30_HERO_SLOTS = 5, Q30_LWPN_SLOTS = 256, Q30_EWPN_SLOTS = 256, Q30_DMAP_SLOTS = 256,
    Q30_ITEMSPRITE_SLOTS = 256, Q30_COMBO_SLOTS = 512, Q30_GENERIC_SLOTS = 512, Q30_SUBSCREEN_SLOTS = 256
};

// Written by the script reader (q255_scripts.cpp), read by the engine (ffscript.cpp).
extern ffscript *q30_global_scripts[Q30_GLOBAL_SLOTS]; // slots 4..7; 0..3 are 2.53's globalscripts[]
extern ffscript *q30_hero_scripts[Q30_HERO_SLOTS];
extern ffscript *q30_lwpn_scripts[Q30_LWPN_SLOTS];
extern ffscript *q30_ewpn_scripts[Q30_EWPN_SLOTS];
extern ffscript *q30_dmap_scripts[Q30_DMAP_SLOTS];
extern ffscript *q30_itemsprite_scripts[Q30_ITEMSPRITE_SLOTS];
extern ffscript *q30_combo_scripts[Q30_COMBO_SLOTS];
extern ffscript *q30_generic_scripts[Q30_GENERIC_SLOTS];
extern ffscript *q30_subscreen_scripts[Q30_SUBSCREEN_SLOTS];

// Name binding: slot number by the name the quest gave it, as Game->GetNPCScript("name") etc. need.
enum { q30_names_ffc, q30_names_global, q30_names_item, q30_names_npc, q30_names_lweapon, q30_names_eweapon,
       q30_names_hero, q30_names_dmap, q30_names_screen, q30_names_itemsprite, q30_names_combo, q30_names_generic,
       q30_names_subscreen, q30_names_count };
extern std::map<std::string, int> q30_script_names[q30_names_count];

void q30_script_tables_reset(); // quest load: frees every slot above

// The script debugger (q30_scripts_debug.h; port/debugger30)
extern bool q30_debugger_quiet;     // script errors aren't logged: it is only reading values
extern int q30_log_print_traces;    // the log says where each line a script prints came from
void q30_debugger_quest_data(const unsigned char *bytes, size_t n);     // the debug data of the quest being loaded
std::string q30_script_trace();     // "\n  at file:line..." of the script that runs; empty without debug data
void q30_script_printed(const std::string &text, bool error);
bool q30_debugger_is_open();
void q30_debugger_show(bool on);
void q30_debugger_frame();
bool q30_debugger_state_asked();    // since the last call, the user asked it to go on, to stop or for a step
void q30_debugger_exit();

// Per-enemy, per-item script and weapon-script settings, filled by the readers.
void q30_clear_guy_scripts();
void q30_set_guy_script(int guy, word script, const long *initd);
const Q30ScriptRef *q30_guy_script(int guy);
void q30_set_guy_weapon_script(int guy, word script, const long *initd);
void q30_set_guy_moveflags(int guy, dword flags);
dword q30_guy_moveflags(int guy);            // 0 when the enemy's editor data sets none
class sprite;
dword q30_npc_moveflags(sprite *e);          // a live enemy's move flags (its data's, then what scripts set)
const Q30ScriptRef *q30_guy_weapon_script(int guy);

// Item and enemy fields 2.53's structures have no room for (q30_scripts_regs.h).
void q30_clear_item_extras();
void q30_clear_guy_extras();
void q30_set_item_display_name(int item, const char *name);
void q30_set_item_override_flags(int item, int flags);
void q30_set_guy_wpnsprite(int guy, int spr);
std::string q30_item_shown_name(int item);   // the display name if it has one, else its name

// Dark rooms (q30_scripts_light.h): the quest's lighting defaults, and the lights scripts draw.
void q30_set_light_init(int dith_type, int dith_arg, int dith_perc, int light_rad, int trans_perc, int dark_color);
// Init data's light wave (INIT v40+): every light's radius swings by up to size pixels, a full
// swing every 2 * rate frames (0: steady), as upstream's calc_wave_rad.
void q30_set_light_wave(int rate, int size);
int q30_default_light_radius();
// Adds them to the 256x176 dark mask (0 lit, 1 dark, 2 half), whose top-left is the view's:
// (vx, vy) relative to the current screen's top-left (a scrolling region's camera, else 0, 0).
void q30_script_lights(BITMAP *mask, int vx, int vy);
// A part of the dark mask showing one screen (x1, y1 exclusive), and whether that screen is
// "dark transparent" (q30_darkness_draw).
struct Q30DarkArea
{
    int x0, y0, x1, y1;
    bool trans;
};

// What each upstream subscreen widget became, from the subscreen reader (q30_scripts_subscr.h).
// list: 0 active, 1 passive, 2 overlay, 3 map; slot: custom_subscreen[] index or -1; obj: the
// widget's index in that subscreen's objects, -1 if it isn't drawn.
void q30_sub_clear();
void q30_sub_read_new_format(); // the section is in the new format (version 8+)
bool q30_sub_none_active();     // ... and has no active subscreen
void q30_sub_begin(int list, int slot, const char *name);
void q30_sub_page(int list, int cursor_pos);
void q30_sub_widget(int list, int type, const char *label, int obj, int posflags, int x, int y, int w, int h,
                    int pos, dword genflags, dword flags, int pg_mode, int pg_btns, int pg_targ);
struct subscreen_object;
// Page changes (upstream's ZCSubscreen page buttons, SubscrPageTransition, widget pg_*): the
// subscreen's left/right page buttons and flags (with the A, B, X and Y buttons' slots on a new
// game, upstream's def_btns), a page's button transitions, and each page's 2.53 objects (count
// of them in objs), kept so a page can be swapped in.
void q30_sub_settings(int list, dword flags, int btn_left, int btn_right, const word *def_btns);
void q30_sub_page_trans(int list, int btns, int mode, int targ, int flags);
void q30_sub_page_objects(int list, const subscreen_object *objs, int count);

// The animation of a page change (upstream SubscrTransition): type 0 instant, 1 slide
// (arg 0 direction, arg 1 speed in 1/10000 pixels), 2 pixellate (arg 0 bit 1 invert, arg 1
// frames, args 2-3 pattern offsets); a sound for any type.
struct Q30SubTrans
{
    int type, sfx, flags;
    long arg[4];
};
// which: 0 the page transition just added, 1 the widget just added (its page button), 2 the
// subscreen's left page button, 3 its right one
void q30_sub_trans(int list, int which, const Q30SubTrans &t);

// A widget's display conditions (upstream SubscrWidget req_*, 3.0's subscreen sections 14 and
// up): it is drawn, and the cursor stops on it, only while they hold (SubscrWidget::check_conditions).
struct Q30SubCond
{
    dword genflags;                                 // the widget's, for its SUBSCRFLAG_REQ_* bits
    std::vector<int> owned, unowned;                // items
    int counter, counter_val, counter_cond;         // counter (crNONE -1), value, CONDTY_*
    int litems, litem_level;                        // level items, their level (-1: current)
    std::vector<int> floors, levels, dmaps, maps, screens;
    int scrstate_map, scrstate_scr;                 // map + 1 (0: current), screen (-1: current)
    dword scrstate, exstate, lvlstate;
    int lstate_level;                               // -1: current
    bool disabled;                                  // SubscrWidget is_disabled (set by script)
};
inline bool q30_sub_cond_used(const Q30SubCond &c)  // false when nothing is asked
{
    return !c.owned.empty() || !c.unowned.empty() || (c.counter != -1 && c.counter_cond != 0) || c.litems ||
           !c.floors.empty() || !c.levels.empty() || !c.dmaps.empty() || !c.maps.empty() || !c.screens.empty() ||
           ((c.scrstate_map || c.scrstate_scr < 0) && (c.scrstate || c.exstate)) || c.lvlstate || c.disabled;
}
// The objects [first, end) of the page being read come from a widget with these conditions.
void q30_sub_widget_cond(int list, int first, int end, const Q30SubCond &c);
// The last widget's type-specific values as the quest has them (upstream's SW_* members the
// SUBWIDGTY_ registers read), colours as type/colour pairs (SubscrColorInfo).
struct Q30SubTy
{
    int anim_val, container, frames, speed, delay, units, gauge_wid, gauge_hei, hspace, vspace, grid_x, grid_y;
    long inf_item, per_container, total, showdrain;
    int btn, costind, infchar, mindig, maxdig, number, frame_cset, piece_cset, litems;
    long infitm, iclass, iid, frame_tile, piece_tile;
    int ctrs[3];                    // a counter's counters, a misc gauge's or percent bar's counter
    enum { C_TXT2, C_SHD2, C_BG2, C_PLR, C_CMPBLNK, C_CMPOFF, C_ROOM, C_VIS, C_UNVIS, C_RBG, C_COUNT };
    byte ctype[C_COUNT];
    short color[C_COUNT];
};
void q30_sub_ty_defaults(Q30SubTy &t);
// The last widget's: type values, all of its display conditions (and whether it is disabled), its
// cursor neighbours (up, down, left, right) and the objects [first, end) it became.
void q30_sub_widget_more(int list, const Q30SubTy &ty, const Q30SubCond &req, bool disabled, const int *dirs, int first, int end);
// The last widget's selected text override (upstream override_text: what a selected text widget
// shows while the cursor is on it, in place of an item's name).
void q30_sub_widget_seltext(int list, const char *text);
// A selector override (upstream SubscrSelectorInfo): where it is drawn and, for the A and B
// selectors, the tiles, the size they are taken at and their animation. A widget's (with
// SUBSCRFLAG_SELOVERRIDE) places the selector at x, y, w, h; the subscreen's (SUBFLAG_ACT_OVERRIDESEL)
// adds them to the selected widget's box.
struct Q30SubSel
{
    int x, y, w, h;
    struct { int sw, sh; long tile; int cset, frames, speed, delay; } t[2];
};
void q30_sub_widget_sel(int list, const Q30SubSel &sel);    // the last widget's
void q30_sub_selector(int list, const Q30SubSel &sel);      // the subscreen being read's
// The last widget's generic script (upstream generic_scrconfig): run frozen when one of the
// buttons (INT_BTN_* bits) is pressed with the cursor on it.
void q30_sub_widget_script(int list, int script, int btns, const long *initd, long inst);
void q30_set_fixed_script_initd(bool hero, int slot, const long *initd);    // init data: a global or Hero script's arguments
void q30_clear_fixed_script_initd();
void q30_sub_widget_digits(int list, int maxdigits);       // the last counter widget's max digits
// The subscreen being read's own script (upstream ZCSubscreen scrconfig) and its InitD.
void q30_sub_script(int list, int script, const long *initd, long inst);
// dosubscr (zc_subscr.cpp): the open active subscreen's own script, as upstream's
// run_active_subscript; true when it closed the subscreen. _reset starts it afresh (upstream
// initZScriptSubscreenScript on opening, ScopedScriptEngineDataClear on closing).
bool q30_run_subscreen_script();
void q30_subscreen_script_reset();

// The screen script data (Screen->Data[]) a new game starts with, from the init data reader
// (q30_scripts_save.h). key -1 only sets the size.
void q30_clear_screen_data_init();
void q30_set_screen_data_init(int index, long size, int key, long value);

// Game->GameOverScreen[] and GameOverStrings[], for title.cpp's game_over.
bool q30_gameover_custom();
int q30_gameover_setting(int index);     // upstream's SAVESC_* order
const char *q30_gameover_text(int line); // CONTINUE, SAVE, RETRY; NULL for the default text

void q30_clear_item_scripts();
void q30_set_item_sprite_script(int item, word script, const long *initd);
const Q30ScriptRef *q30_item_sprite_script(int item);
void q30_set_item_weapon_script(int item, word script, const long *initd);
const Q30ScriptRef *q30_item_weapon_script(int item);

// The stages of a frame a generic script can wait for (upstream's scr_timing; scripts pass these
// numbers to WaitTo, so PRE_DRAW must keep its place even where nothing else uses it).
enum
{
    Z30T_START_FRAME, Z30T_POST_COMBO_ANIM, Z30T_POST_POLL_INPUT, Z30T_POST_FFCS, Z30T_POST_GLOBAL_ACTIVE,
    Z30T_POST_PLAYER_ACTIVE, Z30T_POST_DMAPDATA_ACTIVE, Z30T_POST_DMAPDATA_PASSIVESUBSCREEN, Z30T_POST_COMBOSCRIPT,
    Z30T_POST_PUSHBLOCK, Z30T_POST_ITEMSPRITE_SCRIPT, Z30T_POST_ITEMSPRITE_ANIMATE, Z30T_POST_NPC_ANIMATE,
    Z30T_POST_EWPN_ANIMATE, Z30T_POST_EWPN_SCRIPT, Z30T_POST_OLD_ITEMDATA_SCRIPT, Z30T_POST_PLAYER_ANIMATE,
    Z30T_POST_NEW_ITEMDATA_SCRIPT, Z30T_POST_CASTING, Z30T_POST_LWPN_ANIMATE, Z30T_POST_DECOPARTICLE_ANIMATE,
    Z30T_POST_COLLISIONS_PALETTECYCLE, Z30T_WAITDRAW, Z30T_POST_GLOBAL_WAITDRAW, Z30T_POST_PLAYER_WAITDRAW,
    Z30T_POST_DMAPDATA_ACTIVE_WAITDRAW, Z30T_POST_DMAPDATA_PASSIVESUBSCREEN_WAITDRAW, Z30T_POST_SCREEN_WAITDRAW,
    Z30T_POST_FFC_WAITDRAW, Z30T_POST_COMBO_WAITDRAW, Z30T_POST_ITEM_WAITDRAW, Z30T_POST_NPC_WAITDRAW,
    Z30T_POST_EWPN_WAITDRAW, Z30T_POST_LWPN_WAITDRAW, Z30T_POST_ITEMSPRITE_WAITDRAW,
    // upstream's SCR_TIMING_PRE_DRAW (35): scripts pass these as numbers, so the order must match
    Z30T_PRE_DRAW, Z30T_POST_DRAW,
    Z30T_POST_STRINGS, Z30T_END_FRAME, Z30T_INIT
};

struct Zasm30Generic
{
    bool run, atleast, waitevent, loaded;
    int waituntil;
    word exit_state, reload_state;
    dword event_state;
    long initd[8];
    std::vector<long> data;

    Zasm30Generic() : run(false), atleast(true), waitevent(false), loaded(false), waituntil(Z30T_START_FRAME), exit_state(0), reload_state(0), event_state(0)
    {
        memset(initd, 0, sizeof(initd));
    }

    void clear()
    {
        atleast = true; waitevent = false; waituntil = Z30T_START_FRAME;
        exit_state = reload_state = 0; event_state = 0;
        memset(initd, 0, sizeof(initd));
        data.clear();
    }
};

extern Zasm30Generic zasm30_generic[Q30_GENERIC_SLOTS];
extern int zasm30_genscript_timing;

// Generic script setup from the init data (q255_init.cpp): which run at game start, their state.
void q30_clear_generic_init();
void q30_set_generic_init(int slot, bool run, word exit_state, word reload_state, dword event_state,
                          const long *initd, const std::map<dword, long> *data);

// Every sprite tells the script engine it is gone, so its script state and owned objects go too.
void q30_sprite_destroyed(long uid);

// Game loop stages for 2.55+ quests (zelda.cpp). All do nothing for older quests.
bool q30_scripts_active();
void q30_gen_timing(int timing);    // Runs generic scripts waiting for this frame stage.
void q30_gen_frame_end();           // The last frame's stages after POST_DRAW, if they haven't run.
void q30_scroll_generic(int timing);    // The same, in a frame of the scrolling loop (generic scripts only).
void q30_scroll_script_frame(bool waitdraw);    // Every script a scroll's frame runs, or their Waitdraw halves.
void q30_scroll_clear_draws();          // The script drawing and lights of the frame before go.
void q30_scroll_scripts(bool waitdraw);  // The hero, DMap and passive subscreen scripts in a frame of it.
void q30_scroll_start_waitdraw();         // The Waitdraw halves still pending as a scroll starts.
void q30_frame_stage(int stage);    // Named stages of game_loop, below.
void q30_run_hero_active();
void q30_run_dmap_active();
void q30_run_passive_subscreen();
void q30_run_combo_scripts(bool waitdraw);
void q30_run_itemsprite_scripts(bool waitdraw);
void q30_run_npc_scripts(bool waitdraw);
void q30_run_lweapon_scripts(bool waitdraw);
void q30_run_eweapon_scripts(bool waitdraw);
void q30_run_ffc_waitdraw();
void q30_run_screen_waitdraw();
void q30_run_item_scripts(bool waitdraw);
void q30_run_waitdraw_scripts();
void q30_warp_script_check();       // upstream's warpScriptCheck: before a screen opening, fade or warp
void q30_run_global_aside(word script); // old Init timing: Init/onSaveLoad keep the active script's place
void q30_init_arrays(bool before);  // around those two scripts: the local arrays they leave behind go (ffscript.cpp)
extern bool q30_warp_scripts_held;  // init_game/cont_game: scripts not set up yet, run none there
extern int q30_warp_global_runs;    // times that check ran the global script
void q30_game_init(bool first);     // before the first frame of a game: run Init-type scripts
void q30_clear_engine();            // game end: frees every instance and script object
void q30_run_hero_script(int slot);  // Hero's init(1), death(3), win(4)
void q30_run_ondeath();
void q30_run_onwin();
void q30_run_onsave();
void q30_run_onlaunch();
void q30_run_continue();
void q30_hero_sprite_reset(bool init);
void q30_generic_event(int event);
void q30_generic_exit_state(int state);
void q30_generic_reload_state(int state);

// enemy::animate: this enemy's script runs here when it has one. Returns true if the enemy was
// deleted by its own script, so the caller must not touch it any more.
bool q30_run_npc_script(sprite *spr);

// upstream loadenemies / side_load_enemies: an enemy the screen loads runs its script once on the frame
// it comes (not its fake gravity), unless qr_ENEMIES_DONT_SCRIPT_FIRST_FRAME (357; on for quests saved before
// compat rule 45, as upstream's readrules turns it on).
void q30_npc_spawn_script(sprite *spr);

// How a 2.55+ quest's enemy of a script family is built (guys.cpp).
bool q30_item_collect_hook(int item_id); // an item was collected this frame

enum
{
    Q30_STAGE_FFC_DONE, Q30_STAGE_GLOBAL_DONE, Q30_STAGE_COMBO_ANIM_DONE, Q30_STAGE_INPUT_DONE
};

#endif
