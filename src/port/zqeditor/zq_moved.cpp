// See zq_moved.h.

#include "precompiled.h" //always first

#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "zquest.h"
#include "zq_misc.h"
#include "zq_tiles.h"
#include "zc_custom.h"
#include "subscr.h"
#include "tiles.h"
#include "zsys.h"
#include "zq_moved.h"
#include "zq_sprites.h"
#include "zq_autocombo.h"
#include "zq_favorites.h"
#include "zq_flags.h"
#include "zq_options.h"
#include "zq_q255_store.h"
#include "zq_tape.h"
#include "zq_writers.h"
#include "zqn_qrs.h"

long q30_item_family(int item);                         // q255_store_zq.cpp
bool zq255_item_records_now(std::vector<std::vector<byte> > &recs, int *version);      // zqw_items.cpp
bool zq255_guy_records_now(std::vector<std::vector<byte> > &recs, int *version);       // zqw_guys.cpp
bool zq255_dmap_records_now(std::vector<std::vector<byte> > &recs, int *version);      // zqw_maps.cpp
bool zq255_link_record(std::vector<byte> &rec, int *version);                          // zqw_init.cpp
bool zq255_link_commit(const std::vector<byte> &rec, std::string &why);
bool zq255_subs_section(std::vector<byte> &body, int *version, std::string &why);
bool zq255_subs_put_section(const std::vector<byte> &body, std::string &why);
bool zq255_misc_record(std::vector<byte> &rec, int *version);                          // zqw_basic.cpp
bool zq255_misc_commit(const std::map<std::string, TapeField> &edits, std::string &why);
bool zq255_strings_commit(const std::map<std::string, TapeField> &edits, std::string &why);
void zq_undo_combos_moved(int from, int to, int count);                                // zq_undo.cpp
void zq_undo_combos_back(int from, int to, int count);
extern bool zq_batch_load;
extern int q255_gauge_hp_per_heart, q255_gauge_magic_per_block;                        // q255_init.cpp

namespace
{

enum { ITYPE_BOTTLE = 270, BOTTLE_TYPES = 64 };         // upstream's itype_bottle and NUM_BOTTLE_TYPES
enum { CFLAG1 = 0x1, CFLAG3 = 0x4, CFLAG13 = 0x1000 };
enum { STRING_FULLTILE = 0x10 };                        // upstream's STRINGFLAG_FULLTILE

bool rule(int id)                                       // of a 2.55 or 3.0 quest, by upstream's number
{
    const size_t b = (size_t)id / 8;
    return b < zq255.rules.size() && (zq255.rules[b] & (1 << (id % 8))) != 0;
}

// ---- the list a move or a copy asks with -----------------------------------------------------------

FILE *g_test;                               // -qst-move-test: the lists go there, no window opens
bool g_test_yes = true;

struct List
{
    std::string text;
    const char *under;                      // the heading the last line is under
    bool full;

    List() : under(NULL), full(false) {}

    void add(const char *heading, const std::string &line)
    {
        if(full)
            return;

        if(text.size() >= 65000)
        {
            text += "...\n...\n...\nmany others";
            full = true;
            return;
        }

        if(!under || strcmp(under, heading))
        {
            text += std::string(text.empty() ? "" : "\n") + "===== " + heading + " =====\n";
            under = heading;
        }

        text += line + "\n";
    }

    // false: not to go on
    bool ask(const char *title, const char *what, bool move) const
    {
        if(text.empty())
            return true;

        const std::string l1 = std::string("The ") + what + " these use will be partly or completely";
        const char *l2 = move ? "overwritten, or cleared, by the move." : "overwritten by this.";

        if(g_test)
        {
            fprintf(g_test, "[%s] %s %s\n%s[%s]\n", title, l1.c_str(), l2, text.c_str(), g_test_yes ? "yes" : "no");
            return g_test_yes;
        }

        return zq_move_list_window(title, l1.c_str(), l2, "Proceed?", text);
    }
};

std::string numbered(int n, const char *name)
{
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", n);
    std::string s = buf;

    if(name && *name)
        s += std::string(" (") + name + ")";

    return s;
}

// ---- which tiles something uses --------------------------------------------------------------------

struct Block
{
    int at, w, h;                           // `at` tiles after the number itself
    Block(int a, int bw, int bh) : at(a), w((std::max)(bw, 1)), h((std::max)(bh, 1)) {}
};

// Where a tile's number is.
struct TilePlace
{
    int what, id, part;                     // ZQ_TU_...
    std::string key;                        // a field of the Hero's sprites, the subscreens or the strings

    TilePlace(int w = 0, int i = 0, int p = 0) : what(w), id(i), part(p) {}
};

struct TileUse
{
    TilePlace at;
    int stored, scale;                      // the number as it is kept: the tile times scale, and maybe a rest
    bool fixed;                             // nothing can change it
    std::vector<Block> blocks;              // (a combo has its animation's tiles instead)
    std::string name;                       // when name_of() can't tell

    TileUse(int what, int id, int part, int number, int by = 1) : at(what, id, part), stored(number), scale(by), fixed(false) {}
    TileUse(int what, int id, int part, int number, const Block &b) : at(what, id, part), stored(number), scale(1), fixed(false), blocks(1, b) {}
    int tile() const { return stored / scale; }
};

typedef std::function<void(const TileUse &)> TileFn;

void tiles_of(const TileUse &u, std::vector<int> &t)
{
    const int first = u.tile();
    t.clear();

    if(u.at.what == ZQ_TU_COMBO)
    {
        const newcombo &c = combobuf[u.at.id];
        const bool by_frame = c.frames > 1 && rule(zqnqr::qr_NEW_COMBO_ANIMATION);
        int at = first;
        t.push_back(at);

        for(int f = 1; f < c.frames; ++f)
        {
            const int before = by_frame ? first : at;
            at = by_frame ? first + (1 + c.skipanim) * f : at + 1 + c.skipanim;
            const int rows = at / TILES_PER_ROW - before / TILES_PER_ROW;
            at += (by_frame ? rows : rows ? 1 : 0) * c.skipanimy * TILES_PER_ROW;
            t.push_back(at);
        }

        return;
    }

    for(size_t b = 0; b < u.blocks.size(); ++b)
        for(int y = 0; y < u.blocks[b].h; ++y)
            for(int x = 0; x < u.blocks[b].w; ++x)
                t.push_back(first + u.blocks[b].at + y * TILES_PER_ROW + x);
}

struct Area
{
    bool rect;
    int first, last, left, right, top, bottom;

    explicit Area(const ZqTileBlock &b) : rect(b.rect), first((std::min)(b.first, b.last)), last((std::max)(b.first, b.last))
    {
        left = (std::min)(b.first % TILES_PER_ROW, b.last % TILES_PER_ROW);
        right = (std::max)(b.first % TILES_PER_ROW, b.last % TILES_PER_ROW);
        top = first / TILES_PER_ROW;
        bottom = last / TILES_PER_ROW;
    }

    bool has(int tile) const
    {
        if(!rect)
            return tile >= first && tile <= last;

        const int col = tile % TILES_PER_ROW, row = tile / TILES_PER_ROW;
        return tile >= 0 && col >= left && col <= right && row >= top && row <= bottom;
    }
};

// ---- everything in a 2.55 or 3.0 quest that uses tiles ---------------------------------------------

void combo_tiles(const TileFn &fn)
{
    for(int i = 0; i < int(MAXCOMBOS); ++i)
    {
        if(combobuf[i].tile)
            fn(TileUse(ZQ_TU_COMBO, i, 0, combobuf[i].tile));

        const Q30Combo *x = zq255.combos[i];

        if(x && x->type == Q30C_SPOTLIGHT && (x->usrflags & CFLAG1) && x->attributes[0] / 10000)
        {
            TileUse u(ZQ_TU_BEAM, i, 0, x->attributes[0], 10000);
            u.blocks.push_back(Block(0, 16, 1));
            fn(u);
        }
    }
}

bool bottle_type_blank(int q)               // upstream's bottletype::is_blank
{
    std::map<int, Q30BottleType>::const_iterator it = zq255.bottle_types.find(q);

    if(it == zq255.bottle_types.end())
        return true;

    const Q30BottleType &b = it->second;

    for(int k = 0; k < 3; ++k)
        if(b.counter[k] > -1 && b.amount[k] > 0)
            return false;

    return !b.name[0] && !b.next_type;
}

int items_held()
{
    return zq255.high_items.empty() ? MAXITEMS : (std::min)(int(Q30_MAXITEMS), zq255.high_items.rbegin()->first + 1);
}

void item_tiles(const TileFn &fn)
{
    for(int i = 0, n = items_held(); i < n; ++i)
    {
        const itemdata &d = itemsbuf[i];
        const int frames = (std::max)((int)d.frames, 1);

        if(!d.tile)
            continue;

        TileUse u(ZQ_TU_ITEM, i, 0, d.tile, Block(0, frames, 1));

        // a bottle's pictures: empty, then one set for each bottle type
        if(q30_item_family(i) == ITYPE_BOTTLE)
            for(int q = 0; q < BOTTLE_TYPES; ++q)
                if(!bottle_type_blank(q))
                    u.blocks.push_back(Block((q + 1) * frames, frames, 1));

        fn(u);
    }
}

// How many tiles a frame of a sprite takes, and whether its frame count means nothing.
int sprite_width(int i, bool big, bool &no_frames)
{
    no_frames = false;

    switch(i)
    {
    case wSWORD: case wWSWORD: case wMSWORD: case wXSWORD:
        return wpnsbuf[i].type == 3 ? 4 : 3;

    case wSWORDSLASH: case wWSWORDSLASH: case wMSWORDSLASH: case wXSWORDSLASH:
        return 4;

    case iwMMeter:
        return 9;

    case wBRANG: case wMBRANG: case wFBRANG:
        return big ? 1 : 3;

    case wBOOM: case wSBOOM: case ewBOOM: case ewSBOOM:
        no_frames = true;
        return 2;

    case wHAMMER:
        return 8;

    case iwDeath:
    case iwSpawn:
        if(!rule(zqnqr::qr_HARDCODED_ENEMY_ANIMS))
            return 1;

        no_frames = true;
        return i == iwSpawn ? 3 : big ? 4 : 2;
    }

    return 1;
}

void sprite_tiles(const TileFn &fn)
{
    const bool big = get_bit(quest_rules, qr_BSZELDA) != 0;

    for(int i = 0; i < zq_sprite_count(); ++i)
    {
        bool no_frames;
        const int w = sprite_width(i, big, no_frames);

        if(wpnsbuf[i].tile)
            fn(TileUse(ZQ_TU_SPRITE, i, 0, wpnsbuf[i].tile, Block(0, (no_frames ? 1 : (std::max)((int)wpnsbuf[i].frames, 1)) * w, 1)));
    }

    // the engine's own numbers for these
    for(int k = 0; k < 2; ++k)
    {
        TileUse u(ZQ_TU_SPRITE, -1 - k, 0, 54, Block(0, 2, 1));
        u.fixed = true;
        u.name = k ? "Boomerang impact (tiles 54 and 55, can't be changed)" : "Arrow impact (tiles 54 and 55, can't be changed)";
        fn(u);
    }
}

// The Hero's sprites: how many frames each has under the three animation styles.
struct HeroSet
{
    const char *key, *name;
    int frames[3];
    bool up_short;                          // facing up one frame fewer in the first style
};

const HeroSet kHeroSets[] =                 // four each, for the directions
{
    { "walk", "Walking", { 2, 3, 9 }, true },
    { "slash", "Slashing", { 1, 1, 6 }, false },
    { "stab", "Stabbing", { 1, 1, 3 }, false },
    { "pound", "Pounding", { 1, 1, 3 }, false },
    { "float", "Floating", { 2, 3, 4 }, false },
    { "swim", "Swimming", { 2, 3, 4 }, false },
    { "dive", "Diving", { 2, 3, 4 }, false },
    { "jump", "Jumping", { 3, 3, 3 }, false },
    { "charge", "Charging", { 2, 3, 9 }, false },
    { "revslash", "Slashing 2", { 1, 1, 6 }, false },
    { "falling", "Falling", { 7, 7, 7 }, false },
    { "lifting", "Lifting", { 0, 0, 0 }, false },                   // (its own count)
    { "liftwalk", "Walking with something lifted", { 2, 3, 9 }, true },
    { "drown", "Drowning", { 2, 3, 3 }, false },
    { "lavadrown", "Drowning in lava", { 2, 3, 3 }, false },
    { "sideswim", "Sideview swimming", { 2, 3, 3 }, false },
    { "sideswimslash", "Sideview swimming, slashing", { 1, 1, 6 }, false },
    { "sideswimstab", "Sideview swimming, stabbing", { 1, 1, 3 }, false },
    { "sideswimpound", "Sideview swimming, pounding", { 1, 1, 3 }, false },
    { "sideswimcharge", "Sideview swimming, charging", { 2, 3, 9 }, false },
    { "sidedrown", "Sideview drowning", { 2, 3, 3 }, false }
};

const struct { const char *key, *name; } kHeroOne[] =
{
    { "cast", "Casting" }, { "hold_land.1", "Holding up an item, one hand" }, { "hold_land.2", "Holding up an item, two hands" },
    { "hold_water.1", "Holding up an item in water, one hand" }, { "hold_water.2", "Holding up an item in water, two hands" },
    { "sideswimcast", "Sideview swimming, casting" }, { "sideswimhold.1", "Sideview swimming, holding up an item, one hand" },
    { "sideswimhold.2", "Sideview swimming, holding up an item, two hands" }
};

const char *const kDirs[4] = { "up", "down", "left", "right" };

// 2.53's view of the Hero's sprites, in the order of its tile move's list (link_sprite_items, zq_tiles.cpp)
int *hero_numbers(int u)
{
    if(u < 0 || u > 40) return NULL;
    if(u < 4) return walkspr[u];
    if(u < 8) return slashspr[u - 4];
    if(u < 12) return stabspr[u - 8];
    if(u < 16) return poundspr[u - 12];
    if(u < 18) return holdspr[0][u - 16];
    if(u == 18) return castingspr;
    if(u < 23) return floatspr[u - 19];
    if(u < 27) return swimspr[u - 23];
    if(u < 31) return divespr[u - 27];
    if(u < 33) return holdspr[1][u - 31];
    if(u < 37) return jumpspr[u - 33];
    return chargespr[u - 37];
}

Block hero_block(int ext, int frames)       // bigger sprites start a tile further up, and left
{
    return Block(ext < 1 ? 0 : ext < 2 ? -TILES_PER_ROW : -TILES_PER_ROW - 1, (ext < 2 ? 1 : 2) * (std::max)(frames, 1), ext < 1 ? 1 : 2);
}

int hero_frames(const HeroSet &s, int dir)
{
    const int style = zinit.linkanimationstyle < 2 ? zinit.linkanimationstyle : 2;
    return s.frames[style] - (s.up_short && !dir && !style ? 1 : 0);
}

void hero_tiles(const TileFn &fn)
{
    std::vector<byte> rec;
    int v = 0;
    Tape t;

    if(!zq255_link_record(rec, &v))         // a quest whose section is 2.53's own
    {
        static const struct { int from, set; } sets[] = { { 0, 0 }, { 4, 1 }, { 8, 2 }, { 12, 3 }, { 19, 4 }, { 23, 5 }, { 27, 6 }, { 33, 7 }, { 37, 8 } };
        static const struct { int at, one; } ones[] = { { 18, 0 }, { 16, 1 }, { 17, 2 }, { 31, 3 }, { 32, 4 } };

        for(int s = 0; s < 9; ++s)
            for(int d = 0; d < 4; ++d)
            {
                const int *n = hero_numbers(sets[s].from + d);
                TileUse u(ZQ_TU_HERO, sets[s].from + d, 0, n[spr_tile], hero_block(n[spr_extend], hero_frames(kHeroSets[sets[s].set], d)));
                u.name = std::string(kHeroSets[sets[s].set].name) + " (" + kDirs[d] + ")";

                if(u.stored)
                    fn(u);
            }

        for(int k = 0; k < 5; ++k)
        {
            const int *n = hero_numbers(ones[k].at);
            TileUse u(ZQ_TU_HERO, ones[k].at, 0, n[spr_tile], hero_block(n[spr_extend], 1));
            u.name = kHeroOne[ones[k].one].name;

            if(u.stored)
                fn(u);
        }

        return;
    }

    TapeParser p(rec.empty() ? NULL : &rec[0], rec.size(), 0, &t);

    if(!zq_tape_link(p, v))
        return;

    struct One
    {
        static void tell(const TileFn &fn, const Tape &t, const std::string &key, const std::string &name, int frames)
        {
            const TapeField *n = t.find((key + ".tile").c_str());

            if(!n || !n->value)
                return;

            TileUse u(ZQ_TU_HERO, -1, 0, (int)n->value, hero_block((int)t.get((key + ".ext").c_str()), frames));
            u.at.key = n->key;
            u.name = name;
            fn(u);
        }
    };

    for(size_t s = 0; s < sizeof(kHeroSets) / sizeof(kHeroSets[0]); ++s)
        for(int d = 0; d < 4; ++d)
        {
            const std::string key = std::string(kHeroSets[s].key) + "." + kDirs[d];
            const int frames = kHeroSets[s].frames[0] ? hero_frames(kHeroSets[s], d) : (int)t.get((key + ".frames").c_str(), 1);
            One::tell(fn, t, key, std::string(kHeroSets[s].name) + " (" + kDirs[d] + ")", frames);
        }

    for(size_t k = 0; k < sizeof(kHeroOne) / sizeof(kHeroOne[0]); ++k)
        One::tell(fn, t, kHeroOne[k].key, kHeroOne[k].name, 1);
}

const char *const kStyles[6] = { "Frame", "Heart Container piece", "McGuffin fragment", "McGuffin frame", "Overworld map", "Dungeon map" };
const char *const kDMapMaps[4] = { "minimap (no map)", "minimap (with map)", "large map (no map)", "large map (with map)" };
const char *const kGuyTiles[4] = { "old tile", "new tile", "special tile", "frozen tile" };
const char *const kGuyKeys[4] = { "tile", "e_tile", "s_tile", "frozentile" };
const char *const kDMapKeys[4] = { "minimap1_tile", "minimap2_tile", "largemap1_tile", "largemap2_tile" };

// A number in ZQuest's own (2.53's) data; NULL when it isn't kept there.
int *number_at(const TilePlace &p)
{
    switch(p.what)
    {
    case ZQ_TU_COMBO:
        return &combobuf[p.id].tile;

    case ZQ_TU_ITEM:
        return &itemsbuf[p.id].tile;

    case ZQ_TU_SPRITE:
        return p.id < 0 ? NULL : &wpnsbuf[p.id].tile;

    case ZQ_TU_HERO:
        return p.id < 0 ? NULL : &hero_numbers(p.id)[spr_tile];

    case ZQ_TU_STYLE:
        switch(p.part)
        {
        case 0: return &misc.colors.blueframe_tile;
        case 1: return &misc.colors.HCpieces_tile;
        case 2: return &misc.colors.triforce_tile;
        case 3: return &misc.colors.triframe_tile;
        case 4: return &misc.colors.overworld_map_tile;
        }

        return &misc.colors.dungeon_map_tile;

    case ZQ_TU_ICON:
        return &misc.icons[p.id];

    case ZQ_TU_DMAP:
        return p.part == 0 ? &DMaps[p.id].minimap_1_tile : p.part == 1 ? &DMaps[p.id].minimap_2_tile :
               p.part == 2 ? &DMaps[p.id].largemap_1_tile : &DMaps[p.id].largemap_2_tile;

    case ZQ_TU_GUY:
        return p.part == 0 ? &guysbuf[p.id].tile : p.part == 1 ? &guysbuf[p.id].e_tile : p.part == 2 ? &guysbuf[p.id].s_tile : NULL;

    case ZQ_TU_OBJECT:                      // part: the object times 4, and which of its tiles
    {
        subscreen_object &o = custom_subscreen[p.id].objects[p.part / 4];

        if(o.type == ssoMAGICGAUGE || o.type == ssoLIFEGAUGE)
            return p.part % 4 == 0 ? &o.d2 : p.part % 4 == 1 ? &o.d3 : p.part % 4 == 2 ? &o.d4 : &o.d5;

        return p.part % 4 ? &o.d3 : &o.d1;
    }

    case ZQ_TU_STRING:
        return p.part ? NULL : &MsgStrings[p.id].tile;
    }

    return NULL;
}

void misc_tiles(const TileFn &fn)
{
    const bool big = get_bit(quest_rules, qr_BSZELDA) != 0;
    const int w[6] = { 2, zinit.hcp_per_hc, big ? 2 : 1, big ? 7 : 6, 5, 5 }, h[6] = { 2, 1, big ? 3 : 1, big ? 7 : 3, 3, 3 };

    for(int k = 0; k < 6; ++k)
        if(const int n = *number_at(TilePlace(ZQ_TU_STYLE, 0, k)))
            fn(TileUse(ZQ_TU_STYLE, 0, k, n, Block(0, w[k], h[k])));

    for(int k = 0; k < 4; ++k)
        if(misc.icons[k])
            fn(TileUse(ZQ_TU_ICON, k, 0, misc.icons[k], Block(0, 1, 1)));

    for(int i = 0; i < MAXDMAPS; ++i)
        for(int k = 0; k < 4; ++k)
            if(const int n = *number_at(TilePlace(ZQ_TU_DMAP, i, k)))
                fn(TileUse(ZQ_TU_DMAP, i, k, n, k < 2 ? Block(0, 5, 3) : Block(0, big ? 7 : 9, 5)));
}

// What was read out of a section, for as long as its bytes stay the same.
struct Kept
{
    std::vector<byte> bytes;
    int v;
    std::vector<TileUse> uses;

    Kept() : v(0) {}

    bool still(const std::vector<byte> &b, int version)
    {
        if(v == version && b == bytes)
            return true;

        bytes = b;
        v = version;
        uses.clear();
        return false;
    }
};

Kept g_frozen, g_widgets, g_portraits, g_menus;

void guy_tiles(const TileFn &fn)
{
    const bool newer = rule(zqnqr::qr_NEWENEMYTILES);

    for(int i = 0; i < MAXGUYS; ++i)
    {
        const guydata &g = guysbuf[i];

        // the ones upstream has taken out
        if(i >= eOCTO1S && i < e177 && old_guy_string[i][0] && old_guy_string[i][strlen(old_guy_string[i]) - 1] == ' ')
            continue;

        const bool special = !newer || (g.family == eeWALK && (g.flags & (inv_front | inv_left | inv_right | inv_back))) ||
                             (g.family == eePATRA && !rule(zqnqr::qr_PATRAS_USE_HARDCODED_OFFSETS));

        if(!(newer ? g.e_tile : g.tile))
            continue;

        TileUse u(ZQ_TU_GUY, i, newer ? 1 : 0, newer ? g.e_tile : g.tile, newer ? Block(0, g.e_width, g.e_height) : Block(0, g.width, g.height));

        if(newer && g.family == eeGLEEOK)
        {
            for(int j = 0; j < g.misc5; ++j)
                u.blocks.push_back(Block(g.misc6 + g.misc7 * j, 4, 1));

            u.blocks.push_back(Block(g.misc8, 4, 1));
            u.blocks.push_back(Block(g.misc9, 4, 1));
        }

        fn(u);

        if(special && g.s_tile)
            fn(TileUse(ZQ_TU_GUY, i, 2, g.s_tile, Block(0, g.s_width, g.s_height)));
    }

    // the tile of a frozen enemy is only in 3.0's records
    const ZqQuestPart *part = zq_find_part(ID_GUYS);
    std::vector<byte> bytes;

    if(!part || !zq_own_part_bytes(*part, bytes))
        return;

    if(!g_frozen.still(bytes, 1))
    {
        std::vector<std::vector<byte> > recs;
        int v = 0;

        if(zq255_guy_records_now(recs, &v) && v >= 41)
            for(size_t i = 0; i < recs.size() && i < (size_t)MAXGUYS; ++i)
            {
                Tape t;
                TapeParser p(recs[i].empty() ? NULL : &recs[i][0], recs[i].size(), 0, &t);
                const TapeField *n = zq_tape_guy(p, v) ? t.find("frozentile") : NULL;

                if(n && n->value)
                    g_frozen.uses.push_back(TileUse(ZQ_TU_GUY, (int)i, 3, (int)n->value, Block(0, guysbuf[i].e_width, guysbuf[i].e_height)));
            }
    }

    for(size_t k = 0; k < g_frozen.uses.size(); ++k)
        fn(g_frozen.uses[k]);
}

// ---- subscreens

enum { W_FRAME = 1, W_MCGUFF_FRAME = 16, W_MCGUFF, W_TILEBLOCK, W_MINITILE, W_LGAUGE = 21, W_MGAUGE, W_MISCGAUGE = 25, W_ITMCOOLDOWNGAUGE = 28 };
enum { GAUGE_FULLTILE = 0x20 };             // upstream's SUBSCR_GAUGE_FULLTILE

int gauge_tiles(int stored, int frames, int per_container, int unit_per_frame, bool full_tile)
{
    const int n = (std::max)(frames, 1) * (1 + per_container / (unit_per_frame + 1));
    return full_tile ? n : (stored % 4 + n + 3) / 4;
}

// One widget: its fields are f[i] to f[end - 1], each key starting with the same `pre` characters.
void widget_tiles(const Tape &t, size_t i, size_t end, size_t pre, const std::string &name)
{
    std::map<std::string, const TapeField *> own;

    for(size_t k = i; k < end; ++k)
        own[t.f[k].key.substr(pre)] = &t.f[k];

    struct Get
    {
        const std::map<std::string, const TapeField *> &m;
        int operator()(const char *key) const
        {
            std::map<std::string, const TapeField *>::const_iterator it = m.find(key);
            return it == m.end() ? 0 : (int)it->second->value;
        }
    } get = { own };

    struct Add
    {
        static void one(const TapeField *f, const std::string &name, const Block &b, int scale)
        {
            if(!f || f->value <= 0 || f->value / scale == 0)
                return;

            TileUse u(ZQ_TU_WIDGET, -1, 0, (int)f->value, scale);
            u.at.key = f->key;
            u.blocks.push_back(b);
            u.name = name;
            g_widgets.uses.push_back(u);
        }
    };

    const bool big = get_bit(quest_rules, qr_BSZELDA) != 0;
    const int type = get("type");

    switch(type)
    {
    case W_FRAME: Add::one(own["tile"], name + "frame", Block(0, 2, 2), 1); break;
    case W_MCGUFF: Add::one(own["tile"], name + "McGuffin piece", Block(0, 1, 1), 1); break;
    case W_TILEBLOCK: Add::one(own["tile"], name + "tile block", Block(0, get("w"), get("h")), 1); break;
    case W_MINITILE: Add::one(own["tile"], name + "mini tile", Block(0, 1, 1), 1); break;

    case W_MCGUFF_FRAME:
        Add::one(own["frame_tile"], name + "McGuffin frame", Block(0, big ? 7 : 6, big ? 7 : 3), 1);
        Add::one(own["piece_tile"], name + "McGuffin frame's piece", Block(0, big ? 2 : 1, big ? 3 : 1), 1);
        break;

    case W_LGAUGE: case W_MGAUGE: case W_MISCGAUGE: case W_ITMCOOLDOWNGAUGE:
    {
        const int hp = (byte)q255_gauge_hp_per_heart, mp = (byte)q255_gauge_magic_per_block;
        const int per = type == W_LGAUGE ? (hp ? hp : 16) : type == W_MGAUGE ? (mp ? mp : 32) : get("per_container");

        for(int q = 0; q < 4; ++q)
        {
            char k[16], l[32];
            snprintf(k, sizeof(k), "tile%d", q);
            snprintf(l, sizeof(l), "gauge tile %d", q + 1);
            Add::one(own[k], name + l, Block(0, gauge_tiles(get(k), get("frames"), per, get("unit_per_frame"), (get("flags") & GAUGE_FULLTILE) != 0), 1), 4);
        }

        break;
    }
    }
}

// 2.53's own subscreen objects: what quests of the first 2.55 versions still have
void object_tiles(const TileFn &fn)
{
    const bool big = get_bit(quest_rules, qr_BSZELDA) != 0;

    for(int i = 0; i < MAXCUSTOMSUBSCREENS; ++i)
        for(int j = 0; j < MAXSUBSCREENITEMS && custom_subscreen[i].objects[j].type != ssoNULL; ++j)
        {
            const subscreen_object &o = custom_subscreen[i].objects[j];

            switch(o.type)
            {
            case sso2X2FRAME:
                if(o.d1 > 0) fn(TileUse(ZQ_TU_OBJECT, i, j * 4, o.d1, Block(0, 2, 2)));
                break;

            case ssoTILEBLOCK:
                if(o.d1 > 0) fn(TileUse(ZQ_TU_OBJECT, i, j * 4, o.d1, Block(0, o.w, o.h)));
                break;

            case ssoTRIFORCE:
                if(o.d1 > 0) fn(TileUse(ZQ_TU_OBJECT, i, j * 4, o.d1, Block(0, 1, 1)));
                break;

            case ssoTRIFRAME:
                if(o.d1 > 0) fn(TileUse(ZQ_TU_OBJECT, i, j * 4, o.d1, Block(0, big ? 7 : 6, big ? 7 : 3)));
                if(o.d3 > 0) fn(TileUse(ZQ_TU_OBJECT, i, j * 4 + 1, o.d3, Block(0, big ? 2 : 1, big ? 3 : 1)));
                break;

            case ssoMINITILE:
            case ssoMAGICGAUGE:
            case ssoLIFEGAUGE:
                for(int q = 0; q < (o.type == ssoMINITILE ? 1 : 4); ++q)
                {
                    TileUse u(ZQ_TU_OBJECT, i, j * 4 + q, *number_at(TilePlace(ZQ_TU_OBJECT, i, j * 4 + q)), 4);
                    u.blocks.push_back(Block(0, o.type == ssoMINITILE ? 1 : (u.stored % 4 + (std::max)(o.d6, 1) + 3) / 4, 1));

                    if(u.stored > 0 && u.tile())
                        fn(u);
                }

                break;
            }
        }
}

void subscreen_tiles(const TileFn &fn)
{
    static const char *const lists[4] = { "Active", "Passive", "Overlay", "Map" };
    std::vector<byte> body;
    std::string why;
    int v = 0;

    if(!zq255_subs_section(body, &v, why))
    {
        object_tiles(fn);
        return;
    }

    if(!g_widgets.still(body, v))
    {
        Tape t;
        TapeParser p(body.empty() ? NULL : &body[0], body.size(), 0, &t);

        if(!zq_tape_subscreens(p, v))
            return;

        int list = -1, left = 0, at = -1;
        std::string sub;

        for(size_t i = 0; i < t.f.size();)
        {
            const std::string &k = t.f[i].key;
            int s, page, w, n = 0;
            char buf[64];

            if(sscanf(k.c_str(), "list%d%n", &s, &n) == 1 && n == (int)k.size())
            {
                list = s;
                left = (int)t.f[i].value;
                at = -1;
            }
            else if(sscanf(k.c_str(), "s%d.name%n", &s, &n) == 1 && n == (int)k.size() && left > 0)
            {
                snprintf(buf, sizeof(buf), "%s subscreen %d", list >= 0 && list < 4 ? lists[list] : "", ++at);
                sub = std::string(buf) + " (" + std::string(t.f[i].bytes.begin(), t.f[i].bytes.end()) + ")";
            }
            else if(n = 0, sscanf(k.c_str(), "s%d.p%d.w%d.%n", &s, &page, &w, &n) == 3 && n > 0)
            {
                size_t end = i + 1;

                while(end < t.f.size() && !t.f[end].key.compare(0, n, k, 0, n))
                    ++end;

                snprintf(buf, sizeof(buf), ", page %d, widget %d: ", page + 1, w);
                widget_tiles(t, i, end, n, sub + buf);

                // (its selector's tiles, below)
                for(size_t j = i; j < end; ++j)
                    if(t.f[j].key.find(".selector.t") != std::string::npos && j >= 2 && t.f[j].key.size() > 5 &&
                       !t.f[j].key.compare(t.f[j].key.size() - 5, 5, ".tile") && t.f[j].value > 0)
                    {
                        TileUse u(ZQ_TU_WIDGET, -1, 0, (int)t.f[j].value, Block(0, ((int)t.f[j - 2].value + 15) / 16 *
                                  (j + 2 < end ? (std::max)((int)t.f[j + 2].value, 1) : 1), ((int)t.f[j - 1].value + 15) / 16));
                        u.at.key = t.f[j].key;
                        u.name = sub + buf + "selector";
                        g_widgets.uses.push_back(u);
                    }

                i = end;
                continue;
            }
            else if(n = 0, sscanf(k.c_str(), "s%d.selector.t%d.tile%n", &s, &w, &n) == 2 && n == (int)k.size() && i >= 2 && t.f[i].value > 0)
            {
                TileUse u(ZQ_TU_WIDGET, -1, 0, (int)t.f[i].value, Block(0, ((int)t.f[i - 2].value + 15) / 16 *
                          (i + 2 < t.f.size() ? (std::max)((int)t.f[i + 2].value, 1) : 1), ((int)t.f[i - 1].value + 15) / 16));
                u.at.key = k;
                u.name = sub + ": selector";
                g_widgets.uses.push_back(u);
            }

            ++i;
        }
    }

    for(size_t k = 0; k < g_widgets.uses.size(); ++k)
        fn(g_widgets.uses[k]);
}

// ---- strings and save menus

std::string string_name(int i)
{
    std::string s;

    for(const char *p = MsgStrings[i].s; *p && s.size() < 60; ++p)
        s += (*p >= 32 && *p < 127) ? *p : '.';

    while(!s.empty() && s[s.size() - 1] == ' ')
        s.erase(s.size() - 1);

    return numbered(i, NULL) + ": '" + s + "'";
}

void string_tiles(const TileFn &fn)
{
    for(int i = 0; i < msg_count; ++i)
    {
        const MsgStr &m = MsgStrings[i];
        const bool whole = (m.stringflags & STRING_FULLTILE) != 0;

        if(m.tile)
            fn(TileUse(ZQ_TU_STRING, i, 0, m.tile, whole ? Block(0, (m.w + 15) / 16, (m.h + 15) / 16) : Block(0, 2, 2)));
    }

    const ZqQuestPart *part = zq_find_part(ID_STRINGS);
    std::vector<byte> b;

    if(!part || !zq_own_part_bytes(*part, b) || b.size() < 8)
        return;

    const int v = b[0] | (b[1] << 8);

    if(!g_portraits.still(b, v))
    {
        Tape t;
        TapeParser p(&b[0], b.size(), 8, &t);

        if(!zq_tape_strings(p, v))
            return;

        for(size_t k = 0; k < t.f.size(); ++k)
        {
            int i = 0, n = 0;

            if(t.f[k].value <= 0 || sscanf(t.f[k].key.c_str(), "msg%d.portrait_tile%n", &i, &n) != 1 || n != (int)t.f[k].key.size() ||
               i < 0 || i >= msg_count)
                continue;

            int w = 1, h = 1;
            const std::string pre = t.f[k].key.substr(0, n - 4);        // "msg12.portrait_"

            for(size_t j = k + 1; j < t.f.size() && j < k + 12; ++j)
                if(t.f[j].key == pre + "tw") w = (int)t.f[j].value;
                else if(t.f[j].key == pre + "th") h = (int)t.f[j].value;

            TileUse u(ZQ_TU_STRING, i, 1, (int)t.f[k].value, Block(0, w, h));
            u.at.key = t.f[k].key;
            g_portraits.uses.push_back(u);
        }
    }

    for(size_t k = 0; k < g_portraits.uses.size(); ++k)
        fn(g_portraits.uses[k]);
}

// The misc data's save menus as they stand; the field that holds them. false: this quest has none.
bool save_menus(ZqSaveMenus &m, TapeField &field, int &v)
{
    std::vector<byte> rec;

    if(!zq255_misc_record(rec, &v) || v < 17)
        return false;

    std::map<std::string, TapeField>::const_iterator it = zq255.misc_fields.find("save_menus");

    if(it != zq255.misc_fields.end())
        field = it->second;
    else
    {
        Tape t;
        TapeParser p(rec.empty() ? NULL : &rec[0], rec.size(), 0, &t);
        const TapeField *f = zq_tape_misc(p, v) ? t.find("save_menus") : NULL;

        if(!f)
            return false;

        field = *f;
    }

    return m.read(field.bytes, v);
}

void menu_tiles(const TileFn &fn)
{
    std::vector<byte> rec;
    int v = 0;

    if(!zq255_misc_record(rec, &v) || v < 17)
        return;

    std::map<std::string, TapeField>::const_iterator it = zq255.misc_fields.find("save_menus");

    if(it != zq255.misc_fields.end())
        rec.insert(rec.end(), it->second.bytes.begin(), it->second.bytes.end());

    if(!g_menus.still(rec, v))
    {
        ZqSaveMenus m;
        TapeField f;

        if(!save_menus(m, f, v))
            return;

        for(size_t i = 0; i < m.menus.size(); ++i)
        {
            Tape t;
            TapeParser p(m.menus[i].empty() ? NULL : &m.menus[i][0], m.menus[i].size(), 0, &t);

            if(m.menus[i].empty() || !zq_tape_save_menu(p, v))
                continue;

            if(const int n = (int)t.get("cursor_tile"))
                g_menus.uses.push_back(TileUse(ZQ_TU_MENU, (int)i, 0, n, Block(0, 1, 1)));

            if(const int n = (int)t.get("bg_tile"))
                g_menus.uses.push_back(TileUse(ZQ_TU_MENU, (int)i, 1, n, Block(0, (int)t.get("bg_tw", 1), (int)t.get("bg_th", 1))));
        }
    }

    for(size_t k = 0; k < g_menus.uses.size(); ++k)
        fn(g_menus.uses[k]);
}

void each_tile_use(const TileFn &fn)
{
    combo_tiles(fn);
    item_tiles(fn);
    sprite_tiles(fn);
    hero_tiles(fn);
    misc_tiles(fn);
    guy_tiles(fn);
    subscreen_tiles(fn);
    string_tiles(fn);
    menu_tiles(fn);
}

const char *const kTileKinds[ZQ_TU_KINDS] =
{
    "Combos", "Combos", "Items", "Sprites", "Hero sprites", "Map styles", "Game icons", "DMaps", "Enemies", "Subscreens", "Subscreens",
    "Strings", "Save menus"
};

std::string name_of(const TileUse &u)
{
    const int i = u.at.id;
    char buf[64];

    if(!u.name.empty())
        return u.name;

    switch(u.at.what)
    {
    case ZQ_TU_COMBO: return numbered(i, zq_combo_label(i));
    case ZQ_TU_BEAM: return numbered(i, zq_combo_label(i)) + ": " + zq_combo_type_name(i) + " beam";

    case ZQ_TU_ITEM:
        if(i >= MAXITEMS)
        {
            std::map<int, Zq255Store::HighItem>::const_iterator it = zq255.high_items.find(i);
            return numbered(i, it == zq255.high_items.end() ? NULL : it->second.name.c_str());
        }

        return numbered(i, item_string[i]);

    case ZQ_TU_SPRITE: return numbered(i, zq_sprite_name(i).c_str());
    case ZQ_TU_STYLE: return kStyles[u.at.part];

    case ZQ_TU_OBJECT:
        snprintf(buf, sizeof(buf), "%d (", i);
        return buf + std::string(custom_subscreen[i].name) + numbered(u.at.part / 4, NULL).insert(0, "), object ");

    case ZQ_TU_DMAP: return numbered(i, DMaps[i].name) + ": " + kDMapMaps[u.at.part];
    case ZQ_TU_GUY: return numbered(i, guy_string[i]) + ": " + kGuyTiles[u.at.part];
    case ZQ_TU_STRING: return string_name(i) + (u.at.part ? " (portrait)" : " (background)");
    case ZQ_TU_MENU: return numbered(i + 1, NULL) + (u.at.part ? ": background" : ": cursor");
    }

    return numbered(i, NULL);
}

// ---- tiles that move -------------------------------------------------------------------------------

struct TileMove
{
    TilePlace at;
    int from, to;                           // the number as it is kept
};

std::vector<TileMove> g_tiles_ahead, g_tiles_done;      // what the next move changes; what the last one did

typedef std::map<int, std::vector<const TileMove *> > MovesById;

// Changes the numbers named by `keys` in a record. false: it doesn't read, or can't hold one.
bool change_fields(std::vector<byte> &rec, size_t at, bool (*schema)(TapeParser &, int), int v,
                   const std::vector<std::pair<std::string, const TileMove *> > &keys, bool back)
{
    Tape t;
    TapeParser p(rec.empty() ? NULL : &rec[0], rec.size(), at, &t);

    if(!schema(p, v) || p.pos != rec.size())
        return false;

    std::unordered_map<std::string, TapeField *> by_key;

    if(keys.size() > 8)
        for(size_t i = 0; i < t.f.size(); ++i)
            by_key[t.f[i].key] = &t.f[i];

    for(size_t k = 0; k < keys.size(); ++k)
    {
        const TileMove &m = *keys[k].second;
        const int old = back ? m.to : m.from, now = back ? m.from : m.to;
        TapeField *x = by_key.empty() ? t.find(keys[k].first.c_str()) : by_key.count(keys[k].first) ? by_key[keys[k].first] : NULL;

        if(!x || (x->value != old && x->value != now))
            continue;

        if(x->width < 4 && ((int64_t)now >> (8 * x->width)))
            return false;

        x->value = now;
    }

    std::vector<byte> out(rec.begin(), rec.begin() + at);
    t.encode(out);
    rec.swap(out);
    return true;
}

// Items, enemies and DMaps: the record editor and the writers go by their records. These are read before
// the numbers change: an edited record that no longer fits its item is given out no more.
struct Records
{
    std::vector<std::vector<byte> > recs;
    int v;
    bool read;

    Records() : v(0), read(false) {}

    void take(int what)
    {
        if(read)
            return;

        read = true;

        if(!(what == ZQ_TU_ITEM ? zq255_item_records_now(recs, &v) : what == ZQ_TU_GUY ? zq255_guy_records_now(recs, &v) :
             zq255_dmap_records_now(recs, &v)))
        {
            recs.clear();
            al_trace("Moved tiles: the %s records can't be read\n", kTileKinds[what]);
        }
    }
};

void change_records(int what, const MovesById &moves, bool back, Records &r)
{
    std::vector<std::vector<byte> > &recs = r.recs;
    const int v = r.v;

    for(MovesById::const_iterator it = moves.begin(); it != moves.end(); ++it)
    {
        if((size_t)it->first >= recs.size())
            continue;

        std::vector<std::pair<std::string, const TileMove *> > keys;

        for(size_t k = 0; k < it->second.size(); ++k)
            keys.push_back(std::make_pair(std::string(what == ZQ_TU_ITEM ? "tile" : what == ZQ_TU_GUY ? kGuyKeys[it->second[k]->at.part] :
                                                      kDMapKeys[it->second[k]->at.part]), it->second[k]));

        std::vector<byte> &rec = recs[it->first];

        if(change_fields(rec, 0, what == ZQ_TU_ITEM ? zq_tape_item : what == ZQ_TU_GUY ? zq_tape_guy : zq_tape_dmap, v, keys, back))
            (what == ZQ_TU_ITEM ? zq255.item_records : what == ZQ_TU_GUY ? zq255.guy_records : zq255.dmap_records)[it->first] = rec;
        else
            al_trace("Moved tiles: %s %d keeps its record\n", kTileKinds[what], it->first);
    }
}

// Puts the moved numbers in; back: the ones from before, where the moved ones still stand.
void put_tiles(const std::vector<TileMove> &moves, bool back)
{
    const bool newer = zq255_quest_is_newer();
    MovesById items, guys, dmaps, menus;
    std::vector<std::pair<std::string, const TileMove *> > hero, widgets, portraits;
    Records item_recs, guy_recs, dmap_recs;
    std::string why;

    for(size_t k = 0; newer && k < moves.size(); ++k)
        if(moves[k].at.what == ZQ_TU_ITEM || moves[k].at.what == ZQ_TU_GUY || moves[k].at.what == ZQ_TU_DMAP)
            (moves[k].at.what == ZQ_TU_ITEM ? item_recs : moves[k].at.what == ZQ_TU_GUY ? guy_recs : dmap_recs).take(moves[k].at.what);

    for(size_t k = 0; k < moves.size(); ++k)
    {
        const TileMove &m = moves[k];
        const int old = back ? m.to : m.from, now = back ? m.from : m.to;

        if(m.at.what == ZQ_TU_BEAM)
        {
            Q30Combo *x = zq255.combos[m.at.id];

            if(x && x->attributes[0] == old)
                x->attributes[0] = now;

            continue;
        }

        if(m.at.what == ZQ_TU_MENU)
        {
            menus[m.at.id].push_back(&m);
            continue;
        }

        if(!m.at.key.empty())
        {
            (m.at.what == ZQ_TU_HERO ? hero : m.at.what == ZQ_TU_WIDGET ? widgets : portraits).push_back(std::make_pair(m.at.key, &m));
            continue;
        }

        if(int *n = number_at(m.at))
        {
            if(*n != old)
                continue;

            *n = now;
        }

        if(newer && (m.at.what == ZQ_TU_ITEM || m.at.what == ZQ_TU_GUY || m.at.what == ZQ_TU_DMAP))
            (m.at.what == ZQ_TU_ITEM ? items : m.at.what == ZQ_TU_GUY ? guys : dmaps)[m.at.id].push_back(&m);
    }

    change_records(ZQ_TU_ITEM, items, back, item_recs);
    change_records(ZQ_TU_GUY, guys, back, guy_recs);
    change_records(ZQ_TU_DMAP, dmaps, back, dmap_recs);

    if(!hero.empty())
    {
        std::vector<byte> rec;
        int v = 0;

        if(!zq255_link_record(rec, &v) || !change_fields(rec, 0, zq_tape_link, v, hero, back) || !zq255_link_commit(rec, why))
            al_trace("Moved tiles: the Hero's sprites stay as they are: %s\n", why.c_str());
    }

    if(!widgets.empty())
    {
        std::vector<byte> body;
        int v = 0;

        if(!zq255_subs_section(body, &v, why) || !change_fields(body, 0, zq_tape_subscreens, v, widgets, back) ||
           !zq255_subs_put_section(body, why))
            al_trace("Moved tiles: the subscreens stay as they are: %s\n", why.c_str());
    }

    if(!portraits.empty())
    {
        const ZqQuestPart *part = zq_find_part(ID_STRINGS);
        std::vector<byte> b;
        std::map<std::string, TapeField> edits = zq255.string_fields;
        Tape t;

        if(part && zq_own_part_bytes(*part, b) && b.size() >= 8)
        {
            TapeParser p(&b[0], b.size(), 8, &t);
            zq_tape_strings(p, b[0] | (b[1] << 8));
            const TapeIndex x(t);

            for(size_t k = 0; k < portraits.size(); ++k)
            {
                const TileMove &m = *portraits[k].second;
                const TapeField *f = x.find(portraits[k].first);

                if(f && f->value == (back ? m.to : m.from))
                {
                    TapeField e = *f;
                    e.value = back ? m.from : m.to;
                    edits[e.key] = e;
                }
            }

            if(!zq255_strings_commit(edits, why))
                al_trace("Moved tiles: the strings' portraits stay as they are: %s\n", why.c_str());
        }
    }

    if(!menus.empty())
    {
        ZqSaveMenus sm;
        TapeField f;
        int v = 0;
        bool ok = save_menus(sm, f, v);

        for(MovesById::const_iterator it = menus.begin(); ok && it != menus.end(); ++it)
        {
            std::vector<std::pair<std::string, const TileMove *> > keys;

            for(size_t k = 0; k < it->second.size(); ++k)
                keys.push_back(std::make_pair(std::string(it->second[k]->at.part ? "bg_tile" : "cursor_tile"), it->second[k]));

            ok = (size_t)it->first < sm.menus.size() && change_fields(sm.menus[it->first], 0, zq_tape_save_menu, v, keys, back);
        }

        if(ok)
        {
            std::map<std::string, TapeField> edits = zq255.misc_fields;
            f.bytes = sm.write();
            f.width = (int)f.bytes.size();
            edits["save_menus"] = f;
            ok = zq255_misc_commit(edits, why);
        }

        if(!ok)
            al_trace("Moved tiles: the save menus stay as they are: %s\n", why.c_str());
    }
}

} // namespace

bool zq_tiles_looked_up_here()
{
    return zq255_quest_is_newer();
}

namespace
{

// The highest tile number the open quest's format holds for a kind of use: the first 2.55 builds still
// kept two bytes.
int most_tile(int what)
{
    static const struct { int what; dword id; int since; } wide[] =
    {
        { ZQ_TU_COMBO, ID_COMBOS, 11 }, { ZQ_TU_ITEM, ID_ITEMS, 36 }, { ZQ_TU_SPRITE, ID_WEAPONS, 7 }, { ZQ_TU_HERO, ID_LINKSPRITES, 6 },
        { ZQ_TU_STYLE, ID_COLORS, 3 }, { ZQ_TU_ICON, ID_ICONS, 10 }, { ZQ_TU_DMAP, ID_DMAPS, 11 }, { ZQ_TU_GUY, ID_GUYS, 36 },
        { ZQ_TU_STRING, ID_STRINGS, 6 }
    };

    for(size_t k = 0; k < sizeof(wide) / sizeof(wide[0]); ++k)
        if(wide[k].what == what)
        {
            const ZqQuestPart *part = zq_find_part(wide[k].id);
            byte v[2] = { 0, 0 };
            return part && zq_part_read(*part, 0, v, 2) && (v[0] | (v[1] << 8)) < wide[k].since ? 65535 : NEWMAXTILES - 1;
        }

    return NEWMAXTILES - 1;
}

} // namespace

bool zq_tiles_may_go(const ZqTileBlock &to, const ZqTileBlock *from)
{
    const Area dest(to), src(from ? *from : to);
    const int diff = from ? dest.top * TILES_PER_ROW + dest.left - src.top * TILES_PER_ROW - src.left : 0;
    const int by = from && !to.rect ? dest.first - src.first : diff;
    std::vector<int> t;
    List list;
    int most[ZQ_TU_KINDS];
    g_tiles_ahead.clear();

    if(!from && !TileProtection)
        return true;

    for(int k = 0; k < ZQ_TU_KINDS; ++k)
        most[k] = most_tile(k);

    each_tile_use([&](const TileUse &u)
    {
        tiles_of(u, t);
        size_t in = 0;

        if(from)
            for(size_t i = 0; i < t.size(); ++i)
                in += src.has(t[i]);

        if(in && in == t.size() && !u.fixed && u.tile() + by <= most[u.at.what])
        {
            TileMove m;
            m.at = u.at;
            m.from = u.stored;
            m.to = u.stored + by * u.scale;
            g_tiles_ahead.push_back(m);
            return;
        }

        for(size_t i = 0; !in && i < t.size(); ++i)
            in += dest.has(t[i]);

        if(in && TileProtection)
            list.add(kTileKinds[u.at.what], name_of(u));
    });

    if(list.ask("Tile Warning", "tiles", from != NULL))
        return true;

    g_tiles_ahead.clear();
    return false;
}

void zq_tiles_went()
{
    put_tiles(g_tiles_ahead, false);
    g_tiles_done.swap(g_tiles_ahead);
    g_tiles_ahead.clear();
}

void zq_tile_use_goes(int what, int id, int part, int diff)
{
    TileMove m;
    m.at = TilePlace(what, id, part);

    if(const int *n = number_at(m.at))
    {
        m.to = *n;
        m.from = *n - diff;
        g_tiles_done.push_back(m);
    }
}

void zq_tiles_move_forget()
{
    g_tiles_done.clear();
}

void zq_tiles_move_back()
{
    put_tiles(g_tiles_done, true);
    g_tiles_done.clear();
}

void zq_mark_used_tiles(bool *used)
{
    std::vector<int> t;

    if(zq255_quest_is_newer())
        each_tile_use([&](const TileUse &u)
        {
            tiles_of(u, t);

            for(size_t i = 0; i < t.size(); ++i)
                if(t[i] >= 0 && t[i] < NEWMAXTILES)
                    used[t[i]] = true;
        });
}

// ---- everything that names a combo -----------------------------------------------------------------

namespace
{

enum
{
    CU_NEXT, CU_LIFT, CU_LIFTUNDER, CU_PROMPT, CU_BUTTON, CU_FAIL, CU_ICE, CU_CHANGE, CU_LAST_OWN = CU_CHANGE,  // in a combo
    CU_DOOR, CU_POOL, CU_AUTO, CU_ALIAS, CU_FAVORITE, CU_SHOP, CU_SCREEN
};

enum { AUTO_ERASE = -1, AUTO_DISPLAY = -2 };                                            // CU_AUTO's b
enum { SC_SECRET = 176, SC_UNDER = SC_SECRET + 128, SC_FFC };                           // CU_SCREEN's b: a square before these
enum { DOOR_COMBOS = 14 + 9 * 20 };                                                     // CU_DOOR's b
enum { F_SECRETSNEXT = 165 };                                                           // upstream's mfSECRETSNEXT

struct ComboPlace
{
    int what, a, b;
};

ComboPlace combo_place(int what, int a, int b = 0)
{
    const ComboPlace p = { what, a, b };
    return p;
}

word &door_combo(int set, int n)
{
    DoorComboSet &d = DoorComboSets[set];

    if(n < 4) return d.walkthroughcombo[n];
    if(n < 6) return d.bombdoorcombo_u[n - 4];
    if(n < 8) return d.bombdoorcombo_d[n - 6];
    if(n < 11) return d.bombdoorcombo_l[n - 8];
    if(n < 14) return d.bombdoorcombo_r[n - 11];

    const int j = (n - 14) / 20, k = (n - 14) % 20;
    return k < 4 ? d.doorcombo_u[j][k] : k < 8 ? d.doorcombo_d[j][k - 4] : k < 14 ? d.doorcombo_l[j][k - 8] : d.doorcombo_r[j][k - 14];
}

int alias_combos(int i)                     // the sizes are kept one less
{
    const combo_alias &a = combo_aliases[i];
    return (comboa_lmasktotal(a.layermask) + 1) * (a.width + 1) * (a.height + 1);
}

template<class T> int number_in(T &x, const int *put)
{
    if(put)
        x = (T)*put;

    return (int)x;
}

// The combo a place names, or (put) names from now on; -1 when there is no such place any more.
int combo_at(const ComboPlace &p, const int *put = NULL)
{
    Q30Combo *const x = p.what <= CU_LAST_OWN && p.what != CU_NEXT ? zq255.combos[p.a] : NULL;
    Q30Trigger *const t = x && p.what >= CU_BUTTON && (size_t)p.b < x->triggers.size() ? &x->triggers[p.b] : NULL;

    switch(p.what)
    {
    case CU_NEXT: return number_in(combobuf[p.a].nextcombo, put);
    case CU_LIFT: return x ? number_in(x->liftcmb, put) : -1;
    case CU_LIFTUNDER: return x ? number_in(x->liftundercmb, put) : -1;

    case CU_PROMPT:
        if(x && put)
            x->attributes[p.b] += (*put - x->attributes[p.b] / 10000) * 10000;

        return x ? x->attributes[p.b] / 10000 : -1;

    case CU_BUTTON: return t ? number_in(t->prompt_cid, put) : -1;
    case CU_FAIL: return t ? number_in(t->fail_prompt_cid, put) : -1;
    case CU_ICE: return t ? number_in(t->force_ice_combo, put) : -1;
    case CU_CHANGE: return t ? number_in(t->trigchange, put) : -1;
    case CU_DOOR: return number_in(door_combo(p.a, p.b), put);
    case CU_POOL: return (size_t)p.b < combo_pools[p.a].combos.size() ? number_in(combo_pools[p.a].combos[p.b].cid, put) : -1;

    case CU_AUTO:
        if(p.b == AUTO_ERASE)
            return number_in(combo_autos[p.a].cid_erase, put);

        if(p.b == AUTO_DISPLAY)
            return number_in(combo_autos[p.a].cid_display, put);

        return (size_t)p.b < combo_autos[p.a].combos.size() ? number_in(combo_autos[p.a].combos[p.b].cid, put) : -1;

    case CU_ALIAS: return p.b < alias_combos(p.a) ? number_in(combo_aliases[p.a].combos[p.b], put) : -1;

    case CU_FAVORITE:
        if(!zq_favs_newer())
            return number_in(favorite_combos[p.a], put);

        return (size_t)p.a < zq255.fav_ids.size() ? number_in(zq255.fav_ids[p.a], put) : -1;

    case CU_SHOP:                           // (changed through the misc data: put_combos)
    {
        std::map<int, Q30BottleShop>::const_iterator it = zq255.bottle_shops.find(p.a);
        return it == zq255.bottle_shops.end() ? -1 : it->second.comb[p.b];
    }

    case CU_SCREEN:
    {
        if((size_t)p.a >= TheMaps.size())
            return -1;

        mapscr &m = TheMaps[p.a];

        if(p.b < SC_SECRET)
            return number_in(m.data[p.b], put);

        if(p.b < SC_UNDER)
            return number_in(m.secretcombo[p.b - SC_SECRET], put);

        if(p.b == SC_UNDER)
            return number_in(m.undercombo, put);

        return p.b - SC_FFC < m.ffc_count() ? number_in(m.ffdata[p.b - SC_FFC], put) : -1;
    }
    }

    return -1;
}

// What a combo's type makes of its attributes: the combos it shows as a prompt (with flag 13).
const struct { int type, attribute; bool locked; } kPrompts[] =
{
    { 59, 1, false }, { 59, 2, true },      // lock block, boss lock block
    { 61, 1, false }, { 61, 2, true },
    { 65, 1, false },                       // chests: plain, locked, boss
    { 67, 1, false }, { 67, 2, true },
    { 69, 1, false }, { 69, 2, true },
    { Q30C_SIGNPOST, 1, false },
    { Q30C_BUTTONPROMPT, 0, false }
};

// zero_too: a place where 2.53 counts combo 0 as a combo, not as none
typedef std::function<void(const ComboPlace &, int number, bool zero_too)> ComboFn;

void combos_of_combos(const ComboFn &fn)
{
    for(int i = 0; i < int(MAXCOMBOS); ++i)
    {
        if(combobuf[i].nextcombo)
            fn(combo_place(CU_NEXT, i), combobuf[i].nextcombo, false);

        const Q30Combo *x = zq255.combos[i];

        if(!x)
            continue;

        if(x->liftcmb)
            fn(combo_place(CU_LIFT, i), x->liftcmb, false);

        if(x->liftundercmb)
            fn(combo_place(CU_LIFTUNDER, i), x->liftundercmb, false);

        if(x->usrflags & CFLAG13)
            for(size_t k = 0; k < sizeof(kPrompts) / sizeof(kPrompts[0]); ++k)
                if(kPrompts[k].type == x->type && x->attributes[kPrompts[k].attribute] >= 10000)
                    fn(combo_place(CU_PROMPT, i, kPrompts[k].attribute), x->attributes[kPrompts[k].attribute] / 10000, false);

        for(size_t k = 0; k < x->triggers.size(); ++k)
        {
            const Q30Trigger &t = x->triggers[k];

            if(t.prompt_cid)
                fn(combo_place(CU_BUTTON, i, (int)k), t.prompt_cid, false);

            if(t.fail_prompt_cid)
                fn(combo_place(CU_FAIL, i, (int)k), t.fail_prompt_cid, false);

            if(t.force_ice_combo > 0)
                fn(combo_place(CU_ICE, i, (int)k), t.force_ice_combo, false);

            if(t.trigchange > 0 && t.flags.get(Q30TF_CMB_CHANGE_ABSOLUTE))
                fn(combo_place(CU_CHANGE, i, (int)k), t.trigchange, false);
        }
    }
}

void each_combo_use(const ComboFn &fn)
{
    const bool newer = zq255_quest_is_newer();
    combos_of_combos(fn);

    for(int i = 0; i < MAXDOORCOMBOSETS; ++i)
        for(int k = 0; k < DOOR_COMBOS; ++k)
            fn(combo_place(CU_DOOR, i, k), door_combo(i, k), true);

    for(int i = 0; newer && i < MAXCOMBOPOOLS; ++i)
        for(size_t k = 0; k < combo_pools[i].combos.size(); ++k)
            fn(combo_place(CU_POOL, i, (int)k), combo_pools[i].combos[k].cid, false);

    for(int i = 0; newer && i < MAXAUTOCOMBOS; ++i)
    {
        for(size_t k = 0; k < combo_autos[i].combos.size(); ++k)
            fn(combo_place(CU_AUTO, i, (int)k), combo_autos[i].combos[k].cid, false);

        fn(combo_place(CU_AUTO, i, AUTO_ERASE), combo_autos[i].cid_erase, false);
        fn(combo_place(CU_AUTO, i, AUTO_DISPLAY), combo_autos[i].cid_display, false);
    }

    for(int i = 0; i < MAXCOMBOALIASES; ++i)
        for(int k = 0, n = alias_combos(i); k < n; ++k)
            if(combo_aliases[i].combos[k])
                fn(combo_place(CU_ALIAS, i, k), combo_aliases[i].combos[k], false);

    if(zq_favs_newer())
    {
        for(int i = 0; i < ZQ_FAV_COUNT; ++i)
            if(zq_fav_kind(i) == ZQ_FAV_COMBO && zq_fav_id(i) > 0)
                fn(combo_place(CU_FAVORITE, i), zq_fav_id(i), false);
    }
    else
        for(int i = 0; i < MAXFAVORITECOMBOS; ++i)
            fn(combo_place(CU_FAVORITE, i), favorite_combos[i], true);

    for(std::map<int, Q30BottleShop>::const_iterator it = zq255.bottle_shops.begin(); newer && it != zq255.bottle_shops.end(); ++it)
        for(int k = 0; k < 3; ++k)
            if(it->second.comb[k])
                fn(combo_place(CU_SHOP, it->first, k), it->second.comb[k], false);

    for(int i = 0; i < map_count && i < MAXMAPS2; ++i)
        for(int j = 0; j < MAPSCRS; ++j)
        {
            const int scr = i * MAPSCRS + j;
            const mapscr &m = TheMaps[scr];

            if(newer && !(m.valid & mVALID))
                continue;

            for(int k = 0; k < SC_SECRET; ++k)
                fn(combo_place(CU_SCREEN, scr, k), m.data[k], true);

            for(int k = 0; k < SC_UNDER - SC_SECRET; ++k)
                fn(combo_place(CU_SCREEN, scr, SC_SECRET + k), m.secretcombo[k], true);

            fn(combo_place(CU_SCREEN, scr, SC_UNDER), m.undercombo, true);

            for(int k = 0, n = m.ffc_count(); k < n; ++k)
                if(m.ffdata[k])
                    fn(combo_place(CU_SCREEN, scr, SC_FFC + k), m.ffdata[k], false);
        }
}

const char *const kComboKinds[CU_SCREEN + 1] =
{
    "Combos", "Combos", "Combos", "Combos", "Combos", "Combos", "Combos", "Combos", "Door combo sets", "Combo pools", "Autocombos",
    "Combo aliases", "Favorites", "Bottle shops", "Screens"
};

std::string screen_name(int scr)
{
    char buf[48];
    snprintf(buf, sizeof(buf), "Map %d, screen %02X: ", scr / MAPSCRS + 1, scr % MAPSCRS);
    return buf;
}

std::string name_of(const ComboPlace &p)
{
    static const char *const doors[9] = { "wall", "locked", "shuttered", "boss", "bombed", "open", "unlocked", "open shuttered", "open boss" };
    char buf[96];

    if(p.what <= CU_LAST_OWN)
    {
        const std::string own = numbered(p.a, zq_combo_label(p.a)) + ": ";
        snprintf(buf, sizeof(buf), "trigger %d: ", p.b);

        switch(p.what)
        {
        case CU_NEXT: return own + "combo cycle";
        case CU_LIFT: return own + "lifted combo";
        case CU_LIFTUNDER: return own + "combo under the lifted one";
        case CU_BUTTON: return own + buf + "button prompt";
        case CU_FAIL: return own + buf + "button prompt when it fails";
        case CU_ICE: return own + buf + "ice block combo";
        case CU_CHANGE: return own + buf + "combo it changes to";
        }

        for(size_t k = 0; k < sizeof(kPrompts) / sizeof(kPrompts[0]); ++k)
            if(kPrompts[k].type == zq_combo_type(p.a) && kPrompts[k].attribute == p.b)
                return own + zq_combo_type_name(p.a) + (kPrompts[k].locked ? " prompt, locked" : " prompt");

        return own + "prompt";
    }

    switch(p.what)
    {
    case CU_DOOR:
    {
        const std::string own = numbered(p.a, DoorComboSets[p.a].name) + ": ";

        if(p.b < 4)
            snprintf(buf, sizeof(buf), "walk-through %d", p.b);
        else if(p.b < 14)
            snprintf(buf, sizeof(buf), "%s, bombed rubble %d", p.b < 6 ? "top" : p.b < 8 ? "bottom" : p.b < 11 ? "left" : "right",
                     p.b < 8 ? p.b % 2 : (p.b - 8) % 3);
        else
        {
            const int k = (p.b - 14) % 20;
            snprintf(buf, sizeof(buf), "%s, %s %d", k < 4 ? "top" : k < 8 ? "bottom" : k < 14 ? "left" : "right", doors[(p.b - 14) / 20],
                     k < 8 ? k % 4 : (k - 8) % 6);
        }

        return own + buf;
    }

    case CU_POOL: snprintf(buf, sizeof(buf), "%d: entry %d", p.a, p.b); break;

    case CU_AUTO:
        if(p.b < 0)
            snprintf(buf, sizeof(buf), "%d: %s", p.a, p.b == AUTO_ERASE ? "erase combo" : "display combo");
        else
            snprintf(buf, sizeof(buf), "%d: slot %d", p.a, p.b);

        break;

    case CU_ALIAS: snprintf(buf, sizeof(buf), "%d: combo %d", p.a, p.b); break;
    case CU_FAVORITE: snprintf(buf, sizeof(buf), "%d", p.a); break;
    case CU_SHOP: snprintf(buf, sizeof(buf), "%s: slot %d", numbered(p.a, zq255.bottle_shops[p.a].name).c_str(), p.b + 1); break;

    default:
        if(p.b < SC_SECRET)
            snprintf(buf, sizeof(buf), "square %d", p.b);
        else if(p.b < SC_UNDER)
            snprintf(buf, sizeof(buf), "secret combo %d", p.b - SC_SECRET);
        else if(p.b == SC_UNDER)
            snprintf(buf, sizeof(buf), "under combo");
        else
            snprintf(buf, sizeof(buf), "FFC %d", p.b - SC_FFC + 1);

        return screen_name(p.a) + buf;
    }

    return buf;
}

// ---- combos that belong together by their place: "the next combo" and the like ---------------------

struct Groups
{
    std::vector<int> up;

    Groups() : up(int(MAXCOMBOS))
    {
        for(size_t i = 0; i < up.size(); ++i)
            up[i] = (int)i;
    }

    int top(int i)
    {
        while(up[i] != i)
            i = up[i] = up[up[i]];

        return i;
    }

    void join(int a, int b)
    {
        if(b >= 0 && b < (int)up.size())
            up[top(a)] = top(b);
    }
};

void join_groups(Groups &g)
{
    for(int q = 0; q < int(MAXCOMBOS); ++q)
    {
        const Q30Combo *x = zq255.combos[q];
        bool next = combobuf[q].flag == F_SECRETSNEXT;

        for(size_t k = 0; x && k < x->triggers.size(); ++k)
            if(x->triggers[k].trigchange && !x->triggers[k].flags.get(Q30TF_CMB_CHANGE_ABSOLUTE))
                g.join(q, q + x->triggers[k].trigchange);

        switch(zq_combo_type(q))
        {
        case 28:                                                    // ground beneath the hammer
        case 59: case 60: case 61: case 62:                         // lock blocks
        case 65: case 66: case 67: case 68: case 69: case 70:       // chests
        case 106: case 107: case 108: case 109:                     // steps
        case 129: case 130: case 131: case 137: case 138: case 139: case 141:   // what a slash changes
        case Q30C_CRUMBLE:
            next = true;
            break;

        case Q30C_CSWITCH:
        case Q30C_CSWITCHBLOCK:
            if(x)
                g.join(q, q + x->attributes[0] / 10000);

            break;

        case Q30C_LIGHTTARGET:
            if(x && (x->usrflags & CFLAG1))
                g.join(q, q - 1);
            else
                next = true;

            break;

        case Q30C_STEPSFX:
            next = next || (x && (x->usrflags & (CFLAG1 | CFLAG3)) == CFLAG1);
            break;
        }

        if(next)
            g.join(q, q + 1);
    }
}

std::string combo_numbers(const std::vector<int> &c)
{
    std::string s;

    for(size_t i = 0; i < c.size(); ++i)
    {
        size_t e = i;

        while(e + 1 < c.size() && c[e + 1] == c[e] + 1)
            ++e;

        char buf[32];
        snprintf(buf, sizeof(buf), e > i ? "%d-%d" : "%d", c[i], c[e]);
        s += std::string(s.empty() ? "" : ", ") + buf;
        i = e;
    }

    return s;
}

// The groups a move or copy would tear apart or write over, of those with a combo that is used.
void tell_groups(List &list, const std::vector<byte> &used, int to, int count, int from)
{
    Groups g;
    join_groups(g);
    std::map<int, std::vector<int> > groups;

    for(int q = 0; q < int(MAXCOMBOS); ++q)
        if(g.top(q) != q || g.up[q] != q)
            groups[g.top(q)].push_back(q);

    for(std::map<int, std::vector<int> >::iterator it = groups.begin(); it != groups.end(); ++it)
    {
        std::vector<int> &all = it->second;
        std::vector<int> in[2], out[2];     // the source, the destination
        bool any = false;
        all.push_back(it->first);
        std::sort(all.begin(), all.end());

        for(size_t k = 0; k < all.size(); ++k)
        {
            any = any || used[all[k]];
            (from >= 0 && all[k] >= from && all[k] < from + count ? in : out)[0].push_back(all[k]);
            (all[k] >= to && all[k] < to + count ? in : out)[1].push_back(all[k]);
        }

        if(!any || (from >= 0 && out[0].empty()))
            continue;                       // not used, or all of it moves

        if(!in[0].empty())
            list.add("Broken groups of combos that follow each other", combo_numbers(in[0]) + " would move, " + combo_numbers(out[0]) + " would stay");
        else if(!in[1].empty())
            list.add("Broken groups of combos that follow each other", combo_numbers(in[1]) + " would be overwritten" +
                     (out[1].empty() ? "" : ", " + combo_numbers(out[1]) + " would stay"));
    }
}

// ---- combos that move ------------------------------------------------------------------------------

struct ComboMove
{
    int from, to, count;
    std::vector<ComboPlace> places;

    ComboMove() : from(0), to(0), count(0) {}
};

ComboMove g_combos_ahead, g_combos_done;

void put_combos(const ComboMove &m, bool back)
{
    const int diff = back ? m.from - m.to : m.to - m.from, first = back ? m.to : m.from;
    std::vector<ComboPlace> shops;

    for(size_t k = 0; k < m.places.size(); ++k)
    {
        const ComboPlace &p = m.places[k];

        if(back && p.what <= CU_LAST_OWN)
            continue;                       // the combos themselves are back as they were

        const int now = combo_at(p), then = now + diff;

        if(now < first || now >= first + m.count)
            continue;

        if(p.what == CU_SHOP)
            shops.push_back(p);
        else
            combo_at(p, &then);
    }

    if(shops.empty())
        return;

    std::map<std::string, TapeField> edits = zq255.misc_fields;
    std::vector<byte> rec;
    std::string why;
    int v = 0;
    Tape t;

    if(zq255_misc_record(rec, &v))
    {
        TapeParser p(rec.empty() ? NULL : &rec[0], rec.size(), 0, &t);
        zq_tape_misc(p, v);
    }

    for(size_t k = 0; k < shops.size(); ++k)
    {
        char key[32];
        snprintf(key, sizeof(key), "bs%d.combo%d", shops[k].a, shops[k].b);
        const TapeField *f = t.find(key);

        if(!f)
            continue;

        TapeField e = *f;
        e.value = combo_at(shops[k]) + diff;
        edits[key] = e;
    }

    if(!zq255_misc_commit(edits, why))
        al_trace("Moved combos: the bottle shops stay as they are: %s\n", why.c_str());
}

} // namespace

bool zq_combos_may_go(int to, int count, int from)
{
    const bool newer = zq255_quest_is_newer(), protect = zq_opt_on() && zq_opt.combo_protection != 0;
    const int diff = to - from;
    std::vector<byte> used(protect ? int(MAXCOMBOS) : 0);
    List list;
    int scr = -1, squares = 0;
    g_combos_ahead = ComboMove();
    g_combos_ahead.from = from;
    g_combos_ahead.to = to;
    g_combos_ahead.count = count;

    if(from < 0 && !protect)
        return true;

    struct Squares                          // a screen's squares are one line
    {
        static void tell(List &list, int &scr, int &squares)
        {
            char buf[32];

            if(squares)
            {
                snprintf(buf, sizeof(buf), squares == 1 ? "%d square" : "%d squares", squares);
                list.add(kComboKinds[CU_SCREEN], screen_name(scr) + buf);
            }

            squares = 0;
        }
    };

    each_combo_use([&](const ComboPlace &p, int n, bool zero_too)
    {
        if(n > 0 && (size_t)n < used.size())
            used[n] = 1;

        if(from >= 0 && n >= from && n < from + count && (n || (!newer && zero_too)))
        {
            if(n + diff < int(MAXCOMBOS))
                g_combos_ahead.places.push_back(p);

            return;
        }

        if(!protect || n <= 0 || n < to || n >= to + count)
            return;

        if(p.what == CU_SCREEN && p.b < SC_SECRET)
        {
            if(p.a != scr)
                Squares::tell(list, scr, squares);

            scr = p.a;
            ++squares;
            return;
        }

        Squares::tell(list, scr, squares);
        list.add(kComboKinds[p.what], name_of(p));
    });

    Squares::tell(list, scr, squares);

    if(protect && newer)
        tell_groups(list, used, to, count, from);

    if(list.ask("Combo Warning", "combos", from >= 0))
        return true;

    g_combos_ahead = ComboMove();
    return false;
}

void zq_combos_went()
{
    put_combos(g_combos_ahead, false);

    if(g_combos_ahead.from >= 0 && g_combos_ahead.count > 0)
        zq_undo_combos_moved(g_combos_ahead.from, g_combos_ahead.to, g_combos_ahead.count);

    std::swap(g_combos_done, g_combos_ahead);
    g_combos_ahead = ComboMove();
}

void zq_combos_move_forget()
{
    g_combos_done = ComboMove();
}

void zq_combos_move_back()
{
    put_combos(g_combos_done, true);

    if(g_combos_done.from >= 0 && g_combos_done.count > 0)
        zq_undo_combos_back(g_combos_done.from, g_combos_done.to, g_combos_done.count);

    g_combos_done = ComboMove();
}

void zq_moves_forget()
{
    g_tiles_ahead.clear();
    g_tiles_done.clear();
    g_combos_ahead = g_combos_done = ComboMove();
    g_frozen = g_widgets = g_portraits = g_menus = Kept();
}

// ---- -qst-move-test in.qst out.qst report.txt steps ------------------------------------------------

int load_quest(const char *filename, bool compressed, bool encrypted);      // zq_class.cpp
extern bool skip_quest_password;
void move_combos(int &tile, int &tile2, int &copy, int &copycnt);           // zq_tiles.cpp
void copy_combos(int &tile, int &tile2, int &copy, int &copycnt, bool masscopy);
bool copy_tiles(int &tile, int &tile2, int &copy, int &copycnt, bool rect_sel, bool move);
void go_tiles();
void comeback_tiles();
void go_combos();
void comeback_combos();
void reset_combo_animations();
void reset_combo_animations2();
void setup_combo_animations();
void setup_combo_animations2();

namespace
{

typedef std::map<std::string, std::string> Snapshot;

// Everything that uses tiles or combos, by name, and what the quest's parts would be saved as.
Snapshot snapshot(bool parts)
{
    Snapshot s;
    char buf[64];
    std::vector<int> t;

    each_tile_use([&](const TileUse &u)
    {
        tiles_of(u, t);
        snprintf(buf, sizeof(buf), "tile %d (%d of them)", u.stored, (int)t.size());
        s[std::string(kTileKinds[u.at.what]) + ": " + name_of(u) + (u.at.key.empty() ? "" : " [" + u.at.key + "]")] = buf;
    });

    int scr = -1;
    unsigned sum = 0;
    each_combo_use([&](const ComboPlace &p, int n, bool)
    {
        if(p.what == CU_SCREEN && p.b < SC_SECRET)
        {
            sum = (p.a == scr && p.b ? sum : 0) * 31 + (unsigned)n;
            scr = p.a;

            if(p.b == SC_SECRET - 1)
            {
                snprintf(buf, sizeof(buf), "%08x", sum);
                s["Screens: " + screen_name(p.a) + "squares"] = buf;
            }

            return;
        }

        if(n <= 0)
            return;

        snprintf(buf, sizeof(buf), "combo %d", n);
        s[std::string(kComboKinds[p.what]) + ": " + name_of(p)] = buf;
    });

    std::vector<byte> b;

    for(size_t i = 0; parts && i < zq_quest_file.parts.size(); ++i)
    {
        const dword id = zq_quest_file.parts[i].id;
        unsigned h = 2166136261u;

        if(!zq_own_part_bytes(zq_quest_file.parts[i], b))
        {
            b.clear();
            h = 0;
        }

        for(size_t k = 0; k < b.size(); ++k)
            h = (h ^ b[k]) * 16777619u;

        snprintf(buf, sizeof(buf), "%d bytes, %08x", (int)b.size(), h);
        char name[24];
        snprintf(name, sizeof(name), "section %c%c%c%c", (char)(id >> 24), (char)(id >> 16), (char)(id >> 8), (char)id);
        s[name] = buf;
    }

    return s;
}

void tell_changes(FILE *f, const Snapshot &a, const Snapshot &b, int most)
{
    int n = 0;

    for(Snapshot::const_iterator it = a.begin(); it != a.end(); ++it)
    {
        Snapshot::const_iterator o = b.find(it->first);

        if(o != b.end() && o->second == it->second)
            continue;

        if(++n <= most)
            fprintf(f, "  %s: %s -> %s\n", it->first.c_str(), it->second.c_str(), o == b.end() ? "gone" : o->second.c_str());
    }

    for(Snapshot::const_iterator it = b.begin(); it != b.end(); ++it)
        if(!a.count(it->first) && ++n <= most)
            fprintf(f, "  %s: new, %s\n", it->first.c_str(), it->second.c_str());

    fprintf(f, "  %d changes%s\n", n, n > most ? " (the first ones shown)" : "");
}

} // namespace

// The steps, with ';' between them: "mc to from count" moves combos, "cc to from count [last]" copies
// them (up to last), "mt to first last" and "ct" move and copy tiles, "mr" and "cr" rectangles of
// tiles, "uc" and "ut" undo; "no" and "yes" answer the lists from there on; "all" shows every use.
int zq_move_test(const char *in, const char *out, const char *report, const char *steps)
{
    skip_quest_password = true;
    zq_batch_load = true;
    FILE *f = fopen(report, "w");

    if(!f)
        return 9;

    int ret = load_quest(in, true, true);
    std::string why, todo = steps;

    if(ret == qe_OK)
    {
        g_test = f;
        g_test_yes = true;
        TileProtection = 1;
        zq_opt.combo_protection = 1;
        reset_combo_animations();               // as both pages do when they open
        reset_combo_animations2();
        const Snapshot start = snapshot(true);
        Snapshot last = start;
        fprintf(f, "%d uses and sections, Combo Protection %s\n", (int)start.size(), zq_opt_on() ? "on" : "not in this interface");

        while(!todo.empty())
        {
            const size_t end = todo.find(';');
            const std::string step = todo.substr(0, end);
            todo = end == std::string::npos ? "" : todo.substr(end + 1);
            char what[8] = "";
            int a = 0, b = 0, c = 0, d = -1;

            if(sscanf(step.c_str(), " %7s %d %d %d %d", what, &a, &b, &c, &d) < 1)
                continue;

            const std::string w = what;
            fprintf(f, "== %s\n", step.c_str());

            if(w == "yes" || w == "no")
            {
                g_test_yes = w == "yes";
                continue;
            }

            if(w == "all")
            {
                tell_changes(f, Snapshot(), snapshot(true), 1000000);
                continue;
            }

            if(w == "mc")
            {
                int to = a, to2 = a, from = b, count = c;
                move_combos(to, to2, from, count);
            }
            else if(w == "cc")
            {
                int to = a, to2 = d < 0 ? a : d, from = b, count = c;
                go_combos();
                copy_combos(to, to2, from, count, d >= 0);
            }
            else if(w == "mt" || w == "ct" || w == "mr" || w == "cr")
            {
                int to = a, to2 = a, from = b, count = c - b + 1;
                fprintf(f, "  %s\n", copy_tiles(to, to2, from, count, w[1] == 'r', w[0] == 'm') ? "done" : "not done");
            }
            else if(w == "uc")
                comeback_combos();
            else if(w == "ut")
                comeback_tiles();
            else
                fprintf(f, "  unknown\n");

            if(w[1] == 't' || w[1] == 'r')      // as the tile page does when it closes
            {
                setup_combo_animations();
                setup_combo_animations2();
            }

            const Snapshot now = snapshot(true);
            tell_changes(f, last, now, 60);

            if(w == "uc" || w == "ut")
            {
                fprintf(f, "  against the start:\n");
                tell_changes(f, start, now, 60);
            }

            last = now;
        }

        g_test = NULL;
        ret = zq_save_own_format(out, true, why);
        fprintf(f, "save: %d %s\n", ret, why.c_str());

        if(ret == qe_OK)
        {
            ret = load_quest(out, true, true);
            fprintf(f, "opened again: %d\n", ret);
            tell_changes(f, last, snapshot(true), 60);
        }
    }

    fclose(f);
    return ret;
}
