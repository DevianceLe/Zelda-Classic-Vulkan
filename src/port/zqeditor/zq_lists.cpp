// ZQuest's list windows for 2.55 and 3.0 quests (Dear ImGui, zq_lists.h): items, weapon sprites, enemies, DMaps,
// sounds and MIDIs. A port of upstream's (src/zq/dialog/info_lister.cpp) and of its sprite window
// (src/zq/dialog/spritedata.cpp): the list by name or by number, a picture that moves as in the game, what matters
// about the entry, copy and paste (of an item also in parts), save and load, and in 3.0 quests whose files can hold
// more than 256 items and sprites new ones, deleting and moving them. Typing finds an entry.
//
// What an entry is made of stays with its own editor (zq_record_editor.cpp, zq_music_editor.cpp's neighbours and
// 2.53's dialogs); items and enemies are whole records here.
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0, GPL; no jwin or Allegro code).

#include "precompiled.h" //always first

#include <chrono>
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_misc.h"
#include "zc_custom.h"
#include "qst.h"
#include "tiles.h"
#include "zsys.h"
#include "zcport/ui.h"
#include "zq_ask.h"
#include "zq_compile.h"
#include "zq_imgui_fit.h"
#include "zq_item_names.h"
#include "zq_lists.h"
#include "zq_options.h"
#include "zq_q255_store.h"
#include "zq_sounds.h"
#include "zq_sprites.h"
#include "zq_tape.h"
#include "zq_tiles.h"
#include "zq_writers.h"

#include <imgui.h>

extern bool saved;
extern wpndata *wpnsbuf;

bool zq255_quest_is_newer();                                                            // q255_store_zq.cpp
bool zq255_item_record(int i, std::vector<byte> &rec, int *version);                    // zqw_items.cpp
bool zq255_items_set(const std::map<int, std::vector<byte> > &recs, int count, std::string &why);
int zq255_items_version(int *count);
int zq255_item_limit();
bool zq255_guy_record(int i, std::vector<byte> &rec, int *version);                     // zqw_guys.cpp
bool zq255_guy_commit(int i, const std::vector<byte> &rec, std::string &why);
bool zq255_copy_dmap(int dest, int src);                                                // zq_record_editor.cpp
bool zq255_clear_dmap(int i, std::string &why);
bool zq_edit_item_newer(int index, bool *shown);
bool zq_newer_one_file(bool item, int index, bool saving);                              // zq_files.cpp
bool zq_sprite_one_file(int index, bool saving);
void zq_dmap_picture(BITMAP *dest, int dmap);                                           // zquest.cpp
void editdmap(int index);
void edit_enemydata(int index);                                                         // zq_custom.cpp

namespace
{

// ---- pictures ---------------------------------------------------------------------------------------

const int BOX = 96;                     // a tile picture's side
const int MAP_W = 160, MAP_H = 96;      // a DMap's (80 x 48, twice as large)

struct Pic
{
    int tile, cset, flip, frames, speed, delay, skip_x, skip_y, flash;
    int dmap;                           // its map instead (-1: none)

    Pic() : tile(0), cset(0), flip(0), frames(0), speed(0), delay(0), skip_x(0), skip_y(0), flash(-1), dmap(-1) {}
};

unsigned shown_colour(const PALETTE &pal, int i)
{
#ifdef ZC_ENGINE
    const int r = pal[i].r, g = pal[i].g, b = pal[i].b;
#else
    const int r = (pal[i].r << 2) | (pal[i].r >> 4), g = (pal[i].g << 2) | (pal[i].g >> 4), b = (pal[i].b << 2) | (pal[i].b >> 4);
#endif
    return 0xFF000000u | (unsigned)b << 16 | (unsigned)g << 8 | (unsigned)r;
}

// The clock of the animations: 60ths of a second.
int ticks_since(const std::chrono::steady_clock::time_point &from)
{
    return (int)(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - from).count() * 60 / 1000);
}

// upstream's TileFrame: the first frame stays longer by the delay
int frame_at(const Pic &p, int t)
{
    if(p.frames < 2)
        return 0;

    const int sp = (std::max)(p.speed, 1), wait = (std::max)(p.delay, 0), c = t % (p.frames * sp + wait);
    return c < sp + wait ? 0 : 1 + (c - sp - wait) / sp;
}

bool flash_at(const Pic &p, int t) { return p.flash >= 0 && (t & 8); }

// Game thread.
void draw(const Pic &p, int t, std::vector<unsigned> &px)
{
    const bool map = p.dmap >= 0;
    const int w = map ? MAP_W : BOX, h = map ? MAP_H : BOX;
    const int tw = (std::min)((std::max)(p.skip_x, 0) + 1, 16), th = (std::min)((std::max)(p.skip_y, 0) + 1, 16);
    const int sw = map ? MAP_W / 2 : tw * 16, sh = map ? MAP_H / 2 : th * 16;
    px.assign((size_t)w * h, 0);
    BITMAP *b = create_bitmap_ex(8, sw, sh);

    if(!b)
        return;

    clear_to_color(b, 0);

    if(map)
        zq_dmap_picture(b, p.dmap);
    else if(p.tile)
    {
        int tile = p.tile + frame_at(p, t) * tw;
        tile += (tile / TILES_PER_ROW - p.tile / TILES_PER_ROW) * (th - 1) * TILES_PER_ROW;

        for(int y = 0; y < th; ++y)
            for(int x = 0; x < tw; ++x)
            {
                const int k = tile + x + y * TILES_PER_ROW;

                if(k >= 0 && k < NEWMAXTILES)
                    overtile16(b, k, x * 16, y * 16, flash_at(p, t) ? p.flash : p.cset, p.flip);
            }
    }

    PALETTE pal;
    get_palette(pal);
    // as large as it fits, in the middle
    const float s = (std::min)((float)w / sw, (float)h / sh);
    const int ox = (int)((w - sw * s) / 2), oy = (int)((h - sh * s) / 2);

    for(int y = 0; y < h; ++y)
        for(int x = 0; x < w; ++x)
        {
            const int fx = (int)((x - ox) / s), fy = (int)((y - oy) / s);

            if(x < ox || y < oy || fx >= sw || fy >= sh)
                continue;

            const int i = b->line[fy][fx];
            px[(size_t)y * w + x] = i || map ? shown_colour(pal, i) : 0;
        }

    destroy_bitmap(b);
}

struct Shown                            // a picture on its way to the window
{
    std::vector<unsigned> px;
    bool fresh, map;
    ImTextureData *tex[2];              // a tile's, a DMap's

    Shown() : fresh(false), map(false) { tex[0] = tex[1] = NULL; }
};

void show_picture(Shown &s, float scale)
{
    ImTextureData *&tex = s.tex[s.map ? 1 : 0];
    const int w = s.map ? MAP_W : BOX, h = s.map ? MAP_H : BOX;

    if(!tex)
    {
        tex = IM_NEW(ImTextureData)();
        tex->Create(ImTextureFormat_RGBA32, w, h);
        ImGui::RegisterUserTexture(tex);
        s.fresh = true;
    }

    if(s.fresh && s.px.size() == (size_t)w * h)
    {
        memcpy(tex->GetPixels(), &s.px[0], s.px.size() * 4);

        if(tex->Status == ImTextureStatus_OK || tex->Status == ImTextureStatus_WantUpdates)
            ImTextureDataQueueUpload(tex, 0, 0, w, h);

        s.fresh = false;
    }

    const ImVec2 at = ImGui::GetCursorScreenPos(), size(w * scale, h * scale);
    ImDrawList *d = ImGui::GetWindowDrawList();
    d->AddRectFilled(at, ImVec2(at.x + size.x, at.y + size.y), ImGui::GetColorU32(ImGuiCol_FrameBg));
    ImGui::Image(tex->GetTexRef(), size);
    d->AddRect(at, ImVec2(at.x + size.x, at.y + size.y), ImGui::GetColorU32(ImGuiCol_Border));
}

// ---- what the lists hold --------------------------------------------------------------------------------

std::string text_of(const Tape &t, const char *key)
{
    const TapeField *f = t.find(key);
    std::string s = f ? std::string(f->bytes.begin(), f->bytes.end()) : std::string();
    return s.c_str();
}

int64_t first_of(const Tape &t, const char *a, const char *b, const char *c = NULL)
{
    const char *const k[3] = { a, b, c };

    for(int i = 0; i < 3; ++i)
        if(k[i])
            if(const TapeField *f = t.find(k[i]))
                return f->value;

    return 0;
}

std::string script_text(int type, int64_t slot)
{
    if(!slot)
        return "(None)";

    const std::map<int, std::string> &names = zq_slot_names(type);
    const std::map<int, std::string>::const_iterator it = names.find((int)slot - zq_slot_type(type).offset);
    char n[24];
    snprintf(n, sizeof(n), " (%d)", (int)slot);
    return (it == names.end() || it->second.empty() ? std::string("<no script>") : it->second) + n;
}

std::string line(const char *what, int n)
{
    char b[96];
    snprintf(b, sizeof(b), "%s: %d\n", what, n);
    return b;
}

std::string blank_name(int i)
{
    char b[16];
    snprintf(b, sizeof(b), "zz%04d", i);
    return b;
}

FILE *g_test;                           // -qst-lists-test: what is refused goes there, no window opens

bool refused(const char *what, const std::string &why)
{
    if(g_test)
        fprintf(g_test, "  %s: refused: %s\n", what, why.c_str());
    else
        zq_tell(what, "This can't be done: " + why + ".");

    return false;
}

// -- items --

typedef std::map<int, std::vector<byte> > Records;

int item_count()
{
    int n = 0;
    return zq255_items_version(&n) ? n : 0;
}

bool item_tape(int i, Tape &t, int &v)
{
    std::vector<byte> rec;

    if(!zq255_item_record(i, rec, &v) || rec.empty())
        return false;

    TapeParser p(&rec[0], rec.size(), 0, &t);
    return zq_tape_item(p, v);
}

std::vector<byte> item_bytes(const Tape &t, int v)
{
    Tape out;
    TapeParser p(&t, &out);
    zq_tape_item(p, v);
    std::vector<byte> rec;
    out.encode(rec);
    return rec;
}

void set_number(Tape &t, const char *key, int64_t value)
{
    if(TapeField *f = t.find(key))
        f->value = value;
}

// A blank item, as upstream's itemdata starts out.
std::vector<byte> blank_item(int v, const std::string &name)
{
    const Tape empty;
    Tape t;
    TapeParser p(&empty, &t);
    zq_tape_item(p, v);
    static const struct { const char *key; int value; } start[] =
    {
        { "fam_type", 1 }, { "count", -1 }, { "playsound", WAV_SCALE }, { "pickup_litem_level", -1 }, { "moveflags", 3 },
        { "wd.lifttime", 16 }, { "wd.lifthei", 80000 }, { "wd.pierce", -1 }
    };

    for(size_t i = 0; i < sizeof(start) / sizeof(start[0]); ++i)
        set_number(t, start[i].key, start[i].value);

    set_number(t, "family", itype_misc);

    if(TapeField *f = t.find("name"))
        f->bytes.assign(name.begin(), name.end());

    return item_bytes(t, v);
}

bool items_put(const Records &recs, int count)
{
    std::string why;

    if(!zq255_items_set(recs, count, why))
        return refused("Items", why);

    saved = false;
    return true;
}

// Before item version 67 an item's name isn't in its record.
void name_item(int i, const std::string &name)
{
    if(i < ITEMCNT)
    {
        memset(item_string[i], 0, 64);
        memcpy(item_string[i], name.c_str(), (std::min)(name.size(), (size_t)63));
    }
}

std::string item_name(int i) { return zq_item_name(i); }

void item_about(int i, std::string &text, Pic &pic)
{
    Tape t;
    int v = 0;

    if(!item_tape(i, t, v))
        return;

    const std::string shown = text_of(t, "display_name");
    const int cs = (int)t.get("csets"), override_flags = (int)t.get("override"), type = (int)t.get("family");
    char b[200];
    text = zq_item_name(i) + "\n" + (shown.empty() ? "[No Display Name]" : shown) + "\n";
    snprintf(b, sizeof(b), "#%d\nPower: %d\nLevel: %d\nType: %.100s (%d)\nCSet: %d\n", i, (int)t.get("power"), (int)t.get("fam_type"),
             q30_itemclass_name(type), type, cs & 15);
    text += b;
    text += "Scripts:\nAction: " + script_text(ZQS_ITEM, first_of(t, "sc.action.script", "script"));
    text += "\nPickup: " + script_text(ZQS_ITEM, first_of(t, "sc.pickup.script", "collect_script"));
    text += "\nSprite: " + script_text(ZQS_ITEMSPRITE, first_of(t, "sc.sprite.script", "sprite_script"));
    text += "\nWeapon: " + script_text(ZQS_LWEAPON, first_of(t, "wd.sc.script", "wd.script", "w.script")) + "\n";
    pic.tile = (int)t.get("tile");
    pic.cset = cs & 15;
    pic.frames = (int)t.get("frames");
    pic.speed = (int)t.get("speed");
    pic.delay = (int)t.get("delay") * pic.speed;
    pic.skip_x = override_flags & 1 ? (int)t.get("tilew") - 1 : 0;
    pic.skip_y = override_flags & 2 ? (int)t.get("tileh") - 1 : 0;
    pic.flash = (int)t.get("misc") & 1 ? cs >> 4 : -1;
}

bool item_edit(int i)
{
    const int count = item_count();
    bool shown = false;

    if(i < count)
        return zq_edit_item_newer(i, &shown);

    // a new one is there only when its window was left with OK
    Records recs;
    recs[i] = blank_item(zq255_items_version(NULL), blank_name(i));
    const bool was_saved = saved;

    if(!items_put(recs, count + 1))
        return false;

    if(zq_edit_item_newer(i, &shown))
        return true;

    items_put(Records(), count);
    saved = was_saved;
    return false;
}

bool item_paste(int to, int from)
{
    const int count = item_count(), v = zq255_items_version(NULL);
    Records recs;

    if(!zq255_item_record(from, recs[to], NULL))
        return refused("Items", "there is no such item any more");

    if(!items_put(recs, (std::max)(count, to + 1)))
        return false;

    if(v < 67 && zq_ui_profile_gen() >= 0x300)      // (2.55's paste leaves the name)
        name_item(to, zq_item_name(from));

    return true;
}

bool item_clear(int i)
{
    const int v = zq255_items_version(NULL);
    Records recs;
    recs[i] = blank_item(v, blank_name(i));

    if(!items_put(recs, item_count()))
        return false;

    if(v < 67)
        name_item(i, blank_name(i));

    return true;
}

bool item_remove(int i)
{
    const int count = item_count();
    Records recs;

    for(int k = i; k + 1 < count; ++k)
        if(!zq255_item_record(k + 1, recs[k], NULL))
            return refused("Items", "an item doesn't read");

    return items_put(recs, count - 1);
}

bool item_swap(int a, int b)
{
    Records recs;
    return zq255_item_record(a, recs[b], NULL) && zq255_item_record(b, recs[a], NULL) && items_put(recs, item_count());
}

bool item_file(int i, bool saving) { return zq_newer_one_file(true, i, saving); }

// Upstream's advanced paste: what each part takes of the other item. Keys apart by spaces; "x*": all that start so.
struct Part
{
    const char *name, *keys;
    unsigned flags;                     // of the item's own
};

const Part g_parts[20] =
{
    { "Name", "name", 0 },
    { "Display Name", "display_name", 0 },
    { "Itemclass", "family", 0 },
    { "Equipment Item", "", 0x1 },
    { "Attributes (with Level and Power)", "fam_type power misc1 misc2 misc3 misc4 misc5 misc6 misc7 misc8 misc9 misc10", 0 },
    { "Generic Flags", "", 0x2 | 0x02000000 | 0x04000000 | 0x10000000 | 0x20000000 },
    { "Flags (the 15 of its type)", "", 0x10 | 0x20 | 0x007FFC00 },
    { "Use Costs", "cost0 cost1 costctr0 costctr1 costtimer0 costtimer1", 0x01000000 | 0x08000000 | 0x8 },
    { "Use SFX", "usesound usesound2", 0 },
    { "Pickup", "count amount setmax max playsound pickup_hearts", 0x40 | 0x200 | 0x4 },
    { "Pickup Strings", "pstring psflags", 0 },
    { "Pickup Flags", "pickup pickupflag", 0 },
    { "Weapon Data", "wd.* w.* burnspr* lightrad* weaprange weapduration pattern*", 0 },
    { "Graphics", "tile csets frames speed delay misc", 0 },
    { "Tile Mod", "ltm", 0 },
    { "Sprites", "wpn0 wpn1 wpn2 wpn3 wpn4 wpn5 wpn6 wpn7 wpn8 wpn9 wd.burnspr* wd.lightrad* wd.lightofs* burnspr* lightrad*", 0 },
    { "Item Size", "override hxofs hyofs hxsz hysz hzsz xofs yofs tilew tileh", 0 },
    { "Weapon Size", "wd.override wd.hxofs wd.hyofs wd.hxsz wd.hysz wd.hzsz wd.xofs wd.yofs wd.tilew wd.tileh "
                     "w.override w.hxofs w.hyofs w.hxsz w.hysz w.hzsz w.xofs w.yofs w.tilew w.tileh", 0 },
    { "Item Scripts (with Constant Script)", "sc.* script collect_script initd* inita* sprite_script s.inita*", 0x00800000 },
    { "Weapon Script", "wd.sc.* wd.script wd.initd* w.script w.initd* w.inita*", 0 }
};

bool key_in(const std::string &key, const char *keys)
{
    for(const char *k = keys; *k; )
    {
        const char *e = strchr(k, ' ');
        const std::string one = e ? std::string(k, e - k) : std::string(k);

        if(!one.empty() && one[one.size() - 1] == '*' ? key.compare(0, one.size() - 1, one, 0, one.size() - 1) == 0 : key == one)
            return true;

        k += one.size() + (e ? 1 : 0);
    }

    return false;
}

void take_bits(Tape &to, const Tape &from, const char *key, int64_t bits)
{
    TapeField *a = to.find(key);
    const TapeField *b = from.find(key);

    if(a && b)
        a->value = (a->value & ~bits) | (b->value & bits);
}

bool take_parts(int to, int from, const bool on[20]);

bool item_paste_parts(int to, int from)
{
    static bool on[20];
    ZqAsk a;
    a.title = "Advanced Paste";
    a.text = "What '" + zq_item_name(to) + "' takes from '" + zq_item_name(from) + "':";

    for(int i = 0; i < 20; ++i)
    {
        const ZqAskCheck c = { g_parts[i].name, on[i] };
        a.checks.push_back(c);
    }

    a.buttons.push_back("OK");
    a.buttons.push_back("Cancel");

    if(zq_ask(a) != 0)
        return false;

    for(int i = 0; i < 20; ++i)
        on[i] = a.checks[i].on;

    return take_parts(to, from, on);
}

bool take_parts(int to, int from, const bool on[20])
{
    Tape t, f;
    int v = 0;

    if(!item_tape(to, t, v) || !item_tape(from, f, v))
        return refused("Items", "an item doesn't read");

    for(int i = 0; i < 20; ++i)
    {
        if(!on[i])
            continue;

        // (a script brings as many arguments and values as it has)
        std::vector<TapeField> kept;

        for(size_t k = 0; k < t.f.size(); ++k)
            if(!key_in(t.f[k].key, g_parts[i].keys))
                kept.push_back(t.f[k]);

        for(size_t k = 0; k < f.f.size(); ++k)
            if(key_in(f.f[k].key, g_parts[i].keys))
                kept.push_back(f.f[k]);

        t.f.swap(kept);
        take_bits(t, f, "flags", g_parts[i].flags);

        if(i == 15)     // the burning sprites' switches
        {
            take_bits(t, f, "wd.wflags", 0x200);
            take_bits(t, f, "wd.flags", 1);
            take_bits(t, f, "flags", 0x40000000);
        }
    }

    Records recs;
    recs[to] = item_bytes(t, v);

    if(!items_put(recs, item_count()))
        return false;

    if(on[0] && v < 67)
        name_item(to, zq_item_name(from));

    return true;
}

// -- weapon sprites --

void sprite_about(int i, std::string &text, Pic &pic)
{
    const wpndata &w = wpnsbuf[i];
    pic.tile = (int)w.tile;
    pic.cset = w.csets & 15;
    pic.flip = w.misc >> 2 & 3;
    pic.frames = w.frames;
    pic.speed = w.speed;
    text = zq_sprite_name(i) + "\n" + line("CSet", pic.cset) + line("Flip", pic.flip) + line("Frames", pic.frames) + line("Speed", pic.speed);
}

bool sprite_paste(int to, int from)
{
    wpnsbuf[to] = wpnsbuf[from];

    if(zq_ui_profile_gen() >= 0x300 || to >= WPNCNT)
        zq_set_sprite_name(to, zq_sprite_name(from));

    saved = false;
    return true;
}

bool sprite_clear(int i)
{
    wpnsbuf[i] = wpndata();
    zq_set_sprite_name(i, i < WPNCNT ? zq_default_sprite_name(i) : blank_name(i));
    saved = false;
    return true;
}

bool sprite_remove(int i)
{
    const int count = zq_sprite_count();

    for(int k = i; k + 1 < count; ++k)
    {
        wpnsbuf[k] = wpnsbuf[k + 1];
        zq_set_sprite_name(k, zq_sprite_name(k + 1));
    }

    wpnsbuf[count - 1] = wpndata();
    zq_set_sprite_name(count - 1, count - 1 < WPNCNT ? zq_default_sprite_name(count - 1) : std::string());
    saved = false;
    return true;
}

bool sprite_swap(int a, int b)
{
    const std::string name = zq_sprite_name(a);
    std::swap(wpnsbuf[a], wpnsbuf[b]);
    zq_set_sprite_name(a, zq_sprite_name(b));
    zq_set_sprite_name(b, name);
    saved = false;
    return true;
}

// -- enemies --

int enemy_count() { return eMAXGUYS; }
std::string enemy_name(int i) { return i >= 0 && i < eMAXGUYS && guy_string[i] ? guy_string[i] : ""; }

bool enemy_hidden(int i)
{
    const char *old = i < OLDMAXGUYS ? old_guy_string[i] : NULL;
    return i < eOCTO1S || (old && *old && old[strlen(old) - 1] == ' ');
}

void enemy_about(int i, std::string &text, Pic &pic)
{
    const guydata &g = guysbuf[i];
    std::vector<byte> rec;
    Tape t;
    int v = 0;

    if(zq255_guy_record(i, rec, &v) && !rec.empty())
    {
        TapeParser p(&rec[0], rec.size(), 0, &t);
        zq_tape_guy(p, v);
    }

    const std::map<int, Q30ScriptRef>::const_iterator s = zq255.guy_script.find(i), w = zq255.guy_weapon_script.find(i);
    const int drop = g.item_set;
    text = enemy_name(i) + "\n";
    text += line("#", i);
    text.erase(text.size() - std::to_string(i).size() - 3, 2);      // "#20"
    text += line("Old Tile", (int)g.tile) + line("Special Tile", (int)g.s_tile) + line("New Tile", (int)g.e_tile) + line("HP", g.hp) +
            line("Damage", g.dp) + line("W. Damage", g.wdp);
    text += std::string("Family: ") + q30_enemyclass_name(g.family) + "\n";
    text += std::string("Drop: ") + (drop >= 0 && drop < MAXITEMDROPSETS ? item_drop_sets[drop].name : "?") + "\n";
    text += "Script: " + script_text(ZQS_NPC, s == zq255.guy_script.end() ? 0 : s->second.script);
    text += "\nW. Script: " + script_text(ZQS_EWEAPON, w == zq255.guy_weapon_script.end() ? 0 : w->second.script) + "\n";
    const int flags = (int)t.get("sizeflags");
    pic.tile = (int)(get_bit(quest_rules, qr_NEWENEMYTILES) ? g.e_tile : g.tile) + efrontfacingtile(i);
    pic.cset = g.cset & 15;
    pic.skip_x = flags & 1 ? (int)t.get("txsz") - 1 : 0;
    pic.skip_y = flags & 2 ? (int)t.get("tysz") - 1 : 0;
}

bool enemy_edit(int i)
{
    edit_enemydata(i);
    return true;
}

bool enemy_paste(int to, int from)
{
    std::vector<byte> rec;
    std::string why = "there is no such enemy";

    if(!zq255_guy_record(from, rec, NULL) || !zq255_guy_commit(to, rec, why))
        return refused("Enemies", why);

    saved = false;
    return true;
}

bool enemy_file(int i, bool saving) { return zq_newer_one_file(false, i, saving); }

// -- DMaps --

int dmap_count() { return MAXDMAPS; }
std::string dmap_name(int i) { return DMaps[i].name; }

void dmap_about(int i, std::string &text, Pic &pic)
{
    text = std::string(DMaps[i].name) + "\n" + line("Map", DMaps[i].map + 1) + line("Level", DMaps[i].level);
    pic.dmap = i;
}

bool dmap_edit(int i)
{
    editdmap(i);
    return true;
}

bool dmap_paste(int to, int from)
{
    if(!zq255_copy_dmap(to, from))
        return refused("DMaps", "this quest's DMaps can't be copied");

    saved = false;
    return true;
}

bool dmap_clear(int i)
{
    std::string why;

    if(!zq255_clear_dmap(i, why))
        return refused("DMaps", why);

    saved = false;
    return true;
}

// -- sounds and MIDIs (zq_sounds.cpp) --

void sound_about(int i, std::string &text, Pic &) { text = zq_sound_name(i) + "\n" + zq_sound_about(i); }

std::string midi_name(int i)
{
    const zctune *m = zq_tune(i);

    if(!m || !m->data)
        return "(Empty)";

    const std::string title = zq_tune_title(i);
    return title.empty() || title[0] == ' ' ? "zzUntitled" : title;      // (upstream's)
}

void midi_about(int i, std::string &text, Pic &)
{
    static const zctune none;
    const zctune *const there = zq_tune(i), &m = there ? *there : none;
    text = line("Index", i) + line("Volume", m.volume) + "Loop: " + (m.loop ? "On" : "Off") + "\n" + line("Start", (int)m.start) +
           line("Loop Start", (int)m.loop_start) + line("Loop End", (int)m.loop_end) + "Title: " + zq_tune_title(i) + "\n";
}

// ---- the kinds -----------------------------------------------------------------------------------------

struct Kind
{
    const char *key;                    // its settings', upstream's
    const char *title, *one, *fresh;    // "Select Item", "Item", "<New Item>"
    bool alpha;                         // by name, unless set otherwise
    int first;                          // its lowest number
    int none;                           // the number "(None)" goes by (-1: its own, ZQL_NONE)
    int (*count)();                     // how many there are, from first on
    int (*limit)();                     // how many there can be (NULL: as many as there are)
    std::string (*name)(int i);
    bool (*hidden)(int i);
    void (*about)(int i, std::string &text, Pic &pic);
    bool (*edit)(int i);                // these are true when something changed
    bool (*paste)(int to, int from);
    bool (*paste_parts)(int to, int from);
    bool (*clear)(int i);
    bool (*remove)(int i);
    bool (*swap)(int a, int b);
    bool (*file)(int i, bool saving);
    bool (*empty)(int i);
    int (*clean)();                     // the empty ones go; how many there were
};

const Kind g_kinds[ZQL_KINDS] =
{
    { "itemdata", "Select Item", "Item", "<New Item>", true, 0, ZQL_NONE, item_count, zq255_item_limit, item_name, NULL, item_about, item_edit,
      item_paste, item_paste_parts, item_clear, item_remove, item_swap, item_file, NULL, NULL },
    { "spritedata", "Select Sprite", "Sprite", "<New Sprite>", true, 0, ZQL_NONE, zq_sprite_count, zq_sprite_limit, zq_sprite_name, NULL, sprite_about,
      zq_edit_sprite, sprite_paste, NULL, sprite_clear, sprite_remove, sprite_swap, zq_sprite_one_file, NULL, NULL },
    { "enemydata", "Select Enemy", "Enemy", NULL, true, 0, 0, enemy_count, NULL, enemy_name, enemy_hidden, enemy_about, enemy_edit, enemy_paste, NULL,
      NULL, NULL, NULL, enemy_file, NULL, NULL },
    { "dmap", "Select DMap", "DMap", NULL, false, 0, ZQL_NONE, dmap_count, NULL, dmap_name, NULL, dmap_about, dmap_edit, dmap_paste, NULL, dmap_clear,
      NULL, NULL, NULL, NULL, NULL },
    { "sfxdata", "Select SFX", "SFX", "<New SFX>", true, 1, 0, zq_sound_count, zq_sound_limit, zq_sound_name, NULL, sound_about, zq_sound_edit,
      zq_sound_copy, NULL, zq_sound_clear, zq_sound_remove, zq_sound_swap, zq_sound_one_file, zq_sound_empty, zq_sounds_clean_up },
    { "mididata", "Select MIDI", "MIDI", NULL, false, 1, 0, zq_tune_limit, NULL, midi_name, NULL, midi_about, zq_tune_edit, zq_tune_copy, NULL,
      zq_tune_clear, NULL, NULL, NULL, NULL, NULL }
};

// "items", "item" (SFX is both)
std::string called(const Kind &k, bool many)
{
    if(!strcmp(k.one, "SFX"))
        return k.one;

    std::string s = k.one;

    for(size_t i = 0; i < s.size(); ++i)
        s[i] = (char)tolower((unsigned char)s[i]);

    return many ? s + "s" : s;
}

struct Kept                             // of a kind, from one opening to the next
{
    int sel, copied;                    // -1: none

    Kept() : sel(-1), copied(-1) {}
};

Kept g_kept[ZQL_KINDS];

bool by_name(int kind)
{
    char k[64];
    snprintf(k, sizeof(k), "lister_%s_alphabetized", g_kinds[kind].key);
    return get_config_int("zquest", k, g_kinds[kind].alpha ? 1 : 0) != 0;
}

void set_by_name(int kind, bool on)
{
    char k[64];
    snprintf(k, sizeof(k), "lister_%s_alphabetized", g_kinds[kind].key);
    set_config_int("zquest", k, on ? 1 : 0);
}

// Whether its entries can be added, deleted and moved (3.0 quests whose files hold any number of them).
bool grows(int kind) { return g_kinds[kind].limit && g_kinds[kind].limit() > 256; }

// ---- the window ----------------------------------------------------------------------------------------

struct Entry
{
    int value;
    std::string name, label;
};

enum Act { ACT_NONE, ACT_OK, ACT_EDIT, ACT_COPY, ACT_PASTE, ACT_PARTS, ACT_CLEAR, ACT_DELETE, ACT_UP, ACT_DOWN, ACT_SAVE, ACT_LOAD, ACT_CLEAN };

struct ListEd
{
    bool open, close, focus, busy;
    int kind;
    bool picking, with_none, grows, has_empty;
    std::string title;
    std::vector<Entry> entries;
    int fresh;                          // the number of "<New ...>" (-1: not there)
    int sel, copied;
    bool alpha;
    std::string find, about, copied_name;
    int act;
    bool sort, looked_at, reveal;       // for the game thread: sort anew, another entry is picked; for the layer: scroll to it
    Shown pic;

    ListEd() : open(false), close(false), focus(false), busy(false), kind(0), picking(false), with_none(false), grows(false), has_empty(false), fresh(-1), sel(0), copied(-1),
               alpha(false), act(ACT_NONE), sort(false), looked_at(false), reveal(false) {}
};

ListEd g_l;

std::string lower(const std::string &s)
{
    std::string o = s;

    for(size_t i = 0; i < o.size(); ++i)
        o[i] = (char)tolower((unsigned char)o[i]);

    return o;
}

struct ByName
{
    bool operator()(const Entry &a, const Entry &b) const
    {
        const std::string x = lower(a.name), y = lower(b.name);
        return x != y ? x < y : a.value < b.value;
    }
};

// Game thread: the entries, in the order shown.
void collect(int kind, bool picking, bool with_none, bool grow, bool alpha, int most, std::vector<Entry> &out, int &fresh)
{
    const Kind &k = g_kinds[kind];
    const int count = k.count();
    char b[24];
    out.clear();
    fresh = -1;

    for(int i = k.first; i < k.first + count; ++i)
    {
        if((k.hidden && k.hidden(i)) || (most && i >= most))
            continue;

        Entry e;
        e.value = i;
        e.name = k.name(i);
        snprintf(b, sizeof(b), grow ? " (%04d)" : " (%03d)", i);
        e.label = e.name + b;
        out.push_back(e);
    }

    if(alpha)
        std::sort(out.begin(), out.end(), ByName());

    Entry e;

    if(with_none)
    {
        e.value = k.none;
        e.name = e.label = "(None)";
        out.insert(out.begin(), e);
    }

    if(!picking && grow && count < k.limit())
    {
        fresh = e.value = k.first + count;
        snprintf(b, sizeof(b), " (%04d)", fresh);
        e.name = k.fresh;
        e.label = e.name + b;
        out.push_back(e);
    }
}

bool found(const ListEd &e, const Entry &x) { return e.find.empty() || lower(x.label).find(e.find) != std::string::npos; }

// The entries that match what was typed.
void matching(const ListEd &e, std::vector<int> &at)
{
    at.clear();

    for(size_t i = 0; i < e.entries.size(); ++i)
        if(found(e, e.entries[i]))
            at.push_back((int)i);
}

int place(const ListEd &e, const std::vector<int> &at)
{
    for(size_t i = 0; i < at.size(); ++i)
        if(e.entries[at[i]].value == e.sel)
            return (int)i;

    return -1;
}

void go_to(ListEd &e, int value)
{
    if(value != e.sel)
        e.looked_at = true;

    e.sel = value;
    e.reveal = true;
}

bool is_entry(const ListEd &e) { return e.sel != e.fresh && e.sel >= g_kinds[e.kind].first && !(e.with_none && e.sel == g_kinds[e.kind].none); }

// What can be done with the entry picked.
bool can(const ListEd &e, int act)
{
    const Kind &k = g_kinds[e.kind];
    const bool one = is_entry(e), copied = e.copied >= 0 && e.copied != e.sel && (one || (e.fresh >= 0 && e.sel == e.fresh));

    switch(act)
    {
    case ACT_OK: return e.picking;
    case ACT_EDIT: return one || (e.fresh >= 0 && e.sel == e.fresh);
    case ACT_COPY: return one && k.paste;
    case ACT_PASTE: return copied && k.paste;
    case ACT_PARTS: return copied && one && k.paste_parts && zq_ui_profile_gen() >= 0x300;
    case ACT_CLEAR: return one && k.clear;
    case ACT_DELETE: return one && e.grows && k.remove;
    case ACT_UP: return one && e.grows && k.swap && !e.alpha && e.sel > k.first;
    case ACT_DOWN: return one && e.grows && k.swap && !e.alpha && e.sel + 1 < (int)e.entries.size() + k.first - (e.fresh >= 0 ? 1 : 0) - (e.with_none ? 1 : 0);
    case ACT_SAVE: case ACT_LOAD: return one && k.file;
    case ACT_CLEAN: return e.grows && k.clean && e.has_empty;
    }

    return false;
}

void want(ListEd &e, int act)
{
    if(can(e, act))
        e.act = act;
}

void button(ListEd &e, const char *label, int act, float w)
{
    ImGui::BeginDisabled(!can(e, act));

    if(ImGui::Button(label, ImVec2(w, 0)))
        e.act = act;

    ImGui::EndDisabled();
}

void menu_entry(ListEd &e, const char *label, const char *keys, int act)
{
    if(ImGui::MenuItem(label, keys, false, can(e, act)))
        e.act = act;
}

// Letters and digits typed find an entry; the rest are upstream's keys.
void keys(ListEd &e)
{
    const ImGuiIO &io = ImGui::GetIO();

    if(!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup) || ImGui::IsAnyItemActive())
        return;

    if(ImGui::IsKeyPressed(ImGuiKey_Escape, false))
    {
        if(e.find.empty())
            e.close = true;
        else
        {
            e.find.clear();
            e.reveal = true;
        }

        return;
    }

    if(io.KeyCtrl)
    {
        if(ImGui::IsKeyPressed(ImGuiKey_C, false)) want(e, ACT_COPY);
        else if(ImGui::IsKeyPressed(ImGuiKey_V, false)) want(e, io.KeyShift ? ACT_PARTS : ACT_PASTE);
        else if(ImGui::IsKeyPressed(ImGuiKey_A, false)) want(e, ACT_PARTS);
        else if(ImGui::IsKeyPressed(ImGuiKey_S, false)) want(e, ACT_SAVE);
        else if(ImGui::IsKeyPressed(ImGuiKey_L, false)) want(e, ACT_LOAD);

        return;
    }

    if(io.KeyAlt)
        return;

    if(ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false))
        want(e, e.picking ? ACT_OK : ACT_EDIT);

    if(ImGui::IsKeyPressed(ImGuiKey_Delete, false))
        want(e, e.grows ? ACT_DELETE : ACT_CLEAR);

    std::string typed;

    for(int i = 0; i < 26; ++i)
        if(ImGui::IsKeyPressed((ImGuiKey)(ImGuiKey_A + i), false))
            typed += (char)('a' + i);

    for(int i = 0; i < 10; ++i)
        if(ImGui::IsKeyPressed((ImGuiKey)(ImGuiKey_0 + i), false) || ImGui::IsKeyPressed((ImGuiKey)(ImGuiKey_Keypad0 + i), false))
            typed += (char)('0' + i);

    static const struct { ImGuiKey key; char c; } more[] = { { ImGuiKey_Space, ' ' }, { ImGuiKey_Period, '.' }, { ImGuiKey_Minus, '-' },
                                                             { ImGuiKey_Apostrophe, '\'' } };

    for(size_t i = 0; i < sizeof(more) / sizeof(more[0]); ++i)
        if(ImGui::IsKeyPressed(more[i].key, false) && (more[i].c != ' ' || !e.find.empty()))
            typed += more[i].c;

    const bool back = ImGui::IsKeyPressed(ImGuiKey_Backspace) && !e.find.empty();
    std::vector<int> at;

    if(!typed.empty() || back)
    {
        e.find += typed;

        if(back)
            e.find.erase(e.find.size() - 1);

        matching(e, at);

        if(!at.empty() && place(e, at) < 0)
            go_to(e, e.entries[at[0]].value);

        e.reveal = true;
        return;
    }

    int move = 0;
    const int page = 15;

    if(ImGui::IsKeyPressed(ImGuiKey_UpArrow)) move = -1;
    if(ImGui::IsKeyPressed(ImGuiKey_DownArrow)) move = 1;
    if(ImGui::IsKeyPressed(ImGuiKey_PageUp)) move = -page;
    if(ImGui::IsKeyPressed(ImGuiKey_PageDown)) move = page;
    if(ImGui::IsKeyPressed(ImGuiKey_Home)) move = -100000;
    if(ImGui::IsKeyPressed(ImGuiKey_End)) move = 100000;

    if(!move)
        return;

    matching(e, at);

    if(at.empty())
        return;

    const int now = place(e, at), to = now < 0 ? 0 : (std::min)((std::max)(now + move, 0), (int)at.size() - 1);
    go_to(e, e.entries[at[to]].value);
}

void list_part(ListEd &e, float w, float h)
{
    if(ImGui::BeginChild("list", ImVec2(w, h), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoNav))
    {
        std::vector<int> at;
        matching(e, at);

        if(at.empty())
            ImGui::TextDisabled("Nothing is called so.");

        const float row = ImGui::GetTextLineHeightWithSpacing();
        const int now = place(e, at);

        if(e.reveal)
        {
            // (not before the list has its size)
            if(now >= 0)
            {
                const float y = now * row, top = ImGui::GetScrollY(), high = ImGui::GetWindowHeight() - 2 * ImGui::GetStyle().WindowPadding.y;

                if(y < top || y + row > top + high || ImGui::IsWindowAppearing())
                    ImGui::SetScrollY((std::max)(0.0f, y - high / 2));
            }

            e.reveal = ImGui::IsWindowAppearing();
        }

        ImGuiListClipper clip;
        clip.Begin((int)at.size(), row);

        while(clip.Step())
            for(int i = clip.DisplayStart; i < clip.DisplayEnd; ++i)
            {
                const Entry &x = e.entries[at[i]];
                ImGui::PushID(x.value);

                if(ImGui::Selectable(x.label.empty() ? " " : x.label.c_str(), x.value == e.sel, ImGuiSelectableFlags_AllowDoubleClick))
                {
                    if(x.value != e.sel)
                    {
                        e.sel = x.value;
                        e.looked_at = true;
                    }

                    if(ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                        want(e, e.picking ? ACT_OK : ACT_EDIT);
                }

                if(ImGui::IsItemClicked(ImGuiMouseButton_Right))
                {
                    if(x.value != e.sel)
                    {
                        e.sel = x.value;
                        e.looked_at = true;
                    }

                    ImGui::PopID();
                    ImGui::OpenPopup("what");
                    ImGui::PushID(x.value);
                }

                ImGui::PopID();
            }

        if(ImGui::BeginPopup("what"))
        {
            const Kind &k = g_kinds[e.kind];
            menu_entry(e, "Copy", "Ctrl+C", ACT_COPY);

            if(k.paste_parts && zq_ui_profile_gen() >= 0x300)
                menu_entry(e, "Adv. Paste...", "Ctrl+A", ACT_PARTS);

            menu_entry(e, "Paste", "Ctrl+V", ACT_PASTE);

            if(k.clear)
                menu_entry(e, "Clear...", e.grows ? NULL : "Del", ACT_CLEAR);

            if(e.grows)
                menu_entry(e, "Delete...", "Del", ACT_DELETE);

            if(k.file)
            {
                menu_entry(e, "Save...", "Ctrl+S", ACT_SAVE);
                menu_entry(e, "Load...", "Ctrl+L", ACT_LOAD);
            }

            ImGui::EndPopup();
        }
    }

    ImGui::EndChild();
}

void list_layer(void *)
{
    ListEd &e = g_l;

    if(!e.open || e.busy)
        return;

    const Kind &k = g_kinds[e.kind];
    const float sc = zcui::scale(), ww = 640 * sc, wh = 520 * sc;
    zq_fit_next_window(ww, wh);

    if(e.focus)
    {
        ImGui::SetNextWindowFocus();
        e.focus = false;
        e.reveal = true;
    }

    bool open = true;

    if(ImGui::Begin((e.title + "###zqlist").c_str(), &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav))
    {
        zq_keep_window_inside(ww, wh);

        if(ImGui::Checkbox("Alphabetized", &e.alpha))
            e.sort = true;

        ImGui::SameLine(0, 24 * sc);

        if(e.find.empty())
            ImGui::TextDisabled("Type to find one");
        else
        {
            ImGui::Text("Find: %s", e.find.c_str());
            ImGui::SameLine();

            if(ImGui::SmallButton("x"))
            {
                e.find.clear();
                e.reveal = true;
            }
        }

        const float bottom = ImGui::GetFrameHeightWithSpacing(), left = ImGui::GetContentRegionAvail().x * 0.56f;
        list_part(e, left, -bottom);
        ImGui::SameLine();

        if(ImGui::BeginChild("about", ImVec2(0, -bottom), 0, ImGuiWindowFlags_NoNav))
        {
            const bool picture = e.kind == ZQL_ITEMS || e.kind == ZQL_SPRITES || e.kind == ZQL_ENEMIES || e.kind == ZQL_DMAPS;
            const float below = !e.grows || e.picking ? 0.0f :
                                2 * ImGui::GetFrameHeightWithSpacing() + ImGui::GetTextLineHeight() * 5 + ImGui::GetStyle().ItemSpacing.y;

            if(picture)
                show_picture(e.pic, sc);

            if(ImGui::BeginChild("text", ImVec2(0, below > 0 ? -below : 0), 0, ImGuiWindowFlags_NoNav))
            {
                ImGui::PushTextWrapPos(0);
                ImGui::TextUnformatted(e.about.c_str());

                if(k.paste)
                {
                    ImGui::Spacing();
                    ImGui::TextDisabled("Copied: %s", e.copied_name.empty() ? "(None)" : e.copied_name.c_str());
                }

                ImGui::PopTextWrapPos();
            }

            ImGui::EndChild();

            if(below > 0)
            {
                const int n = k.clean ? 4 : 3;
                const float w = (ImGui::GetContentRegionAvail().x - (n - 1) * ImGui::GetStyle().ItemSpacing.x) / n;

                if(k.clean)
                {
                    button(e, "Cleanup", ACT_CLEAN, w);
                    ImGui::SameLine();
                }

                button(e, "Delete", ACT_DELETE, w);
                ImGui::SameLine();
                button(e, "Up", ACT_UP, w);
                ImGui::SameLine();
                button(e, "Down", ACT_DOWN, w);
                ImGui::PushTextWrapPos(0);
                std::string many = called(k, true);
                many[0] = (char)toupper((unsigned char)many[0]);
                ImGui::TextDisabled("%s can be moved while the list isn't alphabetized. Moving or deleting them doesn't change what uses them: it "
                                    "then has the %s that got its number.", many.c_str(), called(k, false).c_str());
                ImGui::PopTextWrapPos();
            }
        }

        ImGui::EndChild();
        const float bw = 90 * sc;

        if(e.picking)
        {
            button(e, "OK", ACT_OK, bw);
            ImGui::SameLine();
        }

        button(e, "Edit", ACT_EDIT, bw);
        ImGui::SameLine();

        if(ImGui::Button(e.picking ? "Cancel" : "Done", ImVec2(bw, 0)))
            e.close = true;

        keys(e);
    }

    ImGui::End();

    if(!open)
        e.close = true;
}

// Game thread: after a change, and when another entry is picked.
void look(const Kind &k, int sel, int copied, bool entry, Pic &pic, std::string &about, std::string &copied_name)
{
    pic = Pic();
    about.clear();
    copied_name.clear();

    if(entry)
        k.about(sel, about, pic);

    if(copied >= k.first && copied < k.first + k.count())
        copied_name = k.name(copied);
}

bool any_empty(const Kind &k)
{
    for(int i = 0; k.empty && i < k.count(); ++i)
        if(k.empty(k.first + i))
            return true;

    return false;
}

int run(int kind, bool picking, const char *title, int start, bool with_none, int most)
{
    const Kind &k = g_kinds[kind];
    Kept &kept = g_kept[kind];
    const bool grow = grows(kind);
    bool alpha = by_name(kind);
    int fresh = -1;
    std::vector<Entry> entries;
    collect(kind, picking, with_none, grow, alpha, most, entries, fresh);

    if(entries.empty())
        return ZQL_CANCEL;

    bool has_empty = grow && any_empty(k);

    if(kept.copied >= k.first + k.count())
        kept.copied = -1;

    int sel = picking ? start : kept.sel;
    bool there = false;

    for(size_t i = 0; i < entries.size(); ++i)
        there |= entries[i].value == sel;

    if(!there)
        sel = entries[0].value;

    {
        zcui::Lock lock;

        if(g_l.open)
            return ZQL_CANCEL;

        const Shown pic = g_l.pic;
        g_l = ListEd();
        g_l.pic = pic;
        g_l.open = g_l.focus = g_l.looked_at = true;
        g_l.kind = kind;
        g_l.picking = picking;
        g_l.with_none = with_none;
        g_l.grows = grow;
        g_l.has_empty = has_empty;
        g_l.title = title ? title : k.title;
        g_l.entries.swap(entries);
        g_l.fresh = fresh;
        g_l.sel = sel;
        g_l.copied = kept.copied;
        g_l.alpha = alpha;
    }

    const int layer = zcui::add_layer(list_layer, NULL, 585);
    zcui::begin_session();
    int result = ZQL_CANCEL;
    Pic pic;
    std::chrono::steady_clock::time_point since = std::chrono::steady_clock::now();
    int frame = -1;
    bool flash = false;

    for(;;)
    {
        zcui::wait_frame(100);
        bool done, looked, sort, entry;
        int act;
        {
            zcui::Lock lock;
            done = g_l.close;
            act = done ? ACT_NONE : g_l.act;
            sort = g_l.sort;
            looked = g_l.looked_at;
            alpha = g_l.alpha;
            sel = g_l.sel;
            entry = is_entry(g_l);
            g_l.act = ACT_NONE;
            g_l.sort = g_l.looked_at = false;

            if(act != ACT_NONE && act != ACT_OK && act != ACT_COPY)
                g_l.busy = true;
        }

        if(done || !zcui::available())
            break;

        if(act == ACT_OK)
        {
            result = with_none && sel == k.none ? ZQL_NONE : sel;
            break;
        }

        if(sort)
            set_by_name(kind, alpha);

        const std::string name = entry ? k.name(sel) : std::string();
        char ask[400];
        bool changed = false;

        switch(act)
        {
        case ACT_COPY:
            kept.copied = sel;
            looked = true;
            break;

        case ACT_EDIT:
            changed = k.edit(sel);
            break;

        case ACT_PASTE:
            changed = k.paste(sel, kept.copied);
            break;

        case ACT_PARTS:
            changed = k.paste_parts(sel, kept.copied);
            break;

        case ACT_CLEAR:
        case ACT_DELETE:
        {
            ZqAsk a;
            a.title = std::string(act == ACT_CLEAR ? "Clear " : "Delete ") + k.one;

            if(act == ACT_CLEAR)
                snprintf(ask, sizeof(ask), "Clear %s #%d, '%.100s'?\nThis will reset it to blank.", k.one, sel, name.c_str());
            else
                snprintf(ask, sizeof(ask), "This will delete %s #%d, '%.100s'.\nAll %s after it move down by one; what uses them may need their new "
                         "numbers.", k.one, sel, name.c_str(), called(k, true).c_str());

            a.text = ask;
            a.buttons.push_back(act == ACT_CLEAR ? "Clear" : "Delete");
            a.buttons.push_back("Cancel");

            if(zq_ask(a) == 0)
                changed = act == ACT_CLEAR ? k.clear(sel) : k.remove(sel);

            if(changed && act == ACT_DELETE)
            {
                kept.copied = kept.copied == sel ? -1 : kept.copied > sel ? kept.copied - 1 : kept.copied;
                sel = (std::max)(k.first, (std::min)(sel, k.first + k.count() - 1));
            }

            break;
        }

        case ACT_CLEAN:
        {
            ZqAsk a;
            a.title = "Clear empty " + called(k, true) + "?";
            a.text = "This will delete every " + called(k, false) + " that has no sound.\nAll " + called(k, true) +
                     " after one of them move down; what uses them may need their new numbers.";
            a.buttons.push_back("Delete");
            a.buttons.push_back("Cancel");
            changed = zq_ask(a) == 0 && k.clean() > 0;

            if(changed)
            {
                kept.copied = -1;
                sel = (std::max)(k.first, (std::min)(sel, k.first + k.count() - 1));
            }

            break;
        }

        case ACT_UP:
        case ACT_DOWN:
        {
            const int to = act == ACT_UP ? sel - 1 : sel + 1;
            changed = k.swap(sel, to);

            if(changed)
            {
                kept.copied = kept.copied == sel ? to : kept.copied == to ? sel : kept.copied;
                sel = to;
            }

            break;
        }

        case ACT_SAVE:
        case ACT_LOAD:
            changed = k.file(sel, act == ACT_SAVE);
            break;
        }

        if(sort || changed)
            collect(kind, picking, with_none, grow, alpha, most, entries, fresh);

        if(changed)
            has_empty = grow && any_empty(k);

        if(looked || changed)
        {
            std::string about, copied_name;
            look(k, sel, kept.copied, sel != fresh && sel >= k.first && !(with_none && sel == k.none), pic, about, copied_name);
            since = std::chrono::steady_clock::now();
            frame = -1;
            zcui::Lock lock;
            g_l.about = about;
            g_l.copied_name = copied_name;
        }

        const int t = ticks_since(since);

        if(frame != frame_at(pic, t) || flash != flash_at(pic, t))
        {
            frame = frame_at(pic, t);
            flash = flash_at(pic, t);
            std::vector<unsigned> px;
            draw(pic, t, px);
            zcui::Lock lock;
            g_l.pic.px.swap(px);
            g_l.pic.map = pic.dmap >= 0;
            g_l.pic.fresh = true;
        }

        zcui::Lock lock;

        if(sort || changed)
        {
            g_l.entries.swap(entries);
            g_l.fresh = fresh;
            g_l.reveal = true;
        }

        if(changed)
        {
            g_l.sel = sel;
            g_l.has_empty = has_empty;
        }

        g_l.copied = kept.copied;

        if(g_l.busy)
        {
            g_l.busy = false;
            g_l.focus = true;
        }
    }

    zcui::end_session();
    zcui::remove_layer(layer);
    zcui::Lock lock;
    g_l.open = false;

    if(!picking)
        kept.sel = g_l.sel;

    return result;
}

// ---- a sprite's window -----------------------------------------------------------------------------------

struct SpriteEd
{
    bool open, close, accept, focus, busy, want_tile;
    int id;
    char name[64];
    wpndata w;
    Shown pic;

    SpriteEd() : open(false), close(false), accept(false), focus(false), busy(false), want_tile(false), id(0)
    {
        name[0] = 0;
        memset(&w, 0, sizeof(w));
    }
};

SpriteEd g_s;

void small_number(const char *label, byte &v, int most, const char *what)
{
    int n = v;
    ImGui::SetNextItemWidth(120 * zcui::scale());

    if(ImGui::InputInt(label, &n))
        v = (byte)(n < 0 ? 0 : n > most ? most : n);

    if(what)
        ImGui::SetItemTooltip("%s", what);
}

void a_flag(const char *label, byte &v, int bit)
{
    bool on = (v & bit) != 0;

    if(ImGui::Checkbox(label, &on))
        v = (byte)(on ? v | bit : v & ~bit);
}

void sprite_layer(void *)
{
    SpriteEd &e = g_s;

    if(!e.open || e.busy)
        return;

    const float sc = zcui::scale();
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if(e.focus)
    {
        ImGui::SetNextWindowFocus();
        e.focus = false;
    }

    char title[128];
    snprintf(title, sizeof(title), "Sprite %d: %s###zqsprite", e.id, e.name);
    bool open = true;

    if(ImGui::Begin(title, &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::SetNextItemWidth(300 * sc);
        ImGui::InputText("Name", e.name, sizeof(e.name));
        ImGui::BeginGroup();
        show_picture(e.pic, sc);

        if(ImGui::Button("Pick Tile..."))
            e.want_tile = true;

        ImGui::TextDisabled("Tile %d, CSet %d", (int)e.w.tile, e.w.csets & 15);
        ImGui::EndGroup();
        ImGui::SameLine(0, 16 * sc);
        ImGui::BeginGroup();
        byte flash = (byte)(e.w.csets >> 4);
        small_number("Flash CSet", flash, 15, NULL);
        e.w.csets = (byte)((e.w.csets & 15) | flash << 4);
        small_number("Animation Frames", e.w.frames, 255, "The number of frames in the animation");
        small_number("Animation Speed", e.w.speed, 255, "The time to spend on each frame in the animation");
        small_number("Misc Type", e.w.type, 255, "Used by few sprites, such as the sword beams");
        a_flag("Auto-flash", e.w.misc, 1);
        ImGui::SameLine(150 * sc);
        a_flag("2P flash", e.w.misc, 2);
        a_flag("H-Flip", e.w.misc, 4);
        ImGui::SameLine(150 * sc);
        a_flag("V-Flip", e.w.misc, 8);
        a_flag("Behind", e.w.misc, WF_BEHIND);
        ImGui::EndGroup();
        ImGui::Spacing();

        if(ImGui::Button("OK", ImVec2(90 * sc, 0)))
            e.accept = e.close = true;

        ImGui::SameLine();

        if(ImGui::Button("Cancel", ImVec2(90 * sc, 0)))
            e.close = true;

        if(!ImGui::IsAnyItemActive() && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            e.close = true;
    }

    ImGui::End();

    if(!open)
        e.close = true;
}

} // namespace

bool zq_edit_sprite(int i)
{
    if(i < 0 || i >= zq_sprite_limit() || !zcui::available())
        return false;

    // a sprite past the last one is a new one
    const std::string name = i < zq_sprite_count() ? zq_sprite_name(i) : blank_name(i);
    const wpndata was = wpnsbuf[i];
    {
        zcui::Lock lock;

        if(g_s.open)
            return false;

        const Shown pic = g_s.pic;
        g_s = SpriteEd();
        g_s.pic = pic;
        g_s.open = g_s.focus = true;
        g_s.id = i;
        g_s.w = was;
        snprintf(g_s.name, sizeof(g_s.name), "%s", name.c_str());
    }

    const int layer = zcui::add_layer(sprite_layer, NULL, 600);
    zcui::begin_session();
    std::chrono::steady_clock::time_point since = std::chrono::steady_clock::now();
    Pic last;
    int frame = -1;

    for(;;)
    {
        zcui::wait_frame(100);
        bool done, pick;
        wpndata w;
        {
            zcui::Lock lock;
            done = g_s.close;
            pick = g_s.want_tile && !done;
            g_s.want_tile = false;
            g_s.busy = pick;
            w = g_s.w;
        }

        if(done || !zcui::available())
            break;

        if(pick)
        {
            int t = (int)w.tile, f = w.misc >> 2 & 3, cs = w.csets & 15;
            const bool ok = select_tile(t, f, 1, cs, true, 0, true) != 0;
            zcui::Lock lock;

            if(ok)
            {
                g_s.w.tile = (tile_id)t;
                g_s.w.csets = (byte)((w.csets & 0xF0) | (cs & 15));
                g_s.w.misc = (byte)((w.misc & ~12) | (f & 3) << 2);
            }

            g_s.busy = false;
            g_s.focus = true;
            continue;
        }

        Pic p;
        p.tile = (int)w.tile;
        p.cset = w.csets & 15;
        p.flip = w.misc >> 2 & 3;
        p.frames = w.frames;
        p.speed = w.speed;

        if(p.tile != last.tile || p.cset != last.cset || p.flip != last.flip || p.frames != last.frames || p.speed != last.speed)
        {
            last = p;
            frame = -1;
            since = std::chrono::steady_clock::now();
        }

        const int t = ticks_since(since);

        if(frame != frame_at(p, t))
        {
            frame = frame_at(p, t);
            std::vector<unsigned> px;
            draw(p, t, px);
            zcui::Lock lock;
            g_s.pic.px.swap(px);
            g_s.pic.map = false;
            g_s.pic.fresh = true;
        }
    }

    zcui::end_session();
    zcui::remove_layer(layer);
    zcui::Lock lock;
    g_s.open = false;

    if(!g_s.accept)
        return false;

    wpnsbuf[i] = g_s.w;
    zq_set_sprite_name(i, g_s.name);
    saved = false;
    return true;
}

std::string zq_item_name(int i)
{
    if(i >= 0 && i < ITEMCNT)
        return item_string[i];

    const std::map<int, Zq255Store::HighItem>::const_iterator it = zq255.high_items.find(i);
    return it == zq255.high_items.end() ? std::string() : it->second.name;
}

bool zq_list_shown(int kind)
{
    if(!zq255_quest_is_newer() || !zcui::available())
        return false;

    // (2.55's ZQuest has this window for items, 3.0's for all of them; in an older interface it is there for what 2.53's lists end before)
    if(zq_ui_profile_gen() < (kind == ZQL_ITEMS ? 0x255 : 0x300) && !grows(kind) && !(kind == ZQL_MIDIS && zq_tune_limit() > MAXCUSTOMTUNES))
        return false;

    return kind != ZQL_ITEMS || item_count() > 0;
}

bool zq_list_edit(int kind)
{
    if(kind < 0 || kind >= ZQL_KINDS || !zq_list_shown(kind))
        return false;

    run(kind, false, NULL, -1, false, 0);
    return true;
}

int zq_list_pick(int kind, const char *title, int start, bool with_none, int most)
{
    return run(kind, true, title, start < 0 || (with_none && start == g_kinds[kind].none) ? g_kinds[kind].none : start, with_none, most);
}

// ---- -qst-lists-test in.qst out.qst report.txt ------------------------------------------------------------
//
// What the windows do with the entries (new ones, pasting, moving, deleting), without a window: then a save in
// the quest's own version, and what comes back. Every entry's text is made, before and after.

extern bool skip_quest_password, zq_batch_load;
int load_quest(const char *filename, bool compressed, bool encrypted);                  // zq_class.cpp
int zq_save_own_format(const char *filename, bool encode, std::string &why);            // zq_writers.cpp

namespace
{

typedef std::map<std::string, std::string> Snapshot;

// from: ZQL_SOUNDS for what a 2.53 quest shares with these lists
Snapshot snapshot(int from = 0)
{
    Snapshot s;
    char b[160];

    for(int k = from; k < ZQL_KINDS; ++k)
        for(int n = 0; n < g_kinds[k].count(); ++n)
        {
            const int i = g_kinds[k].first + n;
            std::string text;
            Pic p;
            g_kinds[k].about(i, text, p);
            text = g_kinds[k].name(i) + "/" + text;
            std::replace(text.begin(), text.end(), '\n', '/');
            snprintf(b, sizeof(b), "pic %d %d %d %d %d %d %d %d %d", p.tile, p.cset, p.flip, p.frames, p.speed, p.delay, p.skip_x, p.skip_y, p.flash);

            if(k == ZQL_SOUNDS || k == ZQL_MIDIS)
            {
                const uint64_t h = k == ZQL_SOUNDS ? zq_sound_hash(i) : zq_tune_hash(i);
                snprintf(b, sizeof(b), "data %08x%08x", (unsigned)(h >> 32), (unsigned)h);
            }

            snprintf(b + 120, 40, "%s %04d", g_kinds[k].one, i);
            s[b + 120] = text + b;
        }

    for(size_t m = 0; !from && m < TheMaps.size(); ++m)
        if(TheMaps[m].hasitem)
        {
            snprintf(b, sizeof(b), "Map %d, screen %02X", (int)m / MAPSCRS + 1, (int)m % MAPSCRS);
            snprintf(b + 120, 40, "item %d", mapscr_item(&TheMaps[m]));
            s[b] = b + 120;
        }

    return s;
}

int tell_changes(FILE *f, const Snapshot &a, const Snapshot &b)
{
    int n = 0;

    for(Snapshot::const_iterator it = a.begin(); it != a.end(); ++it)
    {
        const Snapshot::const_iterator o = b.find(it->first);

        if((o == b.end() || o->second != it->second) && ++n <= 60)
            fprintf(f, "  %s: %s\n    -> %s\n", it->first.c_str(), it->second.c_str(), o == b.end() ? "gone" : o->second.c_str());
    }

    for(Snapshot::const_iterator it = b.begin(); it != b.end(); ++it)
        if(!a.count(it->first) && ++n <= 60)
            fprintf(f, "  %s: new: %s\n", it->first.c_str(), it->second.c_str());

    fprintf(f, "  %d changes of %d\n", n, (int)b.size());
    return n;
}

// A MIDI put where there was none and another taken away, a sound put over another and one taken away; new ones,
// where the quest can have more. ZQ_TEST_SOUNDS: sound files to load, with ';' between them. Each sound loaded
// is written as out.<number>.wav (and .ogg) and must be the same when it is read back.
void change_sounds(FILE *f, const char *out)
{
    int there[2] = { 0, 0 }, free_one = 0;

    for(int i = MAXCUSTOMTUNES; i > 0; --i)
        if(!customtunes[i - 1].data)
            free_one = i;
        else
        {
            there[1] = there[0];
            there[0] = i;
        }

    if(there[0] && free_one)
        fprintf(f, "MIDI %d pasted to %d, which was empty: %d\n", there[0], free_one, zq_tune_copy(free_one, there[0]));

    if(there[1])
        fprintf(f, "MIDI %d deleted: %d\n", there[1], zq_tune_clear(there[1]));

    if(zq_find_part(ID_SFX))            // (2.10's files have no place for them)
        fprintf(f, "sound 5 pasted to 20: %d; sound 21 cleared: %d\n", zq_sound_copy(20, 5), zq_sound_clear(21));

    const std::string long_name = "A name that is much longer than the thirty-five characters which 2.53 has room for, " + std::string(60, 'x');

    if(zq_tune_limit() > MAXCUSTOMTUNES && there[0])
    {
        fprintf(f, "MIDI %d pasted to 300: %d\n", there[0], zq_tune_copy(300, there[0]));
        zq_set_tune_title(300, long_name);
        zq_set_tune_title(there[0], "2" + long_name);
    }

    int next = 22;

    if(zq_sounds_counted())
    {
        const int n = zq_sound_count();
        fprintf(f, "%d sounds of at most %d\n", n, zq_sound_limit());
        fprintf(f, "sound 3 pasted as %d, a new one: %d\n", n + 1, zq_sound_copy(n + 1, 3));
        zq_set_sound_name(n + 1, long_name);
        fprintf(f, "sound 4 pasted as 300: %d\n", zq_sound_copy(300, 4));
        next = 301;
    }

    std::string files = getenv("ZQ_TEST_SOUNDS") ? getenv("ZQ_TEST_SOUNDS") : "";

    while(!files.empty() && zq_find_part(ID_SFX))
    {
        const size_t end = files.find(';');
        const std::string path = files.substr(0, end);
        files.erase(0, end == std::string::npos ? files.size() : end + 1);
        std::string why;
        const bool ok = zq_sound_load(next, path.c_str(), why);
        std::string text = zq_sound_about(next);
        std::replace(text.begin(), text.end(), '\n', '/');
        fprintf(f, "sound %d from %s: %d %s; %s/%s\n", next, get_filename(path.c_str()), ok, why.c_str(), zq_sound_name(next).c_str(), text.c_str());

        for(int k = 0; ok && k < 2; ++k)
        {
            char to[2048];
            snprintf(to, sizeof(to), "%s.%d%s", out, next, k ? ".ogg" : ".wav");
            const uint64_t was = zq_sound_hash(next);
            const std::string name = zq_sound_name(next);
            const bool saved_it = zq_sound_save(next, to, why);
            fprintf(f, "  saved as %s: %d %s\n", k ? ".ogg" : ".wav", saved_it, saved_it ? "" : why.c_str());

            if(saved_it && k == (text.find("Type: .ogg") == 0))
                fprintf(f, "  read back: %d, %s\n", zq_sound_load(next, to, why), zq_sound_hash(next) == was ? "the same" : "ANOTHER SOUND");

            zq_set_sound_name(next, name);
        }

        ++next;
    }

    if(zq_sounds_counted())
    {
        fprintf(f, "sounds 300 and 3 change places: %d\n", zq_sound_swap(300, 3));
        fprintf(f, "sound 10 deleted: %d\n", zq_sound_remove(10));
        fprintf(f, "%d empty ones deleted\n", zq_sounds_clean_up());
        fprintf(f, "%d sounds now\n", zq_sound_count());
    }
}

} // namespace

int zq_lists_test(const char *in, const char *out, const char *report)
{
    skip_quest_password = zq_batch_load = true;
    FILE *f = fopen(report, "w");

    if(!f)
        return 9;

    setvbuf(f, NULL, _IONBF, 0);        // (so a crash leaves what came before it)
    int ret = load_quest(in, true, true);
    std::string why;

    if(ret == qe_OK && !zq255_quest_is_newer())
    {
        fprintf(f, "a 2.53 quest: it has 2.53's lists\n");
        const Snapshot start = snapshot(ZQL_SOUNDS);
        change_sounds(f, out);
        const Snapshot now = snapshot(ZQL_SOUNDS);
        tell_changes(f, start, now);
        ret = zq_save_own_format(out, true, why);
        fprintf(f, "save: %d %s\n", ret, why.c_str());

        if(ret == qe_OK)
        {
            ret = load_quest(out, true, true);
            fprintf(f, "opened again: %d\n", ret);

            if(ret == qe_OK && tell_changes(f, now, snapshot(ZQL_SOUNDS)))
                ret = 7;
        }
    }
    else if(ret == qe_OK)
    {
        g_test = f;
        const Snapshot start = snapshot();
        const int v = zq255_items_version(NULL), n = item_count(), s = zq_sprite_count();
        const bool more = n < zq255_item_limit(), more_sprites = s < zq_sprite_limit();
        fprintf(f, "items: version %d, %d of at most %d; sprites: %d of at most %d\n", v, n, zq255_item_limit(), s, zq_sprite_limit());
        int item = 21;

        if(more)
        {
            Records r;
            r[n] = blank_item(v, "Added item");
            fprintf(f, "a new item %d: %d\n", n, items_put(r, n + 1));
            fprintf(f, "item 5 pasted as item %d: %d\n", n + 1, item_paste(n + 1, 5));
            item = n;
        }
        else
        {
            fprintf(f, "item 21 cleared: %d\n", item_clear(21));
            fprintf(f, "item 5 pasted to 22: %d\n", item_paste(22, 5));
        }

        bool on[20];

        for(int i = 0; i < 20; ++i)
            on[i] = i > 1;

        fprintf(f, "item 10's parts but the names to %d: %d\n", item, take_parts(item, 10, on));
        fprintf(f, "items %d and %d change places: %d\n", item, item + 1, item_swap(item, item + 1));

        if(more)
        {
            fprintf(f, "item %d pasted as item %d: %d\n", 7, n + 2, item_paste(n + 2, 7));
            fprintf(f, "item %d deleted: %d\n", n, item_remove(n));
            fprintf(f, "%d items now\n", item_count());
        }

        for(size_t m = 0; m < TheMaps.size(); ++m)
            if(TheMaps[m].hasitem)
            {
                set_mapscr_item(&TheMaps[m], item);
                fprintf(f, "item %d on map %d, screen %02X\n", item, (int)m / MAPSCRS + 1, (int)m % MAPSCRS);
                break;
            }

        const int to = more_sprites ? s : 30;
        fprintf(f, "sprite 3 pasted to %d: %d\n", to, sprite_paste(to, 3));
        zq_set_sprite_name(to, "Added sprite");
        fprintf(f, "sprite 4 pasted to %d: %d\n", to + 1, sprite_paste(to + 1, 4));
        fprintf(f, "sprites %d and %d change places: %d\n", to, to + 1, sprite_swap(to, to + 1));

        if(more_sprites)
        {
            fprintf(f, "sprite %d deleted: %d\n", to, sprite_remove(to));
            fprintf(f, "%d sprites now\n", zq_sprite_count());
        }
        else
            fprintf(f, "sprite %d cleared: %d\n", to, sprite_clear(to));

        fprintf(f, "enemy 20 pasted to 180: %d\n", enemy_paste(180, 20));
        fprintf(f, "DMap 0 pasted to 4: %d; DMap 1 cleared: %d\n", dmap_paste(4, 0), dmap_clear(1));
        change_sounds(f, out);

        const Snapshot now = snapshot();
        tell_changes(f, start, now);
        g_test = NULL;
        ret = zq_save_own_format(out, true, why);
        fprintf(f, "save: %d %s\n", ret, why.c_str());

        if(ret == qe_OK)
        {
            ret = load_quest(out, true, true);
            fprintf(f, "opened again: %d\n", ret);

            if(ret == qe_OK && tell_changes(f, now, snapshot()))
                ret = 7;
        }
    }

    fprintf(f, "result %d\n", ret);
    fclose(f);
    return ret;
}
