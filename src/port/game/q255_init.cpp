// 2.55 init data (INIT), Link sprites (LINK) and subscreens (SUBS). See q255.h.
//
// Read and dropped, 2.53 has no field for it:
//
// INIT
//   max super bombs (v19+): 2.53 derives it from max_bombs / bomb_ratio
//   Link walk step (v20+): kept beside zinit for the new movement rules (link.cpp)
//   subscreen scroll speed (v21+)
//   HP per heart, magic per block, Link and enemy damage multipliers (v22+): 2.53 hardcodes 16, 32, 2, 4
//   custom counters 1-25, start and max (v23+)
//   dither type, arg, percent; default light radius; transdark percent (v24+)
//   darkness colour (v25+)
//   swim gravity (v26+)
//   sideswim up, side and down steps (v27+)
//   exit water jump (v28+)
//   bunny LTM (v30+)
//   switchhook style (v31+): kept beside zinit for enemies' "Switch w/ Player" (q30_triggers.cpp)
//   generic script init data (v33+, as bounded maps from v37), instance init (v50+)
//   Link swim multiplier and divisor (v34+)
//   screen script data (v35+)
//   shove offset (v36+)
//   sprite flicker speed, colour, transparency (v38+)
//   air drag (v39+)
//   region mapping (v41+) (light wave rate and size, v40+, go to the dark rooms' lights)
//   custom level item bits (v42+)
//   bottle slots (v43+)
//   level switch states (v44+)
//   item spawn flicker, timeout duration, timeout flicker, flicker speed (v45+)
//   sprite Z thresholds (v46+)
//   Link item box offset and size (v48+)
//   message advance delay (v49+)
//   global and hero script configs (v50+)
// (viewport follow settings, v51+ and v52+, go to the scrolling regions' camera, q30_regions.cpp)
//
// INIT values that lose range:
//   bombs, super bombs, max bombs, arrows, max arrows: words from v19, clamped to a byte
//   gravity: from v26 a long in 1/100ths of 2.53's unit; divided by 100 and clamped to a byte
//   magic drain rate (v32+): only 1 or 2 fit 2.53's double magic bit, 0 becomes 1 and above 2 becomes 2
//   keys (v37+): a word, clamped to a byte
//   counters 7 and up, max super bombs (v37+)
//   start and max life, continue hearts (v37+): stored in HP, converted to hearts with the quest's
//     HP per heart; damage and healing elsewhere stay in raw HP, so a quest not using 16 per heart
//     plays with different proportions, and the same goes for magic per block
//   "more" message icon (v49+): moved to each string, the 224, 64 defaults are used here
//
// LINK
//   third hold sprite (sword), land and water (v7+)
//   frozen, frozen water, on fire, on fire water, digging, using rod, using cane, pushing,
//     lifting, lifting walk, stunned, stunned water, drowning, lava drowning, falling, shocked,
//     shocked water, pull sword, reading, slash 180, Z4 slash, dash, bonk, medallion sprites (v7+)
//   Link defenses, one byte per weapon type, 146 of them (v8+)
//   sideswim sprites (v9+)
//   sideswim slash, stab, pound and charge sprites (v10+)
//   hammer offsets (v11+)
//   sideswim hold sprites (v12+)
//   sideswim casting sprite (v13+)
//   side drowning sprites (v14+)
//   reverse slash sprites (v15+)
//   lifting animation frame counts (v16+)
//
// SUBS, up to v7
//   the byte stored after every non-text object (a dp1 placeholder, only text objects use dp1)
//
// SUBS, v8 and up: 3.0's pages and widgets become 2.53's flat object list.
//   Converted, first page only: frame, text, line, rect, time, magic and life meter, button item
//     (A and B), counter, default counters, minimap title, minimap, large map, background colour,
//     item slot, McGuffin frame, McGuffin, tile block, mini tile, selector, life and magic gauge
//     pieces, text box, selected item text.
//   Read and dropped: misc gauge, item cooldown gauge and text (the player draws them, as life
//     gauge and text objects of their own), button counter, percent bar;
//     overlay and map subscreens; pages after the first; widgets past 2.53's object limit;
//     widgets disabled by script; button items for X and Y; counters showing only things 2.53
//     can't (life, magic, max HP, max MP, custom 26 and up).
//   Lost on converted widgets: labels, page and script button actions, selector overrides, display
//     conditions (items, counters, level items, dmaps, screens), compass level items, map room
//     colours (v19+), gauge grids, animation and infinite items, second counter colours (v12+),
//     max digits, fonts added after 2.53 (they become the Zelda font).

#include "precompiled.h" //always first

#include <string.h>

#include "q255.h"
#include <map>
#include "q30_scripts.h"
#include "q30_triggers.h"
#include "q30_inst_over.h"
#include "zsys.h"
#include "subscr.h"
#include "zc_custom.h"

extern zinitdata zinit;
extern int link_animation_speed; //lower is faster animation

static byte clamp_byte(long v)
{
    return v < 0 ? (byte)0 : (v > 255 ? (byte)255 : (byte)v);
}

// ---- upstream container layouts -------------------------------------------------

// count items of each bytes, checked against what's left so a bad count can't wrap.
// Kept for 2.55/3.0 scripts (q30_scripts_live.h): the shove offset Link starts with (1/10000ths) and
// the sprite Z thresholds
long q30_init_shove = 65000;
word q30_sprite_z_thresholds[5] = { 0, 0, 0, 0, 0 };

// The init data 2.53's zinitdata has no room for, or only a byte (upstream's zinitdata of the same names):
// read into g_read_more, kept in g_kept_more
struct Q255InitMore
{
    word spawn_flicker, timeout_dur, timeout_flicker;   // items: flicker as they appear, how long timed ones last, ...
    byte flicker_speed, drain;                          // ... and how fast; the magic items use, in times
    long air_drag, gravity;                             // 1/10000 px
    word ctr[7], mctr[7];                               // the first counters, uncut
    dword switches[MAXLEVELS];                          // level states
    word litems[MAXLEVELS];                             // level items, all 16 bits of them (v42+)
    bool has_litems;

    void clear()
    {
        spawn_flicker = 32, timeout_dur = 512, timeout_flicker = 0;
        flicker_speed = drain = 2;
        air_drag = 100, gravity = 1600;
        memset(ctr, 0, sizeof(ctr));
        memset(mctr, 0, sizeof(mctr));
        memset(switches, 0, sizeof(switches));
        memset(litems, 0, sizeof(litems));
        has_litems = false;
    }

    Q255InitMore() { clear(); }
};
static Q255InitMore g_read_more, g_kept_more;

// Items, in frames: how long they flicker as they appear (and can't be taken), how long timed ones last,
// how long those flicker at the end, and the flicker's half period. 2.53's own for its quests.
int q30_item_spawn_flicker() { return q30_active() ? g_kept_more.spawn_flicker : 32; }
int q30_item_timeout_dur() { return q30_active() ? g_kept_more.timeout_dur : 512; }
int q30_item_timeout_flicker() { return q30_active() ? g_kept_more.timeout_flicker : 0; }
int q30_item_flicker_speed() { return q30_active() ? zc_max(1, (int)g_kept_more.flicker_speed) : 2; }
long q30_init_air_drag() { return g_kept_more.air_drag; }
long q30_init_gravity() { return g_kept_more.gravity; }
int q30_init_magic_drain() { return g_kept_more.drain; }
dword q30_init_level_state(int level) { return level >= 0 && level < MAXLEVELS ? g_kept_more.switches[level] : 0; }
int q30_init_level_items(int level) { return level >= 0 && level < MAXLEVELS && g_kept_more.has_litems ? g_kept_more.litems[level] : -1; }

static void walk_items(Q255Section &s, size_t count, size_t each)
{
    if(each && count > s.left() / each)
    {
        s.failed = true;
        return;
    }

    s.skip(count * each);
}

// The same, keeping them (each: 1 a byte, 2 a word).
static void read_items(Q255Section &s, size_t count, size_t each, std::vector<int> &out)
{
    out.clear();

    if(each && count > s.left() / each)
    {
        s.failed = true;
        return;
    }

    for(size_t i = 0; i < count && !s.failed; ++i)
        out.push_back(each == 1 ? (int)s.getc() : (int)s.igetw());
}

// p_getbvec / p_getbmap with a word size and keys and values of a fixed size.
static void skip_bounded_w(Q255Section &s, size_t value_size)
{
    word sz = s.igetw();
    if(!sz)
        return;

    byte pairs = s.getc();
    word count = s.igetw();
    walk_items(s, count, value_size + (pairs ? 2 : 0));
}

// The same with a dword size and keys.
static void skip_bounded_l(Q255Section &s, size_t value_size)
{
    dword sz = s.igetl();
    if(!sz)
        return;

    byte pairs = s.getc();
    dword count = s.igetl();
    walk_items(s, count, value_size + (pairs ? 4 : 0));
}

// A bounded_vec<word, byte> (bitstrings too) into dst; anything past dst_size is dropped.
static void get_bounded_bytes(Q255Section &s, byte *dst, size_t dst_size)
{
    word sz = s.igetw();
    if(!sz)
        return;

    byte pairs = s.getc();
    word count = s.igetw();

    for(int q = 0; q < count && !s.failed; ++q)
    {
        word k = pairs ? s.igetw() : (word)q;
        byte val = s.getc();
        if(k < dst_size)
            dst[k] = val;
    }
}

// bounded_map<word, word> into dst.
static void get_word_map(Q255Section &s, word *dst, int dst_size)
{
    word sz = s.igetw();
    if(!sz)
        return;

    byte pairs = s.getc();
    word count = s.igetw();

    for(int q = 0; q < count && !s.failed; ++q)
    {
        word k = pairs ? s.igetw() : (word)q;
        word v = s.igetw();
        if(k < dst_size)
            dst[k] = v;
    }
}

// bounded_vec<byte, int32_t>
static void skip_initd(Q255Section &s)
{
    byte sz = s.getc();
    if(!sz)
        return;

    byte pairs = s.getc();
    byte count = s.getc();
    walk_items(s, count, pairs ? 5 : 4);
}

// bounded_map<dword, int32_t>
static void skip_long_map(Q255Section &s)
{
    skip_bounded_l(s, 4);
}

// std::map<word, int>, through p_getlmap

typedef void (*q255_value_skipper)(Q255Section &s);

// bounded_map<word, something variable>
static void skip_nested_w(Q255Section &s, q255_value_skipper value)
{
    word sz = s.igetw();
    if(!sz)
        return;

    byte pairs = s.getc();
    word count = s.igetw();

    for(int q = 0; q < count && !s.failed; ++q)
    {
        if(pairs)
            s.skip(2);
        value(s);
    }
}

// bounded_map<dword, something variable>
static void skip_nested_l(Q255Section &s, q255_value_skipper value)
{
    dword sz = s.igetl();
    if(!sz)
        return;

    byte pairs = s.getc();
    dword count = s.igetl();

    for(dword q = 0; q < count && !s.failed; ++q)
    {
        if(pairs)
            s.skip(4);
        value(s);
    }
}

// p_getvar(script_config_nosavescript): run_args (the reader stops at 8) and inst_init.
static void skip_script_args(Q255Section &s)
{
    word n = s.igetw();
    s.skip((size_t)zc_min((int)n, 8) * 4);

    word m = s.igetw();
    walk_items(s, m, 6);
}

// p_getvar(script_config)
static void skip_script_config(Q255Section &s)
{
    s.skip(2);
    skip_script_args(s);
}

// p_getarr of script_config_nosavescript
static void read_script_config_array(Q255Section &s, int capacity, int kind)
{
    word n = s.igetw();

    for(int q = 0; q < n && q < capacity && !s.failed; ++q)
    {
        long d[8];
        memset(d, 0, sizeof(d));
        const word args = s.igetw();

        for(int i = 0; i < args && i < 8; ++i)
            d[i] = s.igetl_s();

        const long inst = q30_read_inst(s);
#ifdef ZC_PLAYER_BUILD
        if(s.keep && !s.failed)
        {
            q30_inst_set(kind, q, inst);
            q30_set_fixed_script_initd(kind == Q30IV_HERO, q, d);
        }
#else
        (void)kind, (void)inst;
#endif
    }
}

// ---- INIT ---------------------------------------------------------------------

static void set_level_items(zinitdata &temp, int level, bool map, bool compass, bool boss_key, bool mcguffin)
{
    set_bit(temp.map, level, map ? 1 : 0);
    set_bit(temp.compass, level, compass ? 1 : 0);
    set_bit(temp.boss_key, level, boss_key ? 1 : 0);

    if(level >= 1 && level <= 8)
        set_bit(&temp.triforce, level - 1, mcguffin ? 1 : 0);
}

// v37 and up: a different layout altogether.
// Dark room lighting defaults, which zinitdata has no room for: dither type, dither arg, dither
// percent, light radius, transdark percent, darkness colour. Handed to the script engine.
static byte g_init_light[6];
static long g_init_bunny_ltm = 0;   // the tile modifier on Link while he's a bunny (q30_triggers.cpp)
static byte g_init_flicker[3] = { 1, 0, 0 };    // the hit flicker's speed, colour, transparency passes (link.cpp)
static word g_init_subscr_speed = 1;  // the active subscreen's slide speed multiplier, 1-85
word q30_init_subscr_speed = 1;       // the kept one: zc_subscr.cpp moves 3 rows a frame times this
// The custom counters' (7 and up, upstream's crCUSTOM1-100) start and max values, which zinitdata
// has no room for: resetItems gives them to a new game (q30_init_counter).
static word g_init_ctr[Q30_MAX_COUNTERS], g_init_mctr[Q30_MAX_COUNTERS];
static word g_kept_ctr[Q30_MAX_COUNTERS], g_kept_mctr[Q30_MAX_COUNTERS];

word q30_init_counter(int c, bool max)
{
    if(c >= 0 && c < 7)
        return max ? g_kept_more.mctr[c] : g_kept_more.ctr[c];

    if(c < 0 || c >= Q30_MAX_COUNTERS)
        return 0;

    return max ? g_kept_mctr[c] : g_kept_ctr[c];
}

static void read_init_light(Q255Section &s, int count)
{
    for(int i = 0; i < count; ++i)
        g_init_light[i] = s.getc();
}

// bounded_map<dword, bounded_map<dword, int32_t>>: the screen script data (Screen->Data[]) each
// map screen starts with, handed to the script engine.
static void read_screen_data_init(Q255Section &s)
{
    dword sz = s.igetl();
    if(!sz)
        return;

    byte pairs = s.getc();
    dword count = s.igetl();

    for(dword q = 0; q < count && !s.failed; ++q)
    {
        dword index = pairs ? s.igetl() : q;
        dword isz = s.igetl();

        if(!isz)
            continue;

        byte ipairs = s.getc();
        dword icount = s.igetl();

        if(icount > s.left() / (ipairs ? 8 : 4))
        {
            s.failed = true;
            return;
        }

        if(s.keep)
            q30_set_screen_data_init((int)index, (long)isz, -1, 0);

        for(dword k = 0; k < icount && !s.failed; ++k)
        {
            dword key = ipairs ? s.igetl() : k;
            long val = s.igetl_s();

            if(s.keep)
                q30_set_screen_data_init((int)index, (long)isz, (int)key, val);
        }
    }
}

// For the player's message engine (q30_msg.cpp): upstream's zinit.msg_advance_delay (50 until
// INIT v49 stored it) and the section's version (before v49 the init data's "more" icon is
// every string's). ZQuest ignores both.
byte q255_msg_advance_delay = 50;
int q255_initdata_version = 0;

// The quest's HP per heart, magic per block and damage multipliers (init data; Game->Generic[7-10]
// write them), the life and max life a new game starts with (HP; -1: zinit's hearts).
int q255_gauge_hp_per_heart = 16;
int q255_gauge_magic_per_block = 32;
int q255_gauge_hero_dmgmult = 2;
int q255_gauge_ene_dmgmult = 4;
int q255_init_life = -1, q255_init_maxlife = -1;

// What the last init data section read, kept or only walked, starts a game with: HP per heart, the
// heart containers zinit gets and the max life in HP (-1: none read). q255_peek_init_hearts reads
// a save's quest for the file select screen with it.
static int g_read_hp = 16, g_read_hc = 0, g_read_maxlife = -1;

void q255_last_init_hearts(int &hp, int &hc, int &maxlife)
{
    hp = g_read_hp;
    hc = g_read_hc;
    maxlife = g_read_maxlife;
}

static void q255_set_hearts(int hp, int mp, int hero, int ene)
{
    q255_gauge_hp_per_heart = hp;
    q255_gauge_magic_per_block = mp;
    q255_gauge_hero_dmgmult = hero;
    q255_gauge_ene_dmgmult = ene;
}

bool q30_active();

// The file select screen draws each save's hearts with the HP per heart that save is in
// (title.cpp, q30_save_list_hearts); 0 the rest of the time.
int zc_hp_per_heart_shown = 0;

// upstream's gamedata getters: 0 (a byte) means the default
int zc_hp_per_heart()
{
    if(zc_hp_per_heart_shown)
        return zc_hp_per_heart_shown;

    return !q30_active() ? HP_PER_HEART : (byte)q255_gauge_hp_per_heart ? (byte)q255_gauge_hp_per_heart : 16;
}

int zc_mp_per_block()
{
    return !q30_active() ? MAGICPERBLOCK : (byte)q255_gauge_magic_per_block ? (byte)q255_gauge_magic_per_block : 32;
}

int zc_hero_dmgmult()
{
    return !q30_active() ? DAMAGE_MULTIPLIER : (byte)q255_gauge_hero_dmgmult ? (byte)q255_gauge_hero_dmgmult : 1;
}

int zc_ene_dmgmult()
{
    return !q30_active() ? HP_PER_HEART / 4 : (byte)q255_gauge_ene_dmgmult ? (byte)q255_gauge_ene_dmgmult : 1;
}

int zc_init_life()
{
    return q30_active() && q255_init_life >= 0 ? q255_init_life : zinit.start_heart * HP_PER_HEART;
}

int zc_init_maxlife()
{
    return q30_active() && q255_init_maxlife >= 0 ? q255_init_maxlife : zinit.hc * HP_PER_HEART;
}
static byte g_init_msg_advance_delay = 50;

// upstream's init data region mapping: 0 = REGION_MAPPING_FULL (a scrolling region's screens are
// all marked visited when it loads), 1 = REGION_MAPPING_PHYSICAL (each one as Link steps on it)
int q255_region_mapping = 0;

static void read_init_new(Q255Section &s, zinitdata &temp)
{
    const int v = s.version;

    temp.subscreen = ssdtMAX;

    // one bit per item; from v47 a bounded list that can cover items past 2.53's 256
    byte item_bits[128];
    memset(item_bits, 0, sizeof(item_bits));

    if(v >= 47)
        get_bounded_bytes(s, item_bits, sizeof(item_bits));
    else
        s.read(item_bits, 32);

    for(int i = 0; i < 256; ++i)
        temp.items[i] = (item_bits[i / 8] & (1 << (i % 8))) != 0;

    if(s.keep && !s.failed)
        q30_set_init_high_items(item_bits + 32, 256, (sizeof(item_bits) - 32) * 8);    // 256 and up

    // level item bits: 1 McGuffin, 2 map, 4 compass, 8 boss killed, 16 boss key
    if(v >= 42)
    {
        for(int q = 0; q < MAXLEVELS; ++q)
        {
            word litems = v >= 44 ? s.igetw() : (word)s.getc();
            set_level_items(temp, q, (litems & 2) != 0, (litems & 4) != 0, (litems & 16) != 0, (litems & 1) != 0);
            g_read_more.litems[q] = litems;
        }

        g_read_more.has_litems = true;
    }
    else
    {
        byte l_map[MAXLEVELS / 8], l_compass[MAXLEVELS / 8], l_boss[MAXLEVELS / 8], l_mcguffin[MAXLEVELS / 8];

        for(int q = 0; q < MAXLEVELS / 8; ++q)
        {
            l_map[q] = s.getc();
            l_compass[q] = s.getc();
            l_boss[q] = s.getc();
            l_mcguffin[q] = s.getc();
        }

        for(int q = 0; q < MAXLEVELS; ++q)
            set_level_items(temp, q, get_bit(l_map, q) != 0, get_bit(l_compass, q) != 0, get_bit(l_boss, q) != 0, get_bit(l_mcguffin, q) != 0);
    }

    get_bounded_bytes(s, temp.level_keys, MAXLEVELS);

    // life, money, bombs, arrows, magic, keys, super bombs; the rest have no field here
    word counter[7], mcounter[7];
    memset(counter, 0, sizeof(counter));
    memset(mcounter, 0, sizeof(mcounter));
    mcounter[1] = 255;
    mcounter[5] = 255;

    byte num_counters = s.getc();
    int q;

    for(q = 0; q < num_counters; ++q)
    {
        word val = s.igetw();
        if(q < 7)
            counter[q] = val;
        else if(q < Q30_MAX_COUNTERS)
            g_init_ctr[q] = val;
    }

    for(q = 0; q < num_counters; ++q)
    {
        word val = s.igetw();
        if(q < 7)
            mcounter[q] = val;
        else if(q < Q30_MAX_COUNTERS)
            g_init_mctr[q] = val;
    }

    temp.bomb_ratio = s.getc();
    temp.hcp = s.getc();
    temp.hcp_per_hc = s.getc();
    word cont_heart = s.igetw();
    byte hp_per_heart = s.getc();
    byte magic_per_block = s.getc();

    byte hero_dmgmult = s.getc(), ene_dmgmult = s.getc();

    if(s.keep)  // (upstream's game->set_hp_per_heart and the rest: zc_hp_per_heart())
        q255_set_hearts(hp_per_heart, magic_per_block, hero_dmgmult, ene_dmgmult);
    read_init_light(s, 6);  // dither, light radius, transdark, darkness colour

    temp.ss_grid_x = (int)s.igetl_s();
    temp.ss_grid_y = (int)s.igetl_s();
    temp.ss_grid_xofs = (int)s.igetl_s();
    temp.ss_grid_yofs = (int)s.igetl_s();
    temp.ss_grid_color = (int)s.igetl_s();
    temp.ss_bbox_1_color = (int)s.igetl_s();
    temp.ss_bbox_2_color = (int)s.igetl_s();
    temp.ss_flags = (int)s.igetl_s();
    temp.ss_grid_x = zc_max(temp.ss_grid_x, 1);
    temp.ss_grid_y = zc_max(temp.ss_grid_y, 1);

    // INIT_FL_CONTPERCENT, INIT_FL_CANSLASH
    byte flags = 0;
    get_bounded_bytes(s, &flags, 1);

    bool percent = (flags & 1) != 0;
    set_bit(temp.misc, idM_CONTPERCENT, percent ? 1 : 0);
    set_bit(temp.misc, idM_CANSLASH, (flags & 2) ? 1 : 0);

    temp.last_map = s.getc();
    temp.last_screen = s.getc();

    temp.msg_more_x = 224;
    temp.msg_more_y = 64;

    if(v < 49)
    {
        temp.msg_more_x = s.getc();
        byte more_y = s.getc();
        temp.msg_more_y = more_y > 160 ? 160 : more_y;
        temp.msg_more_is_offset = s.getc() ? 1 : 0;
    }

    temp.msg_speed = s.getc();

    if(v >= 49)
        g_init_msg_advance_delay = s.getc();    // message advance delay

    g_read_more.gravity = s.igetl_s();
    temp.gravity = clamp_byte(g_read_more.gravity / 100);
    long swim_grav = s.igetl_s();   // swim gravity (sideview swimming's sinking)
    temp.terminalv = s.igetw();
    temp.link_swim_speed = s.getc();
    {
        // the swim step's multiplier and divisor (upstream's hero_swim_mult, hero_swim_div)
        const byte mult = s.getc(), div = s.getc();

        if(s.keep && !s.failed)
            q30_set_init_swim_step(mult, div);
    }
    {
        // sideview swimming: the up, side and down steps, then the jump out of the water
        word ss_up = s.igetw(), ss_side = s.igetw(), ss_down = s.igetw();
        long ss_jump = s.igetl_s();

        if(s.keep && !s.failed)
            q30_set_init_sideswim(ss_up, ss_side, ss_down, ss_jump, swim_grav);
    }
    {
        word step = s.igetw();  // Link's walk step (upstream's zinit.heroStep), kept beside zinit

        if(s.keep && !s.failed)
            q30_set_init_hero_step(step);
    }
    temp.linkanimationstyle = s.getc();
    temp.jump_link_layer_threshold = s.getc();
    g_init_bunny_ltm = s.igetl_s();     // bunny LTM
    temp.start_dmap = s.igetw();
    g_init_subscr_speed = s.igetw();    // subscreen speed
    {
        byte sw_style = s.getc();     // switchhook style, for enemies' "Switch w/ Player"

        if(s.keep && !s.failed)
            q30_set_init_switch_style(sw_style);
    }

    byte drain = s.getc();
    g_read_more.drain = drain;
    set_bit(temp.misc, idM_DOUBLEMAGIC, drain <= 1 ? 1 : 0);

    {
        const long shove = s.igetl_s();     // shove offset (Hero->ShoveOffset to start)
        if(s.keep && !s.failed)
            q30_init_shove = shove;
    }
    // Generic scripts: which run at game start and their exit, reload and event states.
    {
        byte run_flags[Q30_GENERIC_SLOTS / 8 + 1];
        memset(run_flags, 0, sizeof(run_flags));
        get_bounded_bytes(s, run_flags, sizeof(run_flags));

        static word exit_states[Q30_GENERIC_SLOTS], reload_states[Q30_GENERIC_SLOTS];
        static long gen_initd[Q30_GENERIC_SLOTS][8];
        static dword event_states[Q30_GENERIC_SLOTS];
        static std::map<dword, long> gen_data[Q30_GENERIC_SLOTS];
        memset(exit_states, 0, sizeof(exit_states));
        memset(reload_states, 0, sizeof(reload_states));
        memset(gen_initd, 0, sizeof(gen_initd));
        memset(event_states, 0, sizeof(event_states));
        for(int q = 0; q < Q30_GENERIC_SLOTS; ++q)
            gen_data[q].clear();

        get_word_map(s, exit_states, Q30_GENERIC_SLOTS);
        get_word_map(s, reload_states, Q30_GENERIC_SLOTS);

        // bounded_map<word, bounded_vec<byte, int>>
        {
            word sz = s.igetw();
            if(sz)
            {
                byte pairs = s.getc();
                word count = s.igetw();

                for(int q = 0; q < count && !s.failed; ++q)
                {
                    word slot = pairs ? s.igetw() : (word)q;
                    byte vsz = s.getc();
                    if(!vsz)
                        continue;

                    byte vpairs = s.getc();
                    byte vcount = s.getc();

                    for(int i = 0; i < vcount && !s.failed; ++i)
                    {
                        byte k = vpairs ? s.getc() : (byte)i;
                        long v = s.igetl_s();
                        if(slot < Q30_GENERIC_SLOTS && k < 8)
                            gen_initd[slot][k] = v;
                    }
                }
            }
        }

        // bounded_map<word, dword>
        {
            word sz = s.igetw();
            if(sz)
            {
                byte pairs = s.getc();
                word count = s.igetw();

                for(int q = 0; q < count && !s.failed; ++q)
                {
                    word slot = pairs ? s.igetw() : (word)q;
                    dword v = s.igetl();
                    if(slot < Q30_GENERIC_SLOTS)
                        event_states[slot] = v;
                }
            }
        }

        // bounded_map<word, bounded_map<dword, int>>
        {
            word sz = s.igetw();
            if(sz)
            {
                byte pairs = s.getc();
                word count = s.igetw();

                for(int q = 0; q < count && !s.failed; ++q)
                {
                    word slot = pairs ? s.igetw() : (word)q;
                    dword vsz = s.igetl();
                    if(!vsz)
                        continue;

                    byte vpairs = s.getc();
                    dword vcount = s.igetl();

                    for(dword i = 0; i < vcount && !s.failed; ++i)
                    {
                        dword k = vpairs ? s.igetl() : i;
                        long v = s.igetl_s();
                        if(slot < Q30_GENERIC_SLOTS)
                            gen_data[slot][k] = v;
                    }
                }
            }
        }

        if(s.keep && !s.failed)
        {
            q30_clear_generic_init();

            for(int q = 1; q < Q30_GENERIC_SLOTS; ++q)
                q30_set_generic_init(q, (run_flags[q / 8] & (1 << (q % 8))) != 0, exit_states[q], reload_states[q], event_states[q], gen_initd[q], &gen_data[q]);
        }
    }

    read_screen_data_init(s);           // screen script data

    if(v >= 38)
        s.read(g_init_flicker, 3);  // sprite flicker: speed, colour, transparency passes
    if(v >= 39)
        g_read_more.air_drag = s.igetl_s();

    // Some z3 builds wrote only the region mapping byte at v40; nothing else follows it there.
    int light_wave_rate = 0, light_wave_size = 0;   // how dark rooms' lights pulse (none before v40)
    int region_mapping = 0;     // upstream's REGION_MAPPING_FULL (0) or _PHYSICAL (1)

    if(v == 40 && s.left() == 1)
        region_mapping = s.getc();
    else
    {
        if(v >= 40)
        {
            light_wave_rate = s.igetw();
            light_wave_size = s.igetw();
        }
        if(v >= 41)
            region_mapping = s.getc();
    }

    if(s.keep && !s.failed)
    {
        q30_set_light_wave(light_wave_rate, light_wave_size);
        q255_region_mapping = region_mapping;
    }

    if(v >= 43)
    {
        byte slots[256];
        s.read(slots, 256);     // starting bottle contents, kept for 2.55+ quests (q30_triggers.cpp)

        if(s.keep && !s.failed)
            q30_set_init_bottle_slots(slots, 256);
    }
    if(v >= 44)
    {
        // level switch states: a bounded_vec<word, dword>
        if(s.igetw())
        {
            const byte pairs = s.getc();
            const word count = s.igetw();

            for(int i = 0; i < count && !s.failed; ++i)
            {
                const word lvl = pairs ? s.igetw() : (word)i;
                const dword val = s.igetl();

                if(lvl < MAXLEVELS)
                    g_read_more.switches[lvl] = val;
            }
        }
    }
    if(v >= 45)
    {
        g_read_more.spawn_flicker = s.igetw();
        g_read_more.timeout_dur = s.igetw();
        g_read_more.timeout_flicker = s.igetw();
        g_read_more.flicker_speed = s.getc();
    }
    for(int i = 0; i < 5; ++i)  // sprite Z thresholds (Game->LayerZThreshold[]), v46+
    {
        const word t = v >= 46 ? s.igetw() : i < 3 ? (word)temp.jump_link_layer_threshold : 0xFFFF;
        if(s.keep && !s.failed)
            q30_sprite_z_thresholds[i] = t;
    }
    if(v >= 48)
    {
        // Link's item box (signed offsets, then size), used by 3.0 quests' item pickups
        int xofs = (signed char)s.getc(), yofs = (signed char)s.getc();
        int w = s.getc(), h = s.getc();

        if(s.keep && !s.failed)
            q30_set_item_box(xofs, yofs, w, h);
    }

    if(v >= 50)
    {
        // the generic scripts' exported variables: a bounded_map<word, map<word, int>>
        if(s.igetw())
        {
            const byte pairs = s.getc();
            const word count = s.igetw();

            for(int q = 0; q < count && !s.failed; ++q)
            {
                const int slot = pairs ? s.igetw() : q;
                const long inst = q30_read_inst(s, true);
#ifdef ZC_PLAYER_BUILD
                if(s.keep && !s.failed)
                    q30_inst_set(Q30IV_GENERIC, slot, inst);
#else
                (void)slot, (void)inst;
#endif
            }
        }

        read_script_config_array(s, 8, Q30IV_GLOBAL);
        read_script_config_array(s, 5, Q30IV_HERO);
    }

    // How a scrolling region's camera follows Link (q30_regions.cpp): the dead zone (v51+), then
    // the lookahead and recentering (v52+). Older quests get upstream's defaults, a camera locked
    // on Link.
    int vf_deadzone_w = 0, vf_deadzone_h = 0, vf_lookahead_x = 0, vf_lookahead_y = 0, vf_recenter_delay = 30;
    long vf_lookahead_speed = 10000, vf_recenter_speed = 0;

    if(v >= 51)
    {
        vf_deadzone_w = s.getc();
        vf_deadzone_h = s.getc();
    }
    if(v >= 52)
    {
        vf_lookahead_x = (signed char)s.getc();
        vf_lookahead_y = (signed char)s.getc();
        vf_lookahead_speed = s.igetl_s();
        vf_recenter_speed = s.igetl_s();
        vf_recenter_delay = s.igetw();
    }

    if(s.keep && !s.failed)
        q30_set_viewport_follow(-1, false, vf_deadzone_w, vf_deadzone_h, vf_lookahead_x, vf_lookahead_y, vf_lookahead_speed,
                                vf_recenter_speed, vf_recenter_delay);

    int hp = hp_per_heart ? hp_per_heart : 16;
    temp.hc = clamp_byte(mcounter[0] / hp);
    temp.start_heart = counter[0] / hp;
    g_read_hp = hp, g_read_hc = temp.hc, g_read_maxlife = mcounter[0];

    if(s.keep)  // (the HP themselves: zc_init_life(), zc_init_maxlife())
    {
        q255_init_life = counter[0];
        q255_init_maxlife = mcounter[0];
    }

    memcpy(g_read_more.ctr, counter, sizeof(counter));
    memcpy(g_read_more.mctr, mcounter, sizeof(mcounter));
    temp.cont_heart = percent ? cont_heart : cont_heart / hp;
    temp.rupies = counter[1];
    temp.max_rupees = mcounter[1];
    temp.bombs = clamp_byte(counter[2]);
    temp.max_bombs = clamp_byte(mcounter[2]);
    temp.arrows = clamp_byte(counter[3]);
    temp.max_arrows = clamp_byte(mcounter[3]);
    temp.magic = counter[4];
    temp.max_magic = mcounter[4];
    temp.keys = clamp_byte(counter[5]);
    temp.max_keys = mcounter[5];
    temp.super_bombs = clamp_byte(counter[6]);
}

#ifdef ZC_PLAYER_BUILD
// ZQuest's Test with init data of its own (-test-init-data): the section it wrote, "ZCTI", the section
// version and the bytes, in place of the quest's own (only for the same version).
extern std::string zc_test_init_file;    // zelda.cpp

static void test_initdata(Q255Section &s)
{
    static std::vector<byte> data;

    if(!s.keep || zc_test_init_file.empty())
        return;

    FILE *f = fopen(zc_test_init_file.c_str(), "rb");

    if(!f)
        return;

    byte head[6] = { 0 };
    data.clear();

    if(fread(head, 1, 6, f) == 6 && !memcmp(head, "ZCTI", 4) && head[4] + head[5]*256 == s.version)
    {
        byte part[4096];
        size_t n;

        while((n = fread(part, 1, sizeof(part), f)) > 0)
            data.insert(data.end(), part, part + n);

        if(!data.empty())
        {
            s.data = &data[0];
            s.size = (dword)data.size();
            al_trace("test: init data from %s (%d bytes)\n", zc_test_init_file.c_str(), (int)data.size());
        }
    }
    else
        al_trace("test: %s is no init data of version %d\n", zc_test_init_file.c_str(), (int)s.version);

    fclose(f);
}
#endif

int q255_read_initdata(Q255Section &s)
{
#ifdef ZC_PLAYER_BUILD
    test_initdata(s);
#endif

    if(s.keep)  // (upstream's values for a section that has none)
    {
        q255_set_hearts(16, 32, 2, 4);
        q255_init_life = q255_init_maxlife = -1;
    }

    g_read_hp = 16, g_read_hc = 0, g_read_maxlife = -1;

    if(s.version < 18 || s.version > 52)
        return Q255_NOT_HANDLED;

    const int v = s.version;

    zinitdata temp;
    memset(&temp, 0, sizeof(zinitdata));

    if(s.keep)
    {
        q30_clear_screen_data_init();
        q30_set_init_switch_style(0);
        q30_set_init_high_items(NULL, 256, 0);  // only v37+ can start with items past 255
    }

    // upstream's defaults for a section too old to have them
    const byte light_defaults[6] = { 0, 0, 20, 24, 0, BLACK };
    memcpy(g_init_light, light_defaults, sizeof(g_init_light));
    g_init_bunny_ltm = 0;
    g_init_flicker[0] = 1, g_init_flicker[1] = 0, g_init_flicker[2] = 0;
    g_init_subscr_speed = 1;    // upstream's default: 3 rows a frame
    memset(g_init_ctr, 0, sizeof(g_init_ctr));
    memset(g_init_mctr, 0, sizeof(g_init_mctr));
    g_init_msg_advance_delay = 50;
    g_read_more.clear();

    if(s.keep)
        q255_initdata_version = v;

    if(v >= 37)
    {
        read_init_new(s, temp);

        if(s.failed)
            return qe_invalid;

        if(s.keep)
        {
            memcpy(&zinit, &temp, sizeof(zinitdata));
            g_kept_more = g_read_more;
            link_animation_speed = (zinit.linkanimationstyle == las_zelda3slow) ? 2 : 1;
            q30_set_light_init(g_init_light[0], g_init_light[1], g_init_light[2], g_init_light[3], g_init_light[4], g_init_light[5]);
        q30_set_bunny_ltm(g_init_bunny_ltm);
        q30_set_sprite_flicker(g_init_flicker[0], g_init_flicker[1], g_init_flicker[2]);
        q30_init_subscr_speed = g_init_subscr_speed;
        memcpy(g_kept_ctr, g_init_ctr, sizeof(g_kept_ctr));
        memcpy(g_kept_mctr, g_init_mctr, sizeof(g_kept_mctr));
        q255_msg_advance_delay = g_init_msg_advance_delay;
        }

        return 0;
    }

    for(int i = 0; i < 256; ++i)
        temp.items[i] = (s.getc() != 0);

    if(v < 29)
    {
        temp.bombs = s.getc();
        temp.super_bombs = s.getc();
    }

    temp.hc = s.getc();
    temp.start_heart = s.igetw();
    temp.cont_heart = s.igetw();
    temp.hcp = s.getc();
    temp.hcp_per_hc = s.getc();

    if(v < 29)
        temp.max_bombs = s.getc();

    temp.keys = s.getc();
    temp.rupies = s.igetw();
    temp.triforce = s.getc();
    s.read(temp.map, 64);
    s.read(temp.compass, 64);
    s.read(temp.boss_key, 64);
    s.read(temp.misc, 16);
    temp.last_map = s.getc();
    temp.last_screen = s.getc();
    temp.max_magic = s.igetw();
    temp.magic = s.igetw();
    temp.bomb_ratio = s.getc();
    temp.msg_more_x = s.getc();
    temp.msg_more_y = s.getc();
    temp.subscreen = s.getc();
    temp.start_dmap = s.igetw();
    temp.linkanimationstyle = s.getc();

    if(v < 29)
    {
        temp.arrows = s.getc();
        temp.max_arrows = s.getc();
    }

    s.read(temp.level_keys, MAXLEVELS);

    temp.ss_grid_x = (int)s.igetw();
    temp.ss_grid_y = (int)s.igetw();
    temp.ss_grid_xofs = (int)s.igetw();
    temp.ss_grid_yofs = (int)s.igetw();
    temp.ss_grid_color = (int)s.igetw();
    temp.ss_bbox_1_color = (int)s.igetw();
    temp.ss_bbox_2_color = (int)s.igetw();
    temp.ss_flags = (int)s.igetw();
    temp.ss_grid_x = zc_max(temp.ss_grid_x, 1);
    temp.ss_grid_y = zc_max(temp.ss_grid_y, 1);

    temp.subscreen_style = s.getc();
    temp.usecustomsfx = s.getc();
    temp.max_rupees = s.igetw();
    temp.max_keys = s.igetw();
    temp.gravity = s.getc();    // replaced by the long from v26
    g_read_more.gravity = temp.gravity * 100L;
    temp.terminalv = s.igetw();
    temp.msg_speed = s.getc();
    temp.transition_type = s.getc();
    temp.jump_link_layer_threshold = s.getc();
    temp.msg_more_is_offset = s.getc();

    if(v >= 19)
    {
        temp.bombs = clamp_byte(g_read_more.ctr[2] = s.igetw());
        temp.super_bombs = clamp_byte(g_read_more.ctr[6] = s.igetw());
        temp.max_bombs = clamp_byte(g_read_more.mctr[2] = s.igetw());
        s.skip(2);  // max super bombs
        temp.arrows = clamp_byte(g_read_more.ctr[3] = s.igetw());
        temp.max_arrows = clamp_byte(g_read_more.mctr[3] = s.igetw());
    }
    else
    {
        g_read_more.ctr[2] = temp.bombs, g_read_more.mctr[2] = temp.max_bombs;
        g_read_more.ctr[6] = temp.super_bombs;
        g_read_more.ctr[3] = temp.arrows, g_read_more.mctr[3] = temp.max_arrows;
    }

    {
        // Link's walk step (upstream's zinit.heroStep, 150 before v20), kept beside zinit
        word step = v >= 20 ? s.igetw() : 150;

        if(s.keep && !s.failed)
            q30_set_init_hero_step(step);
    }
    if(v >= 21)
        g_init_subscr_speed = s.igetw();    // subscreen speed
    byte hp_per_heart = 16, magic_per_block = 32, hero_dmgmult = 2, ene_dmgmult = 4;   // (upstream's, before v22)

    if(v > 21)
    {
        hp_per_heart = s.getc();
        magic_per_block = s.getc();
        hero_dmgmult = s.getc();
        ene_dmgmult = s.getc();
    }
    if(v > 22)
    {
        // custom counters 7-31: 25 start values, then 25 max values
        for(int q = 7; q <= 31; ++q)
            g_init_ctr[q] = s.igetw();
        for(int q = 7; q <= 31; ++q)
            g_init_mctr[q] = s.igetw();
    }
    if(v > 23)
        read_init_light(s, 5);  // dither, light radius, transdark
    if(v > 24)
        g_init_light[5] = s.getc();     // darkness colour

    {
        // sideview swimming (upstream's defaults for the versions without them)
        long swim_grav = 5, ss_jump = 0;
        word ss_up = 150, ss_side = 100, ss_down = 75;

        if(v > 25)
        {
            g_read_more.gravity = s.igetl_s();
            temp.gravity = clamp_byte(g_read_more.gravity / 100);
            swim_grav = s.igetl_s();
        }

        if(v > 26)
        {
            ss_up = s.igetw();
            ss_side = s.igetw();
            ss_down = s.igetw();
        }
        if(v > 27)
            ss_jump = s.igetl_s();

        if(s.keep && !s.failed)
            q30_set_init_sideswim(ss_up, ss_side, ss_down, ss_jump, swim_grav);
    }
    if(v > 29)
        g_init_bunny_ltm = s.igetl_s();     // bunny LTM
    if(v > 30)
    {
        byte sw_style = s.getc();     // switchhook style, for enemies' "Switch w/ Player"

        if(s.keep && !s.failed)
            q30_set_init_switch_style(sw_style);
    }

    if(v > 31)
    {
        byte drain = s.getc();
        g_read_more.drain = drain;
        set_bit(temp.misc, idM_DOUBLEMAGIC, drain <= 1 ? 1 : 0);
    }
    else
        g_read_more.drain = get_bit(temp.misc, idM_DOUBLEMAGIC) ? 1 : 2;

    if(s.keep)
        q30_clear_generic_init();

    if(v > 32)      // the generic scripts: which run from the start, and what they start with
    {
        word numgenscript = s.igetw();
        if(numgenscript > 512)
            return qe_invalid;

        for(int q = 1; q < numgenscript && !s.failed; ++q)
        {
            byte flags = s.getc();
            if(!(flags & 2))
                continue;

            const word exit_state = s.igetw(), reload_state = s.igetw();
            long initd[8];

            for(int i = 0; i < 8; ++i)
                initd[i] = s.igetl_s();

            s.skip(4);              // a size the next count repeats
            const dword n = s.igetl();
            std::map<dword, long> data;

            if(n > s.left() / 4)
            {
                s.failed = true;
                break;
            }

            for(dword i = 0; i < n; ++i)
            {
                const long val = s.igetl_s();

                if(val || i == n - 1)       // (the last one gives the size)
                    data[i] = val;
            }

            const dword event_state = s.igetl();

            if(s.keep && !s.failed)
                q30_set_generic_init(q, (flags & 1) != 0, exit_state, reload_state, event_state, initd, &data);
        }
    }

    if(v > 33)
    {
        // the swim step's multiplier and divisor (upstream's hero_swim_mult, hero_swim_div)
        const byte mult = s.getc(), div = s.getc();

        if(s.keep && !s.failed)
            q30_set_init_swim_step(mult, div);
    }
    else if(s.keep)
        q30_set_init_swim_step(-1, -1);     // (from Link's swim speed, as upstream's herosprites reader)

    if(v > 34)
    {
        dword num_used = s.igetl();

        for(dword q = 0; q < num_used && !s.failed; ++q)
        {
            dword sz = s.igetl();
            if(sz)
            {
                // screen script data: a size, then the values, which upstream keeps as given
                // (the screen's size is the first one: upstream's resize(sz))
                dword n = s.igetl();
                if(n > s.left() / 4)
                {
                    s.failed = true;
                    break;
                }
                if(s.keep)
                    q30_set_screen_data_init((int)q, (long)sz, -1, 0);
                for(dword k = 0; k < n && !s.failed; ++k)
                {
                    long val = s.igetl_s();
                    if(s.keep)
                        q30_set_screen_data_init((int)q, (long)sz, (int)k, val);
                }
            }
        }
    }

    {
        const long shove = v > 35 ? s.igetl_s() : 65000;  // shove offset (Hero->ShoveOffset to start)
        if(s.keep && !s.failed)
            q30_init_shove = shove;
    }

    for(int i = 0; i < 5; ++i)  // sprite Z thresholds: none in these versions, upstream's defaults
        if(s.keep && !s.failed)
            q30_sprite_z_thresholds[i] = i < 3 ? (word)temp.jump_link_layer_threshold : 0xFFFF;

    if(s.failed)
        return qe_invalid;

    g_read_hp = hp_per_heart ? hp_per_heart : 16, g_read_hc = temp.hc, g_read_maxlife = temp.hc * g_read_hp;

    if(s.keep)
    {
        // this section keeps life in hearts: upstream multiplies them by its HP per heart
        const int hp = hp_per_heart ? hp_per_heart : 16;
        q255_set_hearts(hp_per_heart, magic_per_block, hero_dmgmult, ene_dmgmult);
        q255_init_life = temp.start_heart * hp;
        q255_init_maxlife = temp.hc * hp;
        memcpy(&zinit, &temp, sizeof(zinitdata));
        g_read_more.ctr[1] = temp.rupies, g_read_more.mctr[1] = temp.max_rupees;
        g_read_more.ctr[5] = temp.keys, g_read_more.mctr[5] = temp.max_keys;
        g_read_more.ctr[4] = temp.magic, g_read_more.mctr[4] = temp.max_magic;
        g_kept_more = g_read_more;
        link_animation_speed = (zinit.linkanimationstyle == las_zelda3slow) ? 2 : 1;
        q30_set_light_init(g_init_light[0], g_init_light[1], g_init_light[2], g_init_light[3], g_init_light[4], g_init_light[5]);
        q30_set_bunny_ltm(g_init_bunny_ltm);
        q30_set_sprite_flicker(g_init_flicker[0], g_init_flicker[1], g_init_flicker[2]);
        q30_init_subscr_speed = g_init_subscr_speed;
        memcpy(g_kept_ctr, g_init_ctr, sizeof(g_kept_ctr));
        memcpy(g_kept_mctr, g_init_mctr, sizeof(g_kept_mctr));
        q30_set_light_wave(0, 0);   // (these versions have no pulsing lights or camera follow settings)
        q255_region_mapping = 0;
        q30_set_viewport_follow(-1, false, 0, 0, 0, 0, 10000, 0, 30);
        q255_msg_advance_delay = g_init_msg_advance_delay;
    }

    return 0;
}

// ---- LINK ---------------------------------------------------------------------

// Tiles are words up to v5 and longs after that.
static int sprite_size(const Q255Section &s)
{
    return s.version >= 6 ? 6 : 4;
}

static void get_sprite(Q255Section &s, int *dst)
{
    int tile = s.version >= 6 ? (int)s.igetl() : (int)s.igetw();
    byte flip = s.getc();
    byte extend = s.getc();

    if(tile > 0)
        q255_note_tile("link", (unsigned long)tile);

    if(s.keep && !s.failed)
    {
        dst[spr_tile] = (tile < 0 || tile >= NEWMAXTILES) ? 0 : tile;
        dst[spr_flip] = flip > 3 ? 0 : (int)flip;
        dst[spr_extend] = extend > 2 ? 0 : (int)extend;
    }
}

static void get_sprites(Q255Section &s, int (*dst)[3], int count)
{
    for(int i = 0; i < count && !s.failed; ++i)
        get_sprite(s, dst[i]);
}

static void skip_sprites(Q255Section &s, int count)
{
    s.skip((size_t)count * sprite_size(s));
}

// The 2.55/3.0 hero sprites the player draws (upstream's drowningspr, drowning_lavaspr,
// fallingspr, liftingspr with its frame counts, liftingwalkspr and revslashspr), read with the
// rest of the set; link.cpp picks them through q255_hero_sprite.
static int g_hero_spr[Q255HS_MAX][4][3];
static int g_lift_frames[4];
static long g_hammer_swim_ofs[4];   // upstream's hammeroffsets: the hammer's y shift while sideview swimming

const int *q255_hero_sprite(int set, int dir)
{
    if(set < 0 || set >= Q255HS_MAX || dir < 0 || dir > 3)
        return NULL;

    return g_hero_spr[set][dir];
}

long q255_hero_hammer_swim_offset(int dir)
{
    return (dir < 0 || dir > 3) ? 0 : g_hammer_swim_ofs[dir];
}

int q255_hero_lift_frames(int dir)
{
    return (dir < 0 || dir > 3) ? 1 : zc_max(1, zc_min(255, g_lift_frames[dir]));
}

// v7+: 23 four-direction sets, the ones drawn here kept (lifting has a frame count after each).
static void get_newer_sets(Q255Section &s)
{
    static const signed char keep_as[23] =
    {
        -1, -1, -1, -1, -1, -1, -1, -1,     // frozen, frozen water, on fire, on fire water, digging, rod, cane, pushing
        Q255HS_LIFTING, Q255HS_LIFTWALK,
        -1, -1,                             // stunned, stunned water
        Q255HS_DROWN, Q255HS_LAVADROWN, Q255HS_FALLING,
        -1, -1, -1, -1, -1, -1, -1, -1      // shocked, shocked water, pull sword, reading, slash 180, slash Z4, dash, bonk
    };
    int dummy[3];

    for(int set = 0; set < 23 && !s.failed; ++set)
    {
        for(int d = 0; d < 4; ++d)
        {
            get_sprite(s, keep_as[set] >= 0 ? g_hero_spr[(int)keep_as[set]][d] : dummy);

            if(set == 8 && s.version > 15)
            {
                byte frames = s.getc();
                if(s.keep && !s.failed)
                    g_lift_frames[d] = frames;
            }
        }
    }
}

int q255_read_linksprites(Q255Section &s)
{
    if(s.version < 5 || s.version > 16)
        return Q255_NOT_HANDLED;

    const int v = s.version;

    if(s.keep)
    {
        zinit.link_swim_speed = 67; //default
        setuplinktiles(zinit.linkanimationstyle);
        memset(g_hero_spr, 0, sizeof(g_hero_spr));
        memset(g_lift_frames, 0, sizeof(g_lift_frames));
        memset(g_hammer_swim_ofs, 0, sizeof(g_hammer_swim_ofs));
    }

    get_sprites(s, walkspr, 4);
    get_sprites(s, stabspr, 4);
    get_sprites(s, slashspr, 4);
    get_sprites(s, floatspr, 4);
    get_sprites(s, swimspr, 4);
    get_sprites(s, divespr, 4);
    get_sprites(s, poundspr, 4);
    get_sprite(s, castingspr);

    for(int i = 0; i < 2; ++i)
    {
        get_sprites(s, holdspr[i], 2);
        if(v > 6)
            skip_sprites(s, 1); // sword hold
    }

    get_sprites(s, jumpspr, 4);
    get_sprites(s, chargespr, 4);

    byte swim_speed = s.getc();
    if(s.keep && !s.failed)
        zinit.link_swim_speed = swim_speed;

    if(v > 6)
    {
        get_newer_sets(s);
        skip_sprites(s, 3);             // 3 medallion sprites
    }
    else if(s.keep)
    {
        // as upstream: no newer sets, and drowning (on land or in lava) uses the diving sprites
        memcpy(g_hero_spr[Q255HS_DROWN], divespr, sizeof(divespr));
        memcpy(g_hero_spr[Q255HS_LAVADROWN], divespr, sizeof(divespr));
    }
    // sideview swimming (qr_SIDESWIM): upstream's sideswimspr, the slash, stab, pound and
    // charge sets, the hammer offsets, the holds (one-hand, two-hand, sword), casting and
    // sidedrowningspr; all zero where the section is older, as upstream
    if(v > 8)
        get_sprites(s, g_hero_spr[Q255HS_SIDESWIM], 4);
    if(v > 9)
    {
        get_sprites(s, g_hero_spr[Q255HS_SIDESWIMSLASH], 4);
        get_sprites(s, g_hero_spr[Q255HS_SIDESWIMSTAB], 4);
        get_sprites(s, g_hero_spr[Q255HS_SIDESWIMPOUND], 4);
        get_sprites(s, g_hero_spr[Q255HS_SIDESWIMCHARGE], 4);
    }
    if(v > 10)
    {
        for(int d = 0; d < 4; ++d)
        {
            long ofs = s.igetl_s();
            if(s.keep && !s.failed)
                g_hammer_swim_ofs[d] = ofs;
        }
    }
    if(v > 11)
        get_sprites(s, g_hero_spr[Q255HS_SIDESWIMHOLD], 3);
    if(v > 12)
        get_sprite(s, g_hero_spr[Q255HS_SIDESWIMCAST][0]);
    if(v > 13)
        get_sprites(s, g_hero_spr[Q255HS_SIDEDROWN], 4);
    if(v > 14)
    {
        for(int d = 0; d < 4; ++d)      // reverse slash
            get_sprite(s, g_hero_spr[Q255HS_REVSLASH][d]);
    }
    if(v > 7)
        s.skip(146);                    // Link defenses (wMax when the format was set)

    if(s.keep && getenv("ZC_Q30_TRACE"))   // diagnostics: the newer sprite sets as read
        for(int set = 0; set < Q255HS_MAX; ++set)
            al_trace("q255: hero sprite set %d (v%d): tiles %d %d %d %d, extend %d, lift frames %d, dive %d\n", set, v,
                     g_hero_spr[set][0][spr_tile], g_hero_spr[set][1][spr_tile], g_hero_spr[set][2][spr_tile],
                     g_hero_spr[set][3][spr_tile], g_hero_spr[set][0][spr_extend], g_lift_frames[0], divespr[0][spr_tile]);

    return s.failed ? qe_invalid : 0;
}

// ---- SUBS ---------------------------------------------------------------------
//
// qst.cpp also forces d3 on life meters when the old qr_24HC bit is set, but it
// clears that bit for rules version 8 and up, and every 2.55 quest is past that.

static bool sub_has_text(int type)
{
    return type == ssoTEXT || type == ssoTEXTBOX || type == ssoCURRENTITEMTEXT || type == ssoCURRENTITEMCLASSTEXT;
}

static void clear_sub_object(subscreen_object &o)
{
    if(sub_has_text(o.type) && o.dp1 != NULL)
        delete [] (char *)o.dp1;

    memset(&o, 0, sizeof(subscreen_object));
}

static void read_sub_object(Q255Section &s, subscreen_object &t)
{
    memset(&t, 0, sizeof(subscreen_object));

    t.type = s.getc();
    t.pos = s.getc();
    t.x = s.igetw();
    t.y = s.igetw();
    t.w = s.igetw();
    t.h = s.igetw();
    t.colortype1 = s.getc();
    t.color1 = s.igetw_s();
    t.colortype2 = s.getc();
    t.color2 = s.igetw_s();
    t.colortype3 = s.getc();
    t.color3 = s.igetw_s();
    t.d1 = (int)s.igetl_s();
    t.d2 = (int)s.igetl_s();
    t.d3 = (int)s.igetl_s();
    t.d4 = (int)s.igetl_s();
    t.d5 = (int)s.igetl_s();
    t.d6 = (int)s.igetl_s();
    t.d7 = (int)s.igetl_s();
    t.d8 = (int)s.igetl_s();
    t.d9 = (int)s.igetl_s();
    t.d10 = (int)s.igetl_s();
    t.speed = s.getc();
    t.delay = s.getc();
    t.frame = s.igetw();

    if(sub_has_text(t.type))
    {
        // A non-empty string is stored with its terminator, an empty one not at all.
        size_t n = s.igetw();
        if(n)
            ++n;

        if(s.keep && s.has(n))
        {
            char *text = new char[n + 1];
            s.read(text, n);
            text[n] = 0;
            t.dp1 = text;
        }
        else
            s.skip(n);
    }
    else
        s.skip(1);

    // v7 changed "always show" on magic gauges from 0 to -1; 2.53 still uses 0.
    if(s.version >= 7 && t.type == ssoMAGICGAUGE && t.d9 == -1)
        t.d9 = 0;

#ifdef ZC_PLAYER_BUILD
    // 2.55's subscreen fonts go past 2.53's (ssfAT800 22 to ssfLISA 65, upstream's to_real_font:
    // font id ssf + 5); upstream draws a font past those with the Zelda font. The player draws
    // them by font id (ss_font); 2.53 would pick a random font every frame. ZQuest keeps the
    // number as stored.
    switch(t.type)
    {
    case ssoTEXT: case ssoBSTIME: case ssoTIME: case ssoSSTIME: case ssoCOUNTER: case ssoCOUNTERS:
    case ssoMINIMAPTITLE: case ssoTEXTBOX: case ssoSELECTEDITEMNAME:
        if(t.d1 >= ssfMAX)
            t.d1 = t.d1 <= 65 ? Q30_SSF_FONTS + t.d1 + 5 : ssfZELDA;
        break;
    }
#endif
}

static void read_sub_group(Q255Section &s, int i)
{
    char name[64];
    s.read(name, 64);
    byte ss_type = s.getc();
    int numsub = s.igetw();

    subscreen_group &g = custom_subscreen[i];
    int j;

    // The format stops at this limit too: no file holds objects past it.
    for(j = 0; j < MAXSUBSCREENITEMS_253 && j < numsub && !s.failed; ++j)
    {
        if(s.keep)
            clear_sub_object(g.objects[j]);

        subscreen_object t;
        read_sub_object(s, t);

        if(s.keep && !s.failed)
            g.objects[j] = t;
    }

    if(!s.keep || s.failed)
        return;

    if(numsub > 0)
    {
        memcpy(g.name, name, 64);
        g.name[63] = 0;
        g.ss_type = ss_type;
    }

    for(j = numsub; j < MAXSUBSCREENITEMS; ++j)
        clear_sub_object(g.objects[j]);
}

// ---- SUBS, v8 and up: pages of widgets ------------------------------------------

// Widget types of the new format (widgNULL...), kept apart from 2.53's sso types.
enum
{
    WIDG_NULL, WIDG_FRAME, WIDG_TEXT, WIDG_LINE, WIDG_RECT,
    WIDG_TIME, WIDG_MMETER, WIDG_LMETER, WIDG_BTNITM, WIDG_COUNTER,
    WIDG_OLDCTR, WIDG_MMAPTITLE, WIDG_MMAP, WIDG_LMAP, WIDG_BGCOLOR,
    WIDG_ITEMSLOT, WIDG_MCGUFF_FRAME, WIDG_MCGUFF, WIDG_TILEBLOCK, WIDG_MINITILE,
    WIDG_SELECTOR, WIDG_LGAUGE, WIDG_MGAUGE, WIDG_TEXTBOX, WIDG_SELECTEDTEXT,
    WIDG_MISCGAUGE, WIDG_BTNCOUNTER, WIDG_COUNTERPERCBAR, WIDG_ITMCOOLDOWNGAUGE, WIDG_ITMCOOLDOWNTEXT,
    WIDG_MAX
};

static const dword WIDG_SELECTABLE = 0x01;      // SUBSCRFLAG_SELECTABLE
static const dword WIDG_SELOVERRIDE = 0x04;     // SUBSCRFLAG_SELOVERRIDE

struct SubColor255
{
    byte type;
    short color;
};

struct SubWidget255
{
    byte posflags;
    short x, y;
    word w, h;
    dword genflags, flags;
    int pos, pos_up, pos_down, pos_left, pos_right;
    bool disabled;
    byte pg_mode, pg_btns, pg_targ;     // its page change while selected
};

static void get_sub_color(Q255Section &s, SubColor255 &c)
{
    c.type = s.getc();
    c.color = s.igetw_s();
}

static void get_sub_colors(Q255Section &s, SubColor255 *c, int count)
{
    for(int i = 0; i < count; ++i)
        get_sub_color(s, c[i]);
}

// 2.53 picks a random colour for special values it doesn't know.
static void put_sub_color(byte &type, short &color, const SubColor255 &c)
{
    type = c.type;
    color = c.color;

    if(c.type != ssctMISC)
        return;

    if(c.color == ssctMSGTEXT)
        color = ssctTEXT;
    else if(c.color < 0 || c.color > ssctMSGTEXT)
    {
        // transparent and "default", which upstream also draws as transparent
        type = ssctSYSTEM;
        color = -1;
    }
}

static void put_sub_colors(subscreen_object &t, const SubColor255 *c)
{
    put_sub_color(t.colortype1, t.color1, c[0]);
    put_sub_color(t.colortype2, t.color2, c[1]);
    put_sub_color(t.colortype3, t.color3, c[2]);
}

static void put_sub_cset(subscreen_object &t, const SubColor255 &c)
{
    t.colortype1 = c.type;
    t.color1 = c.color;
}

// q255_widget_object: converting a widget as the player draws it, for ZQuest's subscreen layout
// editor, which draws it the same way (fonts past 2.53's, counters past 32, items past 255, newer
// minimap titles and item slots, disabled widgets). The player always converts that way.
static bool g_widget_draw = false;

#ifdef ZC_PLAYER_BUILD
static inline bool player_widgets()
{
    return true;
}
#else
static inline bool player_widgets()
{
    return g_widget_draw;
}
#endif

// Upstream stores its font ids; 2.53 wants its own ssf numbers.
static int sub_font(long font)
{
    switch(font)
    {
    case 0:
        return ssfZELDA;
    case 1:
        return ssfZ3;
    case 2:
        return ssfZ3SMALL;
    case 8:
        return ssfZTIME;
    case 9:
        return ssfSMALL;
    case 11:
        return ssfSMALLPROP;
    case 12:
        return ssfSS1;
    case 13:
        return ssfSS2;
    case 14:
        return ssfSS3;
    case 15:
        return ssfSS4;
    case 16:
        return ssfGBLA;
    case 17:
        return ssfGORON;
    case 18:
        return ssfZORAN;
    case 19:
        return ssfHYLIAN1;
    case 20:
        return ssfHYLIAN2;
    case 21:
        return ssfHYLIAN3;
    case 22:
        return ssfHYLIAN4;
    case 23:
        return ssfGBORACLE;
    case 24:
        return ssfGBORACLEP;
    case 25:
        return ssfDSPHANTOM;
    case 26:
        return ssfDSPHANTOMP;
    case 71:
        return ssfPROP;
    }

    // The player draws every other font upstream has (ss_font); ZQuest keeps the default, except
    // where its subscreen layout editor draws a widget as the player does.
    if((!q255_keep_for_editor || g_widget_draw) && font >= 0 && font < Q30_FONT_COUNT)
        return Q30_SSF_FONTS + (int)font;

    return ssfZELDA;
}

// A counter of the new format as 2.53's ssc number, or -1 if 2.53 can't show it.
static int sub_counter(long ctr)
{
    switch(ctr)
    {
    case 1:
        return sscRUPEES;
    case 2:
        return sscBOMBS;
    case 3:
        return sscARROWS;
    case 5:     // the plain key counter
        return sscGENKEYNOMAGIC;
    case 6:
        return sscSBOMBS;
    case -9:
        return sscGENKEYMAGIC;
    case -8:
        return sscGENKEYNOMAGIC;
    case -7:
        return sscLEVKEYMAGIC;
    case -6:
        return sscLEVKEYNOMAGIC;
    case -5:
        return sscANYKEYMAGIC;
    case -4:
        return sscANYKEYNOMAGIC;
    }

    // crCUSTOM1 to crCUSTOM25
    if(ctr >= 7 && ctr <= 31)
        return sscSCRIPT1 + (int)(ctr - 7);

    // the player's counter() shows any other counter as Q30_SSC_COUNTER + its number: life (0),
    // magic (4) and counters 32-106 (upstream's crCUSTOM26 and up)
    if(player_widgets() && (ctr == 0 || ctr == 4 || (ctr >= 32 && ctr < Q30_MAX_COUNTERS)))
        return Q30_SSC_COUNTER + (int)ctr;

    return -1;
}


static int sub_tile(long tile)
{
    if(tile > 0)
        q255_note_tile("subscreen", (unsigned long)tile);

    return (tile < 0 || tile >= NEWMAXTILES) ? 0 : (int)tile;
}

// A tile number and corner packed as tile * 4 + corner.
static int sub_minitile(long tilecrn)
{
    if(tilecrn < 0)
        return 0;

    return (sub_tile(tilecrn >> 2) << 2) | (int)(tilecrn & 3);
}

// 2.53 has no way to say "no item": item 0 is what its own default objects use. (The player
// keeps a newer quest's items past 255 too; ZQuest's subscreen writer holds 2.53's.)
static int sub_item(long item)
{
    const long items = player_widgets() ? Q30_MAXITEMS : MAXITEMS;
    return (item < 0 || item >= items) ? 0 : (int)item;
}

// SubscrTransition::read
static void read_sub_transition(Q255Section &s, Q30SubTrans *t)
{
    Q30SubTrans tr;
    memset(&tr, 0, sizeof(tr));
    tr.type = s.getc();
    tr.sfx = s.version < 17 ? s.getc() : s.igetw();
    tr.flags = s.igetw();
    byte args = s.getc();

    for(int q = 0; q < args && !s.failed; ++q)
    {
        if(q < 4)
            tr.arg[q] = s.igetl_s();
        else
            walk_items(s, 1, 4);
    }

    if(t)
        *t = tr;
}

static void skip_sub_transition(Q255Section &s)
{
    read_sub_transition(s, NULL);
}

static Q30SubTrans g_sub_widget_trans;     // the widget being read's page button transition

// SubscrSelectorInfo::read
static void skip_selector_info(Q255Section &s)
{
    s.skip(8);
    byte n = s.getc();
    walk_items(s, n, 12);
}

#ifdef ZC_PLAYER_BUILD
// The same, kept (the player draws the selector with it): x, y, w, h, then the tile infos (the
// A and B selectors'; any past those two are read and dropped, as upstream does).
static void read_selector_info(Q255Section &s, Q30SubSel &sel)
{
    memset(&sel, 0, sizeof(sel));
    sel.x = s.igetw_s();
    sel.y = s.igetw_s();
    sel.w = s.igetw_s();
    sel.h = s.igetw_s();
    byte n = s.getc();

    for(int q = 0; q < n && !s.failed; ++q)
    {
        const int sw = s.igetw(), sh = s.igetw();
        const long tile = s.igetl_s();
        const int cset = s.getc(), frames = s.getc(), speed = s.getc(), delay = s.getc();

        if(q < 2)
        {
            sel.t[q].sw = sw;
            sel.t[q].sh = sh;
            sel.t[q].tile = tile;
            sel.t[q].cset = cset;
            sel.t[q].frames = frames;
            sel.t[q].speed = speed;
            sel.t[q].delay = delay;
        }
    }
}

static Q30SubSel g_sub_sel;     // the last widget's selector override (SUBSCRFLAG_SELOVERRIDE)
static word g_sub_script;       // and its generic script, the buttons that run it and its InitD
static byte g_sub_script_btns;
static long g_sub_script_initd[8];
static long g_sub_script_inst;      // (q30_inst_over.h)
static int g_sub_maxdigits = -1;    // the last counter widget's max digits
#ifdef ZC_PLAYER_BUILD
static Q30SubTy g_sub_ty;           // the last widget's type values (SUBWIDGTY_ registers)
static void ty_color(int which, const SubColor255 &c)
{
    g_sub_ty.ctype[which] = c.type;
    g_sub_ty.color[which] = c.color;
}
#define SUB_TY(stmt) do { stmt; } while(0)
#endif
#endif
#ifndef ZC_PLAYER_BUILD
#define SUB_TY(stmt) do { } while(0)
#endif

// What scripts can ask of each widget (q30_scripts_subscr.h): the last one's base and label.
static SubWidget255 g_sub_last;
static std::string g_sub_label;
static int g_sub_list = -1;
static Q30SubCond g_sub_cond;       // the last widget's display conditions
static std::string g_sub_seltext;   // and its selected text override

// SubscrWidget::read, everything after the widget type
static void read_widget_base(Q255Section &s, SubWidget255 &b)
{
    const int v = s.version;

    memset(&b, 0, sizeof(SubWidget255));

    s.skip(1);      // 'type', the sso type it was converted from, if any
    b.posflags = s.getc();
    b.x = s.igetw_s();
    b.y = s.igetw_s();
    b.w = s.igetw();
    b.h = s.igetw();
    b.genflags = s.igetl();
    b.flags = s.igetl();

    g_sub_label.clear();
    if(v >= 9)
        g_sub_label = s.getwstr();    // label
    if(v >= 11)
        s.skip(1);      // compat flags

    if(b.genflags & WIDG_SELECTABLE)
    {
        b.pos = (int)s.igetl_s();
        b.pos_up = (int)s.igetl_s();
        b.pos_down = (int)s.igetl_s();
        b.pos_left = (int)s.igetl_s();
        b.pos_right = (int)s.igetl_s();
        g_sub_seltext = s.getwstr();    // selected text override

        if(b.genflags & WIDG_SELOVERRIDE)
        {
#ifdef ZC_PLAYER_BUILD
            read_selector_info(s, g_sub_sel);
#else
            skip_selector_info(s);
#endif
        }

#ifdef ZC_PLAYER_BUILD
        // the generic script a press on it runs (upstream generic_scrconfig, gen_script_btns)
        g_sub_script = 0;
        g_sub_script_btns = 0;
        g_sub_script_inst = 0;
        memset(g_sub_script_initd, 0, sizeof(g_sub_script_initd));
#endif
        if(v >= 21)
        {
#ifdef ZC_PLAYER_BUILD
            g_sub_script_btns = s.getc();   // script buttons
            g_sub_script = s.igetw();       // p_getvar(script_config)
            word n = s.igetw();
            for(int q = 0; q < n && !s.failed; ++q)
            {
                long a = s.igetl_s();
                if(q < 8)
                    g_sub_script_initd[q] = a;
            }
            g_sub_script_inst = q30_read_inst(s);
#else
            s.skip(1);  // script buttons
            skip_script_config(s);
#endif
        }
        else
        {
            word script = s.igetw();
            if(script)
            {
#ifdef ZC_PLAYER_BUILD
                g_sub_script = script;
                g_sub_script_btns = s.getc();
                for(int q = 0; q < 8; ++q)
                    g_sub_script_initd[q] = s.igetl_s();
#else
                s.skip(1);
                s.skip(8 * 4);
#endif
            }
        }

        b.pg_mode = s.getc();
        if(b.pg_mode)
        {
            b.pg_btns = s.getc();
            b.pg_targ = s.getc();
            read_sub_transition(s, &g_sub_widget_trans);
        }
    }

    if(!(b.genflags & WIDG_SELECTABLE))
        g_sub_seltext.clear();

    Q30SubCond &c = g_sub_cond;
    c = Q30SubCond();
    c.genflags = b.genflags;
    c.counter = -1;
    c.litem_level = -1;
    c.lstate_level = -1;

    if(v >= 14)
    {
        word count = s.igetw();
        read_items(s, count, v < 18 ? 1 : 2, c.owned);      // required items
        count = s.igetw();
        read_items(s, count, v < 18 ? 1 : 2, c.unowned);    // forbidden items
        c.counter = (short)s.igetw();
        c.counter_val = s.igetw();
        c.counter_cond = s.getc();
        c.litems = v >= 15 ? s.igetw() : s.getc();
        c.litem_level = (short)s.igetw();
        b.disabled = s.getc() != 0;

        if(v >= 16)
        {
            byte floors = s.getc();
            read_items(s, floors, 1, c.floors);
            word levels = s.igetw();
            read_items(s, levels, 2, c.levels);
            word dmaps = s.igetw();
            read_items(s, dmaps, 2, c.dmaps);
            word maps = s.igetw();
            read_items(s, maps, 2, c.maps);
            byte screens = s.getc();
            read_items(s, screens, 1, c.screens);
            c.scrstate_map = s.igetw();
            c.scrstate_scr = (short)s.igetw();
            c.scrstate = s.igetl();
            c.exstate = s.igetl();
            c.lvlstate = s.igetl();
            c.lstate_level = (short)s.igetw();
        }
    }

    g_sub_last = b;
}

// SW_GaugePiece::read
static void read_gauge(Q255Section &s, const SubWidget255 &b, subscreen_object &t)
{
    long tiles[4];
    byte csets[4];

    for(int i = 0; i < 4; ++i)
    {
        tiles[i] = s.igetl_s();
        csets[i] = s.getc();
    }

    word frames = s.igetw();
    word speed = 0, delay = 0;
    bool still = frames <= 1;
    bool no_anim = still || !(b.flags & 0xC0);                          // ANIM_UNDER, ANIM_OVER
    bool no_speed = still || (!no_anim && frames <= 2 && (b.flags & 0x200));    // ANIM_SKIP
    bool no_inf = !(b.flags & 0xC00);                                   // INFITM_REQ, INFITM_BAN

    if(!no_speed)
    {
        speed = s.igetw();
        delay = s.igetw();
    }

    word container = s.igetw();
    byte unit_per_frame = s.getc();
    byte wid = s.getc();
    byte hei = s.getc();
    byte hspace = 0, vspace = 0;
    short grid_xoff = 0, grid_yoff = 0;
    word anim_val = 0;

    if(wid || hei)
    {
        hspace = s.getc();
        vspace = s.getc();
        grid_xoff = (short)s.igetw();
        grid_yoff = (short)s.igetw();
    }
    if(!no_anim)
        anim_val = s.igetw();
    long inf_item = -1;
    if(!no_inf)
        inf_item = s.version < 18 ? (long)s.igetw_s() : s.igetl_s();   // infinite item

    SUB_TY(g_sub_ty.frames = frames; g_sub_ty.speed = no_speed ? 1 : speed; g_sub_ty.delay = delay;
           g_sub_ty.container = container; g_sub_ty.units = unit_per_frame; g_sub_ty.gauge_wid = wid;
           g_sub_ty.gauge_hei = hei; g_sub_ty.hspace = (signed char)hspace; g_sub_ty.vspace = (signed char)vspace;
           g_sub_ty.grid_x = grid_xoff; g_sub_ty.grid_y = grid_yoff; g_sub_ty.anim_val = anim_val;
           g_sub_ty.inf_item = inf_item);
    (void)inf_item;

    t.d1 = container;
    t.d2 = sub_minitile(tiles[0]);
    t.d3 = sub_minitile(tiles[1]);
    t.d4 = sub_minitile(tiles[2]);
    t.d5 = sub_minitile(tiles[3]);
    t.colortype1 = csets[0];
    t.color1 = csets[1];
    t.colortype2 = csets[2];
    t.color2 = csets[3];
    t.d6 = frames;
    t.d7 = speed;
    t.d8 = delay;
    t.d10 = (int)(b.flags & 0x1F);  // MOD1-4, UNQLAST: the same bits as 2.53's d10

    // Upstream's gauge piece (SW_GaugePiece::draw) beyond 2.53's: a grid of containers, full
    // tiles, units per frame, animation and the new tile layout. subscr.cpp draws an object with
    // SSO_GAUGE_NEWER set that way; the grid and the rest go in fields gauges don't use.
#ifdef ZC_PLAYER_BUILD
    // Player only: ZQuest keeps 2.53's gauge fields, which its SUBS writer encodes.
    extern bool q255_old_gauge_layout();
    t.d10 = (int)(b.flags & 0xF3FF) | SSO_GAUGE_NEWER | (q255_old_gauge_layout() ? 0 : SSO_GAUGE_NEWLAYOUT) |
            ((int)unit_per_frame << 24);
    t.frames = wid;
    t.speed = hei;
    t.delay = hspace;
    t.colortype3 = vspace;
    t.color3 = grid_xoff;
    t.frame = (word)grid_yoff;
    t.d9 = (int)anim_val << 16;     // the magic gauge's "show" goes in the low half
#else
    (void)unit_per_frame; (void)hspace; (void)vspace; (void)grid_xoff; (void)grid_yoff; (void)anim_val;
#endif

    static const bool sublog = getenv("ZC_Q30_SUBLOG") != NULL;     // diagnostics only
    if(sublog && s.keep)
        al_trace("q30 gauge at %d,%d: tiles %ld %ld %ld %ld frames %d container %d upf %d grid %dx%d space %d,%d offs %d,%d flags 0x%lx\n", b.x, b.y,
                 tiles[0], tiles[1], tiles[2], tiles[3], (int)frames, (int)container, (int)unit_per_frame, (int)wid, (int)hei, (int)hspace, (int)vspace,
                 (int)grid_xoff, (int)grid_yoff, (unsigned long)b.flags);
}

// Font, alignment and shadow style, which most text widgets start with.
static void read_text_style(Q255Section &s, subscreen_object &t, bool has_align = true)
{
    t.d1 = sub_font(s.igetl_s());
    t.d2 = has_align ? s.getc() : 0;
    t.d3 = s.getc();
}

#ifdef ZC_PLAYER_BUILD
// The items of the item cooldown gauges and texts (upstream's item class, item and button), for
// subscr.cpp's drawing (q30_cooldown_widget); the list starts again with each quest's subscreens.
struct CooldownWidget { long iclass, iid; int btn; };
static std::vector<CooldownWidget> g_cooldown_widgets;

static int cooldown_widget_add(long iclass, long iid, int btn)
{
    if(g_cooldown_widgets.size() >= 0xFFFE)
        return -1;

    CooldownWidget w = { iclass, iid, btn };
    g_cooldown_widgets.push_back(w);
    return (int)g_cooldown_widgets.size() - 1;
}

bool q30_cooldown_widget(int k, long *iclass, long *iid, int *btn)
{
    if(k < 0 || k >= (int)g_cooldown_widgets.size())
        return false;

    *iclass = g_cooldown_widgets[k].iclass;
    *iid = g_cooldown_widgets[k].iid;
    *btn = g_cooldown_widgets[k].btn;
    return true;
}

// A script made one (subscreenpage->CreateWidget): its number, -1 when there's no room.
int q30_new_cooldown_widget(long iclass, long iid, int btn)
{
    return cooldown_widget_add(iclass, iid, btn);
}

// A script set one's item class, item or button (q30_scripts_subscr.h).
void q30_set_cooldown_widget(int k, int iclass, int iid, int btn)
{
    if(k < 0 || k >= (int)g_cooldown_widgets.size())
        return;

    CooldownWidget w = { iclass, iid, btn };
    g_cooldown_widgets[k] = w;
}
#endif

// Reads one widget (after its type byte) and fills t with the 2.53 equivalent.
// Returns false when there isn't one.
static bool read_widget(Q255Section &s, byte ty, subscreen_object &t, std::string &text)
{
    if(ty >= WIDG_MAX)
    {
        s.failed = true;
        return false;
    }

    SubWidget255 b;
    read_widget_base(s, b);

    memset(&t, 0, sizeof(subscreen_object));
    t.pos = b.posflags & (sspUP | sspDOWN | sspSCROLLING);
    t.x = (word)b.x;
    t.y = (word)b.y;
    t.w = b.w;
    t.h = b.h;

    const int f1 = (b.flags & 1) ? 1 : 0;
    const int f2 = (b.flags & 2) ? 1 : 0;
    const int f4 = (b.flags & 4) ? 1 : 0;

    SubColor255 c[3];
    bool convert = true;

    switch(ty)
    {
    case WIDG_NULL:
        convert = false;
        break;

    case WIDG_FRAME:
    {
        t.type = sso2X2FRAME;
        t.d1 = sub_tile(s.igetl_s());
        get_sub_color(s, c[0]);
        put_sub_cset(t, c[0]);
        t.d3 = f2;  // overlay
        t.d4 = f1;  // transparent
        break;
    }

    case WIDG_TEXT:
        t.type = ssoTEXT;
        read_text_style(s, t);
        text = s.getwstr();
        get_sub_colors(s, c, 3);
        put_sub_colors(t, c);
        break;

    case WIDG_LINE:
        t.type = ssoLINE;
        get_sub_color(s, c[0]);
        put_sub_color(t.colortype1, t.color1, c[0]);
        t.d4 = f1;
        break;

    case WIDG_RECT:
        t.type = ssoRECT;
        get_sub_color(s, c[0]); // fill
        get_sub_color(s, c[1]); // outline
        put_sub_color(t.colortype1, t.color1, c[1]);
        put_sub_color(t.colortype2, t.color2, c[0]);
        t.d1 = f2;  // filled
        t.d2 = f1;  // transparent
        break;

    case WIDG_TIME:
        // Upstream only draws time when the subscreen asks for it, like ssoSSTIME; 2.53's
        // other time object for the alternate format ignores that.
        t.type = f1 ? ssoBSTIME : ssoSSTIME;
        read_text_style(s, t);
        get_sub_colors(s, c, 3);
        put_sub_colors(t, c);
        break;

    case WIDG_MMETER:
        t.type = ssoMAGICMETER;
        break;

    case WIDG_LMETER:
    {
        byte rows = s.getc();
        t.type = ssoLIFEMETER;
        t.d2 = f1;  // bottom-up
        t.d3 = rows >= 3 ? 1 : 0;
        break;
    }

    case WIDG_BTNITM:
    {
        byte btn = s.getc();
        SUB_TY(g_sub_ty.btn = btn);
        t.type = ssoBUTTONITEM;
        t.d1 = btn;
        t.d2 = f1;  // transparent
        convert = btn <= 3;
        break;
    }

    case WIDG_COUNTER:
    {
        t.type = ssoCOUNTER;
        read_text_style(s, t);
        get_sub_colors(s, c, 3);
        put_sub_colors(t, c);

        long ctrs[3];
        ctrs[0] = s.igetl_s();
        ctrs[1] = s.igetl_s();
        ctrs[2] = s.igetl_s();
        SUB_TY(g_sub_ty.ctrs[0] = (int)ctrs[0]; g_sub_ty.ctrs[1] = (int)ctrs[1]; g_sub_ty.ctrs[2] = (int)ctrs[2]);
        t.d4 = s.getc();    // min digits
#ifdef ZC_PLAYER_BUILD
        g_sub_maxdigits = s.getc();     // max digits (for the selector's box)
#else
        s.skip(1);          // max digits
#endif
        const long infitm = s.igetl_s();
        t.d10 = sub_item(infitm);
        t.d5 = s.getc();    // infinite character
        t.d6 = f1 | (f2 << 1);
        SUB_TY(g_sub_ty.mindig = t.d4; g_sub_ty.maxdig = g_sub_maxdigits; g_sub_ty.infitm = infitm; g_sub_ty.infchar = t.d5);

        if(s.version >= 12)
        {
            // the "full" colours, kept for the player's drawing (subscr.h SSO_COUNTER_FULLCOLORS);
            // ZQuest's own view keeps the widget as it is
            SubColor255 c2[3];
            get_sub_colors(s, c2, 3);
            SUB_TY(ty_color(Q30SubTy::C_TXT2, c2[0]); ty_color(Q30SubTy::C_SHD2, c2[1]); ty_color(Q30SubTy::C_BG2, c2[2]));

            if(player_widgets())
            {
                subscreen_object f;
                memset(&f, 0, sizeof(f));
                put_sub_colors(f, c2);
                t.frames = f.colortype1;
                t.speed = f.colortype2;
                t.delay = f.colortype3;
                t.frame = (word)f.color1;
                t.d6 |= SSO_COUNTER_FULLCOLORS | (int)((unsigned)(word)f.color2 << 16);
                t.d5 = (t.d5 & 0xFF) | (int)((unsigned)(word)f.color3 << 16);
            }
        }

        // Only the first one drives the number in 2.53, so a showable one goes first.
        int shown[3] = { -1, -1, -1 };
        int n = 0;

        for(int i = 0; i < 3; ++i)
        {
            int ssc = sub_counter(ctrs[i]);
            if(ssc >= 0)
                shown[n++] = ssc;
        }

        // A counter of no counter that shows zeros draws its "0" in upstream (SW_Counter::draw:
        // the value is 0, and only one without "Show Zero" draws nothing); 2.53's counter draws
        // the same for a type it doesn't know. As the player draws it (ZQuest's own view keeps
        // the widget as it is).
        convert = n > 0 || (player_widgets() && f1);
        t.d7 = shown[0];
        t.d8 = shown[1];
        t.d9 = shown[2];
        break;
    }

    case WIDG_OLDCTR:
        t.type = ssoCOUNTERS;
        read_text_style(s, t, false);
        get_sub_colors(s, c, 3);
        put_sub_colors(t, c);
        t.d4 = s.getc();    // digits
        {
            const long infitm = s.igetl_s();
            t.d10 = sub_item(infitm);
            SUB_TY(g_sub_ty.infitm = infitm);
        }
        t.d5 = s.getc();    // infinite character
        t.d2 = f1;          // show X
        SUB_TY(g_sub_ty.mindig = t.d4; g_sub_ty.infchar = t.d5);
        break;

    case WIDG_BTNCOUNTER:
        read_text_style(s, t);
        get_sub_colors(s, c, 3);
#ifdef ZC_PLAYER_BUILD
        g_sub_ty.mindig = s.getc();
        g_sub_ty.maxdig = s.getc();
        g_sub_ty.infchar = s.getc();
        g_sub_ty.btn = s.getc();
        g_sub_ty.costind = s.getc();
        {
            SubColor255 c2[3] = { c[0], c[1], c[2] };   // upstream copies the first ones before 12
            if(s.version >= 12)
                get_sub_colors(s, c2, 3);
            ty_color(Q30SubTy::C_TXT2, c2[0]);
            ty_color(Q30SubTy::C_SHD2, c2[1]);
            ty_color(Q30SubTy::C_BG2, c2[2]);

            // Player only: upstream's SW_BtnCounter, drawn as a counter object with SSO_COUNTER_BTN
            // (subscr.h): the button in d7, the cost in d8, its "full" colours as a counter's
            t.type = ssoCOUNTER;
            put_sub_colors(t, c);
            t.d4 = g_sub_ty.mindig;
            t.d5 = g_sub_ty.infchar;
            t.d6 = f1 | SSO_COUNTER_BTN | (f2 ? SSO_COUNTER_BTN_KEEP : 0);
            t.d7 = g_sub_ty.btn;
            t.d8 = g_sub_ty.costind;
            t.d9 = -1;

            subscreen_object f;
            memset(&f, 0, sizeof(f));
            put_sub_colors(f, c2);
            t.frames = f.colortype1;
            t.speed = f.colortype2;
            t.delay = f.colortype3;
            t.frame = (word)f.color1;
            t.d6 |= SSO_COUNTER_FULLCOLORS | (int)((unsigned)(word)f.color2 << 16);
            t.d5 = (t.d5 & 0xFF) | (int)((unsigned)(word)f.color3 << 16);
        }
        convert = t.d7 <= 3;
        break;
#else
        s.skip(1 + 1 + 1 + 1 + 1);  // digits, infinite character, button, cost index
        if(s.version >= 12)
            s.skip(3 * 3);          // second colours
        convert = false;
        break;
#endif

    case WIDG_MMAPTITLE:
        t.type = ssoMINIMAPTITLE;
        read_text_style(s, t);
        get_sub_colors(s, c, 3);
        put_sub_colors(t, c);
        t.d4 = f1;          // needs the map

        if(player_widgets())
        {
            // upstream's own drawing (subscr.cpp): d5 marks a newer quest's title, d6 its one line
            // (2) and word wrap (1) flags, d7 the tab size. Not in ZQuest's own view: its
            // subscreen writer turns these objects back into widgets and holds no such values.
            t.d5 = 1;
            t.d6 = (f2 ? 2 : 0) | (f4 ? 1 : 0);
            t.d7 = s.version >= 10 ? s.getc() : 4;
        }
        else if(s.version >= 10)
            s.skip(1);      // tab size

        break;

    case WIDG_MMAP:
        t.type = ssoMINIMAP;
#ifdef ZC_PLAYER_BUILD
        if(s.version >= 13)
            g_sub_ty.litems = s.version >= 15 ? s.igetw() : s.getc();  // compass level items
        get_sub_colors(s, c, 3);
        put_sub_colors(t, c);
        ty_color(Q30SubTy::C_PLR, c[0]);
        ty_color(Q30SubTy::C_CMPBLNK, c[1]);
        ty_color(Q30SubTy::C_CMPOFF, c[2]);
        {
            // upstream's defaults (new_subscr.h): no visited colour ({ssctSYSTEM, -1}), unvisited
            // and background colours "default" ({ssctMISC, ssctDEFAULT}); subscr.cpp draws them
            SubColor255 c2[3];
            c2[0].type = ssctSYSTEM;
            c2[0].color = -1;
            c2[1].type = c2[2].type = ssctMISC;
            c2[1].color = c2[2].color = ssctMSGTEXT + 2;
            if(s.version >= 19)
                get_sub_color(s, c2[0]);        // visited room colour
            if(s.version >= 20)
                get_sub_colors(s, c2 + 1, 2);   // unvisited room and background colours
            ty_color(Q30SubTy::C_VIS, c2[0]);
            ty_color(Q30SubTy::C_UNVIS, c2[1]);
            ty_color(Q30SubTy::C_RBG, c2[2]);
        }
#else
        if(s.version >= 13)
            s.skip(s.version >= 15 ? 2 : 1);    // compass level items
        get_sub_colors(s, c, 3);
        put_sub_colors(t, c);
        if(s.version >= 19)
            s.skip(3);      // visited room colour
        if(s.version >= 20)
            s.skip(3 * 2);  // unvisited room and background colours
#endif
        t.d1 = f1;
        t.d2 = f2;
        t.d3 = f4;
        break;

    case WIDG_LMAP:
        t.type = ssoLARGEMAP;
        get_sub_colors(s, c, 2);
        put_sub_color(t.colortype1, t.color1, c[0]);
        put_sub_color(t.colortype2, t.color2, c[1]);
        SUB_TY(ty_color(Q30SubTy::C_ROOM, c[0]); ty_color(Q30SubTy::C_PLR, c[1]));
        t.d1 = f1;
        t.d2 = f2;  // rooms
        t.d3 = f4;  // Link
        t.d10 = (b.flags & 8) ? 1 : 0;
        break;

    case WIDG_BGCOLOR:
        t.type = ssoCLEAR;
        get_sub_color(s, c[0]);
        put_sub_color(t.colortype1, t.color1, c[0]);
        break;

    case WIDG_ITEMSLOT:
    {
        long iclass = s.igetl_s();
        long iid = s.igetl_s();
        SUB_TY(g_sub_ty.iclass = iclass; g_sub_ty.iid = iid);
        bool selectable = (b.genflags & WIDG_SELECTABLE) != 0;

        t.type = ssoCURRENTITEM;
        t.d1 = (iclass < 0 || iclass >= itype_max) ? (int)itype_misc : (int)iclass;
        t.d2 = f1 ? 0 : 1;  // invisible
        t.d3 = selectable ? b.pos : -1;
        t.d4 = selectable ? b.pos_up : -1;
        t.d5 = selectable ? b.pos_down : -1;
        t.d6 = selectable ? b.pos_left : -1;
        t.d7 = selectable ? b.pos_right : -1;
        if(player_widgets())
        {
            // the player: any item of the quest (256 and up too), and in d9 whether the slot
            // ignores the special displays (upstream's SUBSCR_CURITM_IGNR_SP_DISPLAY) for
            // q30_subscreen_item
            t.d8 = (iid >= 0 && iid < Q30_MAXITEMS) ? (int)iid + 1 : 0;
            t.d9 = (b.flags & 8) ? 1 : 0;
        }
        else
            t.d8 = (iid >= 0 && iid < MAXITEMS) ? (int)iid + 1 : 0;

        // a class 2.53 has no family for (bottles, lanterns...): kept + 1 for q30_subscreen_item,
        // which picks the item the way upstream does; 2.53 never reads d10 of this object
        t.d10 = (iclass >= itype_max) ? (int)iclass + 1 : 0;
        break;
    }

    case WIDG_MCGUFF_FRAME:
    {
        long frame_tile = s.igetl_s();
        long piece_tile = s.igetl_s();
        byte frame_cset = s.getc();
        byte piece_cset = s.getc();
        get_sub_colors(s, c, 2);
        SUB_TY(g_sub_ty.frame_tile = frame_tile; g_sub_ty.piece_tile = piece_tile; g_sub_ty.frame_cset = frame_cset;
               g_sub_ty.piece_cset = piece_cset);

        t.type = ssoTRIFRAME;
        t.d1 = sub_tile(frame_tile);
        t.d2 = frame_cset;
        t.d3 = sub_tile(piece_tile);
        t.d4 = piece_cset;
        t.d5 = f1;
        t.d6 = f2;
        t.d7 = f4;
        put_sub_color(t.colortype1, t.color1, c[0]);
        put_sub_color(t.colortype2, t.color2, c[1]);
        break;
    }

    case WIDG_MCGUFF:
    {
        long tile = s.igetl_s();
        long number = s.igetl_s();
        byte flip = s.getc();
        get_sub_color(s, c[0]);
        SUB_TY(g_sub_ty.number = (int)number);

        t.type = ssoTRIFORCE;
        t.d1 = sub_tile(tile);
        t.d2 = flip;
        t.d3 = f1;  // overlay
        t.d4 = f2;  // transparent
        t.d5 = (int)number;
        put_sub_cset(t, c[0]);
        break;
    }

    case WIDG_TILEBLOCK:
    {
        long tile = s.igetl_s();
        byte flip = s.getc();
        get_sub_color(s, c[0]);

        t.type = ssoTILEBLOCK;
        t.d1 = sub_tile(tile);
        t.d2 = flip;
        t.d3 = f1;  // overlay
        t.d4 = f2;  // transparent
        put_sub_cset(t, c[0]);
        break;
    }

    case WIDG_MINITILE:
    {
        long tile = s.igetl_s();
        long special = s.igetl_s();
        byte crn = s.getc();
        byte flip = s.getc();
        get_sub_color(s, c[0]);

        t.type = ssoMINITILE;

        if(tile < 0)
        {
            t.d1 = -1;
            t.d2 = (int)special;
            t.d3 = crn;
        }
        else
            t.d1 = (sub_tile(tile) << 2) | (crn & 3);

        t.d4 = flip;
        t.d5 = f1;  // overlay
        t.d6 = f2;  // transparent
        put_sub_cset(t, c[0]);
        break;
    }

    case WIDG_SELECTOR:
        t.type = f4 ? ssoSELECTOR2 : ssoSELECTOR1;
        t.d4 = f1;  // transparent
        t.d5 = f2;  // large
        break;

    case WIDG_LGAUGE:
        t.type = ssoLIFEGAUGE;
        read_gauge(s, b, t);
        break;

    case WIDG_MGAUGE:
    {
        t.type = ssoMAGICGAUGE;
        read_gauge(s, b, t);
        short show = s.igetw_s();
        SUB_TY(g_sub_ty.showdrain = show);
        // -1 is "always" in the new format, 2.53 uses 0 for that
        t.d9 |= (show == -1 ? 0 : show) & 0xFFFF;
        break;
    }

    case WIDG_MISCGAUGE:
        read_gauge(s, b, t);
#ifdef ZC_PLAYER_BUILD
        g_sub_ty.ctrs[0] = s.igetw_s();     // counter
        g_sub_ty.per_container = s.igetw();
        // Player only: upstream's SW_MiscGaugePiece, a gauge of any counter, drawn as a life gauge
        // object with SSO_GAUGE_MISC (subscr.h): its counter in w, the units per container in h,
        // the infinite item (+1) in d9's low half and the INFITM_REQ/BAN flags kept in d10.
        t.type = ssoLIFEGAUGE;
        t.d10 |= SSO_GAUGE_MISC | (int)(b.flags & 0xC00);
        t.w = (word)(short)g_sub_ty.ctrs[0];
        t.h = (word)g_sub_ty.per_container;
        t.d9 = (t.d9 & ~0xFFFF) | (int)((g_sub_ty.inf_item + 1) & 0xFFFF);
#else
        s.skip(2 + 2);  // counter, per container
        convert = false;
#endif
        break;

    case WIDG_ITMCOOLDOWNGAUGE:
        read_gauge(s, b, t);
#ifdef ZC_PLAYER_BUILD
        g_sub_ty.iclass = s.igetl_s();
        g_sub_ty.iid = s.igetl_s();
        g_sub_ty.btn = (signed char)s.getc();
        g_sub_ty.total = (long)s.igetl();
        g_sub_ty.per_container = (long)s.igetl();
        // Player only: upstream's SW_ItemCooldownGauge, a gauge of an item's cooldown, drawn as a
        // life gauge object with SSO_GAUGE_COOLDOWN (subscr.h): its points in w, the points per
        // container in h, its item (q30_cooldown_widget) + 1 in d9's low half.
        t.type = ssoLIFEGAUGE;
        t.d10 |= SSO_GAUGE_COOLDOWN;
        t.w = (word)g_sub_ty.total;
        t.h = (word)g_sub_ty.per_container;
        t.d9 = (t.d9 & ~0xFFFF) | (cooldown_widget_add(g_sub_ty.iclass, g_sub_ty.iid, g_sub_ty.btn) + 1);
#else
        s.skip(4 + 4 + 1 + 4 + 4);  // item class, item, button, points, per container
        convert = false;
#endif
        break;

    case WIDG_ITMCOOLDOWNTEXT:
        read_text_style(s, t);
        get_sub_colors(s, c, 3);
#ifdef ZC_PLAYER_BUILD
        g_sub_ty.iclass = s.igetl_s();
        g_sub_ty.iid = s.igetl_s();
        g_sub_ty.btn = (signed char)s.getc();
        // Player only: upstream's SW_ItemCooldownText, a text object with SSO_TEXT_COOLDOWN in d10
        // (subscr.h) showing its item's cooldown: the item (q30_cooldown_widget) + 1 in d9, the
        // alternate style (widget flag 1) in d8.
        t.type = ssoTEXT;
        put_sub_colors(t, c);
        t.d10 |= SSO_TEXT_COOLDOWN;
        t.d9 = cooldown_widget_add(g_sub_ty.iclass, g_sub_ty.iid, g_sub_ty.btn) + 1;
        t.d8 = (int)(b.flags & 1);
#else
        s.skip(4 + 4 + 1);  // item class, item, button
        convert = false;
#endif
        break;

    case WIDG_TEXTBOX:
        t.type = ssoTEXTBOX;
        read_text_style(s, t);
        t.d5 = s.getc();    // tab size
        text = s.getwstr();
        get_sub_colors(s, c, 3);
        put_sub_colors(t, c);
        t.d4 = f1;          // word wrap
        break;

    case WIDG_SELECTEDTEXT:
        t.type = ssoSELECTEDITEMNAME;
        read_text_style(s, t);
        t.d5 = s.getc();    // tab size
        get_sub_colors(s, c, 3);
        put_sub_colors(t, c);
        t.d4 = f1;          // word wrap
        break;

    case WIDG_COUNTERPERCBAR:
#ifdef ZC_PLAYER_BUILD
        g_sub_ty.ctrs[0] = s.igetw_s();     // counter
#else
        s.skip(2);          // counter
#endif
        get_sub_colors(s, c, 2);
        convert = false;
        break;
    }

    // a widget disabled by script: the player draws nothing; ZQuest's layout editor draws it, as
    // upstream's editor does (its conditions only apply in the player)
    return convert && (!b.disabled || g_widget_draw) && !s.failed;
}

static void store_sub_object(subscreen_group &g, int &count, subscreen_object t, const std::string &text)
{
    if(count >= MAXSUBSCREENITEMS)
        return;

    if(sub_has_text(t.type))
    {
        size_t len = strlen(text.c_str());
        char *copy = new char[len + 1];
        memcpy(copy, text.c_str(), len + 1);
        t.dp1 = copy;
    }

    g.objects[count++] = t;
}

// A later page's objects while it is read, before they are kept (q30_sub_page_objects).
static subscreen_group g_sub_page_temp;

// SubscrPage::read; dest is NULL for a subscreen that isn't kept. The first page goes straight
// into the subscreen; later pages are converted the same way and kept apart, for page changes
// (q30_scripts_subscr.h), as is a copy of the first.
// For ZQuest's subscreen data editor (zq_tape_subscreens.cpp): how many bytes one widget of
// a version 8+ section takes, from just after its type byte, as read_widget reads it; 0 if it
// doesn't read. The globals a load fills are left as they were.
size_t q255_widget_extent(const byte *data, size_t size, int version, byte type)
{
    if(!data || !size)
        return 0;

    const SubWidget255 last = g_sub_last;
    const std::string label = g_sub_label, seltext = g_sub_seltext;
    const Q30SubCond cond = g_sub_cond;
    const Q30SubTrans trans = g_sub_widget_trans;
    Q255Section s;
    s.data = data;
    s.size = size;
    s.version = (word)version;
    s.keep = false;
    subscreen_object t;
    std::string text;
    read_widget(s, type, t, text);
    g_sub_last = last;
    g_sub_label = label;
    g_sub_seltext = seltext;
    g_sub_cond = cond;
    g_sub_widget_trans = trans;
    return s.failed ? 0 : s.pos;
}

// For ZQuest's subscreen layout editor (zq_subscr_layout.cpp): one widget of a version 8+ section
// (data from just after its type byte) as the 2.53 object the player draws it as, converted the
// way the player's load converts a page's widgets (player_widgets), with the fonts the player
// draws. False when there is nothing to draw (a type 2.53 has no object for); a widget disabled
// by script is drawn, as upstream's editor draws it. *extent: the widget's size, 0 if it doesn't
// read. *sel_pos: its cursor position when it is selectable, else -1; *seltext: its selected text
// override (q30_sub_selected_text). The globals a load fills are left as they were.
bool q255_widget_object(const byte *data, size_t size, int version, byte type, subscreen_object &t, std::string &text,
                        size_t *extent, int *sel_pos, std::string *seltext_out)
{
    if(extent)
        *extent = 0;
    if(sel_pos)
        *sel_pos = -1;
    if(seltext_out)
        seltext_out->clear();

    memset(&t, 0, sizeof(subscreen_object));
    text.clear();

    if(!data || !size)
        return false;

    const SubWidget255 last = g_sub_last;
    const std::string label = g_sub_label, seltext = g_sub_seltext;
    const Q30SubCond cond = g_sub_cond;
    const Q30SubTrans trans = g_sub_widget_trans;
    Q255Section s;
    s.data = data;
    s.size = size;
    s.version = (word)version;
    s.keep = false;
    memset(&g_sub_last, 0, sizeof(g_sub_last));
    g_widget_draw = true;
    const bool drawn = read_widget(s, type, t, text);
    g_widget_draw = false;

    if(!s.failed && (g_sub_last.genflags & WIDG_SELECTABLE))
    {
        if(sel_pos)
            *sel_pos = g_sub_last.pos;
        if(seltext_out)
            *seltext_out = g_sub_seltext;
    }

    g_sub_last = last;
    g_sub_label = label;
    g_sub_seltext = seltext;
    g_sub_cond = cond;
    g_sub_widget_trans = trans;

    if(s.failed)
        return false;

    if(extent)
        *extent = s.pos;

    return drawn;
}

// SubscrPage::read's change transitions (version 16 on): buttons, mode, target and flags, then
// the transition, for each.
static void read_page_transitions(Q255Section &s)
{
    byte transitions = s.getc();

    for(int i = 0; i < transitions && !s.failed; ++i)
    {
        byte btns = s.getc(), mode = s.getc(), targ = s.getc(), flags = s.getc();
        Q30SubTrans tr;
        read_sub_transition(s, &tr);

        if(s.keep && !s.failed)
        {
            q30_sub_page_trans(g_sub_list, btns, mode, targ, flags);
            q30_sub_trans(g_sub_list, 0, tr);
        }
    }
}

static void read_sub_page(Q255Section &s, subscreen_group *dest, bool first)
{
    const long cursor_pos = s.igetl_s();
    if(s.keep)
        q30_sub_page(g_sub_list, (int)cursor_pos);

    subscreen_group *into = dest;

    if(dest && !first)
    {
        for(int j = 0; j < MAXSUBSCREENITEMS; ++j)
            clear_sub_object(g_sub_page_temp.objects[j]);
        into = &g_sub_page_temp;
    }

    word widgets = s.igetw();
    int stored = 0;

    for(int i = 0; i < widgets && !s.failed; ++i)
    {
        byte ty = s.getc();
        subscreen_object t;
        std::string text;

        const int before = stored;
        memset(&g_sub_last, 0, sizeof(g_sub_last));
        SUB_TY(q30_sub_ty_defaults(g_sub_ty));

        if(read_widget(s, ty, t, text) && into)
            store_sub_object(*into, stored, t, text);

        const int obj = stored > before ? before : -1;
        const SubWidget255 &b = g_sub_last;

        static const bool sublog = getenv("ZC_Q30_SUBLOG") != NULL;     // diagnostics only
        if(sublog && s.keep && (b.genflags & WIDG_SELECTABLE) && (g_sub_list == 0 || g_sub_list == 3))
            al_trace("q30 subscreen: list %d widget type %d at %d,%d size %dx%d: pos %d up %d down %d left %d right %d flags 0x%lx genflags 0x%lx\n",
                     g_sub_list, ty, b.x, b.y, b.w, b.h, b.pos, b.pos_up, b.pos_down, b.pos_left, b.pos_right, (unsigned long)b.flags,
                     (unsigned long)b.genflags);
        if(sublog && s.keep && (g_sub_list == 1 || g_sub_list == 2))
            al_trace("q30 subscreen: list %d widget type %d at %d,%d size %dx%d posflags 0x%x flags 0x%lx genflags 0x%lx obj %d\n", g_sub_list, ty,
                     b.x, b.y, b.w, b.h, b.posflags, (unsigned long)b.flags, (unsigned long)b.genflags, obj);

#ifdef ZC_PLAYER_BUILD
        // A selectable widget that isn't an item slot (a page arrow, say) is a cursor stop too:
        // with qr_FREEFORM_SUBSCREEN_CURSOR upstream's cursor stops on it. It becomes an item
        // slot with no item family, never drawn (2.53's cursor and selector only know item slots;
        // Bweapon finds no item there, so nothing is equipped from it). Player only: ZQuest keeps
        // the subscreen's own widgets.
        if(into && !s.failed && ty != WIDG_ITEMSLOT && (b.genflags & WIDG_SELECTABLE) && !b.disabled &&
           (g_sub_list == 0 || g_sub_list == 3))
        {
            subscreen_object stop;
            memset(&stop, 0, sizeof(stop));
            stop.type = ssoCURRENTITEM;
            stop.pos = b.posflags & (sspUP | sspDOWN | sspSCROLLING);
            stop.x = (word)b.x;
            stop.y = (word)b.y;
            stop.w = b.w;
            stop.h = b.h;
            stop.d1 = -1;       // no item family
            stop.d2 = 0;        // not drawn
            stop.d3 = b.pos;
            stop.d4 = b.pos_up;
            stop.d5 = b.pos_down;
            stop.d6 = b.pos_left;
            stop.d7 = b.pos_right;
            store_sub_object(*into, stored, stop, std::string());
        }
#endif

        if(s.keep && !s.failed)
        {
            q30_sub_widget(g_sub_list, ty, g_sub_label.c_str(), obj, b.posflags, b.x, b.y, b.w, b.h,
                           b.pos, b.genflags, b.flags, b.pg_mode, b.pg_btns, b.pg_targ);

            if(b.pg_mode)
                q30_sub_trans(g_sub_list, 1, g_sub_widget_trans);

#ifdef ZC_PLAYER_BUILD
            const int dirs[4] = { b.pos_up, b.pos_down, b.pos_left, b.pos_right };
            q30_sub_widget_more(g_sub_list, g_sub_ty, g_sub_cond, b.disabled, dirs, before, stored);
#endif
        }

        if(s.keep && !s.failed && stored > before && q30_sub_cond_used(g_sub_cond))
            q30_sub_widget_cond(g_sub_list, before, stored, g_sub_cond);

        if(s.keep && !s.failed && (b.genflags & WIDG_SELECTABLE) && !g_sub_seltext.empty())
            q30_sub_widget_seltext(g_sub_list, g_sub_seltext.c_str());

#ifdef ZC_PLAYER_BUILD
        if(s.keep && !s.failed && (b.genflags & WIDG_SELECTABLE) && (b.genflags & WIDG_SELOVERRIDE))
            q30_sub_widget_sel(g_sub_list, g_sub_sel);

        if(s.keep && !s.failed && (b.genflags & WIDG_SELECTABLE) && g_sub_script)
            q30_sub_widget_script(g_sub_list, g_sub_script, g_sub_script_btns, g_sub_script_initd, g_sub_script_inst);

        if(s.keep && !s.failed && ty == WIDG_COUNTER && g_sub_maxdigits >= 0)
            q30_sub_widget_digits(g_sub_list, g_sub_maxdigits);
#endif
    }

    if(getenv("ZC_Q30_SUBLOG") && s.keep && (g_sub_list == 0 || g_sub_list == 3))     // diagnostics only
        al_trace("q30 subscreen: list %d page of %d widgets, %d objects, cursor %ld\n", g_sub_list, (int)widgets, stored, cursor_pos);

    if(into && s.keep && !s.failed)
        q30_sub_page_objects(g_sub_list, into->objects, stored);

    if(into == &g_sub_page_temp)
    {
        for(int j = 0; j < MAXSUBSCREENITEMS; ++j)
            clear_sub_object(g_sub_page_temp.objects[j]);   // kept as copies
    }

    if(s.version >= 16)
        read_page_transitions(s);
}

// For ZQuest's subscreen layout editor (zq_subscr_layout.cpp): how many bytes a page's change
// transitions take (version 16 on: their count, then each), from just after the page's last
// widget; 0 if they don't read.
size_t q255_page_trans_extent(const byte *data, size_t size, int version)
{
    Q255Section s;
    s.data = data;
    s.size = size;
    s.version = (word)version;
    s.keep = false;
    read_page_transitions(s);
    return s.failed ? 0 : s.pos;
}

// Empty slots end 2.53's search through the subscreens, so a kept one needs an object.
static void put_sub_placeholder(subscreen_group &g)
{
    if(g.objects[0].type == ssoNULL)
        g.objects[0].type = ssoNONE;
}

// ZCSubscreen::read up to its page count: the name, file type, flags and (active and map
// subscreens) the selector override, default and page buttons, page transitions and script.
struct SubHead255
{
    std::string name;
    byte file_type;
    dword flags;
    byte btn_left, btn_right;
    // the A, B, X and Y buttons' slots on a new game (pos << 8 | page, page 255 for none;
    // a page past the subscreen's last counts as none, as upstream checks once they're read)
    word def_btns[4];
    Q30SubTrans trans_lr[2];
#ifdef ZC_PLAYER_BUILD
    Q30SubSel sel;      // the selector override (SUBFLAG_ACT_OVERRIDESEL)
    word script;        // its own script (scrconfig) and InitD
    long initd[8], inst;
#endif
};

static void read_sub_head(Q255Section &s, SubHead255 &h)
{
    h.name = s.getcstr();
    h.file_type = s.getc();
    h.flags = s.igetl();
    h.btn_left = h.btn_right = 0;
    for(int q = 0; q < 4; ++q)
        h.def_btns[q] = 255;
    memset(h.trans_lr, 0, sizeof(h.trans_lr));
#ifdef ZC_PLAYER_BUILD
    memset(&h.sel, 0, sizeof(h.sel));
    h.script = 0;
    memset(h.initd, 0, sizeof(h.initd));
    h.inst = 0;
#endif

    if(h.file_type == 0 || h.file_type == 3)   // active and map subscreens
    {
        if(h.flags & 2)                     // SUBFLAG_ACT_OVERRIDESEL
        {
#ifdef ZC_PLAYER_BUILD
            read_selector_info(s, h.sel);
#else
            skip_selector_info(s);
#endif
        }

        for(int q = 0; q < 4; ++q)      // default buttons
            h.def_btns[q] = s.igetw();
        h.btn_left = s.getc();  // page buttons
        h.btn_right = s.getc();
        read_sub_transition(s, &h.trans_lr[0]);
        read_sub_transition(s, &h.trans_lr[1]);

#ifdef ZC_PLAYER_BUILD
        if(s.version >= 21)
        {
            h.script = s.igetw();   // p_getvar(scrconfig)
            word n = s.igetw();
            for(int q = 0; q < n && q < 8 && !s.failed; ++q)
                h.initd[q] = s.igetl_s();
            h.inst = q30_read_inst(s);
        }
        else
        {
            h.script = s.igetw();
            if(h.script)
                for(int q = 0; q < 8; ++q)
                    h.initd[q] = s.igetl_s();
        }
#else
        if(s.version >= 21)
            skip_script_config(s);
        else
        {
            word script = s.igetw();
            if(script)
                s.skip(8 * 4);
        }
#endif
    }
}

// For ZQuest's subscreen layout editor (zq_subscr_layout.cpp): how many bytes of a version 8+
// section, from a subscreen's start, come before its page count (read_sub_head), 0 if they don't
// read. *file_type: the subscreen's kind (0 active, 1 passive, 2 overlay, 3 map).
size_t q255_subscreen_head_extent(const byte *data, size_t size, int version, int *file_type)
{
    Q255Section s;
    s.data = data;
    s.size = size;
    s.version = (word)version;
    s.keep = false;
    SubHead255 h;
    read_sub_head(s, h);

    if(file_type)
        *file_type = h.file_type;

    return s.failed ? 0 : s.pos;
}

// ZCSubscreen::read. slot is where it goes in custom_subscreen, -1 if it isn't kept.
static void read_new_subscreen(Q255Section &s, int slot, byte ss_type)
{
    SubHead255 head;
    read_sub_head(s, head);
    const std::string &name = head.name;
    const dword flags = head.flags;
    const byte btn_left = head.btn_left, btn_right = head.btn_right;
    const Q30SubTrans *trans_lr = head.trans_lr;
    const word *def_btns = head.def_btns;

    subscreen_group *g = NULL;

    g_sub_list = ss_type;
    if(s.keep && !s.failed)
    {
        q30_sub_begin(ss_type, (s.keep && slot >= 0 && slot < MAXCUSTOMSUBSCREENS) ? slot : -1, name.c_str());
        q30_sub_settings(ss_type, flags, btn_left, btn_right, def_btns);
        q30_sub_trans(ss_type, 2, trans_lr[0]);
        q30_sub_trans(ss_type, 3, trans_lr[1]);
#ifdef ZC_PLAYER_BUILD
        if(flags & 2)       // SUBFLAG_ACT_OVERRIDESEL
            q30_sub_selector(ss_type, head.sel);
        if(head.script)
            q30_sub_script(ss_type, head.script, head.initd, head.inst);
#endif
    }

    if(s.keep && slot >= 0 && slot < MAXCUSTOMSUBSCREENS && !s.failed)
    {
        g = &custom_subscreen[slot];
        strncpy(g->name, name.c_str(), 63);
        g->name[63] = 0;
        g->ss_type = ss_type;
    }

    byte pages = s.getc();

    for(int q = 0; q < pages && !s.failed; ++q)
        read_sub_page(s, g, q == 0);

    if(g)
        put_sub_placeholder(*g);
}

static int read_new_subscreens(Q255Section &s)
{
    if(s.keep)
    {
        for(int i = 0; i < MAXCUSTOMSUBSCREENS; ++i)
        {
            for(int j = 0; j < MAXSUBSCREENITEMS; ++j)
                clear_sub_object(custom_subscreen[i].objects[j]);

            custom_subscreen[i].ss_type = 0;
            memset(custom_subscreen[i].name, 0, 64);
        }
    }

    if(s.keep)
        q30_sub_read_new_format();

    // active, passive, overlay and (from v16) map subscreens, in that order
    int lists = s.version >= 16 ? 4 : 3;
    int next_slot = 0;
    int kept[2] = { 0, 0 };

    for(int list = 0; list < lists && !s.failed; ++list)
    {
        byte count = s.getc();

        for(int q = 0; q < count && !s.failed; ++q)
        {
            int slot = -1;

            // Overlay and map subscreens (lists 2, 3) are kept too, for q30_scripts_subscr.h to
            // draw and open; 2.53's own search only ever matches types 0 and 1. Two slots stay
            // free for the placeholders below.
            if(list < 2 ? next_slot < MAXCUSTOMSUBSCREENS : next_slot < MAXCUSTOMSUBSCREENS - 2)
            {
                slot = next_slot++;
                if(list < 2)
                    ++kept[list];
            }

            read_new_subscreen(s, slot, (byte)list);
        }
    }

    if(s.failed)
        return qe_invalid;

    // update_subscreens has to find at least one of each kind.
    if(s.keep)
    {
        for(int type = 0; type < 2 && next_slot < MAXCUSTOMSUBSCREENS; ++type)
        {
            if(kept[type])
                continue;

            custom_subscreen[next_slot].ss_type = (byte)type;
            put_sub_placeholder(custom_subscreen[next_slot]);
            ++next_slot;
        }
    }

    return 0;
}

int q255_read_subscreens(Q255Section &s)
{
    if(s.keep)
        q30_sub_clear();     // what scripts know of the subscreens (q30_scripts_subscr.h)

#ifdef ZC_PLAYER_BUILD
    if(s.keep)
        g_cooldown_widgets.clear();
#endif

    if(s.version < 6 || s.version > 21)
        return Q255_NOT_HANDLED;

    if(s.version >= 8)
        return read_new_subscreens(s);

    for(int i = 0; i < MAXCUSTOMSUBSCREENS && !s.failed; ++i)
        read_sub_group(s, i);

    return s.failed ? qe_invalid : 0;
}
