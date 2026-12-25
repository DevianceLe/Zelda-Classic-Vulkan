//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  guys_move.cpp
//
//  How enemies move: where they can walk, turning, sliding, and the frames that go with it.
//  (part of guys.cpp until X.18)
//
//--------------------------------------------------------

#include "guys_local.h"

// a fix as upstream's zfix value (1/10000ths)
long q30_zf(fix f)
{
    return (long)floor(double(f) * 10000 + 0.5);
}

// Upstream's enemy::isOnSideviewPlatform (2.55/3.0): whether something holds the enemy up in sideview:
// ground, a slope, or the edge of a sideview platform or ladder (unless its editor flag 14 is on).
// With qr_BROKEN_ENEMY_SIDEVIEW_PLATFORM_HITBOX only the left half of each 16 pixels of its width
// is looked at, and with qr_OLD_250_ENEMY_SIDEVIEW_PLATFORM_HITBOX as well both halves, as in 2.50;
// without either, its whole hit box.
bool enemy::q30_on_sv_platform()
{
    const dword mf = q30_npc_moveflags(this);

    if((mf & 0x800) && (mf & 0x4000))   // move_ignore_solidity, move_new_movement
        return false;

    if(fall < 0 && !q30_version_rule(563))      // qr_BROKEN_SIDEVIEW_SPRITE_JUMP: it's jumping
        return false;

    const int w = (q30_sizeflags & 0x4) ? hxsz : 16, h = (q30_sizeflags & 0x8) ? hysz : 16;
    const long zx = q30_zf(x), zy = q30_zf(y);
    int l, t, r, b;
    q30_region_bounds(&l, &t, &r, &b);     // 0, 0, 256, 176 outside regions

    if(zy + h * 10000L >= b * 10000L && currscr >= 0x70 && !(tmpscr->flags2 & wfDOWN))
        return true;

    if(q30_slopes_here() && q30_check_slope((int)zx, (int)zy + 10000, w * 10000, h * 10000, false, false) != 0)
        return true;

    const bool platforms = !q30_eflag(14);

    // (solid ground is looked at with the fraction cut off, platforms at the nearest pixel)
    if(q30_version_rule(584))
    {
        const bool two_points = q30_version_rule(495);
        const int wy = (int)floor((zy + h * 10000L) / 10000.0), py = q30_zfix_int(zy) + h;

        for(int nx = q30_zfix_int(zx + 40000L); nx * 10000L <= zx + (w - 4) * 10000L; nx += 16)
        {
            // (two tests of one point: with two, 2.53's walkflag takes a platform at any height)
            if(_walkflag(nx, wy, 1) || (two_points && _walkflag(nx + 8, wy, 1)))
                return true;

            if(platforms && py % 16 == 0 && (q30_sideview_platform_at(nx, py) || (two_points && q30_sideview_platform_at(nx + 8, py))))
                return true;
        }

        return false;
    }

    const int lx = q30_zfix_int(zx + (hxofs + 4) * 10000L), rx = q30_zfix_int(zx + (hxofs + w - 4) * 10000L);
    const int py = q30_zfix_int(zy + (hyofs + h) * 10000L);

    for(int nx = lx; ; nx += 4)
    {
        if(nx > rx)
            nx = rx;

        if(_walkflag(nx, py, 1) || (platforms && py % 16 == 0 && q30_sideview_platform_at(nx, py)))
            return true;

        if(nx == rx)
            return false;
    }
}

// The sideview half of upstream's fall in enemy::animate (2.55/3.0).
void enemy::q30_sv_fall()
{
    const int grav = q30_sprite_gravity(this), termv = q30_sprite_terminalv(this);
    const bool on = q30_on_sv_platform();

    if(q30_compat_rule(352))    // qr_OLD_SIDEVIEW_LANDING_CODE
    {
        const int h = (q30_sizeflags & 0x8) ? hysz : 16;

        if(on)
        {
            if(fall != 0)   // Only fix pos once
            {
                const int c = q30_zfix_int(q30_zf(y));
                y = c - c % 8;
            }

            fall = 0;
            return;
        }

        // onto a sideview platform's edge
        const int fy = q30_zfix_int(q30_zf(y)) + h - 1;
        const long zfall = q30_zf(fall) / 100;

        if(fall > 0 && !q30_eflag(14) &&
           q30_sideview_platform_at(q30_zfix_int(q30_zf(x) + 40000L), q30_zfix_int(q30_zf(y) + zfall) + h - 1) &&
           ((fy + q30_zfix_int(q30_zf(fall)) / 100) & 0xF0) != (fy & 0xF0))
        {
            const int c = q30_zfix_int(q30_zf(y) + zfall);
            y = c - c % 16;
            fall = 0;
            return;
        }

        y = fix((q30_zf(y) + q30_zf(fall) / 100) / 10000.0);

        if(fall <= termv)
            fall += grav;

        return;
    }

    if(on)
    {
        fall = 0;
        return;
    }

    // a pixel at a time, so it lands on whatever it comes to first
    fix amount = fall/100;
    bool hit = false;

    while(amount >= 1 && !hit)
    {
        amount -= 1;
        y += 1;

        if(q30_on_sv_platform())
        {
            y = q30_zfix_int(q30_zf(y));
            amount = 0;
            hit = true;
        }
    }

    if(amount > 0)
        y += amount;
    else if(amount < 0 && !(q30_version_rule(563) && (q30_npc_moveflags(this) & 0x01)))
        hit = !q30_npc_jump_step(this, (q30_zf(fall) / 100) / 10000.0);     // (with the rule upstream's movexy doesn't go up)

    y = fix(q30_zf(y) / 10000.0);

    if(hit)
        fall = 0;
    else if(fall <= termv)
        fall += grav;
}

// 2.55/3.0: the enemy editor's flag 5 for the old bosses (upstream's ENEMY_FLAG5): Aquamentus,
// Gohma, Moldorm, Lanmola and Gleeok stay where the screen places them, not at their fixed spot
bool q30_eflag5(int id)
{
    const Q30GuyData *g = q30_active() ? q30_guy_data(id & 0xFFF) : NULL;
    return g && (g->editorflags & 0x10);
}

// 2.55/3.0: a step's probe offset as upstream's zfix makes it an int, a half away from zero
// (canmove's -1.5 is -2 there); 2.53's fix rounds a half up
static int q30_probe_int(fix f)
{
    return int(f) - ((q30_active() && f.v < 0 && (f.v & 0xFFFF) == 0x8000) ? 1 : 0);
}

// returns true if next step is ok, false if there is something there
// 2.55/3.0 (upstream's canmove): an enemy with the size tab's hit size or offset looks at every
// 16 pixels across its hit box (and its last pixel), from its hit offset; an off-grid one at
// every 8, and may be smaller than a tile. (Upstream counts its tries as size / step.) Going
// diagonally it looks at all of the box, moved up or down and moved to the side.
bool enemy::q30_canmove(int ndir,fix s,int special,int dx1,int dy1,int dx2,int dy2)
{
    const bool offgrid = q30_offgrid();
    const int xo = (q30_sizeflags & 0x020) ? hxofs : 0, yo = (q30_sizeflags & 0x040) ? hyofs : 0;
    const int w = zc_max(offgrid ? 0 : 16, (q30_sizeflags & 0x004) ? hxsz : 16);
    const int h = zc_max(offgrid ? 0 : 16, (q30_sizeflags & 0x008) ? hysz : 16);
    // (upstream: the side probes start at the top row; 8 down when it goes diagonally down)
    const int sv = (ndir == 11 || ndir == r_down || ndir == 13 || ndir == l_down) ? 8 : (q30_sideview_gravity(tmpscr)) ? 7 : 0;
    const int ex = int(x) + xo, ey = int(y) + yo;
    s += 0.5;

    // free across the width at y+dy / down the height at x+dx (the flier check moved by fd: down
    // and right, by the size past a tile, as upstream)
    struct Box
    {
        enemy *e; int ex, ey, w, h, sv, step, ndir;
        // tx, ty: the spot of the box that looks
        bool blocked(int px, int py, int fx, int fy, int sp, int tx, int ty) { return e->m_walkflag(px, py, sp, ex+tx, ey+ty, ndir) || e->flyerblocked(fx, fy, sp); }
        bool row(int dy, int sp, int fd = 0)
        {
            if(w / step <= 0)
                return false;
            for(int n = w / step, t = 0; n > 0; --n, t += step)
                if(blocked(ex+t, ey+dy, ex+t, ey+dy+fd, sp, t, 0))
                    return false;
            return !(w % 16) || !blocked(ex+w-1, ey+dy, ex+w-1, ey+dy+fd, sp, w-1, 0);
        }
        bool col(int dx, int sp, int fd = 0)
        {
            if(h / step <= 0)
                return false;
            for(int n = h / step, t = 0; n > 0; --n, t += step)
                if(blocked(ex+dx, ey+t+sv, ex+dx+fd, ey+t+8, sp, 0, t))
                    return false;
            return !(h % 16) || !blocked(ex+dx, ey+h-1+sv, ex+dx+fd, ey+h-1+8, sp, 0, h-1);
        }
        bool spot(int tx, int ty, int dx, int dy, int sp)
        {
            return !blocked(ex+tx, ey+dy+ty, ex+tx, ey+dy+ty, sp, tx, ty) && !blocked(ex+dx+tx, ey+sv+ty, ex+dx+tx, ey+8+ty, sp, tx, ty);
        }
        bool line(int tx, int dx, int dy, int sp)
        {
            for(int n = h / step, t = 0; n > 0; --n, t += step)
                if(!spot(tx, t, dx, dy, sp))
                    return false;
            return !(h % 16) || spot(tx, h-1, dx, dy, sp);
        }
        bool diag(int dx, int dy, int sp)
        {
            if(w / step <= 0 || h / step <= 0)
                return false;
            for(int n = w / step, t = 0; n > 0; --n, t += step)
                if(!line(t, dx, dy, sp))
                    return false;
            return !(w % 16) || line(w-1, dx, dy, sp);
        }
    } b = { this, ex, ey, w, h, sv, offgrid ? 8 : 16, ndir };

    const int up_y = q30_probe_int(dy1-s), down_y = dy2+s, left_x = q30_probe_int(dx1-s), right_x = dx2+s;

    switch(ndir)
    {
    case 8:
    case up:
        if(canfall(id) && q30_sideview_gravity(tmpscr))
            return false;

        return b.row(up_y, (special==spw_clipbottomright)?spw_none:special);

    case 12:
    case down:
        if(canfall(id) && q30_sideview_gravity(tmpscr))
            return false;

        return b.row(down_y, special, zc_max(h-16, 0));

    case 14:
    case left:
        return b.col(left_x, (special==spw_clipbottomright||special==spw_clipright)?spw_none:special);

    case 10:
    case right:
        return b.col(right_x, special, zc_max(w-16, 0));

    case 9:
    case r_up:
        return b.diag(right_x, up_y, special);

    case 11:
    case r_down:     // (dx takes dy2 and dy stays 0, as in 2.53 and upstream)
        return b.diag(down_y, 0, special);

    case 13:
    case l_down:
        return b.diag(left_x, down_y, special);

    case 15:
    case l_up:
        return b.diag(left_x, up_y, special);

    default:
        db=99;
        return true;
    }
}

// upstream's canmove forms without a box: the hit size, rounded up to whole tiles
void enemy::q30_move_box(int &dx2, int &dy2)
{
    if(q30_sizeflags & 0x004)
        dx2 = ((hxsz % 16) ? hxsz + 16 - (hxsz % 16) : hxsz) - 1;
    if(q30_sizeflags & 0x008)
        dy2 = ((hysz % 16) ? hysz + 16 - (hysz % 16) : hysz) - 1;
}

bool g_q30_turn_old = false;     // (upstream's canmove_old and newdir_8_old, a stuck Moldorm's: 2.53's own)

bool enemy::canmove(int ndir,fix s,int special,int dx1,int dy1,int dx2,int dy2)
{
    if(q30_active() && !g_q30_turn_old)
        return q30_canmove(ndir,s,special,dx1,dy1,dx2,dy2);

    bool ok;
    int dx = 0, dy = 0;
    int sv = 8;
	
    //Why is this here??? Why is it needed???
    s += 0.5; // Make the ints round; doesn't seem to cause any problems.
    
    switch(ndir)
    {
    case 8:
    case up:
        if(canfall(id) && q30_sideview_gravity(tmpscr))
            return false;
            
        dy = q30_probe_int(dy1-s);
        special = (special==spw_clipbottomright)?spw_none:special;
        ok = !m_walkflag(x,y+dy,special, x, y) && !flyerblocked(x,y+dy, special);
        break;
        
    case 12:
    case down:
        if(canfall(id) && q30_sideview_gravity(tmpscr))
            return false;
            
        dy = dy2+s;
        ok = !m_walkflag(x,y+dy,special, x, y) && !flyerblocked(x,y+dy, special);
        break;
        
    case 14:
    case left:
        dx = q30_probe_int(dx1-s);
        sv = ((q30_sideview_gravity(tmpscr))?7:8);
        special = (special==spw_clipbottomright||special==spw_clipright)?spw_none:special;
        ok = !m_walkflag(x+dx,y+sv,special, x, y) && !flyerblocked(x+dx,y+8, special);
        break;
        
    case 10:
    case right:
        dx = dx2+s;
        sv = ((q30_sideview_gravity(tmpscr))?7:8);
        ok = !m_walkflag(x+dx,y+sv,special, x, y) && !flyerblocked(x+dx,y+8, special);
        break;
        
    case 9:
    case r_up:
        dx = dx2+s;
        dy = q30_probe_int(dy1-s);
        ok = !m_walkflag(x,y+dy,special, x, y) && !m_walkflag(x+dx,y+sv,special, x, y) &&
             !flyerblocked(x,y+dy, special) && !flyerblocked(x+dx,y+8, special);
        break;
        
    case 11:
    case r_down:
        dx = dx2+s;
        dx = dy2+s;
        ok = !m_walkflag(x,y+dy,special, x, y) && !m_walkflag(x+dx,y+sv,special, x, y) &&
             !flyerblocked(x,y+dy, special) && !flyerblocked(x+dx,y+8, special);
        break;
        
    case 13:
    case l_down:
        dx = q30_probe_int(dx1-s);
        dy = dy2+s;
        ok = !m_walkflag(x,y+dy,special, x, y) && !m_walkflag(x+dx,y+sv,special, x, y) &&
             !flyerblocked(x,y+dy, special) && !flyerblocked(x+dx,y+8, special);
        break;
        
    case 15:
    case l_up:
        dx = q30_probe_int(dx1-s);
        dy = q30_probe_int(dy1-s);
        ok = !m_walkflag(x,y+dy,special, x, y) && !m_walkflag(x+dx,y+sv,special, x, y) &&
             !flyerblocked(x,y+dy, special) && !flyerblocked(x+dx,y+8, special);
        break;
        
    default:
        db=99;
        return true;
    }
    
    return ok;
}


bool enemy::canmove(int ndir,fix s,int special)
{
    int dx2 = 15, dy2 = 15;
    q30_move_box(dx2, dy2);
    return canmove(ndir,s,special,0,-8,dx2,dy2);
}

bool enemy::canmove(int ndir,int special)
{
    bool dodongo_move=true; //yes, it's an ugly hack, but we're going to rewrite everything later anyway - DN
    
    if(special==spw_clipright&&ndir==right)
    {
        dodongo_move=canmove(ndir,(fix)1,special,0,-8,31,15);
    }
    
    int dx2 = 15, dy2 = 15;
    q30_move_box(dx2, dy2);
    return canmove(ndir,(fix)1,special,0,-8,dx2,dy2)&&dodongo_move;
}

bool enemy::canmove(int ndir)
{
    return canmove(ndir,(fix)1,spw_none,0,-8,15,15);
}

// The bait an enemy goes for. 2.55/3.0's has a range (its item's attribute 2, 0 for none), and with
// qr_FIND_CLOSEST_BAIT (294) the closest one counts, else only the first.
static int q30_bait(enemy *e)
{
    const int first = Lwpns.idFirst(wBait);

    if(first < 0 || !q30_active())
        return first;

    int best = -1;
    double range = 0;

    for(int i = first; i < Lwpns.Count(); ++i)
    {
        weapon *w = (weapon *)Lwpns.spr(i);

        if(w->id != wBait)
            continue;

        const double d = distance(e->x, e->y, w->x, w->y);
        const long reach = w->parentitem > -1 ? itemsbuf[w->parentitem].misc2 : 0;

        // (upstream looks past a first bait out of its range only never: nothing is closer than -1)
        if((d < reach || !reach) && (best < 0 || d < range))
        {
            best = i;
            range = d;
        }
        else if(i == first)
            return -1;

        if(!q30_quest_rule(294))
            break;
    }

    return best;
}

// 2.55/3.0: does this enemy run from the bait? (a negative appetite, or the bait's flag 1)
static bool q30_bait_repels(int grumble, int w)
{
    const int item = ((weapon *)Lwpns.spr(w))->parentitem;
    return q30_active() && (grumble < 0 || (item > -1 && (itemsbuf[item].flags & ITEM_FLAG1)));
}

// 8-directional
void enemy::newdir_8(int newrate,int newhoming,int special,int dx1,int dy1,int dx2,int dy2)
{
    int ndir=0;
    const bool old = g_q30_turn_old;
    const bool straight = canmove(dir,step,special,dx1,dy1,dx2,dy2);
    g_q30_turn_old = false;     // (only that look is the old one)
    
    // can move straight, check if it wants to turn
    if(straight)
    {
        if(grumble && (zc_game_rand()&4)<(q30_active() && !old ? abs(grumble) : grumble)) //Homing
        {
            int w = old ? Lwpns.idFirst(wBait) : q30_bait(this);
            
            if(w>=0)
            {
                int bx = Lwpns.spr(w)->x;
                int by = Lwpns.spr(w)->y;
                
                ndir = (bx<x) ? left : (bx!=x) ? right : 0;
                
                if(abs(int(y)-by)>14)
                {
                    if(ndir>0)  // Already left or right
                    {
                        // Making the diagonal directions
                        ndir += (by<y) ? 2 : 4;
                    }
                    else
                    {
                        ndir = (by<y) ? up : down;
                    }
                }
                
                if(q30_bait_repels(grumble, w))
                    ndir = oppositeDir[ndir];

                if(canmove(ndir,special))
                {
                    dir=ndir;
                    return;
                }
            }
        }
        
        // Homing added.
        if(newhoming && (zc_game_rand()&255)<(q30_active() && !old ? abs(newhoming) : newhoming))
        {
            ndir = lined_up(8,true);

            if(q30_active() && !old && newhoming < 0 && ndir >= 0)    // (a negative homing factor flees)
                ndir = oppositeDir[ndir];
            
            if(ndir>=0 && canmove(ndir,special))
            {
                dir=ndir;
            }
            
            return;
        }
        
        int r=zc_game_rand();
        
        if(newrate>0 && !(r%newrate))
        {
            ndir = ((dir+((r&64)?-1:1))&7)+8;
            int ndir2=((dir+((r&64)?1:-1))&7)+8;
            
            if(canmove(ndir,step,special,dx1,dy1,dx2,dy2))
                dir=ndir;
            else if(canmove(ndir2,step,special,dx1,dy1,dx2,dy2))
                dir=ndir2;
                
            if(dir==ndir && (newrate>=4)) // newrate>=4, otherwise movement is biased toward upper-left
                // due to numerous lost fractional components. -L
            {
                x.v&=0xFFFF0000;
                y.v&=0xFFFF0000;
            }
        }
        
        return;
    }
    
    // can't move straight, must turn
    int i=0;
    
    for(; i<32; i++)  // Try random dir
    {
        ndir=(zc_game_rand()&7)+8;
        
        if(canmove(ndir,step,special,dx1,dy1,dx2,dy2))
            break;
    }
    
    if(i==32)
    {
        for(ndir=8; ndir<16; ndir++)
        {
            if(canmove(ndir,step,special,dx1,dy1,dx2,dy2))
                goto ok;
        }
        
        ndir = (q30_sideview_gravity(tmpscr)) ? (zc_game_rand()&1 ? left : right) : -1;  // Sideview enemies get trapped if their dir becomes -1
    }
    
ok:
    dir=ndir;
    x.v&=0xFFFF0000;
    y.v&=0xFFFF0000;
}

void enemy::newdir_8(int newrate,int newhoming,int special)
{
    newdir_8(newrate,newhoming,special,0,-8,15,15);
}

// one step of a slide, stopping on the grid at whatever is in the way (upstream keeps it on the
// screen's top and left edges where the new knockback collision lets it get there)
void enemy::q30_slide_step(int px, bool edges)
{
    switch(sclk>>8)
    {
    case up:
        y-=px;
        break;
        
    case down:
        y+=px;
        break;
        
    case left:
        x-=px;
        break;
        
    case right:
        x+=px;
        break;
    }
    
    if(!canmove(sclk>>8,(fix)0,0))
    {
        switch(sclk>>8)
        {
        case up:
        case down:
            if(edges && y < 0)
                y=0;
            else if((int(y)&15) > 7)
                y=q30_tile16(int(y))+16;
            else
                y=q30_tile16(int(y));
                
            break;
            
        case left:
        case right:
            if(edges && x < 0)
                x=0;
            else if((int(x)&15) > 7)
                x=q30_tile16(int(x))+16;
            else
                x=q30_tile16(int(x));
                
            break;
        }
        
        sclk=0;
        clk3=0;
    }
}

// makes the enemy slide backwards when hit
// sclk: first byte is clk, second byte is dir
bool enemy::slide()
{
    if(sclk==0 || q30_out_of_hp(this))
        return false;

    Q30KnockbackMove q30_kb;    // (2.55/3.0: onto a pit, if it can fall)
    bool no_slide = false;
    const int kbspeed = q30_active() ? q30_npc_knockback(this, &no_slide) : 4;

    if(no_slide)
    {
        sclk=0;

        if(!q30_offgrid())
        {
            x = (int(x)+8)&~15;
            y = (int(y)+8)&~15;
        }

        return false;
    }

    // 2.55/3.0: qr_OLD_ENEMY_KNOCKBACK_COLLISION (186) off looks only as far as the enemy will go
    const bool newkb = !q30_version_rule(186);

    if((sclk&255)==16 && (newkb && kbspeed == 4 ? !canmove(sclk>>8,(fix) (dmisc2==e2tSPLITHIT ? 1 : 4),0,0,0,15,15)
                                                : !canmove(sclk>>8,(fix) (dmisc2==e2tSPLITHIT ? 1 : 12),0)))
    {
        sclk=0;
        return false;
    }
    
    --sclk;
    
    switch(sclk>>8)
    {
	    case up:
	    {
		if(y<=(dmisc2==e2tSPLITHIT || newkb ? 0 : 16)) //vires
		{
		    sclk=0;
		    return false;
		}
		if ( dmisc2==e2tSPLITHIT && !canmove(sclk>>8,(fix)(4),0) ) { sclk=0; return false; } //vires
		
		break;
	    }
	    case down:
	    {
		if(y>=(dmisc2==e2tSPLITHIT ? 150 : 160)) //was 160 --changed for vires bug. 
		{
		    sclk=0;
		    return false;
		}
		if ( dmisc2==e2tSPLITHIT && !canmove(sclk>>8,(fix)(4),0) ) { sclk=0; return false; } //vires
		
		break;
	    }
	    case left:
	    {
		if(x<=(dmisc2==e2tSPLITHIT || newkb ? 0 : 16))
		{
		    sclk=0;
		    return false;
		}
		if ( dmisc2==e2tSPLITHIT && !canmove(sclk>>8,(fix)(4),0) ) { sclk=0; return false; }
		
		break;
	    }
	    case right:
	    {
		if(x>=(dmisc2==e2tSPLITHIT ? 255 : 240)) //vires
		{
		    sclk=0;
		    return false;
		}
		if ( dmisc2==e2tSPLITHIT && !canmove(sclk>>8,(fix)(4),0) ) { sclk=0; return false; } //vires
		break;
	    }
    }
    
    if(q30_active() && kbspeed != 4)
    {
        // a script's npc->KnockbackSpeed: at most 8 pixels between two looks at what is in the way
        for(int left_px = kbspeed; left_px > 0 && sclk; left_px -= 8)
            q30_slide_step(zc_min(8, left_px), newkb);
    }
    else
        q30_slide_step(4, newkb);

    if((sclk&255)==0)
        sclk=0;
        
    return true;
}

bool enemy::can_slide()
{
    if(sclk==0 || q30_out_of_hp(this))
        return false;

    bool no_slide = false;
    const int kbspeed = q30_active() ? q30_npc_knockback(this, &no_slide) : 4;
        
    if((sclk&255)==16 && !canmove(sclk>>8,(fix)(!q30_version_rule(186) && kbspeed == 4 ? 4 : 12),0))
    {
        return false;
    }
    
    return true;
}

bool enemy::fslide()
{
    if(sclk==0 || q30_out_of_hp(this))
        return false;
        
    if((sclk&255)==16 && !canmove(sclk>>8,(fix)12,spw_floater))
    {
        sclk=0;
        return false;
    }
    
    --sclk;
    
    switch(sclk>>8)
    {
    case up:
        if(y<=16)
        {
            sclk=0;
            return false;
        }
        
        break;
        
    case down:
        if(y>=160)
        {
            sclk=0;
            return false;
        }
        
        break;
        
    case left:
        if(x<=16)
        {
            sclk=0;
            return false;
        }
        
        break;
        
    case right:
        if(x>=240)
        {
            sclk=0;
            return false;
        }
        
        break;
    }
    
    switch(sclk>>8)
    {
    case up:
        y-=4;
        break;
        
    case down:
        y+=4;
        break;
        
    case left:
        x-=4;
        break;
        
    case right:
        x+=4;
        break;
    }
    
    if(!canmove(sclk>>8,(fix)0,spw_floater))
    {
        switch(sclk>>8)
        {
        case up:
        case down:
            if((int(y)&15) > 7)
                y=q30_tile16(int(y))+16;
            else
                y=q30_tile16(int(y));
                
            break;
            
        case left:
        case right:
            if((int(x)&15) > 7)
                x=q30_tile16(int(x))+16;
            else
                x=q30_tile16(int(x));
                
            break;
        }
        
        sclk=0;
        clk3=0;
    }
    
    if((sclk&255)==0)
        sclk=0;
        
    return true;
}

// changes enemy's direction, checking restrictions
// rate:   0 = no random changes, 16 = always random change
// homing: 0 = none, 256 = always
// grumble 0 = none, 4 = strongest appetite
void enemy::newdir(int newrate,int newhoming,int special)
{
    int ndir=-1;
    
    if(grumble && (zc_game_rand()&3)<(q30_active() ? abs(grumble) : grumble))
    {
        int w = q30_bait(this);
        
        if(w>=0)
        {
            int bx = Lwpns.spr(w)->x;
            int by = Lwpns.spr(w)->y;
            
            if(abs(int(y)-by)>14)
            {
                ndir = (by<y) ? up : down;

                if(q30_bait_repels(grumble, w))
                    ndir = oppositeDir[ndir];
                
                if(canmove(ndir,special))
                {
                    dir=ndir;
                    return;
                }
            }
            
            ndir = (bx<x) ? left : right;

            if(q30_bait_repels(grumble, w))
                ndir = oppositeDir[ndir];
            
            if(canmove(ndir,special))
            {
                dir=ndir;
                return;
            }
        }
    }
    
    if((zc_game_rand()&255)<(q30_active() ? abs(newhoming) : newhoming))
    {
        ndir = lined_up(8,false);

        if(q30_active() && newhoming < 0 && ndir >= 0)
            ndir = oppositeDir[ndir];
        
        if(ndir>=0 && canmove(ndir,special))
        {
            dir=ndir;
            return;
        }
    }
    
    int i=0;
    
    for(; i<32; i++)
    {
        int r=zc_game_rand();
        
        if((r&15)<newrate)
            ndir=(r>>4)&3;
        else
            ndir=dir;
            
        if(canmove(ndir,special))
            break;
    }
    
    if(i==32)
    {
        for(ndir=0; ndir<4; ndir++)
        {
            if(canmove(ndir,special))
                goto ok;
        }
        
        ndir = (q30_sideview_gravity(tmpscr)) ? (zc_game_rand()&1 ? left : right) : -1; // Sideview enemies get trapped if their dir becomes -1
    }
    
ok:
    dir = ndir;
}

void enemy::newdir()
{
    newdir(4,0,spw_none);
}

fix enemy::distance_left()
{
    int a2=x.v>>16;
    int b2=y.v>>16;
    
    switch(dir)
    {
    case up:
        return (fix)(b2&0xF);
        
    case down:
        return (fix)(16-(b2&0xF));
        
    case left:
        return (fix)(a2&0xF);
        
    case right:
        return (fix)(16-(a2&0xF));
    }
    
    return (fix)0;
}

// keeps walking around
void enemy::constant_walk(int newrate,int newhoming,int special)
{
    if(slide())
        return;
        
    if(clk<0 || dying || stunclk || watch || ceiling || q30_frozenclock)
        return;
        
    if(clk3<=0)
    {
        fix_coords(true);
        newdir(newrate,newhoming,special);
        
        if(step==0)
            clk3=0;
        else
            clk3=int(16.0/step);
    }
    else if(scored)
    {
        dir^=1;
        clk3=(q30_active() && step == 0) ? 32767 : int(16.0/step)-clk3;
    }
    
    if(!q30_active() || step != 0)     // (2.55/3.0: one that stands keeps its count)
        --clk3;

    move(step);
}

void enemy::constant_walk()
{
    constant_walk(4,0,spw_none);
}

int enemy::pos(int newx,int newy)
{
    return (newy<<8)+newx;
}

// for variable step rates
void enemy::variable_walk(int newrate,int newhoming,int special)
{
    if(slide())
        return;
        
    if(clk<0 || dying || stunclk || watch || step == 0 || ceiling || q30_frozenclock)
        return;
        
    fix dx = (fix)0;
    fix dy = (fix)0;
    
    switch(dir)
    {
    case 8:
    case up:
        dy-=step;
        break;
        
    case 12:
    case down:
        dy+=step;
        break;
        
    case 14:
    case left:
        dx-=step;
        break;
        
    case 10:
    case right:
        dx+=step;
        break;
        
    case 15:
    case l_up:
        dx-=step;
        dy-=step;
        break;
        
    case 9:
    case r_up:
        dx+=step;
        dy-=step;
        break;
        
    case 13:
    case l_down:
        dx-=step;
        dy+=step;
        break;
        
    case 11:
    case r_down:
        dx+=step;
        dy+=step;
        break;
    }
    
    if(((int(x)&15)==0 && (int(y)&15)==0 && clk3!=pos(x,y)) ||
            m_walkflag(int(x+dx),int(y+dy), spw_halfstep))
    {
        fix_coords();
        newdir(newrate,newhoming,special);
        clk3=pos(x,y);
    }
    
    move(step);
}

// pauses for a while after it makes a complete move (to a new square)
void enemy::halting_walk(int newrate,int newhoming,int special,int newhrate, int haltcnt)
{
    if(sclk && clk2)
    {
        clk3=0;
    }
    
    if(slide() || clk<0 || dying || stunclk || watch || ceiling || q30_frozenclock)
    {
        return;
    }
    
    if(clk2>0)
    {
        --clk2;
        return;
    }
    
    if(clk3<=0)
    {
        fix_coords(true);
        newdir(newrate,newhoming,special);
        clk3=int(16.0/step);
        
        if(clk2<0)
        {
            clk2=0;
        }
        else if((zc_game_rand()&15)<newhrate)
        {
            clk2=haltcnt;
            return;
        }
    }
    else if(scored)
    {
        dir^=1;
        
        clk3=(q30_active() && step == 0) ? 32767 : int(16.0/step)-clk3;
    }
    
    if(!q30_active() || step != 0)     // (2.55/3.0: one that stands keeps its count)
        --clk3;

    move(step);
}

// 8-directional movement, aligns to 8 pixels
void enemy::constant_walk_8(int newrate,int newhoming,int special)
{
    if(clk<0 || dying || stunclk || watch || ceiling || q30_frozenclock)
        return;
        
    if(clk3<=0)
    {
        newdir_8(newrate,newhoming,special);
        clk3=int(8.0/step);
    }
    
    if(!q30_active() || step != 0)     // (2.55/3.0: one that stands keeps its count)
        --clk3;

    move(step);
}

void enemy::halting_walk_8(int newrate,int newhoming, int newclk,int special,int newhrate, int haltcnt)
{
    if(clk<0 || dying || stunclk || watch || q30_frozenclock)
        return;
        
    if(!canmove(dir,step,special))
        clk3=0;
        
    if(clk2>0)
    {
        --clk2;
        return;
    }
    
    if(clk3<=0)
    {
        newdir_8(newrate,newhoming,special);
        clk3=newclk;
        
        if(clk2<0)
        {
            clk2=0;
        }
        else if((zc_game_rand()&15)<newhrate)
        {
            newdir_8(newrate,newhoming,special);
            clk2=haltcnt;
            return;
        }
    }
    
    --clk3;
    move(step);
}

// 8-directional movement, no alignment
void enemy::variable_walk_8(int newrate,int newhoming, int newclk,int special)
{
    if(clk<0 || dying || stunclk || watch || ceiling || q30_frozenclock)
        return;
        
    if(!canmove(dir,step,special))
        clk3=0;
        
    if(clk3<=0)
    {
        newdir_8(newrate,newhoming,special);
        clk3=newclk;
    }
    
    --clk3;
    move(step);
}

// same as above but with variable enemy size
void enemy::variable_walk_8(int newrate,int newhoming, int newclk,int special,int dx1,int dy1,int dx2,int dy2)
{
    if(clk<0 || dying || stunclk || watch || ceiling || q30_frozenclock)
        return;
        
    if(!canmove(dir,step,special,dx1,dy1,dx2,dy2))
        clk3=0;
        
    if(clk3<=0)
    {
        newdir_8(newrate,newhoming,special,dx1,dy1,dx2,dy2);
        clk3=newclk;
    }
    
    --clk3;
    move(step);
}

// the variable speed floater movement
// ms is max speed
// ss is step speed
// s is step count
// p is pause count
// g is graduality :)

void enemy::floater_walk(int newrate,int newclk,fix ms,fix ss,int s,int p, int g)
{
    ++clk2;

    if(q30_active())
    {
        // 2.55/3.0 (upstream's floater_walk): the stop roll from attributes 14 and 15, a speed-up
        // with no step count (s < 0: a keese's attribute 18), and no landing over a pitfall (one
        // diagonal of the hit box, as upstream's enemy::overpit)
        bool over_pit = false;

        for(int q = 0; q < hysz && !over_pit; ++q)
            over_pit = q30_pitfall_at(int(x)+q+hxofs, int(y)+q+hyofs);

        if(dmisc1 && over_pit)
            p = 0;

        switch(movestatus)
        {
        case 0:
            if(clk2>=p)
            {
                movestatus=1;
                clk2=0;
            }

            break;

        case 1:
            if(s >= 0)
            {
                if(clk2<g*s)
                {
                    if(!((clk2-1)%g))
                        step+=ss;
                }
                else
                {
                    movestatus=2;
                    clk2=0;
                }
            }
            else if(step < ms)
            {
                if(g <= 0 || !((clk2-1)%g))     // (upstream divides by 0 there)
                {
                    step+=ss;

                    if(step >= ms)
                        step = ms;
                }
            }
            else
            {
                step = ms;
                movestatus=2;
                clk2=0;
            }

            break;

        case 2:
            step=ms;

            if(clk2>(dmisc15>0?dmisc15:48) && !(zc_game_rand()%(dmisc14>0?dmisc14:768)))
            {
                step = (s >= 0) ? ss*s : ms;
                movestatus=3;
                clk2=0;
            }

            break;

        case 3:
            if(s >= 0)
            {
                if(clk2<=g*s)
                {
                    if(over_pit)
                    {
                        if(dmisc1)
                            step=ms;
                    }
                    else if(!(clk2%g) && !dmisc1)
                        step-=ss;
                }
                else if(over_pit && !dmisc1)
                    --clk2;
                else
                {
                    movestatus=0;

                    if(dmisc1 && !over_pit)
                        step=0;

                    clk2=0;
                }
            }
            else if(step > 0)
            {
                if(over_pit)
                {
                    if(dmisc1)
                        step=ms;
                }
                else if(g <= 0 || !(clk2%g))
                    step-=ss;
            }
            else if(over_pit)
                step+=ss;
            else
            {
                movestatus=0;
                step=0;
                clk2=0;
            }

            break;
        }

        variable_walk_8(movestatus==2?newrate:0,homing,newclk,spw_floater);
        return;
    }

    switch(movestatus)
    {
    case 0:                                                 // paused
        if(clk2>=p)
        {
            movestatus=1;
            clk2=0;
        }
        
        break;
        
    case 1:                                                 // speeding up
        if(clk2<g*s)
        {
            if(!((clk2-1)%g))
                step+=ss;
        }
        else
        {
            movestatus=2;
            clk2=0;
        }
        
        break;
        
    case 2:                                                 // normal
        step=ms;
        
        if(clk2>48 && !(zc_game_rand()%768))
        {
            step=ss*s;
            movestatus=3;
            clk2=0;
        }
        
        break;
        
    case 3:                                                 // slowing down
        if(clk2<=g*s)
        {
            if(!(clk2%g))
                step-=ss;
        }
        else
        {
            movestatus=0;
            step=0;
            clk2=0;
        }
        
        break;
    }
    
    variable_walk_8(movestatus==2?newrate:0,homing,newclk,spw_floater);
}

void enemy::floater_walk(int newrate,int newclk,fix s)
{
    floater_walk(newrate,newclk,s,(fix)0.125,3,80,32);
}

// Checks if enemy is lined up with Link. If so, returns direction Link is
// at as compared to enemy. Returns -1 if not lined up. Range is inclusive.
int enemy::lined_up(int range, bool dir8)
{
    int lx = Link.getX();
    int ly = Link.getY();
    
    if(abs(lx-int(x))<=range)
    {
        if(ly<y)
        {
            return up;
        }
        
        return down;
    }
    
    if(abs(ly-int(y))<=range)
    {
        if(lx<x)
        {
            return left;
        }
        
        return right;
    }
    
    if(dir8)
    {
        if(abs(lx-x)-abs(ly-y)<=range)
        {
            if(ly<y)
            {
                if(lx<x)
                {
                    return l_up;
                }
                else
                {
                    return r_up;
                }
            }
            else
            {
                if(lx<x)
                {
                    return l_down;
                }
                else
                {
                    return r_down;
                }
            }
        }
    }
    
    return -1;
}

// returns true if Link is within 'range' pixels of the enemy
bool enemy::LinkInRange(int range)
{
    int lx = Link.getX();
    int ly = Link.getY();
    return abs(lx-int(x))<=range && abs(ly-int(y))<=range;
}

// place the enemy in line with Link (red wizzrobes)
void enemy::place_on_axis(bool floater, bool solid_ok)
{
    int lx=zc_min(zc_max(int(Link.getX())&0xF0,32),208);
    int ly=zc_min(zc_max(int(Link.getY())&0xF0,32),128);
    int pos2=zc_game_rand()%23;
    int tried=0;
    bool last_resort,placed=false;
    // A 3.0 scrolling region (upstream's place_on_axis): the place is on the enemy's own screen
    // (hox, hoy: its top-left from the current screen's), in line with where Link is on his.
    int hox, hoy;
    q30_region_sprite_home(getUID(), &hox, &hoy);
    const int x1 = q30_region_width()-32, y1 = q30_region_height()-32;   // (224, 144 on a screen of its own)
    
    do
    {
        if(pos2<14)
        {
            x=(pos2<<4)+16;
            y=ly;
        }
        else
        {
            x=lx;
            y=((pos2-14)<<4)+16;
        }
        
        // Don't commit to a last resort if position is out of bounds.
        last_resort= !(x<32 || y<32 || x>=x1 || y>=y1);
        
        if(abs(lx-int(x))>16 || abs(ly-int(y))>16)
        {
            // Red Wizzrobes should be able to appear on water, but not other
            // solid combos; however, they could appear on solid combos in 2.10,
            // and some quests depend on that.
            if((solid_ok || !m_walkflag(x+hox,y+hoy,floater ? spw_water : spw_door))
                    && !flyerblocked(x+hox,y+hoy,floater ? spw_floater : spw_door))
                placed=true;
        }
        
        if(!placed && tried>=22 && last_resort)
        {
            placed=true;
        }
        
        ++tried;
        pos2=(pos2+3)%23;
    }
    while(!placed);
    
    if(y==ly)
        dir=(x<lx)?right:left;
    else
        dir=(y<ly)?down:up;
        
    clk2=tried;
    x+=hox;
    y+=hoy;
}

void enemy::n_frame_n_dir(int frames, int ndir, int f4)
{
    int t = o_tile;
    
    // Darknuts, but also Wizzrobes and Wallmasters
    switch(family)
    {
    case eeWALK:
        if(dmisc9==e9tPOLSVOICE && clk2>=0)
        {
            tile=s_tile;
            t=s_tile;
        }
        
        break;
        
    case eeTRAP:
        if(dummy_int[1] && guysbuf[id].flags2 & eneflag_trp2)  // Just to make sure
        {
            tile=s_tile;
            t=s_tile;
        }
        
        break;
        
    case eeSPINTILE:
        if(misc>=96)
        {
            tile=o_tile+frames*ndir;
            t=tile;
        }
        
        break;
    }
    
    if(ndir!=0) switch(frames)
        {
        case 2:
            tiledir_small(dir,ndir==4);
            break;
            
        case 3:
            tiledir_three(dir);
            break;
            
        case 4:
            tiledir(dir,ndir==4);
            break;
        }
        
    if(family==eeWALK)
        tile=zc_min(tile+f4, t+frames*(zc_max(dir, 0)+1)-1);
    else
        tile+=f4;
}

void enemy::tiledir_three(int ndir)
{
    flip=0;
    
    switch(ndir)
    {
    case right:
        tile+=3; // fallthrough
        
    case left:
        tile+=3;  // fallthrough
        
    case down:
        tile+=3;  // fallthrough
        
    case up:
        break;
    }
}

void enemy::tiledir_small(int ndir, bool fourdir)
{
    flip=0;
    
    switch(ndir)
    {
    case 8:
    case up:
        break;
        
    case 12:
    case down:
        tile+=2;
        break;
        
    case 14:
    case left:
        tile+=4;
        break;
        
    case 10:
    case right:
        tile+=6;
        break;
        
    case 9:
    case r_up:
        if(fourdir)
            break;
            
        tile+=10;
        break;
        
    case 11:
    case r_down:
        if(fourdir)
            tile+=2;
        else
            tile+=14;
            
        break;
        
    case 13:
    case l_down:
        if(fourdir)
            tile+=2;
        else
            tile+=12;
            
        break;
        
    case 15:
    case l_up:
        if(fourdir)
            break;
            
        tile+=8;
        break;
        
    default:
        //dir=(rand()*100)%8;
        //tiledir_small(dir);
        //      flip=rand()&3;
        //      tile=(rand()*100000)%NEWMAXTILES;
        break;
    }
}

void enemy::tiledir(int ndir, bool fourdir)
{
    flip=0;
    
    switch(ndir)
    {
    case 8:
    case up:
        break;
        
    case 12:
    case down:
        tile+=4;
        break;
        
    case 14:
    case left:
        tile+=8;
        break;
        
    case 10:
    case right:
        tile+=12;
        break;
        
    case 9:
    case r_up:
        if(fourdir)
            break;
        else
            tile+=24;
            
        break;
        
    case 11:
    case r_down:
        if(fourdir)
            tile+=4;
        else
            tile+=32;
            
        break;
        
    case 13:
    case l_down:
        if(fourdir)
            tile+=4;
        else
            tile+=28;
            
        break;
        
    case 15:
    case l_up:
        if(fourdir)
            break;
        else
            tile+=20;
            
        break;
        
    default:
        //dir=(rand()*100)%8;
        //tiledir(dir);
        //      flip=rand()&3;
        //      tile=(rand()*100000)%NEWMAXTILES;
        break;
    }
}

void enemy::tiledir_big(int ndir, bool fourdir)
{
    flip=0;
    
    switch(ndir)
    {
    case 8:
    case up:
        break;
        
    case 12:
    case down:
        tile+=8;
        break;
        
    case 14:
    case left:
        tile+=40;
        break;
        
    case 10:
    case right:
        tile+=48;
        break;
        
    case 9:
    case r_up:
        if(fourdir)
            break;
            
        tile+=88;
        break;
        
    case 11:
    case r_down:
        if(fourdir)
            tile+=8;
        else
            tile+=128;
            
        break;
        
    case 13:
    case l_down:
        if(fourdir)
            tile+=8;
        else
            tile+=120;
            
        break;
        
    case 15:
    case l_up:
        if(fourdir)
            break;
            
        tile+=80;
        break;
        
    default:
        //dir=(rand()*100)%8;
        //tiledir_big(dir);
        //      flip=rand()&3;
        //      tile=(rand()*100000)%NEWMAXTILES;
        break;
    }
}

// The big styles 2.55 added after a2FRMB (upstream's a4FRM8EYEB, a4FRM4EYEB, a4FRM8DIRFB, a4FRM4DIRB,
// a4FRM4DIRFB, 51-55): only 2.55/3.0 quests have them (the 2.55/3.0 reader keeps them for the player).
enum { q30_a4FRM8EYEB = a2FRMB + 1, q30_a4FRM4EYEB, q30_a4FRM8DIRFB, q30_a4FRM4DIRB, q30_a4FRM4DIRFB };

void enemy::update_enemy_frame()
{
    int newfrate = zc_max(frate,4);
    int f4=clk/(newfrate/4); // casts clk to [0,1,2,3]
    int f2=clk/(newfrate/2); // casts clk to [0,1]
    int fx = get_bit(quest_rules, qr_NEWENEMYTILES) ? f4 : f2;

    // 2.55/3.0's qr_ANONE_NOANIM: one without an animation keeps the tile a script gave it
    if(anim == aNONE && family != eeGUY && q30_quest_rule(256))
    {
        if(tile == 0 || q30_version_rule(315))     // (qr_OLD_TILE_INITIALIZATION)
            tile = o_tile;

        return;
    }

    tile = o_tile;
    int tilerows = 1; // How many rows of tiles? The Extend code needs to know.
    bool big_anim = false;  // the 'big' styles (upstream's ignore_extend)
    
    switch(anim)
    {
    case aDONGO:
    {
        int fr = stunclk>0 ? 16 : 8;
        
        if(!dying && clk2>0 && clk2<=64)
        {
            // bloated
            switch(dir)
            {
            case up:
                tile+=9;
                flip=0;
                xofs=0;
                dummy_int[1]=0; //no additional tiles
                break;
                
            case down:
                tile+=7;
                flip=0;
                xofs=0;
                dummy_int[1]=0; //no additional tiles
                break;
                
            case left:
                flip=1;
                tile+=4;
                xofs=16;
                dummy_int[1]=1; //second tile is next tile
                break;
                
            case right:
                flip=0;
                tile+=5;
                xofs=16;
                dummy_int[1]=-1; //second tile is previous tile
                break;
            }
        }
        else if(!dying || clk2>19)
        {
            // normal
            switch(dir)
            {
            case up:
                tile+=8;
                flip=(clk&fr)?1:0;
                xofs=0;
                dummy_int[1]=0; //no additional tiles
                break;
                
            case down:
                tile+=6;
                flip=(clk&fr)?1:0;
                xofs=0;
                dummy_int[1]=0; //no additional tiles
                break;
                
            case left:
                flip=1;
                tile+=(clk&fr)?2:0;
                xofs=16;
                dummy_int[1]=1; //second tile is next tile
                break;
                
            case right:
                flip=0;
                tile+=(clk&fr)?3:1;
                xofs=16;
                dummy_int[1]=-1; //second tile is next tile
                break;
            }
        }
    }
    break;
    
    case aNEWDONGO:
    {
        int fr4=0;
        
        if(!dying && clk2>0 && clk2<=64)
        {
            // bloated
            if(clk2>=0)
            {
                fr4=3;
            }
            
            if(clk2>=16)
            {
                fr4=2;
            }
            
            if(clk2>=32)
            {
                fr4=1;
            }
            
            if(clk2>=48)
            {
                fr4=0;
            }
            
            switch(dir)
            {
            case up:
                xofs=0;
                tile+=8+fr4;
                dummy_int[1]=0; //no additional tiles
                break;
                
            case down:
                xofs=0;
                tile+=12+fr4;
                dummy_int[1]=0; //no additional tiles
                break;
                
            case left:
                tile+=29+(2*fr4);
                xofs=16;
                dummy_int[1]=-1; //second tile is previous tile
                break;
                
            case right:
                tile+=49+(2*fr4);
                xofs=16;
                dummy_int[1]=-1; //second tile is previous tile
                break;
            }
        }
        else if(!dying || clk2>19)
        {
            // normal
            switch(dir)
            {
            case up:
                xofs=0;
                tile+=((clk&12)>>2);
                dummy_int[1]=0; //no additional tiles
                break;
                
            case down:
                xofs=0;
                tile+=4+((clk&12)>>2);
                dummy_int[1]=0; //no additional tiles
                break;
                
            case left:
                tile+=21+((clk&12)>>1);
                xofs=16;
                dummy_int[1]=-1; //second tile is previous tile
                break;
                
            case right:
                flip=0;
                tile+=41+((clk&12)>>1);
                xofs=16;
                dummy_int[1]=-1; //second tile is previous tile
                break;
            }
        }
    }
    break;
    
    case aDONGOBS:
    {
        int fr4=0;
        
        if(!dying && clk2>0 && clk2<=64)
        {
            // bloated
            if(clk2>=0)
            {
                fr4=3;
            }
            
            if(clk2>=16)
            {
                fr4=2;
            }
            
            if(clk2>=32)
            {
                fr4=1;
            }
            
            if(clk2>=48)
            {
                fr4=0;
            }
            
            switch(dir)
            {
            case up:
                tile+=28+fr4;
                yofs+=8;
                dummy_int[1]=-20; //second tile change
                dummy_int[2]=0;   //new xofs change
                dummy_int[3]=-16; //new xofs change
                break;
                
            case down:
                tile+=12+fr4;
                yofs-=8;
                dummy_int[1]=20; //second tile change
                dummy_int[2]=0;  //new xofs change
                dummy_int[3]=16; //new xofs change
                break;
                
            case left:
                tile+=49+(2*fr4);
                xofs+=8;
                dummy_int[1]=-1; //second tile change
                dummy_int[2]=-16; //new xofs change
                dummy_int[3]=0;  //new xofs change
                break;
                
            case right:
                tile+=69+(2*fr4);
                xofs+=8;
                dummy_int[1]=-1; //second tile change
                dummy_int[2]=-16; //new xofs change
                dummy_int[3]=0;  //new xofs change
                break;
            }
        }
        else if(!dying || clk2>19)
        {
            // normal
            switch(dir)
            {
            case up:
                tile+=20+((clk&24)>>3);
                yofs+=8;
                dummy_int[1]=-20; //second tile change
                dummy_int[2]=0;   //new xofs change
                dummy_int[3]=-16; //new xofs change
                break;
                
            case down:
                tile+=4+((clk&24)>>3);
                yofs-=8;
                dummy_int[1]=20; //second tile change
                dummy_int[2]=0;  //new xofs change
                dummy_int[3]=16; //new xofs change
                break;
                
            case left:
                xofs=-8;
                tile+=40+((clk&24)>>2);
                dummy_int[1]=1; //second tile change
                dummy_int[2]=16; //new xofs change
                dummy_int[3]=0; //new xofs change
                break;
                
            case right:
                tile+=60+((clk&24)>>2);
                xofs=-8;
                dummy_int[1]=1; //second tile change
                dummy_int[2]=16; //new xofs change
                dummy_int[3]=0; //new xofs change
                break;
            }
        }
    }
    break;
    
    case aWIZZ:
    {
//      if(d->misc1)
        if(dmisc1)
        {
            if(clk&8)
            {
                ++tile;
            }
        }
        else
        {
            if(frame&4)
            {
                ++tile;
            }
        }
        
        switch(dir)
        {
        case 9:
        case 15:
        case up:
            tile+=2;
            break;
            
        case down:
            break;
            
        case 13:
        case left:
            flip=1;
            break;
            
        default:
            flip=0;
            break;
        }
    }
    break;
    
    case aNEWWIZZ:
    {
        tiledir(dir,true);
        
//      if(d->misc1)                                            //walking wizzrobe
        if(dmisc1)                                            //walking wizzrobe
        {
            if(clk&8)
            {
                tile+=2;
            }
            
            if(clk&4)
            {
                tile+=1;
            }
            
            if(!(dummy_bool[1]||dummy_bool[2]))                               //should never be charging or firing for these wizzrobes
            {
                if(dummy_int[1]>0)
                {
                    tile+=40;
                }
            }
        }
        else
        {
            if(dummy_bool[1]||dummy_bool[2])
            {
                tile+=20;
                
                if(dummy_bool[2])
                {
                    tile+=20;
                }
            }
            
            tile+=((frame>>1)&3);
        }
    }
    break;
    
    case a3FRM:
    {
        n_frame_n_dir(3, 0, (f4==3) ? 1 : f4);
    }
    break;
    
    case a3FRM4DIR:
    {
        n_frame_n_dir(3, 4, (f4==3) ? 1 : f4);
    }
    break;
    
    case aVIRE:
    {
        if(dir==up)
        {
            tile+=2;
        }
        
        tile+=fx;
    }
    break;
    
    case aROPE:
    {
        tile+=(1-fx);
        flip = dir==left ? 1:0;
    }
    break;
    
    case aZORA:
    {
        int dl;
        
        if(clk<36)
        {
            dl=clk+5;
            goto waves2;
        }
        
        if(clk<36+66)
            tile=(dir==up)?o_tile+1:o_tile;
        else
        {
            dl=clk-36-66;
waves2:
            tile=((dl/11)&1)+s_tile;
        }
    }
    break;
    
    case aNEWZORA:
    {
        f4=(clk/16)%4;
        
        tiledir(dir,true);
        int dl;
        
        if((clk>35)&&(clk<36+67))                               //surfaced
        {
            if((clk>=(35+10))&&(clk<(38+56)))                     //mouth open
            {
                tile+=80;
            }                                                     //mouth closed
            else
            {
                tile+=40;
            }
            
            tile+=f4;
        }
        else
        {
            if(clk<36)
            {
                dl=clk+5;
            }
            else
            {
                dl=clk-36-66;
            }
            
            tile+=((dl/5)&3);
        }
    }
    break;
    
    case a4FRM4EYE:
    case a2FRM4EYE:
    case a4FRM8EYE:
    case q30_a4FRM8EYEB:
    case q30_a4FRM4EYEB:
    {
        tilerows = 2;
        double ddir=zc_atan2(double(y-(Link.y)),double(Link.x-x));

        // 2.55/3.0: upstream looks from the middle of a bigger enemy's tiles (its whole pixels)
        if(q30_active())
        {
            const int fakex = int(x) + 8*(zc_max(1,(int)txsz)-1);
            const int fakey = int(y) + 8*(zc_max(1,(int)tysz)-1);
            ddir=zc_atan2(double(fix(fakey)-(Link.y)),double(Link.x-fix(fakex)));
        }

        int lookat=zc_game_rand()&15;
        
        if((ddir<=(((-5)*PI)/8))&&(ddir>(((-7)*PI)/8)))
        {
            lookat=l_down;
        }
        else if((ddir<=(((-3)*PI)/8))&&(ddir>(((-5)*PI)/8)))
        {
            lookat=down;
        }
        else if((ddir<=(((-1)*PI)/8))&&(ddir>(((-3)*PI)/8)))
        {
            lookat=r_down;
        }
        else if((ddir<=(((1)*PI)/8))&&(ddir>(((-1)*PI)/8)))
        {
            lookat=right;
        }
        else if((ddir<=(((3)*PI)/8))&&(ddir>(((1)*PI)/8)))
        {
            lookat=r_up;
        }
        else if((ddir<=(((5)*PI)/8))&&(ddir>(((3)*PI)/8)))
        {
            lookat=up;
        }
        else if((ddir<=(((7)*PI)/8))&&(ddir>(((5)*PI)/8)))
        {
            lookat=l_up;
        }
        else
        {
            lookat=left;
        }
        
        int dir2 = dir;
        dir = lookat;

        if(anim == q30_a4FRM8EYEB || anim == q30_a4FRM4EYEB)
        {
            tiledir_big(dir, anim == q30_a4FRM4EYEB);
            tile+=2*f4;
            big_anim = true;
        }
        else
            n_frame_n_dir(anim==a2FRM4EYE ? 2:4, anim==a4FRM8EYE ? 8 : 4, anim==a2FRM4EYE ? (f2&1):f4);

        dir = dir2;
    }
    break;
    
    case aFLIP:
    {
        flip = f2&1;
    }
    break;
    
    case a2FRM:
    {
        tile += (1-f2);
    }
    break;
    
    case a2FRMB:
    {
        tile+= 2*(1-f2);
        big_anim = true;
    }
    break;
    
    case a2FRM4DIR:
    {
        n_frame_n_dir(2, 4, f2&1);
    }
    break;
    
    case a4FRM4DIRF:
    {
        n_frame_n_dir(4,4,f4);
        
        if(clk2>0)                                              //stopped to fire
        {
            tile+=20;
            
            if(clk2<17)                                           //firing
            {
                tile+=20;
            }
        }
    }
    break;
    
    case a4FRM4DIR:
    {
        n_frame_n_dir(4,4,f4);
    }
    break;
    
    case a4FRM8DIRF:
    {
        tilerows = 2;
        n_frame_n_dir(4,8,f4);
        
        if(clk2>0)                                              //stopped to fire
        {
            tile+=40;
            
            if(clk2<17)                                           //firing
            {
                tile+=40;
            }
        }
    }
    break;
    
    case a4FRM8DIRB:
    case q30_a4FRM8DIRFB:
    {
        tilerows = 2;
        tiledir_big(dir,false);
        tile+=2*f4;

        if(clk2>0 && anim == q30_a4FRM8DIRFB)                  // stopped to fire
        {
            tile+=160;      // (past the 8 directions' rows of 2x2 frames, as upstream 3.0)

            if(clk2<17)                                         // firing
                tile+=160;
        }

        big_anim = true;
    }
    break;

    case q30_a4FRM4DIRB:
    case q30_a4FRM4DIRFB:
    {
        tilerows = 2;
        tiledir_big(dir,true);
        tile+=2*f4;

        if(clk2>0 && anim == q30_a4FRM4DIRFB)                  // stopped to fire
        {
            tile+=80;

            if(clk2<17)                                         // firing
                tile+=80;
        }

        big_anim = true;
    }
    break;
    
    case aOCTO:
    {
        switch(dir)
        {
        case up:
            flip = 2;
            break;
            
        case down:
            flip = 0;
            break;
            
        case left:
            flip = 0;
            tile += 2;
            break;
            
        case right:
            flip = 1;
            tile += 2;
            break;
        }
        
        tile+=f2;
    }
    break;
    
    case aWALK:
    {
        switch(dir)
        {
        case up:
            tile+=3;
            flip = f2;
            break;
            
        case down:
            tile+=2;
            flip = f2;
            break;
            
        case left:
            flip=1;
            tile += f2;
            break;
            
        case right:
            flip=0;
            tile += f2;
            break;
        }
    }
    break;
    
    case aDWALK:
    {
        if((get_bit(quest_rules,qr_BRKNSHLDTILES)) && (dummy_bool[1]==true))
        {
            tile=s_tile;
        }
        
        switch(dir)
        {
        case up:
            tile+=2;
            flip=f2;
            break;
            
        case down:
            flip=0;
            tile+=(1-f2);
            break;
            
        case left:
            flip=1;
            tile+=(3+f2);
            break;
            
        case right:
            flip=0;
            tile+=(3+f2);
            break;
        }
    }
    break;
    
    case aTEK:
    {
        if(misc==0)
        {
            tile += f2;
        }
        else if(misc!=1)
        {
            ++tile;
        }
    }
    break;
    
    case aNEWTEK:
    {
        if(step<0)                                              //up
        {
            switch(clk3)
            {
            case left:
                flip=0;
                tile+=20;
                break;
                
            case right:
                flip=0;
                tile+=24;
                break;
            }
        }
        else if(step==0)
        {
            switch(clk3)
            {
            case left:
                flip=0;
                tile+=8;
                break;
                
            case right:
                flip=0;
                tile+=12;
                break;
            }
        }                                                       //down
        else
        {
            switch(clk3)
            {
            case left:
                flip=0;
                tile+=28;
                break;
                
            case right:
                flip=0;
                tile+=32;
                break;
            }
        }
        
        if(misc==0)
        {
            tile+=f4;
        }
        else if(misc!=1)
        {
            tile+=2;
        }
    }
    break;
    
    case aARMOS:
    {
        if(!fading)
        {
            tile += fx;
            
            if(dir==up)
                tile += 2;
        }
    }
    break;
    
    case aARMOS4:
    {
        switch(dir)
        {
        case up:
            flip=0;
            break;
            
        case down:
            flip=0;
            tile+=4;
            break;
            
        case left:
            flip=0;
            tile+=8;
            break;
            
        case right:
            flip=0;
            tile+=12;
            break;
        }
        
        if(!fading)
        {
            tile+=f4;
        }
    }
    break;
    
    case aGHINI:
    {
        switch(dir)
        {
        case 8:
        case 9:
        case up:
            ++tile;
            flip=0;
            break;
            
        case 15:
            ++tile;
            flip=1;
            break;
            
        case 10:
        case 11:
        case right:
            flip=1;
            break;
            
        default:
            flip=0;
            break;
        }
    }
    break;
    
    case a2FRMPOS:
    {
        tile+=posframe;
    }
    break;
    
    case a4FRMPOS4DIR:
    {
        n_frame_n_dir(4,4,0);
        //        tile+=f2;
        tile+=posframe;
    }
    break;
    
    case a4FRMPOS4DIRF:
    {
        n_frame_n_dir(4,4,0);
        
        if(clk2>0)                                              //stopped to fire
        {
            tile+=20;
            
            if(clk2<17)                                           //firing
            {
                tile+=20;
            }
        }
        
        //        tile+=f2;
        tile+=posframe;
    }
    break;
    
    case a4FRMPOS8DIR:
    {
        tilerows = 2;
        n_frame_n_dir(4,8,0);
        //        tile+=f2;
        tile+=posframe;
    }
    break;
    
    case a4FRMPOS8DIRF:
    {
        tilerows = 2;
        n_frame_n_dir(4,8,f4);
        
        if(clk2>0)                                              //stopped to fire
        {
            tile+=40;
            
            if(clk2<17)                                           //firing
            {
                tile+=40;
            }
        }
        
        //        tile+=f2;
        tile+=posframe;
    }
    break;
    
    case aNEWLEV:
    {
        tiledir(dir,true);
        
        switch(misc)
        {
        case -1:
        case 0:
            return;
            
        case 1:
        
//        case 5: cs = d->misc2; break;
        case 5:
            cs = dmisc2;
            break;
            
        case 2:
        case 4:
            tile += 20;
            break;
            
        case 3:
            tile += 40;
            break;
        }
        
        tile+=f4;
    }
    break;
    
    case aLEV:
    {
        f4 = ((clk/5)&1);
        
        switch(misc)
        {
        case -1:
        case 0:
            return;
            
        case 1:
        
//        case 5: tile += (f2) ? 1 : 0; cs = d->misc2; break;
        case 5:
            tile += (f2) ? 1 : 0;
            cs = dmisc2;
            break;
            
        case 2:
        case 4:
            tile += 2;
            break;
            
        case 3:
            tile += (f4) ? 4 : 3;
            break;
        }
    }
    break;
    
    case aWALLM:
    {
        if(!dummy_bool[1])
        {
            tile += f2;
        }
    }
    break;
    
    case aNEWWALLM:
    {
        int tempdir=0;
        
        switch(misc)
        {
        case 1:
        case 2:
            tempdir=clk3;
            break;
            
        case 3:
        case 4:
        case 5:
            tempdir=dir;
            break;
            
        case 6:
        case 7:
            tempdir=clk3^1;
            break;
        }
        
        tiledir(tempdir,true);
        
        if(!dummy_bool[1])
        {
            tile+=f4;
        }
    }
    break;
    
    case a4FRMNODIR:
    {
        tile+=f4;
    }
    break;
    
    }                                                         // switch(d->anim)
    
    // flashing
//  if(d->flags2 & guy_flashing)
    if(flags2 & guy_flashing)
    {
        cs = (q30_flash_frame()&3) + 6;
    }
    
    if(flags2&guy_transparent)
    {
        drawstyle=1;
    }
    
    int change = tile-o_tile;
    
    // 2.55/3.0: the 'big' styles pick their tile on the fixed 2x2 grid; scaling it by the size
    // is upstream's qr_BROKEN_BIG_ENEMY_ANIMATION (on for quests before compat rule version 9)
    if(big_anim && q30_active() && !(q30_quest_rule(290) || q255_compat_rule_version < 9))
        tile=o_tile+change;
    else if(extend > 2)
    {
        if(o_tile/TILES_PER_ROW==(o_tile+((txsz*change)/tilerows))/TILES_PER_ROW)
        {
            tile=o_tile+txsz*change;
        }
        else
        {
            tile=o_tile+(txsz*change)+((tysz-1)*TILES_PER_ROW)*((o_tile+txsz*change)/TILES_PER_ROW)-(o_tile/TILES_PER_ROW);
        }
    }
    else
    {
        tile=o_tile+change;
    }
}
