// ZQuest's Screen > Combo Triggers for 2.55 and 3.0 quests (Dear ImGui): a diagram of how the combo triggers
// of the current screen, or of its whole scrolling region, set each other off, beside a picture of the screens
// and a list of the combos. What it shows and does is 3.0's (its screen_triggers.cpp and trigger_diagram.cpp).
//
// The game thread makes the graph (zq_trigger_graph.cpp) and the pictures (build() below) and runs what a
// click asks for: the combo editor, the file dialog. The layer lays the diagram out once for each size of the
// text, in pixels from the diagram's top left, and draws it from that.
//
// Written for the port (no jwin or Allegro code).

#include "precompiled.h" //always first

#include <allegro.h>

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_class.h"
#include "zq_misc.h"
#include "tiles.h"
#include "zcport/ui.h"
#include "q30_triggers.h"
#include "zq_ask.h"
#include "zq_combo_names.h"
#include "zq_imgui_fit.h"
#include "zq_imgui_picture.h"
#include "zq_q255.h"
#include "zq_q255_store.h"
#include "zq_trigger_graph.h"
#include "zq_ui_profile.h"

#include <imgui.h>
#include <imgui_internal.h>

extern int prv_mode;
bool zq_edit_combo_triggers(int id, int cs, int trigger);       // zq_combo_editor.cpp
void zq_draw_with_combo(int combo, int cset);                   // zquest.cpp

namespace
{

enum { CHIP_PLAIN, CHIP_CAUSE, CHIP_CONDITION, CHIP_EFFECT };
enum { LINE_SOLID, LINE_DASHED, LINE_DOTTED };
enum { ICON = 32, ICONS = 1024, ICON_COLS = ICONS / ICON, PIC_W = 2048, PIC_H = 1408 };

struct CardInfo
{
    std::string title, sub;
    int cset;
    std::vector<ImVec4> at;         // where it is on the picture: x, y, width, height
};

struct Chip
{
    float x, y, w, h;               // (from the card's corner, like all of a card's)
    int kind;
    bool repeats;
    std::string text;
};

struct CardBox
{
    float x, y, w, h;
    std::vector<Chip> chips;
    std::vector<float> arrows, dividers;
    std::vector<std::pair<float, std::string> > labels;
    std::vector<std::pair<float, float> > triggers;     // from where to where each is
};

struct HubBox
{
    float x, y, w, h, note_y;       // note_y: where the note on other screens starts (0: none)
    std::string name, note;
};

struct Line
{
    std::vector<ImVec2> at;
    int style;
    bool head_start, head_end;
    int card, hub;                  // hub -1: a combo change
};

struct Layout
{
    float f, w, h;                  // the text's size it's for (0: none yet), and its own size
    std::vector<CardBox> cards;
    std::vector<HubBox> hubs;
    std::vector<Line> lines;

    Layout() : f(0), w(0), h(0) {}
};

struct Look
{
    ImU32 back, text, faint, line, accent, fill[4], edge[4], ink[4];
};

struct View
{
    bool open, close, focus, busy;
    int map, screen;
    bool in_region, whole, large;   // large: the diagram alone, over all of ZQuest's window
    ZqTriggerGraph g;
    std::vector<CardInfo> cards;
    std::string nothing;            // what an empty diagram says
    int origin, cols, rows, shrink; // the screens on the picture, and how many of their pixels are one of it
    std::vector<unsigned> pic, icons;
    bool pic_new, icons_new;
    ImTextureData *pic_tex, *icon_tex;
    Layout l;
    float size;                     // the diagram's text against the windows'
    float zoom, px, py;             // the picture's zoom (0: not set yet) and its point at the box's corner
    int hover_card, hover_hub, hover_x, hover_y;        // under the mouse in this frame
    int was_card, was_hub, was_x, was_y;                // ... and in the last one, which is drawn by
    int marked, only;               // the card last gone to, the hub whose links alone show (-1: none)
    int go;                         // a card to scroll to (-1: none)
    bool pan;                       // the mouse is dragging the diagram
    int menu_card, menu_trigger, menu_hub;
    bool open_menu;             // (asked for in one of the window's parts, opened at the window's own level)
    // for the game thread
    int want_card, want_trigger;    // the combo editor (-1: no; trigger -1: the combo itself)
    int want_screen, want_whole;    // (-1: no)
    int want_draw;                  // draw with this card's combo (-1: no)
    bool want_png;
    // for the layer
    std::string png;                // write the diagram there
    bool png_done;
    std::string png_why;
    std::string find_name;          // after a rebuild: show only the hub with this name

    View() : open(false), close(false), focus(false), busy(false), map(0), screen(0), in_region(false), whole(true), large(false), origin(0), cols(1),
             rows(1), shrink(1), pic_new(false), icons_new(false), pic_tex(NULL), icon_tex(NULL), size(1), zoom(0), px(0), py(0), hover_card(-1),
             hover_hub(-1), hover_x(-1), hover_y(-1), was_card(-1), was_hub(-1), was_x(-1), was_y(-1), marked(-1), only(-1), go(-1), pan(false),
             menu_card(-1), menu_trigger(-1), menu_hub(-1), open_menu(false), want_card(-1), want_trigger(-1), want_screen(-1), want_whole(-1), want_draw(-1),
             want_png(false), png_done(false) {}
};

View g_v;

// ---- the game thread: the graph and the pictures ------------------------------------------------

unsigned shown_colour(const PALETTE &pal, int i)
{
#ifdef ZC_ENGINE
    const int r = pal[i].r, g = pal[i].g, b = pal[i].b;
#else
    const int r = (pal[i].r << 2) | (pal[i].r >> 4), g = (pal[i].g << 2) | (pal[i].g >> 4), b = (pal[i].b << 2) | (pal[i].b >> 4);
#endif
    return 0xFF000000u | (unsigned)b << 16 | (unsigned)g << 8 | (unsigned)r;
}

std::string hex_screen(int s)
{
    char b[16];
    snprintf(b, sizeof(b), "0x%02X", s);
    return b;
}

std::string placed_text(const ZqGraphCard &c, bool screens_too)
{
    if(c.places.empty())
        return "not placed, comes by a combo change" + (screens_too ? " on " + hex_screen(c.screen) : std::string());

    std::set<int> layers, screens;
    bool ffc = false;

    for(size_t i = 0; i < c.places.size(); ++i)
    {
        screens.insert(c.places[i].screen);
        ffc |= c.places[i].pos < 0;

        if(c.places[i].layer)
            layers.insert(c.places[i].layer);
    }

    char b[48];
    snprintf(b, sizeof(b), "%d placed", (int)c.places.size());
    std::string s = b;

    for(std::set<int>::const_iterator it = screens.begin(); screens_too && it != screens.end(); ++it)
        s += (it == screens.begin() ? " on " : ", ") + hex_screen(*it);

    for(std::set<int>::const_iterator it = layers.begin(); it != layers.end(); ++it)
    {
        snprintf(b, sizeof(b), "%s%d", it != layers.begin() ? ", " : layers.size() > 1 ? ", layers " : ", layer ", *it);
        s += b;
    }

    return s + (ffc ? ", freeform" : "");
}

const ZqGraphScreen *screen_of(const std::vector<ZqGraphScreen> &v, int screen)
{
    for(size_t i = 0; i < v.size(); ++i)
        if(v[i].screen == screen)
            return &v[i];

    return NULL;
}

int placed_cset(const std::vector<ZqGraphScreen> &screens, const ZqGraphCard &c)
{
    const ZqGraphScreen *s = c.places.empty() ? NULL : screen_of(screens, c.places[0].screen);

    if(!s)
        return -1;

    return c.places[0].pos < 0 ? s->layers[0]->ffcset[c.places[0].ffc] : s->layers[c.places[0].layer]->cset[c.places[0].pos];
}

void build()
{
    std::vector<ZqGraphScreen> screens;
    zq_trigger_screens(g_v.map, g_v.screen, screens);
    const bool whole = g_v.whole && screens.size() > 1;
    ZqTriggerGraph g, all;
    zq_trigger_graph(screens, whole ? -1 : g_v.screen, g);
    std::string nothing = whole ? "No combos of this region have triggers." : "No combos on this screen have triggers.";

    if(g.cards.empty() && !whole && screens.size() > 1)
    {
        zq_trigger_graph(screens, -1, all);

        if(!all.cards.empty())
            nothing += "\nOther screens of its region have some: 'Whole region' shows them.";
    }

    int x0 = 15, y0 = 15, x1 = 0, y1 = 0;

    for(size_t i = 0; i < screens.size(); ++i)
    {
        x0 = (std::min)(x0, screens[i].screen % 16);
        x1 = (std::max)(x1, screens[i].screen % 16);
        y0 = (std::min)(y0, screens[i].screen / 16);
        y1 = (std::max)(y1, screens[i].screen / 16);
    }

    const int cols = x1 - x0 + 1, rows = y1 - y0 + 1;

    // a combo in the CSet it's placed with; one that only comes by a change in that of its chain's first placed
    std::vector<int> csets(g.cards.size(), 0);

    for(size_t k = 0; k < g.chains.size(); ++k)
    {
        int first = -1;

        for(size_t i = 0; i < g.chains[k].size() && first < 0; ++i)
            first = placed_cset(screens, g.cards[g.chains[k][i]]);

        for(size_t i = 0; i < g.chains[k].size(); ++i)
        {
            const int own = placed_cset(screens, g.cards[g.chains[k][i]]);
            csets[g.chains[k][i]] = own >= 0 ? own : first >= 0 ? first : 0;
        }
    }

    PALETTE pal;
    get_palette(pal);
    std::vector<unsigned> icons((size_t)ICONS * ICONS, 0xFF000000u);
    std::vector<CardInfo> cards;
    BITMAP *b = create_bitmap_ex(8, 16, 16);

    for(size_t c = 0; c < g.cards.size(); ++c)
    {
        const ZqGraphCard &card = g.cards[c];
        const Q30Combo *x = zq255.combos[card.combo];
        CardInfo n;
        char t[32];
        n.cset = csets[c];
        snprintf(t, sizeof(t), "Combo %d", card.combo);
        n.title = x && !x->label.empty() ? zq_trigger_combo(card.combo) : std::string(t);

        if(card.count > 1)
        {
            snprintf(t, sizeof(t), " x%d", card.count);
            n.title += t;
        }

        const int type = x ? x->type : combobuf[card.combo].type;
        n.sub = (type ? std::string(q30_ctype_name(type)) + ", " : std::string()) + placed_text(card, whole);

        for(size_t p = 0; p < card.places.size(); ++p)
        {
            const ZqGraphPlace &at = card.places[p];
            const float ox = (at.screen % 16 - x0) * 256.0f, oy = (at.screen / 16 - y0) * 176.0f;
            const ZqGraphScreen *s = screen_of(screens, at.screen);

            if(at.pos >= 0)
                n.at.push_back(ImVec4(ox + at.pos % 16 * 16, oy + at.pos / 16 * 16, 16, 16));
            else if(s)
                n.at.push_back(ImVec4(ox + (float)(s->layers[0]->ffx[at.ffc] / 10000), oy + (float)(s->layers[0]->ffy[at.ffc] / 10000),
                                      16.0f * (1 + (s->layers[0]->ffwidth[at.ffc] >> 6)), 16.0f * (1 + (s->layers[0]->ffheight[at.ffc] >> 6))));
        }

        cards.push_back(n);

        if(!b || c >= (size_t)ICON_COLS * ICON_COLS)
            continue;

        clear_to_color(b, 0);
        putcombo(b, 0, 0, card.combo, n.cset);

        for(int y = 0; y < ICON; ++y)
            for(int i = 0; i < ICON; ++i)
                icons[(c / ICON_COLS * ICON + y) * ICONS + c % ICON_COLS * ICON + i] = shown_colour(pal, b->line[y / 2][i / 2]);
    }

    if(b)
        destroy_bitmap(b);

    const int shrink = cols > PIC_W / 256 || rows > PIC_H / 176 ? 2 : 1;
    std::vector<unsigned> pic((size_t)PIC_W * PIC_H, 0xFF000000u);
    b = create_bitmap_ex(8, 256, 176);

    for(size_t i = 0; b && i < screens.size(); ++i)
    {
        if(prv_mode && screens[i].screen != Map.getCurrScr())
            continue;       // (the map draws the screen being previewed, whichever it's asked for)

        const int layer = CurrentLayer;
        clear_to_color(b, vc(0));
        Map.draw(b, 0, 0, cNODARK, g_v.map, screens[i].screen);
        CurrentLayer = layer;
        const int ox = (screens[i].screen % 16 - x0) * 256 / shrink, oy = (screens[i].screen / 16 - y0) * 176 / shrink;

        for(int y = 0; y < 176 / shrink && oy + y < PIC_H; ++y)
            for(int x = 0; x < 256 / shrink && ox + x < PIC_W; ++x)
                pic[(size_t)(oy + y) * PIC_W + ox + x] = shown_colour(pal, b->line[y * shrink][x * shrink]);
    }

    if(b)
        destroy_bitmap(b);

    zcui::Lock lock;
    View &v = g_v;
    v.g = g;
    v.cards.swap(cards);
    v.nothing = nothing;
    v.in_region = screens.size() > 1;
    v.origin = y0 * 16 + x0;
    v.cols = cols;
    v.rows = rows;
    v.shrink = shrink;
    v.pic.swap(pic);
    v.icons.swap(icons);
    v.pic_new = v.icons_new = true;
    v.l = Layout();
    v.hover_card = v.hover_hub = v.hover_x = v.hover_y = v.was_card = v.was_hub = v.was_x = v.was_y = -1;
    v.menu_card = v.menu_trigger = v.menu_hub = -1;
    v.go = -1;

    if(v.marked >= (int)v.cards.size())
        v.marked = -1;

    if(v.only >= (int)v.g.hubs.size())
        v.only = -1;

    for(size_t h = 0; h < v.g.hubs.size() && !v.find_name.empty(); ++h)
    {
        const ZqGraphHub &hub = v.g.hubs[h];
        const std::vector<int> one(1, atoi(v.find_name.c_str() + 2));

        if(hub.kind == v.find_name[0] - '0' && hub.screen < 0 && std::binary_search(hub.ids.begin(), hub.ids.end(), one[0]))
            v.only = (int)h;
    }

    v.find_name.clear();
}

// ---- the layout ---------------------------------------------------------------------------------

float text_height(float f, float wrap, const std::string &s)
{
    return ImGui::GetFont()->CalcTextSizeA(f, FLT_MAX, wrap, s.c_str(), s.c_str() + s.size()).y;
}

std::string elsewhere_text(const ZqGraphHub &h)
{
    std::string s;
    char b[96];

    for(size_t i = 0; i < h.elsewhere.size() && i < 3; ++i)
    {
        const ZqGraphElsewhere &e = h.elsewhere[i];
        const char *what = e.writes && e.reads ? (e.count == 1 ? "sets off and answers" : "set off and answer") :
                           e.writes ? (e.count == 1 ? "sets it off" : "set it off") : e.count == 1 ? "answers to it" : "answer to it";
        snprintf(b, sizeof(b), "%sOn %s: %d combo%s %s", i ? "\n" : "", hex_screen(e.screen).c_str(), e.count, e.count == 1 ? "" : "s", what);
        s += b;
    }

    if(h.elsewhere.size() > 3)
    {
        snprintf(b, sizeof(b), "\nand on %d more", (int)h.elsewhere.size() - 3);
        s += b;
    }

    return s;
}

struct Row
{
    float top, bottom;
    std::vector<int> hubs;
    int back;               // lines already led back over the row
};

void lay_out(const View &v, float f, Layout &l)
{
    l = Layout();
    l.f = f;
    const float card_w = floorf(f * 17), pad = floorf(f * 0.55f), chip_pad = floorf(f * 0.3f), chip_gap = floorf(f * 0.25f), arrow = floorf(f * 0.9f);
    const float gap_x = floorf(f * 3), row_gap = floorf(f * 1.8f), hub_w = floorf(f * 10), margin = floorf(f), lane = floorf(f * 0.4f);
    const float inner = card_w - 2 * pad, icon = floorf(f * 1.7f);
    const size_t n = v.g.cards.size(), nh = v.g.hubs.size();
    l.cards.resize(n);
    // where the lines leave each card: by trigger, and by use for what it sets and what it answers to (-1: none)
    std::vector<std::vector<float> > change(n);
    std::vector<std::vector<std::vector<ImVec2> > > links(n);

    for(size_t c = 0; c < n; ++c)
    {
        const ZqGraphCard &card = v.g.cards[c];
        CardBox &box = l.cards[c];
        const float tw = inner - icon - pad;
        float y = pad + (std::max)(icon, text_height(f, tw, v.cards[c].title) + text_height(f, tw, v.cards[c].sub)) + pad;

        for(size_t t = 0; t < card.triggers.size(); ++t)
        {
            const ZqGraphTrigger &g = card.triggers[t];
            const ZqTriggerText &x = g.text;

            if(t)
            {
                box.dividers.push_back(y + floorf(pad / 2));
                y += pad + chip_gap;
            }

            const float from = y;

            if(!g.label.empty())
            {
                box.labels.push_back(std::make_pair(y, g.label));
                y += text_height(f, inner, g.label) + chip_gap;
            }

            std::vector<const std::string *> raw;       // the lines as they were, for each chip of this trigger
            const size_t first = box.chips.size();
            const bool some_cause = !x.causes.empty() || !x.weapon_causes.empty(), some_effect = !x.effects.empty() || !x.weapon_effects.empty();
            struct { const std::vector<std::string> *lines; int kind; const char *before; } const parts[] =
            {
                { &x.notes, CHIP_PLAIN, "" }, { &x.causes, CHIP_CAUSE, "" }, { &x.weapon_causes, CHIP_CAUSE, "Weapons: " },
                { &x.conditions, CHIP_CONDITION, "" }, { &x.effects, CHIP_EFFECT, x.apart ? "Not for weapons: " : "" },
                { &x.weapon_effects, CHIP_EFFECT, "For weapons: " }, { &x.fail_effects, CHIP_EFFECT, "If a condition fails: " }
            };

            for(int p = 0; p < 7; ++p)
            {
                if((p == 3 && some_cause && (!x.conditions.empty() || some_effect)) || (p == 4 && !x.conditions.empty() && some_effect))
                {
                    box.arrows.push_back(y);
                    y += arrow;
                }

                for(size_t i = 0; i < parts[p].lines->size(); ++i)
                {
                    Chip chip;
                    chip.kind = parts[p].kind;
                    chip.repeats = p == 1 && i == 0 && x.keeps_firing;
                    chip.text = parts[p].before + g.line((*parts[p].lines)[i]);
                    chip.x = pad;
                    chip.y = y;
                    chip.w = inner;
                    chip.h = text_height(f, inner - 2 * chip_pad - (chip.repeats ? f : 0) - (chip.kind == CHIP_CAUSE ? chip_pad : 0), chip.text) + 2 * chip_pad;
                    box.chips.push_back(chip);
                    raw.push_back(&(*parts[p].lines)[i]);
                    y += chip.h + chip_gap;
                }
            }

            const float middle = floorf((from + y) / 2);
            box.triggers.push_back(std::make_pair(from, y));
            float to = middle;

            for(size_t i = 0; i < raw.size(); ++i)
                if(zq_trigger_line_changes(*raw[i]))
                    to = floorf(box.chips[first + i].y + box.chips[first + i].h / 2);

            change[c].push_back(to);
            links[c].push_back(std::vector<ImVec2>());

            for(size_t u = 0; u < g.hubs.size(); ++u)
            {
                ImVec2 at(-1, -1);      // x: from the chip that sets it, y: to the one that answers to it

                if(g.hubs[u] >= 0 && x.uses[u].writes)
                    at.x = middle;

                if(g.hubs[u] >= 0 && x.uses[u].reads)
                    at.y = middle;

                for(size_t i = raw.size(); i-- > 0;)
                    if(zq_trigger_line_names(*raw[i], (int)u))
                    {
                        const int kind = box.chips[first + i].kind;
                        const float cy = floorf(box.chips[first + i].y + box.chips[first + i].h / 2);

                        if(at.x >= 0 && (kind == CHIP_EFFECT || kind == CHIP_PLAIN))
                            at.x = cy;

                        if(at.y >= 0 && (kind == CHIP_CAUSE || kind == CHIP_CONDITION))
                            at.y = cy;
                    }

                links[c].back().push_back(at);
            }
        }

        box.w = card_w;
        box.h = y + pad - chip_gap;
    }

    // Each chain of combo changes is a row of cards. The hubs stand on the left, each with a lane of its own
    // for its lines.
    std::vector<Row> rows;
    std::vector<int> row_of(n, 0), col_of(n, 0);
    std::vector<float> lane_x(nh);
    float y = margin + floorf(f * 1.2f), left = margin, right;

    for(size_t h = 0; h < nh; ++h)
        lane_x[h] = margin + hub_w + floorf(f * 0.9f) + h * lane;

    if(nh)
        left = margin + hub_w + floorf(f * 2) + nh * lane;

    right = left;

    for(size_t r = 0; r < v.g.chains.size(); ++r)
    {
        Row row;
        float x = left, tall = 0;
        row.top = y;
        row.back = 0;

        for(size_t k = 0; k < v.g.chains[r].size(); ++k)
        {
            const int c = v.g.chains[r][k];
            l.cards[c].x = x;
            l.cards[c].y = y;
            tall = (std::max)(tall, l.cards[c].h);
            row_of[c] = (int)r;
            col_of[c] = (int)k;
            x += card_w + gap_x;

            for(size_t t = 0; t < v.g.cards[c].triggers.size(); ++t)
                for(size_t u = 0; u < v.g.cards[c].triggers[t].hubs.size(); ++u)
                {
                    const int h = v.g.cards[c].triggers[t].hubs[u];

                    if(h >= 0 && k > 0 && std::find(row.hubs.begin(), row.hubs.end(), h) == row.hubs.end())
                        row.hubs.push_back(h);
                }
        }

        right = (std::max)(right, x - gap_x);
        row.bottom = y + tall;
        y = row.bottom + floorf(f * 0.6f) + lane * row.hubs.size() + row_gap;
        rows.push_back(row);
    }

    // Each hub level with the first line that leads to it, as far as there's room.
    std::vector<std::pair<float, int> > order;
    l.hubs.resize(nh);

    for(size_t h = 0; h < nh; ++h)
        order.push_back(std::make_pair(FLT_MAX, (int)h));

    for(size_t c = 0; c < n; ++c)
        for(size_t t = 0; t < links[c].size(); ++t)
            for(size_t u = 0; u < links[c][t].size(); ++u)
            {
                const int h = v.g.cards[c].triggers[t].hubs[u];
                const ImVec2 &at = links[c][t][u];

                if(h >= 0)
                    order[h].first = (std::min)(order[h].first, l.cards[c].y + (at.x < 0 ? at.y : at.y < 0 ? at.x : (std::min)(at.x, at.y)));
            }

    std::sort(order.begin(), order.end());
    float free_from = margin;

    for(size_t i = 0; i < nh; ++i)
    {
        HubBox &box = l.hubs[order[i].second];
        const ZqGraphHub &hub = v.g.hubs[order[i].second];
        box.name = hub.name();
        box.note = elsewhere_text(hub);
        box.x = margin;
        box.w = hub_w;
        const float name_h = text_height(f, hub_w - 2 * pad, box.name) + 2 * chip_pad;
        box.h = name_h + (box.note.empty() ? 0 : text_height(f, hub_w - 2 * pad, box.note) + 2 * chip_pad);
        box.note_y = box.note.empty() ? 0 : name_h;
        box.y = (std::max)(free_from, floorf(order[i].first - name_h / 2));
        free_from = box.y + box.h + floorf(f * 0.6f);
    }

    l.w = right + margin;
    l.h = (std::max)(y, free_from + margin);

    // Combo changes: into the next card, or over the row to any other.
    for(size_t c = 0; c < n; ++c)
        for(size_t t = 0; t < v.g.cards[c].triggers.size(); ++t)
        {
            const int to = v.g.cards[c].triggers[t].to;

            if(to < 0 || to == (int)c)
                continue;

            const CardBox &a = l.cards[c], &b = l.cards[to];
            const float ax = a.x + a.w, ay = a.y + change[c][t], by = (std::min)((std::max)(ay, b.y + 2 * f), b.y + b.h - f);
            Line n;
            n.style = LINE_SOLID;
            n.head_start = false;
            n.head_end = true;
            n.card = (int)c;
            n.hub = -1;
            n.at.push_back(ImVec2(ax, ay));

            if(row_of[to] == row_of[c] && col_of[to] == col_of[c] + 1)
            {
                n.at.push_back(ImVec2(ax + floorf(gap_x / 2), ay));
                n.at.push_back(ImVec2(ax + floorf(gap_x / 2), by));
            }
            else
            {
                Row &row = rows[row_of[c]];
                const float over = row.top - floorf(f * 0.4f) - floorf(f * 0.25f) * (row.back++ % 4), out = floorf(f * 0.8f);
                n.at.push_back(ImVec2(ax + out, ay));
                n.at.push_back(ImVec2(ax + out, over));
                n.at.push_back(ImVec2(b.x - out, over));
                n.at.push_back(ImVec2(b.x - out, by));
            }

            n.at.push_back(ImVec2(b.x, by));
            l.lines.push_back(n);
        }

    // Links: left to the hub's lane, along it and into the hub; from a card further on in its row, first down
    // under the row.
    for(size_t c = 0; c < n; ++c)
        for(size_t t = 0; t < links[c].size(); ++t)
            for(size_t u = 0; u < links[c][t].size(); ++u)
            {
                const int h = v.g.cards[c].triggers[t].hubs[u];

                if(h < 0)
                    continue;

                const ImVec2 &at = links[c][t][u];
                const HubBox &hub = l.hubs[h];
                const Row &row = rows[row_of[c]];

                for(int k = 0; k < 2; ++k)
                {
                    const float from = k ? at.y : at.x;

                    if(from < 0 || (k && at.x == at.y))
                        continue;

                    const float ax = l.cards[c].x, ay = l.cards[c].y + from, hy = (std::min)((std::max)(ay, hub.y + chip_pad), hub.y + hub.h - chip_pad);
                    Line n;
                    n.style = v.g.hubs[h].kind == ZQU_COPYCAT ? LINE_DOTTED : LINE_DASHED;
                    n.head_start = k || at.x == at.y;
                    n.head_end = !k;
                    n.card = (int)c;
                    n.hub = h;
                    n.at.push_back(ImVec2(ax, ay));

                    if(col_of[c] > 0)
                    {
                        const int nth = (int)(std::find(row.hubs.begin(), row.hubs.end(), h) - row.hubs.begin());
                        const float x = ax - floorf(f * 0.4f) - floorf(f * 0.2f) * (nth % 8), under = row.bottom + floorf(f * 0.5f) + lane * nth;
                        n.at.push_back(ImVec2(x, ay));
                        n.at.push_back(ImVec2(x, under));
                        n.at.push_back(ImVec2(lane_x[h], under));
                    }
                    else
                        n.at.push_back(ImVec2(lane_x[h], ay));

                    n.at.push_back(ImVec2(lane_x[h], hy));
                    n.at.push_back(ImVec2(hub.x + hub.w, hy));
                    l.lines.push_back(n);
                }
            }
}

// ---- drawing ------------------------------------------------------------------------------------

Look look_now()
{
    const ImVec4 *c = ImGui::GetStyle().Colors;
    const ImVec4 &back = c[ImGuiCol_WindowBg], &text = c[ImGuiCol_Text];
    const bool dark = back.x * 0.3f + back.y * 0.59f + back.z * 0.11f < 0.5f;
    Look l;
    // purple for causes, amber for conditions, teal for effects
    static const ImU32 dark_fill[4] = { IM_COL32(69, 69, 65, 255), IM_COL32(59, 51, 134, 255), IM_COL32(94, 57, 7, 255), IM_COL32(10, 78, 63, 255) };
    static const ImU32 dark_edge[4] = { IM_COL32(176, 174, 164, 255), IM_COL32(170, 162, 235, 255), IM_COL32(234, 156, 44, 255), IM_COL32(88, 199, 160, 255) };
    static const ImU32 dark_ink[4] = { IM_COL32(222, 220, 210, 255), IM_COL32(218, 215, 252, 255), IM_COL32(251, 208, 138, 255), IM_COL32(172, 232, 212, 255) };
    static const ImU32 light_fill[4] = { IM_COL32(240, 238, 231, 255), IM_COL32(236, 235, 255, 255), IM_COL32(252, 239, 217, 255), IM_COL32(223, 245, 236, 255) };
    static const ImU32 light_edge[4] = { IM_COL32(99, 98, 92, 255), IM_COL32(85, 72, 180, 255), IM_COL32(134, 82, 15, 255), IM_COL32(17, 112, 90, 255) };
    static const ImU32 light_ink[4] = { IM_COL32(60, 59, 56, 255), IM_COL32(50, 42, 128, 255), IM_COL32(90, 52, 8, 255), IM_COL32(8, 74, 59, 255) };
    memcpy(l.fill, dark ? dark_fill : light_fill, sizeof(l.fill));
    memcpy(l.edge, dark ? dark_edge : light_edge, sizeof(l.edge));
    memcpy(l.ink, dark ? dark_ink : light_ink, sizeof(l.ink));
    const ImVec4 mid(back.x * 0.45f + text.x * 0.55f, back.y * 0.45f + text.y * 0.55f, back.z * 0.45f + text.z * 0.55f, 1);
    l.back = ImGui::ColorConvertFloat4ToU32(ImVec4(back.x, back.y, back.z, 1));
    l.text = ImGui::ColorConvertFloat4ToU32(ImVec4(text.x, text.y, text.z, 1));
    l.line = l.faint = ImGui::ColorConvertFloat4ToU32(mid);
    l.accent = dark ? IM_COL32(98, 176, 255, 255) : IM_COL32(0, 94, 200, 255);
    return l;
}

void put_text(ImDrawList *d, float f, float x, float y, ImU32 col, const std::string &s, float wrap)
{
    d->AddText(ImGui::GetFont(), f, ImVec2(floorf(x), floorf(y)), col, s.c_str(), s.c_str() + s.size(), wrap);
}

// Its tip at 'at', pointing away from 'from'.
void put_head(ImDrawList *d, float f, const ImVec2 &at, const ImVec2 &from, ImU32 col)
{
    const float dx = at.x - from.x, dy = at.y - from.y, len = sqrtf(dx * dx + dy * dy), s = floorf(f * 0.45f), w = floorf(f * 0.28f);

    if(len < 0.5f)
        return;

    const ImVec2 u(dx / len, dy / len), base(at.x - u.x * s, at.y - u.y * s);
    d->AddTriangleFilled(at, ImVec2(base.x - u.y * w, base.y + u.x * w), ImVec2(base.x + u.y * w, base.y - u.x * w), col);
}

// Straight lines from point to point, whole, in dashes or in dots.
void put_line(ImDrawList *d, float f, const std::vector<ImVec2> &p, const ImVec2 &by, int style, ImU32 col, float thick)
{
    const float on = style == LINE_DOTTED ? (std::max)(2.0f, floorf(f * 0.14f)) : floorf(f * 0.45f), off = style == LINE_DOTTED ? on * 1.5f : floorf(f * 0.3f);

    for(size_t i = 0; i + 1 < p.size(); ++i)
    {
        const ImVec2 a(p[i].x + by.x + 0.5f, p[i].y + by.y + 0.5f), b(p[i + 1].x + by.x + 0.5f, p[i + 1].y + by.y + 0.5f);
        const float dx = b.x - a.x, dy = b.y - a.y, len = sqrtf(dx * dx + dy * dy);

        if(len < 0.5f)
            continue;

        if(style == LINE_SOLID)
        {
            d->AddLine(a, b, col, thick);
            continue;
        }

        for(float at = 0; at < len; at += on + off)
        {
            const float to = (std::min)(at + on, len);
            d->AddLine(ImVec2(a.x + dx / len * at, a.y + dy / len * at), ImVec2(a.x + dx / len * to, a.y + dy / len * to), col, thick);
        }
    }
}

void put_dashed_box(ImDrawList *d, float f, const ImVec2 &a, const ImVec2 &b, ImU32 col)
{
    std::vector<ImVec2> p;
    p.push_back(a);
    p.push_back(ImVec2(b.x - 1, a.y));
    p.push_back(ImVec2(b.x - 1, b.y - 1));
    p.push_back(ImVec2(a.x, b.y - 1));
    p.push_back(a);
    put_line(d, f, p, ImVec2(0, 0), LINE_DASHED, col, 1);
}

// Two arrows round a circle: it goes on firing.
void put_repeat(ImDrawList *d, float f, float x, float y, ImU32 col)
{
    const float r = f * 0.3f;

    for(int k = 0; k < 2; ++k)
    {
        const float a = 0.5f + k * 3.14159f, b = a + 2.2f;
        d->PathArcTo(ImVec2(x, y), r, a, b, 8);
        d->PathStroke(col, 0, (std::max)(1.0f, f * 0.08f));
        const ImVec2 at(x + cosf(b) * r, y + sinf(b) * r), way(-sinf(b), cosf(b)), side(cosf(b), sinf(b));
        const float s = f * 0.18f;
        d->AddTriangleFilled(ImVec2(at.x + way.x * s * 1.4f, at.y + way.y * s * 1.4f), ImVec2(at.x + side.x * s, at.y + side.y * s),
                             ImVec2(at.x - side.x * s, at.y - side.y * s), col);
    }
}

void put_chip(ImDrawList *d, float f, const Look &k, const Chip &c, float x, float y)
{
    const float pad = floorf(f * 0.3f), round = c.kind == CHIP_CAUSE ? (std::min)(floorf(f * 0.75f), c.h / 2) : floorf(f * 0.2f);
    const ImVec2 a(x + c.x, y + c.y), b(a.x + c.w, a.y + c.h);
    d->AddRectFilled(a, b, k.fill[c.kind], round);

    if(c.kind == CHIP_CONDITION)
        put_dashed_box(d, f, a, b, k.edge[c.kind]);
    else
        d->AddRect(a, b, k.edge[c.kind], round);

    float tx = a.x + pad + (c.kind == CHIP_CAUSE ? pad : 0);

    if(c.repeats)
    {
        put_repeat(d, f, tx + f * 0.35f, a.y + pad + f * 0.5f, k.ink[c.kind]);
        tx += f;
    }

    put_text(d, f, tx, a.y + pad, k.ink[c.kind], c.text, c.w - 2 * pad - (c.repeats ? f : 0) - (c.kind == CHIP_CAUSE ? pad : 0));
}

bool card_uses(const View &v, int card, int hub)
{
    if(card < 0 || hub < 0 || card >= (int)v.g.cards.size())
        return false;

    const std::vector<ZqGraphTrigger> &t = v.g.cards[card].triggers;

    for(size_t i = 0; i < t.size(); ++i)
        if(std::find(t[i].hubs.begin(), t[i].hubs.end(), hub) != t[i].hubs.end())
            return true;

    return false;
}

bool inside(const ImVec4 &r, float x, float y)
{
    return x >= r.x && y >= r.y && x < r.x + r.z && y < r.y + r.w;
}

bool card_lit(const View &v, int card)
{
    if(card == v.was_card || card == v.marked || card_uses(v, card, v.was_hub))
        return true;

    for(size_t i = 0; v.was_x >= 0 && i < v.cards[card].at.size(); ++i)
        if(inside(v.cards[card].at[i], (float)v.was_x, (float)v.was_y))
            return true;

    return false;
}

// The diagram, its corner at 'at'. plain: as a picture, without what the mouse is on. see: what of it shows.
void put_diagram(ImDrawList *d, const View &v, const Layout &l, const ImVec2 &at, const ImVec4 &see, bool plain)
{
    const Look k = look_now();
    const float f = l.f, pad = floorf(f * 0.55f), chip_pad = floorf(f * 0.3f), arrow = floorf(f * 0.9f), icon = floorf(f * 1.7f);
    const ImU32 veil = (k.back & 0x00FFFFFFu) | 0xC0000000u;

    // the lines first, those that are lit over the others
    for(int pass = 0; pass < 2; ++pass)
        for(size_t i = 0; i < l.lines.size(); ++i)
        {
            const Line &n = l.lines[i];
            const bool out = v.only >= 0 && (n.hub >= 0 ? n.hub != v.only : !card_uses(v, n.card, v.only));
            const bool lit = !plain && (card_lit(v, n.card) || (n.hub >= 0 && n.hub == v.was_hub));

            if(out || lit != (pass == 1))
                continue;

            const ImU32 col = lit ? k.accent : k.line;
            put_line(d, f, n.at, at, n.style, col, lit ? 3.0f : 1.0f);
            const ImVec2 first(n.at[0].x + at.x, n.at[0].y + at.y + 0.5f), second(n.at[1].x + at.x, n.at[1].y + at.y + 0.5f);
            const ImVec2 last(n.at.back().x + at.x, n.at.back().y + at.y + 0.5f), before(n.at[n.at.size() - 2].x + at.x, n.at[n.at.size() - 2].y + at.y + 0.5f);

            if(n.head_end)
                put_head(d, f, last, before, col);

            if(n.head_start)
                put_head(d, f, first, second, col);
        }

    for(size_t c = 0; c < l.cards.size(); ++c)
    {
        const CardBox &box = l.cards[c];
        const float x = box.x + at.x, y = box.y + at.y, tw = box.w - 3 * pad - icon;

        if(x > see.z || y > see.w || x + box.w < see.x || y + box.h < see.y)
            continue;

        const bool lit = !plain && card_lit(v, (int)c);
        const ImVec2 a(x, y), b(x + box.w, y + box.h);
        d->AddRectFilled(a, b, k.back, floorf(f * 0.4f));
        d->AddRect(a, b, lit ? k.accent : k.line, floorf(f * 0.4f), lit ? 3.0f : 1.0f);

        if(v.icon_tex && c < (size_t)ICON_COLS * ICON_COLS)
        {
            const float ix = (float)(c % ICON_COLS) / ICON_COLS, iy = (float)(c / ICON_COLS) / ICON_COLS, s = 1.0f / ICON_COLS;
            d->AddImage(v.icon_tex->GetTexRef(), ImVec2(x + pad, y + pad), ImVec2(x + pad + icon, y + pad + icon), ImVec2(ix, iy), ImVec2(ix + s, iy + s));
        }

        put_text(d, f, x + 2 * pad + icon, y + pad, k.text, v.cards[c].title, tw);
        put_text(d, f, x + 2 * pad + icon, y + pad + text_height(f, tw, v.cards[c].title), k.faint, v.cards[c].sub, tw);

        for(size_t i = 0; i < box.dividers.size(); ++i)
            d->AddLine(ImVec2(x + pad, y + box.dividers[i] + 0.5f), ImVec2(x + box.w - pad, y + box.dividers[i] + 0.5f), k.line);

        for(size_t i = 0; i < box.labels.size(); ++i)
            put_text(d, f, x + pad, y + box.labels[i].first, k.faint, box.labels[i].second, box.w - 2 * pad);

        for(size_t i = 0; i < box.arrows.size(); ++i)
        {
            const float mx = floorf(x + box.w / 2) + 0.5f, my = y + box.arrows[i];
            d->AddLine(ImVec2(mx, my), ImVec2(mx, my + arrow * 0.6f), k.line);
            put_head(d, f, ImVec2(mx, my + arrow - floorf(f * 0.2f)), ImVec2(mx, my), k.line);
        }

        for(size_t i = 0; i < box.chips.size(); ++i)
            put_chip(d, f, k, box.chips[i], x, y);

        if(v.only >= 0 && !card_uses(v, (int)c, v.only))
            d->AddRectFilled(a, b, veil, floorf(f * 0.4f));
    }

    for(size_t h = 0; h < l.hubs.size(); ++h)
    {
        const HubBox &box = l.hubs[h];
        const ImVec2 a(box.x + at.x, box.y + at.y), b(a.x + box.w, a.y + box.h);
        const bool lit = !plain && ((int)h == v.was_hub || card_uses(v, v.was_card, (int)h) || card_uses(v, v.marked, (int)h));
        d->AddRectFilled(a, b, k.fill[CHIP_PLAIN]);
        d->AddRect(a, b, lit ? k.accent : k.edge[CHIP_PLAIN], 0.0f, lit ? 3.0f : 1.0f);
        put_text(d, f, a.x + pad, a.y + chip_pad, k.ink[CHIP_PLAIN], box.name, box.w - 2 * pad);

        if(box.note_y > 0)
        {
            d->AddLine(ImVec2(a.x + pad, a.y + box.note_y + 0.5f), ImVec2(b.x - pad, a.y + box.note_y + 0.5f), k.edge[CHIP_PLAIN]);
            put_text(d, f, a.x + pad, a.y + box.note_y + chip_pad, k.accent, box.note, box.w - 2 * pad);
        }

        if(v.only >= 0 && (int)h != v.only)
            d->AddRectFilled(a, b, veil);
    }
}

float legend_height(float f) { return floorf(f * 1.6f) * 5; }
float legend_width(float f) { return floorf(f * 16); }

void put_legend(ImDrawList *d, float f, const ImVec2 &at)
{
    const Look k = look_now();
    const float row = floorf(f * 1.6f), w = floorf(f * 2.6f), h = floorf(f * 1.1f), tx = at.x + w + floorf(f * 0.6f);
    static const char *const names[3] = { "What fires a trigger", "What must hold too", "What it does" };
    float y = at.y;

    for(int i = 0; i < 3; ++i)
    {
        Chip c;
        c.x = c.y = 0;
        c.w = w;
        c.h = h;
        c.kind = CHIP_CAUSE + i;
        c.repeats = false;
        put_chip(d, f, k, c, at.x, y);
        put_text(d, f, tx, y + (h - f) / 2, k.text, names[i], 0);
        y += row;
    }

    put_repeat(d, f, at.x + w / 2, y + h / 2, k.ink[CHIP_CAUSE]);
    put_text(d, f, tx, y + (h - f) / 2, k.text, "Fires on and on", 0);
    y += row;

    std::vector<ImVec2> p;
    p.push_back(ImVec2(at.x, floorf(y + h / 2)));
    p.push_back(ImVec2(at.x + w, floorf(y + h / 2)));
    put_line(d, f, p, ImVec2(0, 0), LINE_SOLID, k.line, 1);
    put_head(d, f, ImVec2(p[1].x, p[1].y + 0.5f), ImVec2(p[0].x, p[0].y + 0.5f), k.line);
    put_text(d, f, tx, y + (h - f) / 2, k.text, "Changes into", 0);
}

// ---- the window ---------------------------------------------------------------------------------

void send_texture(ImTextureData *&tex, std::vector<unsigned> &px, bool &fresh, int w, int h)
{
    if(!tex)
    {
        tex = IM_NEW(ImTextureData)();
        tex->Create(ImTextureFormat_RGBA32, w, h);
        ImGui::RegisterUserTexture(tex);
        fresh = true;
    }

    if(!fresh || px.size() != (size_t)w * h)
        return;

    memcpy(tex->GetPixels(), &px[0], px.size() * 4);

    if(tex->Status == ImTextureStatus_OK || tex->Status == ImTextureStatus_WantUpdates)
        ImTextureDataQueueUpload(tex, 0, 0, w, h);

    fresh = false;
}

void go_to(View &v, int card)
{
    v.marked = v.go = card;
}

// The card on the picture at one of its points; asked again there, the next one.
int card_at(const View &v, float x, float y)
{
    std::vector<int> found;

    for(size_t c = 0; c < v.cards.size(); ++c)
        for(size_t i = 0; i < v.cards[c].at.size(); ++i)
            if(inside(v.cards[c].at[i], x, y))
            {
                found.push_back((int)c);
                break;
            }

    if(found.empty())
        return -1;

    const std::vector<int>::const_iterator it = std::find(found.begin(), found.end(), v.marked);
    return it == found.end() || it + 1 == found.end() ? found[0] : *(it + 1);
}

// The screens, with where their combos with triggers are: the wheel zooms, dragging moves it.
void picture(View &v, float w, float h)
{
    const float full_w = v.cols * 256.0f, full_h = v.rows * 176.0f, least = (std::min)(w / full_w, h / full_h), most = (std::max)(least, 4 * w / 256);
    const ImGuiIO &io = ImGui::GetIO();
    const Look k = look_now();

    if(v.zoom <= 0)
    {
        v.zoom = least;
        v.px = v.py = 0;
    }

    ImGui::InvisibleButton("picture", ImVec2(w, h), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const ImVec2 at = ImGui::GetItemRectMin(), to = ImGui::GetItemRectMax();
    const bool over = ImGui::IsItemHovered(), still = io.MouseDragMaxDistanceSqr[0] < io.MouseDragThreshold * io.MouseDragThreshold;
    const float mx = v.px + (io.MousePos.x - at.x) / v.zoom, my = v.py + (io.MousePos.y - at.y) / v.zoom;

    if(ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
    {
        v.px -= io.MouseDelta.x / v.zoom;
        v.py -= io.MouseDelta.y / v.zoom;
    }

    if(over)
    {
        ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);

        if(io.MouseWheel != 0)
        {
            v.zoom = (std::min)((std::max)(v.zoom * powf(1.25f, io.MouseWheel), least), most);
            v.px = mx - (io.MousePos.x - at.x) / v.zoom;
            v.py = my - (io.MousePos.y - at.y) / v.zoom;
        }

        if(ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
            v.zoom = 0;     // (next frame: all of it)

        if(mx >= 0 && my >= 0 && mx < full_w && my < full_h)
        {
            v.hover_x = (int)mx;
            v.hover_y = (int)my;
            const int screen = v.origin + (int)my / 176 * 16 + (int)mx / 256;

            if(ImGui::IsMouseReleased(ImGuiMouseButton_Left) && still)
            {
                if(!(v.whole && v.in_region) && screen != v.screen)
                    v.want_screen = screen;
                else
                {
                    const int c = card_at(v, mx, my);

                    if(c >= 0)
                        go_to(v, c);
                }
            }

            if(ImGui::IsMouseReleased(ImGuiMouseButton_Right))
            {
                v.menu_card = card_at(v, mx, my);
                v.menu_trigger = v.menu_hub = -1;
                v.open_menu = true;
            }
        }
    }

    if(v.zoom <= 0)
        return;

    const float see_w = w / v.zoom, see_h = h / v.zoom;
    v.px = see_w >= full_w ? (full_w - see_w) / 2 : (std::min)((std::max)(v.px, 0.0f), full_w - see_w);
    v.py = see_h >= full_h ? (full_h - see_h) / 2 : (std::min)((std::max)(v.py, 0.0f), full_h - see_h);
    ImDrawList *d = ImGui::GetWindowDrawList();
    d->PushClipRect(at, to, true);
    d->AddRectFilled(at, to, IM_COL32(0, 0, 0, 255));
    const ImVec2 o(floorf(at.x - v.px * v.zoom), floorf(at.y - v.py * v.zoom));

    if(v.pic_tex)
        d->AddImage(v.pic_tex->GetTexRef(), o, ImVec2(o.x + full_w * v.zoom, o.y + full_h * v.zoom), ImVec2(0, 0),
                    ImVec2(full_w / v.shrink / PIC_W, full_h / v.shrink / PIC_H));

    for(int i = 0; i < v.cols * v.rows && v.cols * v.rows > 1; ++i)
    {
        const ImVec2 a(o.x + i % v.cols * 256 * v.zoom, o.y + i / v.cols * 176 * v.zoom), b(a.x + 256 * v.zoom, a.y + 176 * v.zoom);

        if(v.origin + i / v.cols * 16 + i % v.cols == v.screen)
        {
            d->AddRect(a, b, IM_COL32(0, 0, 0, 255), 0.0f, 3.0f);
            d->AddRect(a, b, IM_COL32(255, 255, 255, 255));
        }
        else if(!v.whole)
            d->AddRectFilled(a, b, IM_COL32(0, 0, 0, 150));
    }

    for(int pass = 0; pass < 2; ++pass)
        for(size_t c = 0; c < v.cards.size(); ++c)
        {
            const bool lit = card_lit(v, (int)c);

            if(lit != (pass == 1))
                continue;

            for(size_t i = 0; i < v.cards[c].at.size(); ++i)
            {
                const ImVec4 &r = v.cards[c].at[i];
                const ImVec2 a(o.x + r.x * v.zoom, o.y + r.y * v.zoom), b(a.x + r.z * v.zoom, a.y + r.w * v.zoom);

                if(lit)
                    d->AddRect(ImVec2(a.x - 1, a.y - 1), ImVec2(b.x + 1, b.y + 1), IM_COL32(255, 255, 255, 255), 0.0f, 4.0f);

                d->AddRect(a, b, lit ? k.accent : IM_COL32(255, 255, 255, 130), 0.0f, lit ? 2.0f : 1.0f);
            }
        }

    // where this is on the whole picture, once some of it is out of sight
    if(see_w < full_w - 1 || see_h < full_h - 1)
    {
        const float s = (std::min)(w * 0.25f / full_w, h * 0.25f / full_h);
        const ImVec2 b(to.x - 4, to.y - 4), a(b.x - full_w * s, b.y - full_h * s);
        d->AddRectFilled(ImVec2(a.x - 1, a.y - 1), ImVec2(b.x + 1, b.y + 1), IM_COL32(0, 0, 0, 200));
        d->AddRect(ImVec2(a.x - 1, a.y - 1), ImVec2(b.x + 1, b.y + 1), IM_COL32(160, 160, 160, 255));
        d->AddRect(ImVec2(a.x + (std::max)(0.0f, v.px) * s, a.y + (std::max)(0.0f, v.py) * s),
                   ImVec2(a.x + (std::min)(full_w, v.px + see_w) * s, a.y + (std::min)(full_h, v.py + see_h) * s), IM_COL32(255, 255, 255, 255));
    }

    d->PopClipRect();
    d->AddRect(at, to, k.line);
}

void combo_list(View &v, float h)
{
    if(!ImGui::BeginChild("list", ImVec2(0, h), ImGuiChildFlags_Borders))
    {
        ImGui::EndChild();
        return;
    }

    const float row = (std::max)(ImGui::GetTextLineHeight(), 20 * zcui::scale()) + 2;

    for(size_t r = 0; r < v.g.chains.size(); ++r)
        for(size_t i = 0; i < v.g.chains[r].size(); ++i)
        {
            const int c = v.g.chains[r][i];
            const ImVec2 at = ImGui::GetCursorScreenPos();
            ImGui::PushID(c);

            if(ImGui::Selectable("##card", card_lit(v, c), ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0, row)))
            {
                go_to(v, c);

                if(ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter))
                {
                    v.want_card = c;
                    v.want_trigger = -1;
                }
            }

            if(ImGui::IsItemHovered())
            {
                v.hover_card = c;

                if(ImGui::IsMouseReleased(ImGuiMouseButton_Right))
                {
                    v.menu_card = c;
                    v.menu_trigger = v.menu_hub = -1;
                    v.open_menu = true;
                }
            }

            ImDrawList *d = ImGui::GetWindowDrawList();
            const float in = i ? row * 0.8f : 0;    // (what others change into hangs under them)

            if(v.icon_tex && c < ICON_COLS * ICON_COLS)
            {
                const float ix = (float)(c % ICON_COLS) / ICON_COLS, iy = (float)(c / ICON_COLS) / ICON_COLS, s = 1.0f / ICON_COLS;
                d->AddImage(v.icon_tex->GetTexRef(), ImVec2(at.x + in + 2, at.y + 1), ImVec2(at.x + in + row, at.y + row - 1), ImVec2(ix, iy), ImVec2(ix + s, iy + s));
            }

            put_text(d, ImGui::GetFontSize(), at.x + in + row + 6, at.y + (row - ImGui::GetFontSize()) / 2, ImGui::GetColorU32(ImGuiCol_Text), v.cards[c].title, 0);
            ImGui::PopID();
        }

    ImGui::EndChild();
}

int trigger_at(const CardBox &box, float y)
{
    for(size_t t = box.triggers.size(); t-- > 0;)
        if(y >= box.triggers[t].first - (t ? 8 : 0) && y < box.triggers[t].second + 4)
            return (int)t;

    return -1;
}

void diagram(View &v)
{
    const ImGuiIO &io = ImGui::GetIO();
    const float f = (std::max)(8.0f, floorf(ImGui::GetFontSize() * v.size + 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    const bool shown = ImGui::BeginChild("diagram", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoMove);
    ImGui::PopStyleVar();

    if(!shown)
    {
        ImGui::EndChild();
        return;
    }

    if(v.l.f != f)
        lay_out(v, f, v.l);

    const ImVec2 room = ImGui::GetContentRegionAvail();

    if(v.g.cards.empty())
    {
        const ImVec2 s = ImGui::CalcTextSize(v.nothing.c_str());
        ImGui::SetCursorPos(ImVec2((std::max)(0.0f, (room.x - s.x) / 2), (std::max)(0.0f, (room.y - s.y) / 2)));
        ImGui::TextUnformatted(v.nothing.c_str());
        ImGui::EndChild();
        return;
    }

    if(v.go >= 0)
    {
        const CardBox &box = v.l.cards[v.go];
        ImGui::SetScrollX((std::max)(0.0f, box.x - (std::max)(f, (room.x - box.w) / 2)));
        ImGui::SetScrollY((std::max)(0.0f, box.y - 2 * f));

        // and on the picture, if it's out of sight there
        if(!v.cards[v.go].at.empty() && v.zoom > 0)
        {
            const ImVec4 &r = v.cards[v.go].at[0];
            const float w = 256 * zcui::scale() / v.zoom, h = 176 * zcui::scale() / v.zoom;

            if(r.x < v.px || r.y < v.py || r.x + r.z > v.px + w || r.y + r.w > v.py + h)
            {
                v.px = r.x + r.z / 2 - w / 2;
                v.py = r.y + r.w / 2 - h / 2;
            }
        }

        v.go = -1;
    }

    ImGui::InvisibleButton("canvas", ImVec2((std::max)(v.l.w, room.x), (std::max)(v.l.h, room.y)), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const ImVec2 at = ImGui::GetItemRectMin();
    const bool still = io.MouseDragMaxDistanceSqr[0] < io.MouseDragThreshold * io.MouseDragThreshold;

    if(ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
    {
        ImGui::SetScrollX(ImGui::GetScrollX() - io.MouseDelta.x);
        ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseDelta.y);
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    }

    if(ImGui::IsItemHovered())
    {
        const float x = io.MousePos.x - at.x, y = io.MousePos.y - at.y;
        int trigger = -1;
        bool note = false;

        for(size_t c = 0; c < v.l.cards.size(); ++c)
            if(inside(ImVec4(v.l.cards[c].x, v.l.cards[c].y, v.l.cards[c].w, v.l.cards[c].h), x, y))
            {
                v.hover_card = (int)c;
                trigger = trigger_at(v.l.cards[c], y - v.l.cards[c].y);
            }

        for(size_t h = 0; h < v.l.hubs.size(); ++h)
            if(inside(ImVec4(v.l.hubs[h].x, v.l.hubs[h].y, v.l.hubs[h].w, v.l.hubs[h].h), x, y))
            {
                v.hover_hub = (int)h;
                note = v.l.hubs[h].note_y > 0 && y >= v.l.hubs[h].y + v.l.hubs[h].note_y;
            }

        if(v.hover_card >= 0 || note)
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

        if(ImGui::IsMouseReleased(ImGuiMouseButton_Left) && still)
        {
            if(v.hover_card >= 0)
            {
                v.marked = v.want_card = v.hover_card;
                v.want_trigger = trigger;
            }
            else if(note)
            {
                char b[24];
                snprintf(b, sizeof(b), "%d %d", v.g.hubs[v.hover_hub].kind, v.g.hubs[v.hover_hub].ids[0]);
                v.find_name = b;
                v.want_whole = 1;
            }
            else
                v.marked = -1;
        }

        if(ImGui::IsMouseReleased(ImGuiMouseButton_Right))
        {
            v.menu_card = v.hover_card;
            v.menu_trigger = trigger;
            v.menu_hub = v.hover_hub;
            v.open_menu = true;
        }

        if(io.KeyCtrl && io.MouseWheel != 0)
            v.size = (std::min)((std::max)(v.size * (io.MouseWheel > 0 ? 1.1f : 1 / 1.1f), 0.5f), 2.0f);
    }

    const ImVec2 lo = ImGui::GetWindowPos(), sz = ImGui::GetWindowSize();
    put_diagram(ImGui::GetWindowDrawList(), v, v.l, at, ImVec4(lo.x, lo.y, lo.x + sz.x, lo.y + sz.y), false);
    ImGui::EndChild();
}

void menu(View &v)
{
    if(!ImGui::BeginPopup("menu"))
        return;

    if(v.menu_card >= 0 && v.menu_card < (int)v.g.cards.size())
    {
        const int combo = v.g.cards[v.menu_card].combo;

        if(ImGui::MenuItem("Edit combo"))
        {
            v.want_card = v.menu_card;
            v.want_trigger = -1;
        }

        if(v.menu_trigger >= 0)
        {
            if(ImGui::MenuItem("Edit trigger"))
            {
                v.want_card = v.menu_card;
                v.want_trigger = v.menu_trigger;
            }

            const Q30Combo *x = zq255.combos[combo];

            if(ImGui::MenuItem("Copy trigger", NULL, false, x && v.menu_trigger < (int)x->triggers.size()))
                ImGui::SetClipboardText(zq_trigger_copy(x->triggers[v.menu_trigger]).c_str());
        }

        if(ImGui::MenuItem("Draw with this combo"))
            v.want_draw = v.menu_card;

        ImGui::Separator();
    }

    if(v.menu_hub >= 0 && ImGui::MenuItem("Show only what links here"))
        v.only = v.menu_hub;

    if(ImGui::MenuItem("Show everything", NULL, false, v.only >= 0))
        v.only = -1;

    ImGui::Separator();

    if(ImGui::MenuItem("Save as PNG...", NULL, false, !v.g.cards.empty()))
        v.want_png = true;

    ImGui::EndPopup();
}

// All of the diagram with its legend, as a file.
void save_picture(View &v)
{
    Layout l;
    float f = 16;
    int w, h;

    for(;;)
    {
        lay_out(v, f, l);
        w = (int)(std::max)(l.w, legend_width(f) + 2 * f);
        h = (int)(l.h + legend_height(f) + f);

        if((double)w * h < 6e7 || f <= 6)
            break;

        f -= 2;
    }

    ImDrawList d(ImGui::GetDrawListSharedData());
    d._ResetForNewFrame();
    d.PushClipRect(ImVec2(0, 0), ImVec2((float)w, (float)h));
    d.PushTexture(ImGui::GetIO().Fonts->TexRef);
    const int only = v.only;
    put_diagram(&d, v, l, ImVec2(0, 0), ImVec4(0, 0, (float)w, (float)h), true);
    v.only = only;
    put_legend(&d, f, ImVec2(f, l.h));
    d.PopTexture();
    d.PopClipRect();
    std::vector<unsigned> px;
    zq_draw_list_picture(d, w, h, look_now().back, px);
    v.png_why.clear();
    zq_save_png(v.png, w, h, px, v.png_why);
    v.png.clear();
    v.png_done = true;
}

void layer(void *)
{
    View &v = g_v;

    if(!v.open)
        return;

    send_texture(v.pic_tex, v.pic, v.pic_new, PIC_W, PIC_H);
    send_texture(v.icon_tex, v.icons, v.icons_new, ICONS, ICONS);

    if(!v.png.empty())
        save_picture(v);

    const float sc = zcui::scale(), w = 1180 * sc, h = 760 * sc;
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

    if(v.busy)
        flags |= ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoFocusOnAppearing;

    if(v.large)
    {
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        flags |= ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize;
    }
    else
        zq_fit_next_window(w, h);

    if(v.focus && !v.busy)
    {
        ImGui::SetNextWindowFocus();
        v.focus = false;
    }

    std::string title = "Combo Triggers - map ";
    char b[64];
    snprintf(b, sizeof(b), "%d, ", v.map + 1);
    title += b;

    if(v.whole && v.in_region)
        title += "screens " + hex_screen(v.origin) + " to " + hex_screen(v.origin + (v.rows - 1) * 16 + v.cols - 1);
    else
        title += "screen " + hex_screen(v.screen);

    title += v.large ? "###zqtriggers_large" : "###zqtriggers";
    bool stay = true;

    if(ImGui::Begin(title.c_str(), &stay, flags))
    {
        if(!v.large)
            zq_keep_window_inside(w, h);

        v.hover_card = v.hover_hub = v.hover_x = v.hover_y = -1;
        const float f = ImGui::GetFontSize(), bottom = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;

        if(!v.large)
        {
            const float lw = 256 * sc;

            if(ImGui::BeginChild("left", ImVec2(lw, -bottom), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
            {
                picture(v, lw, 176 * sc);
                const float under = legend_height(f) + ImGui::GetStyle().ItemSpacing.y;
                combo_list(v, (std::max)(3 * f, ImGui::GetContentRegionAvail().y - under));
                put_legend(ImGui::GetWindowDrawList(), f, ImGui::GetCursorScreenPos());
            }

            ImGui::EndChild();
            ImGui::SameLine();
        }

        if(ImGui::BeginChild("right", ImVec2(0, -bottom)))
        {
            if(v.only >= 0)
            {
                ImGui::AlignTextToFramePadding();
                ImGui::Text("Only what links to %s", v.g.hubs[v.only].name().c_str());
                ImGui::SameLine();

                if(ImGui::Button("Show everything"))
                    v.only = -1;
            }

            const ImVec2 lo = ImGui::GetCursorScreenPos(), room = ImGui::GetContentRegionAvail();
            diagram(v);

            if(v.large && room.x > legend_width(f) * 2 && room.y > legend_height(f) * 2)
            {
                // (over the diagram, in the corner)
                const Look k = look_now();
                const float bar = ImGui::GetStyle().ScrollbarSize + f * 0.5f;
                const ImVec2 to(lo.x + room.x - bar, lo.y + room.y - bar), from(to.x - legend_width(f), to.y - legend_height(f) - f * 0.6f);
                ImDrawList *d = ImGui::GetForegroundDrawList();

                if(!v.busy)
                {
                    d->AddRectFilled(from, to, k.back, f * 0.4f);
                    d->AddRect(from, to, k.line, f * 0.4f);
                    put_legend(d, f, ImVec2(from.x + f * 0.6f, from.y + f * 0.6f));
                }
            }
        }

        ImGui::EndChild();

        if(v.open_menu)
            ImGui::OpenPopup("menu");

        v.open_menu = false;
        menu(v);

        if(v.in_region)
        {
            bool whole = v.whole;

            if(ImGui::Checkbox("Whole region", &whole))
                v.want_whole = whole ? 1 : 0;

            ImGui::SameLine();
        }

        ImGui::Checkbox("Diagram only", &v.large);
        ImGui::SameLine();
        ImGui::BeginDisabled(v.g.cards.empty());

        if(ImGui::Button("Save as PNG..."))
            v.want_png = true;

        ImGui::EndDisabled();
        ImGui::SameLine();

        if(ImGui::Button("Close") || (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape) &&
                                      !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)))
            v.close = true;

        ImGui::SameLine();
        ImGui::TextDisabled("Click a combo to edit it. Drag or use the wheel to look around, Ctrl+wheel to zoom.");
        v.was_card = v.hover_card;
        v.was_hub = v.hover_hub;
        v.was_x = v.hover_x;
        v.was_y = v.hover_y;
    }

    ImGui::End();

    if(!stay)
        v.close = true;
}

void set_busy(bool on)
{
    zcui::Lock lock;
    g_v.busy = on;
    g_v.focus = !on;
}

int on_combo_triggers()
{
    if(!zcui::available())
        return D_O_K;

    {
        zcui::Lock lock;

        if(g_v.open)
            return D_O_K;

        ImTextureData *pic = g_v.pic_tex, *icon = g_v.icon_tex;
        g_v = View();
        g_v.pic_tex = pic;
        g_v.icon_tex = icon;
        g_v.map = Map.getCurrMap();
        g_v.screen = Map.getCurrScr();
        g_v.whole = get_config_int("zquest", "combo_triggers_whole_region", 1) != 0;
        g_v.focus = true;
    }

    build();
    {
        zcui::Lock lock;
        g_v.open = true;
    }

    const int id = zcui::add_layer(layer, NULL, 560);
    zcui::begin_session();

    for(bool done = false; !done && zcui::available();)
    {
        zcui::wait_frame(100);
        int combo = -1, cset = 0, trigger = -1, screen, whole;
        bool png, draw = false;
        {
            zcui::Lock lock;
            View &v = g_v;
            const int c = v.want_card >= 0 ? v.want_card : v.want_draw;
            done = v.close;
            screen = v.want_screen;
            whole = v.want_whole;
            png = v.want_png;
            draw = v.want_card < 0 && v.want_draw >= 0;
            trigger = v.want_trigger;

            if(c >= 0 && c < (int)v.cards.size())
            {
                combo = v.g.cards[c].combo;
                cset = v.cards[c].cset;
            }

            v.want_card = v.want_draw = v.want_screen = v.want_whole = -1;
            v.want_png = false;
        }

        if(done)
            break;

        if(combo >= 0 && draw)
            zq_draw_with_combo(combo, cset);
        else if(combo >= 0)
        {
            set_busy(true);
            reset_combo_animations();
            reset_combo_animations2();
            zq_edit_combo_triggers(combo, cset, trigger);
            setup_combo_animations();
            setup_combo_animations2();
            build();
            set_busy(false);
        }

        if(screen >= 0 || whole >= 0)
        {
            {
                zcui::Lock lock;

                if(screen >= 0)
                    g_v.screen = screen;

                if(whole >= 0)
                    g_v.whole = whole != 0;

                g_v.marked = g_v.only = -1;
            }

            if(whole >= 0)
                set_config_int("zquest", "combo_triggers_whole_region", whole);

            build();
        }

        if(png)
        {
            set_busy(true);

            if(getname("Save Combo Triggers (.png)", "png", NULL, datapath, false))
            {
                const std::string path = temppath;
                {
                    zcui::Lock lock;
                    g_v.png = path;
                    g_v.png_done = false;
                }

                std::string why;

                for(bool ready = false; !ready && zcui::available();)
                {
                    zcui::wait_frame(100);
                    zcui::Lock lock;
                    ready = g_v.png_done;
                    why = g_v.png_why;
                }

                if(!why.empty())
                    zq_tell("Combo Triggers", why);
            }

            set_busy(false);
        }
    }

    zcui::end_session();
    zcui::remove_layer(id);
    {
        zcui::Lock lock;
        g_v.open = false;
        g_v.pic.clear();
        g_v.icons.clear();
    }
    refresh(rALL);
    return D_O_K;
}

void add_actions()
{
    zq_ui_add_action("@combo_triggers", on_combo_triggers, 0x255);
}

zq_ui_registrar g_add(add_actions);

} // namespace

// Screen > 2.55/3.0 Combo Triggers in today's own menus (zquest.cpp)
int zq_combo_triggers()
{
    return on_combo_triggers();
}

// -qst-triggers-test (zquest.cpp): every trigger of the quest in words and to the clipboard's text and back, and the
// diagram of every screen and region, as text. How many triggers came back different.
int zq_triggers_test(FILE *out)
{
    int combos = 0, triggers = 0, warned = 0, bad = 0, graphs = 0, cards = 0, hubs = 0;

    for(int id = 0; id < MAXCOMBOS; ++id)
    {
        const Q30Combo *x = zq255.combos[id];

        if(!x || x->triggers.empty())
            continue;

        ++combos;

        for(size_t t = 0; t < x->triggers.size(); ++t)
        {
            const std::string text = zq_trigger_copy(x->triggers[t]);
            Q30Trigger back;
            std::string why;
            ++triggers;

            if(!zq_trigger_paste(text, back, why) || zq_trigger_copy(back) != text)
            {
                ++bad;
                fprintf(out, "DIFFERENT %s\n%s\n", why.c_str(), zq_trigger_copy(back).c_str());
            }

            std::vector<std::string> w;
            zq_trigger_warnings(*x, x->triggers[t], w);
            warned += !w.empty();
            fprintf(out, "== combo %d trigger %d: %s\n%s\n", id, (int)t, text.c_str(), zq_trigger_summary(*x, x->triggers[t], id).c_str());

            for(size_t i = 0; i < w.size(); ++i)
                fprintf(out, "warning: %s\n", w[i].c_str());
        }
    }

    for(int m = 0; m < map_count; ++m)
        for(int s = 0; s < 128; ++s)
        {
            if(!(TheMaps[m * MAPSCRS + s].valid & mVALID))
                continue;

            std::vector<ZqGraphScreen> screens;
            zq_trigger_screens(m, s, screens);

            if(screens.empty() || screens[0].screen != s)
                continue;       // (a region once)

            ZqTriggerGraph g;
            zq_trigger_graph(screens, -1, g);

            if(g.cards.empty())
                continue;

            ++graphs;
            cards += (int)g.cards.size();
            hubs += (int)g.hubs.size();
            fprintf(out, "== map %d screen 0x%02X (%d screens)\n%s\n", m + 1, s, (int)screens.size(), zq_trigger_graph_text(g).c_str());
        }

    fprintf(out, "triggers: %d on %d combos, %d with warnings, %d came back different\ndiagrams: %d, cards %d, hubs %d\n", triggers, combos, warned,
            bad, graphs, cards, hubs);
    return bad;
}
