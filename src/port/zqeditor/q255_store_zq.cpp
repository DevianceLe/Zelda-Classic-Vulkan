// ZQuest's store for 2.55 and 3.0 Nightly quests: what the player's section readers
// (src/port/game/q255_*.cpp) hand over that 2.53's structures have no room for.
//
// The player keeps the same data in its game code (q30_triggers.cpp, q30_audio.cpp,
// q30_core.cpp and the q30_scripts_*.h headers inside ffscript.cpp). ZQuest has none of
// that, so these are the same functions as plain storage: nothing here plays, draws or
// changes a value, so the quest writers can save back exactly what was read.
//
// A 2.53 quest never reaches the readers, so zq255_store_clear() runs on every load and
// on File > New to drop whatever the last newer quest left.

#include "precompiled.h" //always first

#include <string.h>
#include <stdlib.h>
#include <map>
#include <string>
#include <vector>

#include "zdefs.h"
#include "sfx.h"
#include "q255.h"
#include "q30.h"
#include "q30_audio.h"
#include "q30_scripts.h"
#include "q30_triggers.h"
#include "zq_q255_store.h"

extern newcombo *combobuf;
extern itemdata *itemsbuf;
extern SAMPLE customsfxdata[WAV_COUNT];

void zasm30_reset();
extern long zasm30_ffscript_version;

// ---- the store -----------------------------------------------------------------------

Zq255Store zq255;

Zq255Store::Zq255Store()
{
    q255_keep_for_editor = true;    // the readers may keep what ZQuest's writers need (q255.h)
    memset(combos, 0, sizeof(combos));
    memset(high_sfx, 0, sizeof(high_sfx));
    clear();
}

void zq_forget_more_sprites();          // zq_sprites.cpp

void Zq255Store::clear()
{
    zq_forget_more_sprites();

    for(int i = 0; i < MAXCOMBOS; ++i)
    {
        delete combos[i];
        combos[i] = NULL;
    }

    rules.clear();
    item_family.clear();
    item_usesound2.clear();
    item_display_name.clear();
    high_items.clear();
    init_high_items.clear();
    item_override_flags.clear();
    item_passive_script.clear();
    item_sprite_script.clear();
    item_weapon_script.clear();
    guy_defenses.clear();
    guy_script.clear();
    guy_weapon_script.clear();
    guy_moveflags.clear();
    guy_wpnsprite.clear();
    item_records.clear();
    item_count = -1;
    guy_records.clear();
    dmap_records.clear();
    init_record.clear();
    rules_section.clear();
    misc_fields.clear();
    string_fields.clear();
    string_texts.clear();
    string_extras_from.clear();
    string_frames_fixed = false;
    sub_fields.clear();
    subs_base.clear();
    favs_version = 0;
    fav_ids.clear();
    fav_kinds.clear();
    screen_fields.clear();
    screen_records.clear();
    map_defaults.clear();
    bottle_types.clear();
    bottle_shops.clear();
    init_bottle_slots.clear();
    misc_sfx.clear();
    misc_sprites.clear();
    init_switch_style = 0;
    item_box_set = false;
    memset(item_box, 0, sizeof(item_box));
    light_init_set = false;
    memset(light_init, 0, sizeof(light_init));
    rooms.clear();
    msg_wrap_extra.clear();
    for(int i = 0; i < q30_dmap_kinds; ++i)
        dmap_scripts[i].clear();
    dmap_subscreens.clear();
    dmap_titles.clear();
    music.clear();
    dmap_music.clear();
    screen_music.clear();
    clear_sfx();
    high_tunes.clear();
    tune_titles.clear();
    tune_limit = MAXCUSTOMTUNES;
    generic_init.clear();
    screen_data_init.clear();
    subscreens.clear();
    screen_scripts.clear();
    link_record.clear();
    zinfo = Zinfo();
}

void Zq255Store::clear_sfx()
{
    ogg_sfx.clear();
    sfx_names.clear();
    sfx_count = -1;

    for(int i = 0; i < Q30_MAX_SFX - WAV_COUNT; ++i)
    {
        if(high_sfx[i].data)
            free(high_sfx[i].data);

        memset(&high_sfx[i], 0, sizeof(high_sfx[i]));
        high_sfx[i].bits = 8;
        high_sfx[i].freq = 22050;
        high_sfx[i].priority = 128;
    }
}

void zq_moves_forget();     // zq_moved.cpp

void zq255_store_clear()
{
    zq255.clear();
    zq_moves_forget();
    q30_script_tables_reset();
    zasm30_reset();
    zasm30_ffscript_version = 0;
}

extern zquestheader header;

bool zq255_quest_is_newer()
{
    return header.zelda_version >= 0x255;
}

int zq_tile_limit()
{
    return zq255_quest_is_newer() ? NEWMAXTILES : TILES_PER_PAGE * 252;
}

namespace
{

void put_ref(std::map<int, Q30ScriptRef> &table, int key, word script, const long *initd)
{
    if(!script && !initd)
    {
        table.erase(key);
        return;
    }

    Q30ScriptRef r;
    r.script = script;
    if(initd)
        memcpy(r.initd, initd, sizeof(r.initd));
    table[key] = r;
}

} // namespace

// ---- combos and rules (q30_triggers.h) ---------------------------------------------

void q30_combos_clear()
{
    for(int i = 0; i < MAXCOMBOS; ++i)
    {
        delete zq255.combos[i];
        zq255.combos[i] = NULL;
    }
}

void q30_combo_store(int id, Q30Combo *data)
{
    if(id < 0 || id >= MAXCOMBOS)
    {
        delete data;
        return;
    }

    delete zq255.combos[id];
    zq255.combos[id] = data;
}

const Q30Combo *q30_combo(int id)
{
    if(id < 0 || id >= MAXCOMBOS)
        return NULL;

    return zq255.combos[id];
}

// ---- ZQuest's combo operations (zq_q255.h) -----------------------------------------------

namespace
{
std::vector<Q30Combo *> g_combo_undo;   // the table as go_combos() saw it

bool combo_id_ok(int i)
{
    return i >= 0 && i < MAXCOMBOS;
}
}

void zq255_combo_copy(int dest, int src)
{
    if(!combo_id_ok(dest) || !combo_id_ok(src) || dest == src)
        return;

    Q30Combo *n = zq255.combos[src] ? new Q30Combo(*zq255.combos[src]) : NULL;
    delete zq255.combos[dest];
    zq255.combos[dest] = n;
}

void zq255_combo_swap(int a, int b)
{
    if(!combo_id_ok(a) || !combo_id_ok(b))
        return;

    Q30Combo *t = zq255.combos[a];
    zq255.combos[a] = zq255.combos[b];
    zq255.combos[b] = t;
}

void zq255_combo_clear(int i)
{
    if(!combo_id_ok(i))
        return;

    delete zq255.combos[i];
    zq255.combos[i] = NULL;
}

void zq255_combos_undo_note()
{
    for(size_t i = 0; i < g_combo_undo.size(); ++i)
        delete g_combo_undo[i];

    g_combo_undo.clear();

    if(!zq255_quest_is_newer())
        return;

    g_combo_undo.assign(MAXCOMBOS, (Q30Combo *)NULL);

    for(int i = 0; i < MAXCOMBOS; ++i)
        if(zq255.combos[i])
            g_combo_undo[i] = new Q30Combo(*zq255.combos[i]);
}

void zq255_combos_undo_restore()
{
    if(g_combo_undo.size() != (size_t)MAXCOMBOS)
        return;

    for(int i = 0; i < MAXCOMBOS; ++i)
    {
        delete zq255.combos[i];
        zq255.combos[i] = g_combo_undo[i] ? new Q30Combo(*g_combo_undo[i]) : NULL;
    }
}

int q30_combo_type(int id)
{
    const Q30Combo *c = q30_combo(id);
    return c ? c->type : combobuf[id].type;
}

void q30_set_quest_rules(const byte *rules, size_t bytes)
{
    zq255.rules.assign(rules, rules + bytes);
}

void q30_trigger_stats() {}
void q30_slope_audit() {}

// ---- items and enemies ---------------------------------------------------------------

void q30_clear_item_families() { zq255.item_family.clear(); }
void q30_set_item_family(int item, long family) { zq255.item_family[item] = family; }

long q30_item_family(int item)
{
    if(item >= MAXITEMS)
    {
        std::map<int, Zq255Store::HighItem>::const_iterator h = zq255.high_items.find(item);
        return h == zq255.high_items.end() ? -1 : h->second.family;
    }

    if(item < 0)
        return -1;

    std::map<int, long>::const_iterator it = zq255.item_family.find(item);
    return it == zq255.item_family.end() ? (long)itemsbuf[item].family : it->second;
}

void q30_set_item_usesound2(int item, int s) { zq255.item_usesound2[item] = s; }

void q30_clear_item_extras()
{
    zq255.item_display_name.clear();
    zq255.item_override_flags.clear();
}

void q30_set_item_display_name(int item, const char *name)
{
    zq255.item_display_name[item] = name ? name : "";
}

void q30_set_item_override_flags(int item, int flags) { zq255.item_override_flags[item] = flags; }
void q30_set_item_passive_script(int id, bool on) { zq255.item_passive_script[id] = on; }

void q30_set_item_sprite_script(int item, word script, const long *initd)
{
    put_ref(zq255.item_sprite_script, item, script, initd);
}

void q30_set_item_weapon_script(int item, word script, const long *initd)
{
    put_ref(zq255.item_weapon_script, item, script, initd);
}

void q30_clear_guy_extras() { zq255.guy_wpnsprite.clear(); }

void q30_clear_guy_scripts()
{
    zq255.guy_script.clear();
    zq255.guy_weapon_script.clear();
    zq255.guy_moveflags.clear();
}

void q30_set_guy_defenses(int guy, const byte *defs)
{
    if(guy < 0)
    {
        zq255.guy_defenses.clear();
        return;
    }

    if(!defs)
    {
        zq255.guy_defenses.erase(guy);
        return;
    }

    zq255.guy_defenses[guy].assign(defs, defs + Zq255Store::GUY_DEFENSES);
}

void q30_set_guy_script(int guy, word script, const long *initd) { put_ref(zq255.guy_script, guy, script, initd); }
void q30_set_guy_weapon_script(int guy, word script, const long *initd) { put_ref(zq255.guy_weapon_script, guy, script, initd); }
void q30_set_guy_moveflags(int guy, dword flags) { zq255.guy_moveflags[guy] = flags; }
void q30_set_guy_wpnsprite(int guy, int spr) { zq255.guy_wpnsprite[guy] = spr; }

// ---- misc data, init data, maps ------------------------------------------------------

void q30_bottles_clear()
{
    zq255.bottle_types.clear();
    zq255.bottle_shops.clear();
}

void q30_set_bottle_type(int i, const Q30BottleType &t) { zq255.bottle_types[i] = t; }
void q30_set_bottle_shop(int i, const Q30BottleShop &s) { zq255.bottle_shops[i] = s; }

void q30_set_init_bottle_slots(const byte *slots, int count)
{
    zq255.init_bottle_slots.assign(slots, slots + (count > 0 ? count : 0));
}

void q30_set_misc_sfx(int i, int s) { zq255.misc_sfx[i] = s; }
void q30_set_misc_sprite(int i, int spr) { zq255.misc_sprites[i] = spr; }
void q30_set_init_switch_style(int style) { zq255.init_switch_style = style; }

void q30_set_item_box(int xofs, int yofs, int w, int h)
{
    zq255.item_box_set = true;
    zq255.item_box[0] = xofs;
    zq255.item_box[1] = yofs;
    zq255.item_box[2] = w;
    zq255.item_box[3] = h;
}

// (the camera's follow settings and the lights' wave: ZQuest's own init data and DMap readers
// keep them)
void q30_set_viewport_follow(int, bool, int, int, int, int, long, long, int) {}
void q30_set_light_wave(int, int) {}

void q30_set_light_init(int dith_type, int dith_arg, int dith_perc, int light_rad, int trans_perc, int dark_color)
{
    zq255.light_init_set = true;
    zq255.light_init[0] = dith_type;
    zq255.light_init[1] = dith_arg;
    zq255.light_init[2] = dith_perc;
    zq255.light_init[3] = light_rad;
    zq255.light_init[4] = trans_perc;
    zq255.light_init[5] = dark_color;
}

void q30_clear_placed_flags() {}

// (as in the player: the two numbers change places, so this is its own inverse, and the writers put
// flags back into upstream's numbers with it)
byte q30_loaded_flag(byte flag)
{
    return flag == 104 || flag == mfPUSHED ? (byte)(104 + mfPUSHED - flag) : flag;
}

void q30_note_room(int screen_index, int room) { zq255.rooms[screen_index] = room; }

void q30_clear_tables()
{
    for(int i = 0; i < q30_dmap_kinds; ++i)
        zq255.dmap_scripts[i].clear();

    zq255.dmap_subscreens.clear();
}

void q30_set_msg_wrap_extra(int str, int extra) { zq255.msg_wrap_extra[str] = extra; }
void q30_clear_msg_layouts() {}                         // the player's (string margins and "more" icon as drawn)
void q30_set_msg_layout(int, int, int, const int *, bool, int, int, int, int) {}   // (the same)
void q30_set_msg_long_text(int, const char *) {}        // (the same: never called while keeping for the editor)
void q30_msg_clear_strings() {}                         // the player's (its message engine's strings)
void q30_msg_set_rules(bool, bool) {}                   // (the same)
void q30_msg_set_string(int, const Q30MsgStr &) {}      // (the same)

void q30_set_dmap_script(int dmap, int kind, word script, const long *initd)
{
    if(kind >= 0 && kind < q30_dmap_kinds)
        put_ref(zq255.dmap_scripts[kind], dmap, script, initd);
}

void q30_set_dmap_subscreens(int dmap, int overlay, int map)
{
    zq255.dmap_subscreens[dmap] = std::make_pair(overlay, map);
}

// the whole title, for the subscreen layout editor's minimap titles (q30_dmap_title there); the
// intro string is the player's
void q30_set_dmap_texts(int dmap, const char *title, long)
{
    zq255.dmap_titles[dmap] = title ? title : "";
}

void q30_set_dmap_floor(int, int) {}                    // the player's (subscreen conditions)
void q30_set_dmap_mirror(int, int) {}                   // the player's (the Magic Mirror)
int q30_dmap_mirror(int) { return -1; }                 // (for the player's usage dump)
void q30_item_pickup_info(int, long *pickup, int *mode, int *pstring, int *psflags)   // (the same)
{
    *pickup = 0;
    *mode = *pstring = *psflags = 0;
}
int q30_shop_string(int, int) { return 0; }             // (the same)
void q30_set_bunny_ltm(long) {}                         // the player's (the bunny form)
void q30_set_sprite_flicker(int, int, int) {}           // the player's (the hit flicker)
void q30_set_init_hero_step(int) {}                     // the player's (Link's walk step)
void q30_set_init_swim_step(int, int) {}               // the player's (the swim step multiplier, divisor)
void q30_set_init_sideswim(int, int, int, long, long) {} // the player's (sideview swimming)
// Items 256 and up, as the player keeps them (q30_core.cpp): in itemsbuf, blank until read.
void q30_clear_high_items()
{
    zq255.high_items.clear();

    for(int i = MAXITEMS; itemsbuf && i < Q30_MAXITEMS; ++i)
    {
        memset(&itemsbuf[i], 0, sizeof(itemdata));
        itemsbuf[i].count = -1;
        itemsbuf[i].fam_type = 1;
    }
}

void q30_set_high_item(int id, const itemdata &d, int family, const char *name)
{
    Zq255Store::HighItem &h = zq255.high_items[id];
    h.family = family;
    h.name = name ? name : "";

    // a level of 0 reads as 1, as for the others
    if(itemsbuf && id >= MAXITEMS && id < Q30_MAXITEMS)
    {
        itemsbuf[id] = d;

        if(itemsbuf[id].fam_type == 0)
            itemsbuf[id].fam_type = 1;
    }
}

void q30_set_init_high_items(const byte *bits, int first_id, int count)
{
    zq255.init_high_items.clear();

    for(int i = 0; bits && i < count; ++i)
        if(bits[i / 8] & (1 << (i % 8)))
            zq255.init_high_items.push_back(first_id + i);
}

void q30_set_screen_guy(int, long, int, int) {}         // the player's (a screen's guy look and room flags)
void q30_set_item_bunny(int, bool) {}                   // the player's (the bunny form)
void q30_set_item_pickup(int, long, int, int, int) {}  // the player's (item pickup flags and strings)
void q30_set_shop_string(int, int, int) {}              // the player's (shop item strings)
void q30_set_item_flags32(int, dword) {}                // the player's (item flags past 16 bits)
void q30_set_item_cost(int, int, int, int, int) {}      // the player's (both item costs)
void q30_sub_trans(int, int, const Q30SubTrans &) {}    // the player's (page change animations)
dword q30_item_flags(int) { return 0; }                 // (for the player's usage dump)
bool q30_quest_rule(int) { return false; }              // (the same)

void q30_clear_generic_init() { zq255.generic_init.clear(); }

void q30_set_generic_init(int slot, bool run, word exit_state, word reload_state, dword event_state,
                          const long *initd, const std::map<dword, long> *data)
{
    Zq255Store::GenericInit g;
    g.run = run;
    g.exit_state = exit_state;
    g.reload_state = reload_state;
    g.event_state = event_state;
    memset(g.initd, 0, sizeof(g.initd));
    if(initd)
        memcpy(g.initd, initd, sizeof(g.initd));
    if(data)
        g.data = *data;
    zq255.generic_init[slot] = g;
}

void q30_clear_screen_data_init() { zq255.screen_data_init.clear(); }

void q30_set_screen_data_init(int index, long size, int key, long value)
{
    Zq255Store::ScreenData &d = zq255.screen_data_init[index];
    d.size = size;
    if(key >= 0)
        d.values[key] = value;
}

// ---- subscreens ----------------------------------------------------------------------

void q30_sub_clear() { zq255.subscreens.clear(); }
void q30_sub_read_new_format() {}     // the player's (no active subscreen opens none)

void q30_sub_begin(int list, int slot, const char *name)
{
    Zq255Store::Subscreen s;
    s.list = list;
    s.slot = slot;
    s.name = name ? name : "";
    zq255.subscreens.push_back(s);
}

void q30_sub_page(int list, int cursor_pos)
{
    if(zq255.subscreens.empty())
        return;

    Zq255Store::SubPage p;
    p.cursor_pos = cursor_pos;
    zq255.subscreens.back().pages.push_back(p);
    (void)list;
}

// Page changes are the player's: ZQuest's writers keep a subscreen's own bytes.
void q30_sub_settings(int, dword, int, int, const word *) {}
void q30_sub_page_trans(int, int, int, int, int) {}
void q30_sub_page_objects(int, const subscreen_object *, int) {}
void q30_sub_widget_cond(int, int, int, const Q30SubCond &) {}     // the player's
void q30_sub_widget_seltext(int, const char *) {}                   // the player's

void q30_sub_widget(int list, int type, const char *label, int obj, int posflags, int x, int y, int w, int h,
                    int pos, dword genflags, dword flags, int, int, int)
{
    if(zq255.subscreens.empty())
        return;

    Zq255Store::Subscreen &s = zq255.subscreens.back();
    if(s.pages.empty())
        s.pages.push_back(Zq255Store::SubPage());

    Zq255Store::SubWidget wd;
    wd.type = type;
    wd.label = label ? label : "";
    wd.obj = obj;
    wd.posflags = posflags;
    wd.x = x;
    wd.y = y;
    wd.w = w;
    wd.h = h;
    wd.pos = pos;
    wd.genflags = genflags;
    wd.flags = flags;
    s.pages.back().widgets.push_back(wd);
    (void)list;
}

// ---- music and sound (q30_audio.h) ---------------------------------------------------

int q30_read_advmusic(Q255Section &s)
{
    if(s.version > 1)
        return qe_version;

    word count = s.igetw();

    if(s.failed)
        return qe_invalid;

    if(s.keep)
        zq255.music.clear();

    for(int i = 0; i < count; ++i)
    {
        Zq255Store::Music m;
        m.name = s.getwstr();
        m.path = s.getcstr();

        if(!m.path.empty())
        {
            m.loop_start = s.igetl_s();
            m.loop_end = s.igetl_s();
            m.xfade_in = s.igetl_s();
            m.xfade_out = s.igetl_s();
            m.track = s.getc();
        }

        m.midi = s.igetw_s();

        if(s.failed)
            return qe_invalid;

        if(s.keep)
            zq255.music.push_back(m);
    }

    return s.failed ? qe_invalid : 0;
}

void q30_audio_clear_screens() { zq255.screen_music.clear(); }

void q30_audio_clear_dmaps()
{
    zq255.music.clear();
    zq255.dmap_music.clear();
}

int q30_music_add(const char *name, const char *path, long loop_start, long loop_end, long xfade_in, long xfade_out, byte track, short midi)
{
    Zq255Store::Music m;
    m.name = name ? name : "";
    m.path = path ? path : "";
    m.loop_start = loop_start;
    m.loop_end = loop_end;
    m.xfade_in = xfade_in;
    m.xfade_out = xfade_out;
    m.track = track;
    m.midi = midi;
    zq255.music.push_back(m);
    return (int)zq255.music.size();
}

void q30_set_dmap_music(int dmap, int music, bool new_format)
{
    zq255.dmap_music[dmap] = std::make_pair(music, new_format);
}

void q30_set_screen_music(int index, long music)
{
    if(music > 0)
        zq255.screen_music[index] = music;
    else
        zq255.screen_music.erase(index);
}

// The player copies a music object's file and MIDI into the 2.53 DMap fields so its own
// music code can play them. ZQuest leaves the DMap fields as the quest has them.
void q30_finish_music_tables() {}

void q30_sfx_clear() { zq255.clear_sfx(); }

SAMPLE *q30_sfx_slot(int id)
{
    if(id <= 0 || id >= Q30_MAX_SFX)
        return NULL;

    return id < WAV_COUNT ? &customsfxdata[id] : &zq255.high_sfx[id - WAV_COUNT];
}

void q30_sfx_store_ogg(int id, const byte *data, dword len)
{
    if(id <= 0 || id >= Q30_MAX_SFX)
        return;

    zq255.ogg_sfx[id].assign(data, data + len);
}

void q30_sfx_named(int id, const std::string &name)
{
    if(!name.empty())
        zq255.sfx_names[id] = name;
}

void q30_sfx_counted(int count) { zq255.sfx_count = count; }
void q30_tunes_held(int most) { zq255.tune_limit = most; }

// The player borrows a free low slot so a byte-sized screen field can name a sound past
// 255. ZQuest doesn't play these sounds, and borrowing would change the quest's sounds.
int q30_sfx_alias(int high)
{
    (void)high;
    return 0;
}

void q30_sfx_finish_aliases() {}

void q30_tunes_clear()
{
    for(size_t i = 0; i < zq255.high_tunes.size(); ++i)
        zq255.high_tunes[i].reset();

    zq255.high_tunes.clear();
    zq255.tune_titles.clear();
}

void q30_tune_titled(int index, const std::string &title)
{
    if(!title.empty())
        zq255.tune_titles[index] = title;
}

void q30_store_tune(int index, const char *title, long start, long loop_start, long loop_end, short loop, short volume, byte flags, byte format, void *midi)
{
    if(index < MAXCUSTOMTUNES)
        return;

    size_t at = (size_t)(index - MAXCUSTOMTUNES);

    if(at >= zq255.high_tunes.size())
        zq255.high_tunes.resize(at + 1);

    zctune &t = zq255.high_tunes[at];
    strncpy(t.title, title ? title : "", sizeof(t.title) - 1);
    t.title[sizeof(t.title) - 1] = 0;
    t.start = start;
    t.loop_start = loop_start;
    t.loop_end = loop_end;
    t.loop = loop;
    t.volume = volume;
    t.flags = flags;
    t.format = format;
    t.data = midi;
}

// ---- scripts (the player's ffscript.cpp) ---------------------------------------------

struct Zasm30Literal
{
    std::string str;
    std::vector<long> vec;
};

ffscript *zasm30_stream = NULL;
std::map<const ffscript *, Zasm30Literal> zasm30_literals;
std::vector<std::map<int, long> > zasm30_inst_inits;
std::vector<std::set<int> > zasm30_inst_exports;
long zasm30_ffscript_version = 0;

void zasm30_reset()
{
    delete [] zasm30_stream;
    zasm30_stream = NULL;
    zasm30_literals.clear();
    zasm30_inst_inits.clear();
    zasm30_inst_exports.clear();
}

void zasm30_clear_screen_scripts() { zq255.screen_scripts.clear(); }

void zasm30_set_screen_script(int index, word script, const long *initd)
{
    put_ref(zq255.screen_scripts, index, script, initd);
}

void zasm30_set_screen_preload(int) {}     // (the player's store; ZQuest keeps the byte in zqn_255_maps.cpp)
