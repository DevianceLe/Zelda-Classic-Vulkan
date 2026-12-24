// The MISC section of 2.55 and 3.0 Nightly quests (versions 7-23) as a tape (zq_tape.h), field
// by field as q255_read_misc reads it.
//
// Shops, infos, warp rings, the triforce and the end string are 2.53's: its dialogs edit them
// and write_misc_255 writes them. The rest is 2.55 / 3.0 only ("extra"): the shops' item info
// strings, misc sprites, bottle types and bottle shops, misc sounds, and the save menus (kept
// as their bytes: zq_save_menus.cpp edits them one by one, each a tape of its own).

#include "precompiled.h" //always first

#include <stdio.h>
#include <string.h>

#include "zq_tape.h"

namespace
{

int g_misc_v;

void walk_cstr(TapeParser &p)
{
    p.rskip((size_t)p.rd(1));
}

// one menu that isn't empty
void walk_save_menu(TapeParser &p)
{
    const int v = g_misc_v;
    walk_cstr(p);           // name
    p.rskip(2 + 4 + 1);     // flags, cursor tile and cset
    p.rskip(v < 19 ? 2 : 4);        // cursor and choose sounds
    p.rskip(7 + 3 + 2 + 4 + 3);     // colors and layout, closing, music, background

    if(v >= 23)
        p.rskip(4);

    const int options = (int)p.rd(1);

    for(int j = 0; j < options && !p.bad; ++j)
    {
        walk_cstr(p);
        p.rskip(2 + 1 + 1 + 4);

        if(v >= 22)
        {
            const int script = (int)p.rd(2);
            const size_t args_at = p.pos;
            const size_t args = (size_t)p.rd(2);
            p.rskip((args < 8 ? args : 8) * 4);
            const size_t inst_at = p.pos;
            p.rskip((size_t)p.rd(2) * (2 + 4));
            zq_tape_raw_config_hook(p, "misc.save_menu", script, args_at, inst_at);
        }
        else
            p.rskip(2);

        if(v >= 23)
            p.rskip(3);
    }

    if(v >= 23)
    {
        const int texts = (int)p.rd(1);

        for(int j = 0; j < texts && !p.bad; ++j)
        {
            walk_cstr(p);
            p.rskip(3 + 4 + 3);
        }
    }
}

// q255_basic.cpp's skip_save_menus
void walk_save_menus(TapeParser &p)
{
    const int count = (int)p.rd(1);

    for(int i = 0; i < count && !p.bad; ++i)
        if(p.rd(1) == 0)        // (1: an empty menu)
            walk_save_menu(p);

    p.rskip(2);     // the game over and F6 menus
}

// upstream's names for the misc sound and sprite slots (zq/dialog/misc_sfx.cpp, misc_sprs.cpp)
const char *const g_misc_sfx_names[][2] =
{
    { "Grass cut", "Played when bush/grass/etc is cut, and does not have a custom SFX set." },
    { "'Switch with Hero'", "Played when an enemy's 'Switch w/ Hero' defense is triggered, or a switchhook with 0 for 'Switch Sound' switches." },
    { "Low health beep", "Played when the Hero's health is low." },
    { "Error", "Played when something errors (Ex. Using an item without enough magic)" },
    { "Hero hurt", "Plays when the Hero is hurt." },
    { "Hammer peg pound", "Plays when a hammer peg is pounded." },
    { "Subscreen item select", "Plays when an item is assigned to a button in the subscreen." },
    { "Subscreen cursor move", "Plays when the subscreen cursor moves." },
    { "Refill", "Plays when a counter is being refilled." },
    { "Rupee drain", "Plays when rupees are being drained." },
    { "Sword tap", "Plays when the sword is tapped against a combo." },
    { "Sword tap (hollow)", "Plays when the sword is tapped against a bombable door/flag. Needs the rule 'Separate Bombable Tapping SFX'." },
    { "Hero lands", "Plays when the Hero lands from the air, if the combo they land on doesn't set its own sound. Not with the rule 'Old Landing SFX'." },
};

const char *const g_misc_spr_names[][2] =
{
    { "Falling", "Shown when an enemy/item/etc falls in a pit" },
    { "Drowning", "Shown when an enemy/item/etc falls in non-lava liquid" },
    { "Lava drowning", "Shown when an enemy/item/etc falls in lava" },
    { "Switch poof", "Shown when 'switching' objects with the poof switch style." },
};

// A slot of 256: the named ones are always shown, the others only when set.
void misc_slot(TapeParser &p, const char *key_fmt, int i, int width, int list, const char *const (*names)[2], int named)
{
    char k[32], l[64];
    snprintf(k, sizeof(k), key_fmt, i);

    if(i < named)
        snprintf(l, sizeof(l), "%s", names[i][0]);
    else
        snprintf(l, sizeof(l), "Slot %d", i);

    const int64_t val = p.num(k, l, width, false, TK_ENUM, list, i, i < named ? names[i][1] : NULL);

    if(i >= named && !val && p.t && !p.t->f.empty() && p.t->f.back().key == k)
        p.t->f.back().kind = TK_HIDDEN;
}

} // namespace

bool zq_tape_misc(TapeParser &p, int v)
{
    const int item_w = v >= 20 ? 2 : 1;
    char k[48], l[64];

    p.group("Shops");
    const int shops = (int)p.hidden("shops", 2);

    for(int i = 0; i < shops && !p.bad; ++i)
    {
        snprintf(k, sizeof(k), "shop%d.name", i);
        p.text(k, "Name", 32);

        for(int j = 0; j < 3; ++j)
        {
            snprintf(k, sizeof(k), "shop%d.item%d", i, j);
            p.u(k, "Item", item_w, TL_ITEM);
        }

        for(int j = 0; j < 3; ++j)
        {
            snprintf(k, sizeof(k), "shop%d.price%d", i, j);
            p.u(k, "Price", 2);
        }

        for(int j = 0; j < 3; ++j)
        {
            snprintf(k, sizeof(k), "shop%d.has%d", i, j);
            p.u(k, "Has item", 1);
        }
    }

    p.group("Infos");
    const int infos = (int)p.hidden("infos", 2);

    for(int i = 0; i < infos && !p.bad; ++i)
    {
        snprintf(k, sizeof(k), "info%d.name", i);
        p.text(k, "Name", 32);

        for(int j = 0; j < 3; ++j)
        {
            snprintf(k, sizeof(k), "info%d.str%d", i, j);
            p.u(k, "String", 2);
        }

        for(int j = 0; j < 3; ++j)
        {
            snprintf(k, sizeof(k), "info%d.price%d", i, j);
            p.u(k, "Price", 2);
        }
    }

    p.group("Warp rings");
    const int rings = (int)p.hidden("rings", 2);

    for(int i = 0; i < rings && !p.bad; ++i)
    {
        for(int j = 0; j < 9; ++j)
        {
            snprintf(k, sizeof(k), "ring%d.dmap%d", i, j);
            p.u(k, "DMap", 2);
        }

        for(int j = 0; j < 9; ++j)
        {
            snprintf(k, sizeof(k), "ring%d.scr%d", i, j);
            p.u(k, "Screen", 1);
        }

        snprintf(k, sizeof(k), "ring%d.size", i);
        p.u(k, "Size", 1);
    }

    p.group("Triforce");

    for(int i = 0; i < 8; ++i)
    {
        snprintf(k, sizeof(k), "triforce%d", i);
        p.u(k, "Piece", 1);
    }

    p.u("endstring", "End string", 2);
    p.extra(true);

    if(v >= 8)
    {
        p.group("Shop strings");

        for(int i = 0; i < shops && !p.bad; ++i)
            for(int j = 0; j < 3; ++j)
            {
                snprintf(k, sizeof(k), "shop%d.str%d", i, j);
                snprintf(l, sizeof(l), "Item %d: info string", j + 1);
                p.u(k, l, 2);
            }
    }

    if(v >= 9)
    {
        p.group("Misc[]");
        char k[24], l[48];

        for(int i = 0; i < 32; ++i)
        {
            snprintf(k, sizeof(k), "qmisc%d", i);
            snprintf(l, sizeof(l), "Game->Misc[%d]", i);
            p.num(k, l, 4, true, TK_INT, TL_NONE, 0, i ? NULL : "What scripts find in Game->Misc[] when a game starts.");
        }

        // (3.0's editor stopped showing the labels; they are notes for whoever edits the quest)
        for(int i = 0; i < 32; ++i)
        {
            snprintf(k, sizeof(k), "qmisc_label%d", i);
            snprintf(l, sizeof(l), "Label of Misc[%d]", i);
            p.text(k, l, 128);
        }
    }

    if(v >= 11)
        p.blob("zscript_version", "last compiled ZScript version", 4);

    if(v >= 12)
    {
        p.group("Misc sprites");

        for(int i = 0; i < 256; ++i)
            misc_slot(p, "spr%d", i, v >= 21 ? 2 : 1, TL_SPRITE, g_misc_spr_names,
                      (int)(sizeof(g_misc_spr_names) / sizeof(g_misc_spr_names[0])));
    }

    if(v >= 13)
    {
        p.group("Bottle types");

        for(int i = 0; i < 64 && !p.bad; ++i)
        {
            snprintf(k, sizeof(k), "bt%d.name", i);
            p.text(k, "Name", 32);

            for(int j = 0; j < 3; ++j)
            {
                snprintf(k, sizeof(k), "bt%d.counter%d", i, j);
                snprintf(l, sizeof(l), "Refills counter %d", j + 1);
                p.s(k, l, 1, TL_COUNTER);
                snprintf(k, sizeof(k), "bt%d.amount%d", i, j);
                snprintf(l, sizeof(l), "Amount %d", j + 1);
                p.u(k, l, 2);
            }

            snprintf(k, sizeof(k), "bt%d.flags", i);
            p.flags(k, "Flags", 1, TL_BOTTLEFLAGS);
            snprintf(k, sizeof(k), "bt%d.next", i);
            p.num(k, "When used, becomes type", 1, false, TK_ENUM, TL_BOTTLETYPE, 0,
                  "The bottle type this one turns into once used (0: an empty bottle).");
        }

        p.group("Bottle shops");

        for(int i = 0; i < 256 && !p.bad; ++i)
        {
            snprintf(k, sizeof(k), "bs%d.name", i);
            p.text(k, "Name", 32);

            for(int j = 0; j < 3; ++j)
            {
                snprintf(k, sizeof(k), "bs%d.fill%d", i, j);
                snprintf(l, sizeof(l), "Item %d: fills with", j + 1);
                p.u(k, l, 1, TL_BOTTLETYPE);
                snprintf(k, sizeof(k), "bs%d.combo%d", i, j);
                snprintf(l, sizeof(l), "Item %d: display combo", j + 1);
                p.u(k, l, 2);
                snprintf(k, sizeof(k), "bs%d.cset%d", i, j);
                snprintf(l, sizeof(l), "Item %d: display CSet", j + 1);
                p.u(k, l, 1);
                snprintf(k, sizeof(k), "bs%d.price%d", i, j);
                snprintf(l, sizeof(l), "Item %d: price", j + 1);
                p.u(k, l, 2);
                snprintf(k, sizeof(k), "bs%d.str%d", i, j);
                snprintf(l, sizeof(l), "Item %d: info string", j + 1);
                p.u(k, l, 2);
            }
        }
    }

    if(v >= 14)
    {
        p.group("Misc sounds");

        for(int i = 0; i < 256; ++i)
            misc_slot(p, "sfx%d", i, v >= 19 ? 2 : 1, TL_SFX, g_misc_sfx_names,
                      (int)(sizeof(g_misc_sfx_names) / sizeof(g_misc_sfx_names[0])));
    }

    if(v >= 17)
    {
        g_misc_v = v;
        p.raw("save_menus", "save menus", walk_save_menus, 3);
    }

    return !p.bad;
}

// ---- one save menu --------------------------------------------------------------------------------

bool ZqSaveMenus::read(const std::vector<byte> &raw, int v)
{
    menus.clear();
    game_over = f6 = 0;
    g_misc_v = v;
    TapeParser p(raw.empty() ? NULL : &raw[0], raw.size(), 0, NULL);
    const int count = (int)p.rd(1);

    for(int i = 0; i < count && !p.bad; ++i)
    {
        std::vector<byte> m;

        if(p.rd(1) == 0)
        {
            const size_t at = p.pos;
            walk_save_menu(p);

            if(!p.bad)
                m.assign(raw.begin() + at, raw.begin() + p.pos);
        }

        menus.push_back(m);
    }

    game_over = (int)p.rd(1);
    f6 = (int)p.rd(1);
    return !p.bad && p.pos == raw.size();
}

std::vector<byte> ZqSaveMenus::write() const
{
    std::vector<byte> o;
    o.push_back((byte)menus.size());

    for(size_t i = 0; i < menus.size(); ++i)
    {
        o.push_back(menus[i].empty() ? 1 : 0);
        o.insert(o.end(), menus[i].begin(), menus[i].end());
    }

    o.push_back((byte)game_over);
    o.push_back((byte)f6);
    return o;
}

// The fields in the order q255_basic.cpp's skip_save_menus passes them (upstream's readmisc); the
// values of a new menu, option or text are upstream's (save_menu.h).
bool zq_tape_save_menu(TapeParser &p, int v)
{
    const int chink = 6, black = 253, white = 254;
    char k[48];

    p.group("Menu");
    p.cstr("name", "Name");
    p.flags("flags", "Flags", 2, TL_SMENUFLAGS);
    p.num("cursor_tile", "Cursor tile", 4, true, TK_INT, TL_NONE, 0,
          "The tile used for the cursor in the menu. If 0, no cursor tile is drawn.");
    p.u("cursor_cset", "Cursor CSet", 1);
    p.def(chink).num("cursor_sfx", "Cursor sound", v < 19 ? 1 : 2, false, TK_ENUM, TL_SFX, 0, "Played when the selected choice changes.");
    p.def(chink).num("choose_sfx", "Choose sound", v < 19 ? 1 : 2, false, TK_ENUM, TL_SFX, 0, "Played when a choice is selected.");
    p.def(black).num("bg_color", "Background color", 1, false, TK_INT, TL_NONE, 0, "The background color of the menu.");

    p.group("Layout");
    p.def(6).num("hspace", "Horizontal space", 1, false, TK_INT, TL_NONE, 0, "The horizontal space, in pixels, between the options and the cursor.");
    p.def(16).num("vspace", "Vertical space", 1, false, TK_INT, TL_NONE, 0, "The vertical space, in pixels, between each option.");
    p.def(128).num("opt_x", "Options X", 1, false, TK_INT, TL_NONE, 0,
                   "The X position the text is drawn at. How it is drawn depends on the text alignment.");
    p.def(48).num("opt_y", "Options Y", 1, false, TK_INT, TL_NONE, 0, "The Y position the top option is drawn at.");
    p.num("text_align", "Text alignment", 1, false, TK_ENUM, TL_ALIGN, 0, "The alignment of the text, relative to the other text.");
    p.def(1).num("textbox_align", "Text box alignment", 1, false, TK_ENUM, TL_ALIGN, 0, "The alignment of the text, relative to Options X.");
    p.def(30).num("close_frames", "Close frames", 2, false, TK_INT, TL_NONE, 0,
                  "The time in frames the menu stays open after an option is selected.");
    p.def(5).num("close_flash_rate", "Close flash rate", 1, false, TK_INT, TL_NONE, 0,
                 "How often, in frames, the option selected changes between its two colors before the menu closes.");

    p.group("Menu");

    if(v < 18)
        p.num("midi", "MIDI", 2, true, TK_INT, TL_NONE, 0, "The MIDI to play during the menu.");
    else
        p.num("music", "Music", 2, false, TK_ENUM, TL_MUSIC, 0, "The music to play during the menu.");

    p.num("bg_tile", "Background tile", 4, true, TK_INT, TL_NONE, 0,
          "The tile used for the background, drawn at the top-left corner, or over the whole screen with 'Repeat the background tile'. "
          "If 0, no tile background is drawn.");
    p.u("bg_cset", "Background CSet", 1);
    p.def(1).num("bg_tw", "Background tile width", 1, false, TK_INT, TL_NONE, 0, "In tiles, 1 to 16.");
    p.def(1).num("bg_th", "Background tile height", 1, false, TK_INT, TL_NONE, 0, "In tiles, 1 to 16.");

    if(v >= 23)
    {
        p.group("Layout");
        p.num("opt_sel_x", "Selected offset X", 2, true, TK_INT, TL_NONE, 0,
              "Added to the X position of the selected option and the cursor.");
        p.num("opt_sel_y", "Selected offset Y", 2, true, TK_INT, TL_NONE, 0,
              "Added to the Y position of the selected option and the cursor.");
    }

    p.group("Options");
    const int options = (int)p.hidden("opts", 1);

    for(int j = 0; j < options && !p.bad; ++j)
    {
#define K(name) (snprintf(k, sizeof(k), "opt%d.%s", j, name), k)
        p.cstr(K("text"), "Text");
        p.flags(K("flags"), "When chosen", 2, TL_SMENUOPT);
        p.def(white).u(K("color"), "Text color", 1);
        p.def(white).num(K("picked"), "Text color, selected", 1, false, TK_INT, TL_NONE, 0,
                         "For the option the cursor is on. Before the menu closes the option chosen changes between both.");
        p.s(K("font"), "Font", 4, TL_FONT);

        if(v >= 22)
            p.script_config(K("sc"), "Frozen script");
        else
            p.u(K("script"), "Frozen script", 2);

        if(v >= 23)
        {
            p.u(K("shadow_type"), "Shadow style", 1, TL_SHADOW);
            p.def(black).u(K("shadow"), "Shadow color", 1);
            p.def(black).u(K("picked_shadow"), "Shadow color, selected", 1);
        }
#undef K
    }

    if(v >= 23)
    {
        p.group("Other texts");
        const int texts = (int)p.hidden("txts", 1);

        for(int j = 0; j < texts && !p.bad; ++j)
        {
#define K(name) (snprintf(k, sizeof(k), "txt%d.%s", j, name), k)
            p.cstr(K("text"), "Text");
            p.def(white).u(K("color"), "Text color", 1);
            p.u(K("shadow_type"), "Shadow style", 1, TL_SHADOW);
            p.def(black).u(K("shadow"), "Shadow color", 1);
            p.s(K("font"), "Font", 4, TL_FONT);
            p.def(128).u(K("x"), "X", 1);
            p.def(32).u(K("y"), "Y", 1);
            p.def(1).num(K("align"), "Alignment", 1, false, TK_ENUM, TL_ALIGN, 0, "The alignment of the text, relative to its X.");
#undef K
        }
    }

    return !p.bad;
}
