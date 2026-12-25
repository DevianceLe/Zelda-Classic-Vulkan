// q30_solid.cpp: solid and moving FFCs in 2.55/3.0 quests, after upstream's solidobject.cpp, ffc.cpp
// and HeroClass::solid_push / on_ffc_platform (zc/hero.cpp).
//
// A solid FFC (its "Solid" flag, or "Solid If Combo Solid" with a combo that has walls) is a wall for
// everything that asks _walkflag. When it moves it pushes Link and the enemies in its way; in sideview it
// carries whoever stands on it. An FFC with the "Platform" flag carries Link along, solid or not.
//
// Positions are upstream's: whole numbers of 1/10000 pixel, relative to the current screen.

#include "precompiled.h" //always first

#include <math.h>
#include <stdint.h>
#include <functional>

#include "zc_alleg.h"
#include "zdefs.h"
#include "zelda.h"
#include "maps.h"
#include "link.h"
#include "guys.h"
#include "q30_triggers.h"
#include "q30_regions.h"

extern sprite_list guys;
extern LinkClass Link;
dword q30_npc_moveflags(sprite *e);      // q30_scripts_engine.h

enum { Q30_PX = 10000 };

static const dword ffPLATFORM = 0x4000, ffCOMBOSOLID = 0x8000;      // upstream's ffc_platform, ffc_cmb_solid
static const int NOT_SEEN = -2147483647 - 1;

unsigned char q30_ffsolid[Q30_MAXFFCS];                 // they were solid then
int q30_ffoldx[Q30_MAXFFCS], q30_ffoldy[Q30_MAXFFCS];   // where the current screen's FFCs were after their last move
                                                        // (q30_regions.cpp keeps the other screens')
static const mapscr *g_through_scr = NULL;              // an FFC that is no wall just now (it pushes, or carries)
static int g_through = -1;
static bool g_through_block = false;                    // ... or the moving push block
static int g_plat_scr = -1, g_plat = -1;                // the platform Link is on (upstream's platform_ffc)
static int g_hero_ox = 0, g_hero_oy = 0;                // Link after his last frame (upstream's old_x and old_y)

namespace
{

struct Box
{
    int64_t x, y, w, h;

    Box(int64_t X, int64_t Y, int64_t W, int64_t H) : x(X), y(Y), w(W), h(H) {}
    bool hits(const Box &b) const { return b.x + b.w > x && b.y + b.h > y && b.x < x + w && b.y < y + h; }
};

inline int64_t raw(fix v) { return llround(double(v) * Q30_PX); }
inline int64_t iabs(int64_t v) { return v < 0 ? -v : v; }
inline int sgn(double v) { return v < 0 ? -1 : v > 0 ? 1 : 0; }
inline int floor_px(int64_t v) { return (int)(v >= 0 ? v / Q30_PX : -((-v + Q30_PX - 1) / Q30_PX)); }
inline int round_px(int64_t v) { return (int)((v + (v < 0 ? -5000 : 5000)) / Q30_PX); }     // zfix's getInt

Box ffc_box(const mapscr &m, int i, int ox = 0, int oy = 0)
{
    return Box(int64_t(m.ffx[i]) + int64_t(ox) * Q30_PX, int64_t(m.ffy[i]) + int64_t(oy) * Q30_PX,
               int64_t((m.ffwidth[i] & 0x3F) + 1) * Q30_PX, int64_t((m.ffheight[i] & 0x3F) + 1) * Q30_PX);
}

// upstream's lineLineColl, lineBoxCollision, insideRotRect and comparePointLine (sprite.cpp), in pixels
bool line_line(double x1, double y1, double x2, double y2, double x3, double y3, double x4, double y4)
{
    const float den = float((x2 - x1) * (y4 - y3) - (y2 - y1) * (x4 - x3));
    const float n1 = float((y1 - y3) * (x4 - x3) - (x1 - x3) * (y4 - y3));
    const float n2 = float((y1 - y3) * (x2 - x1) - (x1 - x3) * (y2 - y1));

    if(den == 0)
    {
        if((x3 >= x1 && x3 <= x2) || (x3 <= x1 && x3 >= x2) || (x4 >= x1 && x4 <= x2) || (x4 <= x1 && x4 >= x2))
            return n1 == 0 && n2 == 0;

        return false;
    }

    const float r = n1 / den, s = n2 / den;
    return r >= 0 && r <= 1 && s >= 0 && s <= 1;
}

bool line_box(double x1, double y1, double x2, double y2, double bx, double by, double bw, double bh)
{
    const double ex = bx + bw - 0.0001, ey = by + bh - 0.0001;
    return line_line(x1, y1, x2, y2, bx, by, ex, by) || line_line(x1, y1, x2, y2, bx, by, bx, ey)
        || line_line(x1, y1, x2, y2, ex, by, ex, ey) || line_line(x1, y1, x2, y2, bx, ey, ex, ey);
}

bool in_rot_rect(double x, double y, int x1, int y1, int x2, int y2, int x3, int y3, int x4, int y4)
{
    if((y < y1 && y < y3) || (y > y2 && y > y4))
        return false;

    const double s1 = (y2 - y1) / double(x2 - x1), s2 = (y4 - y3) / double(x4 - x3);
    const double s3 = (y3 - y1) / double(x3 - x1), s4 = (y4 - y2) / double(x4 - x2);
    const double l1 = s1 * x + (y1 - s1 * x1), l2 = s2 * x + (y3 - s2 * x3);
    const double l3 = s3 * x + (y3 - s3 * x3), l4 = s4 * x + (y4 - s4 * x4);

    return !((y < l1 && y < l2) || (y > l1 && y > l2) || (y < l3 && y < l4) || (y > l3 && y > l4));
}

double point_line(double x, double y, double x1, double y1, double x2, double y2)
{
    if(x1 == x2)
        return y1 < y2 ? x1 - x : x - x1;

    if(y1 == y2)
        return x1 < x2 ? y - y1 : y1 - y;

    const double slope = (y2 - y1) / (x2 - x1);
    return y - (slope * x + (y1 - slope * x1));
}

// upstream's solid_object::solid_push_int: how far the solid thing `o`, which was at ox, oy, pushes `me`
void push_amount(Box me, const Box &o, int64_t ox, int64_t oy, bool sideview, bool can_ride, int64_t &dx, int64_t &dy)
{
    dx = dy = 0;
    const int64_t mx = o.x - ox, my = o.y - oy;

    if(sideview)
    {
        if(can_ride && floor_px(me.y + me.h) == floor_px(oy))
        {
            const int c1 = floor_px(ox), c2 = floor_px(ox + o.w);
            bool ride;

            if(floor_px(me.w) > 4)
            {
                const int x1 = floor_px(me.x + 4 * Q30_PX), x2 = floor_px(me.x + me.w - 4 * Q30_PX);
                ride = (x1 > c1 && x1 < c2) || (x2 > c1 && x2 < c2);
            }
            else
            {
                const int x1 = floor_px(me.x + me.w / 2);
                ride = x1 > c1 && x1 < c2;
            }

            if(ride)
            {
                dx = mx;
                dy = my;
                return;
            }
        }

        if(my && (!mx || my < 0))
        {
            me.x += 4 * Q30_PX;     // (a slimmer box here)
            me.w -= 8 * Q30_PX;
        }
    }

    if(mx && my)
    {
        // it moves diagonally: he is pushed out a pixel at a time, to the side of its path he is on
        if(!me.hits(Box(mx > 0 ? ox : o.x, my > 0 ? oy : o.y, iabs(mx) + o.w, iabs(my) + o.h)))
            return;

        const double P = Q30_PX, ow = o.w / P, oh = o.h / P, ay = iabs(my) / P, rw = me.w / P, rh = me.h / P;
        double leftx = o.x / P, topy = o.y / P, tdx = mx / P;
        double rightx = leftx + ow - 1, bottomy = topy + oh - 1;
        const double lx = mx > 0 ? leftx : rightx, nx = mx > 0 ? rightx : leftx;
        const double ly = my > 0 ? topy : bottomy, ny = my > 0 ? bottomy : topy;

        if(my > 0)
        {
            tdx = -tdx;
            leftx = ox / P;
            topy = oy / P;
        }

        // (zfix divides whole 1/10000ths)
        const double cx = leftx + (o.w / 2) / P - 1, cy = topy + (o.h / 2) / P - 1;
        rightx = leftx + ow - 1;
        bottomy = topy + oh - 1;

        const bool same = (mx > 0) == (my > 0);
        const double lefty = same ? bottomy : topy, righty = same ? topy : bottomy;
        const int hx = mx < 0 ? -1 : 1, vy = my < 0 ? -1 : 1;       // where it goes
        const int64_t sx = me.x, sy = me.y;

        for(int reps = 1000; reps > 0; --reps)
        {
            const double rx = me.x / P, ry = me.y / P;
            bool none = true;
            int side = 0;

            if(line_box(leftx, lefty, leftx + tdx, lefty + ay, rx, ry, rw, rh))
            {
                --side;
                none = false;
            }

            if(line_box(rightx, righty, rightx + tdx, righty + ay, rx, ry, rw, rh))
            {
                ++side;
                none = false;
            }

            if(none)
            {
                const double mxp = rx + rw / 2 - 1, myp = ry + rh / 2 - 1;
                #define RP(v) round_px(llround((v) * P))

                if(in_rot_rect(mxp, myp, RP(leftx), RP(lefty), RP(leftx + tdx), RP(lefty + ay), RP(cx), RP(cy), RP(cx + tdx), RP(cy + ay)))
                {
                    --side;
                    none = false;
                }

                if(in_rot_rect(mxp, myp, RP(cx), RP(cy), RP(cx + tdx), RP(cy + ay), RP(rightx), RP(righty), RP(rightx + tdx), RP(righty + ay)))
                {
                    ++side;
                    none = false;
                }

                #undef RP
            }

            if(none)
            {
                if(!o.hits(me))
                    break;

                const double val = point_line(rx + rw / 2, ry + rh / 2, lx, ly, nx, ny);

                if(fabs(val) > 6)
                    side = same ? -sgn(val) : sgn(val);
            }

            if(line_box(lx, ly, nx, ny, rx + rw / 4, ry + rh / 4, rw / 2, rh / 2))
                side = 0;

            // left of its path (side < 0), right of it (> 0) or straight ahead
            int px = hx, py = vy;

            if(side)
            {
                const bool sideways = hx < 0 ? side < 0 : side > 0;

                if(sideways) py = 0;
                else px = 0;
            }

            me.x += px * Q30_PX;
            me.y += py * Q30_PX;
        }

        dx = me.x - sx;
        dy = me.y - sy;
    }
    else if(mx > 0)
    {
        if(me.hits(Box(ox + o.w, oy, mx, o.h)))
            dx = o.x + o.w - me.x;
    }
    else if(mx < 0)
    {
        if(me.hits(Box(o.x, oy, -mx, o.h)))
            dx = o.x - me.w - me.x;
    }
    else if(my > 0)
    {
        if(me.hits(Box(ox, oy + o.h, o.w, my)))
            dy = o.y + o.h - me.y;
    }
    else if(my < 0)
    {
        if(me.hits(Box(ox, o.y, o.w, -my)))
            dy = o.y - me.h - me.y;
    }
}

struct Through     // the FFC is no wall while this lives
{
    const mapscr *s;
    int i;

    Through(const mapscr *m, int n) : s(g_through_scr), i(g_through) { g_through_scr = m; g_through = n; }
    ~Through() { g_through_scr = s; g_through = i; }
};

// upstream's enemy::solid_push
void push_enemy(enemy *e, const Box &o, int64_t ox, int64_t oy)
{
    const dword mf = q30_npc_moveflags(e);
    const dword OBEYS_GRAV = 0x01, NOT_PUSHABLE = 0x8000;

    if((mf & NOT_PUSHABLE) || e->q30_submerged())
        return;

    int64_t dx, dy;
    push_amount(Box(raw(e->x) + int64_t(e->hxofs) * Q30_PX, raw(e->y) + int64_t(e->hyofs) * Q30_PX, int64_t(e->hxsz) * Q30_PX, int64_t(e->hysz) * Q30_PX),
                o, ox, oy, q30_sideview_gravity(tmpscr) && (mf & OBEYS_GRAV), true, dx, dy);

    if(dx || dy)
        e->q30_push(dx / double(Q30_PX), dy / double(Q30_PX));
}

} // namespace

// The FFC is a wall (upstream's ffcdata::checkSolid and setSolid)
bool q30_ffc_solid(const mapscr &m, int i)
{
    const dword f = m.ffflags[i];

    if(!(f & (ffSOLID | ffCOMBOSOLID)) || (f & ffCHANGER))
        return false;

    return (f & ffSOLID) || (combobuf[m.ffdata[i]].walk & 0xF);
}

// The moving push block is solid too (upstream's movingblock::setSolid), unless qr_MOVINGBLOCK_FAKE_SOLID
static bool block_solid()
{
    return blockmoving && mblock2.clk > 0 && !g_through_block && !q30_version_rule(405);
}

static Box block_box()
{
    return Box(raw(mblock2.x), raw(mblock2.y), 16 * Q30_PX, 16 * Q30_PX);
}

// A solid FFC of the current screen, or of its region, or the moving block touches this box (in 1/10000 pixels):
// upstream's collide_object
static bool solid_ffc_at(const Box &b)
{
    if(!q30_active())
        return false;

    if(blockmoving && block_solid() && block_box().hits(b))
        return true;

    const mapscr &m = tmpscr[0];

    for(int i = 0, n = m.ffc_count(); i < n; ++i)
        if((m.ffflags[i] & (ffSOLID | ffCOMBOSOLID)) && q30_ffc_solid(m, i) && !(g_through == i && g_through_scr == &m) && ffc_box(m, i).hits(b))
            return true;

    return q30_region_find_ffc([&](const mapscr &s, int i, int ox, int oy, int) {
        return q30_ffc_solid(s, i) && !(g_through == i && g_through_scr == &s) && ffc_box(s, i, ox, oy).hits(b);
    });
}

bool q30_solid_ffc_box(int x, int y, int w, int h)
{
    return solid_ffc_at(Box(int64_t(x) * Q30_PX, int64_t(y) * Q30_PX, int64_t(w) * Q30_PX, int64_t(h) * Q30_PX));
}

// upstream's collide_object at a point, as _walkflag asks it
bool q30_solid_ffc_at(int x, int y)
{
    return solid_ffc_at(Box(int64_t(x) * Q30_PX, int64_t(y) * Q30_PX, 1, 1));
}

bool q30_solid_ffc_point(double x, double y)
{
    return solid_ffc_at(Box(llround(x * Q30_PX), llround(y * Q30_PX), 1, 1));
}

// How much of a fall by d pixels is left when Link, at x,y in sideview, lands on a solid FFC: upstream's
// movexy stops him where his feet meet it
double q30_fall_onto_ffc(double x, double y, double d)
{
    const int64_t P = Q30_PX, l = llround(x * P) + 4 * P, r = l + 8 * P, feet = llround(y * P) + 16 * P;
    int64_t best = llround(d * P);

    auto look = [&](const mapscr &s, int i, int ox, int oy, int) {
        if(q30_ffc_solid(s, i))
        {
            const Box f = ffc_box(s, i, ox, oy);

            if(f.x <= r && f.x + f.w > l && f.y >= feet && f.y - feet < best)
                best = f.y - feet;
        }

        return false;
    };

    for(int i = 0, n = tmpscr->ffc_count(); i < n; ++i)
        look(tmpscr[0], i, 0, 0, 0);

    q30_region_find_ffc(look);
    return best / double(P);
}

// ---- the platform Link is on ---------------------------------------------------------------

// upstream's no_plat_action
bool LinkClass::q30_no_platform()
{
    if(toogam || q30_sv_ladder())
        return true;

    switch(action)
    {
    case freeze: case rafting: case inwind: case scrolling: case won: case hopping:
    case climbcovertop: case climbcoverbottom: case dying: case drowning:
        return true;

    default:
        return false;
    }
}

// upstream's on_ffc_platform(ffc, old): `old` looks at where both were
static bool on_platform(const mapscr &m, int i, int ox, int oy, int scr, bool old)
{
    if(Link.q30_no_platform())
        return false;

    if(!q30_quest_rule(431))    // qr_MULTI_PLATFORM_FFC: he can go from one straight to another
    {
        if(g_plat >= 0 && (g_plat != i || g_plat_scr != scr))
            return false;

        g_plat = -1;
    }

    if((m.ffflags[i] & (ffPLATFORM | ffCHANGER)) != ffPLATFORM)
        return false;

    const bool broken = q30_version_rule(597);      // qr_BROKEN_SIDEVIEW_SOLID_FFC_COLLISION
    Box f = ffc_box(m, i, ox, oy);

    if(old && &m == &tmpscr[0] && q30_ffoldx[i] != NOT_SEEN)
    {
        f.x = q30_ffoldx[i];
        f.y = q30_ffoldy[i];
    }

    const int64_t x = raw(Link.x), y = raw(Link.y);
    const int64_t hx = old && !broken ? g_hero_ox : x, hy = old && !broken ? g_hero_oy : y;

    if(q30_sideview_gravity(tmpscr))
    {
        if(!q30_ffc_solid(m, i) || iabs(hy + 16 * Q30_PX - f.y) > Q30_PX / 2 || f.x > hx + 12 * Q30_PX || f.x + f.w <= hx + 4 * Q30_PX)
            return false;
    }
    else
    {
        if(Link.q30_hz() != (fix)0)
            return false;

        const int64_t T = 3 * Q30_PX, mid = (Link.getBigHitbox() ? 8 : 12) * Q30_PX;

        // (upstream's old test has no offset on y)
        if(!f.hits(old ? Box(hx + 8 * Q30_PX - T, hy + mid, T * 2, T * 2) : Box(x + 8 * Q30_PX - T, y + mid - T, T * 2, T * 2)))
            return false;
    }

    g_plat = i;
    g_plat_scr = scr;
    return true;
}

// upstream's on_ffc_platform(): Link stands on an FFC that carries him
bool q30_on_platform()
{
    if(!q30_active() || Link.q30_no_platform())
        return false;

    const mapscr &m = tmpscr[0];

    if(g_plat >= 0)
    {
        if(g_plat_scr == currscr)
        {
            if(on_platform(m, g_plat, 0, 0, currscr, false))
                return true;
        }
        else if(q30_region_find_ffc([&](const mapscr &s, int i, int ox, int oy, int scr) {
                    return scr == g_plat_scr && i == g_plat && on_platform(s, i, ox, oy, scr, false); }))
            return true;
    }

    for(int i = 0, n = m.ffc_count(); i < n; ++i)
        if((m.ffflags[i] & ffPLATFORM) && on_platform(m, i, 0, 0, currscr, false))
            return true;

    return q30_region_find_ffc([&](const mapscr &s, int i, int ox, int oy, int scr) {
        return (s.ffflags[i] & ffPLATFORM) && on_platform(s, i, ox, oy, scr, false); });
}

bool q30_has_platform() { return g_plat >= 0 && q30_active(); }      // (upstream's platform_ffc isn't null)
void q30_clear_platform() { g_plat = g_plat_scr = -1; }

// Each frame, before anything moves (upstream's check_platform_ffc)
void q30_check_platform()
{
    if(g_plat < 0)
        return;

    const int i = g_plat, scr = g_plat_scr;
    const bool still = scr == currscr ? (i < tmpscr->ffc_count() && on_platform(tmpscr[0], i, 0, 0, scr, false))
        : q30_region_find_ffc([&](const mapscr &s, int k, int ox, int oy, int n) { return n == scr && k == i && on_platform(s, k, ox, oy, n, false); });

    if(!still)
    {
        q30_clear_platform();
        q30_on_platform();
    }
}

// ---- moving -------------------------------------------------------------------------------------

// Link's frame is over: upstream's solid_update keeps where he is as his old position
void q30_solid_hero_moved()
{
    g_hero_ox = (int)raw(Link.x);
    g_hero_oy = (int)raw(Link.y);
}

// upstream's solpush_walkflag, at a point zfix rounds to a pixel
static bool push_wall(int64_t rx, int64_t ry)
{
    const int px = round_px(rx), py = round_px(ry);
    int bl, bt, br, bb;
    q30_region_bounds(&bl, &bt, &br, &bb);

    if(px < bl || py < bt - (q30_sideview_gravity(tmpscr) ? 16 : 0) || px >= br + 16 || py >= bb + 16)
        return true;

    if(blockmoving && !g_through_block && mblock2.hit(px, py, 0, 1, 1, 16))
        return true;

    return q30_solid_ffc_box(px, py, 1, 1) || _walkflag(px, py, 1);
}

// upstream's HeroClass::push_pixel, one way at a time
static bool push_pixel(int64_t dx, int64_t dy)
{
    const int64_t P = Q30_PX, x = raw(Link.x), y = raw(Link.y), top = Link.getBigHitbox() ? 0 : 8 * P;
    bool wall;

    if(dx)
    {
        const int64_t cx = (dx > 0 ? x + 15 * P : x) + dx;
        wall = push_wall(cx, y + top) || push_wall(cx, y + 8 * P) || ((round_px(y) & 7) && push_wall(cx, y + 15 * P));

        if(!wall)
            Link.x = (fix)((x + dx) / double(P));
    }
    else
    {
        const int64_t cy = (dy > 0 ? y + 15 * P : y + top) + dy;
        wall = push_wall(x, cy) || push_wall(x + 8 * P, cy) || ((round_px(x) & 7) && push_wall(x + 15 * P, cy));

        if(!wall)
            Link.y = (fix)((y + dy) / double(P));
    }

    return !wall;
}

// upstream's HeroClass::push_move
static void push_hero(int64_t dx, int64_t dy)
{
    const bool old_way = q30_version_rule(586);     // qr_BROKEN_PLAYER_SOLIDPUSH

    while(dx || dy)
    {
        const int pit = q30_pit_check_slide();

        if(old_way ? pit != -1 : pit == -2)
            break;

        if(dy)
        {
            const int64_t c = iabs(dy) >= Q30_PX ? (dy < 0 ? -Q30_PX : Q30_PX) : dy;
            dy = push_pixel(0, c) ? dy - c : 0;
        }

        if(dx)
        {
            const int64_t c = iabs(dx) >= Q30_PX ? (dx < 0 ? -Q30_PX : Q30_PX) : dx;
            dx = push_pixel(c, 0) ? dx - c : 0;
        }
    }
}

// The current screen's FFC i has been moved, or put somewhere (push false): upstream's ffcdata::solid_update
void q30_ffc_moved(int i, bool push)
{
    if(!q30_active())
        return;

    const mapscr &m = tmpscr[0];
    const int ox = q30_ffoldx[i], oy = q30_ffoldy[i];

    if(push && ox != NOT_SEEN && (ox != m.ffx[i] || oy != m.ffy[i]))
    {
        const int64_t dx = int64_t(m.ffx[i]) - ox, dy = int64_t(m.ffy[i]) - oy;
        const bool carries = (m.ffflags[i] & ffPLATFORM) != 0;

        if(carries && on_platform(m, i, 0, 0, currscr, true))
        {
            Through t(q30_version_rule(597) ? g_through_scr : &m, q30_version_rule(597) ? g_through : i);
            push_hero(dx, dy);
        }
        else if(q30_hookshot_on_ffc(i))     // (nothing stops him, as upstream)
        {
            // (setXfix takes the hook, its handle and the chain along)
            if(dx)
                Link.setXfix(Link.x + fix(dx / double(Q30_PX)));

            if(dy)
                Link.setYfix(Link.y + fix(dy / double(Q30_PX)));
        }

        if(q30_ffc_solid(m, i))
        {
            const Box o = ffc_box(m, i);
            const bool broken = q30_version_rule(597);

            // Link (upstream's HeroClass::solid_push): one that carries him doesn't push him
            if(!toogam && (q30_version_rule(586) || Link.getAction() != drowning)
               && (broken || !(on_platform(m, i, 0, 0, currscr, true) || on_platform(m, i, 0, 0, currscr, false))))
            {
                const int64_t top = Link.getBigHitbox() ? 0 : 8 * Q30_PX;
                int64_t px, py;
                push_amount(Box(raw(Link.x), raw(Link.y) + top, 16 * Q30_PX, 16 * Q30_PX - top), o, ox, oy, q30_sideview_gravity(tmpscr),
                            !broken || !q30_on_platform(), px, py);

                if(px || py)
                {
                    if(!(m.ffflags[i] & ffETHEREAL))
                        q30_ffc_push_damage(i, m.ffdata[i]);

                    Through t(&m, i);
                    push_hero(px, py);
                }
            }

            Through t(&m, i);

            for(int g = 0; g < guys.Count(); ++g)
                push_enemy((enemy *)guys.spr(g), o, ox, oy);
        }
    }

    q30_ffoldx[i] = m.ffx[i];
    q30_ffoldy[i] = m.ffy[i];
    q30_ffsolid[i] = q30_ffc_solid(m, i);
}

// The moving push block went from ox, oy to where it is now: upstream's movingblock::solid_update
void q30_block_moved(double ox, double oy)
{
    if(!q30_active() || !block_solid())
        return;

    const Box o = block_box();
    const int64_t bx = llround(ox * Q30_PX), by = llround(oy * Q30_PX);

    if(o.x == bx && o.y == by)
        return;

    g_through_block = true;

    if(!toogam && (q30_version_rule(586) || Link.getAction() != drowning))
    {
        const int64_t top = Link.getBigHitbox() ? 0 : 8 * Q30_PX;
        int64_t px, py;
        push_amount(Box(raw(Link.x), raw(Link.y) + top, 16 * Q30_PX, 16 * Q30_PX - top), o, bx, by, q30_sideview_gravity(tmpscr),
                    !q30_version_rule(597) || !q30_on_platform(), px, py);

        if(px || py)
            push_hero(px, py);
    }

    for(int g = 0; g < guys.Count(); ++g)
        push_enemy((enemy *)guys.spr(g), o, bx, by);

    g_through_block = false;
}

// upstream's ffcdata::updateSolid: how it moved before its solidity changed doesn't count
void q30_ffc_solidity(int i)
{
    if(!q30_active())
        return;

    const mapscr &m = tmpscr[0];
    const unsigned char solid = q30_ffc_solid(m, i);

    if(solid == q30_ffsolid[i])
        return;

    q30_ffsolid[i] = solid;

    if(q30_ffoldx[i] != NOT_SEEN)
    {
        q30_ffoldx[i] = m.ffx[i];
        q30_ffoldy[i] = m.ffy[i];
    }
}

void q30_ffc_unseen(int *oldx, int *oldy)
{
    for(int i = 0; i < Q30_MAXFFCS; ++i)
        oldx[i] = oldy[i] = NOT_SEEN;
}
