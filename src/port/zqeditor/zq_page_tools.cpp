// See zq_page_tools.h.

#include "precompiled.h" //always first

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <chrono>
#include <string>
#include <utility>
#include <vector>

#include "zquest.h"
#include "zq_misc.h"
#include "zq_files.h"
#include "zq_tiles.h"
#include "tiles.h"
#include "zsys.h"
#include "zq_ask.h"
#include "zq_exports.h"
#include "zq_page_tools.h"
#include "zq_q255.h"
#include "zq_q255_store.h"
#include "zq_sections.h"
#include "zq_writers.h"
#include "qst.h"

extern bool saved;
void zq_newer_file_done(bool saving, const char *path, bool ok, const std::string &why, const std::string &note);  // zq_files.cpp
void zq255_combo_whole(int i, Q30Combo &x);             // zqw_combos.cpp
void zq255_combo_put(int i, const Q30Combo &x);         // zq_combo_editor.cpp
void setup_combo_animations();
void setup_combo_animations2();

namespace
{

// The selected tiles: a run, or the rectangle whose corners two of them are.
struct Tiles
{
    bool rect;
    int first, last, left, rows, cols;

    Tiles(int a, int b, bool r) : rect(r), first((std::min)(a, b)), last((std::max)(a, b))
    {
        const int top = tile_row(first);
        left = (std::min)(tile_col(a), tile_col(b));
        rows = tile_row(last) - top + 1;
        cols = abs(tile_col(a) - tile_col(b)) + 1;

        if(rect)
        {
            first = top * TILES_PER_ROW + left;
            last = first + (rows - 1) * TILES_PER_ROW + cols - 1;
        }
    }

    int count() const { return rect ? rows * cols : last - first + 1; }
    int at(int i) const { return rect ? first + i / cols * TILES_PER_ROW + i % cols : first + i; }

    ZqTileBlock block() const
    {
        const ZqTileBlock b = { rect, first, last };
        return b;
    }
};

ZqAskNum number(const char *label, int value, int lo, int hi)
{
    const ZqAskNum n = { label, value, lo, hi, false };
    return n;
}

void tiles_done()
{
    register_blank_tiles();
    register_used_tiles();
    saved = false;
}

void put_tile(int t, const tiledata &from)
{
    reset_tile(newtilebuf, t, from.format);
    memcpy(newtilebuf[t].data, from.data, tilesize(from.format));
}

// src over (or beneath) dest, both as they were before.
void lay_over(int dest, int src, int cs, bool under)
{
    byte px[256];
    unpack_tile(newundotilebuf, dest, 0, true);
    memcpy(px, unpackbuf, sizeof(px));
    unpack_tile(newundotilebuf, src, 0, true);
    const int add = newundotilebuf[src].format > tf4Bit ? 0 : (cs & 15) << CSET_SHFT;

    for(int i = 0; i < 256; ++i)
        if(unpackbuf[i] && (!under || !px[i]))
            px[i] = (byte)(unpackbuf[i] + add);

    pack_tile(newtilebuf, px, dest);
}

void tile_from_picture(BITMAP *from, int x, int y, int t, bool eight)
{
    byte px[256];

    for(int i = 0; i < 256; ++i)
        px[i] = (byte)(from->line[y + i / 16][x + i % 16] & (eight ? 0xFF : 0x0F));

    reset_tile(newtilebuf, t, eight ? tf8Bit : tf4Bit);
    pack_tile(newtilebuf, px, t);
}

std::string tiles_text(int first, int last)
{
    char buf[64];
    snprintf(buf, sizeof(buf), first == last ? "tile %d" : "tiles %d to %d", first, last);
    return buf;
}

} // namespace

// ---- tiles in between, tiles taken out ------------------------------------------------------------

bool zq_tiles_do_insert(int first, int count, bool remove)
{
    const int limit = zq_tile_limit(), rest = limit - first - count;    // the ones that move along

    if(first < 0 || count <= 0 || rest < 0)
        return false;

    if(rest)
    {
        int to = remove ? first : first + count, to2 = to + rest - 1, from = remove ? first + count : first, n = rest;
        return copy_tiles(to, to2, from, n, false, true);
    }

    // (nothing comes after them: they are blank then, either way)
    const ZqTileBlock b = { false, first, limit - 1 };

    if(!zq_tiles_may_go(b, NULL))
        return false;

    go_tiles();

    for(int t = first; t < limit; ++t)
        reset_tile(newtilebuf, t, tf4Bit);

    tiles_done();
    return true;
}

bool zq_tiles_insert(int &tile, int &tile2, int &copy, int &copycnt, bool rect, bool remove)
{
    const int first = (std::min)(tile, tile2), last = (std::max)(tile, tile2), count = last - first + 1, limit = zq_tile_limit();
    char buf[200];
    int lost = 0;

    if(!remove)
        for(int t = (std::max)(first, limit - count); t < limit; ++t)
            lost += blank_tile_table[t] ? 0 : 1;

    ZqAsk a;
    a.title = remove ? "Remove Tiles" : "Insert Tiles";

    if(remove)
        a.text = "Take out " + tiles_text(first, last) + "?";
    else
    {
        if(count > 1)
            snprintf(buf, sizeof(buf), "Put %d blank tiles before tile %d?", count, first);
        else
            snprintf(buf, sizeof(buf), "Put a blank tile before tile %d?", first);

        a.text = buf;
    }

    snprintf(buf, sizeof(buf), "Every tile after that moves %s by %d, and what uses it follows.", remove ? "back" : "on", count);
    a.help = buf;

    if(rect && tile_row(first) != tile_row(last) && (first % TILES_PER_ROW || (last + 1) % TILES_PER_ROW))
        a.help += "\nThe tiles are counted as a run here, not as the rectangle that is selected.";

    if(lost)
    {
        snprintf(buf, sizeof(buf), "\n%d of the quest's last tiles aren't blank and will be gone.", lost);
        a.text += buf;
    }

    a.buttons.push_back(remove ? "Remove" : "Insert");
    a.buttons.push_back("Cancel");

    if(zq_ask(a) != 0)
        return false;

    const bool done = zq_tiles_do_insert(first, count, remove);
    copy = -1;
    copycnt = 0;
    tile = tile2 = first;
    return done;
}

// ---- filling and laying over ----------------------------------------------------------------------

bool zq_tiles_do_fill(const ZqTileBlock &to, int from)
{
    const Tiles d(to.first, to.last, to.rect);

    if(from < 0 || d.last >= zq_tile_limit() || !zq_tiles_may_go(d.block(), NULL))
        return false;

    go_tiles();

    for(int i = 0; i < d.count(); ++i)
        put_tile(d.at(i), newundotilebuf[from]);

    tiles_done();
    return true;
}

bool zq_tiles_fill(int &tile, int &tile2, int &copy, int copycnt, bool rect, bool keep)
{
    if(copy < 0)
        return false;

    const ZqTileBlock to = { rect, tile, tile2 };

    if(!zq_tiles_do_fill(to, Tiles(copy, copy + (std::max)(copycnt, 1) - 1, rect).first))
        return false;

    if(!keep)
    {
        copy = -1;
        tile = tile2 = (std::min)(tile, tile2);
    }

    return true;
}

bool zq_tiles_do_overlay(const ZqTileBlock &to, const ZqTileBlock &from, int cs, bool under, bool each, bool right)
{
    const Tiles d(to.first, to.last, to.rect), s(from.first, from.last, from.rect);
    const bool one = d.count() == 1;
    // as Paste: as much as is copied when one tile is selected, else what fits both
    const int rows = one ? s.rows : (std::min)(s.rows, d.rows), cols = one ? s.cols : (std::min)(s.cols, d.cols);
    const int n = each ? d.count() : d.rect ? rows * cols : one ? s.count() : (std::min)(s.count(), d.count());
    // (right: the last columns or tiles of both meet, not the first)
    const int d_first = !right ? d.first : d.first + (d.rect ? (one ? 1 : d.cols) - cols : d.count() - n);
    const int s_first = !right ? s.first : s.first + (d.rect ? s.cols - cols : s.count() - n);
    std::vector<std::pair<int, int> > todo;

    for(int i = 0; i < n; ++i)
        todo.push_back(each ? std::make_pair(d.at(i), s.first) :
                       d.rect ? std::make_pair(d_first + i / cols * TILES_PER_ROW + i % cols, s_first + i / cols * TILES_PER_ROW + i % cols) :
                       std::make_pair(d_first + i, s_first + i));

    if(todo.empty() || todo.front().first < 0 || todo.back().first >= zq_tile_limit())
        return false;

    const ZqTileBlock over = { d.rect, todo.front().first, todo.back().first };

    if(!zq_tiles_may_go(over, NULL))
        return false;

    go_tiles();

    for(size_t i = 0; i < todo.size(); ++i)
        lay_over(todo[i].first, todo[i].second, cs, under);

    tiles_done();
    return true;
}

bool zq_tiles_overlay(int tile, int tile2, int copy, int copycnt, bool rect, int cs, bool under, bool each, bool right)
{
    if(copy < 0)
        return false;

    const ZqTileBlock to = { rect, tile, tile2 }, from = { rect, copy, copy + (std::max)(copycnt, 1) - 1 };
    return zq_tiles_do_overlay(to, from, cs, under, each, right && !each);
}

// ---- shifting, scaling and turning ----------------------------------------------------------------

bool zq_tiles_slide(int tile, int tile2, int dx, int dy, bool clear)
{
    const Tiles b(tile, tile2, true);
    const int w = b.cols * 16, h = b.rows * 16;
    std::vector<byte> px((size_t)w * h);

    for(int i = 0; i < b.count(); ++i)
    {
        if(newtilebuf[b.at(i)].format != newtilebuf[b.first].format)
            return false;

        unpack_tile(newtilebuf, b.at(i), 0, true);

        for(int y = 0; y < 16; ++y)
            memcpy(&px[(size_t)(i / b.cols * 16 + y) * w + i % b.cols * 16], unpackbuf + y * 16, 16);
    }

    go_tiles();

    for(int i = 0; i < b.count(); ++i)
    {
        byte out[256];

        for(int k = 0; k < 256; ++k)
        {
            const int x = i % b.cols * 16 + k % 16 - dx, y = i / b.cols * 16 + k / 16 - dy;
            const bool off = x < 0 || x >= w || y < 0 || y >= h;
            out[k] = clear && off ? 0 : px[(size_t)((y % h + h) % h) * w + (x % w + w) % w];
        }

        pack_tile(newtilebuf, out, b.at(i));
    }

    register_blank_tiles();
    saved = false;
    return true;
}

// The block w x h tiles large, or (degrees not 0) as large as it is and turned clockwise.
bool zq_tiles_do_shape(const ZqTileBlock &what, int w, int h, double degrees, int cs, std::string &why)
{
    const Tiles s(what.first, what.last, true);
    char buf[160];

    if(s.left + w > TILES_PER_ROW)
    {
        snprintf(buf, sizeof(buf), "%d tiles don't fit side by side there: the row ends after %d.", w, TILES_PER_ROW - s.left);
        why = buf;
        return false;
    }

    if(s.first + (h - 1) * TILES_PER_ROW + w > zq_tile_limit())
    {
        why = "The block would go on past the last tile.";
        return false;
    }

    // (what a smaller block leaves over is blank afterwards)
    const int rows = (std::max)(h, s.rows), cols = (std::max)(w, s.cols);
    const ZqTileBlock all = { true, s.first, s.first + (rows - 1) * TILES_PER_ROW + cols - 1 };

    if(!zq_tiles_may_go(all, NULL))
        return false;

    go_tiles();
    bool eight = false;
    BITMAP *from = create_bitmap_ex(8, s.cols * 16, s.rows * 16), *to = create_bitmap_ex(8, w * 16, h * 16);
    clear_bitmap(from);
    clear_bitmap(to);

    for(int i = 0; i < s.count(); ++i)
    {
        eight = eight || newtilebuf[s.at(i)].format == tf8Bit;
        overtile16(from, s.at(i), i % s.cols * 16, i / s.cols * 16, cs, 0);
    }

    if(degrees != 0)
        rotate_sprite(to, from, 0, 0, ftofix(degrees * 256 / 360));
    else
        stretch_blit(from, to, 0, 0, from->w, from->h, 0, 0, to->w, to->h);

    for(int y = 0; y < rows; ++y)
        for(int x = 0; x < cols; ++x)
        {
            const int t = s.first + y * TILES_PER_ROW + x;

            if(x < w && y < h)
                tile_from_picture(to, x * 16, y * 16, t, eight);
            else
                reset_tile(newtilebuf, t, tf4Bit);
        }

    destroy_bitmap(from);
    destroy_bitmap(to);
    tiles_done();
    return true;
}

namespace
{

bool shape(const Tiles &s, int w, int h, double degrees, int cs)
{
    std::string why;

    if(zq_tiles_do_shape(s.block(), w, h, degrees, cs, why))
        return true;

    if(!why.empty())
        zq_tell("Tiles", why);

    return false;
}

std::string block_text(const Tiles &s)
{
    char buf[80];
    snprintf(buf, sizeof(buf), "The selected block is %d x %d tiles large.", s.cols, s.rows);
    return buf;
}

} // namespace

bool zq_tiles_scale(int tile, int tile2, int cs)
{
    const Tiles s(tile, tile2, true);
    ZqAsk a;
    a.title = "Scale Tiles";
    a.text = block_text(s);
    a.help = "It keeps its top left tile and becomes:";
    a.nums.push_back(number("tiles wide", s.cols, 1, TILES_PER_ROW));
    a.nums.push_back(number("tiles high", (std::min)(s.rows, 20), 1, 20));
    a.buttons.push_back("Scale");
    a.buttons.push_back("Cancel");

    if(zq_ask(a) != 0 || (a.nums[0].value == s.cols && a.nums[1].value == s.rows))
        return false;

    return shape(s, a.nums[0].value, a.nums[1].value, 0, cs);
}

bool zq_tiles_turn(int tile, int tile2, int cs)
{
    static double degrees = 45;
    const Tiles s(tile, tile2, true);
    ZqAsk a;
    a.title = "Turn Tiles";
    a.text = block_text(s);
    a.help = "It turns around its middle; what leaves the block is gone. The picture loses a little each time, and "
             "turning it back doesn't undo that (U does).";
    ZqAskReal r = { "degrees, clockwise", degrees, -360, 360 };
    a.reals.push_back(r);
    a.buttons.push_back("Turn");
    a.buttons.push_back("Cancel");

    if(zq_ask(a) != 0 || a.reals[0].value == 0)
        return false;

    degrees = a.reals[0].value;
    return shape(s, s.cols, s.rows, degrees, cs);
}

// ---- .ztile files ---------------------------------------------------------------------------------

bool zq_tiles_save(int tile, int tile2, bool rect)
{
    const Tiles b(tile, tile2, rect);
    // a file holds a run of tiles: of a block in several rows only the tile under the cursor
    const bool run = !b.rect || b.rows == 1 || b.cols == TILES_PER_ROW;
    const int first = run ? b.first : tile, count = run ? b.last - b.first + 1 : 1;
    const std::string title = "Save " + tiles_text(first, first + count - 1) + " (.ztile)";

    if(!getname(title.c_str(), "ztile", NULL, datapath, false))
        return false;

    std::string why;
    const bool ok = zqx_export_tile_pack(temppath, first, count, why);
    zq_newer_file_done(true, temppath, ok, why, "");
    return ok;
}

bool zq_tiles_load(int tile)
{
    if(!getname("Load Tiles (.ztile)", "ztile", NULL, datapath, false))
        return false;

    ZqAsk a;
    char buf[64];
    snprintf(buf, sizeof(buf), "From tile %d on", tile);
    a.title = "Load Tiles";
    a.text = "Where do the file's tiles go?";
    a.buttons.push_back("Where they were");
    a.buttons.push_back(buf);
    a.buttons.push_back("Cancel");
    const int where = zq_ask(a);

    if(where == 2)
        return false;

    std::string why, note;
    go_tiles();
    const bool ok = zqx_import_tiles(temppath, where ? tile : -1, why, note);

    if(ok)
        tiles_done();

    zq_newer_file_done(false, temppath, ok, why, note);
    return ok;
}

// ---- combos ---------------------------------------------------------------------------------------

namespace
{

// Quarters as a combo's walk byte has them (top left, bottom left, top right, bottom right; the solid ones
// in the low half, the ones with an effect in the high half).
byte turned_walk(byte w, int how)
{
    switch(how)
    {
    case ZQC_FLIP_H: return (byte)((w & 0xCC) >> 2 | (w & 0x33) << 2);
    case ZQC_FLIP_V: return (byte)((w & 0xAA) >> 1 | (w & 0x55) << 1);
    }

    return (byte)((w & 0x11) << 2 | (w & 0x22) >> 1 | (w & 0x44) << 1 | (w & 0x88) >> 2);
}

// CSet2's quarters (top left, top right, bottom left, bottom right) in the high half.
byte turned_csets(byte c, int how)
{
    const byte low = c & 0x0F;

    switch(how)
    {
    case ZQC_FLIP_H: return (byte)(low | (c & 0xA0) >> 1 | (c & 0x50) << 1);
    case ZQC_FLIP_V: return (byte)(low | (c & 0xC0) >> 2 | (c & 0x30) << 2);
    }

    return (byte)(low | (c & 0x10) << 1 | (c & 0x20) << 2 | (c & 0x40) >> 2 | (c & 0x80) >> 1);
}

// Advanced Paste's parts, in upstream's order.
enum
{
    PART_TILE, PART_CSET2, PART_SOLID, PART_ANIM, PART_TYPE, PART_FLAG, PART_ATTRIBUTES, PART_FLAGS, PART_GENFLAGS, PART_LABEL,
    PART_SCRIPT, PART_EFFECT, PART_TRIGGERS, PART_LIFTING, PART_SPEED, PART_SOUNDS, PART_SPRITES, PART_HEIGHT, PART_LARGE,
    PART_WEAPON, PARTS
};

const struct { const char *label, *tip; } kParts[PARTS] =
{
    { "Tile", "And how it is flipped" },
    { "CSet2", NULL },
    { "Solidity", NULL },
    { "Animation", "Frames, speed, skips and the next combo" },
    { "Type", NULL },
    { "Inherent Flag", NULL },
    { "Attributes", "The type's values, on the Attributes tab" },
    { "Flags", "The type's 16 flags, on the Flags tab" },
    { "Gen. Flags", "The general flags" },
    { "Label", NULL },
    { "Script", "With its values" },
    { "Effect", "The quarters the type works on" },
    { "Triggers Tab", NULL },
    { "Lifting Tab", NULL },
    { "Gen: Movespeed", "How fast the Hero walks on it" },
    { "Gen: SFX", "The sounds on the General tab" },
    { "Gen: Sprites", "The sprites on the General tab, and falling's and drowning's sounds" },
    { "Gen: Z Height", "Its height, how high a step it is, and the flags for that" },
    { "Gen: Large Combo", NULL },
    { "Misc Weapon Data", NULL }
};

unsigned g_parts = 1u << PART_TILE;

} // namespace

void zq_combos_flip(int first, int last, int how)
{
    go_combos();

    for(int i = first; i <= last; ++i)
    {
        newcombo &c = combobuf[i];
        Q30Combo *x = zq255.combos[i];
        const byte w = turned_walk((byte)((c.walk & 0x0F) | (x ? x->walk & 0xF0 : 0)), how);
        c.flip = (byte)(how == ZQC_TURN ? rotate_value(c.flip) : c.flip ^ (how == ZQC_FLIP_H ? 1 : 2));
        c.csets = turned_csets(c.csets, how);
        c.walk = (byte)((c.walk & 0xF0) | (w & 0x0F));

        if(x)
            x->walk = w;
    }

    saved = false;
}

void zq_combos_add_tile(int first, int last, int by)
{
    const int limit = zq_tile_limit();
    go_combos();

    for(int i = first; i <= last; ++i)
        combobuf[i].tile = (tile_id)((((int)combobuf[i].tile + by) % limit + limit) % limit);

    setup_combo_animations();
    setup_combo_animations2();
    saved = false;
}

void zq_combos_do_paste(int first, int last, int from, unsigned parts)
{
    const newcombo c = combobuf[from];
    Q30Combo x;
    zq255_combo_whole(from, x);
    go_combos();

    for(int i = first; i <= last; ++i)
    {
        if(i == from)
            continue;

        newcombo &d = combobuf[i];
        Q30Combo y;
        zq255_combo_whole(i, y);
        const auto on = [&](int part) { return (parts >> part & 1) != 0; };

        if(on(PART_TILE))
        {
            d.tile = c.tile;
            d.flip = c.flip;
        }

        if(on(PART_CSET2))
        {
            d.csets = c.csets;
            y.cs2_flash_duration = x.cs2_flash_duration;
        }

        if(on(PART_SOLID))
            y.walk = (byte)((y.walk & 0xF0) | (x.walk & 0x0F));

        if(on(PART_EFFECT))
            y.walk = (byte)((y.walk & 0x0F) | (x.walk & 0xF0));

        if(on(PART_ANIM))
        {
            d.frames = c.frames;
            d.speed = c.speed;
            d.nextcombo = c.nextcombo;
            d.nextcset = c.nextcset;
            d.skipanim = c.skipanim;
            d.nexttimer = c.nexttimer;
            d.skipanimy = c.skipanimy;
            d.animflags = c.animflags;
            y.delay = x.delay;
        }

        if(on(PART_TYPE))
            y.type = x.type;

        if(on(PART_FLAG))
            y.flag = x.flag;

        if(on(PART_ATTRIBUTES))
            memcpy(y.attributes, x.attributes, sizeof(y.attributes));

        if(on(PART_FLAGS))
            y.usrflags = x.usrflags;

        if(on(PART_GENFLAGS))
            y.genflags = x.genflags;

        if(on(PART_LABEL))
            y.label = x.label;

        if(on(PART_SCRIPT))
        {
            y.script = x.script;
            memcpy(y.initd, x.initd, sizeof(y.initd));
            y.script_inst_raw = x.script_inst_raw;
            y.script_inst = x.script_inst;
        }

        if(on(PART_TRIGGERS))
        {
            y.triggers = x.triggers;
            y.only_gentrig = x.only_gentrig;
        }

        if(on(PART_LIFTING))
        {
            y.liftcmb = x.liftcmb;
            y.liftundercmb = x.liftundercmb;
            y.liftcs = x.liftcs;
            y.liftundercs = x.liftundercs;
            y.liftdmg = x.liftdmg;
            y.liftlvl = x.liftlvl;
            y.liftitm = x.liftitm;
            y.liftflags = x.liftflags;
            y.liftgfx = x.liftgfx;
            y.liftsprite = x.liftsprite;
            y.liftsfx = x.liftsfx;
            y.liftbreaksprite = x.liftbreaksprite;
            y.liftbreaksfx = x.liftbreaksfx;
            y.lifthei = x.lifthei;
            y.lifttime = x.lifttime;
            y.lift_parent_item = x.lift_parent_item;
            y.lift_weap = x.lift_weap;
        }

        if(on(PART_SPEED))
        {
            y.speed_mult = x.speed_mult;
            y.speed_div = x.speed_div;
            y.speed_add = x.speed_add;
        }

        if(on(PART_SOUNDS))
        {
            y.sfx_appear = x.sfx_appear;
            y.sfx_disappear = x.sfx_disappear;
            y.sfx_loop = x.sfx_loop;
            y.sfx_walking = x.sfx_walking;
            y.sfx_standing = x.sfx_standing;
            y.sfx_tap = x.sfx_tap;
            y.sfx_landing = x.sfx_landing;
        }

        if(on(PART_SPRITES))
        {
            y.spr_appear = x.spr_appear;
            y.spr_disappear = x.spr_disappear;
            y.spr_walking = x.spr_walking;
            y.spr_standing = x.spr_standing;
            y.spr_falling = x.spr_falling;
            y.spr_drowning = x.spr_drowning;
            y.spr_lava_drowning = x.spr_lava_drowning;
            y.sfx_falling = x.sfx_falling;
            y.sfx_drowning = x.sfx_drowning;
            y.sfx_lava_drowning = x.sfx_lava_drowning;
        }

        if(on(PART_HEIGHT))
        {
            enum { HEIGHT_FLAGS = 0x4 | 0x8 };      // upstream's cflag3 and cflag4
            y.z_height = x.z_height;
            y.z_step_height = x.z_step_height;
            y.dive_under_level = x.dive_under_level;
            y.genflags = (word)((y.genflags & ~HEIGHT_FLAGS) | (x.genflags & HEIGHT_FLAGS));
        }

        if(on(PART_LARGE))
            y.large_combo_dirs = x.large_combo_dirs;

        if(on(PART_WEAPON))
            y.misc_weap = x.misc_weap;

        zq255_combo_put(i, y);
    }

    setup_combo_animations();
    setup_combo_animations2();
    saved = false;
}

bool zq_combos_paste_parts(int first, int last, int from)
{
    ZqAsk a;
    char buf[80];
    snprintf(buf, sizeof(buf), first == last ? "What of combo %d goes to combo %d?" : "What of combo %d goes to combos %d to %d?", from,
             first, last);
    a.title = "Advanced Paste";
    a.text = buf;

    for(int i = 0; i < PARTS; ++i)
    {
        ZqAskCheck c;
        c.label = kParts[i].label;
        c.tip = kParts[i].tip;
        c.on = (g_parts >> i & 1) != 0;
        a.checks.push_back(c);
    }

    a.buttons.push_back("Paste");
    a.buttons.push_back("Cancel");

    if(zq_ask(a) != 0)
        return false;

    g_parts = 0;

    for(int i = 0; i < PARTS; ++i)
        g_parts |= a.checks[i].on ? 1u << i : 0;

    if(!g_parts)
        return false;

    zq_combos_do_paste(first, last, from, g_parts);
    return true;
}

int zq_combo_tile_now(int combo)
{
    const newcombo &c = combobuf[combo];
    const int limit = zq_tile_limit();
    int t = (int)c.tile;

    if(c.frames < 2)
        return t;

    // 60 steps a second, as in the game; each picture stays for speed + 1 of them
    const int64_t ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();

    for(int k = (int)(ms * 60 / 1000 / (c.speed + 1) % c.frames); k > 0; --k)
    {
        const int row = t / TILES_PER_ROW;
        t += 1 + c.skipanim;

        if(t / TILES_PER_ROW != row)
            t += c.skipanimy * TILES_PER_ROW;
    }

    return t < limit ? t : (int)c.tile;
}

// ---- -qst-page-test in.qst out.qst report.txt ------------------------------------------------------
//
// What the pages' keys do, checked pixel by pixel and combo by combo; then a save in the quest's own version, and
// what comes back.

int load_quest(const char *filename, bool compressed, bool encrypted);      // zq_class.cpp
extern bool skip_quest_password;
extern bool zq_batch_load;                                                  // zq_class.cpp
bool zq255_q30_same(const Q30Combo &a, const Q30Combo &b);                  // zqw_combos.cpp

namespace
{

struct Pixels
{
    int format;
    byte px[256];

    Pixels() : format(0) { memset(px, 0, sizeof(px)); }
    explicit Pixels(int t) : format(newtilebuf[t].format)
    {
        unpack_tile(newtilebuf, t, 0, true);
        memcpy(px, unpackbuf, sizeof(px));
    }

    bool operator==(const Pixels &o) const { return format == o.format && !memcmp(px, o.px, sizeof(px)); }
    bool empty() const
    {
        for(int i = 0; i < 256; ++i)
            if(px[i])
                return false;

        return true;
    }
};

struct WholeCombo
{
    newcombo c;
    Q30Combo x;

    explicit WholeCombo(int i) : c(combobuf[i])
    {
        c.foo = 0;
        zq255_combo_whole(i, x);
    }

    bool operator==(const WholeCombo &o) const
    {
        return c.tile == o.c.tile && c.flip == o.c.flip && c.walk == o.c.walk && c.type == o.c.type && c.csets == o.c.csets &&
               c.frames == o.c.frames && c.speed == o.c.speed && c.nextcombo == o.c.nextcombo && c.nextcset == o.c.nextcset &&
               c.flag == o.c.flag && c.skipanim == o.c.skipanim && c.nexttimer == o.c.nexttimer && c.skipanimy == o.c.skipanimy &&
               c.animflags == o.c.animflags && zq255_q30_same(x, o.x);
    }
};

struct PageTest
{
    FILE *f;
    int wrong;

    void tell(const char *what, bool ok)
    {
        fprintf(f, "%s: %s\n", what, ok ? "ok" : "WRONG");
        wrong += !ok;
    }

    std::vector<unsigned> parts() const
    {
        std::vector<unsigned> h;
        std::vector<byte> b;

        for(size_t i = 0; i < zq_quest_file.parts.size(); ++i)
        {
            unsigned x = 2166136261u;

            if(!zq_own_part_bytes(zq_quest_file.parts[i], b))
                b.clear();

            for(size_t k = 0; k < b.size(); ++k)
                x = (x ^ b[k]) * 16777619u;

            h.push_back(x);
        }

        return h;
    }

    void tiles();
    void combos();
};

// The first tile of a block of 2 x 2 that has something on all four, from `from` on.
int some_tiles(int from)
{
    for(int t = from; t + TILES_PER_ROW * 2 < zq_tile_limit(); ++t)
        if(t % TILES_PER_ROW < TILES_PER_ROW - 2 && !blank_tile_table[t] && !blank_tile_table[t + 1] &&
           !blank_tile_table[t + TILES_PER_ROW] && !blank_tile_table[t + TILES_PER_ROW + 1] && newtilebuf[t].format == tf4Bit &&
           newtilebuf[t + 1].format == tf4Bit && newtilebuf[t + TILES_PER_ROW].format == tf4Bit &&
           newtilebuf[t + TILES_PER_ROW + 1].format == tf4Bit)
            return t;

    return -1;
}

void PageTest::tiles()
{
    const int limit = zq_tile_limit(), a = some_tiles(200), b = a < 0 ? -1 : some_tiles(a + 500);
    fprintf(f, "tiles %d and %d, of %d\n", a, b, limit);

    if(b < 0)
        return;

    std::vector<Pixels> old;

    for(int t = 0; t < limit; ++t)
        old.push_back(Pixels(t));

    const std::vector<unsigned> before = parts();
    bool ok = zq_tiles_do_insert(a, 3, false);

    for(int t = 0; ok && t < limit; ++t)
        ok = t < a ? Pixels(t) == old[t] : t < a + 3 ? Pixels(t).empty() : Pixels(t) == old[t - 3];

    tell("3 blank tiles put in", ok);
    ok = zq_tiles_do_insert(a, 3, true);

    for(int t = 0; ok && t < limit; ++t)
        ok = t < limit - 3 ? Pixels(t) == old[t] : Pixels(t).empty();

    tell("and taken out", ok);
    const bool lost = !old[limit - 1].empty() || !old[limit - 2].empty() || !old[limit - 3].empty();
    fprintf(f, "every section as before: %s\n", parts() == before ? "yes" : lost ? "no (the last tiles weren't blank)" : "NO");

    ZqTileBlock to = { true, b, b + TILES_PER_ROW + 1 }, one = { true, a, a }, four = { true, a, a + TILES_PER_ROW + 1 };
    ok = zq_tiles_do_fill(to, a);

    for(int i = 0; i < 4; ++i)
        ok = ok && Pixels(b + i / 2 * TILES_PER_ROW + i % 2) == old[a];

    tell("a block filled", ok);
    comeback_tiles();
    tell("and undone", Pixels(b) == old[b] && Pixels(b + TILES_PER_ROW + 1) == old[b + TILES_PER_ROW + 1]);

    for(int under = 0; under < 2; ++under)
    {
        ok = zq_tiles_do_overlay(to, four, 0, under != 0, false);

        for(int i = 0; i < 4; ++i)
        {
            const int at = i / 2 * TILES_PER_ROW + i % 2;
            const Pixels now(b + at);

            for(int k = 0; k < 256; ++k)
            {
                const byte top = under ? old[b + at].px[k] : old[a + at].px[k], low = under ? old[a + at].px[k] : old[b + at].px[k];
                ok = ok && now.px[k] == (top ? top : low);
            }
        }

        tell(under ? "four tiles laid beneath four" : "four tiles laid over four", ok);
        comeback_tiles();
    }

    // Alt: onto one tile the block's right column lands, into one column its right one goes
    for(int narrow = 0; narrow < 2; ++narrow)
    {
        const ZqTileBlock corner = { true, b + 1, narrow ? b + 1 + TILES_PER_ROW : b + 1 };
        ok = zq_tiles_do_overlay(corner, four, 0, false, false, true);

        for(int i = 0; i < 4; ++i)
        {
            const int at = i / 2 * TILES_PER_ROW + i % 2;
            const Pixels now(b + at);

            for(int k = 0; k < 256; ++k)
                ok = ok && now.px[k] == (old[a + at].px[k] && (i % 2 || !narrow) ? old[a + at].px[k] : old[b + at].px[k]);
        }

        tell(narrow ? "the right column laid over one" : "four tiles laid over from the right", ok);
        comeback_tiles();
    }

    const int dx[] = { 1, 0, -8, 3 }, dy[] = { 0, -1, 0, 5 };

    for(int n = 0; n < 4; ++n)
        for(int clear = 0; clear < 2; ++clear)
        {
            ok = zq_tiles_slide(b, b + TILES_PER_ROW + 1, dx[n], dy[n], clear != 0);

            for(int y = 0; y < 32; ++y)
                for(int x = 0; x < 32; ++x)
                {
                    const int fx = x - dx[n], fy = y - dy[n], wx = (fx + 32) % 32, wy = (fy + 32) % 32;
                    const byte want = clear && (fx != wx || fy != wy) ? 0 :
                                      old[b + wy / 16 * TILES_PER_ROW + wx / 16].px[wy % 16 * 16 + wx % 16];
                    const int t = b + y / 16 * TILES_PER_ROW + x / 16;
                    ok = ok && (unpack_tile(newtilebuf, t, 0, true), unpackbuf[y % 16 * 16 + x % 16]) == want;
                }

            char buf[80];
            snprintf(buf, sizeof(buf), "shifted by %d, %d%s", dx[n], dy[n], clear ? ", not coming in again" : "");
            tell(buf, ok);
            comeback_tiles();
        }

    std::string why;
    const ZqTileBlock single = { true, b, b };
    ok = zq_tiles_do_shape(single, 2, 2, 0, 0, why);

    for(int y = 0; y < 32; ++y)
        for(int x = 0; x < 32; ++x)
            ok = ok && Pixels(b + y / 16 * TILES_PER_ROW + x / 16).px[y % 16 * 16 + x % 16] == old[b].px[y / 2 * 16 + x / 2];

    tell("a tile made twice as large", ok);
    ok = zq_tiles_do_shape(to, 1, 1, 0, 0, why);
    tell("and small again", ok && Pixels(b) == old[b] && Pixels(b + 1).empty() && Pixels(b + TILES_PER_ROW).empty());
    comeback_tiles();
    comeback_tiles();
    const ZqTileBlock edge = { true, b - b % TILES_PER_ROW + 19, b - b % TILES_PER_ROW + 19 };
    tell("no place past the row's end", !zq_tiles_do_shape(edge, 2, 1, 0, 0, why) && !why.empty());
    ok = zq_tiles_do_shape(one, 1, 1, 90, 0, why);
    const Pixels turned(a);
    comeback_tiles();
    const bool back = Pixels(a) == old[a];      // (this also has unpack_tile read the tile anew)
    rotate_tile(a, false);
    tell("turned by 90 degrees, the same as a quarter turn", ok && back && turned == Pixels(a));
    ok = zq_tiles_do_shape(four, 2, 2, 30, 0, why);
    tell("a block turned by 30 degrees", ok && !(Pixels(a + 1) == old[a + 1]));
    saved = false;
}

void PageTest::combos()
{
    int a = -1, b = -1;

    for(int i = 1; i < MAXCOMBOS && b < 0; ++i)
        if(combobuf[i].tile && combobuf[i].walk && (!zq255_quest_is_newer() || (zq255.combos[i] && zq255.combos[i]->type)))
            (a < 0 ? a : b) = i;

    fprintf(f, "combos %d and %d\n", a, b);

    if(b < 0)
        return;

    const WholeCombo a0(a), b0(b);

    for(int how = ZQC_FLIP_H; how <= ZQC_TURN; ++how)
    {
        zq_combos_flip(a, a, how);
        const WholeCombo once(a);
        zq_combos_flip(a, a, how);

        for(int i = 2; how == ZQC_TURN && i < 4; ++i)
            zq_combos_flip(a, a, how);

        fprintf(f, "%s: flip %d -> %d, walk 0x%02x -> 0x%02x, CSet2 0x%02x -> 0x%02x\n",
                how == ZQC_TURN ? "turned" : how == ZQC_FLIP_H ? "left to right" : "top to bottom", a0.c.flip, once.c.flip,
                a0.x.walk, once.x.walk, a0.c.csets, once.c.csets);
        tell("  and back again", WholeCombo(a) == a0);
    }

    zq_combos_add_tile(a, a, TILES_PER_PAGE);
    tell("a page of tiles on", (int)combobuf[a].tile == ((int)a0.c.tile + TILES_PER_PAGE) % zq_tile_limit());
    zq_combos_add_tile(a, a, -TILES_PER_PAGE);
    tell("and back", WholeCombo(a) == a0);

    if(!zq255_quest_is_newer())
        return;

    for(int i = 0; i < PARTS; ++i)
    {
        zq_combos_do_paste(b, b, a, 1u << i);
        fprintf(f, "only %s: %s\n", kParts[i].label, WholeCombo(b) == b0 ? "nothing to change" : "changed");
        zq_combos_do_paste(b, b, a, ~0u);
        tell("  all of it", WholeCombo(b) == a0);
        comeback_combos();
        comeback_combos();
        // (one undo step only: the rest by hand)
        combobuf[b] = b0.c;
        combobuf[b].foo = (word)b;
        zq255_combo_put(b, b0.x);
        tell("  and back", WholeCombo(b) == b0);
    }

    zq_combos_do_paste(b, b, a, ~0u);
}

} // namespace

int zq_page_test(const char *in, const char *out, const char *report)
{
    skip_quest_password = true;
    zq_batch_load = true;
    PageTest t;
    t.f = fopen(report, "w");
    t.wrong = 0;

    if(!t.f)
        return 9;

    int ret = load_quest(in, true, true);
    fprintf(t.f, "opened: %d\n", ret);

    if(ret == qe_OK)
    {
        TileProtection = 0;                     // (nothing asks)
        reset_combo_animations();
        reset_combo_animations2();
        register_blank_tiles();
        register_used_tiles();
        t.combos();
        t.tiles();
        std::vector<Pixels> tiles;
        std::vector<WholeCombo> combos;

        for(int i = 0; i < zq_tile_limit(); ++i)
            tiles.push_back(Pixels(i));

        for(int i = 0; i < MAXCOMBOS; ++i)
            combos.push_back(WholeCombo(i));

        std::string why;
        ret = zq_save_own_format(out, true, why);
        fprintf(t.f, "save: %d %s\n", ret, why.c_str());

        if(ret == qe_OK)
        {
            ret = load_quest(out, true, true);
            fprintf(t.f, "opened again: %d\n", ret);
            reset_combo_animations();
            reset_combo_animations2();
            int other = 0;

            for(int i = 0; i < (int)tiles.size(); ++i)
                other += !(Pixels(i) == tiles[i]) && !(Pixels(i).empty() && tiles[i].empty());

            fprintf(t.f, "tiles that came back different: %d\n", other);
            t.wrong += other;
            other = 0;

            for(int i = 0; i < (int)combos.size(); ++i)
                other += !(WholeCombo(i) == combos[i]);

            fprintf(t.f, "combos that came back different: %d\n", other);
            t.wrong += other;
        }
    }

    fprintf(t.f, "wrong: %d\n", t.wrong);
    fclose(t.f);
    return ret != qe_OK ? ret : t.wrong ? 8 : 0;
}

// ---- the keys -------------------------------------------------------------------------------------

namespace
{

const ZqAskKey kTileKeys[] =
{
    { "Arrows", "to the next tile" },
    { "Ctrl + arrows", "to the page's edge" },
    { "Shift + arrows", "select" },
    { "PgUp, PgDn, wheel", "to another page" },
    { "Ctrl + PgUp, PgDn", "to the first or last page" },
    { "Home, End", "to the page's first or last tile" },
    { "Ctrl + Home, End", "to the first or last tile" },
    { "P", "to a page by its number" },
    { "Space", "select rectangles or runs" },
    { "- and +", "another CSet" },
    { "Ctrl + - and +", "colors one down or up" },
    { "  with Shift", "without the see-through one" },
    { "Alt + - and +", "colors a CSet down or up" },
    { "C", "copy" },
    { "V", "paste, or flip top to bottom" },
    { "F", "fill with the copied tile" },
    { "M", "move what is copied, or make combos" },
    { "O", "lay copied tiles over these" },
    { "Shift + O", "the copied tile over each" },
    { "  with Ctrl", "beneath them" },
    { "U", "undo" },
    { "H", "flip left to right" },
    { "R, Shift + R", "turn right or left" },
    { "Ctrl + R", "recolor (Shift: as last time)" },
    { "Alt + arrows", "shift the pixels" },
    { "  with Shift", "by 8" },
    { "  with Ctrl", "without coming in again" },
    { "Del", "clear" },
    { "I", "put blank tiles before these" },
    { "Shift + I or Del", "take these out" },
    { "E, double-click", "edit" },
    { "G", "grab from a picture" },
    { "D", "relational or dungeon carving tiles" },
    { "B, Ctrl + B", "to 8-bit or 4-bit" },
    { "S, L", "save or load a .ztile file" },
    { "Ctrl + U", "hide used, unused or none" },
    { "8", "the mark on 8-bit tiles" },
    { "Z, F12", "a picture of the page" }
};

const ZqAskKey kPickTileKeys[] =
{
    { "Arrows", "to the next tile" },
    { "Ctrl + arrows", "to the page's edge" },
    { "PgUp, PgDn, wheel", "to another page" },
    { "Ctrl + PgUp, PgDn", "to the first or last page" },
    { "Home, End", "to the page's first or last tile" },
    { "Ctrl + Home, End", "to the first or last tile" },
    { "P", "to a page by its number" },
    { "- and +", "another CSet" },
    { "H, V", "flip it" },
    { "R", "turn it (a combo's tile)" },
    { "X", "its size (the Hero's tiles)" },
    { "Ctrl + U", "hide used, unused or none" },
    { "8", "the mark on 8-bit tiles" },
    { "Z, F12", "a picture of the page" },
    { "Enter, double-click", "take it" }
};

const ZqAskKey kPickComboKeys[] =
{
    { "Arrows", "to the next combo" },
    { "PgUp, PgDn, wheel", "to another page" },
    { "P", "to a page by its number" },
    { "Space", "in columns or rows" },
    { "- and +", "another CSet" },
    { "W", "show what is solid" },
    { "F", "show the flags" },
    { "Del", "combo 0" },
    { "Enter, double-click", "take it" }
};

const ZqAskKey kComboKeys[] =
{
    { "Arrows", "to the next combo" },
    { "Shift + arrows", "select" },
    { "PgUp, PgDn, wheel", "to another page" },
    { "P", "to a page by its number" },
    { "A", "select the page" },
    { "Space", "in columns or rows" },
    { "- and +", "another CSet" },
    { "Ctrl + - and +", "a tile down or up" },
    { "  with Shift", "20 tiles" },
    { "  with Alt", "a page of tiles" },
    { "  with both", "10 pages" },
    { "W", "show what is solid" },
    { "F", "show the flags" },
    { "E, double-click", "edit" },
    { "C", "copy" },
    { "V", "paste, or flip top to bottom" },
    { "Shift + V", "paste over and over" },
    { "Ctrl + V", "paste parts of it" },
    { "M", "move what is copied" },
    { "S", "swap with what is copied" },
    { "H", "flip left to right" },
    { "R", "turn right" },
    { "I", "put blank combos before these" },
    { "Shift + I", "take these out" },
    { "Del", "clear" },
    { "U", "undo" }
};

const ZqAskKey kTileEditorKeys[] =
{
    { "1 to 7", "the tools" },
    { "Ctrl, Alt, Ctrl + Alt", "fill, grab or replace a color while held" },
    { "A, D, I", "select all, none, the rest" },
    { "Shift, Alt, both", "add to a selection, take away, keep what is in both" },
    { "Arrows", "shift the selection or the tile" },
    { "  with Ctrl", "to another tile" },
    { "Del", "clear the selection or the tile" },
    { "Ctrl + Del", "clear the tile" },
    { "H, V", "flip" },
    { "R, Shift + R", "turn right, left" },
    { "S", "swap the two colors of the buttons" },
    { "Ctrl + S", "and in the tile" },
    { "- and +", "another CSet" },
    { "Ctrl + - and +", "the colors one down or up" },
    { "  with Shift", "without the see-through one" },
    { "Alt + - and +", "16 colors down or up" },
    { "Tab", "quarter grid" },
    { "Shift + Tab", "hide the grid" },
    { "Ctrl + Tab", "how see-through pixels look" },
    { "Space", "a lighter or darker grid" },
    { "U, Ctrl + Z", "undo" },
    { "F12", "a picture of the window" },
    { "Enter", "let the selection down, or OK" },
    { "Esc", "let the selection down, or cancel" }
};

} // namespace

void zq_page_keys(int page)
{
    switch(page)
    {
    case ZQ_KEYS_TILES:
        zq_tell_keys("Tile Pages", "", kTileKeys, (int)(sizeof(kTileKeys) / sizeof(kTileKeys[0])));
        break;

    case ZQ_KEYS_PICK_TILE:
        zq_tell_keys("Select a Tile", "", kPickTileKeys, (int)(sizeof(kPickTileKeys) / sizeof(kPickTileKeys[0])));
        break;

    case ZQ_KEYS_COMBOS:
        zq_tell_keys("Combo Pages", "", kComboKeys, (int)(sizeof(kComboKeys) / sizeof(kComboKeys[0])));
        break;

    case ZQ_KEYS_PICK_COMBO:
        zq_tell_keys("Select a Combo", "", kPickComboKeys, (int)(sizeof(kPickComboKeys) / sizeof(kPickComboKeys[0])));
        break;

    case ZQ_KEYS_TILE_EDITOR:
        zq_tell_keys("Tile Editor", "", kTileEditorKeys, (int)(sizeof(kTileEditorKeys) / sizeof(kTileEditorKeys[0])));
        break;
    }
}
