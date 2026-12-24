// The player's "Show" cheats for 2.55 and 3.0 quests (q30_show.h), after 3.0's maps.cpp and
// combo_trigger_log.cpp. 3.0 draws them on a layer of their own over the game; here they go onto the
// finished playing field, in the nearest colors of the palette.

#include "precompiled.h" //always first

#include <stdarg.h>
#include <stdio.h>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "zc_alleg.h"
#include "zdefs.h"
#include "zelda.h"
#include "zsys.h"
#include "maps.h"
#include "link.h"
#include "q30_triggers.h"
#include "q30_regions.h"
#include "q30_show.h"

extern FONT *spfont;
extern bool show_walkflags;
extern bool zconsole;

bool show_effectflags = false, show_trigger_prox = false, show_trigger_log = false, show_viewport_follow = false;

static int g_opacity = -1;

int q30_show_opacity()
{
    if(g_opacity < 0)
        g_opacity = vbound(get_config_int("zc", "debug_info_opacity", 255), 0, 255);

    return g_opacity;
}

void q30_show_set_opacity(int v)
{
    g_opacity = vbound(v, 0, 255);
    set_config_int("zc", "debug_info_opacity", g_opacity);
}

std::string q30_text(const char *format, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, format);
    vsnprintf(buf, sizeof(buf), format, ap);
    va_end(ap);
    return buf;
}

namespace
{
bool walk_rule(int id) { return q30_quest_rule(id); }
const Q30Combo *walk_extra(int id) { return q30_combo(id); }
int walk_type(int id) { return q30_combo_type(id); }
int walk_flag_number(int flag) { return q30_flag_number(flag); }

// What is drawn while it lives is mixed with what was there, in the nearest colors of the palette.
struct Faded
{
    BITMAP *dest, *before;

    explicit Faded(BITMAP *b) : dest(b), before(NULL)
    {
        if(q30_show_opacity() < 255 && bitmap_color_depth(b) == 8 && (before = create_bitmap_ex(8, b->w, b->h)) != NULL)
            blit(b, before, 0, 0, 0, 0, b->w, b->h);
    }

    ~Faded()
    {
        if(!before)
            return;

        const int op = q30_show_opacity();
        std::map<int, int> mixed;       // (few pairs of colors)

        for(int y = 0; y < dest->h; ++y)
            for(int x = 0; x < dest->w; ++x)
            {
                const int was = before->line[y][x], now = dest->line[y][x];

                if(was == now)
                    continue;

                std::map<int, int>::const_iterator it = mixed.find(was << 8 | now);

                if(it == mixed.end())
                {
                    const int mix = makecol((getr8(now) * op + getr8(was) * (255 - op)) / 255, (getg8(now) * op + getg8(was) * (255 - op)) / 255,
                                            (getb8(now) * op + getb8(was) * (255 - op)) / 255);
                    it = mixed.insert(std::make_pair(was << 8 | now, op ? mix : was)).first;
                }

                dest->line[y][x] = (unsigned char)it->second;
            }

        destroy_bitmap(before);
    }

private:
    Faded(const Faded &);
    Faded &operator=(const Faded &);
};

int walk_color(int c)           // (3.0's colors for the player)
{
    switch(c)
    {
    case 4: return makecol(178, 36, 36);
    case 6: return makecol(165, 105, 8);
    case 7: return makecol(170, 170, 170);
    case 11: return makecol(85, 85, 255);
    case 13: return makecol(255, 85, 255);
    }

    return makecol(255, 255, 0);
}

#include "q255_walk_draw.h"

struct Clip                     // the playing field, until it goes
{
    BITMAP *b;
    int l, t, r, u;

    explicit Clip(BITMAP *dest) : b(dest)
    {
        get_clip_rect(b, &l, &t, &r, &u);
        set_clip_rect(b, 0, playing_field_offset, 255, zc_view_h - 1);
    }

    ~Clip() { set_clip_rect(b, l, t, r, u); }
};

void draw_layers(BITMAP *dest, int x, int y, const Layers &m, const mapscr *ffcs)
{
    if(show_walkflags)
    {
        for(int l = 0; l < 3; ++l)
            for(int pos = 0; m.s[l] && !m.s[l]->data.empty() && pos < 176; ++pos)
                draw_cell(dest, ((pos & 15) << 4) + x, (pos & 0xF0) + y, m, pos, l);

        if(ffcs)
            draw_ffcs(dest, x, y, ffcs);
    }

    if(show_effectflags && m.s[0])
        for(int pos = 0; pos < 176; ++pos)
        {
            const Cell c(m.data(0, pos));

            for(int i = 0; i < 4 && c.type; ++i)
                if(c.eff(i))
                {
                    const int tx = ((pos & 15) << 4) + ((i & 2) << 2) + x, ty = (pos & 0xF0) + ((i & 1) << 3) + y;
                    rectfill(dest, tx, ty, tx + 7, ty + 7, makecol(85, 255, 85));
                }
        }
}

// The reach of a combo's Proximity triggers around its middle
void draw_reach(BITMAP *dest, int cx, int cy, int combo)
{
    const Q30Combo *c = q30_combo(combo);

    for(size_t i = 0; c && i < c->triggers.size(); ++i)
    {
        const Q30Trigger &t = c->triggers[i];
        const int r = t.trigprox;

        if(!r)
            continue;

        const int color = t.flags.get(Q30TF_INVERTPROX) ? makecol(255, 165, 0) : makecol(85, 255, 255);

        if(t.flags.get(Q30TF_PROX_USE_SQUARE))
            rect(dest, cx - r, cy - r, cx + r, cy + r, color);
        else
            circle(dest, cx, cy, r, color);
    }
}

void draw_view(BITMAP *dest, int x0, int y0)
{
    Q30FollowView f;

    if(!q30_region_follow_view(&f))
        return;

    const int cyan = makecol(85, 255, 255), white = makecol(255, 255, 255), yellow = makecol(255, 255, 85);
    const int tx = f.target_x + x0, ty = f.target_y + y0, fx = f.focus_x + x0, fy = f.focus_y + y0;

    if(f.leads)                 // where the lead is easing to
        circle(dest, f.want_x + x0, f.want_y + y0, 3, yellow);

    if(f.leads || f.aim_x != f.target_x || f.aim_y != f.target_y)
    {
        line(dest, tx, ty, f.aim_x + x0, f.aim_y + y0, yellow);
        circlefill(dest, f.aim_x + x0, f.aim_y + y0, 2, yellow);
    }

    if(f.deadzone_w || f.deadzone_h)
        rect(dest, fx - f.deadzone_w / 2, fy - f.deadzone_h / 2, fx + f.deadzone_w / 2, fy + f.deadzone_h / 2, cyan);

    line(dest, fx - 4, fy, fx + 4, fy, white);
    line(dest, fx, fy - 4, fx, fy + 4, white);
}

// ---- the trigger log ------------------------------------------------------------------------------
// A frame's events are printed together as the next begins. What goes on every frame is told when it
// starts, again after a second, and (if it fired) with a count when it stops. The same thing at many
// places is one line. A failed condition is often as it should be (Proximity until Link comes near, or
// the other trigger of the combo fired), so it is held back a while and dropped if the trigger fires.

enum { KIND_FIRED, KIND_FAILED, KIND_OTHER };
enum { HOLD_FRAMES = 20, STREAK_FRAMES = 60, STREAK_END = 10, COOLDOWN_GAP = 60, SHOWN_FRAMES = 30, LINE_FRAMES = 240, LINES = 8 };

struct Where
{
    std::string place, spot, text, brief;
    std::string trigger;        // this trigger here, to see whether it fired after failing
};

struct Event
{
    std::string key;            // the same for the same thing again; empty: nothing to tell
    int kind, clock, map, screen;
    int depth;                  // how many triggers set it off, one the next
    int gap;                    // how many frames it may stop and still be the same thing going on
    Where where;
    std::string message, brief, detail;
};

struct Line
{
    int kind, frame, clock, map, screen, depth;
    std::string message, brief, detail;
    std::vector<Where> wheres;
};

struct Streak
{
    Line line;
    int first, last, gap;
};

struct Box { int x, y, w, h, frame; bool fired; };
struct Shown { std::string text; int frame; };

std::vector<Event> g_events;
std::map<std::string, Streak> g_streaks;
std::vector<Line> g_held;
std::map<std::string, int> g_fired;
std::map<int, int> g_counts;
std::map<std::string, Box> g_boxes;
std::deque<Shown> g_shown;
int g_line_map = -1, g_line_screen = -1;    // where the last line was printed
int g_frame = 0, g_depth = 0;
const std::string *g_cause = NULL;
bool g_new_game = false;

void log_clear()
{
    g_events.clear();
    g_streaks.clear();
    g_held.clear();
    g_fired.clear();
    g_counts.clear();
    g_boxes.clear();
    g_shown.clear();
    g_line_map = g_line_screen = -1;
}

void print(const std::string &s)
{
    al_trace("%s\n", s.c_str());

    if(zconsole)
        printf("%s\n", s.c_str());
}

struct WeaponName { int id; const char *name; };

std::string weapon_name(int id)
{
    static const WeaponName names[] =
    {
        {wSword, "Sword"}, {wBeam, "Sword Beam"}, {wBrang, "Boomerang"}, {wBomb, "Bomb Blast"}, {wSBomb, "Super Bomb Blast"},
        {wLitBomb, "Bomb"}, {wLitSBomb, "Super Bomb"}, {wArrow, "Arrow"}, {wFire, "Fire"}, {wWhistle, "Whistle"},
        {wBait, "Bait"}, {wMagic, "Magic"}, {wWind, "Wind"}, {wRefMagic, "Reflected Magic"},
        {wRefFireball, "Reflected Fireball"}, {wRefRock, "Reflected Rock"}, {wHammer, "Hammer"}, {wHookshot, "Hookshot"},
        {wFSparkle, "Fire Sparkle"}, {wSSparkle, "Sparkle"}, {wCByrna, "Byrna Beam"}, {wRefBeam, "Reflected Beam"},
        {wStomp, "Stomp Boots"}, {Q30W_THROWN, "Thrown"}, {Q30W_REFARROW, "Reflected Arrow"},
        {Q30W_REFFIRE, "Reflected Fire 1"}, {Q30W_REFFIRE2, "Reflected Fire 2"},
        {ewFireball, "Fireball"}, {ewFireball2, "Fireball (Rising)"}, {ewArrow, "Arrow"}, {ewBrang, "Boomerang"},
        {ewSword, "Sword"}, {ewRock, "Rock"}, {ewMagic, "Magic"}, {ewBomb, "Bomb Blast"}, {ewSBomb, "Super Bomb Blast"},
        {ewLitBomb, "Bomb"}, {ewLitSBomb, "Super Bomb"}, {ewFireTrail, "Fire Trail"}, {ewFlame, "Fire 1"},
        {ewWind, "Wind"}, {ewFlame2, "Fire 2"}
    };

    for(size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        if(names[i].id == id)
            return id > wEnemyWeapons ? q30_text("an enemy's %s", names[i].name) : names[i].name;

    if(id >= wScript1 && id <= wScript10)
        return q30_text("Custom Weapon %d", id - wScript1 + 1);

    return q30_text("weapon %d", id);
}

Where place_of(const Q30TrigAt &at)
{
    Where w;

    if(at.ffc >= 0)
    {
        w.place = q30_text("screen %02X", at.screen);
        w.spot = q30_text("FFC %d", at.ffc + 1);
        w.brief = q30_text("%02X FFC %d", at.screen, at.ffc + 1);
    }
    else
    {
        w.place = q30_text("screen %02X layer %d", at.screen, at.layer);
        w.spot = q30_text("pos %d (%d,%d)", at.pos, at.pos % 16, at.pos / 16);
        w.brief = at.layer ? q30_text("%02X L%d (%d,%d)", at.screen, at.layer, at.pos % 16, at.pos / 16)
                  : q30_text("%02X (%d,%d)", at.screen, at.pos % 16, at.pos / 16);
    }

    w.text = w.place + " " + w.spot;
    w.trigger = q30_text("%s %d %d", w.text.c_str(), at.combo, at.index);
    return w;
}

// Which trigger it was and what set it off, the start of its line
void name_trigger(const Q30TrigAt &at, int weapon, const std::string &cause, std::string *message, std::string *brief)
{
    *message = q30_text("combo %d trigger %s(%03d)", at.combo, at.label.empty() ? "" : ("'" + at.label + "' ").c_str(), at.index);
    *brief = at.label.empty() ? q30_text("combo %d (%03d)", at.combo, at.index) : at.label;
    std::string by = cause;

    if(weapon >= 0)
        by = cause.empty() ? weapon_name(weapon) : cause + " (" + weapon_name(weapon) + ")";

    if(!by.empty())
    {
        *message += ", by " + by;
        *brief += ", by " + by;
    }
}

Event new_event(int kind, const std::string &message, const std::string &brief)
{
    Event e;
    e.kind = kind;
    e.clock = frame;
    e.map = currmap;
    e.screen = currscr;
    e.depth = g_depth;
    e.gap = 1;
    e.message = message;
    e.brief = brief;
    return e;
}

void add_where(std::vector<Where> &list, const Where &w)
{
    if(w.text.empty())
        return;

    for(size_t i = 0; i < list.size(); ++i)
        if(list[i].text == w.text)
            return;

    list.push_back(w);
}

void print_line(const Line &l)
{
    if(l.map != g_line_map || l.screen != g_line_screen)
    {
        g_line_map = l.map;
        g_line_screen = l.screen;
        print(q30_text("[Trigger] ---- map %d screen %02X ----", l.map + 1, l.screen));
    }

    std::string where, brief;

    if(l.wheres.size() == 1)
    {
        where = l.wheres[0].text + ": ";
        brief = l.wheres[0].brief + " ";
    }
    else if(!l.wheres.empty())
    {
        // the first few, each screen and layer named once
        const size_t shown = l.wheres.size() < 6 ? l.wheres.size() : 6;
        std::vector<std::pair<std::string, std::string> > places;

        for(size_t i = 0; i < shown; ++i)
        {
            size_t p = 0;

            while(p < places.size() && places[p].first != l.wheres[i].place)
                ++p;

            if(p == places.size())
                places.push_back(std::make_pair(l.wheres[i].place, l.wheres[i].spot));
            else
                places[p].second += ", " + l.wheres[i].spot;
        }

        where = q30_text("%d positions (", (int)l.wheres.size());

        for(size_t p = 0; p < places.size(); ++p)
            where += (p ? "; " : "") + places[p].first + " " + places[p].second;

        if(l.wheres.size() > shown)
            where += q30_text(", and %d more", (int)(l.wheres.size() - shown));

        where += "): ";
        brief = q30_text("%dx ", (int)l.wheres.size());
    }

    const std::string indent(l.depth * 2, ' ');
    print(q30_text("[Trigger f%d] ", l.clock) + indent + where + l.message + (l.detail.empty() ? "" : " (" + l.detail + ")"));

    Shown s;
    s.text = indent + brief + l.brief;
    s.frame = g_frame;
    g_shown.push_back(s);

    while(g_shown.size() > LINES)
        g_shown.pop_front();
}

struct Lines                    // of one frame, in order; the same message is one line
{
    std::vector<Line> list;
    std::map<std::pair<int, std::string>, size_t> at;

    void add(const Line &l)
    {
        const std::pair<int, std::string> key(l.depth, l.message);
        std::map<std::pair<int, std::string>, size_t>::iterator it = at.find(key);

        if(it == at.end())
        {
            at[key] = list.size();
            list.push_back(l);
            return;
        }

        for(size_t i = 0; i < l.wheres.size(); ++i)
            add_where(list[it->second].wheres, l.wheres[i]);
    }
};

void flush()
{
    std::set<std::string> fired_at;

    for(size_t i = 0; i < g_events.size(); ++i)
        if(g_events[i].kind == KIND_FIRED && !g_events[i].key.empty())
        {
            fired_at.insert(g_events[i].where.text);
            g_fired[g_events[i].where.trigger] = g_frame;
        }

    Lines lines;

    for(size_t i = 0; i < g_events.size(); ++i)
    {
        const Event &e = g_events[i];

        if(e.key.empty() || (e.kind == KIND_FAILED && fired_at.count(e.where.text)))
            continue;           // (another trigger there fired instead)

        Line l;
        l.kind = e.kind;
        l.frame = g_frame;
        l.clock = e.clock;
        l.map = e.map;
        l.screen = e.screen;
        l.depth = e.depth;
        l.message = e.message;
        l.brief = e.brief;
        l.detail = e.detail;
        add_where(l.wheres, e.where);
        std::map<std::string, Streak>::iterator it = g_streaks.find(e.key);

        if(it == g_streaks.end())
        {
            Streak s;
            s.line = l;
            s.first = s.last = g_frame;
            s.gap = e.gap;
            g_streaks[e.key] = s;
            lines.add(l);
            continue;
        }

        Streak &s = it->second;
        const bool first_now = s.last < g_frame;
        s.last = g_frame;
        add_where(s.line.wheres, e.where);

        if(s.first == g_frame)      // another place of what began this frame
            lines.add(l);
        else if(first_now && e.kind == KIND_FIRED && g_frame - s.first + 1 == STREAK_FRAMES)
        {
            l.message += q30_text(" (every frame for the last %d frames, and counting)", (int)STREAK_FRAMES);
            l.brief += " (every frame)";
            lines.add(l);
        }
    }

    g_events.clear();

    for(std::map<std::string, Streak>::iterator it = g_streaks.begin(); it != g_streaks.end();)
    {
        const Streak &s = it->second;

        if(s.last >= g_frame + 1 - s.gap)
        {
            ++it;
            continue;
        }

        const int frames = s.last - s.first + 1;

        if(s.line.kind == KIND_FIRED && frames >= STREAK_END)
        {
            Line l = s.line;
            l.clock = frame;
            l.map = currmap;
            l.screen = currscr;
            l.message += q30_text(" (for %d frames, until now)", frames);
            l.brief += q30_text(" (%d frames)", frames);
            lines.add(l);
        }

        g_streaks.erase(it++);
    }

    for(size_t i = 0; i < lines.list.size(); ++i)
        if(lines.list[i].kind == KIND_FAILED)
            g_held.push_back(lines.list[i]);
        else
            print_line(lines.list[i]);

    std::vector<Line> keep;

    for(size_t i = 0; i < g_held.size(); ++i)
    {
        Line &l = g_held[i];
        std::vector<Where> left;

        for(size_t k = 0; k < l.wheres.size(); ++k)
        {
            std::map<std::string, int>::const_iterator it = g_fired.find(l.wheres[k].trigger);

            if(it == g_fired.end() || it->second < l.frame)
                left.push_back(l.wheres[k]);
        }

        l.wheres.swap(left);

        if(l.wheres.empty())
            continue;

        if(l.frame > g_frame - HOLD_FRAMES)
            keep.push_back(l);
        else
            print_line(l);
    }

    g_held.swap(keep);

    for(std::map<std::string, int>::iterator it = g_fired.begin(); it != g_fired.end();)
        if(it->second < g_frame - HOLD_FRAMES)
            g_fired.erase(it++);
        else
            ++it;
}

// Test runs: ZC_Q30_SHOW holds a letter for each cheat to begin with, ZC_Q30_OPACITY their opacity
void show_from_env()
{
    const char *s = getenv("ZC_Q30_SHOW");

    if(const char *o = getenv("ZC_Q30_OPACITY"))
        g_opacity = vbound(atoi(o), 0, 255);

    for(; s && *s; ++s)
        switch(*s)
        {
        case 'w': show_walkflags = true; break;
        case 'e': show_effectflags = true; break;
        case 'p': show_trigger_prox = true; break;
        case 't': show_trigger_log = true; break;
        case 'v': show_viewport_follow = true; break;
        }
}
}

void q30_show_forget()
{
    show_effectflags = show_trigger_prox = show_trigger_log = show_viewport_follow = false;
    log_clear();
    g_new_game = true;
}

void q30_show_draw(BITMAP *dest)
{
    if(!q30_active() || !(show_walkflags || show_effectflags || show_trigger_prox || show_trigger_log || show_viewport_follow))
        return;

    const Faded faded(dest);
    const Clip clip(dest);
    int vx, vy;
    q30_region_viewport(&vx, &vy);
    const int x0 = -vx, y0 = playing_field_offset - vy;     // the region's upper left corner
    const int screens = q30_region_num_rpos() / 176;

    for(int i = 0; i < screens; ++i)
    {
        const int scr = q30_region_index_screen(i);
        int sx = 0, sy = 0;

        if(scr < 0)
            continue;

        q30_region_screen_pixels(scr, &sx, &sy);
        const int x = sx + x0, y = sy + y0;
        const bool seen = x > -256 && x < 256 && y > -176 && y < zc_view_h;
        Layers m = { { NULL } };

        for(int l = 0; l < 7; ++l)
            m.s[l] = q30_region_screen_layer(scr, l);

        const mapscr *ffcs = q30_region_ffc_table(scr);

        if(seen)
            draw_layers(dest, x, y, m, ffcs);

        if(!show_trigger_prox)
            continue;

        for(int l = 0; l < 7; ++l)
            for(int pos = 0; m.s[l] && pos < 176; ++pos)
                draw_reach(dest, x + (pos & 15) * 16 + 8, y + (pos & 0xF0) + 8, m.data(l, pos));

        for(int f = ffcs ? ffcs->ffc_count() - 1 : -1; f >= 0; --f)
            if(ffcs->ffdata[f] && !(ffcs->ffflags[f] & ffCHANGER))
                draw_reach(dest, x + ffcs->ffx[f] / 10000 + ((ffcs->ffwidth[f] & 63) + 1) / 2,
                           y + ffcs->ffy[f] / 10000 + ((ffcs->ffheight[f] & 63) + 1) / 2, ffcs->ffdata[f]);
    }

    if(show_trigger_log)
        for(std::map<std::string, Box>::const_iterator it = g_boxes.begin(); it != g_boxes.end(); ++it)
        {
            const Box &b = it->second;
            rect(dest, b.x + x0, b.y + y0, b.x + x0 + b.w - 1, b.y + y0 + b.h - 1,
                 b.fired ? makecol(255, 255, 0) : makecol(255, 64, 64));
        }

    if(show_viewport_follow)
        draw_view(dest, x0, y0);
}

void q30_show_scroll(BITMAP *dest, const mapscr *scr, bool old, int x, int y)
{
    if(!show_walkflags && !show_effectflags)
        return;

    const Faded faded(dest);
    Layers m = { { scr } };

    for(int l = 0; l < 6; ++l)
        m.s[l + 1] = old ? &tmpscr3[l] : &tmpscr2[l];

    draw_layers(dest, -x, playing_field_offset - y, m, scr);
}

void q30_show_text(BITMAP *dest)
{
    if(!show_trigger_log || !q30_active() || !Playing || g_shown.empty())
        return;

    // from the bottom up, each wrapped to the screen's width
    const int step = text_height(spfont) + 1;
    int y = zc_view_h - 2;

    for(size_t i = g_shown.size(); i-- > 0 && y > playing_field_offset;)
    {
        std::vector<std::string> rows(1);
        const std::string &s = g_shown[i].text;

        for(size_t from = 0; from < s.size();)
        {
            size_t to = s.find(' ', from + 1);

            if(to == std::string::npos)
                to = s.size();

            const std::string word = s.substr(from, to - from);

            if(text_length(spfont, (rows.back() + word).c_str()) > 250 && !rows.back().empty())
                rows.push_back("  ");

            rows.back() += word;
            from = to;
        }

        for(size_t r = rows.size(); r-- > 0;)
        {
            y -= step;
            textout_shadowed_ex(dest, spfont, rows[r].c_str(), 3, y, WHITE, BLACK, -1);
        }
    }
}

// ---- the log's hooks in the trigger code ----

void Q30TrigCause::begin()
{
    outer = g_cause;
    g_cause = &name;
}

Q30TrigCause::~Q30TrigCause()
{
    if(on)
        g_cause = outer;
}

void q30_triglog_begin(Q30TrigRun &r)
{
    r.slot = (int)g_events.size();
    r.outer = g_cause;

    if(g_cause)
        r.cause = *g_cause;

    g_events.push_back(new_event(KIND_OTHER, "", ""));
    g_cause = NULL;             // the ones it sets off name their own
    ++g_depth;
}

void q30_triglog_end(const Q30TrigRun &r, const Q30TrigAt &at, int weapon, Q30TrigEnd end, const char *reason, const std::string &detail)
{
    static const char *const did[][2] =
    {
        {"", ""},
        {"fired", "fired"},
        {"fired, but only its Weapon Effects ('Weapon Separate Triggers')", "fired (Weapon Effects only)"},
        {"only reapplied its change, because its ExState, ExDoor or position state is set", "reapplied its state"},
        {"didn't fire: failed condition", "failed"},
        {"didn't fire: its combo type effect couldn't happen", "combo type effect failed"},
        {"didn't fire: its Cooldown hasn't run out", "on cooldown"}
    };

    --g_depth;
    g_cause = r.outer;

    if(end == Q30TL_NOTHING || r.slot >= (int)g_events.size())
        return;

    std::string message, brief;
    name_trigger(at, weapon, r.cause, &message, &brief);
    message += std::string(": ") + did[end][0];
    brief += std::string(": ") + did[end][1];

    if(end == Q30TL_FAILED)
    {
        message += std::string(" ") + reason;
        brief += std::string(" ") + reason;
    }

    Event &e = g_events[r.slot];
    e.kind = end == Q30TL_FAILED ? KIND_FAILED : end == Q30TL_FIRED || end == Q30TL_WEAPON_EFFECTS ? KIND_FIRED : KIND_OTHER;
    e.message = message;
    e.brief = brief;
    e.where = place_of(at);
    e.gap = end == Q30TL_COOLDOWN ? COOLDOWN_GAP : 1;
    e.detail = end == Q30TL_FAILED ? detail : "";
    // (one line for every place where it fails the same way)
    e.key = q30_text("%d ", e.depth) + (end == Q30TL_FAILED || end == Q30TL_COOLDOWN ? "" : e.where.text + " ") + message;

    if(e.kind != KIND_OTHER)
    {
        const Box b = { at.x, at.y, at.w, at.h, g_frame, e.kind == KIND_FIRED };
        g_boxes[q30_text("%d %d %d %d %d", b.x, b.y, b.w, b.h, (int)b.fired)] = b;
    }
}

void q30_triglog_note(const Q30TrigAt &at, int weapon, const std::string &text)
{
    std::string message, brief;
    name_trigger(at, weapon, g_cause ? *g_cause : std::string(), &message, &brief);
    Event e = new_event(KIND_OTHER, message + ": " + text, brief + ": " + text);
    e.where = place_of(at);
    e.key = q30_text("%d ", e.depth) + e.where.text + " " + e.message;
    g_events.push_back(e);
}

void q30_triglog_group(int group, int count, const std::string &waits)
{
    std::map<int, int>::iterator it = g_counts.find(group);

    if(it != g_counts.end() && it->second == count)
        return;

    const std::string was = it == g_counts.end() ? std::string() : q30_text(" (was %d)", it->second);
    g_counts[group] = count;
    Event e = new_event(KIND_OTHER, "", "");
    e.message = e.brief = e.key = q30_text("Trigger Group %d count is %d%s, and a trigger waits for %s", group, count, was.c_str(), waits.c_str());
    g_events.push_back(e);
}

void q30_triglog_frame()
{
    if(g_new_game)
    {
        g_new_game = false;

        if(q30_active())
            show_from_env();
    }

    if(!show_trigger_log)
    {
        if(!g_events.empty() || !g_streaks.empty() || !g_shown.empty() || !g_counts.empty() || !g_held.empty())
            log_clear();

        return;
    }

    flush();
    ++g_frame;

    for(std::map<std::string, Box>::iterator it = g_boxes.begin(); it != g_boxes.end();)
        if(it->second.frame < g_frame - SHOWN_FRAMES)
            g_boxes.erase(it++);
        else
            ++it;

    while(!g_shown.empty() && g_shown.front().frame < g_frame - LINE_FRAMES)
        g_shown.pop_front();
}
