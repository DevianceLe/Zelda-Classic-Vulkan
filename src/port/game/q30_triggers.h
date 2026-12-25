// 3.0 combo data kept beside combobuf: everything newcombo has no field for, and the
// game side of the combo trigger system. 2.53 quests leave all of it empty; every
// lookup returns NULL then, so 2.53 code paths behave as before.
//
// Numbers are upstream's: trigger flags, combo types and combo flags in here use the
// values in ZQuestClassic 3.0's combo.h and zdefs.h. combobuf[].type and .flag hold this
// engine's numbers; the true ones are in Q30Combo.
//
// Values upstream keeps as zfix are stored as they are in the quest (a long, 10000 = 1).

#ifndef ZC_Q30_TRIGGERS_H
#define ZC_Q30_TRIGGERS_H

#include <set>
#include <string>
#include <vector>

#include "zc_alleg.h"
#include "zdefs.h"

class weapon;
class sprite;

// A bitstring from the quest.
struct Q30Bits
{
    std::vector<byte> v;

    bool get(size_t i) const
    {
        size_t b = i / 8;
        return b < v.size() && (v[b] & (1 << (i % 8))) != 0;
    }
    void set(size_t i)
    {
        size_t b = i / 8;
        if(b >= v.size())
            v.resize(b + 1, 0);
        v[b] |= (byte)(1 << (i % 8));
    }
    bool empty() const
    {
        for(size_t i = 0; i < v.size(); ++i)
            if(v[i])
                return false;
        return true;
    }
};

// upstream's enum ComboTriggerFlag, same order
enum Q30TrigFlag
{
    Q30TF_SWORD, Q30TF_SWORDBEAM, Q30TF_BRANG, Q30TF_BOMB, Q30TF_SBOMB, Q30TF_LITBOMB, Q30TF_LITSBOMB,
    Q30TF_ARROW, Q30TF_FIRE, Q30TF_WHISTLE, Q30TF_BAIT, Q30TF_WAND, Q30TF_MAGIC, Q30TF_WIND,
    Q30TF_REFMAGIC, Q30TF_REFFIREBALL, Q30TF_REFROCK, Q30TF_HAMMER, Q30TF_RESETANIM, Q30TF_INVERTPROX,
    Q30TF_BTN_TOP, Q30TF_BTN_BOTTOM, Q30TF_BTN_LEFT, Q30TF_BTN_RIGHT, Q30TF_INVERTMINMAX, Q30TF_STEP,
    Q30TF_STEPSENS, Q30TF_SHUTTER, Q30TF_CMBTYPEFX, Q30TF_ONLYGENTRIG, Q30TF_KILLWPN, Q30TF_EWFIREBALL,
    Q30TF_HOOKSHOT, Q30TF_SPARKLE, Q30TF_BYRNA, Q30TF_REFBEAM, Q30TF_STOMP,
    Q30TF_SCRIPT01, Q30TF_SCRIPT02, Q30TF_SCRIPT03, Q30TF_SCRIPT04, Q30TF_SCRIPT05,
    Q30TF_SCRIPT06, Q30TF_SCRIPT07, Q30TF_SCRIPT08, Q30TF_SCRIPT09, Q30TF_SCRIPT10,
    Q30TF_AUTOMATIC, Q30TF_SECRETS, Q30TF_INVERTITEM, Q30TF_CONSUMEITEM, Q30TF_COUNTERGE, Q30TF_COUNTERLT,
    Q30TF_COUNTEREAT, Q30TF_CTRNONLYTRIG, Q30TF_LIGHTON, Q30TF_LIGHTOFF, Q30TF_PUSH, Q30TF_LENSON, Q30TF_LENSOFF,
    Q30TF_EWARROW, Q30TF_EWBRANG, Q30TF_EWSWORD, Q30TF_EWROCK,
    Q30TF_EWSCRIPT01, Q30TF_EWSCRIPT02, Q30TF_EWSCRIPT03, Q30TF_EWSCRIPT04, Q30TF_EWSCRIPT05,
    Q30TF_EWSCRIPT06, Q30TF_EWSCRIPT07, Q30TF_EWSCRIPT08, Q30TF_EWSCRIPT09, Q30TF_EWSCRIPT10,
    Q30TF_EWMAGIC, Q30TF_EWBBLAST, Q30TF_EWSBBLAST, Q30TF_EWLITBOMB, Q30TF_EWLITSBOMB, Q30TF_EWFIRETRAIL,
    Q30TF_EWFLAME, Q30TF_EWWIND, Q30TF_EWFLAME2, Q30TF_SPCITEM, Q30TF_EXSTITEM, Q30TF_EXSTENEMY,
    Q30TF_AUTOGRABITEM, Q30TF_ENEMIESKILLED, Q30TF_SECRETSTR, Q30TF_THROWN, Q30TF_QUAKESTUN, Q30TF_SQUAKESTUN,
    Q30TF_ANYFIRE, Q30TF_STRONGFIRE, Q30TF_MAGICFIRE, Q30TF_DIVINEFIRE, Q30TF_TRIGLEVELSTATE, Q30TF_LEVELSTATE,
    Q30TF_TRIGGLOBALSTATE, Q30TF_GLOBALSTATE, Q30TF_KILLENEMIES, Q30TF_CLEARENEMIES, Q30TF_CLEARLWEAPONS,
    Q30TF_CLEAREWEAPONS, Q30TF_IGNITE_ANYFIRE, Q30TF_IGNITE_STRONGFIRE, Q30TF_IGNITE_MAGICFIRE,
    Q30TF_IGNITE_DIVINEFIRE, Q30TF_SEPARATEWEAPON, Q30TF_TGROUP_CONTRIB, Q30TF_TGROUP_LESS, Q30TF_TGROUP_GREATER,
    Q30TF_PUSHEDTRIG, Q30TF_DIVETRIG, Q30TF_DIVESENSTRIG, Q30TF_LWREFARROW, Q30TF_LWREFFIRE, Q30TF_LWREFFIRE2,
    Q30TF_TOGGLEDARK, Q30TF_COND_DARK, Q30TF_COND_NODARK, Q30TF_LITEM_COND, Q30TF_LITEM_REVCOND, Q30TF_LITEM_SET,
    Q30TF_LITEM_UNSET, Q30TF_TINT_CLEAR, Q30TF_ONLY_GROUND_WPN, Q30TF_COUNTERDISCOUNT, Q30TF_SCREENLOAD,
    Q30TF_UNSETEXSTATE, Q30TF_UNSETEXDOOR, Q30TF_PLAYER_STANDING, Q30TF_PLAYER_NOTSTANDING, Q30TF_INVERT_PLAYER_Z,
    Q30TF_COUNTER_GRADUAL, Q30TF_COUNTER_PERCENT, Q30TF_NO_COPYCAT_CAUSE, Q30TF_PLAYERLANDHERE,
    Q30TF_PLAYERLANDANYWHERE, Q30TF_SETPLAYER_X_ABS, Q30TF_SETPLAYER_X_REL_CMB, Q30TF_SETPLAYER_Y_ABS,
    Q30TF_SETPLAYER_Y_REL_CMB, Q30TF_SETPLAYER_Z_ABS, Q30TF_CMBTYPECAUSES, Q30TF_REQ_JUMP_GE, Q30TF_REQ_JUMP_LE,
    Q30TF_REQ_X_GE, Q30TF_REQ_X_LE, Q30TF_REQ_X_REL, Q30TF_REQ_Y_GE, Q30TF_REQ_Y_LE, Q30TF_REQ_Y_REL,
    Q30TF_FORCE_ICE_VX, Q30TF_FORCE_ICE_VY, Q30TF_UNIGNITE_WEAPONS, Q30TF_CANCEL_TRIGGER, Q30TF_SET_GRAVITY,
    Q30TF_REVERT_GRAVITY, Q30TF_BLOCK_TRIGGER_SAME_LAYER, Q30TF_BLOCK_TRIGGER_ANY_LAYER,
    Q30TF_VIEWPORT_REQ_ONSCREEN, Q30TF_VIEWPORT_REQ_OFFSCREEN, Q30TF_SFX_LOOP, Q30TF_SFX_NO_RESTART, Q30TF_SFX_KILL,
    Q30TF_CMB_CHANGE_ABSOLUTE, Q30TF_CSET_CHANGE_ABSOLUTE, Q30TF_SWIMTRIG, Q30TF_SWIMSENSTRIG, Q30TF_RESPAWN_HERE,
    Q30TF_RESET_RESPAWN, Q30TF_SCREENUNLOAD, Q30TF_PROX_USE_SOL_HITBOX, Q30TF_PROX_USE_SQUARE,
    Q30TF_COUNTER_PARTIAL_CONSUME, Q30TF_MAPVIEW_ONLY, Q30TF_MAPVIEW_NEVER, Q30TF_COMBOPOSSTATE_CAUSE,
    Q30TF_COMBOPOSSTATE_REQ, Q30TF_COMBOPOSSTATE_UNREQ, Q30TF_COMBOPOSSTATE_SET, Q30TF_COMBOPOSSTATE_UNSET,
    Q30TF_TRIGGER_LARGE_COMBO_COPYCAT, Q30TF_TRIGGERED_BY_LARGE_COMBO_COPYCAT,
    Q30TF_ONCE_PER_WEAPON,  // 2.55.18 / 3.0: bit 185, triggerflags[5] 0x02000000 in 2.55
    Q30TF_MAX
};

// upstream's combo types past the numbering this engine shares (cSCRIPT5 = last shared)
// the thrown-object weapon upstream calls wThrown; free in this engine's id range
enum { Q30W_THROWN = 44 };
// Link's attack while he swings the bug net: upstream's wBugNet (free in this engine's range)
enum { Q30W_BUGNET = 52 };
// upstream's wIce (the ice rod's), and what enemies' arrows and fire become when a shield or mirror
// sends them back: wRefArrow, wRefFire, wRefFire2 (free here too)
enum { Q30W_ICE = 41, Q30W_REFARROW = 53, Q30W_REFFIRE = 54, Q30W_REFFIRE2 = 55 };
// upstream's shield flags past 2.53's shFIREBALL2: script weapon 1 (2-10 follow), the second fire, wind
enum { Q30SH_SCRIPT1 = 0x400, Q30SH_FLAME2 = 0x100000, Q30SH_WIND = 0x200000 };

enum Q30ComboType
{
    Q30C_SCRIPT6 = 147, Q30C_SCRIPT7, Q30C_SCRIPT8, Q30C_SCRIPT9, Q30C_SCRIPT10, Q30C_SCRIPT11, Q30C_SCRIPT12,
    Q30C_SCRIPT13, Q30C_SCRIPT14, Q30C_SCRIPT15, Q30C_SCRIPT16, Q30C_SCRIPT17, Q30C_SCRIPT18, Q30C_SCRIPT19,
    Q30C_SCRIPT20, Q30C_TRIGGERGENERIC, Q30C_PITFALL, Q30C_STEPSFX, Q30C_BRIDGE, Q30C_SIGNPOST, Q30C_CSWITCH,
    Q30C_CSWITCHBLOCK, Q30C_TORCH, Q30C_SPOTLIGHT, Q30C_GLASS, Q30C_LIGHTTARGET, Q30C_SWITCHHOOK, Q30C_BUTTONPROMPT,
    Q30C_CUSTOMBLOCK, Q30C_SHOOTER, Q30C_SLOPE, Q30C_CUTSCENETRIG, Q30C_PUSHBLOCK, Q30C_ICY, Q30C_MIRRORNEW,
    Q30C_CRUMBLE, Q30C_CUTSCENEEFFECT, Q30C_MAX
};

// one combo_trigger; defaults as upstream's
struct Q30Trigger
{
    std::string label;
    Q30Bits flags;
    long triggerlevel;
    byte triggerbtn;
    word triggeritem;
    word trigtimer;
    word trigsfx;
    long trigchange;
    word trigprox;
    short trigctr;
    long trigctramnt;
    byte triglbeam;
    signed char trigcschange;
    long spawnitem;
    short spawnenemy;
    signed char exstate, exdoor_dir;
    byte exdoor_ind;
    byte combopos_state;
    long spawnip;
    byte trigcopycat;
    byte trigcooldown;
    byte trig_lstate, trig_gstate;
    long trig_statetime;
    word trig_genscr;
    byte trig_group;
    word trig_group_val;
    word trig_levelitems;
    dword req_level_state, unreq_level_state;
    Q30Bits req_global_state, unreq_global_state, req_screen_state, unreq_screen_state,
        req_screen_ex_state, unreq_screen_ex_state;
    Q30Bits req_screen_ex_door[4], unreq_screen_ex_door[4];
    short trigdmlevel;
    byte trigstatemap, trigstatescreen;
    short trigtint[3];
    short triglvlpalette, trigbosspalette;
    short trigquaketime, trigwavytime;
    short trig_swjinxtime, trig_itmjinxtime, trig_shieldjinxtime, trig_stuntime, trig_bunnytime;
    byte trig_pushtime;
    word prompt_cid, fail_prompt_cid;
    byte prompt_cs, fail_prompt_cs;
    short prompt_x, prompt_y;
    long trig_msgstr, fail_msgstr;
    long req_player_x, req_player_y, req_player_z, req_player_jump;
    long dest_player_x, dest_player_y, dest_player_z, player_bounce;
    byte req_player_dir;
    signed char dest_player_dir;
    long force_ice_combo;
    long force_ice_vx, force_ice_vy;
    long trig_gravity, trig_terminal_v;
    long play_music;
    signed char set_music_refresh;
    short viewport_cond_range;
    long chance_numerator, chance_denominator;
    short sfx_pan;
    byte sfx_volume;
    long sfx_frequency;
    byte large_combo_copycat;

    Q30Trigger();
};

// the parts of a weapon_data game code uses
struct Q30WeaponData
{
    word flags;
    dword moveflags;
    word wflags;
    word burnsprs[5];
    byte light_rads[5];
    long light_offsets[5];
    byte glow_shape;
    long override_flags;
    long tilew, tileh, hxsz, hysz, hzsz, hxofs, hyofs, xofs, yofs;
    long step;
    byte unblockable;
    long timeout;
    byte imitate_weapon, default_defense;
    byte lift_level, lift_time;
    long lift_height;
    word script;
    long initd[8];
    short pierce_count;
    long bounce_mult, bounce_add;
    long viewport_suspend_range, viewport_despawn_range;

    // For ZQuest's writers, which encode a changed record again: the data's own format
    // version as the file had it (0: none read) and its script's instance values, as bytes.
    long inst;                  // its script's exported variables (q30_inst_over.h), 0: as the script has them
    int data_version;           // -1: none read
    std::vector<byte> inst_raw;

    Q30WeaponData();
};

// An enemy's 2.55/3.0 data guydata has no room for (the GUY reader keeps it player side;
// npcdata-> registers, the weapons it fires). As upstream's guydata after its reader's fixes.
struct Q30GuyData
{
    long txsz, tysz, hxsz, hysz, hzsz, hxofs, hyofs, xofs, yofs, zofs;
    long sizeflags;
    long frozentile, frozencset, frozenclock;
    short frozenmisc[10];
    short firesfx, firesfx_secondary, specialsfx;
    long attributes[32];        // upstream's attributes[]: misc1-15 as stored, then 15-31
    dword editorflags;
    word spr_shadow;
    Q30WeaponData weap;         // weap_data (its script is the guy's weapon script table's too)

    Q30GuyData();
};

// a combo's data newcombo has no room for
struct Q30Combo
{
    byte type;              // upstream's number
    byte flag;              // upstream's number
    byte walk;              // whole byte: effect squares in the high nibble
    long attributes[24];
    dword usrflags;
    word genflags;
    std::string label;
    word script;
    long initd[8];

    std::vector<Q30Trigger> triggers;
    byte only_gentrig;

    // lifting
    word liftcmb, liftundercmb;
    byte liftcs, liftundercs;
    byte liftdmg, liftlvl, liftitm, liftflags, liftgfx;
    word liftsprite, liftsfx;
    short liftbreaksprite;
    byte liftbreaksfx;
    byte lifthei, lifttime;
    word lift_parent_item;
    Q30WeaponData lift_weap;
    Q30WeaponData misc_weap;

    // general data
    byte speed_mult, speed_div;
    long speed_add;
    word sfx_appear, sfx_disappear, sfx_loop, sfx_walking, sfx_standing, sfx_tap, sfx_landing;
    word sfx_falling, sfx_drowning, sfx_lava_drowning;
    word spr_appear, spr_disappear, spr_walking, spr_standing, spr_falling, spr_drowning, spr_lava_drowning;
    long z_height, z_step_height;
    byte dive_under_level;
    byte large_combo_dirs;

    // animation
    word delay;
    byte cs2_flash_duration;

    // For ZQuest's writers: the combo script's instance values (v72+), as bytes.
    std::vector<byte> script_inst_raw;
    long script_inst;           // (q30_inst_over.h)

    Q30Combo();
};

// ---- readers -----------------------------------------------------------------------

void q30_combos_clear();
void q30_trigger_stats();   // logs what the quest uses when ZC_Q30_TRIGSTATS is set
void q30_slope_audit();     // logs where slopes are placed (ZC_Q255_DUMP_USE)
bool q30_trigger_combo_at(int layer, int pos, int idx);     // Screen->TriggerCombo
bool q30_trigger_ffc(int ffc, int idx);                     // ffc->Trigger (the current screen's)

// Item scripts that keep running across frames (quest rule 162). See q30_scripts_engine.h.
bool q30_items_keep_running();
bool q30_item_script_busy(int id);          // true: it's still running, so using the item does nothing
void q30_use_item_script(int id);           // the player used the item (2.53's behaviour without the rule)
void q30_passive_item_script(int id, bool run = true);    // the Hero got an item with a passive script
                                            // (run false: it starts on the item engine's turn)
bool q30_item_has_passive_script(int id);   // the item has one, and the rule keeps it running
void q30_item_scripts_tick(bool waitdraw);  // a frame of the scrolling loop
void q30_set_item_passive_script(int id, bool on);  // for the quest reader
// Hands the table the combo; takes ownership.
void q30_combo_store(int id, Q30Combo *data);
// The quest's whole rule bitfield (q255_read_rules should call this).
void q30_set_quest_rules(const byte *rules, size_t bytes);
void q30_sfx_no_repeat(int id, int x);       // a sound that waits for its last playing to end
void q30_stand_effects(bool walking, bool sideview);     // the sounds and sprites of the combos under Link's feet
// Game->Suspend[]: the kinds, as in upstream's enum of system_suspend
enum { Z30SUS_COMBOANIM, Z30SUS_GUYS, Z30SUS_LWEAPONS, Z30SUS_EWEAPONS, Z30SUS_ITEMS, Z30SUS_HERO, Z30SUS_UPDATEFFC,
       Z30SUS_DECORATIONS, Z30SUS_PARTICLES, Z30SUS_PALCYCLE, Z30SUS_LAKES, Z30SUS_COLLISIONS, Z30SUS_CONTROLSTATE,
       Z30SUS_ONEFRAMECONDS, Z30SUS_SCRIPTDRAWCLEAR, Z30SUS_QUAKE, Z30SUS_GLOBALGAME, Z30SUS_NPCSCRIPTS,
       Z30SUS_LWEAPONSCRIPTS, Z30SUS_EWEAPONSCRIPTS, Z30SUS_ITEMSPRITESCRIPTS, Z30SUS_FFCSCRIPTS, Z30SUS_HEROACTIVE,
       Z30SUS_ITEMSCRIPTENGINE, Z30SUS_DMAPSCRIPT, Z30SUS_SCREENSCRIPTS, Z30SUS_SUBSCREENSCRIPTS, Z30SUS_COMBOSCRIPTS,
       Z30SUS_CONVEYORSITEMS = 60, Z30SUS_DRAGGINGITEM, Z30SUS_ROAMINGITEM, Z30SUS_LENS, Z30SUS_HOOKSHOT,
       Z30SUS_MOVINGBLOCKS, Z30SUS_MAGICCAST, Z30SUS_SCREENDRAW };
bool q30_game_suspended(long type);         // (never for 2.53: only a 2.55/3.0 script sets one)
bool q30_version_rule(int id);      // a rule upstream turns on by the version a quest was saved in
bool q30_script_rule_get(long id);      // Game->FFRules[]: every rule upstream has
void q30_script_rule_set(long id, bool on);
bool q30_quest_rule(int id);                   // upstream's rule number; false for older quests
bool q30_show_bottom_8px();     // the quest shows the playing field's bottom 8 rows (a 232-row picture)
extern int q30_subscr_speed;    // upstream's Hero.subscr_speed (zc_subscr.cpp): 1 for 2.53 quests

// Counters: newer quests have upstream's 107; gamedata keeps 2.53's 32 and asks for the rest
// (kind 0 the counter, 1 its maximum, 2 its drain counter; always 0 for 2.53 quests).
enum { Q30_MAX_COUNTERS = 107 };
// A 2.55/3.0 subscreen counter 2.53's ssc numbers can't name (q255_init.cpp, subscr.cpp's
// counter()): this + the counter's number.
enum { Q30_SSC_COUNTER = 1000 };
long q30_hi_counter(gamedata *g, int c, int kind);
void q30_set_hi_counter(gamedata *g, int c, int kind, long value);
// Items 256 and up (upstream has 1024; the player's itemsbuf holds them all, zdefs.h): whether
// the game's Link owns them, kept in the save. False and nothing for older quests.
enum { Q30_MAX_ITEMS = Q30_MAXITEMS };
bool q30_high_item_owned(int id);
void q30_set_high_item_owned(int id, bool owned);
// One past the last item number the loaded quest can use: MAXITEMS for 2.53 quests (and newer
// ones with no more items), up to Q30_MAX_ITEMS for a 2.55/3.0 quest with more. Loops over
// every item (an item class's best, the item to upgrade to) go this far.
int q30_items_end();
// q30_walkflag's test of one cell (pos, the quarter bits b) on a screen that isn't the current one:
// another screen of a 3.0 scrolling region, with its 6 layers (q30_regions.cpp).
bool q30_walk_cell_solid(const mapscr *base, const mapscr *layers, int pos, int b);
bool q30_map_screen_solid(const mapscr *m, int x, int y);     // mapdata->isSolid
bool q30_combo_standable(int combo);    // a combo with a height Link can stand on (tests: ZC_REGION_LIST=4)
void q30_set_items_end(int count);  // the item reader: how many items the quest has
// The name of any item (item_string below 256, the quest's own for 256 and up).
const char *q30_item_name(int id);
// Items' own sprite sizes (upstream's overrideFLAGS; v: hxofs, hyofs, hxsz, hysz, hzsz, xofs,
// yofs, tile width, tile height), from the item reader (item -1 clears them all), and their use
// on an item sprite (item::item; in_place for putitem's, which has no playing field offset).
void q30_set_item_size(int item, dword flags, const long *v);
void q30_item_apply_size(sprite *s, int item, bool in_place);
void q30_item_hit_box(int item, int &hxofs, int &hyofs, int &hxsz, int &hysz);    // just its hit box
// the nine values of every item (the reader keeps them; item -1 clears), read and written by scripts
void q30_keep_item_size_values(int item, const long *v);
long q30_item_size_value(int item, int which);
void q30_set_item_size_value(int item, int which, long v);
// an item's weapon's imitate_weapon and default_defense (upstream weap_data; item -1 clears)
void q30_set_item_weapon_use(int item, int weapon, int defense);
int q30_item_weapon_use(int item, bool defense);
// An item's 3.0 data 2.53's itemdata has no room for (the player only): its weapon data
// (upstream's weap_data, which the weapons the item makes take on) and the other fields
// scripts' itemdata reads. The item reader keeps one for each item of a 2.55/3.0 quest.
struct Q30ItemRec
{
    Q30WeaponData weap;
    long weaprange, weapduration, duplicates;
    byte drawlayer;
    long magiccosttimer[2];
    word pickup_litems;
    short pickup_litem_level;
    long cooldown, collectflags;
    long wpn_misc_d[32];
    long collect_initd[8];
    long power;     // the item's power as the quest has it (itemdata keeps 0-255)

    Q30ItemRec();
};
void q30_set_item_rec(int item, const Q30ItemRec *r);  // item -1 clears them all
Q30ItemRec *q30_item_rec(int item);     // NULL: none (a 2.53 quest, or past the quest's items)
// upstream's weapon::load_weap_data in the weapon constructor: a weapon an item of a 2.55/3.0
// quest makes takes on that item's weapon data (q30_scripts_data.h)
void q30_weapon_load_item_data(weapon *w);
// upstream's weapon::useweapon: the weapon type an lweapon imitates for collisions and triggers
// (0: none; always 0 for 2.53 quests). q30_weapon_fx.h
int q30_weapon_imitates(weapon *w);
// upstream's weapon::usedefense (the outcome an enemy with no defence of its own against the weapon
// has: its weapon data's "default defense"; 0 none) and weapon::unblockable (Q30_UNB_ flags); both
// 0 for 2.53 quests. q30_weapon_fx.h
int q30_weapon_usedefense(weapon *w);
int q30_weapon_unblockable(weapon *w);
enum { Q30_UNB_BLOCK = 0x1, Q30_UNB_IGNR = 0x2, Q30_UNB_SHLD = 0x4, Q30_UNB_REFL = 0x8 };   // upstream's WPNUNB_
// a live enemy's defence slot past 2.53's (18-40, as upstream numbers them): a script's, else its data's
int q30_npc_slot_defense(long uid, int guy, int slot);     // q30_weapon_fx.h
bool q30_npc_immortal(long uid);        // a script's npc->Immortal. q30_weapon_fx.h
int q30_zora_water(int x, int y, bool shallow);    // link.cpp: the water combo a Zora can come up in at x, y; 0 none
int q30_weapon_defense_slot(int id);    // the slot a weapon type meets, or -1 (upstream's weaponToDefence)
bool q30_weapon_is_switchhook(weapon *w);   // made by a Switch Hook item
// A DMap's disabled items past 255 (the DMap reader; dmap -1 clears them all), and whether the
// current DMap disables such an item (item_disabled).
void q30_set_dmap_item_disabled(int dmap, int item);
bool q30_high_item_disabled(int item);
bool q30_dmap_hi_item_disabled(int dmap, int item, int set);    // set -1 asks, 0 clears, 1 sets

// upstream's rule numbers (qrs.h) the game code reads
enum Q30QuestRuleId
{
    Q30_QR_SCRIPT_FRIENDLY_ENEMY_TYPES = 170,
    Q30_QR_SIDEVIEWLADDER_FACEUP = 178,
    Q30_QR_CHECKSCRIPTWEAPONOFFSCREENCLIP = 192,
    Q30_QR_BUSHESONLAYERS1AND2 = 198,
    Q30_QR_NEW_HERO_MOVEMENT = 199,
    Q30_QR_DISABLE_4WAY_GRIDLOCK = 200,
    Q30_QR_NO_SCROLL_WHILE_IN_AIR = 206,
    Q30_QR_NO_HOPPING = 218,
    Q30_QR_NO_SOLID_SWIM = 219,
    Q30_QR_SHALLOW_SENSITIVE = 222,
    Q30_QR_SMARTER_SMART_SCROLL = 223,
    Q30_QR_OVERHEAD_COMBOS_L1_L2 = 229,
    Q30_QR_NONHEAVY_BLOCKTRIGGER_PERM = 225,
    Q30_QR_DUNGEON_DMAPS_PERM_SECRETS = 204,
    Q30_QR_ENEMIES_SECRET_ONLY_16_31 = 239,
    Q30_QR_PUSHBLOCK_LAYER_1_2 = 246,
    Q30_QR_BLOCKHOLE_SAME_ONLY = 257,
    Q30_QR_BLOCKS_DONT_LOCK_OTHER_LAYERS = 264,
    Q30_QR_STEPTEMP_SECRET_ONLY_16_31 = 248,
    Q30_QR_ALLTRIG_PERMSEC_NO_TEMP = 249,
    Q30_QR_HOOKSHOTALLLAYER = 255,
    Q30_QR_LESS_AWFUL_SIDESPIKES = 282,
    Q30_QR_PERMANENT_WHISTLE_SECRETS = 296,
    Q30_QR_GRASS_SENSITIVE = 329,
    Q30_QR_BETTER_RAFT = 330,
    Q30_QR_DMAP_0_CONTINUE_BUG = 334,
    Q30_QR_CONVEYORS_L1_L2 = 339,
    Q30_QR_SENSITIVE_SOLID_DAMAGE = 359,
    Q30_QR_LENIENT_SOLID_DAMAGE = 360,
    Q30_QR_POUNDLAYERS1AND2 = 404,
    Q30_QR_NEW_HERO_MOVEMENT2 = 406,
    Q30_QR_PUSHBLOCK_SPRITE_LAYER = 421,
    Q30_QR_BROKEN_PUSHBLOCK_TOP_HALF_SOLIDS = 442,
    Q30_QR_BROKEN_PUSHBLOCK_FLAG_CLONING = 443,
    Q30_QR_CONVEYORS_ALL_LAYERS = 434,
    Q30_QR_WEAPON_BETTER_SCREEN_EDGE_HITBOX = 478,
    Q30_QR_BUGGY_MULTIPLE_WIND = 565,
    Q30_QR_WEAPONS_EXTRA_DEATH_FRAME = 664
};

// For a rule whose "on" means the old 2.53 behaviour: true for every 2.53 quest and for
// newer quests with the rule set.
bool q30_compat_rule(int id);

// ---- lookups, for any code that wants a combo's extra data -------------------------

// NULL for a combo with no extra data, or in a quest older than 2.55.
const Q30Combo *q30_combo(int id);
int q30_script_combo_get(int id, int what);     // what a script reads: 0 type, 1 flag, 2 solid, 3 effect squares
void q30_script_combo_set(int id, int what, int value);
Q30Combo *q30_combo_for_write(int id);  // a script's write: made if the combo has none
// The combo's true type and flag, or the engine's own if it has no entry.
int q30_combo_type(int id);
int q30_combo_flag(int id);
// A 2.55/3.0 combo set to work only through generic triggers (its type does nothing by itself).
bool q30_only_gentrig(int id);
// 2.55/3.0 qr_NEW_DARKROOM: dark screens get the darkness drawn over them, no palette fade.
bool q30_new_darkroom();

// ---- hooks the game calls; each does nothing for a 2.53 quest ---------------------

// Once per frame while the game runs (not frozen).
void q30_trig_update();
// A new screen just became tmpscr / is being left (trigger timers, ScreenLoad triggers).
void q30_trig_screen_load();
// init_game sets q30_trig_defer_screen_load around its loadscr: the screen-load triggers then wait for
// q30_trig_screen_load_flush (called by ffscript_engine(true), as upstream's handle_region_load_trigger)
extern bool q30_trig_defer_screen_load;
void q30_trig_screen_load_flush();
void q30_trig_screen_unload();
// A scrolling region's other screen, as drawn before Link goes on it (q30_regions.cpp): the combo
// changes its exstates, ex doors and combo position states made (mi: its map index).
void q30_trig_display_states(int mi, mapscr *base, mapscr *layers);
// Quest-side hooks; these keep their state here.
void q30_note_item_exstate(long uid, int exstate);
void q30_note_enemy_exstate(long uid, int exstate);
bool q30_autograbbed(long uid);             // itemsprite->ForceGrab: Link takes it at his next item check
void q30_set_autograb(long uid, bool on);
int q30_item_exstate(long uid);             // itemsprite->PickupExState, npc->DeathExState: -1 none
int q30_enemy_exstate(long uid);
void q30_item_collected(long uid);          // an item with an exstate was picked up
void q30_enemy_killed(long uid);            // an enemy with an exstate died (call from guys.cpp)
void q30_play_quest_music(long id);
void q30_run_generic_script(word id);       // a trigger's generic script (runs the registered runner)
void q30_set_generic_script_runner(void (*fn)(word));   // the script engine registers its runner
void q30_set_music_player(void (*fn)(long));            // the audio code registers quest music playback
void q30_force_ice(long combo);
void q30_force_ice_velocity(bool setx, long vx, bool sety, long vy);
void q30_draw_prompt(BITMAP *dest, int sx, int sy);     // button prompt combo over Link, if any
void q30_draw_mirror_portal(BITMAP *dest);  // the Magic Mirror's portal on this screen, if any
// The bug net (2.55/3.0): q30_startwpn answers 2 for it and link.cpp starts the swing as
// attack Q30W_BUGNET; each frame of it positions the net and catches items; draw_screen draws it.
void q30_bugnet_start(int itemid);
void q30_bugnet_frame(int attackclk);
void q30_draw_bugnet(BITMAP *dest);
// The bunny form (2.55/3.0): its clock (upstream lbunnyclock), whether an item can be used now
// (upstream checkbunny), the tile modifier on Link while a bunny, and the readers' data.
int q30_bunny_clock();
void q30_set_bunny_clock(int v);
bool q30_bunny_allows(int itemid);
int q30_bunny_tile_mod();
// q30_scripts_regs.h: Link's tile, flip and extend as Hero->ScriptTile, ScriptFlip and Animation leave them
void q30_hero_script_look(int *tile, int *flip, int *extend, const int *start, int base, int step);
bool q30_old_hero_script_graphics(int *tile, int *flip);
void q30_bunny_check(bool on);              // off while the subscreen draws or chooses (nests)
void q30_bunny_reset();                     // a game starts or continues
void q30_set_bunny_ltm(long ltm);           // readers
void q30_set_sprite_flicker(int speed, int color, int transp);    // readers (init data)
int q30_hit_flicker(bool hero, bool alive, class enemy *e = NULL);     // link.cpp: 0 drawn, 1 hidden, 2 in the flicker colour
bool q30_flicker_phase(bool hero);              // link.cpp: this frame is one a hurt Link / enemy flickers in
bool q30_hero_can_flicker();                    // q30_scripts_live.h: Hero->CanFlicker, npc->CanFlicker
bool q30_npc_can_flicker(long uid);
BITMAP *q30_flicker_begin(BITMAP *dest);        // draw the sprite onto this, then q30_flicker_end
void q30_flicker_end(BITMAP *dest);
void q30_set_item_bunny(int item, bool usable);     // readers; item -1 clears all
bool q30_item_bunny(int item);
// Item pickups (2.55/3.0): an item's own pickup flags (applied when an item sprite is made,
// upstream's pickupflag), its pickup string and flags, which strings have been shown (saved),
// and the screen flag that makes screen items trigger secrets. 2.53 quests get none of it.
enum { Q30_IP_SECRETS = 4096 };             // upstream ipSECRETS
void q30_set_item_pickup(int item, long pickup, int mode, int pstring, int psflags);  // readers; -1 clears
// All 32 bits of an item's flags (upstream's item_flag9 and up are bits 16..); 2.53's 16 for
// 2.53 quests. The low 16 always come from itemsbuf, which scripts may change.
enum { Q30_ITEM_FLAG6 = 0x2000, Q30_ITEM_FLAG7 = 0x4000, Q30_ITEM_FLAG8 = 0x8000, Q30_ITEM_FLAG9 = 0x10000,
       Q30_ITEM_FLAG10 = 0x20000, Q30_ITEM_FLAG11 = 0x40000 };     // past 2.53's ITEM_FLAG5
void q30_set_item_flags32(int item, dword flags);   // readers; -1 clears
dword q30_item_flags(int item);
bool q30_item_flag(int item, dword bit);    // q30_item_flags(item) & bit, false for no item
// upstream's two item costs (counter and amount each): readers store them, and the subscreen's
// button counters read the counter of a cost that has an amount (-1 none)
void q30_set_item_cost(int item, int ctr0, int amt0, int ctr1, int amt1);  // -1 clears
int q30_item_cost_counter(int item, int which);
int q30_item_cost_value(int item, int slot);    // slot: counter 0, amount 0, counter 1, amount 1 (scripts)
void q30_set_item_cost_value(int item, int slot, int v);
// whether Link can pay both of the item's costs, from any counter (upstream's checkmagiccost; with
// check_time a cost with a timer is only asked for on its frames; the player only)
bool q30_item_costs_payable(int item, bool check_time = false);
// upstream paymagiccost: both costs, any counters. A cost with a timer is paid on every so many
// frames, unless ignore_timer; only_timer pays just the costs that have one.
void q30_pay_item_costs(int item, bool ignore_timer = false, bool only_timer = false);
// Progressive items (2.55/3.0, class 276): the item it gives now, the first of its ten Link hasn't
// got (last_owned: the last one looked at, which takeitem takes away); -1 none, or a loop
int q30_progressive_item(int item, bool last_owned = false);
int q30_item_shown(int item);   // the item a progressive one looks like now (itself: none to give), -1: not one
int q30_current_item_paid(long family);     // q30_current_item, of those whose costs Link can pay
// itemsbuf[item]; in a 2.55/3.0 quest a blank one if there is none (upstream's get_item_data), as
// current_item_id gives when Link can't pay for any of the class
const itemdata &q30_item_data(int item);
bool q30_play_combo_string(int str);        // upstream play_combo_string (-1, -2, -10 to -17: the screen's); true: shown
// upstream's check_bomb / check_sbomb (q30_scripts_subscr.h): whether a subscreen slot naming the
// bomb or super bomb item iid (-1: naming the class) can be shown and chosen; the player only
bool q30_bomb_slot_usable(int iid, bool super);
void q30_item_error();                      // startwpn: the quest's error sound (2.55/3.0 only)
bool q30_old_subscreens();                  // q255_basic.cpp: a 2.55/3.0 quest under qr_OLD_SUBSCR
// rules that became item flags in 2.55: the item's flag for 2.55/3.0 quests, the rule for 2.53
bool q30_slash_flip(int itemid);            // qr_SLASHFLIPFIX
bool q30_quick_sword(int itemid);           // qr_QUICKSWORD (the sword or wand in use)
bool q30_btn_pressed(byte mask);            // a button of these bits (A 1, B 2, L 4, R 8, Ex1-4 16-128) pressed now
void q30_btn_take(byte mask);               // ... and used up
bool q30_no_diving();                       // qr_NODIVING (the flippers Link has)
bool q30_slow_charging(int itemid);         // qr_SLOWCHARGINGWALK (the sword in use)
bool q30_lens_does(int what);               // 0 qr_LENSHINTS, 1 qr_RAFTLENS, 2 qr_LENSSEESENEMIES
void q30_item_pickup_info(int item, long *pickup, int *mode, int *pstring, int *psflags);
// checkitems / the bug net: the pickup string of sprite_item (-1 none) for item, after a shop's
// string if any; true if a string was shown
struct Q30PickupString { int str, flags; };
Q30PickupString q30_item_string(int id, long uid);      // the item's string, or what a script gave that sprite (uid 0: none)
bool q30_item_pickup_string(const Q30PickupString &s, int item, bool held, int shop_pstr = 0);
void q30_set_shop_string(int shop, int slot, int str);     // readers; shop -1 clears
int q30_shop_string(int shop, int slot);    // 0 for 2.53 quests
// A shop's item (QMisc.shop's byte, or a 2.55/3.0 quest's item of 256 and up the reader kept).
void q30_set_shop_item(int shop, int slot, int id);       // readers (player only); shop -1 clears
int q30_shop_item(int shop, int slot);
// The shop or info a room uses, picked by the screen's catchall, which can be past the last one
// (a damaged quest, or a script setting Screen->Catchall): a 2.55/3.0 quest then gets an empty
// one (upstream 81b95a243, 2.55.18 / 3.0); 2.53 quests read it as the game always did.
const shoptype &q30_room_shop(int id);
const infotype &q30_room_info(int id);
void q30_item_pickup_secrets(int pickup);   // checkitems: ipSECRETS triggers the screen's secrets
int q30_item_secret_flag();                 // Q30_IP_SECRETS for a screen item when the screen says so
bool q30_item_returns();                    // the screen's item comes back though taken (fITEMRETURN)
bool q30_below_returns(int tmp = 0);        // its special item does too (fBELOWRETURN), tmpscr[tmp]
void q30_trig_push();                       // Link is pushing: fires push triggers
bool q30_active();                          // true for 2.55+ quests
// A position (times 10000) as the whole pixel upstream's zfix::getInt gives: rounded half away
// from zero. Where upstream takes an FFC's x or y that way (drawing it, ffcIsAt, changers, dark
// room lights), 2.55/3.0 quests round; 2.53 quests keep truncating (q30_ffc_px).
inline int q30_zfix_int(long v) { return (int)(v / 10000L + (v % 10000L) / 5000L); }
inline int q30_ffc_px(long v) { return q30_active() ? q30_zfix_int(v) : (int)(v / 10000L); }
// dosubscr, while the active subscreen is open (q30_scripts_subscr.h): L and R don't move the
// selector in a 2.55/3.0 quest with the newer subscreens (upstream: only with qr_OLD_SUBSCR);
// q30_subscreen_pages runs the page buttons (btns: A 1, B 2, L 4, R 8, Ex1-4 16-128, pressed
// this frame) and moves pos to the new page's cursor when the page changes; q30_subscreen_cursor
// keeps the cursor of the page shown as the subscreen closes (open false) and, as it opens again
// on a page other than the first, puts pos back there (open true).
bool q30_subscreen_lr_are_buttons();
void q30_subscreen_pages(int btns, int &pos);
void q30_subscreen_cursor(bool open, int &pos);
bool q30_has_bridge_at(int x, int y, int layer);
bool q30_has_bridge_above(int x, int y, int target_layer);
// The hero's sword on 2.55/3.0 quests (link.cpp's check_slash_block and q30_slash_layer): a combo
// only general triggers use, qr_OLD_BRIDGE_COMBO_COVER, a cut combo's drop and its sound and
// decoration (sx, sy: where its own sprite goes), as upstream's check_slash_block does them.
bool q30_cut_only_gentrig(int cid);
bool q30_cut_old_bridges();
void q30_hero_cut_drop(int cid, int x, int y, bool ffc);
void q30_hero_cut_fx(int cid, int type, int fx, int fy, int bx, int sx, int sy);
// link.cpp: 2.55/3.0 item cooldowns (upstream's on_cooldown and start_cooldown; 2.53: none)
bool q30_on_cooldown(int itm);
void q30_start_cooldown(int itm);
int q30_link_mapcombo(int x, int y);        // MAPCOMBO, but 0 where a bridge covers the screen combo
bool q30_walkflag(int x, int y, int cnt);   // _walkflag for 2.55+ quests
// "Allow walk-on-top" combos (Z height, Z step height) and walked-on crystal switch blocks
bool q30_hero_walkflag(int x, int y, int cnt);  // _walkflag from the height Link stands at
void q30_standing_reset();
void q30_standing_update(double x, double y, bool ground, bool sideview, fix *yofs);    // once a frame
double q30_walk_speed_scale(int x, int y, int z, double step);   // combo walk-speed modifiers on a step
// link.cpp: the Hero step rate in 1/100 pixel a frame (upstream's steprate; Hero->Step), used
// under qr_NEW_HERO_MOVEMENT/2; the quest's init data sets it as it loads, Link's init resets it.
void q30_set_init_hero_step(int step);
void q30_set_init_swim_step(int mult, int div);   // init data v34+: the swim step multiplier, divisor (-1: none)
int q30_hero_step_rate();
void q30_set_hero_step_rate(int rate);      // also the next game start's, unless rule 228
int q30_hero_step_boost();                  // Hero->TempStepBoost, 0 at Link's init
void q30_set_hero_step_boost(int boost);
bool q30_respawn_forced();                  // a trigger fixed the drown respawn point
bool q30_link_stunned();
int q30_stun_clock();                       // Hero->Stun, a trigger's stun too (upstream's lstunclock)
void q30_set_stun_clock(int v);
bool q30_stun_frame();                      // counts it down in Link's animate; true: he was stunned
bool q30_stunned_action();                  // Hero->Action reads "stunned"
extern int q30_hero_kill;                   // link.cpp: Hero->Kill() (1; 2: no bottle, at once)
extern bool q30_hero_nostep;                // link.cpp: Hero->NoStepForward
bool q30_weapon_no_triggers(weapon *w);     // q30_weapon_fx.h: weapon->NoTriggers, or a still weapon that touches nothing
bool q30_item_quiet(long uid, bool hold);   // q30_scripts_live.h: itemsprite->NoSound, NoHoldSound
// 2.55/3.0 conveyors (zc_sprite.cpp): newconveyorclk, the Hero's conveyor stun, the conveyor combo at a
// pixel (-1: none, or not this frame's turn) and an item's / weapon's move on it (the combo, or -1)
extern byte q30_newconveyorclk;
extern int q30_conveyor_stun;
int q30_get_conveyor(int x, int y, bool check_rates);
int q30_sprite_conveyor(sprite *s, bool is_item, dword moveflags);
long q30_item_switch_family(int itemid);    // the family startwpn should treat this item as
int q30_switchhook_frame(weapon *w);        // 0 carry on, 1 the hook head is done, 2 held for a switch
bool q30_switchhook_held(const weapon *w);  // the hook, held still while a switch runs (no hits)
void q30_switchhook_update();
// The switch hook's switch (upstream's doSwitchHook): Link is held while it runs.
bool q30_switchhook_defer_cost(int itemid); // startwpn: true when the item pays at the swap instead
void q30_switchhook_tick();                 // Link.animate, each frame the hookshot holds him
bool q30_switchhook_hide_link();            // the Flicker style's off frames
int q30_switchhook_rise();                  // the Rise style's lift, in pixels
void q30_set_item_usesound2(int item, int sfx);     // readers
int q30_item_usesound2(int item);
void q30_set_init_switch_style(int style);
void q30_set_guy_defenses(int guy, const byte *defs);  // the 41 stored slots; NULL clears (guy < 0: all)
int q30_misc_sprite(int i);                 // upstream's QMisc.sprites
void q30_set_misc_sprite(int i, int spr);
void q30_add_sprite_deco(int x, int y, int spr, int duration, bool hold_last);
int q30_pitfall_at(int x, int y);           // the pitfall combo at a point, or 0
// zc_sprite.cpp: a block put down at x,y as if pushed there; true if it landed on a block
// trigger. hole: it filled a block hole.
bool q30_switch_block_land(int x, int y, int combo, int cset, int layer, int placed_flag, int dir, bool force_many, bool *hole);
// Slashing a ->Next combo: 0 as 2.53, 1 skip the 16-31 secret flag, 2 skip every flag.
int q30_slash_next_skip(int type);
void q30_touch_armos(const int *x, const int *y, int n, int tdir);   // Link pushes against these places
bool q30_remove_armos(long uid);       // the armos this enemy came out of go (false: not known)
bool q30_free_grave(long uid);
void q30_armos_tick();                 // each frame
void q30_armos_reset();                // another screen
int q30_armos_enemy(int cid);           // an armos or grave combo's own enemy, else -1
void q30_step_effect_here(int pos);     // Link walks on a step effect combo at this position
bool q30_heavy_boots();                 // link.cpp: whether Link has heavy (iron) boots
long q30_item_family(int item);             // upstream's family number for any item
void q30_clear_item_families();
void q30_set_item_family(int item, long family);   // families 2.53 can't hold; reader only
void q30_script_item_family(int item, int family);  // itemdata->Type set by a script (upstream: 0 to 254)
int q30_current_item(long family);          // owned item of such a family, or -1
int q30_override_item(int type);            // q30_scripts_live.h: Game->OverrideItems[type], -2 not overridden, -1 none
bool q30_lifting();
bool q30_lift_busy();
long q30_release_lifted_weapon();          // Hero->ReleaseLiftWeapon()
weapon *q30_lifted_weapon(long uid = 0);   // Link's lifted weapon (with a uid: only if it is that one)
void q30_set_lifted_weapon(weapon *w);     // Hero->LiftedWeapon written: w (out of Lwpns) or none
bool q30_switch_hooked(sprite *s, int ffc); // sprite->SwitchHooked (ffc: an FFC's slot, else -1)
bool q30_sideview_ladder_at(int x, int y);  // a sideview ladder flag there, layers 0-2
int q30_enemy_drown_clk(long uid);          // ... or its drowning, 64 down to 1
int q30_enemy_sink_combo(long uid, bool water, int dflt);       // the pit or water combo of that
void q30_enemy_set_sink(class enemy *e, bool water, int clk, int combo);     // a script sets the clock
void q30_note_drop_set(long uid, int set);  // q30_scripts_live.h: the drop set an enemy's item comes from
bool q30_switch_with_enemy(class enemy *e); // the defence "Switch w/ Player": true if they change places
void q30_enemy_set_sink_combo(long uid, bool water, int combo);
int q30_enemy_fall_clk(long uid);           // guys.cpp: an enemy's pit fall, 70 down to 1 (0: not falling)
void q30_lift_reset();
void q30_drop_lift();
bool q30_ambush_item(int id, bool collected, int x, int y);     // an enemy ambush item (284): its enemies appear, if it is time
bool q30_lift_no_scroll();                  // what Link holds keeps him on this screen (rule 408)
void q30_lift_screen_loaded();              // a new screen: what he holds may stay behind (rule 407)
void q30_lift_on_hit();
void q30_do_liftglove(int liftid, bool passive);
void q30_passive_buttons();                 // LinkClass::animate, before the item buttons
int q30_startwpn(int itemid);               // -1: not handled, 2: the bug net, else startwpn's return
void q30_lift_weap_default(Q30Combo &c);
void q30_draw_lift(BITMAP *dest);
// Link's lift animation (upstream's action lifting): true while a lift plays; clk/tclk are
// upstream's liftclk/tliftclk for picking the frame.
bool q30_lift_anim(int *clk, int *tclk);
// A pit's fall, played as a drowning here (upstream's fallclk): true while it runs.
bool q30_pit_falling();
void q30_set_pit_fall_clk(int v);           // Hero->Falling = v, Hero->Drowning = v
void q30_set_water_drown_clk(int v);
int q30_pit_combo();                        // the pit Link fell in (upstream's fallCombo)
int q30_drown_combo();                      // the water he drowns in (upstream's drownCombo; 0 none)
void q30_set_drown_combo(int cid);
bool q30_switchhook_block(int pos, int ffc); // a triggered switch hook block (pos or ffc is -1)
void q30_set_pit_combo(int cid);
// Before Link moves (upstream's pitslide): the fall into a pit, or its pull; true when he can't move.
bool q30_pit_slide();
bool q30_pit_fully_over();      // upstream's check_pitslide() == -2
// Whether the drowning under Link is in lava (the water combo's flag 1: upstream's Drown(1)).
bool q30_lava_drowning();
// 2.55/3.0 hero sprite sets the player draws (q255_init.cpp): tile/flip/extend per direction.
enum { Q255HS_DROWN, Q255HS_LAVADROWN, Q255HS_FALLING, Q255HS_LIFTING, Q255HS_LIFTWALK, Q255HS_REVSLASH,
       // sideview swimming (qr_SIDESWIM); the hold set is one-hand, two-hand, sword, the cast set one sprite
       Q255HS_SIDESWIM, Q255HS_SIDESWIMSLASH, Q255HS_SIDESWIMSTAB, Q255HS_SIDESWIMPOUND, Q255HS_SIDESWIMCHARGE,
       Q255HS_SIDESWIMHOLD, Q255HS_SIDESWIMCAST, Q255HS_SIDEDROWN, Q255HS_MAX };
const int *q255_hero_sprite(int set, int dir);
long q255_hero_hammer_swim_offset(int dir);  // the hammer's y shift while sideview swimming, by direction
// The init data's sideview swimming: steps in 1/100 pixel, the jump out of the water and the
// swim gravity in 1/10000 (upstream's zinit.heroSideswim*Step, exitWaterJump, swimgravity).
void q30_set_init_sideswim(int up_step, int side_step, int down_step, long jump, long gravity);
// Game->Generic[] values a 2.55/3.0 script reads and writes (upstream's generic_ind) that live in
// the player: the sideview swimming ones (link.cpp), the bunny tile modifier and switch style
// (q30_triggers.cpp). NULL for any other index.
long *q30_sideswim_generic(int index);
long *q30_triggers_generic(int index);
int q255_hero_lift_frames(int dir);          // liftingspr's frame count, 1-255
void q30_dark_screen_loaded();      // loadscr: a new screen clears a "toggle darkness" (2.55/3.0)
void q30_dark_decide();             // loadscr's end: whether sprites give light here (upstream's is_any_room_dark)
bool q30_any_room_dark();
bool q30_get_lights();              // Screen->Lit (2.55/3.0): upstream's get_lights
void q30_set_lights(bool state);    // and set_lights
// late: the call after the passive subscreen (drawn there without qr_NEWDARK_L6, as upstream)
void q30_draw_darkness(BITMAP *dest, bool late);
// The same through a scroll (LinkClass::scrollscr, its view at sx, sy): the old and new screens.
void q30_draw_scroll_darkness(BITMAP *dest, int sx, int sy, bool late);
void q30_cutscene_flags(const Q30Combo *c);
void q30_cutscene_clear();
void q30_cutscene_input();                  // as the control state is read (load_control_state)
bool q30_cutscene_blocks_f6();
// "Cutscene Effects" combos (upstream's do_cutscene_effect): the "ComboType Causes->" triggers of the one whose
// walk or camera reached its moment, if it is still there, and the walk's speed (1/10000 pixels, 0 his own)
void q30_autowalk_causes();
void q30_camera_causes();
int q30_autowalk_speed();
extern bool q30_no_control;                 // Link's own code runs while he walks by himself: his buttons read as up
bool q30_sideview_platform_at(int x, int y);
bool q30_unsafe_ground(int x, int y);
// Upstream's newer respawn points (no qr_OLD_RESPAWN_POINTS): the last safe ground Link stood on.
bool q30_new_respawn_points();
bool q30_respawn_unsafe(int x, int y);      // on a pit's edge, sliding on ice, on unsafe ground
void q30_draw_beams(BITMAP *dest);          // light beams, over the playing field
void q30_clear_placed_flags();              // (before the map reader starts)
byte q30_loaded_flag(byte flag);            // a 2.55/3.0 quest's flag as sflag, secretflag and combobuf hold it
// Upstream's mfPUSHED is 104 and its next flag 105; here they are the other way round (2.53's mfPUSHED
// is 105). Every other number is the same. For what scripts read and write, both ways; 2.53 quests
// get the number as it is.
int q30_flag_number(int flag);
// solid and moving FFCs of 2.55/3.0 quests (q30_solid.cpp)
bool q30_ffc_solid(const mapscr &m, int i);             // the FFC is a wall: its flag, or its combo's with the other flag
bool q30_solid_ffc_box(int x, int y, int w, int h);     // a solid FFC of the screen, or its region, touches this box
bool q30_solid_ffc_at(int x, int y);                    // ... or this point
bool q30_solid_ffc_point(double x, double y);
double q30_fall_onto_ffc(double x, double y, double d); // how much of a fall by d is left when Link lands on one
bool q30_item_is_switchhook(int item);
bool q30_hookshot_grabs(int x, int y);                  // the hookshot holds on at x, y (upstream's check_hshot)
void q30_hookshot_let_go();                             // ... and no FFC takes Link along any more
bool q30_hookshot_on_ffc(int i);                        // it holds on to the current screen's FFC i
void q30_ffc_moved(int i, bool push);                   // the current screen's FFC i has moved, or was put somewhere
void q30_ffc_solidity(int i);                           // ... may have become solid, or stopped being: no push by that
void q30_ffc_unseen(int *oldx, int *oldy);
bool q30_on_platform();                                 // Link stands on an FFC that carries him
bool q30_has_platform();                                // ... as last seen
void q30_check_platform();
void q30_clear_platform();
void q30_block_moved(double ox, double oy);              // the pushed block has moved, from there
void q30_solid_hero_moved();                            // Link's frame is over
int q30_pit_check_slide(bool ignore_hover = false);     // upstream's check_pitslide
void q30_ffc_push_damage(int i, int cid);               // a damage combo's FFC has pushed Link
bool q30_ice_sliding();                     // he is sliding on ice
bool q30_ice_slide(double &dx, double &dy, double walk_step);   // on icy floor his step becomes the slide's (false: he isn't)
void q30_ice_stop();                        // (upstream's clear_ice)
int q30_link_gravity();
int q30_sprite_gravity(sprite *s);      // ... with the gravity a script gave this sprite (upstream's get_grav_fall)
int q30_sprite_terminalv(sprite *s);
void q30_enemy_shot_offset(sprite *e, int *xoff, int *yoff);    // q30_scripts_data.h: from the middle of its own hit box
void q30_gravity_here(int &gravity, int &terminalv);     // for what has no gravity of its own
int q30_link_terminalv();
// The moving push block's side of the triggers (zc_sprite.cpp)
int q30_block_pushes(int layer, int pos, int d);
void q30_block_info_take(int layer, int pos, int d, bool generic, bool cancel);
void q30_block_info_put(int layer, int pos);
void q30_block_info_drop();
void q30_trig_block_lands(int layer, int pos);
void q30_trig_block_pushed(int layer, int pos);
int q30_icy_block_at(int x, int y);         // the ice there that slides push blocks, or 0
// Mirrors and prisms (weapons.cpp's q30_do_mirror). kinds: the weapon as upstream's shield flags name it.
int q30_mirror_combo(int x, int y, long kinds, bool prisms);    // the combo at a point that turns it, -1 none
int q30_mirror_ffc(int x, int y, long kinds, bool prisms, int skip, bool *skipped);    // the same for FFCs: its index
int q30_mirror_type(int cid);               // upstream's combo type
int q30_mirror_newdir(int cid, int dir);    // Q30C_MIRRORNEW: the weapon's new direction, -1: it ends
void q30_tint(int r, int g, int b);
void q30_tint_clear();
void q30_set_gravity(long gravity, long terminal);
void q30_revert_gravity();

// Link's frame: step, swim and dive triggers, proximity-free automatic ones, buttons,
// pushing, and types that act on him (pitfalls, slopes, ice, shooters).
void q30_trig_link_frame();
// A weapon's trigger check for this frame (call from the weapon's animate).
void q30_trig_weapon(weapon *w);
// A fire weapon at x,y burning. Which levels are lit come as bits, 1=any 2=strong 4=magic 8=divine.
void q30_trig_fire(weapon *w, int x, int y, int levels);
// The combos a bomb's blast covers without qr_OLD_BOMB_HITBOXES, as (y, x) (weapons.cpp).
void q30_blast_combos(weapon *w, std::set<std::pair<int, int> > &out);
// Enemies cleared on this screen.
void q30_trig_enemies_killed();
// Secrets happened by any cause.
void q30_trig_secrets();
// Dungeon shutters opened.
void q30_trig_shutters();
// A level (dmap level) or global state changed: fires level/global-state triggers.
void q30_trig_level_state(dword changed);
void q30_trig_global_state(int state);
// Lens of Truth on or off.
void q30_trig_lens(bool on);
// Quake hammer: stun triggers within rad of x,y at the given level.
void q30_trig_quake(int x, int y, int rad, int level, bool super);
// Link landed on the ground.
void q30_trig_land();
// Sign posts, prompts and button triggers for the combo Link faces. Returns true if a
// button press was used.
bool q30_trig_buttons(int dir);
// Upstream 3.0's chest collision (checked in q30_trig_buttons): the 2.53 one is skipped.
bool q30_new_chests();

// ---- state other systems can use ---------------------------------------------------

// Screen->SecretsTriggered: whether this screen's secrets went off since it was loaded.
void q30_note_secrets(int single);          // hidden_entrance, for the screen being played
void q30_clear_secrets_note();              // a new screen is loading
bool q30_secrets_triggered();
// Game->LevelStates[] and GlobalStates[], and how many combos a trigger group holds.
dword q30_level_state(int level);
void q30_set_level_state(int level, dword value);
long q30_global_state(int state);
void q30_set_global_state(int state, long value);
int q30_trigger_group_count(int group);
// Hero->HitBy[] and the other per-frame facts about the Hero (q30_scripts_regs.h).
void q30_hero_hit_clear();
void q30_hero_hit(int kind, int index, sprite *s);
// Items' timing in frames, from the quest's init data (q255_init.cpp; 2.53's own for its quests)
int q30_item_spawn_flicker();
int q30_item_timeout_dur();
int q30_item_timeout_flicker();
int q30_item_flicker_speed();
long q30_init_air_drag();                       // (the init data's, for Game->Gravity[])
long q30_init_gravity();
dword q30_init_level_state(int level);
int q30_init_level_items(int level);            // -1: what 2.53's fields hold
bool q30_item_in_pit(sprite *s);                // an item that falls into one: Link doesn't take it
bool q30_sprite_sinks(sprite *s);               // it falls into a pit or drowns (never in a 2.53 quest)
int q30_level_items(int level);                 // the level's items: 16 bits of them in 2.55/3.0 quests
void q30_set_level_items(int level, int v);
void q30_new_game_level_states();               // a new game's level items and states, from the init data
void q30_run_collect_script(int item);          // an item's pickup script (ffscript.cpp)
void q30_npc_hit_clear();                       // npc->HitBy[]: a new frame
void q30_npc_hit(sprite *e, weapon *w);         // ... and Link's weapon w hurt the enemy e
// Generic script events (upstream's GENSCR_EVENT_*) and the states that end or restart generic
// scripts (GENSCR_ST_*), in q30_scripts_engine.h. They do nothing for 2.53 quests.
enum
{
    Z30EV_INIT, Z30EV_CONTINUE, Z30EV_FFC_PRELOAD, Z30EV_CHANGE_SCREEN, Z30EV_CHANGE_DMAP, Z30EV_CHANGE_LEVEL,
    Z30EV_HERO_HIT_1, Z30EV_HERO_HIT_2, Z30EV_COLLECT_ITEM, Z30EV_ENEMY_DROP_ITEM_1, Z30EV_ENEMY_DROP_ITEM_2,
    Z30EV_ENEMY_DEATH, Z30EV_ENEMY_HIT1, Z30EV_ENEMY_HIT2, Z30EV_POST_COLLECT_ITEM, Z30EV_PLAYER_FALL, Z30EV_PLAYER_DROWN
};
enum { Z30ST_RELOAD, Z30ST_CONTINUE, Z30ST_CHANGE_SCREEN, Z30ST_CHANGE_DMAP, Z30ST_CHANGE_LEVEL };
bool q30_generic_listening(int event);      // a running generic script waits for this event
void q30_throw_generic_event(int event, long *data, int count);    // Game->EventData in and out
void q30_throw_generic_event(int event);
void q30_generic_time_exit(int state);      // ends or restarts the generic scripts set to on this
void q30_screen_change_events(bool loaded); // loadscr: DMap, level and screen changes
void q30_portals_loadscr();                 // loadscr: the portals of the screen (q30_scripts_sys.h)
void zasm30_screens_load();                 // loadscr: the screens' scripts are the quest's again (ffscript.cpp)
// Link's drowning ends in a 2.55/3.0 quest: PLAYER_DROWN, then the damage and invincibility it
// costs; a pit's fall played as a drowning ends as upstream's pitfall does (*warped: the pit
// warps, so Link isn't put back at the screen's entry). False for 2.53 quests.
bool q30_player_drown_end(int *damage, int *inv_timer, bool *warped = NULL);
bool q30_no_active_subscreen();
int q30_hero_cset_base(int normal);
bool q30_hero_immortal();
int q30_hero_hurt_sfx();

// ---- slopes (upstream's slopes.cpp) -----------------------------------------------
// Positions and sizes are zfix raw values (1/10000 pixel). A box is a sprite's solid box;
// otx,oty is where that box was last frame. A slot names one slope: a combo position on
// a layer, or an FFC. Nothing here is used by a 2.53 quest: q30_slopes_here() is false.
bool q30_slopes_here();
void q30_slopes_update();       // once a frame, and when a screen loads: where each slope is now
// upstream's check_slope / check_new_slope: -1 the box is on top of a slope, 1 it hits one, 0 none
int q30_check_slope(int tx, int ty, int tw, int th, bool fallthrough, bool platformonly);
int q30_check_new_slope(int tx, int ty, int tw, int th, int otx, int oty, bool fallthrough, bool platformonly, int id);
int q30_get_new_slope(int tx, int ty, int tw, int th, int otx, int oty);   // nearest such slot, or -1
int q30_slope_value(int slot);  // the slot's gradient (dy/dx, zfix raw), 0 for none
// Sideview: standing on a slope that moved, or a slippery one. Sets id to the slope's gradient.
bool q30_slide_slope(int tx, int ty, int tw, int th, int &dx, int &dy, int &id);
// How far the box must move to get off the slot's line; dx or dy of -10000 holds that axis.
void q30_slope_push(int slot, int bx, int by, int bw, int bh, bool sideview, int &dx, int &dy, bool onplatform, bool fallthrough);

// ---- bottles (upstream's bottle types, bottle shops and bottle slots) -------------
// A bottle item (upstream's family 270) holds the contents of slot misc1; a bottle-fill
// item (271) fills an empty bottle with type misc1. Slot contents live in the save's
// generic bytes 128-253 (see q30_triggers.cpp), so 2.53 saves never see them.
struct Q30BottleType
{
    char name[33];
    signed char counter[3];     // -1 none
    word amount[3];             // percent of the counter's max when flags bit 0/1/2
    byte flags;                 // upstream's BTFLAG_*
    byte next_type;             // what the slot holds after drinking (0 empty)
};
struct Q30BottleShop
{
    char name[33];
    byte fill[3];
    word comb[3];
    byte cset[3];
    word price[3];
    word str[3];
};
// readers
void q30_bottles_clear();
void q30_set_bottle_type(int i, const Q30BottleType &t);
void q30_set_bottle_shop(int i, const Q30BottleShop &s);
void q30_set_init_bottle_slots(const byte *slots, int count);
void q30_set_misc_sfx(int i, int sfx);      // upstream's QMisc.miscsfx
int q30_misc_sfx(int i);
void q30_note_room(int screen_index, int room);     // room types 2.53 has no number for
// game
bool q30_bottle_shop_here(int *shop);       // the screen Link is on is a bottle shop
const Q30BottleShop *q30_bottle_shop(int i);
Q30BottleType *q30_bottle_type_edit(int i);   // scripts' bottledata (0-63) and bottleshopdata (0-255)
Q30BottleShop *q30_bottle_shop_edit(int i);
int q30_bottle_slot(int slot);
void q30_set_bottle_slot(int slot, int type);
bool q30_has_bottle(int type);              // an owned bottle holds this (0: an empty one)
int q30_fill_bottle(int type);              // fills an owned empty bottle; its slot or -1
int q30_bottle_item_for_slot(int slot);     // the owned bottle item using the slot, or -1
bool q30_is_bottle(int item);
int q30_bottle_tile_offset(int item, int frames);   // tiles past the item's own for its contents
bool q30_bottle_revive();                   // Link at 0 life: drink a revive bottle; true if it saved him
std::string q30_bottle_contents_name(int item);     // a bottle item's contents, "Empty", or "" for other items
// Link's item pickup box for newer quests (upstream's itembox, off with qr_OLD_ITEM_HITBOXES):
// false when the old pickup point applies, as for every 2.53 quest.
void q30_set_item_box(int xofs, int yofs, int w, int h);   // init data reader
bool q30_item_box(bool big_hitbox, int *xofs, int *yofs, int *w, int *h);

bool q30_get_exstate(int mi, int bit);
void q30_set_exstate(int mi, int bit, bool on);
bool q30_get_xdoor(int mi, int dir, int ind);
void q30_set_xdoor(int mi, int dir, int ind, bool on);
byte &q30_pos_state(int mi, int key);

// 3.0 scrolling regions (q30_regions.h): each screen of a region keeps its own trigger state;
// q30_trig_state_swap swaps one with the current screen's. q30_trig_screen_load_other: another
// screen of the region loaded beside the current one, standing in for it (its timers start from
// its combos, its ScreenLoad triggers run; the current screen's slopes and effects stay).
void *q30_trig_state_new();
void q30_trig_state_swap(void *state);
void q30_trig_state_delete(void *state);
void q30_trig_screen_load_other();
// Each frame for another screen of the region standing in: its combos' timers, shooters and
// crumbling floors (q30_trig_screen_busy: whether it has any, its base and its 6 layers).
void q30_trig_update_other();
bool q30_trig_screen_busy(const mapscr *base, const mapscr *layers);
// Whether it has automatic triggers to run (or a layer above 2 that ends upstream's visit).
bool q30_trig_screen_has_auto(const mapscr *base, const mapscr *layers);
bool q30_trig_screen_has_auto_ffc(const mapscr *base);

#endif
