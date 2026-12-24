// The string editor of 2.55 and 3.0 quests, after 3.0's (zq/dialog/string_editor.cpp and stringcontrolcode.cpp): the whole
// text with its codes by name, a window that puts a code in or changes the one at the cursor, and the settings 2.53's
// string editor has no place for. 2.53 quests keep 2.53's (zq_strings.cpp, which opens this one).
//
// Written for the port (behavior from upstream ZQuest Classic, GPL; no jwin or Allegro code). 2.53's drawing makes the
// preview, on the game thread.

#include "precompiled.h" //always first

#include <allegro.h>

#include <algorithm>
#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "zdefs.h"
#include "tiles.h"
#include "sfx.h"
#include "zcport/ui.h"
#include "q255.h"
#include "q255_text.h"
#include "zq_compile.h"
#include "zq_imgui_fit.h"
#include "zq_inst_vars.h"
#include "zq_q255_store.h"
#include "zq_string_codes.h"
#include "zq_string_editor.h"

#include <imgui.h>

extern bool saved;
extern int CSet;
extern miscQdata misc;
extern zinitdata zinit;
extern MsgStr *MsgStrings;
extern int msg_strings_size;
extern word msg_count;
extern int q255_header_version[3];
void get_palette(PALETTE p);
int select_tile(int &tile, int &flip, int type, int &cs, bool edit_cs, int exnow, bool always_use_flip);
void frame2x2(BITMAP *dest, miscQdata *misc, int x, int y, int tile, int cset, int w, int h, int flip, bool overlay, bool trans);
int msg_at_pos(int pos);
const char *msgfontlist(int index, int *list_size);
FONT *zq_subscr_view_font(int id);                              // zq_subscr_layout.cpp
const char *q30_font_name(int id);                              // q30_fonts.cpp
// zqw_basic.cpp
bool zq255_string_text(int i, std::string &text, size_t &longest);
bool zq255_string_text_fits(const std::string &text, std::string &raw, std::string &why);
bool zq255_string_text_set(int i, const std::string &text, std::string &why);
bool zq255_string_extras(int i, bool edited, std::map<std::string, TapeField> &out);
bool zq255_string_extras_set(int i, const std::map<std::string, TapeField> &now, std::string &why);
bool zq255_string_frame_counts();

namespace
{

enum { FLAG_FULLTILE = 0x10, FLAG_TRANS_BG = 0x20, FLAG_TRANS_FG = 0x40, FLAG_NOFREEZE = 0x80 };    // 3.0's, past 2.53's
enum { PV_W = 544, PV_H = 544 };                                // the most the preview's picture holds
enum { PICK_NONE, PICK_FRAME, PICK_PORTRAIT, PICK_CODE };       // what ZQuest's tile page is asked for

const char *const shadow_names[] =
{
    "None", "Shadow", "Shadow (U)", "Shadow (O)", "Shadow (+)", "Shadow (X)", "Shadowed", "Shadowed (U)", "Shadowed (O)",
    "Shadowed (+)", "Shadowed (X)"
};

struct CodeWindow
{
    bool open, busy;
    int which;                              // in zq_string_codes
    std::map<int, std::vector<std::string> > args;      // by code, so going back to one brings them back
    size_t at, length;                      // the code it changes (length 0: a new one, there)
    char find[48];

    CodeWindow() : open(false), busy(false), which(0), at(0), length(0) { find[0] = 0; }
};

struct Editor
{
    bool open, close, accept, focus, busy;
    bool keys_busy;                         // (zq_modal_escape's)
    int index, gen;
    bool is_new, can_link, link;
    std::string text;                       // as shown (UTF-8)
    std::string typed;                      // what the text field had in the last frame it was typed in
    size_t longest;
    MsgStr m;                               // everything 2.53's string holds, but its text
    std::map<std::string, TapeField> x;     // and the rest
    bool frame_counts;                      // the size is shown with the frame's 16 pixels
    int cursor, sel_from, sel_to;           // in the text
    int put_cursor;                         // where it goes next (-1: nowhere)
    CodeWindow code;
    std::string error;
    int pick, pick_arg;                     // PICK_...
    unsigned changed;                       // counts what the preview shows
    std::vector<unsigned int> px;
    bool px_dirty;
    int px_w, px_h;
    ImTextureData *tex;

    Editor() : tex(NULL) { reset(); }

    void reset()
    {
        open = close = accept = focus = busy = keys_busy = is_new = can_link = link = px_dirty = false;
        index = cursor = sel_from = sel_to = pick = pick_arg = px_w = px_h = 0;
        put_cursor = -1;
        gen = 0x255;
        longest = 8192;
        frame_counts = false;
        changed = 1;
        text.clear();
        typed.clear();
        x.clear();
        error.clear();
        code = CodeWindow();
        memset((void *)&m, 0, sizeof(m));
    }
};

Editor g_e;
char g_hero[9] = "Link";                    // the name the preview shows, kept while ZQuest runs
int g_sorted_fonts = -1;                    // the font list by name (-1: the setting wasn't read yet)

int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

// ---- a message's bytes and the UTF-8 that Dear ImGui shows ------------------------------

std::string to_utf8(const std::string &s)
{
    std::string o;

    for(size_t i = 0; i < s.size(); ++i)
    {
        const byte c = (byte)s[i];

        if(c < 0x80)
            o += (char)c;
        else
        {
            o += (char)(0xC0 | (c >> 6));
            o += (char)(0x80 | (c & 0x3F));
        }
    }

    return o;
}

// bad: how many characters a message has no place for (left out).
std::string from_utf8(const std::string &s, int *bad)
{
    std::string o;
    int n = 0;

    for(size_t i = 0; i < s.size(); ++i)
    {
        const byte c = (byte)s[i];

        if(c < 0x80)
        {
            if(c >= 32 || c == '\n')
                o += (char)c;
        }
        else if((c == 0xC2 || c == 0xC3) && i + 1 < s.size())
            o += (char)(((c & 3) << 6) | ((byte)s[++i] & 0x3F));
        else if(c >= 0xC0)
        {
            ++n;

            while(i + 1 < s.size() && ((byte)s[i + 1] & 0xC0) == 0x80)
                ++i;
        }
    }

    if(bad)
        *bad = n;

    return o;
}

// ---- the preview (game thread) -----------------------------------------------------------

struct Glyph
{
    char c;
    FONT *f;
    int x, color, shadow, shadow_color;
};

struct Look
{
    std::string text;
    MsgStr m;
    int margin[4];                          // top, bottom, left, right
    int shadow, shadow_color;
    std::string hero;                       // what the code Name shows
};

int width_of(const Glyph &g)
{
    const char s[2] = { g.c, 0 };
    return text_length(g.f, s);
}

int colour_at(int cset) { return (cset & 15) << 4; }

void draw_char(BITMAP *b, const Glyph &g, int x, int y)
{
    static const signed char around[8][2] = { { 1, 1 }, { 0, 1 }, { 1, 0 }, { -1, 0 }, { 0, -1 }, { -1, -1 }, { 1, -1 }, { -1, 1 } };
    // which of those each kind of shadow has: plain, (U), (O), (+), (X)
    static const byte kinds[5] = { 0x01, 0x8B, 0xFF, 0x1E, 0xE1 };

    if(g.shadow > 0 && g.shadow <= 10)
        for(int k = 0; k < 8; ++k)
            if(kinds[(g.shadow - 1) % 5] & (1 << k))
                textprintf_ex(b, g.f, x + around[k][0], y + around[k][1], g.shadow_color, -1, "%c", g.c);

    if(g.shadow < 1 || g.shadow > 5)        // ("Shadow" kinds are the shadow alone)
        textprintf_ex(b, g.f, x, y, g.color, -1, "%c", g.c);
}

int arg_of(const Q255TextCode &c, size_t i)
{
    return i < c.args.size() ? atoi(c.args[i].c_str()) : 0;
}

void draw_message(BITMAP *b, const Look &k, int box_w, int box_h)
{
    if(k.m.tile)
    {
        if(k.m.stringflags & FLAG_FULLTILE)
        {
            for(int y = 0; y < box_h; y += 16)
                for(int x = 0; x < box_w; x += 16)
                    overtile16(b, k.m.tile + x / 16 + y / 16 * TILES_PER_ROW, x, y, k.m.cset & 15, 0);
        }
        else
            frame2x2(b, &misc, 0, 0, k.m.tile, k.m.cset, box_w / 8, box_h / 8, 0, false, false);
    }

    std::vector<Q255TextCode> codes;
    q255_text_codes(k.text, codes);
    const int width = (std::max)(8, box_w - k.margin[2] - k.margin[3]);
    int y = k.margin[0], color = misc.colors.msgtext, shadow = k.shadow, shadow_color = k.shadow_color, x = 0;
    FONT *f = zq_subscr_view_font(k.m.font);
    int line_h = text_height(f);
    std::vector<Glyph> line, word;
    size_t next = 0;
    std::string pending;                    // (what stands in for a code's own text)

    struct Lines
    {
        static void end(BITMAP *b, const Look &k, std::vector<Glyph> &line, int &x, int &y, int &line_h, int width)
        {
            const int used = line.empty() ? 0 : x;
            const int left = k.margin[2] + ((k.m.stringflags & STRINGFLAG_CENTER) ? (width - used) / 2 : (k.m.stringflags & STRINGFLAG_RIGHT) ? width - used : 0);

            for(size_t i = 0; i < line.size(); ++i)
                draw_char(b, line[i], left + line[i].x, y);

            line.clear();
            y += line_h + k.m.vspace;
            x = 0;
        }

        static void put(BITMAP *b, const Look &k, std::vector<Glyph> &line, std::vector<Glyph> &word, int &x, int &y, int &line_h, int width)
        {
            int w = 0;

            for(size_t i = 0; i < word.size(); ++i)
                w += width_of(word[i]) + k.m.hspace;

            if(x + w > width && x > 0)
                end(b, k, line, x, y, line_h, width);

            for(size_t i = 0; i < word.size(); ++i)
            {
                const int cw = width_of(word[i]) + k.m.hspace;

                if(x + cw > width && x > 0)
                    end(b, k, line, x, y, line_h, width);

                if(word[i].c == ' ' && x == 0 && y > k.margin[0] && word.size() == 1)
                    continue;               // (no space at the start of a wrapped line)

                word[i].x = x;
                line.push_back(word[i]);
                x += cw;
            }

            word.clear();
        }
    };

    for(size_t i = 0; i <= k.text.size() && y < box_h; )
    {
        if(next < codes.size() && i == codes[next].start)
        {
            const Q255TextCode &c = codes[next++];

            if(c.valid)
            {
                Lines::put(b, k, line, word, x, y, line_h, width);
                i += c.length;

                switch(c.code)
                {
                case 1: color = colour_at(arg_of(c, 0) & 15) + (arg_of(c, 1) & 15); break;
                case 26: shadow_color = colour_at(arg_of(c, 0) & 15) + (arg_of(c, 1) & 15); break;
                case 27: shadow = clampi(arg_of(c, 0), 0, 10); break;
                case 135:
                    f = zq_subscr_view_font(arg_of(c, 0));
                    line_h = (std::max)(line_h, (int)text_height(f));
                    break;
                case 22: case 151: case 152:
                {
                    const char *const s = c.code == 22 ? k.hero.c_str() : "0";

                    for(const char *p = s; *p; ++p)
                    {
                        const Glyph g = { *p, f, 0, color, shadow, shadow_color };
                        word.push_back(g);
                    }

                    break;
                }
                case 28:
                {
                    const int w = arg_of(c, 2), h = arg_of(c, 3);

                    if(x + w > width && x > 0)
                        Lines::end(b, k, line, x, y, line_h, width);

                    if(arg_of(c, 0) > 0 && arg_of(c, 0) < NEWMAXTILES - 400)
                        for(int ty = 0; ty < h && ty < 160; ty += 16)
                            for(int tx = 0; tx < w && tx < 320; tx += 16)
                                overtile16(b, arg_of(c, 0) + tx / 16 + ty / 16 * TILES_PER_ROW, k.margin[2] + x + tx, y + ty, arg_of(c, 1) & 15, arg_of(c, 4) & 3);

                    x += w + k.m.hspace;
                    line_h = (std::max)(line_h, h);
                    break;
                }
                case 25:
                    Lines::end(b, k, line, x, y, line_h, width);
                    line_h = text_height(f);
                    break;
                }

                continue;
            }
        }

        if(i == k.text.size())
            break;

        char c = k.text[i++];

        if(c == '\\' && i < k.text.size() && (k.text[i] == '\\' || k.text[i] == '{' || k.text[i] == '}'))
            c = k.text[i++];

        if(c == '\n')
        {
            Lines::put(b, k, line, word, x, y, line_h, width);
            Lines::end(b, k, line, x, y, line_h, width);
            line_h = text_height(f);
            continue;
        }

        const Glyph g = { c, f, 0, color, shadow, shadow_color };

        if(!(k.m.stringflags & STRINGFLAG_WRAP) || c == ' ')
            Lines::put(b, k, line, word, x, y, line_h, width);

        word.push_back(g);

        if(!(k.m.stringflags & STRINGFLAG_WRAP) || c == ' ')
            Lines::put(b, k, line, word, x, y, line_h, width);
    }

    if(y < box_h)
    {
        Lines::put(b, k, line, word, x, y, line_h, width);
        Lines::end(b, k, line, x, y, line_h, width);
    }
}

int extra(const std::map<std::string, TapeField> &x, const char *key, int dflt)
{
    std::map<std::string, TapeField>::const_iterator f = x.find(key);
    return f == x.end() ? dflt : (int)f->second.value;
}

void draw_preview()
{
    Look k;
    {
        zcui::Lock lock;
        k.text = from_utf8(g_e.text, NULL);
        k.m = g_e.m;
        k.hero = from_utf8(g_hero, NULL);
        k.margin[0] = extra(g_e.x, "margin_top", 8);
        k.margin[1] = extra(g_e.x, "margin_bottom", 8);
        k.margin[2] = extra(g_e.x, "margin_left", 8);
        k.margin[3] = extra(g_e.x, "margin_right", 8);
        k.shadow = extra(g_e.x, "shadow_type", 0);
        k.shadow_color = extra(g_e.x, "shadow_color", 0);
    }

    const int w = clampi(k.m.w + 16, 8, PV_W), h = clampi(k.m.h + 16, 8, PV_H);
    BITMAP *b = create_bitmap_ex(8, PV_W, PV_H);

    if(!b)
        return;

    clear_to_color(b, 0);
    draw_message(b, k, w, h);
    PALETTE pal;
    get_palette(pal);
    zcui::Lock lock;
    g_e.px.assign((size_t)PV_W * PV_H, 0xFF000000u);

    for(int y = 0; y < h; ++y)
        for(int x = 0; x < w; ++x)
        {
            const RGB &c = pal[b->line[y][x]];
#ifdef ZC_ENGINE
            const unsigned r = c.r, g = c.g, bl = c.b;
#else
            const unsigned r = (c.r << 2) | (c.r >> 4), g = (c.g << 2) | (c.g >> 4), bl = (c.b << 2) | (c.b >> 4);
#endif
            g_e.px[(size_t)y * PV_W + x] = 0xFF000000u | (bl << 16) | (g << 8) | r;
        }

    g_e.px_w = w;
    g_e.px_h = h;
    g_e.px_dirty = true;
    destroy_bitmap(b);
}

// ---- small fields ----------------------------------------------------------------------

float em(float n)
{
    return ImGui::GetFontSize() * n;
}

void tip(const char *text)
{
    if(text && text[0] && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
    {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(em(30));
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

bool number(const char *label, int &v, int lo, int hi, const char *help = NULL)
{
    int n = v;
    ImGui::SetNextItemWidth(em(7));
    const bool r = ImGui::InputInt(label, &n, 1, 10);
    tip(help);
    n = clampi(n, lo, hi);

    if(!r || n == v)
        return false;

    v = n;
    ++g_e.changed;
    return true;
}

template<class T> void own_number(const char *label, T &field, int lo, int hi, const char *help = NULL)
{
    int v = (int)field;

    if(number(label, v, lo, hi, help))
        field = (T)v;
}

// One of the settings past 2.53's. False when the quest's format has none such.
bool extra_number(const char *label, const char *key, int lo, int hi, const char *help = NULL)
{
    std::map<std::string, TapeField>::iterator f = g_e.x.find(key);

    if(f == g_e.x.end())
        return false;

    int v = (int)f->second.value;

    if(number(label, v, lo, hi, help))
        f->second.value = v;

    return true;
}

void extra_list(const char *label, const char *key, int list, int lo, int hi, const char *help = NULL)
{
    std::map<std::string, TapeField>::iterator f = g_e.x.find(key);

    if(f == g_e.x.end())
        return;

    // (a sprite's 65535 is "none")
    const bool none = list == ZQN_SPRITE;
    int v = none && f->second.value == 0xFFFF ? -1 : (int)f->second.value;

    if(zq_named_field(label, list, v, none ? -1 : lo, none ? 0xFFFE : hi, em(20)))
        f->second.value = none && v < 0 ? 0xFFFF : v;

    tip(help);
}

void flag(const char *label, int bit, const char *help)
{
    bool on = (g_e.m.stringflags & bit) != 0;

    if(ImGui::Checkbox(label, &on))
    {
        g_e.m.stringflags = (byte)(on ? g_e.m.stringflags | bit : g_e.m.stringflags & ~bit);
        ++g_e.changed;
    }

    tip(help);
}

enum { FONTS = 101 };                       // 2.55's and 3.0's

const char *font_name(int id)
{
    if(id >= 0 && id < font_max)
        return msgfontlist(id, NULL);

    const char *const s = q30_font_name(id);
    return s ? s : "Font";
}

bool font_list(const char *label, int &v)
{
    static std::vector<int> by_name;

    if(by_name.empty())
    {
        for(int k = 0; k < FONTS; ++k)
            by_name.push_back(k);

        std::stable_sort(by_name.begin(), by_name.end(), [](int a, int b) { return strcmp(font_name(a), font_name(b)) < 0; });
    }

    char now[64];
    snprintf(now, sizeof(now), "%s (%03d)", font_name(v), v);
    ImGui::SetNextItemWidth(em(20));

    if(!ImGui::BeginCombo(label, now, ImGuiComboFlags_HeightLarge))
        return false;

    const int was = v;

    for(int row = 0; row < FONTS; ++row)
    {
        const int k = g_sorted_fonts > 0 ? by_name[row] : row;
        char l[64];
        snprintf(l, sizeof(l), "%s (%03d)", font_name(k), k);

        if(ImGui::Selectable(l, k == was))
            v = k;

        if(k == was && ImGui::IsWindowAppearing())
            ImGui::SetScrollHereY();
    }

    ImGui::EndCombo();
    return v != was;
}

bool choice(const char *label, int &v, const char *const *names, int count, float w = 14)
{
    char l[80];
    snprintf(l, sizeof(l), "%s", v >= 0 && v < count && names[v] ? names[v] : std::to_string(v).c_str());
    ImGui::SetNextItemWidth(em(w));

    if(!ImGui::BeginCombo(label, l, ImGuiComboFlags_HeightLarge))
        return false;

    const int was = v;

    for(int k = 0; k < count; ++k)
        if(names[k])
        {
            snprintf(l, sizeof(l), "%s##%d", names[k], k);

            if(ImGui::Selectable(l, k == was))
                v = k;
        }

    ImGui::EndCombo();
    return v != was;
}

// ---- the code window (3.0's Insert SCC) --------------------------------------------------

const char *const effects[] = { "None", "Zap", "Wave", NULL, "Mosaic", "Opening Wipe" };
const char *const refreshes[] = { "Screen", "DMap", "Level", "Never", "Region" };
const char *const states[] =
{
    "Door Up", "Door Down", "Door Left", "Door Right", "Item", "Special Item", "Some Enemies Never Return", "Temporary No Return", "Lock Blocks",
    "Boss Lock Blocks", "Chests", "Locked Chests", "Boss Locked Chests", "Secrets", "Visited", "Light Beams", "All Enemies Don't Return"
};
const char *const level_items[] = { "McGuffin", "Map", "Compass", "Boss Killed", "Boss Key", "Custom 01", "Custom 02", "Custom 03" };

// What a code has at first (3.0's; 0 for the rest).
std::vector<std::string> first_args(const ZqStringCode &c)
{
    const int n = zq_string_code_args(c);
    std::vector<std::string> a((size_t)n, "0");
    const Editor &e = g_e;

    switch(c.code)
    {
    case 1:
        a[0] = std::to_string(misc.colors.msgtext >> 4);
        a[1] = std::to_string(misc.colors.msgtext & 15);
        break;
    case 2: a[0] = std::to_string((int)zinit.msg_speed); break;
    case 4: a[0] = "2"; break;
    case 26:
        a[0] = std::to_string(extra(e.x, "shadow_color", 0) >> 4);
        a[1] = std::to_string(extra(e.x, "shadow_color", 0) & 15);
        break;
    case 27: a[0] = std::to_string(extra(e.x, "shadow_type", 0)); break;
    case 28: case 128: a[2] = a[3] = "16"; break;
    case 135: a[0] = std::to_string((int)e.m.font); break;
    case 137: case 155: case 156: case 157: case 158: a[0] = "1"; break;
    case 143: case 144: case 149: case 150: a[0] = "-1"; break;
    case 24:
    {
        static const char *const from[6] = { "portrait_tile", "portrait_cset", "portrait_x", "portrait_y", "portrait_tw", "portrait_th" };

        for(int q = 0; q < 6; ++q)
            a[q] = std::to_string(extra(e.x, from[q], 0));

        break;
    }
    }

    return a;
}

std::string arg_name(const ZqStringCode &c, int q)
{
    std::string s = c.args;
    size_t at = 0;

    while(q-- > 0 && (at = s.find(", ", at)) != std::string::npos)
        at += 2;

    if(at == std::string::npos)
        return "";

    const size_t end = s.find(", ", at);
    s = s.substr(at, end == std::string::npos ? end : end - at);

    if(s == "cset")
        return "CSet";

    if(!s.empty())
        s[0] = (char)toupper((unsigned char)s[0]);

    return s;
}

void number_arg(const std::string &label, std::string &s, int lo, int hi, bool hex = false)
{
    int v = atoi(s.c_str());
    ImGui::SetNextItemWidth(em(8));

    if(hex)
    {
        const int one = 1, row = 16;

        if(ImGui::InputScalar((label + " (hex)").c_str(), ImGuiDataType_S32, &v, &one, &row, "%02X", ImGuiInputTextFlags_CharsHexadecimal))
            s = std::to_string(clampi(v, lo, hi));
    }
    else if(ImGui::InputInt(label.c_str(), &v, 1, 10))
        s = std::to_string(clampi(v, lo, hi));
}

void code_arg(const ZqStringCode &c, int q, std::vector<std::string> &args)
{
    std::string &s = args[q];
    const std::string l = arg_name(c, q);
    int v = atoi(s.c_str());
    ImGui::PushID(q);

    switch(c.arg[q])
    {
    case scaCSET: case scaCOLOR: number_arg(l, s, 0, 15); break;
    case scaSPEED: number_arg(l, s, 0, 255); break;
    case scaFONT: if(font_list(l.c_str(), v)) s = std::to_string(v); break;
    case scaSHADOW: if(choice(l.c_str(), v, shadow_names, 11)) s = std::to_string(v); break;
    case scaSTRING: if(zq_named_field(l.c_str(), ZQN_STRING, v, 0, 65535, em(20))) s = std::to_string(v); break;
    case scaITEM: if(zq_named_field(l.c_str(), ZQN_ITEM, v, 0, 65535, em(20))) s = std::to_string(v); break;
    case scaCOUNTER: if(zq_named_field(l.c_str(), ZQN_COUNTER, v, 0, 255, em(20))) s = std::to_string(v); break;
    case scaSFX: if(zq_named_field(l.c_str(), ZQN_SOUND, v, 0, 65535, em(20))) s = std::to_string(v); break;
    case scaMIDI: if(zq_named_field(l.c_str(), ZQN_MIDI, v, 0, 65535, em(20))) s = std::to_string(v); break;
    case scaBOTTLE: if(zq_named_field(l.c_str(), ZQN_BOTTLE, v, 0, 64, em(20))) s = std::to_string(v); break;
    case scaMUSIC:
    {
        bool own = v < 0;

        if(ImGui::Checkbox("The screen's or DMap's own", &own))
            s = own ? "-1" : "0";

        if(!own && zq_named_field(l.c_str(), ZQN_MUSIC, v, 0, 65535, em(20)))
            s = std::to_string(v);

        break;
    }
    case scaREFRESH: if(choice(l.c_str(), v, refreshes, 5)) s = std::to_string(v); break;
    case scaEFFECT: if(choice(l.c_str(), v, effects, 6)) s = std::to_string(v); break;
    case scaSCREENSTATE: if(choice(l.c_str(), v, states, 17, 20)) s = std::to_string(v); break;
    case scaLEVELITEM: if(choice(l.c_str(), v, level_items, 8)) s = std::to_string(v); break;
    case scaSCRIPT: if(zq_script_field(l.c_str(), ZQS_GENERIC, v)) s = std::to_string(v); break;
    case scaPERCENT: number_arg(l, s, 0, 100); break;
    case scaLEVEL: number_arg(l, s, -1, 511); break;
    case scaDMAP: number_arg(l, s, -1, 511); break;
    case scaMAP: number_arg(l, s, 0, 255); break;
    case scaSCREEN: number_arg(l, s, 0, 135, true); break;
    case scaREGISTER: number_arg(l, s, 0, 7); break;
    case scaX: case scaY: number_arg(l, s, -32768, 32767); break;
    case scaTILES: number_arg(l, s, 0, 16); break;
    case scaFLIP: number_arg(l, s, 0, 15); break;
    case scaPIXELS: number_arg(l, s, 0, 512); break;
    case scaPOSITION: number_arg(l, s, 0, 255); break;
    case scaEXSTATE: number_arg(l, s, 0, 31); break;
    case scaLEVELSTATE: number_arg(l, s, 0, 255); break;
    case scaGLOBALSTATE: number_arg(l, s, 0, 255); break;
    case scaCOPYCAT: number_arg(l, s, 0, 255); break;
    case scaTILE:
        number_arg(l, s, 0, NEWMAXTILES - 1);
        ImGui::SameLine();

        if(ImGui::Button("Pick..."))
        {
            g_e.pick = PICK_CODE;
            g_e.pick_arg = q;
        }

        break;
    case scaONOFF:
        if(v == 0 || v == 1)
        {
            bool on = v != 0;

            if(ImGui::Checkbox(l.c_str(), &on))
                s = on ? "1" : "0";

            break;
        }

        number_arg(l, s, -214748, 214748);
        break;
    case scaVALUE:
    {
        // (these can have decimals)
        char b[24];
        snprintf(b, sizeof(b), "%s", s.c_str());
        ImGui::SetNextItemWidth(em(8));

        if(ImGui::InputText(l.c_str(), b, sizeof(b), ImGuiInputTextFlags_CharsDecimal))
            s = b;

        break;
    }
    default: number_arg(l, s, -214748, 214748); break;
    }

    ImGui::PopID();
}

std::string code_text(const ZqStringCode &c, std::vector<std::string> args)
{
    std::string s = std::string("\\") + c.name;
    size_t n = args.size();

    // (a generic script's InitD up to the last one set, as 3.0 writes them)
    while(n > (size_t)zq_string_code_args(c) && atof(args[n - 1].c_str()) == 0)
        --n;

    for(size_t i = 0; i < n; ++i)
    {
        const std::string &a = args[i];
        s += "\\" + (a.empty() || a == "-" || a == "." ? std::string("0") : a[a.size() - 1] == '.' ? a.substr(0, a.size() - 1) : a);
    }

    return s + "\\ ";
}

bool has_words(const char *in, const char *what)
{
    for(; ; ++in)
    {
        size_t k = 0;

        while(what[k] && in[k] && tolower((unsigned char)in[k]) == tolower((unsigned char)what[k]))
            ++k;

        if(!what[k])
            return true;

        if(!*in)
            return false;
    }
}

std::vector<std::string> &args_of(const ZqStringCode &c)
{
    std::vector<std::string> &a = g_e.code.args[c.code];

    if(a.size() < (size_t)zq_string_code_args(c))
        a = first_args(c);

    return a;
}

void code_popup()
{
    Editor &e = g_e;
    CodeWindow &w = e.code;
    const float sc = zcui::scale();
    zq_fit_next_window(600 * sc, 440 * sc);
    bool open = true;

    if(!ImGui::BeginPopupModal(w.length ? "Change Code###zqscc" : "Insert Code###zqscc", &open, ImGuiWindowFlags_NoSavedSettings))
    {
        w.open = false;
        return;
    }

    if(ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();

    ImGui::BeginChild("list", ImVec2(200 * sc, -ImGui::GetFrameHeightWithSpacing()), ImGuiChildFlags_Borders);
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##find", "Search", w.find, sizeof(w.find));

    if(ImGui::BeginChild("codes"))
    {
        int group = -1;

        for(int i = 0; i < zq_string_code_count; ++i)
        {
            const ZqStringCode &c = zq_string_codes[i];

            if(c.since > e.gen || (!has_words(c.name, w.find) && !has_words(c.what, w.find)))
                continue;

            if(c.group != group)
            {
                group = c.group;
                ImGui::SeparatorText(zq_string_code_groups[group]);
            }

            if(ImGui::Selectable(c.name, i == w.which))
                w.which = i;

            if(i == w.which && ImGui::IsWindowAppearing())
                ImGui::SetScrollHereY();
        }
    }

    ImGui::EndChild();
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("code", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()));
    const ZqStringCode &c = zq_string_codes[w.which];
    std::vector<std::string> &args = args_of(c);
    ImGui::PushTextWrapPos(0);
    ImGui::TextUnformatted(c.what);
    ImGui::PopTextWrapPos();
    ImGui::Separator();

    for(int q = 0; q < zq_string_code_args(c); ++q)
        code_arg(c, q, args);

    if(c.code == 136 && e.gen >= 0x300)
    {
        args.resize(10, "0");
        ImGui::SeparatorText("InitD");

        for(int q = 0; q < 8; ++q)
        {
            int32_t v = (int32_t)(atof(args[q + 2].c_str()) * 10000 + (args[q + 2][0] == '-' ? -0.5 : 0.5));

            if(zq_initd_field("scc", ZQS_GENERIC, atoi(args[0].c_str()), q, v))
            {
                char b[32];
                const int64_t n = v < 0 ? -(int64_t)v : v;
                snprintf(b, sizeof(b), "%s%d.%04d", v < 0 ? "-" : "", (int)(n / 10000), (int)(n % 10000));
                std::string s = b;

                while(s[s.size() - 1] == '0')
                    s.resize(s.size() - 1);

                if(s[s.size() - 1] == '.')
                    s.resize(s.size() - 1);

                args[q + 2] = s;
            }
        }
    }

    ImGui::Spacing();
    ImGui::TextDisabled("%s", code_text(c, args).c_str());
    ImGui::EndChild();
    bool close = !open;

    if(ImGui::Button("OK", ImVec2(90 * sc, 0)))
    {
        std::string s = code_text(c, args);

        // (a slash just before it would be read with it)
        size_t slashes = 0;

        while(slashes < w.at && e.text[w.at - 1 - slashes] == '\\')
            ++slashes;

        if(!w.length && slashes % 2)
            s = " " + s;

        e.text.replace(w.at, w.length, s);
        e.put_cursor = (int)(w.at + s.size());
        ++e.changed;
        close = true;
    }

    ImGui::SameLine();

    if(ImGui::Button("Cancel", ImVec2(90 * sc, 0)) || zq_modal_escape(w.busy))
    {
        e.put_cursor = e.cursor;
        close = true;
    }

    // the tile page takes the whole window: this one is back afterwards
    if(close || e.pick == PICK_CODE)
    {
        w.open = !close;
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

// The code at the cursor (NULL: none).
const Q255TextCode *code_here(const std::vector<Q255TextCode> &codes)
{
    for(size_t i = 0; i < codes.size(); ++i)
        if(codes[i].valid && (size_t)g_e.cursor >= codes[i].start && (size_t)g_e.cursor < codes[i].start + codes[i].length - 1)
            return &codes[i];

    return NULL;
}

void open_code(const Q255TextCode *at)
{
    Editor &e = g_e;
    CodeWindow &w = e.code;
    w.find[0] = 0;
    w.busy = false;

    if(at)
    {
        w.at = at->start;
        w.length = at->length;

        for(int i = 0; i < zq_string_code_count; ++i)
            if(zq_string_codes[i].code == at->code)
                w.which = i;

        w.args[at->code] = at->args;
    }
    else
    {
        w.at = (std::min)((size_t)(std::min)(e.sel_from, e.sel_to), e.text.size());
        w.length = (std::min)((size_t)(std::max)(e.sel_from, e.sel_to), e.text.size()) - w.at;
    }

    w.open = true;
    ImGui::OpenPopup("###zqscc");
}

// ---- the window --------------------------------------------------------------------------

int text_callback(ImGuiInputTextCallbackData *d)
{
    Editor &e = g_e;

    if(d->EventFlag == ImGuiInputTextFlags_CallbackResize)
    {
        e.text.resize((size_t)d->BufTextLen);
        d->Buf = &e.text[0];
        return 0;
    }

    if(e.put_cursor >= 0)
    {
        d->CursorPos = (std::min)(e.put_cursor, d->BufTextLen);
        d->ClearSelection();
        e.put_cursor = -1;
    }

    e.cursor = d->CursorPos;
    e.sel_from = d->SelectionStart;
    e.sel_to = d->SelectionEnd;

    if(!d->HasSelection())
        e.sel_from = e.sel_to = d->CursorPos;


    if(!ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        e.typed.assign(d->Buf, (size_t)d->BufTextLen);

    return 0;
}

void preview(float height)
{
    Editor &e = g_e;

    if(!e.tex)
    {
        e.tex = IM_NEW(ImTextureData)();
        e.tex->Create(ImTextureFormat_RGBA32, PV_W, PV_H);
        memset(e.tex->GetPixels(), 0, (size_t)PV_W * PV_H * 4);
        ImGui::RegisterUserTexture(e.tex);
    }

    if(e.px_dirty)
    {
        memcpy(e.tex->GetPixels(), &e.px[0], e.px.size() * 4);

        if(e.tex->Status == ImTextureStatus_OK || e.tex->Status == ImTextureStatus_WantUpdates)
            ImTextureDataQueueUpload(e.tex, 0, 0, PV_W, PV_H);

        e.px_dirty = false;
    }

    ImGui::BeginChild("preview", ImVec2(0, height), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    const float room = ImGui::GetContentRegionAvail().x;
    const int zoom = e.px_w && room >= e.px_w * 2 ? 2 : 1;
    ImGui::Image(e.tex->GetTexRef(), ImVec2((float)e.px_w * zoom, (float)e.px_h * zoom), ImVec2(0, 0), ImVec2((float)e.px_w / PV_W, (float)e.px_h / PV_H));
    ImGui::EndChild();
}

// What of the text no code can explain: braces and a backslash at the end.
void text_warnings(const std::string &t, const std::vector<Q255TextCode> &codes, std::vector<std::string> &wrong)
{
    bool braces = false;
    size_t next = 0;

    for(size_t i = 0; i < t.size(); ++i)
    {
        if(next < codes.size() && i == codes[next].start)
        {
            i += codes[next++].length - 1;
            continue;
        }

        if(t[i] == '\\')
        {
            if(i + 1 == t.size())
            {
                wrong.push_back("\\");
                wrong.push_back("The text ends with a backslash that starts no code (two of them show one).");
            }

            ++i;
        }
        else if((t[i] == '{' || t[i] == '}') && !braces)
        {
            braces = true;
            wrong.push_back(t.substr(i, 40));
            wrong.push_back("Braces need a backslash before them: \\{ and \\}. The text between them is shown as written, codes too.");
        }
    }
}

void text_tab()
{
    Editor &e = g_e;
    const float sc = zcui::scale();
    std::vector<Q255TextCode> codes;
    q255_text_codes(e.text, codes);

    if(ImGui::IsWindowAppearing() || (e.put_cursor >= 0 && !e.code.open))
        ImGui::SetKeyboardFocusHere();

    const std::string before = e.text;

    if(ImGui::InputTextMultiline("##text", &e.text[0], e.text.capacity() + 1, ImVec2(-1, ImGui::GetTextLineHeight() * 6.5f),
                                 ImGuiInputTextFlags_WordWrap | ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_CallbackAlways, text_callback))
        ++e.changed;

    // (Escape in a text field takes back everything typed since it was clicked: not here)
    if(ImGui::IsItemDeactivated() && ImGui::IsKeyPressed(ImGuiKey_Escape, false) && e.text != e.typed)
    {
        e.text = e.typed;
        ++e.changed;
    }

    const Q255TextCode *const here = code_here(codes);

    if(ImGui::Button(here ? "Change Code..." : "Insert Code..."))
        open_code(here);

    tip("Codes change how the text looks, branch it, or do something in the game. With the cursor in a code, this changes that one.");
    ImGui::SameLine();

    if(ImGui::Button("Copy Text"))
        ImGui::SetClipboardText(e.text.c_str());

    ImGui::SameLine();

    if(ImGui::Button("Paste Text"))
        if(const char *t = ImGui::GetClipboardText())
        {
            e.text.clear();

            for(; *t; ++t)
                if(*t != '\r')
                    e.text += *t;

            e.cursor = e.sel_from = e.sel_to = 0;
            ++e.changed;
        }

    tip("Puts the clipboard's text in place of this one.");
    int lost = 0;
    std::vector<std::string> wrong;         // two rows each: the place in the text, and what is wrong there

    for(size_t i = 0; i < codes.size(); ++i)
        if(!codes[i].valid)
        {
            wrong.push_back(before.substr(codes[i].start, (std::min)(codes[i].length, (size_t)60)));
            wrong.push_back(codes[i].why);
        }

    text_warnings(before, codes, wrong);

    std::string raw, why;
    const std::string bytes = from_utf8(e.text, &lost);
    const bool fits = zq255_string_text_fits(bytes, raw, why);
    ImGui::SameLine();
    ImGui::TextDisabled("%d of %d", (int)raw.size(), (int)e.longest);
    char title[40];
    snprintf(title, sizeof(title), "Warnings (%d)###warnings", (int)wrong.size() / 2);
    ImGui::SameLine();
    ImGui::BeginDisabled(wrong.empty());

    if(ImGui::Button(title))
        ImGui::OpenPopup("##warnlist");

    ImGui::EndDisabled();

    if(ImGui::BeginPopup("##warnlist"))
    {
        ImGui::PushTextWrapPos(em(34));

        for(size_t i = 0; i + 1 < wrong.size(); i += 2)
        {
            if(i)
                ImGui::Separator();

            ImGui::TextUnformatted(wrong[i].c_str());
            ImGui::TextDisabled("%s", wrong[i + 1].c_str());
        }

        ImGui::PopTextWrapPos();
        ImGui::EndPopup();
    }

    const ImVec4 warn(1.0f, 0.75f, 0.35f, 1.0f);

    if(!fits)
        ImGui::TextColored(warn, "%s", why.c_str());
    else if(!wrong.empty())
        ImGui::TextColored(warn, "%d part%s of the text can't be read as meant and will be shown as written: %s", (int)wrong.size() / 2, wrong.size() == 2 ? "" : "s", wrong[0].c_str());
    else if(lost)
        ImGui::TextColored(warn, "%d character%s no message can have will be left out.", lost, lost == 1 ? "" : "s");
    else
        ImGui::TextUnformatted("");

    preview((std::max)(70 * sc, ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing() * (e.can_link ? 3 : 2)));
    int f = e.m.font;

    if(font_list("Font", f))
    {
        e.m.font = (byte)f;
        ++e.changed;
    }

    ImGui::SameLine();
    bool by_name = g_sorted_fonts > 0;

    if(ImGui::Checkbox("Font Sort", &by_name))
        g_sorted_fonts = by_name ? 1 : 0;

    tip("The fonts by name, not by number.");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(em(7));

    if(ImGui::InputText("Hero Name Preview", g_hero, sizeof(g_hero)))
        ++e.changed;

    tip("The name the preview shows for the code \\Name\\.");
    int next = e.m.nextstring;

    if(zq_named_field("Next String", ZQN_STRING, next, 0, 65535, em(20)))
        e.m.nextstring = (word)next;

    ImGui::SameLine();

    if(ImGui::Button("Next in List") && e.m.listpos + 1 < msg_count)
        e.m.nextstring = (word)msg_at_pos(e.m.listpos + 1);

    if(e.can_link)
        ImGui::Checkbox("Set previous string's \"Next string\" to this", &e.link);
}

void look_tab()
{
    Editor &e = g_e;
    MsgStr &m = e.m;
    const float col = em(17);
    ImGui::SeparatorText("Text Box");
    own_number("X", m.x, -512, 512, "The left edge of the text box.");
    ImGui::SameLine(col);
    own_number("Y", m.y, -512, 512, "The top edge of the text box.");
    const int more = e.frame_counts ? 16 : 0;
    int w = m.w + more, h = m.h + more;

    if(number("Width", w, 8 + more, 512 + more, more ? "In pixels, with the frame." : "In pixels, without the frame."))
        m.w = (word)(w - more);

    ImGui::SameLine(col);

    if(number("Height", h, 8 + more, 512 + more, more ? "In pixels, with the frame." : "In pixels, without the frame."))
        m.h = (word)(h - more);

    own_number("H Space", m.hspace, 0, 128, "Extra pixels between two characters.");
    ImGui::SameLine(col);
    own_number("V Space", m.vspace, 0, 128, "Extra pixels between two lines.");

    if(extra_number("Top Margin", "margin_top", 0, 255))
    {
        ImGui::SameLine(col);
        extra_number("Bottom Margin", "margin_bottom", 0, 255);
        extra_number("Left Margin", "margin_left", 0, 255);
        ImGui::SameLine(col);
        extra_number("Right Margin", "margin_right", 0, 255);
    }

    extra_number("Layer", "layer", 0, 7, "The layer the text box is drawn on.");

    if(extra_number("Active Scroll Speed", "scroll_active", 0, 255, "Pixels a frame while the player scrolls with up and down; 0: they can't."))
        extra_number("Passive Scroll Speed", "scroll_passive", 0, 255, "Pixels a frame when the text scrolls by itself; 0: at once.");

    ImGui::SeparatorText("Background");
    own_number("Tile", m.tile, 0, NEWMAXTILES - 22, "The top left tile. 0: no background.");
    ImGui::SameLine();

    if(ImGui::Button("Pick...##frame"))
        e.pick = PICK_FRAME;

    ImGui::SameLine(em(22));
    own_number("CSet", m.cset, 0, 15);
    flag("Full Tiled Background", FLAG_FULLTILE, "A whole rectangle of tiles, as big as the text box, instead of a frame made of four.");
    ImGui::SameLine(col);
    flag("Transparent BG", FLAG_TRANS_BG, "The background is drawn transparently.");
    ImGui::SeparatorText("Text");
    flag("Is continuation of previous string", STRINGFLAG_CONT, "Typed out in the text box of the string before it, instead of a new one.");
    flag("Text wraps around bounding box", STRINGFLAG_WRAP, "A word that doesn't fit goes to the next line.");

    if(e.x.count("icon_more_sprite"))       // (string version 13)
    {
        int align = (m.stringflags & STRINGFLAG_CENTER) ? 1 : (m.stringflags & STRINGFLAG_RIGHT) ? 2 : 0;
        static const char *const aligns[] = { "Left", "Center", "Right" };

        if(choice("Alignment", align, aligns, 3, 8))
        {
            m.stringflags = (byte)((m.stringflags & ~(STRINGFLAG_CENTER | STRINGFLAG_RIGHT)) | (align == 1 ? STRINGFLAG_CENTER : align == 2 ? STRINGFLAG_RIGHT : 0));
            ++e.changed;
        }
    }

    flag("Transparent FG", FLAG_TRANS_FG, "The text is drawn transparently.");
    ImGui::SameLine(col);
    flag("No Freeze", FLAG_NOFREEZE, "The game goes on behind the string, whatever the rule \"Messages Freeze All Action\" says.");
    std::map<std::string, TapeField>::iterator s = e.x.find("shadow_type");

    if(s != e.x.end())
    {
        int v = (int)s->second.value;

        if(choice("Shadow Type", v, shadow_names, 11))
        {
            s->second.value = v;
            ++e.changed;
        }

        tip("\"Shadowed\" text has a shadow behind it; \"Shadow\" is the shadow alone.");
        TapeField &f = e.x["shadow_color"];
        int cs = (int)(f.value >> 4) & 15, c = (int)f.value & 15;

        if(number("Shadow CSet", cs, 0, 15))
            f.value = cs << 4 | c;

        ImGui::SameLine(col);

        if(number("Shadow Color", c, 0, 15))
            f.value = cs << 4 | c;
    }
}

void sound_tab()
{
    Editor &e = g_e;
    int v = e.m.sfx;

    if(zq_named_field("Text", ZQN_SOUND, v, 0, 255, em(20)))
        e.m.sfx = (byte)v;

    tip("Plays as the text is typed out.");
    extra_list("Advance", "sfx_advance", ZQN_SOUND, 0, 65535, "Plays when the player goes on with the text.");
    extra_list("Menu Move", "sfx_menu_move", ZQN_SOUND, 0, 65535, "Plays when the menu cursor moves.");
    extra_list("Menu Close", "sfx_menu_close", ZQN_SOUND, 0, 65535, "Plays when a menu is closed.");
}

void graphics_tab()
{
    Editor &e = g_e;
    const float col = em(17);

    if(e.x.count("portrait_tile"))
    {
        ImGui::SeparatorText("Portrait");
        extra_number("X##p", "portrait_x", 0, 255);
        ImGui::SameLine(col);
        extra_number("Y##p", "portrait_y", 0, 255);
        extra_number("Tile Width", "portrait_tw", 0, 16, "0: no portrait.");
        ImGui::SameLine(col);
        extra_number("Tile Height", "portrait_th", 0, 14, "0: no portrait.");
        extra_number("Tile##p", "portrait_tile", 0, NEWMAXTILES - 1, "The top left tile. 0: no portrait.");
        ImGui::SameLine();

        if(ImGui::Button("Pick...##portrait"))
            e.pick = PICK_PORTRAIT;

        ImGui::SameLine(em(22));
        extra_number("CSet##p", "portrait_cset", 0, 15);
    }

    static const char *const icons[3][3] =
    {
        { "Icon: More", "more", "Shown when a button goes on with the text." },
        { "Icon: Scroll Up", "up", "Shown when the text can be scrolled up." },
        { "Icon: Scroll Down", "down", "Shown when the text can be scrolled down." }
    };
    // (3.0's message_anchor)
    static const char *const anchors[] =
    {
        "Center-Top", "Center-Bottom", "Left-Center", "Right-Center", "Left-Top", "Right-Top", "Left-Bottom", "Right-Bottom", "Center", "Screen",
        "Screen Y-Offset"
    };

    for(int q = 0; q < 3; ++q)
    {
        const std::string k = std::string("icon_") + icons[q][1];

        if(!e.x.count(k + "_sprite"))
            continue;

        ImGui::PushID(q);
        ImGui::SeparatorText(icons[q][0]);
        extra_list("Sprite", (k + "_sprite").c_str(), ZQN_SPRITE, 0, 65535, icons[q][2]);
        TapeField &a = e.x[k + "_anchor"];
        int v = (int)a.value;

        if(choice("Anchor Point", v, anchors, 11))
            a.value = v;

        tip("What X and Y are counted from: a place of the text box, the screen, or (Screen Y-Offset) the screen's left edge and the box's top.");
        extra_number("X", (k + "_x").c_str(), -32768, 32767);
        ImGui::SameLine(col);
        extra_number("Y", (k + "_y").c_str(), -32768, 32767);
        ImGui::PopID();
    }
}

void editor_layer(void *)
{
    Editor &e = g_e;

    if(!e.open || e.busy)
        return;

    const float sc = zcui::scale();
    zq_fit_next_window(720 * sc, 580 * sc);

    if(e.focus)
    {
        ImGui::SetNextWindowFocus();
        e.focus = false;
    }

    char title[64];
    snprintf(title, sizeof(title), "String Editor (%d)###zqstringedit", e.index);
    bool open = true;

    if(ImGui::Begin(title, &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
    {
        zq_keep_window_inside(720 * sc, 580 * sc);
        const float bottom = ImGui::GetFrameHeightWithSpacing() * (e.error.empty() ? 1 : 2) + ImGui::GetStyle().ItemSpacing.y;

        if(ImGui::BeginTabBar("tabs"))
        {
            struct Tab { const char *name; void (*show)(); };
            static const Tab tabs[] = { { "String", text_tab }, { "Attributes", look_tab }, { "SFX", sound_tab }, { "Graphics", graphics_tab } };

            for(int q = 0; q < 4; ++q)
                if(ImGui::BeginTabItem(tabs[q].name))
                {
                    if(ImGui::BeginChild("page", ImVec2(0, -bottom)))
                    {
                        tabs[q].show();

                        if(!q && e.code.open && e.pick != PICK_CODE)
                        {
                            if(!ImGui::IsPopupOpen("###zqscc"))
                                ImGui::OpenPopup("###zqscc");       // (back from the tile page)

                            code_popup();
                        }
                    }

                    ImGui::EndChild();
                    ImGui::EndTabItem();
                }

            ImGui::EndTabBar();
        }

        if(!e.error.empty())
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.4f, 1.0f), "%s", e.error.c_str());

        if(ImGui::Button("OK", ImVec2(90 * sc, 0)))
            e.accept = true;

        ImGui::SameLine();

        if(ImGui::Button("Cancel", ImVec2(90 * sc, 0)))
            e.close = true;

        if(zq_modal_escape(e.keys_busy) && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
            e.close = true;
    }

    ImGui::End();

    if(!open)
        e.close = true;
}

// OK: the string takes what the window has (game thread).
bool commit()
{
    Editor &e = g_e;
    std::string text, why, raw;
    MsgStr m;
    std::map<std::string, TapeField> x;
    int i;
    {
        zcui::Lock lock;
        text = from_utf8(e.text, NULL);
        m = e.m;
        m.listpos = e.m.listpos;
        x = e.x;
        i = e.index;
        e.error.clear();
    }

    // (the settings first: they can be refused, the text only for its length)
    if(!zq255_string_text_fits(text, raw, why) || !zq255_string_extras_set(i, x, why) || !zq255_string_text_set(i, text, why))
    {
        zcui::Lock lock;
        e.error = why;
        return false;
    }

    MsgStr &to = MsgStrings[i];
    to.nextstring = m.nextstring;
    to.copyStyle(m);
    saved = false;
    return true;
}

} // namespace

bool zq_edit_string(int index, int style_of, bool can_link, bool &link)
{
    link = false;

    if(!zcui::available() || index < 0 || index >= msg_strings_size)
        return false;

    {
        zcui::Lock lock;
        Editor &e = g_e;

        if(e.open)
            return false;

        e.reset();
        e.index = index;
        e.is_new = index >= msg_count;
        e.can_link = can_link;
        e.gen = q255_header_version[0] >= 3 ? 0x300 : 0x255;
        e.frame_counts = zq255_string_frame_counts();
        std::string text;

        if(!zq255_string_text(index, text, e.longest))
            return false;

        e.text = to_utf8(text);
        e.typed = e.text;
        const bool styled = e.is_new && style_of > 0 && style_of < msg_count;
        MsgStr &from = MsgStrings[styled ? style_of : index];
        e.m.copyStyle(from);
        e.m.nextstring = e.is_new ? 0 : MsgStrings[index].nextstring;
        e.m.listpos = MsgStrings[index].listpos;
        zq255_string_extras(styled ? style_of : index, true, e.x);
        e.cursor = e.sel_from = e.sel_to = (int)e.text.size();
        e.put_cursor = e.cursor;
        e.open = e.focus = true;
    }

    if(g_sorted_fonts < 0)
        g_sorted_fonts = get_config_int("zquest", "stringed_sorted_font", 1) ? 1 : 0;

    const int sorted_before = g_sorted_fonts;
    zq_inst_vars_begin();
    const int layer = zcui::add_layer(editor_layer, NULL, 600);
    zcui::begin_session();
    unsigned drawn = 0;
    bool done = false;

    while(zcui::available())
    {
        zcui::wait_frame(100);
        bool close, accept;
        int pick, arg, tile = 0, cs = 0, flip = 0;
        unsigned changed;
        std::vector<std::string> *args = NULL;
        {
            zcui::Lock lock;
            Editor &e = g_e;
            close = e.close;
            accept = e.accept;
            e.accept = false;
            pick = e.pick;
            arg = e.pick_arg;
            e.pick = PICK_NONE;
            changed = e.changed;

            if(pick == PICK_FRAME)
            {
                tile = e.m.tile;
                cs = e.m.cset;
            }
            else if(pick == PICK_PORTRAIT)
            {
                tile = extra(e.x, "portrait_tile", 0);
                cs = extra(e.x, "portrait_cset", 0);
            }
            else if(pick == PICK_CODE)
            {
                args = &args_of(zq_string_codes[e.code.which]);     // (tile, cset)
                tile = atoi((*args)[arg].c_str());
                cs = atoi((*args)[arg + 1].c_str());
            }

            if(pick)
                e.busy = true;
        }

        if(accept && commit())
        {
            done = true;
            break;
        }

        if(close)
            break;

        if(pick)
        {
            tile = clampi(tile, 0, NEWMAXTILES - 1);
            cs &= 15;
            const bool ok = select_tile(tile, flip, 1, cs, true, 0, false) != 0;
            zcui::Lock lock;
            Editor &e = g_e;

            if(ok && pick == PICK_FRAME)
            {
                e.m.tile = tile;
                e.m.cset = (byte)cs;
            }
            else if(ok && pick == PICK_PORTRAIT)
            {
                e.x["portrait_tile"].value = tile;
                e.x["portrait_cset"].value = cs;
            }
            else if(ok)
            {
                (*args)[arg] = std::to_string(tile);
                (*args)[arg + 1] = std::to_string(cs);
            }

            ++e.changed;
            e.busy = false;
            e.focus = true;
            continue;
        }

        if(changed != drawn)
        {
            draw_preview();
            drawn = changed;
        }
    }

    zcui::end_session();
    zcui::remove_layer(layer);

    if(g_sorted_fonts != sorted_before)
        set_config_int("zquest", "stringed_sorted_font", g_sorted_fonts);

    zcui::Lock lock;
    link = done && g_e.link;
    g_e.open = false;
    return done;
}
