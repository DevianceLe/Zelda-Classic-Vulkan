//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  guys.cc
//
//  "Guys" code (and other related stuff) for zelda.cc
//
//--------------------------------------------------------

#include "guys_local.h"

int repaircharge=0;
bool adjustmagic=false;
bool learnslash=false;
int wallm_load_clk=0;
int sle_x,sle_y,sle_cnt,sle_clk;
int vhead=0;
int guycarryingitem=0;

char *guy_string[eMAXGUYS];
void q30_enemy_killed(long uid);         // an enemy that held a screen state died (q30_triggers.cpp)

// Quests saved by 1.92 or 2.10 (behaviour checked in the 1.92 b114 and 2.10 sources).
bool quest_192_210()
{
    return quest_header_zelda_version > 0x190 && quest_header_zelda_version < 0x211;
}

// 2.50.0, 2.50.1 and the 2.50 betas, including the 2.50-era 0x211 quests.
bool quest_250_before_build29()
{
    return quest_header_zelda_version == 0x211
           || (quest_header_zelda_version == 0x250 && quest_header_zelda_build < 29);
}

bool q30_out_of_bounds(int x, int y, bool falls)
{
    int l, t, r, b;
    q30_region_bounds(&l, &t, &r, &b);     // 0, 0, 256, 176 outside regions
    return y > (falls ? b + 16 : b + 176) || y < t - 176 || x < l - 256 || x > r + 256;
}
// a flashing enemy's cset: 2.55/3.0 from upstream's global frame counter
int q30_flash_frame() { return q30_active() ? frame - q30_game_frame_base : frame; }

// 2.55/3.0: an enemy fires with the enemy editor's sound (upstream's firesfx, or firesfx_secondary for
// the 'Fire Octo' death shot), which the reader sets for older data as upstream's does, or what a script
// gave this one (npc->FireSFX, or a new npc->Weapon's); 2.53's for the weapon otherwise
int q30_npc_firesfx(sprite *e, bool secondary);     // q30_scripts_live.h

int fire_sfx(enemy *e, int w, bool secondary)
{
    if(q30_active() && q30_guy_data(e->id & 0xFFF))
        return q30_npc_firesfx(e, secondary);

    return wpnsfx(w);
}

int fire_sfx_or(enemy *e, int dflt)     // (the same, for the sounds 2.53 doesn't take from the weapon)
{
    return q30_active() && q30_guy_data(e->id & 0xFFF) ? fire_sfx(e, 0) : dflt;
}

int enemy::q30_eflag(int n) const
{
    return int((q30_editorflags >> (n - 1)) & 1);
}


// Upstream's enemycanfall(id) || (moveflags & move_obeys_grav) (2.55/3.0): an enemy falls by its move flags,
// not by whether its type flies; guys with attribute 10 = 1 or 2 always fall.
void q30_sprite_handle_termv(sprite *s);    // q30_weapon_fx.h

// a shot starts at its enemy's FakeZ (upstream's last_ewpn()->fakez = fakez)
void q30_shot_fakez(const sprite *e)
{
    if(e->fakez && Ewpns.Count() > 0)
        Ewpns.spr(Ewpns.Count()-1)->fakez = e->fakez;
}

static bool q30_enemy_obeys_gravity(enemy *e)
{
    if(q30_npc_moveflags(e) & 0x01)
        return true;

    const int id = e->id;

    if(((unsigned)(id&0xFFF)) > MAXGUYS-1 || id <= 0 || guysbuf[id&0xFFF].family != eeGUY || id < eOCTO1S)
        return false;

    return guysbuf[id&0xFFF].misc10 == 1 || guysbuf[id&0xFFF].misc10 == 2;
}

int link_on_wall()
{
    // the playing field: the screen, or a 3.0 scrolling region (upstream's world_w, world_h)
    int rl, rt, rr, rb;
    q30_region_bounds(&rl, &rt, &rr, &rb);

    if(q30_active())
    {
        // upstream's hero_on_wall: Link's exact place (zfix), so not yet while he is half a
        // pixel from the wall
        const double fx = double(Link.getX()), fy = double(Link.getY());

        if(fx >= rl + 48 && fx <= rr - 64)
        {
            if(fy == rt + 32) return up+1;

            if(fy == rb - 48) return down+1;
        }

        if(fy >= rt + 48 && fy <= rb - 64)
        {
            if(fx == rl + 32) return left+1;

            if(fx == rr - 48) return right+1;
        }

        return 0;
    }

    int lx = Link.getX();
    int ly = Link.getY();
    
    if(lx>=rl+48 && lx<=rr-64)
    {
        if(ly==rt+32)  return up+1;
        
        if(ly==rb-48) return down+1;
    }
    
    if(ly>=rt+48 && ly<=rb-64)
    {
        if(lx==rl+32)  return left+1;
        
        if(lx==rr-48) return right+1;
    }
    
    return 0;
}

bool tooclose(int x,int y,int d)
{
    return (abs(int(LinkX())-x)<d && abs(int(LinkY())-y)<d);
}

// Returns true iff a combo type or flag precludes enemy movement.
//
// 2.55/3.0: what the enemy that asks makes of it, by its move flags. Bit 0: block flags don't stop it
// (move_ignore_blockflags 0x1000), bit 1: nor does water, on which it may walk (0x10, 0x20, 0x40) or, knocked
// back, drown (0x08). 0 for a 2.53 quest.
int g_q30_ask = 0;

bool groundblocked(int dx, int dy)
{
    if(g_q30_ask & 1)
        return false;

    int q30_r;  // (a 3.0 scrolling region: past the screen's edge, the region's screen there)

    if(q30_region_look(dx, dy, [](int x, int y, void *) -> int { return groundblocked(x, y); }, NULL, &q30_r))
        return q30_r != 0;

    return COMBOTYPE(dx,dy)==cPIT || COMBOTYPE(dx,dy)==cPITB || COMBOTYPE(dx,dy)==cPITC ||
           COMBOTYPE(dx,dy)==cPITD || COMBOTYPE(dx,dy)==cPITR ||
           // Block enemies type and block enemies flags
           combo_class_buf[COMBOTYPE(dx,dy)].block_enemies&1 ||
           MAPFLAG(dx,dy)==mfNOENEMY || MAPCOMBOFLAG(dx,dy)==mfNOENEMY ||
           MAPFLAG(dx,dy)==mfNOGROUNDENEMY || MAPCOMBOFLAG(dx,dy)==mfNOGROUNDENEMY ||
           // Check for ladder-only combos which aren't dried water
           (combo_class_buf[COMBOTYPE(dx,dy)].ladder_pass&1 && !iswater_type(COMBOTYPE(dx,dy))) ||
           // Check for drownable water
           (get_bit(quest_rules,qr_DROWN) && !(g_q30_ask & 2) && !(q30_sideview_gravity(tmpscr)) && (iswater(MAPCOMBO(dx,dy))));
}

// Returns true iff enemy is floating and blocked by a combo type or flag.
bool flyerblocked(int dx, int dy, int special)
{
    int q30_r;  // (a 3.0 scrolling region: past the screen's edge, the region's screen there)

    if(q30_region_look(dx, dy, [](int x, int y, void *s) -> int { return flyerblocked(x, y, *(int *)s); }, &special, &q30_r))
        return q30_r != 0;

    return ((special==spw_floater)&&
            ((COMBOTYPE(dx,dy)==cNOFLYZONE)||
             (combo_class_buf[COMBOTYPE(dx,dy)].block_enemies&4)||
             (MAPFLAG(dx,dy)==mfNOENEMY)||
             (MAPCOMBOFLAG(dx,dy)==mfNOENEMY)));
}

bool m_walkflag(int dx,int dy,int special, int x, int y)
{
    int yg = (special==spw_floater)?8:0;
    int nb = get_bit(quest_rules, qr_NOBORDER) ? 16 : 0;

    // the playing field's edges: the screen's, or a 3.0 scrolling region's (rl, rt, rr, rb)
    int rl, rt, rr, rb;
    q30_region_bounds(&rl, &rt, &rr, &rb);
    const int ex = rr - 256, ey = rb - 176;   // past the screen's right and bottom edges
    
    if(dx<rl+16-nb || dy<rt+zc_max(16-yg-nb,0) || dx>=ex+240+nb || dy>=ey+160+nb)
        return true;
        
    bool isInDungeon = isdungeon();
    if(isInDungeon || special==spw_wizzrobe)
    {
        if((x>=rl+32 && dy<rt+32-yg) || (y>-1000 && y<=ey+144 && dy>=ey+144))
            return true;
            
        if((x>=rl+32 && dx<rl+32) || (x>-1000 && x<ex+224 && dx>=ex+224))
            if(special!=spw_door) // walk in door way
                return true;
    }
    
    switch(special)
    {
    case spw_clipbottomright:
        if(dy>=128 || dx>=208) return true;
        
    case spw_clipright:
        break; //if(x>=208) return true; break;
        
    case spw_wizzrobe: // fall through
    case spw_floater: // Special case for fliers and wizzrobes - hack!
		{
			if(isInDungeon)
			{
				if(dy < rt+32-yg || dy >= ey+144) return true;
				if(dx < rl+32 || dx >= ex+224) return true;
			}
			return false;
		}
    }
    
    dx&=(special==spw_halfstep)?(~7):(~15);
    dy&=(special==spw_halfstep || q30_sideview_gravity(tmpscr))?(~7):(~15);
    
    if(special==spw_water)
    {
        // (a 3.0 scrolling region: past the screen's edge, the region's screen there)
        auto q30_ww = [](int wx, int wy, void *) -> int { return water_walkflag(wx, wy, 1); };
        return (q30_region_at(dx,dy+8,q30_ww) || q30_region_at(dx+8,dy+8,q30_ww));
    }
        
    // 2.55/3.0: the top half counts too, unless the rule says not (qr_ENEMY_BROKEN_TOP_HALF_SOLIDITY)
    if(!q30_version_rule(177) && (_walkflag(dx,dy,1) || _walkflag(dx+8,dy,1) || groundblocked(dx,dy) || groundblocked(dx+8,dy)))
        return true;

    return _walkflag(dx,dy+8,1) || _walkflag(dx+8,dy+8,1) ||
           groundblocked(dx,dy+8) || groundblocked(dx+8,dy+8);
}


int q30_water_at(int x, int y);

// upstream's enemy::flyerblocked: pits and water stop a flier too, unless its move flags let it over them
bool q30_flyerblocked(dword mf, int dx, int dy, int special, bool kb)
{
    if(mf & 0x1000)     // move_ignore_blockflags
        return false;

    if(::flyerblocked(dx,dy,special))
        return true;

    return special==spw_floater && ((!(mf & 0x04) && !((mf & 0x02) && kb) && q30_pitfall_at(dx,dy))
                                    || (!(mf & 0x10) && !((mf & 0x08) && kb) && q30_water_at(dx,dy)));
}

// 2.55+ quests (upstream's enemy::m_walkflag, groundblocked and flyerblocked): an enemy keeps off
// pitfalls unless its move flags let it walk on pits (move_can_pitwalk 0x04, move_only_pitwalk
// 0x80). A knocked-back enemy that can fall (0x02) goes onto a pit (g_q30_kb: enemy::slide's
// moves), where it falls (q30_enemy_fall_hook).
bool g_q30_kb = false;

bool q30_pit4(int dx, int dy)
{
    return q30_pitfall_at(dx,dy) || q30_pitfall_at(dx+8,dy) || q30_pitfall_at(dx,dy+8) || q30_pitfall_at(dx+8,dy+8);
}

int q30_water_at(int x, int y);             // link.cpp: upstream's iswaterex for a sprite, 0 for none
int q30_shallow_water_at(int x, int y);     // ... with ShallowCheck

// upstream's enemy::scr_walkflag, for an enemy with the "new movement" flag (0x4000) and scripts' npc->Move():
// may it have its edge at the point dx, dy? ix, iy: where its corner is (-1000: there too)
bool q30_scr_walkflag(dword mf, int dx, int dy, int special, int ix, int iy, bool kb)
{
    const int yg = special==spw_floater ? 8 : 0, nb = get_bit(quest_rules, qr_NOBORDER) ? 16 : 0;
    const bool edge = !(mf & 0x2000), can_pit = (mf & 0x04) || ((mf & 0x02) && kb), can_water = (mf & 0x10) || ((mf & 0x08) && kb);

    // the playing field's edges: the screen's, or a 3.0 scrolling region's
    int rl, rt, rr, rb;
    q30_region_bounds(&rl, &rt, &rr, &rb);

    if(ix == -1000) ix = dx;
    if(iy == -1000) iy = dy;

    if(edge && (ix < rl+16-nb || iy < rt+zc_max(16-yg-nb,0) || ix >= rr-16+nb || iy >= rb-16+nb))
        return true;

    if(!can_pit && q30_pitfall_at(dx,dy))
        return true;

    const Q30Ask ask(mf, kb);
    bool flying = false;

    switch(special)
    {
    case spw_clipbottomright:
        if(dy >= rb-48 || dx >= rr-48)
            return true;
        break;

    case spw_wizzrobe:
    case spw_floater:
        if(edge && isdungeon() && (dy < rt+32-yg || dy >= rb-32 || dx < rl+32 || dx >= rr-32))
            return true;
        if(q30_flyerblocked(mf, dx, dy, special, kb))
            return true;
        flying = true;
        break;
    }

    if(dx < rl || dx >= rr || dy < rt || dy >= rb)
        return edge;

    dx &= ~7;
    dy &= ~7;

    if(!flying && groundblocked(dx,dy))
        return true;

    if(!flying && !(mf & 0x800))        // move_ignore_solidity
    {
        if(special == spw_water)
            return water_walkflag(dx,dy,1);

        if(_walkflag(dx,dy,1))
            return true;
    }

    const bool pit = q30_pitfall_at(dx,dy) != 0, water = q30_water_at(dx,dy) != 0;

    if(mf & 0xE0)       // one that can only be on water, shallow water or pits
        return !(((mf & 0x20) && water) || ((mf & 0x40) && !water && q30_shallow_water_at(dx,dy)) || ((mf & 0x80) && pit));

    return (water && !can_water) || (pit && !can_pit);
}

bool enemy::m_walkflag(int dx,int dy,int special, int x, int y, int wdir)
{
    if(!q30_active())
        return ::m_walkflag(dx,dy,special,x,y);

    const dword mf = q30_npc_moveflags(this);

    if(mf & 0x4000)     // move_new_movement
        return q30_scr_walkflag(mf, dx, dy, special, x, y, g_q30_kb);

    // (upstream adds the hit size past a tile here, though its canmove has it in dx and dy already: a big
    // enemy on the ground turns that much before a wall to its right or below it)
    if((q30_sizeflags & (0x004 | 0x008)) && !isflier(id))
    {
        if(wdir == -100)
            wdir = dir;

        const bool downward = wdir == down || wdir == l_down || wdir == r_down || (wdir >= 11 && wdir <= 13);
        const bool rightward = wdir == right || wdir == r_up || wdir == r_down || (wdir >= 9 && wdir <= 11);

        if((q30_sizeflags & 0x008) && downward)
            dy += zc_max(hysz-16, 0);

        if((q30_sizeflags & 0x004) && rightward)
            dx += zc_max(hxsz-16, 0);
    }

    const Q30Ask ask(mf, g_q30_kb);

    if(::m_walkflag(dx,dy,special,x,y))
        return true;

    if(g_q30_kb && (mf & 0x02))     // (upstream: unless being knocked back)
        return false;

    if(!(mf & 0x04) && q30_pit4(dx,dy))
        return true;

    if(special==spw_wizzrobe || special==spw_floater || special==spw_water || (mf & 0x1084))
        return false;

    dx&=(special==spw_halfstep)?(~7):(~15);
    dy&=(special==spw_halfstep || q30_sideview_gravity(tmpscr))?(~7):(~15);
    return q30_pitfall_at(dx,dy+8) || q30_pitfall_at(dx+8,dy+8);
}

bool enemy::flyerblocked(int dx, int dy, int special)
{
    return q30_active() ? q30_flyerblocked(q30_npc_moveflags(this), dx, dy, special, g_q30_kb) : ::flyerblocked(dx,dy,special);
}

// upstream's isSubmerged: under water, in the ground or in the wall
bool enemy::q30_submerged()
{
    if(dynamic_cast<eZora *>(this))
        return clk < 3;

    if(dynamic_cast<eLeever *>(this) || dynamic_cast<eWallM *>(this))
        return misc <= 0;

    return false;
}

// A solid FFC pushes the enemy (upstream's enemy::solid_push, movexy and scr_canmove): up to two pixels at a
// time, as far as its hit box finds no wall
void enemy::q30_push(double dx, double dy)
{
    const int special = isflier(id) ? spw_floater : spw_none;
    const Q30KnockbackMove kb;

    for(int axis = 0; axis < 2; ++axis)
    {
        double left = axis ? dy : dx;

        while(left != 0)
        {
            const double step = left > 2 ? 2 : left < -2 ? -2 : left;
            const double bx = double(x) + hxofs + (axis ? 0 : step), by = double(y) + hyofs + (axis ? step : 0);
            const int edge = axis ? (step > 0 ? (int)ceil(by + hysz - 1) : (int)floor(by)) : (step > 0 ? (int)ceil(bx + hxsz - 1) : (int)floor(bx));
            const int from = (int)floor(axis ? bx : by), len = axis ? hxsz : hysz;
            bool wall = false;

            for(int k = 0; !wall; k += 8)
            {
                const int at = from + (k < len - 1 ? k : len - 1);
                const int px = axis ? at : edge, py = axis ? edge : at;
                wall = special == spw_floater ? (m_walkflag(px, py, special, -1000, -1000, -1) || flyerblocked(px, py, special))
                                              : (m_walkflag(px, py, spw_halfstep, -1000, -1000, -1) || _walkflag(px, py, 1));

                if(k >= len - 1)
                    break;
            }

            if(wall)
                break;

            if(axis) y += step;
            else x += step;

            left -= step;
        }
    }
}

// Upstream's enemy::shadow_overpit: no shadow is drawn over a pitfall (one diagonal of the hit box
// is looked at, as there).
bool enemy::q30_shadow_overpit()
{
    if(!q30_active())
        return false;

    for(int q = 0; q < hysz; ++q)
        if(q30_pitfall_at(int(x)+q+hxofs, int(y)+q+hyofs+hysz-2))
            return true;

    return false;
}

/**********************************/
/*******  Enemy Base Class  *******/
/**********************************/

/* ROM data flags

  */

enemy::enemy(fix X,fix Y,int Id,int Clk) : sprite()
{
    x=X;
    y=Y;
    id=Id;
    clk=Clk;
    floor_y=y;
    ceiling=false;
    fading = misc = clk2 = clk3 = stunclk = hclk = sclk = superman = 0;
    grumble = movestatus = posframe = timer = ox = oy = 0;
    yofs = playing_field_offset - ((q30_sideview_gravity(tmpscr)) ? 0 : 2);
    did_armos=true;
    script_spawned=false;
    
    d = guysbuf + (id & 0xFFF);
    hp = d->hp;
    starting_hp = hp;
//  cs = d->cset;
//d variables

    flags=d->flags;
    flags2=d->flags2;
    s_tile=d->s_tile; //secondary (additional) tile(s)
    family=d->family;
    dcset=d->cset;
    cs=dcset;
    anim=get_bit(quest_rules,qr_NEWENEMYTILES)?d->e_anim:d->anim;
    dp=d->dp;
    wdp=d->wdp;
    wpn=d->weapon;
    
    rate=d->rate;
    hrate=d->hrate;
    dstep=d->step;
    homing=d->homing;
    dmisc1=d->misc1;
    dmisc2=d->misc2;
    dmisc3=d->misc3;
    dmisc4=d->misc4;
    dmisc5=d->misc5;
    dmisc6=d->misc6;
    dmisc7=d->misc7;
    dmisc8=d->misc8;
    dmisc9=d->misc9;
    dmisc10=d->misc10;
    dmisc11=d->misc11;
    dmisc12=d->misc12;
    dmisc13=d->misc13;
    dmisc14=d->misc14;
    dmisc15=d->misc15;
    
    for(int i=0; i<edefLAST; i++)
        defense[i]=d->defense[i];
        
    bgsfx=d->bgsfx;
    hitsfx=d->hitsfx;
    deadsfx=d->deadsfx;
    bosspal=d->bosspal;
    
    if(bosspal>-1)
    {
        loadpalset(csBOSS,pSprite(bosspal));
    }
    
    if(bgsfx>-1)
    {
        cont_sfx(bgsfx);
    }
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        o_tile=d->e_tile;
        frate = d->e_frate;
    }
    else
    {
        o_tile=d->tile;
        frate = d->frate;
    }
    
    tile=0;
    
    // If they forgot the invisibility flag, here's another failsafe:
    if(o_tile==0 && family!=eeSPINTILE)
        flags |= guy_invisible;
        
//  step = d->step/100.0;
    // To preserve the odd step values for Keese & Gleeok heads. -L
    if(dstep==62.0) dstep+=0.5;
    else if(dstep==89) dstep-=1/9;
    
    step = dstep/100.0;
    
    
    item_set = d->item_set;
    grumble = d->grumble;
    
    if(frate == 0)
        frate = 256;
        
    leader = itemguy = dying = scored = false;

    // 2.55/3.0: with qr_GOHMA_UNDAMAGED_BUG its shield counts as up until the first hit is worked
    // out (Gohma looks at its defences before that)
    if(q30_active())
        shieldCanBlock = q30_quest_rule(347);

    q30_spawning = false;
    q30_death_clk = q30_death_frm = 0;
    {
        bool q30_enemy_sprite_anims();
        int q30_guy_spawn_sprite(int guy);

        if(q30_enemy_sprite_anims())    // (2.55/3.0, qr_HARDCODED_ENEMY_ANIMS off: its spawn sprite)
            q30_spawn_spr = q30_guy_spawn_sprite(id & 0xFFF);
    }
    {
        void q30_npc_weapdata_made(sprite *e);     // q30_scripts_data.h: its own copy of its weapon data

        if(q30_active())
            q30_npc_weapdata_made(this);
    }
    q30_sizeflags = 0;
    q30_frozenclock = q30_frozentile = q30_frozencset = 0;
    q30_spr_shadow = -1;
    memset(q30_dmisc, 0, sizeof(q30_dmisc));
    q30_summoner = 0;
    q30_editorflags = 0;

    if(q30_active())
    {
        // upstream's enemy constructor: the frozen data, the shadow sprite and the size tab
        if(const Q30GuyData *x = q30_guy_data(id & 0xFFF))
        {
            q30_frozentile = x->frozentile;
            q30_frozencset = x->frozencset;
            q30_spr_shadow = x->spr_shadow;
            q30_editorflags = x->editorflags;
            q30_sizeflags = x->sizeflags;
            q30_init_size_flags();

            for(int i = 0; i < 17; ++i)     // (its dmisc[15-31])
                q30_dmisc[i] = x->attributes[15 + i];
        }
    }
    canfreeze = count_enemy = true;
    mainguy = !(flags & guy_doesntcount);
    dir = zc_game_rand()&3;
    
    if((wpn==ewBomb || wpn==ewSBomb) && family!=eeOTHER && family!=eeFIRE && (family!=eeWALK || dmisc2 != e2tBOMBCHU))
        wpn = 0;
}

// Upstream's enemy::init_size_flags: the enemy editor's tile size, hit size and offsets, each
// only when its SIZEflags bit is on (2.55/3.0 quests; q30_sizeflags stays 0 for 2.53 quests).
void enemy::q30_init_size_flags()
{
    const long f = q30_sizeflags;
    const Q30GuyData *x = f ? q30_guy_data(id & 0xFFF) : NULL;

    if(!x)
        return;

    if((f & 0x001) && x->txsz > 0) { txsz = x->txsz; if(txsz > 1) extend = 3; }    // OVERRIDE_TILE_WIDTH
    if((f & 0x002) && x->tysz > 0) { tysz = x->tysz; if(tysz > 1) extend = 3; }    // OVERRIDE_TILE_HEIGHT
    if((f & 0x004) && x->hxsz >= 0) hxsz = x->hxsz;     // OVERRIDE_HIT_WIDTH
    if((f & 0x008) && x->hysz >= 0) hysz = x->hysz;     // OVERRIDE_HIT_HEIGHT
    if((f & 0x010) && x->hzsz >= 0) hzsz = x->hzsz;     // OVERRIDE_HIT_Z_HEIGHT
    if(f & 0x020) hxofs = x->hxofs;     // OVERRIDE_HIT_X_OFFSET
    if(f & 0x040) hyofs = x->hyofs;     // OVERRIDE_HIT_Y_OFFSET
    if(f & 0x080) xofs = (int)x->xofs;  // OVERRIDE_DRAW_X_OFFSET
    if(f & 0x100)                       // OVERRIDE_DRAW_Y_OFFSET (qr_OLD_DRAWOFFSET 319)
        yofs = (int)x->yofs + (q30_quest_rule(319) ? playing_field_offset : original_playing_field_offset);
    if(f & 0x200) zofs = (int)x->zofs;  // OVERRIDE_DRAW_Z_OFFSET
}

// Upstream draws an enemy's shadow from its shadow sprite (spr_shadow); 2.53's from iwShadow
// (or iwLargeShadow).
int enemy::q30_shadow_tile(int dflt_sprite)
{
    if(q30_spr_shadow >= 0 && q30_spr_shadow < Q30_SPRITES)
        return wpnsbuf[q30_spr_shadow].tile;

    return wpnsbuf[dflt_sprite].tile;
}

enemy::~enemy() {}
static inline int q30_tile8(int v) { return q30_region_on() ? (v & ~7) : (v & 0xF8); }

// A 3.0 scrolling region: a place an enemy picked on "the screen" (0-255, 0-175) is on its own
// screen (upstream's translate_screen_coordinates_to_world(screen_spawned, x, y)).
bool q30_home_place(enemy *e)
{
    int hox, hoy;
    q30_region_sprite_home(e->getUID(), &hox, &hoy);
    e->x += hox;
    e->y += hoy;
    return true;
}

// A 3.0 scrolling region's hand-off (LinkClass::q30_region_handoff) moved this enemy by dx, dy
// into the next screen's coordinates: the floor a jumping enemy lands on (Vires, Pols Voices,
// Tektites with the Z axis rule put y back on it each frame) and last frame's place (the walking
// animation) go with it. Upstream keeps every position in region coordinates, so nothing there
// needs this. Never called for a 2.53 quest.
void enemy::q30_region_shift(int dx, int dy)
{
    floor_y += dy;
    ox += dx;
    oy += dy;
}

void eTektite::q30_region_shift(int dx, int dy)
{
    enemy::q30_region_shift(dx, dy);
    old_y += dy;
}

// (a trap goes back to where it waited)
void eTrap::q30_region_shift(int dx, int dy)
{
    enemy::q30_region_shift(dx, dy);
    ox += dx;
    oy += dy;
}

// (a Lanmola's segments follow the places its head has been)
void eBaseLanmola::q30_region_shift(int dx, int dy)
{
    enemy::q30_region_shift(dx, dy);

    for(std::list<std::pair<std::pair<fix, fix>, int> >::iterator it = prevState.begin(); it != prevState.end(); ++it)
    {
        it->first.first += dx;
        it->first.second += dy;
    }
}

// 2.55/3.0: each enemy's death sprite (upstream's guydata::spr_death; q255_guys.cpp reads it)
// and spawn sprite (spr_spawn)
static word g_q30_guy_death_spr[MAXGUYS], g_q30_guy_spawn_spr[MAXGUYS];    // the sprite + 1 (0: none read)

void q30_set_guy_death_sprite(int guy, int death, int spawn)
{
    if(guy >= 0 && guy < MAXGUYS)
    {
        g_q30_guy_death_spr[guy] = (death >= 0 && death < Q30_SPRITES) ? word(death + 1) : 0;
        g_q30_guy_spawn_spr[guy] = (spawn >= 0 && spawn < Q30_SPRITES) ? word(spawn + 1) : 0;
    }
}

int q30_guy_death_sprite(int guy)
{
    return (guy >= 0 && guy < MAXGUYS && g_q30_guy_death_spr[guy]) ? g_q30_guy_death_spr[guy] - 1 : iwDeath;
}

int q30_guy_spawn_sprite(int guy)
{
    return (guy >= 0 && guy < MAXGUYS && g_q30_guy_spawn_spr[guy]) ? g_q30_guy_spawn_spr[guy] - 1 : iwSpawn;
}

// A dying 2.55/3.0 enemy plays its death sprite unless qr_HARDCODED_ENEMY_ANIMS (242), which
// upstream turns on for quests saved before compat rule version 3; 2.53 quests keep the puff.
static bool q30_death_sprite_anim();

bool q30_enemy_sprite_anims()
{
    return q30_death_sprite_anim();
}

static bool q30_death_sprite_anim()
{
    return q30_active() && !q30_compat_rule(242);
}

// 2.55/3.0: an enemy a script made immortal (npc->Immortal) neither dies nor is out of HP
static bool q30_immortal(enemy *e)
{
    return q30_active() && q30_npc_immortal(e->getUID());
}

bool q30_out_of_hp(enemy *e)
{
    return e->hp<=0 && !q30_immortal(e);
}

// Supplemental animation code that all derived classes should call
// as a return value for animate().
// Handles the death animation and returns true when enemy is finished.
bool enemy::Dead(int index)
{
    if(q30_immortal(this))
    {
        dying = false;
        return false;
    }

    if(dying)
    {
        --clk2;
        
        if(clk2==12 && hp>-1000 && !q30_death_sprite_anim())    // not killed by ringleader
            death_sfx();
            
        // (an enemy a 3.0 scrolling region despawned, too far from the viewport, goes quietly:
        // it stays able to come back, takes nobody with it and leaves nothing; upstream's
        // dying_despawn)
        if(clk2==0 && !q30_vp_despawned(getUID()))
        {
            if(flags&guy_neverret)
                never_return(index);
                
            if(leader)
                kill_em_all();
                
            q30_kill_minions(this);
            leave_item();
        }
        
        stop_bgsfx(index);
        return (clk2==0);
    }
    
    return false;
}

void q30_npc_run_knockback(enemy *e);     // q30_scripts_live.h

// Basic animation code that all derived classes should call.
// The one with an index is the one that is called by
// the guys sprite list; index is the enemy's index in the list.
// ZC_Q30_PITTRACE (test runs): logs each enemy on the ground whose middle is over a pitfall.
static void q30_pit_trace(enemy *e)
{
    static int on = -1;

    if(on < 0)
        on = getenv("ZC_Q30_PITTRACE") ? 1 : 0;

    if(on && q30_active() && e->q30_hz() <= 0 && e->clk >= 0 && q30_pitfall_at(int(e->x)+8, int(e->y)+8))
        al_trace("q30: frame %d enemy %d (family %d) on a pit at %d,%d\n", frame, e->id & 0xFFF, (int)guysbuf[e->id & 0xFFF].family, int(e->x), int(e->y));
}

// ---- 2.55/3.0: enemies falling into pits (upstream's sprite::check_pits and enemy::do_falling) ----
//
// An enemy on the ground (or a stunned flier) whose move flags let it fall (move_can_pitfall
// 0x02), over a pit after it moved, falls for 70 frames (PITFALL_FALL_FRAMES): drawn with the
// quest's fall sprite, not moving or touching anything, then it dies there, leaving its item. A
// sprite list hook (sprite_list::animate) runs that instead of the enemy's own animation.
//
// One that may drown (move_can_waterdrown 0x08) does so in water, for 64 frames (WATER_DROWN_FRAMES), with
// the drown or lava sprite. Scripts read and set both clocks (npc->Falling, npc->Drowning).
struct Q30EnemyFall
{
    int clk, combo;
    bool dying;     // upstream's try_death ran: one more frame, then it goes
    bool water;
    int cs, tile, hxofs;    // as it was before
};

static std::map<long, Q30EnemyFall> g_q30_falls;   // by enemy uid

// npc->FallClk (upstream's fallclk): 70 when the fall starts, down to 1 on its last frame
int q30_enemy_fall_clk(long uid)
{
    std::map<long, Q30EnemyFall>::const_iterator it = g_q30_falls.find(uid);
    return it == g_q30_falls.end() || it->second.water ? 0 : it->second.clk;
}

int q30_enemy_drown_clk(long uid)
{
    std::map<long, Q30EnemyFall>::const_iterator it = g_q30_falls.find(uid);
    return it == g_q30_falls.end() || !it->second.water ? 0 : it->second.clk;
}

int q30_enemy_sink_combo(long uid, bool water, int dflt)
{
    std::map<long, Q30EnemyFall>::const_iterator it = g_q30_falls.find(uid);
    return it == g_q30_falls.end() || it->second.water != water ? dflt : it->second.combo;
}

static void q30_enemy_sinks(enemy *e, bool water, int clk, int combo)
{
    Q30EnemyFall f = { clk, combo, false, water, e->cs, e->tile, e->hxofs };
    g_q30_falls[e->getUID()] = f;
}

// a script's npc->Falling = clk or npc->Drowning = clk (0: it stops, and is as it was)
void q30_enemy_set_sink(enemy *e, bool water, int clk, int combo)
{
    std::map<long, Q30EnemyFall>::iterator it = g_q30_falls.find(e->getUID());

    if(it != g_q30_falls.end() && it->second.water == water)
    {
        if(clk)
            it->second.clk = clk;
        else
        {
            e->cs = it->second.cs;
            e->tile = it->second.tile;
            e->hxofs = it->second.hxofs;
            g_q30_falls.erase(it);
        }
    }
    else if(clk && it == g_q30_falls.end())     // (one that falls doesn't drown as well)
        q30_enemy_sinks(e, water, clk, combo);
}

void q30_enemy_set_sink_combo(long uid, bool water, int combo)
{
    std::map<long, Q30EnemyFall>::iterator it = g_q30_falls.find(uid);

    if(it != g_q30_falls.end() && it->second.water == water)
        it->second.combo = combo;
}

int q30_water_at(int x, int y);     // link.cpp: upstream's iswaterex for a sprite, 0 for none

// upstream's check_pits under qr_OLD_SPRITE_FALL_DROWN (462; quests before 2.55.11): an enemy
// partly over a pit is drawn in a pixel at a time towards it, falling once all of it is over the
// pit (or after 15 pulls); returns the pit combo, 0 for none
static int q30_enemy_pit_old(enemy *e, bool water)
{
    int (*const at)(int, int) = water ? q30_water_at : q30_pitfall_at;
    const int mid1 = water ? 8 : 7, mid2 = 15 - mid1;    // (upstream's check_water has its middle points the other way round)
    bool fallen = false;
    int ul = 0, bl = 0, ur = 0, br = 0, ul5 = 0, bl5 = 0, ur5 = 0, br5 = 0;

    for(int safe = 1; safe < 16; ++safe)
    {
        const int x = int(e->x), y = int(e->y);
        ul = at(x, y); bl = at(x, y+15); ur = at(x+15, y); br = at(x+15, y+15);
        ul5 = at(x+mid1, y+mid1); bl5 = at(x+mid1, y+mid2); ur5 = at(x+mid2, y+mid1); br5 = at(x+mid2, y+mid2);
        int d = -1;

        switch((ul?1:0) + (ur?1:0) + (bl?1:0) + (br?1:0))
        {
        case 4:
            return ul5 ? ul5 : ul;

        case 3:
            if(ul && ur && bl) { if(ul5) d = l_up; }
            else if(ul && ur && br) { if(ur5) d = r_up; }
            else if(ul && bl && br) { if(bl5) d = l_down; }
            else if(bl && ur && br) { if(br5) d = r_down; }
            break;

        case 2:
            if(ul && ur && (ul5 || ur5)) d = (ul5 && ur5) ? up : ul5 ? l_up : r_up;
            else if(bl && br && (bl5 || br5)) d = (bl5 && br5) ? down : bl5 ? l_down : r_down;
            else if(ul && bl && (ul5 || bl5)) d = (ul5 && bl5) ? left : ul5 ? l_up : l_down;
            else if(ur && br && (ur5 || br5)) d = (ur5 && br5) ? right : ur5 ? r_up : r_down;
            break;

        case 1:
            if(ul && ul5) d = l_up;
            else if(ur && ur5) d = r_up;
            else if(bl && bl5) d = l_down;
            else if(br && br5) d = r_down;
            break;
        }

        if(d == -1)
            return 0;

        fallen = true;

        if(d == l_up || d == l_down || d == left) e->x -= 1;
        else if(d == r_up || d == r_down || d == right) e->x += 1;

        if(d == l_up || d == r_up || d == up) e->y -= 1;
        else if(d == l_down || d == r_down || d == down) e->y += 1;
    }

    if(!fallen)
        return 0;

    return ul5 ? ul5 : ur5 ? ur5 : bl5 ? bl5 : br5 ? br5 : ul ? ul : ur ? ur : bl ? bl : br;
}

// the newer check_pits: every point of the hit box, 2 pixels in from its edges, over a pit
static int q30_enemy_pit_new(enemy *e, bool water)
{
    const int endx = zc_max(e->hxsz - 2, 1), endy = zc_max(e->hysz - 2, 1);
    const int startx = zc_min(2, endx - 1);
    const int starty = water && q30_sideview_gravity(tmpscr) ? zc_min(endy / 2 + 2, endy - 1) : zc_min(2, endy - 1);
    int (*const at)(int, int) = water ? q30_water_at : q30_pitfall_at;
    int ret = 0;

    for(int dx = startx; dx < endx; ++dx)
        for(int dy = starty; dy < endy; ++dy)
            if(!(ret = at(int(e->x) + dx + e->hxofs, int(e->y) + dy + e->hyofs)))
                return 0;

    return ret;
}

// upstream's can_pitfall, which its enemies' constructor clears the drown flag by
static bool q30_sinks_in_water(enemy *e)
{
    switch(guysbuf[e->id & 0xFFF].family)
    {
    case eeAQUA: case eeDIG: case eeDONGO: case eeFAIRY: case eeGANON: case eeGHOMA: case eeGLEEOK: case eeGUY:
    case eeLANM: case eeMANHAN: case eeMOLD: case eeNONE: case eePATRA: case eeZORA:
        return false;
    }

    return true;
}

static int q30_enemy_fall_hook(sprite_list *list, int index, int phase)
{
    if(list != &guys || !q30_active())
        return 0;

    enemy *e = (enemy *)guys.spr(index);
    std::map<long, Q30EnemyFall>::iterator it = g_q30_falls.find(e->getUID());

    if(phase == 1)  // after its move: over a pit?
    {
        const dword mf = q30_npc_moveflags(e);

        if(it != g_q30_falls.end() || e->dying || e->hp <= 0 || e->q30_fall_blocked() || e->superman || !(mf & 0x0A) || !((e->q30_hz() <= 0 && !isflier(e->id)) || (isflier(e->id) && e->stunclk)))
            return 0;

        extern int q255_header_version[3];
        const bool old = q30_quest_rule(462) || (q255_header_version[0] == 2 && q255_header_version[1] < 55)
                         || (q255_header_version[0] == 2 && q255_header_version[1] == 55 && q255_header_version[2] < 11);
        const bool sideview = q30_sideview_gravity(tmpscr);
        int pit = (mf & 0x02) && !sideview ? (old ? q30_enemy_pit_old(e, false) : q30_enemy_pit_new(e, false)) : 0;
        const bool water = !pit;

        if(!pit && (mf & 0x08) && q30_sinks_in_water(e) && !(sideview && old))
            pit = old ? q30_enemy_pit_old(e, true) : q30_enemy_pit_new(e, true);

        if(pit)
        {
            q30_enemy_sinks(e, water, water ? 64 : 70, pit);
            e->q30_stop_knockback();

            if(getenv("ZC_Q30_PITTRACE"))
                al_trace("q30: frame %d enemy %d %s %d at %d,%d\n", frame, e->id & 0xFFF, water ? "drowns in water" : "falls into pit", pit, int(e->x), int(e->y));
        }

        return 0;
    }

    if(it == g_q30_falls.end())
        return 0;

    Q30EnemyFall &f = it->second;

    if(f.clk == 70 && f.combo && !f.water)      // (upstream has no sound for an enemy that drowns)
    {
        const Q30Combo *c = q30_combo(f.combo);
        const int s = c ? int(c->attributes[8] / 10000) : 0;

        if(s > 0)
            sfx(s, pan(int(e->x)));
    }

    if(--f.clk <= 0 && q30_immortal(e))     // (upstream: it falls for ever)
        f.clk = 1;
    else if(f.clk <= 0 && !f.dying)    // (upstream: try_death, then one more frame of falling)
    {
        if(!e->dying && q30_enemy_death_event(e->getUID()))
            e->q30_fall_death();

        f.dying = e->dying;     // (a death script event that keeps it alive: it falls again)
        f.clk = 1;
    }
    else if(f.clk <= 0)     // (upstream's ondeath_cleanup: it is gone, and leaves no item)
    {
        g_q30_falls.erase(it);
        q30_enemy_killed(e->getUID());

        if(e->flags & guy_neverret)
            never_return(index);

        if(e->leader)
            kill_em_all();

        q30_kill_minions(e);
        e->stop_bgsfx(index);
        return 2;
    }

    if(e->hclk > 0) --e->hclk;
    if(e->stunclk > 0) --e->stunclk;

    const Q30Combo *wc = f.water && f.combo ? q30_combo(f.combo) : NULL;
    const int spr = q30_misc_sprite(!f.water ? 0 : wc && (wc->usrflags & 0x1) ? 2 : 1);     // sprFALL, sprLAVADROWN, sprDROWN

    if(spr >= 0 && spr < Q30_SPRITES)
    {
        const int fr = wpnsbuf[spr].frames ? wpnsbuf[spr].frames : 1, spd = wpnsbuf[spr].speed ? wpnsbuf[spr].speed : 1;
        e->tile = wpnsbuf[spr].tile + (f.water ? (zc_max(64 - f.clk, 0) % (spd * fr)) / spd : zc_min((70 - f.clk) / spd, fr - 1));
        e->cs = wpnsbuf[spr].csets & 0xF;
    }

    if(e->q30_lets_link_go())       // (Link, whom it had swallowed or caught, goes down with it)
    {
        Link.setX(e->x);
        Link.setY(e->y);
        Link.setEaten(0);

        if(f.water)
            q30_set_water_drown_clk(f.clk);
        else
        {
            q30_set_pit_combo(f.combo);
            q30_set_pit_fall_clk(f.clk);
        }
    }

    e->hxofs = 1000;    // (touches nothing while it falls)
    return 1;
}

// Where the item an enemy carries goes: at its feet's tile, or in a 2.55/3.0 quest the middle of a big
// one or of its hit box (qr_BROKEN_ITEM_CARRYING 322, qr_ENEMY_DROPS_USE_HITOFFSETS 321).
static void q30_place_carried(enemy *e, sprite *it)
{
    if(q30_version_rule(322))
    {
        it->x = e->x;
        it->y = e->y - 2;
        it->fakez = e->fakez;
        return;
    }

    if(q30_quest_rule(321))
    {
        it->x = e->x+e->hxofs+(e->hxsz/2)-8;
        it->y = e->y+e->hyofs+(e->hysz/2)-10-e->q30_fz();
    }
    else if(e->extend >= 3)
    {
        it->x = e->x+(e->txsz-1)*8;
        it->y = e->y-2+(e->tysz-1)*8;
    }
    else
    {
        it->x = e->x;
        it->y = e->y - 2;
    }

    it->z = e->z;
    it->fakez = e->fakez;
}

// upstream's try_death(true): an item the enemy carries is put where it fell, the enemy is dying
// and no longer counts for its screen
void enemy::q30_fall_death()
{
    if(itemguy && (hasitem&2)!=0)
    {
        for(int i=0; i<items.Count(); i++)
        {
            if(((item*)items.spr(i))->pickup&ipENEMY)
            {
                q30_place_carried(this, items.spr(i));
            }
        }
    }

    dying=true;

    if(fading==fade_flash_die)
        clk2=19+18*4;
    else
    {
        clk2 = BSZ ? 15 : 19;

        if(fading!=fade_blue_poof)
            fading=0;
    }

    if(itemguy)
    {
        hasitem&=~2;
        item_set=0;
    }

    if(currscr<128 && count_enemy && !script_spawned)
    {
        const int from = q30_region_sprite_screen(getUID());     // its own screen, in a 3.0 scrolling region
        game->guys[(currmap<<7)+(from >= 0 ? from : currscr)]-=1;
    }
}

// zelda.cpp, once the quest is loaded: the hook for the guys list (it does nothing for a 2.53 quest)
void q30_install_enemy_fall_hook()
{
    extern int (*q30_sprite_fall_hook)(sprite_list *list, int index, int phase);
    q30_sprite_fall_hook = q30_enemy_fall_hook;
    g_q30_falls.clear();
}

bool enemy::animate(int index)
{
    q30_pit_trace(this);
    int nx = real_x(x);
    int ny = real_y(y);
    
    if(ox!=nx || oy!=ny)
    {
        posframe=(posframe+1)%(get_bit(quest_rules,qr_NEWENEMYTILES)?4:2);
    }
    
    ox = nx;
    oy = ny;
    
    // Maybe they fell off the bottom in sideview, or were moved by a script.
    // (2.55/3.0: not an immortal one, nor one that ignores the screen's edge by its move flag, or by
    // qr_OUTOFBOUNDSENEMIES (168) or the editor's flag 11, but not both)
    if(OUTOFBOUNDS && !(q30_active() && (q30_immortal(this) || (q30_npc_moveflags(this) & 0x2000)
                                         || (q30_outside_ok() && int(y)<=32767 && int(y)>=-32767 && int(x)>=-32767 && int(x)<=32767))))
        hp=-1000;
        
    //fall down (2.55/3.0: upstream's enemycanfall(id) || moveflags obeys gravity, at the screen's gravity)
    if((q30_active() ? q30_enemy_obeys_gravity(this) : canfall(id)) && fading != fade_flicker && clk>=0)
    {
        if(q30_active() && !(q30_sideview_gravity(tmpscr)))
        {
            const int grav = q30_sprite_gravity(this), termv = q30_sprite_terminalv(this);

            if(!(q30_npc_moveflags(this) & 0x100))     // move_no_fake_z
            {
                fakez -= fakefall / 100;

                if(fakez < 0)
                    fakez = fakefall = 0;
                else if(fakefall <= long(termv) * 10000)
                    fakefall += long(grav) * 10000;

                if(fakez <= 0 && fakefall > 0 && !q30_quest_rule(316))
                    fakefall = 0;
            }

            if(!(q30_npc_moveflags(this) & 0x200))     // move_no_real_z
            {
                if(fall!=0)
                    z-=(fall/100);

                if(z<0)
                    z = fall = 0;
                else if(fall <= termv)
                    fall += grav;

                if(z<=0 && fall > 0 && !q30_quest_rule(316))     // qr_FLUCTUATING_ENEMY_JUMP
                    fall = 0;
            }
        }
        else if(q30_active())
            q30_sv_fall();
        else if(q30_sideview_gravity(tmpscr))
        {
            if(!ON_SIDEPLATFORM)
            {
                y+=fall/100;
                
                if(fall <= (int)zinit.terminalv)
                    fall += zinit.gravity;
            }
            else
            {
                if(fall!=0)   // Only fix pos once
                    y-=(int)y%8; // Fix position
                    
                fall = 0;
            }
        }
        else
        {
            if(fall!=0)
                z-=(fall/100);
                
            if(z<0)
                z = fall = 0;
            else if(fall <= (int)zinit.terminalv)
                fall += zinit.gravity;
        }
    }
    
    if(q30_active())
        q30_sprite_handle_termv(this);

    q30_npc_run_knockback(this);    // a 2.55/3.0 script's npc->Knockback() (upstream's runKnockback)
    
    // clk is incremented here
    if(++clk >= frate)
        clk=0;
        
    // hit and death handling
    if(hclk>0)
        --hclk;
        
    if(stunclk>0)
        --stunclk;

    if(q30_frozenclock>0)   // (2.55/3.0: a script's npc->Frozen counts down; the Freeze defence's -1 stays)
        --q30_frozenclock;
        
    if(ceiling && q30_hz()<=0)
        ceiling = false;
        
    if(!dying && q30_out_of_hp(this) && q30_enemy_death_event(getUID()))
    {
        if(itemguy && (hasitem&2)!=0)
        {
            for(int i=0; i<items.Count(); i++)
            {
                if(((item*)items.spr(i))->pickup&ipENEMY)
                {
                    q30_place_carried(this, items.spr(i));
                }
            }
        }
        
        dying=true;
        
        if(fading==fade_flash_die)
            clk2=19+18*4;
        else
        {
            clk2 = BSZ ? 15 : 19;
            
            if(fading!=fade_blue_poof)
                fading=0;
        }
        
        if(itemguy)
        {
            hasitem&=~2;
            item_set=0;
        }
        
        if(currscr<128 && count_enemy && !script_spawned)
        {
            const int from = q30_region_sprite_screen(getUID());     // its own screen, in a 3.0 scrolling region
            game->guys[(currmap<<7)+(from >= 0 ? from : currscr)]-=1;
        }
    }
    
    scored=false;

    ++c_clk;

    if(q30_scripts_active() && q30_run_npc_script(this))
        return 0; // the script deleted its own enemy

    // returns true when enemy is defeated
    return Dead(index);
}

// For the script engine: these are protected members of enemy.
class q30_enemy_access : public enemy
{
public:
    int do_slide() { return slide(); }
    void do_fire() { FireWeapon(); }
    int get_clk2() { return clk2; }
    void set_clk2(int v) { clk2 = v; }
    int get_sclk() { return sclk; }
    void set_sclk(int v) { sclk = v; }
    int do_lined_up(int range, bool dir8) { return lined_up(range, dir8); }
    void do_constant_walk(int rate, int homing, int special) { constant_walk(rate, homing, special); }
    void do_constant_walk_8(int rate, int homing, int special) { constant_walk_8(rate, homing, special); }
    void do_newdir(int rate, int homing, int special) { newdir(rate, homing, special); }
    void do_newdir_8(int rate, int homing, int special) { newdir_8(rate, homing, special); }
};

void q30_enemy_newdir(enemy *e, int rate, int homing, int special) { ((q30_enemy_access *)e)->do_newdir(rate, homing, special); }
void q30_enemy_newdir_8(enemy *e, int rate, int homing, int special) { ((q30_enemy_access *)e)->do_newdir_8(rate, homing, special); }

int q30_enemy_slide(enemy *e) { return ((q30_enemy_access *)e)->do_slide(); }
void q30_enemy_fire(enemy *e) { ((q30_enemy_access *)e)->do_fire(); }
int q30_enemy_clk2(enemy *e) { return ((q30_enemy_access *)e)->get_clk2(); }
void q30_enemy_set_clk2(enemy *e, int v) { ((q30_enemy_access *)e)->set_clk2(v); }
int q30_enemy_lined_up(enemy *e, int range, bool dir8) { return ((q30_enemy_access *)e)->do_lined_up(range, dir8); }
void q30_enemy_constant_walk(enemy *e, int rate, int homing, int special) { ((q30_enemy_access *)e)->do_constant_walk(rate, homing, special); }
void q30_enemy_constant_walk_8(enemy *e, int rate, int homing, int special) { ((q30_enemy_access *)e)->do_constant_walk_8(rate, homing, special); }

// The direction an enemy was last knocked back from; -1 when it isn't being knocked back.
int q30_enemy_hitdir(enemy *e)
{
    const int sclk = ((q30_enemy_access *)e)->get_sclk();
    return sclk > 0 ? sclk >> 8 : -1;
}

void q30_enemy_set_hitdir(enemy *e, int dir)
{
    q30_enemy_access *a = (q30_enemy_access *)e;
    if(a->get_sclk() > 0)
        a->set_sclk((a->get_sclk() & 0xFF) | (dir << 8));
}

// Stops playing the given sound only if there are no enemies left to play it
void enemy::stop_bgsfx(int index)
{
    if(bgsfx<=0)
        return;
        
    // Look for other enemies with the same bgsfx
    for(int i=0; i<guys.Count(); i++)
    {
        if(i!=index && ((enemy*)guys.spr(i))->bgsfx==bgsfx)
            return;
    }
    
    stop_sfx(bgsfx);
}


// to allow for different sfx on defeating enemy
void enemy::death_sfx()
{
    if(deadsfx > 0) sfx(deadsfx,pan(int(x)));
}

void enemy::move(fix dx,fix dy)
{
    if(!watch && (!(q30_sideview_gravity(tmpscr)) || ON_SIDEPLATFORM || !canfall(id)))
    {
        x+=dx;
        y+=dy;
    }
}

void enemy::move(fix s)
{
    if(!watch && (!(q30_sideview_gravity(tmpscr)) || ON_SIDEPLATFORM || !canfall(id)))
        sprite::move(s);
}

void q30_enemy_killed(long uid); // an enemy that held a screen state died

// 2.55/3.0 quests: the ENEMY_DEATH generic script event as an enemy's HP runs out (upstream
// enemy::death_event): a script that clears Game->EventData[0] keeps it from dying this frame.
// True (it dies) when no script listens, and always for 2.53 quests.
bool q30_enemy_death_event(long uid)
{
    if(!q30_generic_listening(Z30EV_ENEMY_DEATH))
        return true;

    long ev[2] = { 10000L, uid };
    q30_throw_generic_event(Z30EV_ENEMY_DEATH, ev, 2);
    return ev[0] != 0;
}

void enemy::leave_item()
{
    q30_enemy_killed(getUID());
    int drop_item = select_dropitem(item_set, x, y), drop_set = item_set;
    
    // 2.55/3.0 quests: the ENEMY_DROP_ITEM_1 generic script event (upstream enemy::leave_item):
    // a script may change the item (-1 none, -2 draws again) or the drop set it is drawn from.
    if(q30_generic_listening(Z30EV_ENEMY_DROP_ITEM_1))
    {
        long ev[3] = { getUID(), drop_item * 10000L, item_set * 10000L };
        q30_throw_generic_event(Z30EV_ENEMY_DROP_ITEM_1, ev, 3);
        drop_item = vbound(int(ev[1] / 10000), -2, q30_items_end());
        drop_set = int(ev[2] / 10000);

        if(drop_item == -2)
            drop_item = select_dropitem(drop_set, x, y);

        if(drop_item >= q30_items_end())    // past the quest's items: no drop
            drop_item = -1;
    }

    if(drop_item>=0&&((itemsbuf[drop_item].family!=itype_fairy)||!m_walkflag(x,y,0)))
    {
        item *drop = q30_quest_rule(321) ?     // qr_ENEMY_DROPS_USE_HITOFFSETS
                     new item(x+hxofs+(hxsz/2)-8,y+hyofs+(hysz/2)-8,(fix)0,drop_item,ipBIGRANGE+ipTIMER,0)
                   : (extend >= 3) ? new item(x+(txsz-1)*8,y+(tysz-1)*8,(fix)0,drop_item,ipBIGRANGE+ipTIMER,0)
                                   : new item(x,y,(fix)0,drop_item,ipBIGRANGE+ipTIMER,0);
        const long drop_uid = drop->getUID();

        if(q30_active())
            q30_note_drop_set(drop_uid, drop_set);

        items.add(drop);

        // and ENEMY_DROP_ITEM_2 once the item is there: the enemy and the item
        if(q30_generic_listening(Z30EV_ENEMY_DROP_ITEM_2))
        {
            long ev[2] = { getUID(), drop_uid };
            q30_throw_generic_event(Z30EV_ENEMY_DROP_ITEM_2, ev, 2);
        }
    }
}

// auomatically kill off enemy (for rooms with ringleaders)
void enemy::kickbucket()
{
    if(!superman && !(q30_active() && (flags2 & Q30_GUY2_IGNORE_KILL_ALL)))   // (2.55/3.0: the flag "Ignore Kill All Enemies")
        hp=-1000;                                               // don't call death_sfx()
}

void enemy::FireBreath(bool seeklink)
{
    if(wpn==wNone)
        return;
    
    if(wpn==ewFireTrail)
    {
        dmisc1 = e1tEACHTILE;
        FireWeapon();
        return;
    }
    
    float fire_angle=0.0;
    int wx=0, wy=0, wdir=dir;
    
    if(!seeklink)
    {
        switch(dir)
        {
        case down:
            fire_angle=PI*((zc_game_rand()%20)+10)/40;
            wx=x;
            wy=y+8;
            break;
            
        case -1:
        case up:
            fire_angle=PI*((zc_game_rand()%20)+50)/40;
            wx=x;
            wy=y-8;
            break;
            
        case left:
            fire_angle=PI*((zc_game_rand()%20)+30)/40;
            wx=x-8;
            wy=y;
            break;
            
        case right:
            fire_angle=PI*((zc_game_rand()%20)+70)/40;
            wx=x+8;
            wy=y;
            break;
        }
        
        if(wpn==ewFlame || wpn==ewFlame2)
        {
            if(fire_angle==-PI || fire_angle==PI) wdir=left;
            else if(fire_angle==-PI/2) wdir=up;
            else if(fire_angle==PI/2) wdir=down;
            else if(fire_angle==0) wdir=right;
            else if(fire_angle<-PI/2) wdir=l_up;
            else if(fire_angle<0) wdir=r_up;
            else if(fire_angle<(PI/2)) wdir=r_down;
            else if(fire_angle<PI) wdir=l_down;
        }
    }
    else
    {
        wx = x;
        wy = y;
    }
    
    if(q30_active())
    {
        int xoff = 0, yoff = 0;
        q30_enemy_shot_offset(this, &xoff, &yoff);
        wx += xoff;
        wy += yoff;
    }

    addEwpn(wx,wy,z,wpn,2,wdp,seeklink ? 0xFF : wdir, getUID(), q30_fz_px());
    sfx(fire_sfx(this,wpn),pan(int(x)));
    
    int i=Ewpns.Count()-1;
    weapon *ew = (weapon*)(Ewpns.spr(i));
    
    // addEwpn makes no weapon for an id that isn't an enemy weapon (a script can set one), and
    // with no other eweapon out there is none to change (upstream 8c6b476a5, 2.55.18 / 3.0).
    // 2.53 quests still take their random number.
    if(!ew && q30_active())
        return;
    
    if(!seeklink && (zc_game_rand()&4) && ew)
    {
        ew->angular=true;
        ew->angle=fire_angle;
    }
    
    if(ew && wpn==ewFlame && wpnsbuf[ewFLAME].frames>1)
    {
        ew->aframe=zc_game_rand()%wpnsbuf[ewFLAME].frames;
        ew->tile+=ew->aframe;
    }
    
    for(int j=Ewpns.Count()-1; j>0; j--)
    {
        Ewpns.swap(j,j-1);
    }
}

void enemy::FireWeapon()
{
    /*
     * Type:
     * 0x01: Boss fireball
     * 0x02: Seeks Link
     * 0x04: Fast projectile
     * 0x00-0x30: If 0x02, slants toward (type>>3)-1
     */
    // (2.55/3.0: Custom Weapon 1-10 can be fired, and nothing is done without any weapon)
    if(q30_active() ? wpn<1 || (wpn<wEnemyWeapons && dmisc1!=9 && dmisc1!=10 && (wpn<wScript1 || wpn>wScript10))
            : wpn<wEnemyWeapons && dmisc1!=9 && dmisc1!=10)  // Summoning doesn't require weapons
        return;
        
    if(wpn==ewFireTrail && dmisc1>=e1t3SHOTS && dmisc1<=e1t8SHOTS)
        dmisc1 = e1tEACHTILE;
        
    // (2.55/3.0: from the middle of a hit box of its own size)
    fix sx=x, sy=y;

    if(q30_active())
    {
        int xoff = 0, yoff = 0;
        q30_enemy_shot_offset(this, &xoff, &yoff);
        sx += xoff;
        sy += yoff;
    }

    switch(dmisc1)
    {
    case e1t5SHOTS: //BS-Aquamentus
        Ewpns.add(new weapon(sx,sy,z,wpn,2+(((dir^left)+5)<<3),wdp,dir,-1, getUID(),false));
        q30_shot_fakez(this);
        Ewpns.add(new weapon(sx,sy,z,wpn,2+(((dir^right)+5)<<3),wdp,dir,-1, getUID(),false));
        q30_shot_fakez(this);
        
        //fallthrough
    case e1t3SHOTSFAST:
    case e1t3SHOTS: //Aquamentus
        Ewpns.add(new weapon(sx,sy,z,wpn,2+(((dir^left)+1)<<3)+(dmisc1==e1t3SHOTSFAST ? 4:0),wdp,dir,-1, getUID(),false));
        q30_shot_fakez(this);
        Ewpns.add(new weapon(sx,sy,z,wpn,2+(((dir^right)+1)<<3)+(dmisc1==e1t3SHOTSFAST ? 4:0),wdp,dir,-1, getUID(),false));
        q30_shot_fakez(this);
        
        //fallthrough
    default:
        Ewpns.add(new weapon(sx,sy,z,wpn,2+(dmisc1==e1t3SHOTSFAST || dmisc1==e1tFAST ? 4:0),wdp,wpn==ewFireball2 || wpn==ewFireball ? 0:dir,-1, getUID(),false));
        q30_shot_fakez(this);
        sfx(fire_sfx(this,wpn),pan(int(x)));
        break;
        
    case e1tSLANT:
    {
        int slant = 0;
        
        if(((Link.x-x) < -8 && dir==up) || ((Link.x-x) > 8 && dir==down) || ((Link.y-y) < -8 && dir==left) || ((Link.y-y) > 8 && dir==right))
            slant = left;
        else if(((Link.x-x) > 8 && dir==up) || ((Link.x-x) < -8 && dir==down) || ((Link.y-y) > 8 && dir==left) || ((Link.y-y) < -8 && dir==right))
            slant = right;
            
        Ewpns.add(new weapon(sx,sy,z,wpn,2+(((dir^slant)+1)<<3),wdp,wpn==ewFireball2 || wpn==ewFireball ? 0:dir,-1, getUID(),false));
        q30_shot_fakez(this);
        sfx(fire_sfx(this,wpn),pan(int(x)));
        break;
    }
    
    case e1t8SHOTS: //Fire Wizzrobe
        Ewpns.add(new weapon(sx,sy,z,wpn,0,wdp,l_up,-1, getUID(),false));
        q30_shot_fakez(this);
        Ewpns.add(new weapon(sx,sy,z,wpn,0,wdp,l_down,-1, getUID(),false));
        q30_shot_fakez(this);
        Ewpns.add(new weapon(sx,sy,z,wpn,0,wdp,r_up,-1, getUID(),false));
        q30_shot_fakez(this);
        Ewpns.add(new weapon(sx,sy,z,wpn,0,wdp,r_down,-1, getUID(),false));
        q30_shot_fakez(this);
        
        //fallthrough
    case e1t4SHOTS: //Stalfos 3
        Ewpns.add(new weapon(sx,sy,z,wpn,0,wdp,up,-1, getUID(),false));
        q30_shot_fakez(this);
        Ewpns.add(new weapon(sx,sy,z,wpn,0,wdp,down,-1, getUID(),false));
        q30_shot_fakez(this);
        Ewpns.add(new weapon(sx,sy,z,wpn,0,wdp,left,-1, getUID(),false));
        q30_shot_fakez(this);
        Ewpns.add(new weapon(sx,sy,z,wpn,0,wdp,right,-1, getUID(),false));
        q30_shot_fakez(this);
        sfx(fire_sfx(this,wpn),pan(int(x)));
        break;
        
    case e1tSUMMON: // Bat Wizzrobe
    {
        if(q30_active())      // (2.55/3.0: up to attribute 4 at once, and attribute 5 in all, or 41)
        {
            if(q30_summon_enemy(this,dmisc3,dmisc4,dmisc5 ? dmisc5 : 41,true))
                sfx(fire_sfx_or(this,get_bit(quest_rules,qr_MORESOUNDS) ? WAV_ZN1SUMMON : WAV_FIRE),pan(int(x)));

            break;
        }

        if(dmisc4==0) break;  // Summon 0
        
        int bc=0;
        
        for(int gc=0; gc<guys.Count(); gc++)
        {
            if((((enemy*)guys.spr(gc))->id) == dmisc3)
            {
                ++bc;
            }
        }
        
        if(bc<=40)  // Not too many enemies
        {
            int kids = guys.Count();
            int bats=(zc_game_rand()%zc_max(1,dmisc4))+1;
            
            for(int i=0; i<bats; i++)
            {
                if(addenemy(x,y,dmisc3,-10))
                {
                    ((enemy*)guys.spr(kids+i))->count_enemy = false;
                }
            }
            
            sfx(fire_sfx_or(this,get_bit(quest_rules,qr_MORESOUNDS) ? WAV_ZN1SUMMON : WAV_FIRE),pan(int(x)));
        }
        
        break;
    }
    
    case e1tSUMMONLAYER: // Summoner
    {
        if(q30_active())      // (2.55/3.0: up to attribute 4 at once, or 3, and attribute 5 in all, or 41)
        {
            if(q30_summon_layered_enemies(this,dmisc4 ? dmisc4 : 3,dmisc5 ? dmisc5 : 41,true))
                sfx(fire_sfx_or(this,get_bit(quest_rules,qr_MORESOUNDS) ? WAV_ZN1SUMMON : WAV_FIRE),pan(int(x)));

            break;
        }

        if(count_layer_enemies()==0)
        {
            break;
        }
        
        int kids = guys.Count();
        
        if(kids<40)
        {
            int newguys=(zc_game_rand()%3)+1;
            bool summoned=false;
            
            for(int i=0; i<newguys; i++)
            {
                int id2=vbound(random_layer_enemy(),eSTART,eMAXGUYS-1);
                int x2=0;
                int y2=0;
                
                for(int k=0; k<20; ++k)
                {
                    // (a 3.0 scrolling region: upstream places them on its top-left screen)
                    x2=16*((zc_game_rand()%12)+2)-q30_region_offset_x();
                    y2=16*((zc_game_rand()%7)+2)-q30_region_offset_y();
                    
                    if((!m_walkflag(x2,y2,0))&&((abs(x2-Link.getX())>=32)||(abs(y2-Link.getY())>=32)))
                    {
                        if(addenemy(x2,y2,get_bit(quest_rules,qr_ENEMIESZAXIS) ? 64 : 0,id2,-10))
                            ((enemy*)guys.spr(kids+i))->count_enemy = false;
                            
                        summoned=true;
                        break;
                    }
                }
            }
            
            if(summoned)
            {
                sfx(fire_sfx_or(this,get_bit(quest_rules,qr_MORESOUNDS) ? WAV_ZN1SUMMON : WAV_FIRE),pan(int(x)));
            }
        }
        
        break;
    }
    }
}

bool enemy::dont_draw()
{
    if(fading==fade_invisible || (((flags2&guy_blinking)||(fading==fade_flicker)) && (clk&1)))
        return true;
        
    if(flags&guy_invisible)
        return true;
        
    if(flags&lens_only && !lensclk)
        return true;
        
    return false;
}

// 2.55/3.0: how the enemy editor's flags let the enemy be seen (upstream enemy::draw's canSee):
// 2 drawn, 1 cloaked, 0 not at all; 2 for 2.53 quests
static int q30_enemy_sight(const enemy *e)
{
    const Q30GuyData *x = q30_active() ? q30_guy_data(e->id & 0xFFF) : NULL;

    if(!x)
        return 2;

    const dword f = e->q30_editorflags;
    int see = 2;

    if(f & 0x01)        // invisible (ENEMY_FLAG1), cloaked with flag 4, seen with attribute 13's item (flag 2)
    {
        see = (f & 0x08) ? 1 : 0;

        if(x->attributes[12] >= 0 && (f & 0x02) && game->get_item(x->attributes[12]))
            see = 2;
    }

    if(see == 0 && lensclk && (e->flags & lens_only))
        see = 2;

    if(see == 0 && (f & 0x08))
        see = 1;

    if(see == 2 && (f & 0x8000))    // always cloaked (ENEMY_FLAG16)
        see = 1;

    return see;
}

// base drawing function to be used by all derived classes instead of
// sprite::draw()
void enemy::draw(BITMAP *dest)
{
    if(dont_draw())
        return;
        
    const int q30_see = q30_enemy_sight(this);

    if(q30_see == 0)
        return;

    q30_spawning = clk < 0;     // (upstream's sprite::draw sets isspawning so)

    const bool q30_steady = q30_active() && !q30_npc_can_flicker(getUID());     // (2.55/3.0: npc->CanFlicker off)
    int cshold=cs;
    
    if(dying)
    {
        if(clk2>=19)
        {
            if(!(clk2&2))
            {
                if(q30_see == 1)
                    sprite::drawcloaked(dest);
                else
                    sprite::draw(dest);
            }
                
            return;
        }
        
        flip = 0;
        tile = wpnsbuf[iwDeath].tile;
        
        if(q30_death_sprite_anim())
        {
            // 2.55/3.0 without qr_HARDCODED_ENEMY_ANIMS (upstream enemy::draw): the enemy's own
            // death sprite plays once through, its frames and speed; clk2 stays at 1-2 meanwhile,
            // so Dead() ends it the frame after the last one
            const wpndata &ds = wpnsbuf[q30_guy_death_sprite(id & 0xFFF)];
            tile = ds.tile;

            if(clk2 > 2)
            {
                q30_death_clk = 0;
                clk2 = 1;

                if(hp > -1000)
                    death_sfx();
            }

            if(clk2 == 1 && q30_death_clk > -1)
            {
                ++clk2;
                q30_death_frm = (q30_death_clk / zc_max(ds.speed, 1)) * zc_max(1, txsz);

                if(++q30_death_clk >= zc_max(1, ds.frames) * zc_max(1, ds.speed))
                {
                    q30_death_clk = -1;
                    clk2 = 1;
                }
            }

            tile += q30_death_frm;
        }
        else if(BSZ)
            tile += zc_min((15-clk2)/3,4);
        else if(clk2>6 && clk2<=12)
            ++tile;
            
        /* trying to get more death frames here
          if(wpnsbuf[wid].frames)
          {
          if(++clk2 >= wpnsbuf[wid].speed)
          {
          clk2 = 0;
          if(++aframe >= wpnsbuf[wid].frames)
          aframe = 0;
          }
          tile = wpnsbuf[wid].tile + aframe;
          }
          */
        
        if(q30_death_sprite_anim())
            cs = wpnsbuf[q30_guy_death_sprite(id & 0xFFF)].csets&15;
        else if(BSZ || fading==fade_blue_poof)
            cs = wpnsbuf[iwDeath].csets&15;
        else
            cs = (((clk2+5)>>1)&3)+6;
    }
    else if(hclk>0)
    {
        if(family==eeGANON)
            cs=(((hclk-1)>>1)&3)+6;
        else if(hclk<33 && !get_bit(quest_rules,qr_ENEMIESFLICKER) && !q30_steady)
            cs=(((hclk-1)>>1)&3)+6;
    }
    
    if(q30_see == 1 || ((tmpscr->flags3&fINVISROOM) &&
            !(current_item(itype_amulet)) &&
            !(q30_lens_does(2) &&       // (2.55/3.0: the lens's flag 5)
              lensclk) && family!=eeGANON))
    {
        sprite::drawcloaked(dest);
    }
    else
    {
        if(family !=eeGANON && hclk>0 && get_bit(quest_rules,qr_ENEMIESFLICKER) && !q30_steady)
        {
            const int fl = q30_hit_flicker(false, hp > 0, this);   // (2.53: drawn every other frame)

            if(fl == 0)
                sprite::draw(dest);
            else if(fl == 2)    // (2.55/3.0: the flicker colour)
            {
                sprite::draw(q30_flicker_begin(dest));
                q30_flicker_end(dest);
            }
        }
        else
        {
            if(q30_frozenclock < 0)     // (2.55/3.0) frozen: the frozen tile, and its CSet in the boss slot
            {
                if(q30_frozentile > 0)
                    tile = q30_frozentile;

                loadpalset(csBOSS, q30_frozencset);
            }

            sprite::draw(dest);
        }
    }
    
    cs=cshold;
}

// similar to the overblock function--can do up to a 32x32 sprite
void enemy::drawblock(BITMAP *dest,int mask)
{
    int thold=tile;
    int t1=tile;
    int t2=tile+20;
    int t3=tile+1;
    int t4=tile+21;
    
    switch(mask)
    {
    case 1:
        enemy::draw(dest);
        break;
        
    case 3:
        if(flip&2)
            zc_swap(t1,t2);
            
        tile=t1;
        enemy::draw(dest);
        tile=t2;
        yofs+=16;
        enemy::draw(dest);
        yofs-=16;
        break;
        
    case 5:
        t2=tile+1;
        
        if(flip&1)
            zc_swap(t1,t2);
            
        tile=t1;
        enemy::draw(dest);
        tile=t2;
        xofs+=16;
        enemy::draw(dest);
        xofs-=16;
        break;
        
    case 15:
        if(flip&1)
        {
            zc_swap(t1,t3);
            zc_swap(t2,t4);
        }
        
        if(flip&2)
        {
            zc_swap(t1,t2);
            zc_swap(t3,t4);
        }
        
        tile=t1;
        enemy::draw(dest);
        tile=t2;
        yofs+=16;
        enemy::draw(dest);
        yofs-=16;
        tile=t3;
        xofs+=16;
        enemy::draw(dest);
        tile=t4;
        yofs+=16;
        enemy::draw(dest);
        xofs-=16;
        yofs-=16;
        break;
    }
    
    tile=thold;
}

// Upstream's enemy::enemycanfall(id, false).
static bool q30_enemy_can_fall(int id)
{
    if(((unsigned)(id&0xFFF)) > MAXGUYS-1 || id <= 0)
        return false;

    switch(guysbuf[id&0xFFF].family)
    {
    case eeGUY:
        if(id < eOCTO1S)
            return false;

        return guysbuf[id&0xFFF].misc10 == 1 || guysbuf[id&0xFFF].misc10 == 2;

    case eeGHOMA:
    case eeDIG:
        return false;
    }

    return true;
}

void enemy::drawshadow(BITMAP *dest, bool translucent)
{
    if(dont_draw() || q30_sideview_gravity(tmpscr))
    {
        return;
    }
    
    if(dying)
    {
        return;
    }
    
    if(((tmpscr->flags3&fINVISROOM)&& !(current_item(itype_amulet)))||
            (darkroom))
    {
        return;
    }
    else
    {
        /*   if (canfall(id) && z>0)
             shadowtile = q30_shadow_tile(iwShadow);
           sprite::drawshadow(dest,translucent);
           if (z==0)
             shadowtile = 0;*/
        // a bad idea, as enemies do their own setting of the shadow tile (since some use the
        // 2x2 tiles, shadows animate, etc.) -DD
        
        //this hack is in place as not all enemies that should use the z axis while in the air
        //(ie rocks, boulders) actually do. To be removed when the enemy revamp is complete -DD
        // 2.55+ quests (upstream's enemy::can_drawshadow): only guys, Gohmas and Digdoggers have a
        // shadow on the ground, so a flier's shows only once it has height; none over a pitfall
        const bool falls = q30_active() ? q30_enemy_can_fall(id) : canfall(id);

        if(falls && shadowtile == 0)
            shadowtile = q30_shadow_tile(iwShadow);
            
        // (2.55/3.0: a script's FakeZ lifts it too)
        if((z>0 || !falls || (q30_active() && q30_fz_px() > 0)) && !q30_shadow_overpit())
            sprite::drawshadow(dest,translucent);
    }
}

void enemy::masked_draw(BITMAP *dest,int mx,int my,int mw,int mh)
{
    BITMAP *sub=create_sub_bitmap(dest,mx,my,mw,mh);
    
    if(sub!=NULL)
    {
        // A 3.0 scrolling region: upstream's sprite::draw takes the viewport off only on the frame
        // and scroll buffers, so a sprite drawn into this window shows at its region-wide place, as
        // if the camera stood at the region's top-left (a Wall Master out of the wall is seen only
        // in the region's top-left screen).
        const int ocx = q30_draw_cam_x, ocy = q30_draw_cam_y;
        
        if(q30_region_on())
        {
            q30_draw_cam_x = -q30_region_offset_x();
            q30_draw_cam_y = -q30_region_offset_y();
        }
        
        xofs-=mx;
        yofs-=my;
        enemy::draw(sub);
        xofs+=mx;
        yofs+=my;
        q30_draw_cam_x = ocx;
        q30_draw_cam_y = ocy;
        destroy_bitmap(sub);
    }
    else
        enemy::draw(dest);
}

// override hit detection to check for invicibility, stunned, etc
bool enemy::hit(sprite *s)
{
    if(!(s->scriptcoldet&1)) return false;
    
    return (dying || hclk>0) ? false : sprite::hit(s);
}

bool enemy::hit(int tx,int ty,int tz,int txsz2,int tysz2,int tzsz2)
{
    return (dying || hclk>0) ? false : sprite::hit(tx,ty,tz,txsz2,tysz2,tzsz2);
}

bool enemy::hit(weapon *w)
{
    if(!(w->scriptcoldet&1)) return false;

    // 2.55/3.0: the weapon's box against the enemy's, as upstream's w->hit(this), so the
    // enemy's position is the one rounded to whole pixels
    if(q30_active())
        return (dying || hclk>0 || !(scriptcoldet&1) || id<0 || clk<0) ? false : w->hit(this);
    
    return (dying || hclk>0) ? false : sprite::hit(w);
}

//                         --==**==--

//   Movement routines that can be used by derived classes as needed

//                         --==**==--

// 2.55/3.0: whether it may leave the screen: with qr_OUTOFBOUNDSENEMIES or the enemy editor's flag 11,
// but not with both
bool enemy::q30_outside_ok() const
{
    return q30_active() && q30_quest_rule(168) != (q30_eflag(11) != 0);
}

void enemy::fix_coords(bool bound)
{
    if(q30_outside_ok())
        return;

    if(q30_active() && (q30_npc_moveflags(this) & 0x2000))      // move_ignore_screenedge
        bound = false;

    if(bound)
    {
        int rl, rt, rr, rb;     // the screen, or a 3.0 scrolling region
        q30_region_bounds(&rl, &rt, &rr, &rb);
        // (2.55/3.0, upstream's fix_coords: a walker with the size tab's tile width or height
        // keeps its tiles in, by its tile width both ways)
        const bool walker = q30_sizeflags && !isflier(id);
        x=vbound(x, rl, (walker && (q30_sizeflags & 0x001)) ? rr-((txsz-1)*16) : rr-16);
        y=vbound(y, rt, (walker && (q30_sizeflags & 0x002)) ? rb-((txsz-1)*16) : rb-16);
    }
    
    if(!OUTOFBOUNDS)
    {
        x=(fix)(q30_tile16(int(x))+((int(x)&8)?16:0));
        
        if(q30_sideview_gravity(tmpscr))
            y=(fix)(q30_tile8(int(y))+((int(y)&4)?8:0));
        else
            y=(fix)(q30_tile16(int(y))+((int(y)&8)?16:0));
    }
}

bool enemy::cannotpenetrate()
{
    return (family == eeAQUA || family == eeMANHAN || family == eeGHOMA);
}

// 2.55/3.0: the enemy editor's "off-grid movement" flag (upstream's OFFGRID_ENEMY, ENEMY_FLAG15)
bool enemy::q30_offgrid()
{
    return q30_eflag(15) != 0;
}

/***  Collision detection & handling  ***/

// Whether a boomerang, hookshot or arrow takes any item it touches: qr_BRANGPICKUP for 2.53
// quests (take < 0); for 2.55/3.0 its item's flag 4, a key with its flag 7, or an item marked
// "can grab" (upstream's ipCANGRAB)
static bool q30_take_any(int take, int pitem, item *it)
{
    if(take < 0)
        return get_bit(quest_rules,qr_BRANGPICKUP) != 0;

    const bool key = itemsbuf[it->id].family==itype_key || itemsbuf[it->id].family==itype_lkey;
    return q30_item_flag(pitem, ITEM_FLAG4) || (it->pickup & 8192) != 0 || (key && q30_item_flag(pitem, Q30_ITEM_FLAG7));
}

// 2.55/3.0 (upstream weapon::collision_check, as a weapon breaks or stops on landing): an lweapon
// hits the enemies it touches right then, before it goes (check_enemy_lweapon_collision)
bool q30_weapon_no_collision(weapon *w);     // q30_weapon_fx.h

void q30_weapon_collision_check(weapon *w)
{
    if(!(w->scriptcoldet&1) || q30_weapon_no_collision(w))
        return;

    bool lw = false;

    for(int i=0; i<Lwpns.Count() && !lw; i++)
        lw = Lwpns.spr(i) == w;

    if(!lw)
        return;

    if(w->Dead() || w->id==wSword || w->id==wHammer || w->id==wWand || q30_switchhook_held(w))
        return;

    for(int j=0; j<guys.Count(); j++)
    {
        enemy *e = (enemy*)guys.spr(j);

        if(e->hit(w))
        {
            int h = e->takehit(w);

            if(h < 0)
            {
                q30_npc_hit(e, w);
                w->q30_hit_pierce(true);
            }
            else if(h)
                w->onhit(false);

            if(abs(h)==2)
                break;
        }

        if(w->Dead())
            break;
    }
}

void check_collisions()
{
    for(int i=0; i<Lwpns.Count(); i++)
    {
        weapon *w = (weapon*)Lwpns.spr(i);
        
        if(!(w->Dead()) && w->id!=wSword && w->id!=wHammer && w->id!=wWand && !q30_switchhook_held(w))
        {
            for(int j=0; j<guys.Count(); j++)
            {
                enemy *e = (enemy*)guys.spr(j);
                
                if(e->hit(w))
                {
                    int h = e->takehit(w);
                    
                    // NOT FOR PUBLIC RELEASE
                    /*if(h==3) //Mirror shield
                    {
                    if (w->id==ewFireball || w->id==wRefFireball)
                    {
                      w->id=wRefFireball;
                      switch(e->dir)
                      {
                    	case up:    e->angle += (PI - e->angle) * 2.0;      break;
                    	case down:  e->angle = -e->angle;                   break;
                    	case left:  e->angle += ((-PI/2) - e->angle) * 2.0; break;
                    	case right: e->angle += (( PI/2) - e->angle) * 2.0; break;
                    	// TODO: the following. -L.
                    	case l_up:  break;
                    	case r_up:  break;
                    	case l_down: break;
                    	case r_down: break;
                      }
                    }
                    else
                    {
                      w->id = ((w->id==ewMagic || w->id==wRefMagic || w->id==wMagic) ? wRefMagic : wRefBeam);
                      w->dir ^= 1;
                      if(w->dir&2)
                    	w->flip ^= 1;
                      else
                    	w->flip ^= 2;
                    }
                    w->ignoreLink=false;
                    }
                    else*/
                    if(h < 0 && q30_active())
                    {
                        q30_npc_hit(e, w);          // (npc->HitBy[])
                        w->q30_hit_pierce(true);    // (2.55/3.0: the weapon's pierces)
                    }
                    else if(h)
                    {
                        w->onhit(false);
                    }
                    
                    if(h==2 || (h==-2 && q30_active()))
                    {
                        break;
                    }
                }
                
                if(w->Dead())
                {
                    break;
                }
            }
            
            // 2.55/3.0 (upstream check_enemy_lweapon_collision): the weapon's item decides: a
            // boomerang's or hookshot's flag 5 drags items, an arrow's flag 2 picks them up,
            // flag 4 takes any item and flag 7 keys; items marked "can grab" always go
            int q30_take = -1;      // -1 the rules; 0 picks up; 1 drags; 2 neither
            int q30_pitem = -1;

            if(q30_active() && (w->id == wBrang || w->id == wHookshot || w->id == wArrow))
            {
                q30_pitem = w->parentitem >= 0 ? w->parentitem
                          : current_item_id(w->id==wBrang ? itype_brang : w->id==wArrow ? itype_arrow : itype_hookshot);

                if(w->id == wArrow)
                    q30_take = q30_item_flag(q30_pitem, ITEM_FLAG2) ? 0 : 2;
                else
                    q30_take = q30_item_flag(q30_pitem, ITEM_FLAG5) ? 1 : 0;
            }

            if(q30_take >= 0 ? q30_take == 1 : get_bit(quest_rules,qr_Z3BRANG_HSHOT) != 0)
            {
                if(w->id == wBrang || w->id==wHookshot)
                {
                    for(int j=0; j<items.Count(); j++)
                    {
                        if(items.spr(j)->hit(w))
                        {
                            bool priced = ((item*)items.spr(j))->PriceIndex >-1;

                            if(q30_sprite_sinks(items.spr(j)))
                                continue;

                            if((((item*)items.spr(j))->pickup & ipTIMER && ((item*)items.spr(j))->clk2 >= q30_item_spawn_flicker())
                                    || (q30_take_any(q30_take, q30_pitem, (item*)items.spr(j)) && !priced && !(((item*)items.spr(j))->pickup & ipDUMMY)))
                            {
                                // 2.55/3.0 quests: COLLECT_ITEM as the boomerang or hookshot takes
                                // the item to drag (upstream: how 3, ranged drag; the weapon), and
                                // a script may stop it
                                if(q30_generic_listening(Z30EV_COLLECT_ITEM))
                                {
                                    item *it = (item*)items.spr(j);
                                    const long it_uid = it->getUID();
                                    const Q30PickupString ps = q30_item_string(it->id, it_uid);
                                    long ev[8] = { it->id * 10000L, it->pickup * 10000L, ps.str * 10000L, ps.flags * 10000L, 0, it_uid, 3 * 10000L, w->getUID() };
                                    q30_throw_generic_event(Z30EV_COLLECT_ITEM, ev, 8);

                                    if(ev[4] || j >= items.Count() || items.spr(j)->getUID() != it_uid)
                                        continue;   // nullified (or a script moved the items)
                                }

                                if(w->id == wBrang)
                                {
                                    w->onhit(false);
                                }
                                
                                if(w->dragging==-1)
                                {
                                    w->dead=1;
                                    /*if (w->id==wBrang&&w->dummy_bool[0]&&(w->misc==1))
                                    {
                                      add_grenade(w->x,w->y,w->z,(enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].power : current_item_power(itype_brang))>0,w->parentid);
                                      w->dummy_bool[0]=false;
                                    }*/
                                    ((item*)items.spr(j))->clk2=q30_item_timeout_dur()/2;
                                    w->dragging=j;
                                }
                            }
                        }
                    }
                }
            }
            else if(q30_take != 2)
            {
                if(w->id == wBrang || w->id == wArrow || w->id==wHookshot)
                {
                    for(int j=0; j<items.Count(); j++)
                    {
                        if(items.spr(j)->hit(w))
                        {
                            bool priced = ((item*)items.spr(j))->PriceIndex >-1;

                            if(q30_sprite_sinks(items.spr(j)))
                                continue;

                            if((((item*)items.spr(j))->pickup & ipTIMER && ((item*)items.spr(j))->clk2 >= q30_item_spawn_flicker())
                                    || (q30_take_any(q30_take, q30_pitem, (item*)items.spr(j)) && !priced))
                            {
                                if(itemsbuf[items.spr(j)->id].collect_script)
                                {
                                    q30_run_collect_script(items.spr(j)->id);
                                }
                                
                                //getitem(items.spr(j)->id);
                                //items.del(j);
                                Link.checkitems(j);
                                //--j;
                            }
                        }
                    }
                }
            }
        }
    }
}

void dragging_item()
{
    if(q30_active() || get_bit(quest_rules,qr_Z3BRANG_HSHOT))
    {
        for(int i=0; i<Lwpns.Count(); i++)
        {
            weapon *w = (weapon*)Lwpns.spr(i);

            // (2.55/3.0: by the weapon's item, flag 5)
            if((w->id == wBrang || w->id==wHookshot) &&
               (!q30_active() || (w->parentitem >= 0 && q30_item_flag(w->parentitem, ITEM_FLAG5))))
            {
                if(w->dragging>=0 && w->dragging<items.Count())
                {
                    items.spr(w->dragging)->x=w->x;
                    items.spr(w->dragging)->y=w->y;
                    
                    // Drag the Fairy enemy as well as the Fairy item
                    int id = items.spr(w->dragging)->id;
                    
                    if(itemsbuf[id].family ==itype_fairy && itemsbuf[id].misc3)
                    {
                        movefairy2(w->x,w->y,items.spr(w->dragging)->misc);
                    }
                }
            }
        }
    }
}

int more_carried_items()
{
    int hasmorecarries = 0;
    
    for(int i=0; i<items.Count(); i++)
    {
        if(((item*)items.spr(i))->pickup & ipENEMY)
        {
            hasmorecarries++;
        }
    }
    
    return hasmorecarries;
}

// messy code to do the enemy-carrying-the-item thing
void roaming_item()
{
    if(!(hasitem&(4|2)) || !loaded_enemies)     // (2.55: a bit test, as hasitem 8 now exists)
        return;
    
    // All enemies already dead upon entering a room?
    if(guys.Count()==0)
    {
        return;
    }
    
    // Lost track of the carrier?
    if(guycarryingitem<0 || guycarryingitem>=guys.Count() ||
       !((enemy*)guys.spr(guycarryingitem))->itemguy)
    {
        guycarryingitem=-1;
        for(int j=0; j<guys.Count(); j++)
        {
            if(((enemy*)guys.spr(j))->itemguy)
            {
                guycarryingitem=j;
                break;
            }
        }
    }
    
    if(hasitem&4)
    {
        guycarryingitem = -1;
        
        for(int i=0; i<guys.Count(); i++)
        {
            if(((enemy*)guys.spr(i))->itemguy)
            {
                guycarryingitem = i;
            }
        }
        
        if(guycarryingitem == -1)                                      //This happens when "default enemies" such as
        {
            return;                                               //eSHOOTFBALL are alive but enemies from the list
        }                                                       //are not. Defer to LinkClass::checkspecial().
        
        int Item=mapscr_item(tmpscr);   // (256 and up in a 2.55/3.0 quest)
        
        hasitem &= ~4;

        if((!getmapflag(mITEM) || q30_item_returns()) && (tmpscr->hasitem != 0))
        {
            additem(0,0,Item,ipENEMY+ipONETIME+ipBIGRANGE
                    + (((tmpscr->flags3&fHOLDITEM) || (itemsbuf[Item].family==itype_triforcepiece)) ? ipHOLDUP : 0)
                   );
            hasitem |= 2;
        }
        else
        {
            return;
        }
    }
    
    for(int i=0; i<items.Count(); i++)
    {
        if(((item*)items.spr(i))->pickup&ipENEMY)
        {
            if(get_bit(quest_rules,qr_HIDECARRIEDITEMS))
            {
                items.spr(i)->x = -128; // Awfully inelegant, innit?
                items.spr(i)->y = -128;
            }
            else if(guycarryingitem>=0 && guycarryingitem<guys.Count())
            {
                q30_place_carried((enemy*)guys.spr(guycarryingitem), items.spr(i));
            }
        }
    }
}

const char *old_guy_string[OLDMAXGUYS] =
{
    "(None)","Abei","Ama","Merchant","Moblin","Fire","Fairy","Goriya","Zelda","Abei 2","Empty","","","","","","","","","",
    // 020
    "Octorok (L1, Slow)","Octorok (L2, Slow)","Octorok (L1, Fast)","Octorok (L2, Fast)","Tektite (L1)",
    // 025
    "Tektite (L2)","Leever (L1)","Leever (L2)","Moblin (L1)","Moblin (L2)",
    // 030
    "Lynel (L1)","Lynel (L2)","Peahat (L1)","Zora","Rock",
    // 035
    "Ghini (L1, Normal)","Ghini (L1, Phantom)","Armos","Keese (CSet 7)","Keese (CSet 8)",
    // 040
    "Keese (CSet 9)","Stalfos (L1)","Gel (L1, Normal)","Zol (L1, Normal)","Rope (L1)",
    // 045
    "Goriya (L1)","Goriya (L2)","Trap (4-Way)","Wall Master","Darknut (L1)",
    // 050
    "Darknut (L2)","Bubble (Sword, Temporary Disabling)","Vire (Normal)","Like Like","Gibdo",
    // 055
    "Pols Voice (Arrow)","Wizzrobe (Teleporting)","Wizzrobe (Floating)","Aquamentus (Facing Left)","Moldorm",
    // 060
    "Dodongo","Manhandla (L1)","Gleeok (1 Head)","Gleeok (2 Heads)","Gleeok (3 Heads)",
    // 065
    "Gleeok (4 Heads)","Digdogger (1 Kid)","Digdogger (3 Kids)","Digdogger Kid (1)","Digdogger Kid (2)",
    // 070
    "Digdogger Kid (3)","Digdogger Kid (4)","Gohma (L1)","Gohma (L2)","Lanmola (L1)",
    // 075
    "Lanmola (L2)","Patra (L1, Big Circle)","Patra (L1, Oval)","Ganon","Stalfos (L2)",
    // 080
    "Rope (L2)","Bubble (Sword, Permanent Disabling)","Bubble (Sword, Re-enabling)","Shooter (Fireball)","Item Fairy ",
    // 085
    "Fire","Octorok (Magic)", "Darknut (Death Knight)", "Gel (L1, Tribble)", "Zol (L1, Tribble)",
    // 090
    "Keese (Tribble)", "Vire (Tribble)", "Darknut (Splitting)", "Aquamentus (Facing Right)", "Manhandla (L2)",
    // 095
    "Trap (Horizontal, Line of Sight)", "Trap (Vertical, Line of Sight)", "Trap (Horizontal, Constant)", "Trap (Vertical, Constant)", "Wizzrobe (Fire)",
    // 100
    "Wizzrobe (Wind)", "Ceiling Master ", "Floor Master ", "Patra (BS Zelda)", "Patra (L2)",
    // 105
    "Patra (L3)", "Bat", "Wizzrobe (Bat)", "Wizzrobe (Bat 2) ", "Gleeok (Fire, 1 Head)",
    // 110
    "Gleeok (Fire, 2 Heads)",  "Gleeok (Fire, 3 Heads)","Gleeok (Fire, 4 Heads)", "Wizzrobe (Mirror)", "Dodongo (BS Zelda)",
    // 115
    "Dodongo (Fire) ","Trigger", "Bubble (Item, Temporary Disabling)", "Bubble (Item, Permanent Disabling)", "Bubble (Item, Re-enabling)",
    // 120
    "Stalfos (L3)", "Gohma (L3)", "Gohma (L4)", "NPC 1 (Standing) ", "NPC 2 (Standing) ",
    // 125
    "NPC 3 (Standing) ", "NPC 4 (Standing) ", "NPC 5 (Standing) ", "NPC 6 (Standing) ", "NPC 1 (Walking) ",
    // 130
    "NPC 2 (Walking) ", "NPC 3 (Walking) ", "NPC 4 (Walking) ", "NPC 5 (Walking) ", "NPC 6 (Walking) ",
    // 135
    "Boulder", "Goriya (L3)", "Leever (L3)", "Octorok (L3, Slow)", "Octorok (L3, Fast)",
    // 140
    "Octorok (L4, Slow)", "Octorok (L4, Fast)", "Trap (8-Way) ", "Trap (Diagonal) ", "Trap (/, Constant) ",
    // 145
    "Trap (/, Line of Sight) ", "Trap (\\, Constant) ", "Trap (\\, Line of Sight) ", "Trap (CW, Constant) ", "Trap (CW, Line of Sight) ",
    // 150
    "Trap (CCW, Constant) ", "Trap (CCW, Line of Sight) ", "Wizzrobe (Summoner)", "Wizzrobe (Ice) ", "Shooter (Magic)",
    // 155
    "Shooter (Rock)", "Shooter (Spear)", "Shooter (Sword)", "Shooter (Fire)", "Shooter (Fire 2)",
    // 160
    "Bombchu", "Gel (L2, Normal)", "Zol (L2, Normal)", "Gel (L2, Tribble)", "Zol (L2, Tribble)",
    // 165
    "Tektite (L3) ", "Spinning Tile (Combo)", "Spinning Tile (Enemy Sprite)", "Lynel (L3) ", "Peahat (L2) ",
    // 170
    "Pols Voice (Magic) ", "Pols Voice (Whistle) ", "Darknut (Mirror) ", "Ghini (L2, Fire) ", "Ghini (L2, Magic) ",
    // 175
    "Grappler Bug (HP) ", "Grappler Bug (MP) "
};

/*** end of guys.cc ***/

