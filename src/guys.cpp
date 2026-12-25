//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  guys.cc
//
//  "Guys" code (and other related stuff) for zelda.cc
//
//--------------------------------------------------------

#include "precompiled.h" //always first

#include "port/game/q30_scripts.h"
#include "port/game/zc_rng.h"       // the game's random numbers (2.55/3.0: upstream's generators)
#include "port/game/q30_math.h"     // zc_sin & co.: upstream's deterministic trig for 2.55/3.0 quests
#include "port/game/q30_triggers.h"
#include "port/game/q30_regions.h"

#include <string.h>
#include <stdio.h>
#include "zc_alleg.h"
#include "guys.h"
#include "zelda.h"
#include "zsys.h"
#include "maps.h"
#include "link.h"
#include "subscr.h"
#include "ffscript.h"
#include "gamedata.h"
#include "defdata.h"
#include "mem_debug.h"
#include "zscriptversion.h"

extern LinkClass   Link;
extern sprite_list  guys, items, Ewpns, Lwpns, Sitems, chainlinks, decorations;
extern zinitdata    zinit;

int repaircharge=0;
bool adjustmagic=false;
bool learnslash=false;
int wallm_load_clk=0;
int sle_x,sle_y,sle_cnt,sle_clk;
int vhead=0;
int guycarryingitem=0;

char *guy_string[eMAXGUYS];
extern byte emulation_patches[emuLAST];
extern word quest_header_zelda_version;
extern word quest_header_zelda_build;
extern int q255_header_build;           // q255_basic.cpp: a 2.55/3.0 quest's header build
extern int q255_region_mapping;         // q255_init.cpp: the init data's region mapping (0 full, 1 physical)
void q30_mark_visited(int sc);          // zc_subscr.cpp: upstream's mark_visited (2.55/3.0 only)

bool q30_enemy_death_event(long uid);   // newer quests' ENEMY_DEATH generic script event (below)
void q30_enemy_killed(long uid);         // an enemy that held a screen state died (q30_triggers.cpp)

// Quests saved by 1.92 or 2.10 (behaviour checked in the 1.92 b114 and 2.10 sources).
static bool quest_192_210()
{
    return quest_header_zelda_version > 0x190 && quest_header_zelda_version < 0x211;
}

// 2.50.0, 2.50.1 and the 2.50 betas, including the 2.50-era 0x211 quests.
static bool quest_250_before_build29()
{
    return quest_header_zelda_version == 0x211
           || (quest_header_zelda_version == 0x250 && quest_header_zelda_build < 29);
}

void never_return(int index);
void playLevelMusic();

bool q30_slopes_here();
int q30_check_slope(int tx, int ty, int tw, int th, bool fallthrough, bool platformonly);

bool q30_npc_jump_step(enemy *e, double dy);    // q30_scripts_cmds.h
void q30_weapon_no_pitfall(weapon *w);          // q30_weapon_fx.h

#undef ON_SIDEPLATFORM
#define ON_SIDEPLATFORM (q30_active() ? q30_on_sv_platform() : (_walkflag(x+4,y+16,0) || (y>=160 && currscr>=0x70 && !(tmpscr->flags2&wfDOWN))))

// If an enemy is this far out of the playing field, just remove it.
// (In a 3.0 scrolling region the playing field is the region: q30_region_bounds.)
#define OUTOFBOUNDS q30_out_of_bounds(int(x), int(y), (q30_sideview_gravity(tmpscr) && canfall(id)) != 0)

static bool q30_out_of_bounds(int x, int y, bool falls)
{
    int l, t, r, b;
    q30_region_bounds(&l, &t, &r, &b);     // 0, 0, 256, 176 outside regions
    return y > (falls ? b + 16 : b + 176) || y < t - 176 || x < l - 256 || x > r + 256;
}

namespace
{
    int trapConstantHorizontalID;
    int trapConstantVerticalID;
    int trapLOSHorizontalID;
    int trapLOSVerticalID;
    int trapLOS4WayID;
    
    int cornerTrapID;
    int centerTrapID;
    
    int rockID;
    int zoraID;
    int statueID;
}

void identifyCFEnemies()
{
    trapConstantHorizontalID=-1;
    trapConstantVerticalID=-1;
    trapLOSHorizontalID=-1;
    trapLOSVerticalID=-1;
    trapLOS4WayID=-1;
    cornerTrapID=-1;
    centerTrapID=-1;
    rockID=-1;
    zoraID=-1;
    statueID=-1;
    
    for(int i=0; i<eMAXGUYS; i++)
    {
        if((guysbuf[i].flags2&cmbflag_trph) && trapLOSHorizontalID==-1)
            trapLOSHorizontalID=i;
        if((guysbuf[i].flags2&cmbflag_trpv) && trapLOSVerticalID==-1)
            trapLOSVerticalID=i;
        if((guysbuf[i].flags2&cmbflag_trp4) && trapLOS4WayID==-1)
            trapLOS4WayID=i;
        if((guysbuf[i].flags2&cmbflag_trplr) && trapConstantHorizontalID==-1)
            trapConstantHorizontalID=i;
        if((guysbuf[i].flags2&cmbflag_trpud) && trapConstantVerticalID==-1)
            trapConstantVerticalID=i;
        
        if((guysbuf[i].flags2&eneflag_trap) && cornerTrapID==-1)
            cornerTrapID=i;
        if((guysbuf[i].flags2&eneflag_trp2) && centerTrapID==-1)
            centerTrapID=i;
        
        if((guysbuf[i].flags2&eneflag_rock) && rockID==-1)
            rockID=i;
        if((guysbuf[i].flags2&eneflag_zora) && zoraID==-1)
            zoraID=i;
        
        if((guysbuf[i].flags2 & eneflag_fire) && statueID==-1)
            statueID=i;
    }
}

// (a 3.0 scrolling region: the screen of the enemy that summons, when it isn't the current one)
static mapscr *q30_layer_scr = NULL;

struct Q30LayerScr
{
    Q30LayerScr(long uid) { int ox, oy; q30_layer_scr = q30_region_sprite_home(uid, &ox, &oy); }
    ~Q30LayerScr() { q30_layer_scr = NULL; }
};

int random_layer_enemy()
{
    mapscr *tmpscr = q30_layer_scr ? q30_layer_scr : ::tmpscr;
    int cnt=count_layer_enemies();
    
    if(cnt==0)
    {
        return eNONE;
    }
    
    int ret=zc_game_rand()%cnt;
    cnt=0;
    
    for(int i=0; i<6; ++i)
    {
        if(tmpscr->layermap[i]!=0)
        {
            mapscr *layerscreen=&TheMaps[(tmpscr->layermap[i]-1)*MAPSCRS]+tmpscr->layerscreen[i];
            
            for(int j=0; j<10; ++j)
            {
                if(layerscreen->enemy[j]!=0)
                {
                    if(cnt==ret)
                    {
                        return layerscreen->enemy[j];
                    }
                    
                    ++cnt;
                }
            }
        }
    }
    
    return eNONE;
}

int count_layer_enemies()
{
    mapscr *tmpscr = q30_layer_scr ? q30_layer_scr : ::tmpscr;
    int cnt=0;
    
    for(int i=0; i<6; ++i)
    {
        if(tmpscr->layermap[i]!=0)
        {
            mapscr *layerscreen=&TheMaps[(tmpscr->layermap[i]-1)*MAPSCRS]+tmpscr->layerscreen[i];
            
            for(int j=0; j<10; ++j)
            {
                if(layerscreen->enemy[j]!=0)
                {
                    ++cnt;
                }
            }
        }
    }
    
    return cnt;
}

bool q30_active();

// 2.55/3.0: an enemy's living minions, those it summoned itself (upstream's summoner_children)
static int q30_minion_count(enemy *e)
{
    const long uid = e->getUID();
    int n = 0;

    for(int i = 0; i < guys.Count(); ++i)
        if(((enemy*)guys.spr(i))->q30_summoner == uid)
            ++n;

    return n;
}

// the "Kill Summoned Enemies" flag, as the summoner is gone for good (upstream's ondeath_cleanup)
static void q30_kill_minions(enemy *e)
{
    if(!q30_active() || !(e->flags2 & Q30_GUY2_KILL_MINIONS))
        return;

    const long uid = e->getUID();

    for(int i = 0; i < guys.Count(); ++i)
        if(((enemy*)guys.spr(i))->q30_summoner == uid)
            ((enemy*)guys.spr(i))->hp = -1000;
}

// Upstream's enemy::summon_enemy: count enemies (1 to count when random_count) where the summoner is,
// not counted for the screen's enemies and belonging to the summoner's screen. The limit is for the
// summoner's own minions, or under qr_OLD_SUMMONER_COUNTS (598) for all the enemies of that kind,
// looked at only before the first. The number made.
int q30_summon_enemy(enemy *e, int id, int count, int limit, bool random_count)
{
    if(count <= 0)
        return 0;

    const bool old_counts = q30_version_rule(598);
    int existing = 0, ret = 0;

    if(old_counts)
    {
        for(int i = 0; i < guys.Count(); ++i)
            if(((enemy*)guys.spr(i))->id == id)
                ++existing;
    }
    else
        existing = q30_minion_count(e);

    if(limit > 0 && existing >= limit)
        return 0;

    const int n = random_count ? (zc_game_rand() % count) + 1 : count;
    const int home = q30_region_sprite_screen(e->getUID());

    for(int i = 0; i < n; ++i)
    {
        if(addenemy(int(e->x), int(e->y), id, -10))
        {
            enemy *m = (enemy*)guys.spr(guys.Count()-1);
            m->count_enemy = false;
            m->q30_summoner = e->getUID();

            if(home >= 0)
                q30_region_sprite_set_screen(m->getUID(), home);

            ++existing;
            ++ret;
        }

        if(!old_counts && existing >= limit)
            break;
    }

    return ret;
}

// the enemy editor's "Use FakeZ instead of Real Z" (upstream's move_use_fake_z): its flying and jumping
static bool q30_uses_fakez(enemy *e)
{
    return q30_active() && (q30_npc_moveflags(e) & 0x400);
}

// Upstream's enemy::summon_layered_enemies, the same with enemies from the layers of the summoner's
// own screen, about the screen (the old rule counts every enemy)
int q30_summon_layered_enemies(enemy *e, int count, int limit, bool random_count)
{
    if(count <= 0)
        return 0;

    Q30LayerScr own_screen(e->getUID());

    if(count_layer_enemies() == 0)
        return 0;

    const bool old_counts = q30_version_rule(598);
    int existing = old_counts ? guys.Count() : q30_minion_count(e), ret = 0;

    if(limit > 0 && existing >= limit)
        return 0;

    const int n = random_count ? (zc_game_rand() % count) + 1 : count;

    for(int i = 0; i < n; ++i)
    {
        int id2 = vbound(random_layer_enemy(), eSTART, eMAXGUYS-1);

        for(int k = 0; k < 20; ++k)
        {
            // (a 3.0 scrolling region: upstream places them on its top-left screen)
            int x2 = 16*((zc_game_rand()%12)+2) - q30_region_offset_x();
            int y2 = 16*((zc_game_rand()%7)+2) - q30_region_offset_y();

            if((!e->m_walkflag(x2,y2,0)) && ((abs(x2-Link.getX())>=32) || (abs(y2-Link.getY())>=32)))
            {
                if(addenemy(x2,y2,get_bit(quest_rules,qr_ENEMIESZAXIS) ? 64 : 0,id2,-10))
                {
                    enemy *m = (enemy*)guys.spr(guys.Count()-1);
                    m->count_enemy = false;
                    m->q30_summoner = e->getUID();

                    if(get_bit(quest_rules,qr_ENEMIESZAXIS) && q30_uses_fakez(m))
                    {
                        m->fakez = 640000;
                        m->z = 0;
                    }

                    ++existing;
                    ++ret;
                }
                break;
            }
        }

        if(!old_counts && existing >= limit)
            break;
    }

    return ret;
}
int q30_npc_knockback(sprite *e, bool *no_slide);   // q30_scripts_engine.h: 2.55/3.0, as a script left it
extern dword q255_compat_rule_version;      // q255_core.cpp
extern int q30_game_frame_base;             // zelda.cpp (upstream's global_frame = frame - this during the frame)
// a flashing enemy's cset: 2.55/3.0 from upstream's global frame counter
static int q30_flash_frame() { return q30_active() ? frame - q30_game_frame_base : frame; }
const Q30GuyData *q30_guy_data(int guy);     // q30_scripts_data.h: what the 2.55/3.0 reader kept, or NULL
extern int q255_guys_version;                // q255_guys.cpp: the GUY section's version

// 2.55/3.0: an enemy fires with the enemy editor's sound (upstream's firesfx, or firesfx_secondary for
// the 'Fire Octo' death shot), which the reader sets for older data as upstream's does, or what a script
// gave this one (npc->FireSFX, or a new npc->Weapon's); 2.53's for the weapon otherwise
int q30_npc_firesfx(sprite *e, bool secondary);     // q30_scripts_live.h

static int fire_sfx(enemy *e, int w, bool secondary = false)
{
    if(q30_active() && q30_guy_data(e->id & 0xFFF))
        return q30_npc_firesfx(e, secondary);

    return wpnsfx(w);
}

static int fire_sfx_or(enemy *e, int dflt)     // (the same, for the sounds 2.53 doesn't take from the weapon)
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
static void q30_shot_fakez(const sprite *e)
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
static int g_q30_ask = 0;

struct Q30Ask
{
    const int was;
    Q30Ask(dword mf, bool kb) : was(g_q30_ask) { g_q30_ask = ((mf & 0x1000) ? 1 : 0) | (((mf & 0x70) || (kb && (mf & 0x08))) ? 2 : 0); }
    ~Q30Ask() { g_q30_ask = was; }
};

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

bool m_walkflag(int dx,int dy,int special, int x=-1000, int y=-1000)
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
static bool q30_flyerblocked(dword mf, int dx, int dy, int special, bool kb)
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
static bool g_q30_kb = false;

struct Q30KnockbackMove
{
    Q30KnockbackMove() { g_q30_kb = true; }
    ~Q30KnockbackMove() { g_q30_kb = false; }
};

static bool q30_pit4(int dx, int dy)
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

// Falling rocks and boulders in a 3.0 scrolling region (upstream's eRock / eBoulder): they rain in
// the column of the screen they came from, from the top of the viewport to its bottom. Anywhere
// else: 0, 0 and 176, as ever.
// A position snapped to the 16 (8) pixel grid: 2.53 masks it into the screen (& 0xF0); in a 3.0
// scrolling region positions run past 255 and below 0 on the other screens, and it is rounded down
// where it is (upstream's TRUNCATE_TILE).
static inline int q30_tile16(int v) { return q30_region_on() ? (v & ~15) : (v & 0xF0); }
static inline int q30_tile8(int v) { return q30_region_on() ? (v & ~7) : (v & 0xF8); }
#define q30_rock_x() q30_region_rock_x(getUID())

// A 3.0 scrolling region: a place an enemy picked on "the screen" (0-255, 0-175) is on its own
// screen (upstream's translate_screen_coordinates_to_world(screen_spawned, x, y)).
static bool q30_home_place(enemy *e)
{
    int hox, hoy;
    q30_region_sprite_home(e->getUID(), &hox, &hoy);
    e->x += hox;
    e->y += hoy;
    return true;
}
#define q30_rock_top() q30_region_rock_top()
#define q30_rock_bottom() q30_region_rock_bottom()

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

static bool q30_out_of_hp(enemy *e)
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
        sprite::move(dx, dy);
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


// Hit the shield(s)?
// Apparently, this function is only used for hookshots...
bool enemy::hitshield(int wpnx, int wpny, int xdir)
{
    if(!(family==eeWALK || family==eeFIRE || family==eeOTHER))
        return false;
        
    bool ret = false;
    
    // TODO: There must be some bitwise operations that can simplify this...
    if(wpny > y) ret = ((flags&inv_front && xdir==down) || (flags&inv_back && xdir==up) || (flags&inv_left && xdir==left) || (flags&inv_right && xdir==right));
    else if(wpny < y) ret = ((flags&inv_front && xdir==up) || (flags&inv_back && xdir==down) || (flags&inv_left && xdir==right) || (flags&inv_right && xdir==left));
    
    // (2.55/3.0: with the hookshot to its left or right, upstream has the side shields the other way round)
    if(q30_active() && wpnx != x)
    {
        const bool l = wpnx < x;
        ret = ret || ((flags&inv_front && xdir==(l ? left : right)) || (flags&inv_back && xdir==(l ? right : left))
                      || (flags&inv_left && xdir==(l ? down : up)) || (flags&inv_right && xdir==(l ? up : down)));
    }
    else if(wpnx < x) ret = ret || ((flags&inv_front && xdir==left) || (flags&inv_back && xdir==right) || (flags&inv_left && xdir==up) || (flags&inv_right && xdir==down));
    else if(wpnx > x) ret = ret || ((flags&inv_front && xdir==right) || (flags&inv_back && xdir==left) || (flags&inv_left && xdir==down) || (flags&inv_right && xdir==up));
    
    return ret;
}

// 2.55/3.0: upstream's conv_edef_unblockable: a weapon's flags for enemies that would block it
// (Q30_UNB_BLOCK) or ignore it (Q30_UNB_IGNR) make those outcomes normal damage, or a plain stun
static int q30_unblocked(int outcome, int unblockable)
{
    switch(outcome)
    {
    case edIGNORE: case edIGNOREL1:
        return (unblockable & Q30_UNB_IGNR) ? int(edNORMAL) : outcome;

    case edSTUNORIGNORE:
        return (unblockable & Q30_UNB_IGNR) ? int(edSTUNONLY) : outcome;

    case edSTUNORCHINK:
        return (unblockable & Q30_UNB_BLOCK) ? int(edSTUNONLY) : outcome;

    case edCHINK: case edCHINKL1: case edCHINKL2: case edCHINKL4: case edCHINKL6: case edCHINKL8:
    case 15:                                        // edCHINKL10
    case 28: case 29: case 30: case 31:             // edLEVELCHINK2-5
        return (unblockable & Q30_UNB_BLOCK) ? int(edNORMAL) : outcome;
    }

    return outcome;
}

// Check defenses without actually acting on them.
bool enemy::candamage(int power, int edef, int unblockable)
{
    const int def = defense[edef];

    // (2.55/3.0: a weapon the defence can't block or ignore gets through; unblockable is 0 for 2.53)
    if(def != edSTUNONLY && q30_unblocked(def, unblockable) != def)
        return true;

    switch(def)
    {
    case edSTUNORCHINK:
    case edSTUNORIGNORE:
    case edSTUNONLY:
    case edCHINK:
    case edIGNORE:
        return false;
        
    case edIGNOREL1:
    case edCHINKL1:
        return power >= 1*zc_hero_dmgmult();
        
    case edCHINKL2:
        return power >= 2*zc_hero_dmgmult();
        
    case edCHINKL4:
        return power >= 4*zc_hero_dmgmult();
        
    case edCHINKL6:
        return power >= 6*zc_hero_dmgmult();
        
    case edCHINKL8:
        return power >= 8*zc_hero_dmgmult();
    }
    
    return true;
}

void q30_enemy_explode(sprite *s, int type);         // q30_scripts_live.h: upstream's sprite::explode
void q30_transform_copy_state(long from, long to);   // q30_scripts_live.h: Rotation and Scale

// 2.55/3.0 quests: upstream's 'Transform' defense (enemy::defendNew, edREPLACE, as of 5b68b5dc6, with
// 01000a268 and the Nov 23 fixes). The enemy turns into attribute 16's enemy (0: the next one), which
// is stunned and flashes for attribute 17's frames (0: 90), and shows attribute 15's effect: a sprite
// (1-255) as big as the enemy, an explosion (-1 to -3), a bomb or super bomb blast for show (-5, -4) or
// one with the enemy's weapon damage (-7, -6). It drops nothing, and the screen's enemy count keeps it.
// A segment or head of the new enemy that can't be made cancels it.
int enemy::q30_transform(int *power)
{
    sclk = 0;
    int new_id = q30_dmisc[0] > 0 ? (int)q30_dmisc[0] : id + 1;

    if(new_id < 0 || new_id >= MAXGUYS)
        new_id = id;

    const int delay_timer = q30_dmisc[1] > 0 ? (int)q30_dmisc[1] : 90;
    int effect_type = (int)dmisc15;
    const int fam = guysbuf[new_id & 0xFFF].family;

    if(fam == eeGLEEOK)
        *power = 0;

    // upstream makes the classes addenemy makes, but nothing for a "None" enemy
    const int first = guys.Count();
    const int made = fam == eeNONE ? 0 : addenemy(int(x), int(y), new_id, clk);

    switch(fam)
    {
    case eeMOLD: case eeLANM: case eeMANHAN: case eeGLEEOK: case eePATRA:
        if(!made)
            return 0;
    }

    if(made)
    {
        enemy *e = (enemy *)guys.spr(first);

        switch(fam)
        {
        case eeGLEEOK:      // (it places itself)
            break;

        case eeWALK: case eeLEV: case eeTEK: case eePEAHAT: case eeZORA: case eeGHINI: case eeKEESE:
        case eeWIZZ: case eePROJECTILE: case eeWALLM: case eeGUY:
            // (made where the old enemy is, which upstream passes on unrounded)
            if(e->x == fix(int(x)))
                e->x = x;

            if(e->y == fix(int(y)))
                e->y = y;

            break;

        default:            // (upstream puts these where the old enemy is after making them)
            e->x = x;
            e->y = y;
        }
    }

    // the new enemy takes over: a Gleeok's heads come after its body, which is the one (01000a268)
    enemy *spawned = NULL;

    if(fam == eeGLEEOK)
    {
        spawned = (enemy *)guys.spr(first);

        for(int i = first; i < guys.Count(); ++i)
            ((enemy *)guys.spr(i))->hclk = delay_timer;
    }
    else if(guys.Count() > 0)
        spawned = (enemy *)guys.spr(guys.Count() - 1);

    if(spawned)
    {
        spawned->count_enemy = true;
        spawned->stunclk = delay_timer;
        spawned->dir = dir;
        q30_transform_copy_state(getUID(), spawned->getUID());
        spawned->angular = angular;
        spawned->angle = angle;
        spawned->itemguy = itemguy;
        spawned->leader = leader;
        spawned->hclk = delay_timer;
        spawned->script_spawned = script_spawned;
        spawned->sclk = 0;
    }

    item_set = 0;   // no drop
    const int fz = q30_fz_px();

    switch(effect_type)
    {
    case -7:
        Lwpns.add(new weapon(x, y - fz, z, wBomb, 0, wdp, 0, -1, getUID(), false));
        break;

    case -6:
        Lwpns.add(new weapon(x, y - fz, z, wSBomb, 0, wdp, 0, -1, getUID(), false));
        break;

    // a blast for show: no power and no item, and not from this enemy (594382d59)
    case -5:
        Lwpns.add(new weapon(x, y - fz, z, wBomb, 0, 0, 0, -1, Link.getUID(), true));
        break;

    case -4:
        Lwpns.add(new weapon(x, y - fz, z, wSBomb, 0, 0, 0, -1, Link.getUID(), true));
        break;

    case -3:
        q30_enemy_explode(this, 1);
        break;

    case -2:
        q30_enemy_explode(this, 2);
        break;

    case -1:
        q30_enemy_explode(this, 0);
        break;

    case 0:
        break;

    default:
    {
        // upstream's dummy weapon: a sparkle of that sprite as big as the enemy (89ac95143), with no
        // hitbox and nothing left unset (e8ffee53a)
        if(effect_type > 255)
            effect_type = 0;

        weapon *w = new weapon(x, y - fz, z, wSSparkle, effect_type, 0, 0, -1, Link.getUID(), true);

        if(!effect_type)
            w->LOADGFX(0);

        w->type = 0;
        w->txsz = txsz > 0 ? txsz : 1;
        w->tysz = tysz > 0 ? tysz : 1;
        w->hyofs = -32768;
        w->ignoreLink = true;
        Lwpns.add(w);
        break;
    }
    }

    yofs = -32768;

    if(fam == eeGLEEOK)
    {
        // (a Gleeok head also takes its Gleeok with it, upstream's parentCore)
        hp = -999;

        if(family == eeGLEEOK && (id & 0xF000))
        {
            sprite *core = ((esGleeok *)this)->parent;

            for(int i = 0; i < guys.Count(); ++i)
            {
                if(guys.spr(i) == core)
                {
                    ((enemy *)core)->hp = -999;
                    break;
                }
            }
        }
    }
    else
        hp = -1000;

    if(currscr < 128)
    {
        const int from = q30_region_sprite_screen(getUID());
        ++game->guys[(currmap<<7)+(from >= 0 ? from : currscr)];
    }

    return 1;
}

// addenemy for enemies another one makes: they belong to its screen (upstream's screen_spawned)
static void q30_add_from(enemy *e, int x, int y, int id, int clk)
{
    const int first = guys.Count(), home = q30_region_sprite_screen(e->getUID());
    addenemy(x, y, id, clk);

    for(int i = first; home >= 0 && i < guys.Count(); ++i)
        q30_region_sprite_set_screen(guys.spr(i)->getUID(), home);
}

// 2.55/3.0: the outcome of a defence as upstream looks it up: edef is a slot by upstream's numbers
// (0-17 are 2.53's, 19 Quake, 20-29 Custom Weapon 1-10, 30-40 Ice to Reflected Fire 2), or, when
// negative, an outcome itself (a weapon's default defence, or a script's in ENEMY_HIT1)
int enemy::q30_outcome(int edef)
{
    if(edef < 0)
        return -edef;

    return edef <= edefSCRIPT ? int(defense[edef]) : q30_npc_slot_defense(getUID(), id & 0xFFF, edef);
}

// 2.55/3.0: upstream's resolveEnemyDefence: the slot of the weapon (or the one it imitates), the
// weapon's own default defence where the enemy has none in it; a weapon without either meets slot 0
int enemy::q30_weapon_edef(weapon *w)
{
    const int imitated = q30_weapon_imitates(w), usedef = q30_weapon_usedefense(w);
    int slot = q30_weapon_defense_slot(imitated ? imitated : w->id);

    if(slot == edefHOOKSHOT && q30_weapon_is_switchhook(w))
        slot = 36;      // edefSwitchHook

    if(usedef > 0 && (slot < 0 || q30_outcome(slot) == edNORMAL))
        return -usedef;

    return slot < 0 ? 0 : slot;
}

// 2.55/3.0's rules against stunning a stunned enemy again (or hitting it with no damage): 0 ignored
// (qr_NO_STUNLOCK_IGNORE, 458), 1 blocked with a clink (qr_NO_STUNLOCK_BLOCK, 209), -1 neither
static int q30_no_stunlock(enemy *e)
{
    if(!e->stunclk)
        return -1;

    if(q30_quest_rule(458))
        return 0;

    if(!q30_quest_rule(209))
        return -1;

    sfx(WAV_CHINK,pan(int(e->x)));
    return 1;
}

bool q30_region_trigger_secrets(int scr);       // q30_regions.cpp

// 2.55/3.0: upstream's enemy::defendNew, with every outcome it has. Returns as defend().
int enemy::q30_defend(int wpnId, int *power, int edef, int unblockable)
{
    const int outcome = q30_unblocked(q30_outcome(edef), unblockable);

    if(shieldCanBlock && !(unblockable & Q30_UNB_SHLD))
    {
        if(outcome == edIGNORE || ((outcome == edIGNOREL1 || outcome == edSTUNORIGNORE) && *power <= 0))
            return 0;

        sfx(WAV_CHINK,pan(int(x)));
        return 1;
    }

    switch(outcome)
    {
    case edNORMAL:
        if(edef != 36 && *power == 0)       // (edefSwitchHook)
        {
            const int r = q30_no_stunlock(this);

            if(r >= 0)
                return r;
        }

        return -1;

    case edSTUNORCHINK:
    case edSTUNORIGNORE:
        if(*power <= 0)
        {
            if(outcome == edSTUNORIGNORE)
                return 0;

            sfx(WAV_CHINK,pan(int(x)));
            return 1;
        }

        //fallthrough
    case edSTUNONLY:
    {
        // (the stun-only outcome looks at the weapon before the rules, the others after)
        const bool chain = (wpnId==wFire || wpnId==wBomb || wpnId==wSBomb || wpnId==wHookshot || wpnId==wSword) && stunclk>=159;

        if(outcome == edSTUNONLY && chain)
            return 1;

        const int r = q30_no_stunlock(this);

        if(r >= 0)
            return r;

        if(chain)
            return 1;

        stunclk=160;
        sfx(WAV_EHIT,pan(int(x)));
        return 1;
    }

    case edCHINKL1: case edCHINKL2: case edCHINKL4: case edCHINKL6: case edCHINKL8:
    case 15:            // edCHINKL10
    case edCHINK:
    {
        // (as in 2.53, each level goes on to the next ones: only the lowest counts)
        const int level = outcome == edCHINKL1 ? 1 : outcome == edCHINKL2 ? 2 : outcome == edCHINKL4 ? 4
                          : outcome == edCHINKL6 ? 6 : outcome == edCHINKL8 ? 8 : 10;

        if(outcome != edCHINK && *power >= level*zc_hero_dmgmult())
            return -1;

        sfx(WAV_CHINK,pan(int(x)));
        return 1;
    }

    case edIGNOREL1:
        return *power > 0 ? -1 : 0;

    case edIGNORE:
        return 0;

    case ed1HKO:
        *power = hp;
        return -2;

    case edQUARTDAMAGE:
        *power = zc_max(1,*power/2);

        //fallthrough
    case edHALFDAMAGE:
        *power = zc_max(1,*power/2);
        return -1;

    case 16: case 17: case 18:      // ed2x, ed3x, ed4x
        *power = zc_max(1, *power*(outcome - 14));
        return -1;

    case 19:            // edHEAL: the hit gives HP (takehit subtracts the power)
        *power = zc_min(0, -*power);
        return -1;

    case 20:            // edTRIGGERSECRETS: its screen's secrets, and the damage
    {
        const int home = q30_region_sprite_screen(getUID());

        if(home < 0 || home == currscr)
            hidden_entrance(0, true, false, -4);
        else
            q30_region_trigger_secrets(home);

        return -1;
    }

    case 26:            // edSPLIT: attribute 4's number of attribute 3's enemies take its place; no item
        for(int q = 0; q < dmisc4; ++q)
            q30_add_from(this, int(x), int(y), dmisc3+0x1000, -15);

        item_set = 0;
        hp = -1000;
        return -1;

    // 'Transform' (edREPLACE)
    case 27:
        return q30_transform(power);

    // 'Explode' (edEXPLODESMALL 33, edEXPLODELARGE 34, edEXPLODEHARMLESS 41): the enemy dies in a bomb
    // (33) or super bomb (34, 41) blast of attribute 4's power, which stays where it is (462b08918) and
    // goes off with the bomb sound (5b96cb2ad); the harmless one starts with no hit box. Only the super
    // bomb one can drop an item.
    case 33: case 34: case 41:
    {
        weapon *ew = new weapon(x, y - q30_fz_px(), z, outcome == 33 ? ewBomb : ewSBomb, 0, dmisc4, dir, -1, getUID(), false);
        Ewpns.add(ew);

        if(outcome == 41)
            ew->hyofs = -32768;

        if(outcome != 34)
            item_set = 0;

        hp = -1000;
        return -1;
    }

    case 46:            // edSUMMON: up to attribute 4 of attribute 3's enemies about the screen, and the damage
    {
        const int r = zc_game_rand(), n = (dmisc4 ? int(r % dmisc4) : 0) + 1;

        for(int q = 0; q < n; ++q)
        {
            const int x2 = 16*((zc_game_rand()%12)+2);
            const int y2 = 16*((zc_game_rand()%7)+2);
            q30_add_from(this, x2, y2, dmisc3+0x1000, -15);
        }

        sfx(get_bit(quest_rules,qr_MORESOUNDS) ? WAV_ZN1SUMMON : WAV_FIRE,pan(int(x)));
        return -1;
    }

    case 51:            // edSWITCH
        return q30_switch_with_enemy(this) ? 1 : 0;
    }

    return -1;          // (the outcomes upstream has names for and does nothing with, Freeze among them)
}

// Do we do damage?
// 0: takehit returns 0
// 1: takehit returns 1
// -1: do damage
int enemy::defend(int wpnId, int *power, int edef, int unblockable)
{
    if(q30_active())
        return q30_defend(wpnId, power, edef, unblockable);

    if(shieldCanBlock)
    {
        switch(defense[edef])
        {
        case edIGNORE:
            return 0;
        case edIGNOREL1:
        case edSTUNORIGNORE:
            if(*power <= 0)
                return 0;
        }
        
        sfx(WAV_CHINK,pan(int(x)));
        return 1;
    }
    
    switch(defense[edef])
    {
    case edSTUNORCHINK:
        if(*power <= 0)
        {
            sfx(WAV_CHINK,pan(int(x)));
            return 1;
        }
        
    case edSTUNORIGNORE:
        if(*power <= 0)
            return 0;
            
    case edSTUNONLY:
        if((wpnId==wFire || wpnId==wBomb || wpnId==wSBomb || wpnId==wHookshot || wpnId==wSword) && stunclk>=159)
            return 1;
            
        stunclk=160;
        sfx(WAV_EHIT,pan(int(x)));
        return 1;
        
    case edCHINKL1:
        if(*power >= 1*zc_hero_dmgmult()) break;
        
    case edCHINKL2:
        if(*power >= 2*zc_hero_dmgmult()) break;
        
    case edCHINKL4:
        if(*power >= 4*zc_hero_dmgmult()) break;
        
    case edCHINKL6:
        if(*power >= 6*zc_hero_dmgmult()) break;
        
    case edCHINKL8:
        if(*power >= 8*zc_hero_dmgmult()) break;
        
    case edCHINK:
        sfx(WAV_CHINK,pan(int(x)));
        return 1;
        
    case edIGNOREL1:
        if(*power > 0)  break;
        
    case edIGNORE:
        return 0;
        
    case ed1HKO:
        *power = hp;
        return -2;
        
    case edQUARTDAMAGE:
        *power = zc_max(1,*power/2);
        
        //fallthrough
    case edHALFDAMAGE:
        *power = zc_max(1,*power/2);
        break;
    }
    
    return -1;
}

// Defend against a particular item class.
int enemy::defenditemclass(int wpnId, int *power)
{
    int def=-1;
    
    switch(wpnId)
    {
        // These first 2 are only used by Gohma... enemy::takehit() has complicated stun-calculation code for these.
    case wBrang:
        def = defend(wpnId, power, edefBRANG);
        break;
        
    case wHookshot:
        def = defend(wpnId, power, edefHOOKSHOT);
        break;
        
        // Anyway...
    case wBomb:
        def = defend(wpnId, power, edefBOMB);
        break;
        
    case wSBomb:
        def = defend(wpnId, power, edefSBOMB);
        break;
        
    case wArrow:
        def = defend(wpnId, power, edefARROW);
        break;
        
    case wFire:
        def = defend(wpnId, power, edefFIRE);
        break;
        
    case wWand:
        def = defend(wpnId, power, edefWAND);
        break;
        
    case wMagic:
        def = defend(wpnId, power, edefMAGIC);
        break;
        
    case wHammer:
        def = defend(wpnId, power, edefHAMMER);
        break;
        
    case wSword:
        def = defend(wpnId, power, edefSWORD);
        break;
        
    case wBeam:
        def = defend(wpnId, power, edefBEAM);
        break;
        
    case wRefBeam:
        def = defend(wpnId, power, edefREFBEAM);
        break;
        
    case wRefMagic:
        def = defend(wpnId, power, edefREFMAGIC);
        break;
        
    case wRefFireball:
        def = defend(wpnId, power, edefREFBALL);
        break;
        
    case wRefRock:
        def = defend(wpnId, power, edefREFROCK);
        break;
        
    case wStomp:
        def = defend(wpnId, power, edefSTOMP);
        break;
        
    case wCByrna:
        def = defend(wpnId, power, edefBYRNA);
        break;
        
    default:
        if(wpnId>=wScript1 && wpnId<=wScript10)
        {
            def = defend(wpnId, power, edefSCRIPT);
        }
        
        break;
    }
    
    return def;
}

// 2.55/3.0 quests (upstream enemy::defendNewInt): ENEMY_HIT1 comes before the defence, and its
// script may change the damage, the defence, the unblockable flags, the weapon type or cancel the hit;
// ENEMY_HIT2 comes after a defence that lets damage through, and may change the damage or cancel it.
// Game->EventData: damage, defence (a slot 0-40, or minus an outcome), unblockable, weapon type,
// nullify, the enemy, the weapon.
int enemy::q30_defend_events(int wpnId, int *power, int edef, weapon *w)
{
    int unblockable = q30_weapon_unblockable(w);

    if(!q30_generic_listening(Z30EV_ENEMY_HIT1) && !q30_generic_listening(Z30EV_ENEMY_HIT2))
        return defend(wpnId, power, edef, unblockable);

    const long uid = getUID(), wuid = w ? w->getUID() : 0;
    long ev[7] = { *power * 10000L, edef * 10000L, unblockable * 10000L, wpnId * 10000L, 0, uid, wuid };
    q30_throw_generic_event(Z30EV_ENEMY_HIT1, ev, 7);
    *power = int(ev[0] / 10000);
    edef = int(ev[1] / 10000);
    unblockable = int(ev[2] / 10000) & 0xFF;
    wpnId = int(ev[3] / 10000);

    if(ev[4] || edef > 40)      // (upstream: a slot past the last one, edefLAST255, cancels it too)
        return 0;

    const int ret = defend(wpnId, power, edef, unblockable);

    if(ret < 0)
    {
        long ev2[7] = { *power * 10000L, edef * 10000L, unblockable * 10000L, wpnId * 10000L, 0, uid, wuid };
        q30_throw_generic_event(Z30EV_ENEMY_HIT2, ev2, 7);
        *power = int(ev2[0] / 10000);

        if(ev2[4])
            return 0;
    }

    return ret;
}

// take damage or ignore it
// -1: damage (if any) dealt
// 1: blocked
// 0: weapon passes through unhindered
int enemy::takehit(weapon *w)
{
    int wpnId = w->id;

    // 2.55/3.0: a weapon imitating another (upstream's useweapon) hits as that one
    if(const int imitated = q30_weapon_imitates(w))
        wpnId = imitated;

    const int q30_wid = wpnId;                          // (the type its defence goes by)
    const int unblockable = q30_weapon_unblockable(w);  // (0 for 2.53 quests)
    int power = w->power;
    int wpnx = w->x;
    int wpny = w->y;
    int enemyHitWeapon = w->parentitem;
    int wpnDir;
    
    // If it's a boomerang that just bounced, use the opposite direction;
    // otherwise, it might bypass a shield. This probably won't handle
    // every case correctly, but it's better than having shields simply
    // not work against boomerangs.
    if(w->id==wBrang && w->misc==1 && w->clk2>=256 && w->clk2<264)
        // (2.55/3.0: a script can give a weapon any direction; one that isn't a direction has no
        // opposite, as upstream 2.55.18, where this read past the table. 2.53 quests: as before.)
        wpnDir = (q30_active() && (w->dir < 0 || w->dir > 7)) ? -1 : oppositeDir[w->dir];
    else
        wpnDir = w->dir;
        
    if(dying || clk<0 || hclk>0 || superman)
    {
        return 0;
    }
    
    int ret = -1;
    
    // This obscure quest rule...
    if(get_bit(quest_rules,qr_BOMBDARKNUTFIX) && (wpnId==wBomb || wpnId==wSBomb))
    {
        double ddir=zc_atan2(double(wpny-y),double(x-wpnx));
        wpnDir=zc_game_rand()&3;
        
        if((ddir<=(((-1)*PI)/4))&&(ddir>(((-3)*PI)/4)))
        {
            wpnDir=down;
        }
        else if((ddir<=(((1)*PI)/4))&&(ddir>(((-1)*PI)/4)))
        {
            wpnDir=right;
        }
        else if((ddir<=(((3)*PI)/4))&&(ddir>(((1)*PI)/4)))
        {
            wpnDir=up;
        }
        else
        {
            wpnDir=left;
        }
    }
    
    int xdir = dir;
    shieldCanBlock=false;
    
    //if (family==eeFLOAT && flags&(inv_front|inv_back_inv_left|inv_right)) xdir=down;
    // (2.55/3.0: a weapon with the flag for it passes enemy shields, and an enemy facing left or right has
    // its left and right shields the other way round, upstream's xdir^(xdir&2?right:left))
    const int q30_turned = (q30_active() && (xdir&2)) ? 1 : 0;

    if(!(unblockable & Q30_UNB_SHLD) && ((wpnId==wHookshot && hitshield(wpnx, wpny, xdir))
            || ((flags&inv_front && wpnDir==(xdir^down)) || (flags&inv_back && wpnDir==(xdir^up)) || (flags&inv_left && wpnDir==(xdir^left^q30_turned)) || (flags&inv_right && wpnDir==(xdir^right^q30_turned))))
      )
        // The hammer should already be dealt with by subclasses (Walker etc.)
    {
        switch(wpnId)
        {
            // Weapons which shields protect against
        case wSword:
        case wWand:
            if(Link.getCharging()>0)
                Link.setAttackClk(Link.getAttackClk()+1); //Cancel charging
                
            //fallthrough
        case wHookshot:
        case wHSHandle:
        case wBrang:
            shieldCanBlock=true;
            break;
            
        case wBeam:
        case wRefBeam:
            // Mirror shielded enemies!
#if 0
            if(false /*flags2&guy_mirror*/ && !get_bit(quest_rules,qr_SWORDMIRROR))
            {
                if(wpnId>wEnemyWeapons)
                    return 0;
                    
                sfx(WAV_CHINK,pan(int(x)));
                return 1;
            }
            
#endif
            
            //fallthrough
        case wRefRock:
        case wRefFireball:
        case wMagic:
#if 0
            if(false /*flags2&guy_mirror*/ && (wpnId!=wRefRock || get_bit(quest_rules,qr_REFLECTROCKS)))
            {
                sfx(WAV_CHINK,pan(int(x)));
                return 3;
            }
            
#endif
            
            if(wpnId>wEnemyWeapons)
                return 0;
                
            //fallthrough
        default:
            // (2.55/3.0: fire sent back burns past an enemy's shield as Link's own does)
            shieldCanBlock=!q30_active() || (wpnId!=Q30W_REFFIRE && wpnId!=Q30W_REFFIRE2);
            break;
            
            // Bombs
        case wSBomb:
        case wBomb:
            // 2.55/3.0: qr_TRUEFIXEDBOMBSHIELD (234), and qr_BOMBSPIERCESHIELD (235)
            if(!q30_quest_rule(234))
                goto hitclock;

            if(!q30_quest_rule(235))
            {
                sfx(WAV_CHINK,pan(int(x)));
                return 0;
            }

            break;
            
            // Weapons which ignore shields
        case wWhistle:
        case wHammer:
            break;
            
            // Weapons which shouldn't be removed by shields
        case wLitBomb:
        case wLitSBomb:
        case wWind:
        case wPhantom:
        case wSSparkle:
        case wBait:
            return 0;
            
        case wFire:
#if 0
            if(false /*flags2&guy_mirror*/)
            {
                sfx(WAV_CHINK,pan(int(x)));
                return 1;
            }
            
#endif
            ;
        }
    }
    
    switch(wpnId)
    {
    case wWhistle:
        // 2.55/3.0: a whistle whose item has flag 2 hits with the item's attribute 5 as its power
        if(q30_active() && enemyHitWeapon > -1 && q30_item_flag(enemyHitWeapon, ITEM_FLAG2))
        {
            w->power = power = itemsbuf[enemyHitWeapon].misc5;
            goto fsparkle;
        }

        return 0;
        
    case wPhantom:
        return 0;
        
    case wLitBomb:
    case wLitSBomb:
    case wBait:
    case wWind:
    case wSSparkle:
        return 0;
        
    case wFSparkle:
    
        // Only take sparkle damage if the sparkle's parent item is not
        // defended against.
        if(enemyHitWeapon > -1)
        {
            int p = 0;
            int f = itemsbuf[enemyHitWeapon].family;
            
            switch(f)
            {
            case itype_arrow:
                if(!candamage(p, edefARROW, unblockable)) return 0;
                
                break;
                
            case itype_cbyrna:
                if(!candamage(p, edefBYRNA, unblockable)) return 0;
                
                break;
                
            case itype_brang:
                if(!candamage(p, edefBRANG, unblockable)) return 0;
                
                break;
                
            default:
                return 0;
            }
        }
        
        wpnId = wSword;
        power = zc_hero_dmgmult()>>1;
        goto fsparkle;
        break;
        
    case wBrang:
    {
        // (defend(), with newer quests' hit events and defences)
        int def = q30_defend_events(wpnId, &power, q30_active() ? q30_weapon_edef(w) : edefBRANG, w);
        
        if(def >= 0) return def;
        
        // Not hurt by 0-damage weapons
        if(!(flags & guy_bhit))
        {
            stunclk=160;

            // 2.55/3.0 without qr_BROKEN_0_DAMAGE_BRANG_HSHOT: the damage its defence left, not the item's
            if(!q30_version_rule(572))
            {
                if(!power)
                    break;

                hp -= power;
                goto hitclock;
            }
            
            if(enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].power : current_item_power(itype_brang))
            {
                hp -= (enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].power : current_item_power(itype_brang))*zc_hero_dmgmult();
                goto hitclock;
            }
            
            break;
        }
        
        if(!power)
            hp-=(enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].fam_type : current_item(itype_brang))*zc_hero_dmgmult();
        else
            hp-=power;
            
        goto hitclock;
    }
    
    case wHookshot:
    {
        int def = q30_defend_events(wpnId, &power, q30_active() ? q30_weapon_edef(w) : edefHOOKSHOT, w);
        
        if(def >= 0) return def;

        const bool q30_sw = q30_weapon_is_switchhook(w);    // (2.55/3.0: a switch hook doesn't stun)
        
        if(q30_sw || !(flags & guy_bhit))
        {
            if(!q30_sw)
                stunclk=160;

            if(!q30_version_rule(572))      // (as the boomerang's)
            {
                if(!power)
                    break;

                hp -= power;
                goto hitclock;
            }
            
            if(enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].power : current_item_power(itype_hookshot))
            {
                hp -= (enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].power : current_item_power(itype_hookshot))*zc_hero_dmgmult();
                goto hitclock;
            }
            
            break;
        }
        
        if(!power) hp-=(enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].fam_type : current_item(itype_hookshot))*zc_hero_dmgmult();
        else
            hp-=power;
            
        goto hitclock;
    }
    break;
    
    case wHSHandle:
    {
        if(q30_item_data(enemyHitWeapon>-1 ? enemyHitWeapon : current_item_id(itype_hookshot)).flags & ITEM_FLAG1)
            return 0;
            
        bool ignorehookshot = ((defense[edefHOOKSHOT] == edIGNORE) || ((defense[edefHOOKSHOT] == edIGNOREL1 || defense[edefHOOKSHOT] == edSTUNORIGNORE)
                               && (enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].power : current_item_power(itype_hookshot)) <= 0));
                               
        // Peahats, Darknuts, Aquamentuses, Pols Voices, Wizzrobes, Manhandlas
        if(!(family==eePEAHAT || family==eeAQUA || family==eeMANHAN || (family==eeWIZZ && !ignorehookshot)
                || (family==eeWALK && dmisc9==e9tPOLSVOICE) || (family==eeWALK && flags&(inv_back|inv_front|inv_left|inv_right))))
            return 0;
            
        power = zc_hero_dmgmult();
        //fallthrough
    }
    
fsparkle:

    default:
        // Work out the defenses! (newer quests: between the ENEMY_HIT generic script events)
    {
        int def = q30_active() ? q30_defend_events(q30_wid, &power, q30_weapon_edef(w), w) : defenditemclass(wpnId, &power);
        
        if(def >= 0)
            return def;
        else if(def == -2)
        {
            ret = 0;
        }
    }
    
    if(!power)
    {
        if(flags & guy_bhit)
            hp-=1;
        else
        {
            // Don't make a long chain of 'stun' hits
            if((wpnId==wFire || wpnId==wBomb || wpnId==wSBomb || wpnId==wSword) && stunclk>0)
                return 1;
                
            stunclk=160;
            break;
        }
    }
    else hp-=power;
    
hitclock:
    hclk=33;
    
    // Use w->dir instead of wpnDir to make sure boomerangs don't push enemies the wrong way
    if((dir&2)==(w->dir&2))
    {
        sclk=(w->dir<<8)+16;
    }
    }
    
    if(((wpnId==wBrang) || (get_bit(quest_rules,qr_NOFLASHDEATH))) && q30_out_of_hp(this))
    {
        fading=fade_blue_poof;
    }
    if ( quest_header_zelda_version >= 0x250 && quest_header_zelda_build > 31 ) //2.53 Gamma 2 and later
    {
	    if( hitsfx > 0 ) //user-set hit sound. 
	    {
		    if (!dying) //don't play the hit sound on death! -Z
			sfx(hitsfx, pan(int(x)));
	    }
	    else sfx(WAV_EHIT, pan(int(x))); //Don't play the hardcoded sound if the user sets a custom one. 
    }
    else //2.50.2 or earlier
    {
	sfx(WAV_EHIT, pan(int(x)));
	sfx(hitsfx, pan(int(x)));
    }
	    
        
    if(family==eeGUY)
        sfx(WAV_EDEAD, pan(int(x)));
        
    // Penetrating weapons
    if((wpnId==wArrow || wpnId==wBeam) && !cannotpenetrate())
    {
        int item=enemyHitWeapon;
        
        if(q30_active())
        {
            // 2.55/3.0: only by the flag of the arrow (1) or sword (3) that made it, or for all of them by
            // qr_ARROWS_ALWAYS_PENETRATE (214) or qr_SWORDBEAMS_ALWAYS_PENETRATE (215)
            const bool arrow = wpnId==wArrow;

            if((item>=0 && q30_item_family(item)==(arrow ? itype_arrow : itype_sword) && q30_item_flag(item, arrow ? ITEM_FLAG1 : ITEM_FLAG3))
                    || q30_quest_rule(arrow ? 214 : 215))
                return 0;
        }
        else if(wpnId==wArrow)
        {
            if(item<0)
                item=current_item_id(itype_arrow);
                
            if(item>=0 && (itemsbuf[item].flags&ITEM_FLAG1))
                return 0;
        }
        
        else
        {
            if(item<0)
                item=current_item_id(itype_sword);
                
            if(item>=0 && (itemsbuf[item].flags&ITEM_FLAG3))
                return 0;
        }
    }
    
    return ret;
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

// a fix as upstream's zfix value (1/10000ths)
static long q30_zf(fix f)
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
static bool q30_eflag5(int id)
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

static bool g_q30_turn_old = false;     // (upstream's canmove_old and newdir_8_old, a stuck Moldorm's: 2.53's own)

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

int wpnsfx(int wpn)
{
    switch(wpn)
    {
    case ewFireTrail:
    case ewFlame:
    case ewFlame2Trail:
    case ewFlame2:
        return WAV_FIRE;
        
    case ewWind:
    case ewMagic:
        return WAV_WAND;
        
    case ewIce:
        return WAV_ZN1ICE;
        
    case ewRock:
        if(get_bit(quest_rules,qr_MORESOUNDS)) return WAV_ZN1ROCK;
        
    case ewFireball2:
    case ewFireball:
        if(get_bit(quest_rules,qr_MORESOUNDS)) return WAV_ZN1FIREBALL;
    }
    
    return -1;
}

/********************************/
/*********  Guy Class  **********/
/********************************/

// good guys, fires, fairy, and other non-enemies
// based on enemy class b/c guys in dungeons act sort of like enemies
// also easier to manage all the guys this way
guy::guy(fix X,fix Y,int Id,int Clk,bool mg) : enemy(X,Y,Id,Clk)
{
    mainguy=mg;
    canfreeze=false;
    dir=down;
    yofs=playing_field_offset;
    hxofs=2;
    hzsz=8;
    hxsz=12;
    hysz=17;
    
    if(!superman && (!isdungeon() || id==gFAIRY || id==gFIRE || id==gZELDA))
    {
        superman = 1;
        hxofs=1000;
    }
}

bool guy::animate(int index)
{
    if(mainguy && clk==0 && misc==0)
    {
        if(!q30_region_setupscreen())   // (a 3.0 scrolling region: its top-left screen's room, as upstream)
            setupscreen();

        misc = 1;
    }
    
    if(mainguy && fadeclk==0)
        return true;
        
    hp=256;                                                   // good guys never die...
    
    if(hclk && !clk2)
    {
        // but if they get hit...
        ++clk2;                                                 // only do this once
        
        if(!get_bit(quest_rules,qr_NOGUYFIRES))
        {
            addenemy(BSZ?64:72,68,eSHOOTFBALL,0);
            addenemy(BSZ?176:168,68,eSHOOTFBALL,0);
        }
    }
    
    return enemy::animate(index);
}

void guy::draw(BITMAP *dest)
{
    update_enemy_frame();
    
    if(!mainguy || fadeclk<0 || fadeclk&1)
        enemy::draw(dest);
}

/*******************************/
/*********   Enemies   *********/
/*******************************/

eFire::eFire(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    clk4=0;
    shield= (flags&(inv_left | inv_right | inv_back |inv_front)) != 0;
    
    // Spawn type
    if(flags & guy_fadeflicker)
    {
        clk=0;
        superman = 1;
        fading=fade_flicker;

        if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
            count_enemy=false;

        dir=down;
        
        if(!canmove(down,(fix)8,spw_none))
            clk3=int(13.0/step);
    }
    else if(flags & guy_fadeinstant)
    {
        clk=0;
    }
}

bool eFire::animate(int index)
{
    if(fading)
    {
        if(++clk4 > 60)
        {
            clk4=0;
            superman=0;
            fading=0;
            
            if(flags2&cmbflag_armos && q30_hz()==0)
                removearmos(x,y);
                
            clk2=0;
            
            if(!canmove(down,(fix)8,spw_none))
            {
                dir=0;
                y.v&=0xF00000;
            }
            
            return Dead(index);
        }
        else if(flags2&cmbflag_armos && q30_hz()==0 && clk==0)
            removearmos(x,y);
    }
    
    return enemy::animate(index);
}

void eFire::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

int eFire::takehit(weapon *w)
{
    int wpnId = w->id;
    int wpnDir = w->dir;
    
    if(wpnId==wHammer && shield && (flags & guy_bkshield)
            && ((flags&inv_front && wpnDir==(dir^down)) || (flags&inv_back && wpnDir==(dir^up))
                || (flags&inv_left && wpnDir==(dir^left)) || (flags&inv_right && wpnDir==(dir^right))))
    {
        shield = false;
        flags &= ~(inv_left|inv_right|inv_back|inv_front);
        
        if(get_bit(quest_rules,qr_BRKNSHLDTILES))
            o_tile=s_tile;
    }
    
    int ret = enemy::takehit(w);
    return ret;
}

void eFire::break_shield()
{
    if(!shield)
        return;
        
    flags&=~(inv_front | inv_back | inv_left | inv_right);
    shield=false;
    
    if(get_bit(quest_rules,qr_BRKNSHLDTILES))
        o_tile=s_tile;
}

eOther::eOther(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    clk4=0;
    shield= (flags&(inv_left | inv_right | inv_back |inv_front)) != 0;
    
    // Spawn type
    if(flags & guy_fadeflicker)
    {
        clk=0;
        superman = 1;
        fading=fade_flicker;

        if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
            count_enemy=false;

        dir=down;
        
        if(!canmove(down,(fix)8,spw_none))
            clk3=int(13.0/step);
    }
    else if(flags & guy_fadeinstant)
    {
        clk=0;
    }
}

bool eOther::animate(int index)
{
    if(fading)
    {
        if(++clk4 > 60)
        {
            clk4=0;
            superman=0;
            fading=0;
            
            if(flags2&cmbflag_armos && q30_hz()==0)
                removearmos(x,y);
                
            clk2=0;
            
            if(!canmove(down,(fix)8,spw_none))
            {
                dir=0;
                y.v&=0xF00000;
            }
            
            return Dead(index);
        }
        else if(flags2&cmbflag_armos && q30_hz()==0 && clk==0)
            removearmos(x,y);
    }
    
    return enemy::animate(index);
}

void eOther::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

int eOther::takehit(weapon *w)
{
    int wpnId = w->id;
    int wpnDir = w->dir;
    
    if(wpnId==wHammer && shield && (flags & guy_bkshield)
            && ((flags&inv_front && wpnDir==(dir^down)) || (flags&inv_back && wpnDir==(dir^up))
                || (flags&inv_left && wpnDir==(dir^left)) || (flags&inv_right && wpnDir==(dir^right))))
    {
        shield = false;
        flags &= ~(inv_left|inv_right|inv_back|inv_front);
        
        if(get_bit(quest_rules,qr_BRKNSHLDTILES))
            o_tile=s_tile;
    }
    
    int ret = enemy::takehit(w);
    return ret;
}

void eOther::break_shield()
{
    if(!shield)
        return;
        
    flags&=~(inv_front | inv_back | inv_left | inv_right);
    shield=false;
    
    if(get_bit(quest_rules,qr_BRKNSHLDTILES))
        o_tile=s_tile;
}

void enemy::removearmos(int ax,int ay)
{
    if(did_armos)
    {
        return;
    }
    
    did_armos=true;

    if(q30_active() && q30_remove_armos(getUID()))
        return;

    ax&=0xF0;
    ay&=0xF0;
    int cd = (ax>>4)+ay;
    int f = MAPFLAG(ax,ay);
    int f2 = MAPCOMBOFLAG(ax,ay);
    
    if(combobuf[tmpscr->data[cd]].type!=cARMOS)
    {
        return;
    }
    
    tmpscr->data[cd] = tmpscr->undercombo;
    tmpscr->cset[cd] = tmpscr->undercset;
    tmpscr->sflag[cd] = 0;
    
    if(f == mfARMOS_SECRET || f2 == mfARMOS_SECRET)
    {
        tmpscr->data[cd] = tmpscr->secretcombo[sSTAIRS];
        tmpscr->cset[cd] = tmpscr->secretcset[sSTAIRS];
        tmpscr->sflag[cd]=tmpscr->secretflag[sSTAIRS];
        sfx(tmpscr->secretsfx);
    }
    
    if(f == mfARMOS_ITEM || f2 == mfARMOS_ITEM)
    {
        if(!getmapflag() || q30_below_returns())
        {
            additem(ax,ay,tmpscr->catchall, (ipONETIME2 + ipBIGRANGE) | ((tmpscr->flags3&fHOLDITEM) ? ipHOLDUP : 0) | q30_item_secret_flag());
            sfx(tmpscr->secretsfx);
        }
    }
    
    putcombo(scrollbuf,ax,ay,tmpscr->data[cd],tmpscr->cset[cd]);
}

eGhini::eGhini(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    fading=fade_flicker;

    if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
        count_enemy=false;

    dir=12;
    movestatus=1;
    step=0;
    clk=0;
    clk4=0;
}

bool eGhini::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(dmisc1)
    {
        if(misc)
        {
            if(clk4>160)
                misc=2;
                
            floater_walk((misc==1)?0:rate,hrate,dstep/100.0,dstep/1000.0,10,q30_active()?int(q30_dmisc[0]):120,q30_active()?int(q30_dmisc[1]):10);  // (2.55/3.0: attributes 16, 17)
            removearmos(x,y);
        }
        else if(clk4>=60)
        {
            misc=1;
            clk3=32;
            fading=0;

            if(!q30_active() || !q30_free_grave(getUID()))
                guygrid[(int(y)&0xF0)+(int(x)>>4)]=0;

            removearmos(x,y);
        }
    }
    
    clk4++;
    
    return enemy::animate(index);
}

void eGhini::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

void eGhini::kickbucket()
{
    hp=-1000;                                                 // don't call death_sfx()
}

eTektite::eTektite(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    old_y=y;
    dir=down;
    misc=1;
    clk=-15;
    
    if(!BSZ)
        clk*=zc_game_rand()%3+1;
        
    // avoid divide by 0 errors
    if(dmisc1 == 0)
        dmisc1 = 24;
        
    if(dmisc2 == 0)
        dmisc2 = 3;
        
    //nets+760;
}

bool eTektite::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(get_bit(quest_rules,qr_ENEMIESZAXIS))
    {
        y=floor_y;
    }
    
    if(clk>=0 && !stunclk && !q30_frozenclock && (!watch || misc==0))
    {
        switch(misc)
        {
        case 0:                                               // normal
            if(!(zc_game_rand()%dmisc1))
            {
                misc=1;
                clk2=32;
            }
            
            break;
            
        case 1:                                               // waiting to pounce
            if(--clk2<=0)
            {
                int r=zc_game_rand();
                misc=2;
                step=0-((dstep)/100.0);                           // initial speed
                clk3=(r&1)+2;                                       // left or right
                clk2start=clk2=(r&31)+10;                           // flight time
                
                if(y<32)  clk2+=2;                                  // make them come down from top of screen
                
                if(y>112) clk2-=2;                                  // make them go back up
                
                cstart=c = 9-((r&31)>>3);                           // time before gravity kicks in
            }
            
            break;
            
        case 2:                                                 // in flight
            move(step);
            
            if(step>0)                                            //going down
            {
                if(COMBOTYPE(x+8,y+16)==cNOJUMPZONE)
                {
                    step=0-step;
                }
                else if(COMBOTYPE(x+8,y+16)==cNOENEMY)
                {
                    step=0-step;
                }
                else if(MAPFLAG(x+8,y+16)==mfNOENEMY)
                {
                    step=0-step;
                }
                else if(MAPCOMBOFLAG(x+8,y+16)==mfNOENEMY)
                {
                    step=0-step;
                }
            }
            else if(step<0)
            {
                if(COMBOTYPE(x+8,y)==cNOJUMPZONE)
                {
                    step=0-step;
                }
                else if(COMBOTYPE(x+8,y)==cNOENEMY)
                {
                    step=0-step;
                }
                else if(MAPFLAG(x+8,y)==mfNOENEMY)
                {
                    step=0-step;
                }
                else if(MAPCOMBOFLAG(x+8,y)==mfNOENEMY)
                {
                    step=0-step;
                }
            }
            
            if(clk3==left)
            {
                if(COMBOTYPE(x,y+8)==cNOJUMPZONE)
                {
                    clk3^=1;
                }
                else if(COMBOTYPE(x,y+8)==cNOENEMY)
                {
                    clk3^=1;
                }
                else if(MAPFLAG(x,y+8)==mfNOENEMY)
                {
                    clk3^=1;
                }
                else if(MAPCOMBOFLAG(x,y+8)==mfNOENEMY)
                {
                    clk3^=1;
                }
            }
            else
            {
                if(COMBOTYPE(x+16,y+8)==cNOJUMPZONE)
                {
                    clk3^=1;
                }
                else if(COMBOTYPE(x+16,y+8)==cNOENEMY)
                {
                    clk3^=1;
                }
                else if(MAPFLAG(x+16,y+8)==mfNOENEMY)
                {
                    clk3^=1;
                }
                else if(MAPCOMBOFLAG(x+16,y+8)==mfNOENEMY)
                {
                    clk3^=1;
                }
            }
            
            --c;
            
            if(c<0 && step<(dstep/100.0))
            {
                step+=(dmisc3/100.0);
            }
            
            int nb=get_bit(quest_rules,qr_NOBORDER) ? 16 : 0;
            
            if(x<=16-nb)  clk3=right;
            
            if(x>=224+nb) clk3=left;
            
            x += (clk3==left) ? -1 : 1;
            
            if((--clk2<=0 && y>=16-nb) || y>=144+nb)
            {
                if(y>=144+nb && get_bit(quest_rules,qr_ENEMIESZAXIS))
                {
                    step=0-step;
                    y--;
                }
                else if(zc_game_rand()%dmisc2)                                 //land and wait
                {
                    clk=misc=0;
                }                                                   //land and jump again
                else
                {
                    misc=1;
                    clk2=0;
                }
            }
            
            break;
        }                                                         // switch
    }
    
    if(get_bit(quest_rules,qr_ENEMIESZAXIS) && misc==2)
    {
        int tempy = floor_y;
        const int up=zc_max(0,zc_min(clk2start-clk2,clk2));

        if(q30_uses_fakez(this))
            fakez=long(up)*10000;
        else
            z=up;

        floor_y = y;
        y=tempy-up;
        old_y = y;
    }
    
    if(stunclk && (clk&31)==1)
        clk=0;
        
    return enemy::animate(index);
}

void eTektite::drawshadow(BITMAP *dest,bool translucent)
{
    if(q30_hz()<1 && get_bit(quest_rules,qr_ENEMIESZAXIS))
        return;
        
    int tempy=yofs;
    int fdiv = frate/4;
    int efrate = fdiv == 0 ? 0 : clk/fdiv;
    int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
           efrate:((clk>=(frate>>1))?1:0);
    flip = 0;
    shadowtile = q30_shadow_tile(iwShadow);
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        if(misc==0)
        {
            shadowtile+=f2;
        }
        else if(misc!=1)
            shadowtile+=2;
    }
    else
    {
        if(misc==0)
        {
            shadowtile += f2 ? 1 : 0;
        }
        else if(misc!=1)
        {
            ++shadowtile;
        }
    }
    
    yofs+=8;
    
    if(!get_bit(quest_rules,qr_ENEMIESZAXIS) && misc==2)
    {
        yofs+=zc_max(0,zc_min(clk2start-clk2,clk2));
    }
    
    enemy::drawshadow(dest,translucent);
    yofs=tempy;
}

void eTektite::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

eItemFairy::eItemFairy(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    step=(fix)(guysbuf[id&0xFFF].step)/100;
    superman=1;
    dir=8;
    hxofs=1000;
    mainguy=false;
    count_enemy=false;
}

bool eItemFairy::animate(int index)
{
    if(dying)
        return Dead(index);
        
    //if(clk>32)
    misc=1;
    bool w=watch;
    watch=false;
    variable_walk_8(misc?3:0,0,8,spw_floater);
    watch=w;
    
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    return enemy::animate(index);
}

void eItemFairy::draw(BITMAP *dest)
{
    //these are here to bypass compiler warnings about unused arguments
    dest=dest;
}

ePeahat::ePeahat(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    //floater_walk(int rate,int newclk,fix ms,fix ss,int s,int p, int g)
    floater_walk(misc?rate:0,      hrate, dstep/100.0,dstep/1000.0, 10,  q30_active()?int(q30_dmisc[0]):80, q30_active()?int(q30_dmisc[1]):16);  // (2.55/3.0: attributes 16, 17)
    dir=8;
    movestatus=1;
    clk=0;
    step=0;
    //nets+720;
}

bool ePeahat::animate(int index)
{
    if(slide())
    {
        return false;
    }
    
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(stunclk==0 && clk>96)
        misc=1;
    
    if(!watch)
        floater_walk(misc?rate:0,      hrate, dstep/100.0,dstep/1000.0, 10,  q30_active()?int(q30_dmisc[0]):80, q30_active()?int(q30_dmisc[1]):16);  // (2.55/3.0: attributes 16, 17)
    
    if(get_bit(quest_rules,qr_ENEMIESZAXIS) && !(q30_sideview_gravity(tmpscr)))
    {
        const int up=int(step*1.1/(fix)((dstep/1000.0)*1.1));

        if(q30_uses_fakez(this))
            fakez=long(up)*10000;
        else
            z=up;
    }
    
    if(watch && get_bit(quest_rules,qr_PEAHATCLOCKVULN))
        superman=0;
    else
	superman=(movestatus && !get_bit(quest_rules,qr_ENEMIESZAXIS)) ? 1 : 0;
	//stunclk=0; //Not sure what was going on here, or what was intended. Why was this set to 0? -Z
    if ( quest_header_zelda_version >= 0x250 )
    {
	if ( stunclk ) --stunclk;
    }
    else stunclk = 0; //Was probably this way in 2.10 quests. if not, then we never need to clear it. -Z
    //Pretty sure this was always an error. -Z ( 14FEB2019 )
    
    
    if(x<16) dir=right; //this is ugly, but so is moving or creating these guys with scripts.
    
    return enemy::animate(index);
}

void ePeahat::drawshadow(BITMAP *dest, bool translucent)
{
    int tempy=yofs;
    flip = 0;
    shadowtile = q30_shadow_tile(iwShadow)+posframe;
    
    if(!get_bit(quest_rules,qr_ENEMIESZAXIS))
    {
        yofs+=8;
        yofs+=int(step/(dstep/1000.0));
    }
    
    enemy::drawshadow(dest,translucent);
    yofs=tempy;
}

void ePeahat::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

int ePeahat::takehit(weapon *w)
{
    int wpnId = w->id;
    int enemyHitWeapon = w->parentitem;
    
    if(dying || clk<0 || hclk>0)
        return 0;
        
    if(superman && !(wpnId==wSBomb)            // vulnerable to super bombs
            // fire boomerang, for nailing peahats
            && !(wpnId==wBrang && (enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].power : current_item_power(itype_brang))>0))
        return 0;
        
    // Time for a kludge...
    int s = superman;
    superman = 0;
    int ret = enemy::takehit(w);
    superman = s;
    
    // Anyway...
    if(stunclk == 160)
    {
        clk2=0;
        movestatus=0;
        misc=0;
        clk=0;
        step=0;
    }
    
    return ret;
}

// auomatically kill off enemy (for rooms with ringleaders)
void ePeahat::kickbucket()
{
    hp=-1000;                                               // don't call death_sfx()
}

eLeever::eLeever(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
//  if(d->misc1==0) { misc=-1; clk-=16; } //Line of Sight leevers
    if(dmisc1==0)
    {
        misc=-1;    //Line of Sight leevers
        clk-=16;
    }
    
    //nets+1460;
    temprule=(get_bit(quest_rules,qr_NEWENEMYTILES)) != 0;
}

bool eLeever::animate(int index)
{
    if(dying)
        return Dead(index);

    // 2.55/3.0: stunned or clocked leevers come up (upstream's, without qr_LEEVERS_DONT_OBEY_STUN)
    const bool q30 = q30_active();
    const bool stun = q30 && !q30_compat_rule(323) && (watch || stunclk);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(clk>=0 && !slide())
    {
//    switch(d->misc1)
        switch(dmisc1)
        {
        case 0:      //line of sight
        case 2:
            switch(misc) //is this leever active
            {
            case -1:  //submerged
            {
                if(stun) misc = 0;

                if((dmisc1==2)&&(zc_game_rand()&255))
                {
                    break;
                }
                
                int active=0;
                
                for(int i=0; i<guys.Count(); i++)
                {
                    if(guys.spr(i)->id==id && (((enemy*)guys.spr(i))->misc>=0))
                    {
                        ++active;
                    }
                }
                
                if(active<((dmisc1==2)?1:2))
                {
                    misc=0; //activate this one
                    clk3=1; // (2.55/3.0: come up of its own will, not stunned)
                }
            }
            break;
            
            case 0:
            {
                if(stun)
                {
                    misc=1;
                    clk2=0;
                }
                else if(q30 && clk3<=0)    // (2.55/3.0: back under until it comes up of its own will)
                {
                    misc=-1;
                    break;
                }

                int s=0;
                
                for(int i=0; i<guys.Count(); i++)
                {
                    if(guys.spr(i)->id==id && ((enemy*)guys.spr(i))->misc==1)
                    {
                        ++s;
                    }
                }
                
                if(s>0)
                {
                    break;
                }
                
                int d2=zc_game_rand()&1;
                
                if(LinkDir()>=left)
                {
                    d2+=2;
                }
                
                if(canplace(d2) || canplace(d2^1))
                {
                    misc=1;
                    clk2=0;
                    clk=0;
                }
            }
            break;
            
            case 1:
                if(++clk2>16 || (stun && clk2>8)) misc=2;
                
                break;
                
            case 2:
                if(++clk2>24 || (stun && clk2>12)) misc=3;
                
                break;
                
//        case 3: if(stunclk) break; if(scored) dir^=1; if(!canmove(dir)) misc=4; else move((fix)(d->step/100.0)); break;
            case 3:
                if(stunclk || q30_frozenclock || (q30 && watch)) break;
                
                if(scored) dir^=1;
                
                if(!canmove(dir)) misc=4;
                else move((fix)(dstep/100.0));
                
                break;
                
            case 4:
                if(stun) misc=2;

                if(q30 ? --clk2<=16 : --clk2==16)
                {
                    misc=5;
                    clk=8;
                }
                
                break;
                
            case 5:
                if(stun) misc=1;

                if(q30 ? --clk2<=0 : --clk2==0)  misc=((dmisc1==2)?-1:0);
                
                break;
            }                                                       // switch(misc)
            
            break;
            
        default:  //random
//      step=d->misc3/100.0;
            step=dmisc3/100.0;

            if(!stun)
                ++clk2;
            else
            {
                if(clk2 < 48) clk2+=2;
                if(clk2 >= 300) clk2-=2;
            }
            
            if(clk2<32)    misc=1;
            else if(clk2<48)    misc=2;
            else if(clk2<300)
            {
                /*if(misc==2 && (int)(dmisc3*0.48)%8)
                {
                  fix_coords();
                }*/
                misc=3;
                step = dstep/100.0;
            }
            else if(clk2<316)   misc=2;
            else if(clk2<412)   misc=1;
            else if(clk2<540)
            {
                misc=0;
                step=0;
            }
            else clk2=0;
            
            if(clk2==48) clk=0;
            
//      variable_walk(d->rate, d->homing, 0);
            variable_walk(rate, homing, 0);
        }                                                         // switch(dmisc1)
    }
    
    hxofs=(misc>=2)?0:1000;
    return enemy::animate(index);
}

bool eLeever::canplace(int d2)
{
    int nx=LinkX();
    int ny=LinkY();
    
    if(d2<left) ny=q30_tile16(ny);
    else       nx=q30_tile16(nx);
    
    switch(d2)
    {
//    case up:    ny-=((d->misc1==0)?32:48); break;
//    case down:  ny+=((d->misc1==0)?32:48); if(ny-LinkY()<32) ny+=((d->misc1==0)?16:0); break;
//    case left:  nx-=((d->misc1==0)?32:48); break;
//    case right: nx+=((d->misc1==0)?32:48); if(nx-LinkX()<32) nx+=((d->misc1==0)?16:0); break;
    case up:
        ny-=((dmisc1==0||dmisc1==2)?32:48);
        break;
        
    case down:
        ny+=((dmisc1==0||dmisc1==2)?32:48);
        
        if(ny-LinkY()<32) ny+=((dmisc1==0||dmisc1==2)?16:0);
        
        break;
        
    case left:
        nx-=((dmisc1==0||dmisc1==2)?32:48);
        break;
        
    case right:
        nx+=((dmisc1==0||dmisc1==2)?32:48);
        
        if(nx-LinkX()<32) nx+=((dmisc1==0||dmisc1==2)?16:0);
        
        break;
    }
    
    if(m_walkflag(nx,ny,spw_halfstep)||m_walkflag(nx,ny-8,spw_halfstep))                         /*none*/
        return false;
        
    if(d2>=left)
        if(m_walkflag(LinkX(),LinkY(),spw_halfstep)||m_walkflag(LinkX(),LinkY()-8,spw_halfstep))                         /*none*/
            return false;
            
    x=nx;
    y=ny;
    dir=d2^1;
    return true;
}

void eLeever::draw(BITMAP *dest)
{
//  cs=d->cset;
    cs=dcset;
    update_enemy_frame();
    
    switch(misc)
    {
    case -1:
    case 0:
        return;
    }
    
    enemy::draw(dest);
}

eWallM::eWallM(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    haslink=false;
    //nets+1000;
}

bool eWallM::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    hxofs=1000;
    
    if(misc==0) //inside wall, ready to spawn?
    {
        if(frame-wallm_load_clk>80 && clk>=0)
        {
            int wall=link_on_wall();
            int wallm_cnt=0;
            
            for(int i=0; i<guys.Count(); i++)
                if(((enemy*)guys.spr(i))->family==eeWALLM)
                {
                    register int m=((enemy*)guys.spr(i))->misc;
                    
                    if(m && ((enemy*)guys.spr(i))->clk3==(wall^1))
                    {
                        ++wallm_cnt;
                    }
                }
                
            if(wall>0)
            {
                --wall;
                misc=1; //emerging from the wall?
                clk2=0;
                clk3=wall^1;
                wallm_load_clk=frame;
                
                if(wall<=down)
                {
                    if(LinkDir()==left)
                        dir=right;
                    else
                        dir=left;
                }
                else
                {
                    if(LinkDir()==up)
                        dir=down;
                    else
                        dir=up;
                }
                
                // (the walls of the playing field: a 3.0 scrolling region's outer ones)
                int rl, rt, rr, rb;
                q30_region_bounds(&rl, &rt, &rr, &rb);
                
                switch(wall)
                {
                case up:
                    y=rt;
                    break;
                    
                case down:
                    y=rb-16;
                    break;
                    
                case left:
                    x=rl;
                    break;
                    
                case right:
                    x=rr-16;
                    break;
                }
                
                switch(dir)
                {
                case up:
                    y=LinkY()+48-(wallm_cnt&1)*12;
                    flip=wall&1;
                    break;
                    
                case down:
                    y=LinkY()-48+(wallm_cnt&1)*12;
                    flip=((wall&1)^1)+2;
                    break;
                    
                case left:
                    x=LinkX()+48-(wallm_cnt&1)*12;
                    flip=(wall==up?2:0)+1;
                    break;
                    
                case right:
                    x=LinkX()-48+(wallm_cnt&1)*12;
                    flip=(wall==up?2:0);
                    break;
                }
            }
        }
    }
    else
        wallm_crawl();
        
    return enemy::animate(index);
}

void eWallM::wallm_crawl()
{
    bool w=watch;
    hxofs=0;
    
    if(slide())
    {
        return;
    }
    
    //  if(dying || watch || (!haslink && stunclk))
    if(dying || (!haslink && (stunclk || q30_frozenclock)))
    {
        return;
    }
    
    watch=false;
    ++clk2;
    // Misc1: slightly different movement
    misc=(clk2/(dmisc1==1?40:int((40.0/dstep)*40)))+1;
    
    if(w&&misc>=3&&misc<=5)
    {
        --clk2;
    }
    
    switch(misc)
    {
    case 1:
    case 2:
        zc_swap(dir,clk3);
        move(step);
        zc_swap(dir,clk3);
        break;
        
    case 3:
    case 4:
    case 5:
        if(w)
        {
            watch=w;
            return;
        }
        
        move(step);
        break;
        
    case 6:
    case 7:
        zc_swap(dir,clk3);
        dir^=1;
        move(step);
        dir^=1;
        zc_swap(dir,clk3);
        break;
        
    default:
        misc=0;
        break;
    }
    
    watch=w;
}

void eWallM::grablink()
{
    haslink=true;
    superman=1;
}

void eWallM::draw(BITMAP *dest)
{
    dummy_bool[1]=haslink;
    update_enemy_frame();
    
    if(misc>0)
    {
        masked_draw(dest,16,playing_field_offset+16,224,144);
    }
    
    //    enemy::draw(dest);
    //    tile = clk&8 ? 128:129;
}

eTrap::eTrap(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    ox=x;                                                     //original x
    oy=y;                                                     //original y
    
    if(get_bit(quest_rules,qr_TRAPPOSFIX))
    {
        yofs = playing_field_offset;
    }
    
    mainguy=false;

    if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
        count_enemy=false;

    //nets+420;
    dummy_int[1]=0;
}

bool eTrap::animate(int index)
{
    if(clk<0)
        return enemy::animate(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(misc==0)                                               // waiting
    {
        ox = x;
        oy = y;
        double ddir=zc_atan2(double(y-(Link.y)),double(Link.x-x));
        
        if((ddir<=(((-1)*PI)/4))&&(ddir>(((-3)*PI)/4)))
        {
            dir=down;
        }
        else if((ddir<=(((1)*PI)/4))&&(ddir>(((-1)*PI)/4)))
        {
            dir=right;
        }
        else if((ddir<=(((3)*PI)/4))&&(ddir>(((1)*PI)/4)))
        {
            dir=up;
        }
        else
        {
            dir=left;
        }
        
        int d2=lined_up(15,true);
        
        if(((d2<left || d2 > right) && (dmisc1==1)) ||
                ((d2>down) && (dmisc1==2)) ||
                ((d2>right) && (!dmisc1)) ||
                ((d2<l_up) && (dmisc1==4)) ||
                ((d2!=r_up) && (d2!=l_down) && (dmisc1==6)) ||
                ((d2!=l_up) && (d2!=r_down) && (dmisc1==8)))
        {
            d2=-1;
        }
        
        if(d2!=-1 && trapmove(d2))
        {
            dir=d2;
            misc=1;
            clk2=(dir==down)?3:0;
        }
    }
    
    if(misc==1)                                               // charging
    {
        clk2=(clk2+1)&3;
        step=(clk2==3)?1:2;
        
        if(!trapmove(dir) || clip())
        {
            misc=2;
            
            if(dir<l_up)
            {
                dir=dir^1;
            }
            else
            {
                dir=dir^3;
            }
        }
        else
        {
            sprite::move(step);
        }
    }
    
    if(misc==2)                                               // retreating
    {
        step=(++clk2&1)?1:0;
        
        switch(dir)
        {
        case up:
            if(int(y)<=oy) goto trap_rest;
            else sprite::move(step);
            
            break;
            
        case left:
            if(int(x)<=ox) goto trap_rest;
            else sprite::move(step);
            
            break;
            
        case down:
            if(int(y)>=oy) goto trap_rest;
            else sprite::move(step);
            
            break;
            
        case right:
            if(int(x)>=ox) goto trap_rest;
            else sprite::move(step);
            
            break;
            
        case l_up:
            if(int(x)<=ox && int(y)<=oy) goto trap_rest;
            else sprite::move(step);
            
            break;
            
        case r_up:
            if(int(x)>=ox && int(y)<=oy) goto trap_rest;
            else sprite::move(step);
            
            break;
            
        case l_down:
            if(int(x)<=ox && int(y)>=oy) goto trap_rest;
            else sprite::move(step);
            
            break;
            
        case r_down:
            if(int(x)>=ox && int(y)>=oy) goto trap_rest;
            else sprite::move(step);
            
            break;
trap_rest:
            {
                x=ox;
                y=oy;
                misc=0;
            }
        }
    }
    
    return enemy::animate(index);
}

bool eTrap::trapmove(int ndir)
{
    // A 3.0 scrolling region: the screen the trap came from, its flags and its centre (upstream's
    // screen_spawned); the current screen and 0, 0 anywhere else.
    int hox, hoy;
    const mapscr *tmpscr = q30_region_sprite_home(getUID(), &hox, &hoy);
    const int ox = this->ox - hox, oy = this->oy - hoy;

    if(get_bit(quest_rules,qr_MEANTRAPS))
    {
        if(tmpscr->flags2&fFLOATTRAPS)
            return canmove(ndir,(fix)1,spw_floater, 0, 0, 15, 15);

        return canmove(ndir,(fix)1,spw_water, 0, 0, 15, 15);
    }

    if(oy==80 && !(ndir==left || ndir == right))
        return false;
        
    if(ox==128 && !(ndir==up || ndir==down))
        return false;
        
    if(oy<80 && ndir==up)
        return false;
        
    if(oy>80 && ndir==down)
        return false;
        
    if(ox<128 && ndir==left)
        return false;
        
    if(ox>128 && ndir==right)
        return false;
        
    if(ox<128 && oy<80 && ndir==l_up)
        return false;
        
    if(ox<128 && oy>80 && ndir==l_down)
        return false;
        
    if(ox>128 && oy<80 && ndir==r_up)
        return false;
        
    if(ox>128 && oy>80 && ndir==r_down)
        return false;
        
    return true;
}

bool eTrap::clip()
{
    // (a 3.0 scrolling region: the region's edges, and the centre of the screen the trap came from;
    // the screen's anywhere else)
    int rl, rt, rr, rb, hox, hoy;
    q30_region_bounds(&rl, &rt, &rr, &rb);
    q30_region_sprite_home(getUID(), &hox, &hoy);

    if(get_bit(quest_rules,qr_MEANPLACEDTRAPS))
    {
        const fix x = this->x - rl, y = this->y - rt;
        const int b = rb - rt - 16, r = rr - rl - 16;

        switch(dir)
        {
        case up:
            if(y<=0)           return true;

            break;

        case down:
            if(y>=b)           return true;

            break;

        case left:
            if(x<=0)           return true;

            break;

        case right:
            if(x>=r)           return true;

            break;

        case l_up:
            if(y<=0||x<=0)     return true;

            break;

        case l_down:
            if(y>=b||x<=0)     return true;

            break;

        case r_up:
            if(y<=0||x>=r)     return true;

            break;

        case r_down:
            if(y>=b||x>=r)     return true;

            break;
        }

        return false;
    }
    else
    {
        const fix x = this->x - hox, y = this->y - hoy;
        const int ox = this->ox - hox, oy = this->oy - hoy;

        switch(dir)
        {
        case up:
            if(oy>80 && y<=86) return true;
            
            break;
            
        case down:
            if(oy<80 && y>=80) return true;
            
            break;
            
        case left:
            if(ox>128 && x<=124) return true;
            
            break;
            
        case right:
            if(ox<120 && x>=116) return true;
            
            break;
            
        case l_up:
            if(oy>80 && y<=86 && ox>128 && x<=124) return true;
            
            break;
            
        case l_down:
            if(oy<80 && y>=80 && ox>128 && x<=124) return true;
            
            break;
            
        case r_up:
            if(oy>80 && y<=86 && ox<120 && x>=116) return true;
            
            break;
            
        case r_down:
            if(oy<80 && y>=80 && ox<120 && x>=116) return true;
            
            break;
        }
        
        return false;
    }
}

void eTrap::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

int eTrap::takehit(weapon*)
{
    return 0;
}

eTrap2::eTrap2(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    lasthit=-1;
    lasthitclk=0;
    mainguy=false;

    if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
        count_enemy=false;

    step=2;
    
    if(dmisc1==1 || (dmisc1==0 && zc_game_rand()&2))
    {
        dir=(x<=112)?right:left;
    }
    else
    {
        dir=(y<=72)?down:up;
    }
    
    if(get_bit(quest_rules,qr_TRAPPOSFIX))
    {
        yofs = playing_field_offset;
    }
    
    //nets+((id==eTRAP_LR)?540:520);
    dummy_int[1]=0;
}

bool eTrap2::animate(int index)
{
    if(clk<0)
        return enemy::animate(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(!get_bit(quest_rules,qr_PHANTOMPLACEDTRAPS))
    {
        if(lasthitclk>0)
        {
            --lasthitclk;
        }
        else
        {
            lasthit=-1;
        }
        
        bool hitenemy=false;
        
        for(int j=0; j<guys.Count(); j++)
        {
            if((j!=index) && (lasthit!=j))
            {
                if(hit(guys.spr(j)))
                {
                    lasthit=j;
                    lasthitclk=10;
                    hitenemy=true;
                    guys.spr(j)->lasthit=index;
                    guys.spr(j)->lasthitclk=10;
//          guys.spr(j)->dir=guys.spr(j)->dir^1;
                }
            }
        }
        
        if(!trapmove(dir) || clip() || hitenemy)
        {
            if(!trapmove(dir) || clip())
            {
                lasthit=-1;
                lasthitclk=0;
            }
            
            if(get_bit(quest_rules,qr_MORESOUNDS))
                sfx(WAV_ZN1TAP,pan(int(x)));
                
            dir=dir^1;
        }
        
        sprite::move(step);
    }
    else
    {
        if(!trapmove(dir) || clip())
        {
            if(get_bit(quest_rules,qr_MORESOUNDS))
                sfx(WAV_ZN1TAP,pan(int(x)));
                
            dir=dir^1;
        }
        
        sprite::move(step);
    }
    
    return enemy::animate(index);
}

bool eTrap2::trapmove(int ndir)
{
    int hox, hoy;   // (a 3.0 scrolling region: the flags of the screen it came from)
    const mapscr *tmpscr = q30_region_sprite_home(getUID(), &hox, &hoy);

    if(tmpscr->flags2&fFLOATTRAPS)
        return canmove(ndir,(fix)1,spw_floater, 0, 0, 15, 15);
        
    return canmove(ndir,(fix)1,spw_water, 0, 0, 15, 15);
}

bool eTrap2::clip()
{
    int rl, rt, rr, rb;     // (a 3.0 scrolling region: its edges; the screen's anywhere else)
    q30_region_bounds(&rl, &rt, &rr, &rb);
    const fix x = this->x - rl, y = this->y - rt;

    switch(dir)
    {
    case up:
        if(y<=0) return true;

        break;

    case down:
        if(y>=rb-rt-16) return true;

        break;

    case left:
        if(x<=0) return true;

        break;

    case right:
        if(x>=rr-rl-16) return true;
        
        break;
    }
    
    return false;
}

void eTrap2::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

int eTrap2::takehit(weapon*)
{
    return 0;
}

eRock::eRock(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    //do not show "enemy appering" anim -DD
    clk=0;
    mainguy=false;
    clk2=-14;
    hxofs=hyofs=-2;
    hxsz=hysz=20;
    //nets+1640;
}

bool eRock::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(++clk2==0)                                             // start it
    {
        x=(zc_game_rand()&0xF0)+q30_rock_x();    // (a 3.0 scrolling region: its own screen's column, from the top of the view)
        y=q30_rock_top();
        clk3=0;
        clk2=zc_game_rand()&15;
    }
    
    if(clk2>16)                                               // move it
    {
        if(clk3<=0)                                             // start bounce
        {
            dir=zc_game_rand()&1;
            
            if(x<q30_rock_x()+32)  dir=1;
            
            if(x>q30_rock_x()+208) dir=0;
        }
        
        if(clk3<13+16)
        {
            x += dir ? 1 : -1;                                    //right, left
            dummy_int[1]=dir;
            
            if(clk3<2)
            {
                y-=2;    //up
                dummy_int[2]=(dummy_int[1]==1)?r_up:l_up;
            }
            else if(clk3<5)
            {
                y--;    //up
                dummy_int[2]=(dummy_int[1]==1)?r_up:l_up;
            }
            else if(clk3<8)
            {
                dummy_int[2]=(dummy_int[1]==1)?right:left;
            }
            else if(clk3<11)
            {
                y++;   //down
                dummy_int[2]=(dummy_int[1]==1)?r_down:l_down;
            }
            else
            {
                y+=2; //down
                dummy_int[2]=(dummy_int[1]==1)?r_down:l_down;
            }
            
            ++clk3;
        }
        else if(y<q30_rock_bottom())
            clk3=0;                                               // next bounce
        else
            clk2 = -(zc_game_rand()&63);                                  // back to top
    }
    
    return enemy::animate(index);
}

// A rock's or boulder's shadow. 2.55+ quests: upstream draws these with sprite::drawshadow, past
// the rule that keeps other enemies' shadows off the ground.
void enemy::q30_rock_shadow(BITMAP *dest, bool translucent)
{
    if(q30_active())
        sprite::drawshadow(dest, translucent);
    else
        enemy::drawshadow(dest, translucent);
}

void eRock::drawshadow(BITMAP *dest, bool translucent)
{
    if(clk2>=0 && !q30_shadow_overpit())
    {
        int tempy=yofs;
        flip = 0;
        int fdiv = frate/4;
        int efrate = fdiv == 0 ? 0 : clk/fdiv;
        int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
               efrate:((clk>=(frate>>1))?1:0);
        shadowtile = q30_shadow_tile(iwShadow)+f2;
        
        yofs+=8;
        yofs+=zc_max(0,zc_min(29-clk3,clk3));
        q30_rock_shadow(dest, translucent);
        yofs=tempy;
    }
}

void eRock::draw(BITMAP *dest)
{
    if(clk2>=0)
    {
        int tempdir=dir;
        dir=dummy_int[2];
        update_enemy_frame();
        enemy::draw(dest);
        dir=tempdir;
    }
}

int eRock::takehit(weapon*)
{
    return 0;
}

eBoulder::eBoulder(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    clk=0;
    mainguy=false;
    clk2=-14;
    hxofs=hyofs=-10;
    hxsz=hysz=36;
    hzsz=16; //can't be jumped
    //nets+1680;
}

bool eBoulder::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    fix *vert;
    vert = get_bit(quest_rules,qr_ENEMIESZAXIS) ? &z : &y;
    
    if(++clk2==0)                                             // start it
    {
        x=(zc_game_rand()&0xF0)+q30_rock_x();
        y=q30_rock_top()-32;
        clk3=0;
        clk2=zc_game_rand()&15;
    }
    
    if(clk2>16)                                               // move it
    {
        if(clk3<=0)                                             // start bounce
        {
            dir=zc_game_rand()&1;
            
            if(x<q30_rock_x()+32)  dir=1;
            
            if(x>q30_rock_x()+208) dir=0;
        }
        
        if(clk3<13+16)
        {
            x += dir ? 1 : -1;                                    //right, left
            dummy_int[1]=dir;
            
            if(clk3<2)
            {
                y-=2;    //up
                dummy_int[2]=(dummy_int[1]==1)?r_up:l_up;
            }
            else if(clk3<5)
            {
                y--;    //up
                dummy_int[2]=(dummy_int[1]==1)?r_up:l_up;
            }
            else if(clk3<8)
            {
                dummy_int[2]=(dummy_int[1]==1)?right:left;
            }
            else if(clk3<11)
            {
                y++;     //down
                dummy_int[2]=(dummy_int[1]==1)?r_down:l_down;
            }
            else
            {
                y+=2; //down
                dummy_int[2]=(dummy_int[1]==1)?r_down:l_down;
            }
            
            ++clk3;
        }
        else if(y<q30_rock_bottom())
            clk3=0;                                               // next bounce
        else
            clk2 = -(zc_game_rand()&63);                                  // back to top
    }
    
    return enemy::animate(index);
}

void eBoulder::drawshadow(BITMAP *dest, bool translucent)
{
    if(clk2>=0 && !q30_shadow_overpit())
    {
        int tempy=yofs;
        flip = 0;
        int f2=((clk<<2)/frate)<<1;
        shadowtile = q30_shadow_tile(iwLargeShadow)+f2;
        yofs+=zc_max(0,zc_min(29-clk3,clk3));
        
        yofs+=8;
        xofs-=8;
        q30_rock_shadow(dest, translucent);
        xofs+=16;
        ++shadowtile;
        q30_rock_shadow(dest, translucent);
        yofs+=16;
        shadowtile+=20;
        q30_rock_shadow(dest, translucent);
        xofs-=16;
        --shadowtile;
        q30_rock_shadow(dest, translucent);
        xofs+=8;
        yofs=tempy;
    }
}

void eBoulder::draw(BITMAP *dest)
{
    if(clk2>=0)
    {
        int tempdir=dir;
        dir=dummy_int[2];
        update_enemy_frame();
        dir=tempdir;
        xofs-=8;
        yofs-=8;
        drawblock(dest,15);
        xofs+=8;
        yofs+=8;
        //    enemy::draw(dest);
    }
}

int eBoulder::takehit(weapon*)
{
    return 0;
}

eProjectile::eProjectile(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk),
    minRange(get_bit(quest_rules, qr_BROKENSTATUES) ? 0 : Clk)
{
    /* fixing
      hp=1;
      */
    mainguy=false;

    if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
        count_enemy=false;

    hclk=clk;                                                 // the "no fire" range
    clk=0;
    clk3=96;
    timer=0;
    
    if(o_tile==0)
    {
        superman=1;
        hxofs=1000;
    }
}

bool eProjectile::animate(int index)
{
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    double ddir=zc_atan2(double(y-(Link.y)),double(Link.x-x));
    
    if((ddir<=(((-1)*PI)/4))&&(ddir>(((-3)*PI)/4)))
    {
        dir=down;
    }
    else if((ddir<=(((1)*PI)/4))&&(ddir>(((-1)*PI)/4)))
    {
        dir=right;
    }
    else if((ddir<=(((3)*PI)/4))&&(ddir>(((1)*PI)/4)))
    {
        dir=up;
    }
    else
    {
        dir=left;
    }
    
    if(!(q30_active() && stunclk) && ++clk3>80)     // (2.55/3.0: not while stunned)
    {
        if(dmisc1==9) // Breath type
        {
            if(timer==0)
            {
                unsigned r=zc_game_rand();
                
                if(!(r&63))
                {
                    timer=zc_game_rand()%50+50;
                }
            }
            
            if(timer>0)
            {
                if(timer%4==0)
                {
                    FireBreath(false);
                }
                
                if(--timer==0)
                {
                    clk3=0;
                }
            }
        }
        
        else // Not breath type
        {
            unsigned r=zc_game_rand();
            
            if(!(r&63) && !LinkInRange(minRange))
            {
                FireWeapon();
                
                if(get_bit(quest_rules, qr_BROKENSTATUES)==0 &&
                  ((wpn==ewFireball || wpn==ewFireball2) || dmisc1==e1tNORMAL))
                {
                    if(!((r>>7)&15))
                    {
                        x-=4;
                        FireWeapon();
                        x+=4;
                    }
                }
                
                clk3=0;
            }
        }
    }
    
    return enemy::animate(index);
}

void eProjectile::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

eTrigger::eTrigger(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    hxofs=1000;
}

void eTrigger::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

void eTrigger::death_sfx()
{
    //silent death
}

eNPC::eNPC(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    o_tile+=wpnsbuf[iwNPCs].tile;

    if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
        count_enemy=false;
}

bool eNPC::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    switch(dmisc2)
    {
    case 0:
    {
        double ddir=zc_atan2(double(y-(Link.y)),double(Link.x-x));
        
        if((ddir<=(((-1)*PI)/4))&&(ddir>(((-3)*PI)/4)))
        {
            dir=down;
        }
        
        else if((ddir<=(((1)*PI)/4))&&(ddir>(((-1)*PI)/4)))
        {
            dir=right;
        }
        else if((ddir<=(((3)*PI)/4))&&(ddir>(((1)*PI)/8)))
        {
            dir=up;
        }
        else
        {
            dir=left;
        }
    }
    break;
    
    case 1:
        halting_walk(rate, homing, 0, hrate, 48);
        
        if(clk2==1 && (misc < dmisc1) && !(zc_game_rand()&15))
        {
            newdir(rate, homing, 0);
            clk2=48;
            ++misc;
        }
        
        if(clk2==0)
            misc=0;
            
        break;
    }
    
    return enemy::animate(index);
}

void eNPC::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

int eNPC::takehit(weapon*)
{
    return 0;
}

eSpinTile::eSpinTile(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    if(clk>0)  // clk>0 when created by a Spinning Tile combo
    {
        o_tile=clk;
        cs=id>>12;
    }
    
    id=id&0xFFF;
    clk=0;
    step=0;
    mainguy=false;
}

void eSpinTile::facelink()
{
    if(Link.x-x==0)
    {
		if (Link.y + 8 < y)
			dir = up;
		else
			dir = down;
    }
    else
    {
        double ddir=zc_atan2(double(y-(Link.y)),double(Link.x-x));
        
        if((ddir <= -5.0*PI/8.0) && (ddir > -7.0*PI/8.0))
        {
            dir=l_down;
        }
        else if ((ddir <= -3.0*PI / 8.0) && (ddir > -5.0*PI / 8.0))
        {
            dir=down;
        }
        else if ((ddir <= -1.0*PI / 8.0) && (ddir > -3.0*PI / 8.0))
        {
            dir=r_down;
        }
        else if ((ddir <= 1.0*PI / 8.0) && (ddir > -1.0*PI / 8.0))
        {
            dir=right;
        }
        else if ((ddir <= 3.0*PI / 8.0) && (ddir > 1.0*PI / 8.0))
        {
            dir=r_up;
        }
        else if ((ddir <= 5.0*PI / 8.0) && (ddir > 3.0*PI / 8.0))
        {
            dir=up;
        }
        else if ((ddir <= 7.0*PI / 8.0) && (ddir > 5.0*PI / 8.0))
        {
            dir=l_up;
        }
        else
        {
            dir=left;
        }
    }
}


bool eSpinTile::animate(int index)
{
    if(dying)
    {
        return Dead(index);
    }
    
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    ++misc;
    
    if(misc==96)
    {
        facelink();
        double ddir=zc_atan2(double((Link.y)-y),double(Link.x-x));
        angular=true;
        angle=ddir;
        step=(dstep/100.0);
    }
    
    if(y>186 || y<=-16 || x>272 || x<=-16)
        kickbucket();
        
    sprite::move(step);
    return enemy::animate(index);
}

void eSpinTile::draw(BITMAP *dest)
{
    update_enemy_frame();
    y-=(misc>>4);
    yofs+=2;
    enemy::draw(dest);
    yofs-=2;
    y+=(misc>>4);
}

void eSpinTile::drawshadow(BITMAP *dest, bool translucent)
{
    flip = 0;
    shadowtile = q30_shadow_tile(iwShadow)+(clk%4);
    yofs+=4;
    enemy::drawshadow(dest, translucent);
    yofs-=4;
}

eZora::eZora(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,0)
{
    //these are here to bypass compiler warnings about unused arguments
    Clk=Clk;
    
    mainguy=false;

    if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
        count_enemy=false;

    /*if((x>-17 && x<0) && iswater(tmpscr->data[(((int)y&0xF0)+((int)x>>4))]))
    {
      clk=1;
    }*/
    //nets+880;
}

void eZora::facelink()
{
    if(Link.x-x==0)
    {
        dir=(Link.y+8<y)?up:down;
    }
    else
    {
        double ddir=zc_atan2(double(y-(Link.y)),double(Link.x-x));
        
        if((ddir<=(((-5)*PI)/8))&&(ddir>(((-7)*PI)/8)))
        {
            dir=l_down;
        }
        else if((ddir<=(((-3)*PI)/8))&&(ddir>(((-5)*PI)/8)))
        {
            dir=down;
        }
        else if((ddir<=(((-1)*PI)/8))&&(ddir>(((-3)*PI)/8)))
        {
            dir=r_down;
        }
        else if((ddir<=(((1)*PI)/8))&&(ddir>(((-1)*PI)/8)))
        {
            dir=right;
        }
        else if((ddir<=(((3)*PI)/8))&&(ddir>(((1)*PI)/8)))
        {
            dir=r_up;
        }
        else if((ddir<=(((5)*PI)/8))&&(ddir>(((3)*PI)/8)))
        {
            dir=up;
        }
        else if((ddir<=(((7)*PI)/8))&&(ddir>(((5)*PI)/8)))
        {
            dir=l_up;
        }
        else
        {
            dir=left;
        }
    }
}

bool eZora::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(watch)
    {
        ++clock_zoras[id];
        return true;
    }
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        facelink();
    }
    
    switch(clk)
    {
    case 0:                                                 // reposition him
    {
        int t=0;
        int pos2=zc_game_rand()%160 + 16;
        bool placed=false;
        // (a 3.0 scrolling region: the screen it came from, upstream's screen_spawned)
        int hox, hoy;
        const mapscr *home = q30_region_sprite_home(getUID(), &hox, &hoy);

        while(!placed && t<160)
        {
            bool water;

            if(q30_active())
            {
                // 2.55/3.0: a whole square of water, shallow water too with flag 7; lava with flag 5, water
                // without it, or either with flag 6
                const int cid = q30_zora_water(((pos2&15)<<4)+hox, (pos2&0xF0)+hoy, q30_eflag(7) != 0);
                const Q30Combo *c = cid ? q30_combo(cid) : NULL;
                const bool lava = c && (c->usrflags & 0x1);
                water = cid && (q30_eflag(6) || lava == (q30_eflag(5) != 0));
            }
            else
                water = iswater(home->data[pos2]);

            if(water && (pos2&15)>0 && (pos2&15)<15)
            {
                x=((pos2&15)<<4)+hox;
                y=(pos2&0xF0)+hoy;

                if(!q30_eflag(8))                                    // (2.55/3.0's flag: it keeps its damage)
                    hp=guysbuf[id&0xFFF].hp;                         // refill life each time

                hxofs=1000;                                       // avoid hit detection
                stunclk=0;
                placed=true;
            }
            
            pos2+=19;
            
            if(pos2>=176)
                pos2-=160;
                
            ++t;
        }
        
        if(!placed || whistleclk>=88)                         // can't place him, he's gone
            return true;
            
    }
    break;
    
    case 35:
        if(!get_bit(quest_rules,qr_NEWENEMYTILES))
        {
            dir=(Link.y+8<y)?up:down;
        }
        
        hxofs=0;
        break;
        
//    case 35+19: addEwpn(x,y,z,ewFireball,0,d->wdp,0); break;
    case 35+19:
        addEwpn(x,y,z,wpn,2,wdp,dir,getUID(),q30_fz_px());
        sfx(fire_sfx(this,wpn),pan(int(x)));
        break;
        
    case 35+66:
        hxofs=1000;
        break;
        
    case 198:
        clk=-1;
        break;
    }
    
    return enemy::animate(index);
}

void eZora::draw(BITMAP *dest)
{
    if(clk<3)
        return;
        
    update_enemy_frame();
    enemy::draw(dest);
}

eStalfos::eStalfos(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    multishot= timer = fired = dashing = 0;
    haslink = false;
    dummy_bool[0]=false;
    shield= (flags&(inv_left | inv_right | inv_back |inv_front)) != 0;
    
    if(dmisc9==e9tARMOS && zc_game_rand()&1)
    {
        step=(dmisc10)/100.0;
        
        if(anim==aARMOS4)
        {
            // 2.55/3.0: a large one's second set of tiles comes after its whole first one (upstream's
            // qr_BROKEN_LARGE_ARMOS_ANIM off)
            if(q30_active() && (txsz>1 || tysz>1) && !q30_version_rule(599))
            {
                const int start_row = o_tile/TILES_PER_ROW, w = zc_max(1, txsz), h = zc_max(1, tysz);
                int tmp = o_tile + 16*w;
                tmp += (h-1)*TILES_PER_ROW*(tmp/TILES_PER_ROW - start_row);
                o_tile += TILES_PER_ROW*(tmp/TILES_PER_ROW - start_row + h);
            }
            else
                o_tile+=20;
        }
    }
    
    if(flags & guy_fadeflicker)
    {
        clk=0;
        superman = 1;
        fading=fade_flicker;

        if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
            count_enemy=false;

        dir=down;
        
        if(!canmove(down,(fix)8,spw_none))
            clk3=int(13.0/step);
    }
    else if(flags & guy_fadeinstant)
    {
        clk=0;
    }
    
    shadowdistance = 0;
    clk4 = clk5 = 0;
    //nets+2380;
}

bool eStalfos::animate(int index)
{
    if(dying)
    {
        if(haslink)
        {
            Link.setEaten(0);
            haslink=false;
        }
        
        if(dmisc9==e9tROPE && dmisc2==e2tBOMBCHU && !fired && q30_out_of_hp(this) && hp>-1000 && wpn>wEnemyWeapons)
        {
            hp=-1000;
//        weapon *ew=new weapon(x,y,z, ewBomb, 0, d->wdp, dir);
            // 2.50.0/2.50.1: the death blast does the enemy's weapon damage.
            weapon *ew=new weapon(x,y,z, wpn, 0, quest_250_before_build29() ? wdp : dmisc4, dir,-1,getUID(),false);
            Ewpns.add(ew);
            q30_shot_fakez(this);

            if(wpn==ewSBomb || wpn==ewBomb)
            {
                ew->step=0;
                ew->id=wpn;
                ew->misc=50;
                ew->clk=48;
            }

            fired=true;
        }
        else if(wpn && wpn!=ewBrang && dmisc2==e2tFIREOCTO)  // Fire Octo
        {
            if(!dummy_bool[0])
            {
                int wpn2 = wpn+dmisc3;

                if(wpn2 <= wEnemyWeapons || wpn2 >= wMax)
                {
                    wpn2=wpn;
                }

                // 2.50.0/2.50.1 fired the burst as type 2, so fireballs home in on Link.
                const int t = quest_250_before_build29() ? 2 : 0;
                const int q30_first = Ewpns.Count();
                dummy_bool[0]=true;
                addEwpn(x,y,z,wpn2,t,dmisc4,up, getUID(),q30_fz_px());
                addEwpn(x,y,z,wpn2,t,dmisc4,down, getUID(),q30_fz_px());
                addEwpn(x,y,z,wpn2,t,dmisc4,left, getUID(),q30_fz_px());
                addEwpn(x,y,z,wpn2,t,dmisc4,right, getUID(),q30_fz_px());
                addEwpn(x,y,z,wpn2,t,dmisc4,l_up, getUID(),q30_fz_px());
                addEwpn(x,y,z,wpn2,t,dmisc4,r_up, getUID(),q30_fz_px());
                addEwpn(x,y,z,wpn2,t,dmisc4,l_down, getUID(),q30_fz_px());
                addEwpn(x,y,z,wpn2,t,dmisc4,r_down, getUID(),q30_fz_px());

                for(int i = q30_first; q30_active() && i < Ewpns.Count(); ++i)
                    q30_weapon_no_pitfall((weapon*)Ewpns.spr(i));     // (2.55/3.0: upstream's never fall in pits)

                sfx(fire_sfx(this,wpn2,true),pan(int(x)));
            }
        }
        
        KillWeapon();
        return Dead(index);
    }
    //vire split
    else if((q30_out_of_hp(this) && dmisc2==e2tSPLIT) || (dmisc2==e2tSPLITHIT && hp>0 && hp<guysbuf[id&0xFFF].hp && !slide() && (sclk&255)<=1))  //Split into enemies
    {
        stop_bgsfx(index);
        int kids = guys.Count();
        int id2=dmisc3;
        
        for(int i=0; i < dmisc4; i++)
        {
//	    if (addenemy(x,y,id2+(guysbuf[id2].family==eeKEESE ? 0 : ((i+1)<<12)),-21-(i%4)))
            // (2.55/3.0's flag 5: they stay in place)
            if(addenemy(x,y,id2+((guysbuf[id2].family==eeKEESE || q30_eflag(5)) ? 0 : (i<<12)),-21-(i%4)))
                ((enemy*)guys.spr(kids+i))->count_enemy = false;
        }
        
        if(itemguy) // Hand down the carried item
        {
            guycarryingitem = guys.Count()-1;
            ((enemy*)guys.spr(guycarryingitem))->itemguy = true;
            itemguy = false;
        }
        
        if(haslink)
        {
            Link.setEaten(0);
            haslink=false;
        }
        
        if(deadsfx > 0 && dmisc2==e2tSPLIT)
            sfx(deadsfx,pan(int(x)));
            
        return true;
    }
    
    if(fading)
    {
        if(++clk4 > 60)
        {
            clk4=0;
            superman=0;
            fading=0;
            
            if(flags2&cmbflag_armos && q30_hz()==0)
                removearmos(x,y);
                
            clk2=0;
            
            newdir();
        }
        else return enemy::animate(index);
    }
    else if(flags2&cmbflag_armos && q30_hz()==0 && clk==0)
        removearmos(x,y);
        
    if(haslink)
    {
        Link.setX(x);
        Link.setY(y);
        ++clk2;
        
        if(clk2==(dmisc8==0 ? 95 : dmisc8))
        {
            switch(dmisc7)
            {
            case e7tEATITEMS:
            {
                for(int i=0; i<q30_items_end(); i++)
                {
                    if(itemsbuf[i].flags&ITEM_EDIBLE)
                        game->set_item(i, false);
                }
                
                break;
            }
            
            case e7tEATMAGIC:
                game->change_dmagic(-1*game->get_magicdrainrate());
                break;
                
            case e7tEATRUPEES:
                game->change_drupy(-1);
                break;
            }
            
            clk2=0;
        }
        
        if((clk&0x18)==8)                                       // stop its animation on the middle frame
            --clk;
    }
    else if(!(wpn==ewBrang && WeaponOut()))  //WeaponOut uses misc
    {
        // Movement engine
        if(clk>=0) switch(id>>12)
            {
            case 0: // Normal movement
            
                /*
                if((dmisc9==e9tLEEVER || dmisc9==e9tZ3LEEVER) && !slide()) //Leever
                {
                  // Overloading clk4 (Tribble clock) here...
                  step=17/100.0;
                  if(clk4<32)    misc=1;
                  else if(clk4<48)    misc=2;
                  else if(clk4<300) { misc=3; step = dstep/100.0; }
                  else if(clk4<316)   misc=2;
                  else if(clk4<412)   misc=1;
                  else if(clk4<540) { misc=0; step=0; }
                  else clk4=0;
                  if(clk4==48) clk=0;
                  hxofs=(misc>=2)?0:1000;
                  if (dmisc9==e9tLEEVER)
                	variable_walk(rate, homing, 0);
                  else
                	variable_walk_8(rate, homing, 4, 0);
                  break;
                }
                */
                if(dmisc9==e9tVIRE || dmisc9==e9tPOLSVOICE) //Vire
                {
                    vire_hop();
                    break;
                }
                else if(dmisc9==e9tROPE) //Rope charge
                {
                    if(!fired && dashing && !stunclk && !watch && !q30_frozenclock)
                    {
                        if(dmisc2==e2tBOMBCHU && LinkInRange(16) && wpn+dmisc3 > wEnemyWeapons) //Bombchu
                        {
				
			    if (  emulation_patches[emu210BOMBCHU] || get_bit(quest_rules,qr_BOMBCHUSUPERBOMB) ) 
			    {
				    hp=-1000;
                            
				    if(wpn+dmisc3 > wEnemyWeapons && wpn+dmisc3 < wMax)
				    {
					weapon *ew=new weapon(x,y,z, wpn+dmisc3, 0, dmisc4, dir,-1,getUID());
					Ewpns.add(ew);
					q30_shot_fakez(this);
					
					if(wpn==ewSBomb || wpn==ewBomb)
					{
					    ew->step=0;
					    ew->id=wpn+dmisc3;
					    ew->misc=50;
					    ew->clk=48;
					}
					
					fired=true;
				    }
				    else
				    {
					weapon *ew=new weapon(x,y,z, wpn, 0, dmisc4, dir,-1,getUID());
					Ewpns.add(ew);
					q30_shot_fakez(this);
					
					if(wpn==ewSBomb || wpn==ewBomb)
					{
					    ew->step=0;
					    ew->id=wpn;
					    ew->misc=50;
					    ew->clk=48;
					}
					
					fired=true;
				    }
			    }
			    
			    else
			    {
				    hp=-1000;
				    
				    int wpn2;
				    if(wpn+dmisc3 > wEnemyWeapons && wpn+dmisc3 < wMax)
					wpn2=wpn;
				    else
					wpn2=wpn;
				    
				    weapon *ew=new weapon(x,y,z, wpn2, 0, dmisc4, dir,-1,getUID());
				    Ewpns.add(ew);
				    q30_shot_fakez(this);
				    
				    if(wpn2==ewSBomb || wpn2==ewBomb)
				    {
					ew->step=0;
					ew->id=wpn2;
					ew->misc=50;
					ew->clk=48;
				    }
				    
				    fired=true;
			    }
                        }
                    }
                    
                    charge_attack();
                    break;
                }
                /*
                 * Boomerang-throwers have a halt count of 1
                 * Zols have a halt count of (zc_game_rand()&7)<<4
                 * Gels have a halt count of ((zc_game_rand()&7)<<3)+2
                 * Everything else has 48
                 */
                else
                {
                    if(wpn==ewBrang) // Goriya
                    {
                        halting_walk(rate,homing,0,hrate, 1);
                    }
                    else if(dmisc9==e9tNORMAL && wpn==0)
                    {
                        if(dmisc2==e2tSPLITHIT) // Zol
                        {
                            halting_walk(rate,homing,0,hrate,(zc_game_rand()&7)<<4);
                        }
                        else if(frate<=8 && starting_hp==1) // Gel
                        {
                            halting_walk(rate,homing,0,hrate,((zc_game_rand()&7)<<3)+2);
                        }
                        else // Other
                        {
                            halting_walk(rate,homing,0,hrate, 48);
                        }
                    }
                    else // Other
                    {
                        halting_walk(rate,homing,0,hrate, 48);
                    }
                }
                
                //if not in midair, and Link's swinging sword is nearby, jump.
                /*if (dmisc9==e9tZ3STALFOS && z==0 && (!(q30_sideview_gravity(tmpscr)) || !_walkflag(x,y+16,0))
                  && Link.getAttackClk()==5 && Link.getAttack()==wSword && distance(x,y,Link.getX(),Link.getY())<32)
                    {
                      facelink(false);
                      sclk=16+((dir^1)<<8);
                	fall=-FEATHERJUMP;
                      sfx(WAV_ZN1JUMP,pan(int(x)));
                    }*/
                break;
                
                // Following cases are for just after creation-by-splitting.
            case 1:
                if(misc==1)
                {
                    dir=up;
                    step=8;
                }
                
                if(misc<=2)
                {
                    move(step);
                    
                    if(!canmove(dir,(fix)0,0))
                        dir=down;
                }
                
                if(misc==3)
                {
                    if(canmove(right,(fix)16,0))
                        x+=16;
                }
                
                ++misc;
                break;
                
            case 2:
                if(misc==1)
                {
                    dir=down;
                    step=8;
                }
                
                if(misc<=2)
                {
                    move(step);
                    /*
                              if(!canmove(dir,(fix)0,0))
                                dir=up;
                    */
                }
                
                if(misc==3)
                {
                    if(canmove(left,(fix)16,0))
                        x-=16;
                }
                
                ++misc;
                break;
                
            default:
                if(misc==1)
                {
                    dir=(zc_game_rand()%4);
                    step=8;
                }
                
                if(misc<=2)
                {
                    move(step);
                    
                    if(!canmove(dir,(fix)0,0))
                        dir=dir^1;
                }
                
                if(misc==3)
                {
                    if(dir >= left && canmove(dir,(fix)16,0))
                        x+=(dir==left ? -16 : 16);
                }
                
                ++misc;
                break;
            }
            
        if(id>>12 && misc>=4) //recently spawned by a split enemy
        {
            id&=0xFFF;
            step = dstep/100.0;
            
            if(x<32) x=32;
            
            if(x>208) x=208;
            
            if(y<32) y=32;
            
            if(y>128) y=128;
            
            misc=3;
        }
    }
    else
    {
        //sfx(wpnsfx(wpn),pan(int(x)));
        if(clk2>2) clk2--;
    }
    
    // Fire Zol
    if(wpn && dmisc1==e1tEACHTILE && clk2==1 && !hclk)
    {
        addEwpn(x,y,z,wpn,0,wdp,dir, getUID(),q30_fz_px());
        sfx(fire_sfx(this,wpn),pan(int(x)));
        
        int i=Ewpns.Count()-1;
        weapon *ew = (weapon*)(Ewpns.spr(i));
        
        if(wpn==ewFIRETRAIL && wpnsbuf[ewFIRETRAIL].frames>1)
        {
            ew->aframe=zc_game_rand()%wpnsbuf[ewFIRETRAIL].frames;
            ew->tile+=ew->aframe;
        }
    }
    // Goriya
    else if(wpn==ewBrang && clk2==1 && sclk==0 && !stunclk && !q30_frozenclock && !watch && wpn && !WeaponOut())
    {
        misc=index+100;
        Ewpns.add(new weapon(x,y-q30_fz(),z,wpn,misc,wdp,dir, -1,getUID(),false));
        ((weapon*)Ewpns.spr(Ewpns.Count()-1))->dummy_bool[0]=false;
        
        if(dmisc1==2)
        {
            int ndir=dir;
            
            if(Link.x-x==0)
            {
                ndir=(Link.y+8<y)?up:down;
            }
            else //turn to face Link
            {
                double ddir=zc_atan2(double(y-(Link.y)),double(Link.x-x));
                
                if((ddir<=(((-2)*PI)/8))&&(ddir>(((-6)*PI)/8)))
                {
                    ndir=down;
                }
                else if((ddir<=(((2)*PI)/8))&&(ddir>(((-2)*PI)/8)))
                {
                    ndir=right;
                }
                else if((ddir<=(((6)*PI)/8))&&(ddir>(((2)*PI)/8)))
                {
                    ndir=up;
                }
                else
                {
                    ndir=left;
                }
            }
            
            ((weapon*)Ewpns.spr(Ewpns.Count()-1))->dummy_bool[0]=true;
            
            if(canmove(ndir))
            {
                dir=ndir;
            }
        }
    }
    else if((clk2==16 || dmisc1==e1tCONSTANT) &&  dmisc1!=e1tEACHTILE && wpn && wpn!=ewBrang && sclk==0 && !stunclk && !q30_frozenclock && !watch)
        switch(dmisc1)
        {
        case e1tCONSTANT: //Deathnut
        {
            // Overloading clk5 (Like Like clock) to avoid making another clock just for this attack...
            if(clk5>64)
            {
                clk5=0;
                fired=false;
            }
            
            clk5+=(zc_game_rand()&3);
            
            if((clk5>24)&&(clk5<52))
            {
                tile+=20;                                         //firing
                
                if(!fired&&(clk5>=38))
                {
                    Ewpns.add(new weapon(x,y,z, wpn, 0, wdp, dir, -1,getUID(),false));
                    q30_shot_fakez(this);
                    sfx(fire_sfx(this,wpn),pan(int(x)));
                    fired=true;
                }
            }
            
            break;
        }
        
        case e1tFIREOCTO: //Fire Octo
            timer=zc_game_rand()%50+50;
            break;
            
        default:
            FireWeapon();
            break;
        }
        
    /* Fire again if:
     * - clk2 about to run out
     * - not already double-firing (dmisc1 is 1)
     * - not carrying Link
     * - one in 0xF chance
     */
    if(clk2==1 && (multishot < dmisc6) && dmisc1 != e1tEACHTILE && !haslink && !(zc_game_rand()&15))
    {
#if 1
        newdir(rate, homing, grumble);
#else
        dir^=2;
#endif
        clk2=28;
        ++multishot;
    }
    
    if(clk2==0)
    {
        multishot = 0;
    }
    
    if(timer)  //Fire Octo
    {
        clk2=15; //this keeps the octo in place until he's done firing
        
        if(!(timer%4))
        {
            FireBreath(false);
        }
        
        --timer;
    }
    
    if(dmisc2==e2tTRIBBLE)
        ++clk4;
        
    if(clk4==(dmisc5 ? dmisc5 : 256) && (dmisc2==e2tTRIBBLE) && dmisc3 && dmisc4)
    {
        int kids = guys.Count();
        int id2=dmisc3; 
	
        
        for(int i=0; i<dmisc4; i++)
        {
            if(addenemy(x,y,id2,-24))
            {
                if(itemguy) // Hand down the carried item
                {
                    guycarryingitem = guys.Count()-1;
                    ((enemy*)guys.spr(guycarryingitem))->itemguy = true;
                    itemguy = false;
                }
                
                ((enemy*)guys.spr(kids+i))->count_enemy = false;
            }
        }
        
        if(haslink)
        {
            Link.setEaten(0);
            haslink=false;
        }
        
        stop_bgsfx(index);
        return true;
    }
    
    return enemy::animate(index);
}

void eStalfos::draw(BITMAP *dest)
{
    /*if ((dmisc9==e9tLEEVER || dmisc9==e9tZ3LEEVER) && misc<=0) //Submerged
    {
      clk4--; //Kludge
      return;
    }*/
    
    /*if ((dmisc9==e9tLEEVER || dmisc9==e9tZ3LEEVER) && misc>1)
    {
      cs = dcset;
    }*/
    update_enemy_frame();
    
    if((dmisc2==e2tBOMBCHU)&&dashing)
    {
        tile+=20;
    }
    
    enemy::draw(dest);
}

void eStalfos::drawshadow(BITMAP *dest, bool translucent)
{
    int tempy=yofs;
    
    /*
      if (clk6 && dir>=left && !get_bit(quest_rules,qr_ENEMIESZAXIS)) {
        flip = 0;
        int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
          (clk/(frate/4)):((clk>=(frate>>1))?1:0);
        shadowtile = q30_shadow_tile(iwShadow)+f2;
        yofs+=q30_tile16((int)y+17)-y;
        yofs+=8;
      }
    */
    if((dmisc9 == e9tPOLSVOICE || dmisc9==e9tVIRE) && !get_bit(quest_rules,qr_ENEMIESZAXIS))
    {
        flip = 0;
        int fdiv = frate/4;
        int efrate = fdiv == 0 ? 0 : clk/fdiv;
        
        int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
               efrate:((clk>=(frate>>1))?1:0);
        shadowtile = q30_shadow_tile(iwShadow);
        
        if(get_bit(quest_rules,qr_NEWENEMYTILES))
        {
            shadowtile+=f2;
        }
        else
        {
            shadowtile+=f2?1:0;
        }
        
        yofs+=shadowdistance;
        yofs+=8;
    }

    // 2.55/3.0: a jumping Pols Voice or Vire has a shadow with the Z axis too (qr_POLVIRE_NO_SHADOW off)
    if((dmisc9 == e9tPOLSVOICE || dmisc9==e9tVIRE) && !q30_version_rule(338))
    {
        flip = 0;
        const int fdiv = frate/4;
        const int efrate = fdiv == 0 ? 0 : clk/fdiv;
        shadowtile = q30_shadow_tile(iwShadow) + (get_bit(quest_rules,qr_NEWENEMYTILES) ? efrate : clk>=(frate>>1) ? 1 : 0);
    }
    
    enemy::drawshadow(dest, translucent);
    yofs=tempy;
}

int eStalfos::takehit(weapon *w)
{
    int wpnId = w->id;
    int wpnDir = w->dir;
    
    if(wpnId==wHammer && shield && (flags & guy_bkshield)
            && ((flags&inv_front && wpnDir==(dir^down)) || (flags&inv_back && wpnDir==(dir^up))
                || (flags&inv_left && wpnDir==(dir^left)) || (flags&inv_right && wpnDir==(dir^right))))
    {
        shield = false;
        flags &= ~(inv_left|inv_right|inv_back|inv_front);
        
        if(get_bit(quest_rules,qr_BRKNSHLDTILES))
            o_tile=s_tile;
    }
    
    int ret = enemy::takehit(w);
    
    if(sclk && dmisc2==e2tSPLITHIT)
        sclk+=128;
        
    return ret;
}

// 2.55/3.0: whether a dashing Rope goes 1 pixel a frame faster than it walks (upstream's
// qr_ROPE_ENEMIES_SPEED_NOT_CONFIGURABLE, 486, on for quests from before its attribute 10 set the
// dash's speed: compat rules before 81 in a 3.0 quest, 2.55 before 2.55.6)
static bool q30_rope_speed_fixed()
{
    extern int q255_header_version[3];
    const int *v = q255_header_version;

    if(q30_quest_rule(486))
        return true;

    if(v[0] >= 3)
        return q255_compat_rule_version < 81;

    return v[0] < 2 || v[1] < 55 || (v[1] == 55 && v[2] < 6);
}

void eStalfos::charge_attack()
{
    if(slide())
        return;
        
    if(clk<0 || dir<0 || stunclk || watch || ceiling || q30_frozenclock)
        return;
        
    if(clk3<=0)
    {
        fix_coords(true);
        
        if(!dashing)
        {
            int ldir = lined_up(7,false);
            
            if(ldir!=-1 && canmove(ldir))
            {
                dir=ldir;
                dashing=true;
                step=(dstep/100.0)+1;

                if(q30_active() && dmisc10 > 0 && !q30_rope_speed_fixed())
                    step=dmisc10/100.0;
            }
            else newdir(4,0,0);
        }
        
        if(!canmove(dir))
        {
            step=dstep/100.0;
            newdir();
            dashing=false;
        }
        
        fix div = step;
        
        if(div == 0)
            div = 1;
            
        clk3=(int)(16.0/div);
        return;
    }
    
    move(step);
    --clk3;
}

void eStalfos::vire_hop()
{
    if(dmisc9!=e9tPOLSVOICE)
    {
        if(sclk!=0) //Vires with split on hit, only! -Z
	{
            if (dmisc2==e2tSPLITHIT) return;
	}
    }
    else sclk=0;
    
    if(clk<0 || dying || stunclk || watch || ceiling || q30_frozenclock)
        return;
        
    int jump_width;
    int jump_height;
    
    if(dmisc9==e9tPOLSVOICE)
    {
        jump_width=2;
        jump_height=27;
    }
    else
    {
        jump_width=1;
        jump_height=16;
    }

    if(q30_active() && dmisc10>0)       // (2.55/3.0: attribute 10, how high it jumps)
        jump_height=dmisc10;
    
    y=floor_y;
    
    if(clk3<=0)
    {
        fix_coords();
        
        //z=0;
        //if we're not in the middle of a jump or if we can't complete the current jump in the current direction
        if(clk2<=0 || !canmove(dir,(fix)1,spw_floater) || (q30_sideview_gravity(tmpscr) && ON_SIDEPLATFORM))
            newdir(rate,homing,dmisc9==e9tPOLSVOICE ? spw_floater : spw_none);
            
        if(clk2<=0)
        {
            //z=0;
            if(!canmove(dir,(fix)2,spw_none) || m_walkflag(x,y,spw_none) || (zc_game_rand()&15)>=hrate)
                clk2=(wpn==ewBrang ? 1 : 16*jump_width/step);
        }
        
        if(dmisc9!=e9tPOLSVOICE && dir>=left) //if we're moving left or right
        {
            clk2=16*jump_width/step;
        }
        
        clk3=int(16.0/step);
    }
    
    --clk3;
    
    if(dmisc9==e9tPOLSVOICE || clk2>0)
        move(step);
        
    floor_y=y;
    clk2--;
    
    //if we're in the middle of a jump
    if(clk2>0 && (dir>=left || dmisc9==e9tPOLSVOICE))
    {
        int h = fixtoi(fixsin(itofix(clk2*128*step/(16*jump_width)))*jump_height);
        
        if(get_bit(quest_rules,qr_ENEMIESZAXIS) && !(q30_sideview_gravity(tmpscr)))
        {
            if(q30_uses_fakez(this))
                fakez=long(h)*10000;
            else
                z=h;
        }
        else
        {
            //y+=fixtoi(fixsin(itofix((clk2+1)*128*step/(16*jump_width)))*jump_height);
            //y-=h;
            y=floor_y-h;
            shadowdistance=h;
        }
    }
    else
        shadowdistance = 0;
}

void eStalfos::eatlink()
{
    if(!haslink && Link.getEaten()==0 && Link.getAction() != hopping && Link.getAction() != swimming)
    {
        haslink=true;
        y=floor_y;
        z=0;
        
        if(Link.isSwimming())
        {
            Link.setX(x);
            Link.setY(y);
        }
        else
        {
            x=Link.getX();
            y=Link.getY();
        }
        
        clk2=0;
    }
}

bool eStalfos::WeaponOut()
{
    for(int i=0; i<Ewpns.Count(); i++)
    {
        if(((weapon*)Ewpns.spr(i))->parentid==getUID() && Ewpns.spr(i)->id==ewBrang)
        {
            return true;
        }
        
        /*if (bgsfx > 0 && guys.idCount(id) < 2) // count self
          stop_sfx(bgsfx);
        */
    }
    
    return false;
}

void eStalfos::KillWeapon()
{
    for(int i=0; i<Ewpns.Count(); i++)
    {
        if(((weapon*)Ewpns.spr(i))->type==misc && Ewpns.spr(i)->id==ewBrang)
        {
            //only kill this Goriya's boomerang -DD
            if(((weapon *)Ewpns.spr(i))->parentid == getUID())
            {
                Ewpns.del(i);
            }
        }
    }
    
    if(wpn==ewBrang && !Ewpns.idCount(ewBrang))
    {
        stop_sfx(WAV_BRANG);
    }
}

void eStalfos::break_shield()
{
    if(!shield)
        return;
        
    flags&=~(inv_front | inv_back | inv_left | inv_right);
    shield=false;
    
    if(get_bit(quest_rules,qr_BRKNSHLDTILES))
        o_tile=s_tile;
}

eKeese::eKeese(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    dir=(zc_game_rand()&7)+8;
    step=0;
    movestatus=1;

    if(q30_active())    // 2.55/3.0 (upstream): a keese's starting step (attribute 19), and style 2 starts flying
    {
        if(dmisc1 != 1 && q30_dmisc[3] > 0)
            step = q30_dmisc[3]/100.0;

        if(dmisc1 == 2)
            movestatus=2;
    }
    c=0;
    hxofs=2;
    hxsz=12;
    hyofs=4;
    hysz=8;
    clk4=0;
    //nets;
    dummy_int[1]=0;
}

bool eKeese::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(q30_active())    // 2.55/3.0 (upstream): attribute 1 is 1 for a bat; the pause, speed-up rate and step from attributes 16-18
    {
        if(dmisc1 == 1)
            floater_walk(rate,hrate,dstep/100,(fix)0,10,q30_dmisc[0],q30_dmisc[1]);
        else if(q30_dmisc[2])
            floater_walk(rate,hrate,dstep/100,fix(q30_dmisc[2]/100.0),-1,q30_dmisc[0],q30_dmisc[1]);
        else
            floater_walk(rate,hrate,dstep/100,dstep/1000,10,q30_dmisc[0],q30_dmisc[1]);
    }
    else if(dmisc1)
    {
        floater_walk(rate,hrate,dstep/100,(fix)0,10,0,0);
    }
    else
    {
        floater_walk(rate,hrate,dstep/100,dstep/1000,10,120,16);
    }
    
    if(dmisc2 == e2tKEESETRIB)
    {
        if(++clk4==((q30_active() && q30_dmisc[4]>0) ? q30_dmisc[4] : 256))     // (2.55/3.0: attribute 20)
        {
            if(!m_walkflag(x,y,0))
            {
                int kids = guys.Count();
                bool success = false;
                int id2=dmisc3;
	
		
                success = 0 != addenemy((fix)x,(fix)y,id2,-24);
                
                if(success)
                {
                    if(itemguy) // Hand down the carried item
                    {
                        guycarryingitem = guys.Count()-1;
                        ((enemy*)guys.spr(guycarryingitem))->itemguy = true;
                        itemguy = false;
                    }
                    
                    ((enemy*)guys.spr(kids))->count_enemy = count_enemy;
                }
                
                stop_bgsfx(index);
                return true;
            }
            else
            {
                clk4=0;
            }
        }
    }
    // Keese Tribbles stay on the ground, so there's no problem when they transform.
    else if(get_bit(quest_rules,qr_ENEMIESZAXIS) && !(q30_sideview_gravity(tmpscr)))
    {
        const fix q30_oz=z;
        z=int(step/(dstep/100.0));
        // Some variance in keese flight heights when away from Link
        if(q30_version_rule(337))   // qr_OLD_KEESE_Z_AXIS
            z+=int(step*zc_max(0,(distance(x,y,LinkX(),LinkY())-128)/10));
        else
            z+=int(step*zc_max(0,(distance(x,y,LinkX(),LinkY())-40)/4));

        if(q30_uses_fakez(this))    // (the same height, as FakeZ)
        {
            fakez=long(int(z))*10000;
            z=q30_oz;
        }
    }
    
    return enemy::animate(index);
}

void eKeese::drawshadow(BITMAP *dest, bool translucent)
{
    int tempy=yofs;
    flip = 0;
    shadowtile = q30_shadow_tile(iwShadow)+posframe;
    yofs+=8;
    
    if(!get_bit(quest_rules,qr_ENEMIESZAXIS))
        yofs+=int(step/(dstep/1000.0));
        
    enemy::drawshadow(dest, translucent);
    yofs=tempy;
}

void eKeese::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

eWizzrobe::eWizzrobe(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
//  switch(d->misc1)
    switch(dmisc1)
    {
    case 0:
        hxofs=1000;
        fading=fade_invisible;
        // Set clk to just before the 'reappear' threshold
        clk=zc_min(clk+(146+zc_max(0,dmisc5))+14,(146+zc_max(0,dmisc5))-1);
        break;
        
    default:
        dir=(loadside==right)?right:left;
        misc=-3;
        break;
    }
    
    //netst+2880;
    charging=false;
    firing=false;
    fclk=0;
    
    if(!dmisc1) frate=1200+146; //1200 = 20 seconds
}

// 1.92 and 2.10 quests: every teleporting Wizzrobe but the red one appears at a random
// spot facing Link. Their spot test also let through any spot at least 32 px above or
// below Link, walkable or not; later versions require a walkable spot either way.
static bool wizzrobe_spot_ok(fix wx, fix wy)
{
    const bool open  = !m_walkflag(wx,wy,spw_door);
    const bool far_x = abs(wx-Link.getX())>=32;
    const bool far_y = abs(wy-Link.getY())>=32;
    return quest_192_210() ? ((open && far_x) || far_y) : (open && (far_x || far_y));
}

bool eWizzrobe::animate(int index)
{
    if(dying)
    {
        return Dead(index);
    }
    
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(dmisc1) // Floating
    {
        wizzrobe_attack();
    }
    else // Teleporting
    {
        if(watch || (stunclk && !q30_version_rule(326)))   // (2.55/3.0: stunning one stops it, qr_WIZZROBES_DONT_OBEY_STUN off)
        {
            fading=0;
            hxofs=0;
        }
        else switch(clk)
            {
            case 0:
                if(!dmisc2)
                {
		    // Wizzrobe Misc4 controls whether wizzrobes can teleport on top of solid combos,
		    // but should not appear on dungeon walls.	
		    if ( quest_header_zelda_version <= 0x190 ) place_on_axis(true, false); //1.84, and probably 1.90 wizzrobes should NEVER appear in dungeon walls.-Z (1.84 confirmed, 15th January, 2019 by Chris Miller).
                    else if ( (quest_192_210() && (id&0xFFF) != eWIZ1) || q30_eflag(5) ) // 1.92/2.10: all but the red one; 2.55/3.0: flag 5
		    {
			    //2.10 Windrobe
			    //randomise location and face Link
			int t=0;
			bool placed=false;
                    
			while(!placed && t<160)
			{
				if(isdungeon())
				{
					x=((zc_game_rand()%12)+2)*16;
					y=((zc_game_rand()%7)+2)*16;
				}
				else
				{
					x=((zc_game_rand()%14)+1)*16;
					y=((zc_game_rand()%9)+1)*16;
				}
                        
				if(q30_home_place(this) && wizzrobe_spot_ok(x,y))
				{
					placed=true;
				}
                        
				++t;
			}
                    
			if(abs(x-Link.getX())<abs(y-Link.getY()))
			{
				if(y<Link.getY())
				{
					dir=down;
				}
				else
				{
					dir=up;
				}
			}
			else
			{
				if(x<Link.getX())
				{
					dir=right;
				}
				else
				{
					dir=left;
				}
			}
                    
			if(!placed)                                       // can't place him, he's gone
				return true;
                
			    
			//wizzrobe_attack(); //COmplaint about 2.10 Windrobes not behaving as they did in 2.10. Let's try it this way. -Z
			//wizzrobe_attack_for_real(); //doing this makes them fire twice. The rest is correct.
		    }
		    else place_on_axis(true, dmisc4!=0);
                }
                else
                {
                    int t=0;
                    bool placed=false;
                    
                    while(!placed && t<160)
                    {
                        if(isdungeon())
                        {
                            x=((zc_game_rand()%12)+2)*16;
                            y=((zc_game_rand()%7)+2)*16;
                        }
                        else
                        {
                            x=((zc_game_rand()%14)+1)*16;
                            y=((zc_game_rand()%9)+1)*16;
                        }
                        
                        if(q30_home_place(this) && wizzrobe_spot_ok(x,y))
                        {
                            placed=true;
                        }
                        
                        ++t;
                    }
                    
                    if(abs(x-Link.getX())<abs(y-Link.getY()))
                    {
                        if(y<Link.getY())
                        {
                            dir=down;
                        }
                        else
                        {
                            dir=up;
                        }
                    }
                    else
                    {
                        if(x<Link.getX())
                        {
                            dir=right;
                        }
                        else
                        {
                            dir=left;
                        }
                    }
                    
                    if(!placed)                                       // can't place him, he's gone
                        return true;
                }
                
                fading=fade_flicker;
                hxofs=0;
                break;
                
            case 64:
                fading=0;
                charging=true;
                break;
                
            case 73:
                charging=false;
                firing=40;
                break;
                
            case 83:
                wizzrobe_attack_for_real();
                break;
                
            case 119:
                firing=false;
                charging=true;
                break;
                
            case 128:
                fading=fade_flicker;
                charging=false;
                break;
                
            case 146:
                fading=fade_invisible;
                hxofs=1000;
                
                //Fall through
            default:
                if(clk>=(146+zc_max(0,dmisc5)))
                    clk=-1;
                    
                break;
            }
    }
    
    return enemy::animate(index);
}


void eWizzrobe::wizzrobe_attack_for_real()
{
    if(wpn==0)  // Edited enemies
        return;
        
    if(dmisc2 == 0)  //normal weapon
    {
        addEwpn(x,y,z,wpn,0,wdp,dir,getUID(),q30_fz_px());
        sfx(fire_sfx_or(this,WAV_WAND),pan(int(x)));
    }
    else if(dmisc2 == 1) // ring of fire
    {
        const int q30_first = Ewpns.Count();
        addEwpn(x,y,z,wpn,0,wdp,up,getUID(),q30_fz_px());
        addEwpn(x,y,z,wpn,0,wdp,down,getUID(),q30_fz_px());
        addEwpn(x,y,z,wpn,0,wdp,left,getUID(),q30_fz_px());
        addEwpn(x,y,z,wpn,0,wdp,right,getUID(),q30_fz_px());
        addEwpn(x,y,z,wpn,0,wdp,l_up,getUID(),q30_fz_px());
        addEwpn(x,y,z,wpn,0,wdp,r_up,getUID(),q30_fz_px());
        addEwpn(x,y,z,wpn,0,wdp,l_down,getUID(),q30_fz_px());
        addEwpn(x,y,z,wpn,0,wdp,r_down,getUID(),q30_fz_px());

        for(int i = q30_first; q30_active() && i < Ewpns.Count(); ++i)
            q30_weapon_no_pitfall((weapon*)Ewpns.spr(i));     // (2.55/3.0: upstream's never fall in pits)

	// 2.55/3.0 (upstream): the enemy's fire sound, or for data older than v51 the fire sound before
	// the weapon's own (with qr_8WAY_SHOT_SFX_DEP, the fire sound again; arrows have none of their own)
	if(q30_active() && q255_guys_version < 51) sfx(WAV_FIRE,pan(int(x)));

	if(q30_active() && q255_guys_version >= 51) sfx(fire_sfx(this,wpn),pan(int(x)));
	else if(q30_active() && (q30_quest_rule(277) || wpn == ewArrow)) sfx(WAV_FIRE,pan(int(x)));
	else if (  emulation_patches[emu8WAYSHOTSFX] ) sfx(WAV_FIRE,pan(int(x))); 
	else
	{
		switch(wpn)
		{
			case ewFireball: sfx(40,pan(int(x))); break;
				
			case ewArrow: sfx(1,pan(int(x))); break; //Ghost.zh has 0?
			case ewBrang: sfx(4,pan(int(x))); break; //Ghost.zh has 0?
			case ewSword: sfx(20,pan(int(x))); break; //Ghost.zh has 0?
			case ewRock: sfx(51,pan(int(x))); break;
			case ewMagic: sfx(32,pan(int(x))); break;
			case ewBomb: sfx(3,pan(int(x))); break; //Ghost.zh has 0?
			case ewSBomb: sfx(3,pan(int(x))); break; //Ghost.zh has 0?
			case ewLitBomb: sfx(21,pan(int(x))); break; //Ghost.zh has 0?
			case ewLitSBomb:  sfx(21,pan(int(x))); break; //Ghost.zh has 0?
			case ewFireTrail:  sfx(13,pan(int(x))); break;
			case ewFlame: sfx(13,pan(int(x))); break;
			case ewWind: sfx(32,pan(int(x))); break;
			case ewFlame2: sfx(13,pan(int(x))); break;
			case ewFlame2Trail: sfx(13,pan(int(x))); break;
			case ewIce: sfx(44,pan(int(x))); break;
			case ewFireball2: sfx(40,pan(int(x))); break; //fireball (rising)
			default: sfx(WAV_FIRE,pan(int(x)));  break;
			
		}
	}
    }
    else if(dmisc2==2 && q30_active())  // (2.55/3.0: up to attribute 6 at once, or 3, and attribute 7 in all)
    {
        if(q30_summon_enemy(this,dmisc3,dmisc6 ? dmisc6 : 3,dmisc7 ? dmisc7 : 41,true))
            sfx(fire_sfx_or(this,WAV_FIRE),pan(int(x)));
    }
    else if(dmisc2==3 && q30_active())
    {
        if(q30_summon_layered_enemies(this,dmisc6 ? dmisc6 : 3,dmisc7 ? dmisc7 : 201,true))
            sfx(fire_sfx_or(this,get_bit(quest_rules,qr_MORESOUNDS) ? WAV_ZN1SUMMON : WAV_FIRE),pan(int(x)));
    }
    else if(dmisc2==2)  // summons specific enemy
    {
        int bc=0;
        
        for(int gc=0; gc<guys.Count(); gc++)
        {
            if((((enemy*)guys.spr(gc))->id) == dmisc3)
            {
                ++bc;
            }
        }
        
        if(bc<=40)
        {
            int kids = guys.Count();
            int bats=(zc_game_rand()%3)+1;
            
            for(int i=0; i<bats; i++)
            {
                // Summon bats (or anything)
                if(addenemy(x,y,dmisc3,-10))
                {
                    ((enemy*)guys.spr(kids+i))->count_enemy = false;
                }
            }
            
            sfx(fire_sfx_or(this,WAV_FIRE),pan(int(x)));
        }
    }
    else if(dmisc2==3)  //summon from layer
    {
        if(count_layer_enemies()==0)
        {
            return;
        }
        
        int kids = guys.Count();
        
        if(kids<200)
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
                    
                    if(!m_walkflag(x2,y2,0) && (abs(x2-Link.getX())>=32 || abs(y2-Link.getY())>=32))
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
    }
}


void eWizzrobe::wizzrobe_attack()
{
    if(clk<0 || dying || stunclk || watch || ceiling || q30_frozenclock)
        return;
        
    if(clk3<=0 || ((clk3&31)==0 && !canmove(dir,(fix)1,spw_door) && !misc))
    {
        fix_coords();
        
        switch(misc)
        {
        case 1:                                               //walking
            if(!m_walkflag(x,y,spw_door))
                misc=0;
            else
            {
                clk3=16;
                
                if(!canmove(dir,(fix)1,spw_wizzrobe))
                {
                    wizzrobe_newdir(0);
                }
            }
            
            break;
            
        case 2:                                               //phasing
        {
            int jx=x;
            int jy=y;
            int jdir=-1;
            
            switch(zc_game_rand()&7)
            {
            case 0:
                jx-=32;
                jy-=32;
                jdir=15;
                break;
                
            case 1:
                jx+=32;
                jy-=32;
                jdir=9;
                break;
                
            case 2:
                jx+=32;
                jy+=32;
                jdir=11;
                break;
                
            case 3:
                jx-=32;
                jy+=32;
                jdir=13;
                break;
            }
            
            if(jdir>0 && jx>=32 && jx<=208 && jy>=32 && jy<=128)
            {
                misc=3;
                clk3=32;
                dir=jdir;
                break;
            }
        }
        
        case 3:
            dir&=3;
            misc=0;
            
        case 0:
            wizzrobe_newdir(64);
            
        default:
            if(!canmove(dir,(fix)1,spw_door))
            {
                if(canmove(dir,(fix)15,spw_wizzrobe))
                {
                    misc=1;
                    clk3=16;
                }
                else
                {
                    wizzrobe_newdir(64);
                    misc=0;
                    clk3=32;
                }
            }
            else
            {
                clk3=32;
            }
            
            break;
        }
        
        if(misc<0)
            ++misc;
    }
    
    --clk3;
    
    switch(misc)
    {
    case 1:
    case 3:
        step=1.0;
        break;
        
    case 2:
        step=0;
        break;
        
    default:
        step=0.5;
        break;
        
    }
    
    move(step);
    
//  if(d->misc1 && misc<=0 && clk3==28)
    if(dmisc1 && misc<=0 && clk3==28)
    {
        if(dmisc2 != 1)
        {
            if(lined_up(8,false) == dir)
            {
//        addEwpn(x,y,z,wpn,0,wdp,dir,getUID());
//        sfx(WAV_WAND,pan(int(x)));
                wizzrobe_attack_for_real();
                fclk=30;
            }
        }
        else
        {
            if((zc_game_rand()%500)>=400)
            {
                wizzrobe_attack_for_real();
                fclk=30;
            }
        }
    }
    
    if(misc==0 && (zc_game_rand()&127)==0)
        misc=2;
        
    if(misc==2 && clk3==4)
        fix_coords();
        
    if(!(charging||firing))                               //should never be charging or firing for these wizzrobes
    {
        if(fclk>0)
        {
            --fclk;
        }
    }
    
}

void eWizzrobe::wizzrobe_newdir(int homing)
{
    // Wizzrobes shouldn't move to the edge of the screen;
    // if they're already there, they should move toward the center
    if(x<32)
        dir=right;
    else if(x>=224)
        dir=left;
    else if(y<32)
        dir=down;
    else if(y>=144)
        dir=up;
    else
        newdir(4,homing,spw_wizzrobe);
}

void eWizzrobe::draw(BITMAP *dest)
{
//  if(d->misc1 && (misc==1 || misc==3) && (clk3&1) && hp>0 && !watch && !stunclk)                          // phasing
    if(dmisc1 && (misc==1 || misc==3) && (clk3&1) && hp>0 && !watch && !stunclk)                          // phasing
        return;
        
    int tempint=dummy_int[1];
    bool tempbool1=dummy_bool[1];
    bool tempbool2=dummy_bool[2];
    dummy_int[1]=fclk;
    dummy_bool[1]=charging;
    dummy_bool[2]=firing;
    update_enemy_frame();
    dummy_int[1]=tempint;
    dummy_bool[1]=tempbool1;
    dummy_bool[2]=tempbool2;
    enemy::draw(dest);
}

/*********************************/
/**********   Bosses   ***********/
/*********************************/

eDodongo::eDodongo(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    fading=fade_flash_die;
    //nets+5120;
    
    if(dir==down&&y>=128)
    {
        dir=up;
    }
    
    if(dir==right&&x>=208)
    {
        dir=left;
    }
}

bool eDodongo::animate(int index)
{
    if(dying)
    {
        return Dead(index);
    }
    
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(clk2)                                                  // ate a bomb
    {
        if(--clk2==0)
            hp-=misc;                                             // store bomb's power in misc
    }
    else
        constant_walk(rate,homing,spw_clipright);
        
    hxsz = (dir<=down) ? 16 : 32;
    //    hysz = (dir>=left) ? 16 : 32;
    
    return enemy::animate(index);
}

void eDodongo::draw(BITMAP *dest)
{
    tile=o_tile;
    
    if(clk<0)
    {
        enemy::draw(dest);
        return;
    }
    
    update_enemy_frame();
    enemy::draw(dest);
    
    if(dummy_int[1]!=0)  //additional tiles
    {
        tile+=dummy_int[1]; //second tile is previous tile
        xofs-=16;           //new xofs change
        enemy::draw(dest);
        xofs+=16;
    }
    
}

int eDodongo::takehit(weapon *w)
{
    int wpnId = w->id;
    int power = w->power;
    int wpnx = w->x;
    int wpny = w->y;
    
    if(dying || clk<0 || clk2>0 || (superman && !(superman>1 && wpnId==wSBomb)))
        return 0;
        
    switch(wpnId)
    {
    case wPhantom:
        return 0;
        
    case wFire:
    case wBait:
    case wWhistle:
    case wWind:
    case wSSparkle:
    case wFSparkle:
        return 0;
        
    case wLitBomb:
    case wLitSBomb:
        if(abs(wpnx-((dir==right)?x+16:x)) > 7 || abs(wpny-y) > 7)
            return 0;
            
        clk2=96;
        misc=power;
        
        if(wpnId==wLitSBomb)
            item_set=isSBOMB100;
            
        return 1;
        
    case wBomb:
    case wSBomb:
        if(abs(wpnx-((dir==right)?x+16:x)) > 8 || abs(wpny-y) > 8)
            return 0;
            
        stunclk=160;
        misc=wpnId;                                           // store wpnId
        return 1;
        
    case wSword:
        if(stunclk)
        {
            sfx(WAV_EHIT,pan(int(x)));
            hp=0;
            item_set = (misc==wSBomb) ? isSBOMB100 : isBOMB100;
            fading=0;                                           // don't flash
            return 1;
        }
        
    default:
        sfx(WAV_CHINK,pan(int(x)));
    }
    
    return 1;
}

eDodongo2::eDodongo2(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    fading=fade_flash_die;
    //nets+5180;
    previous_dir=-1;
    
    if(dir==down&&y>=128)
    {
        dir=up;
    }
    
    if(dir==right&&x>=208)
    {
        dir=left;
    }
}

bool eDodongo2::animate(int index)
{
    if(dying)
    {
        return Dead(index);
    }
    
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(clk2)                                                  // ate a bomb
    {
        if(--clk2==0)
            hp-=misc;                                             // store bomb's power in misc
    }
    else
        constant_walk(rate,homing,spw_clipbottomright);
        
    hxsz = (dir<=down) ? 16 : 32;
    hysz = (dir>=left) ? 16 : 32;
    hxofs=(dir>=left)?-8:0;
    hyofs=(dir<left)?-8:0;
    
    return enemy::animate(index);
}

void eDodongo2::draw(BITMAP *dest)
{
    if(clk<0)
    {
        enemy::draw(dest);
        return;
    }
    
    int tempx=xofs;
    int tempy=yofs;
    update_enemy_frame();
    enemy::draw(dest);
    tile+=dummy_int[1]; //second tile change
    xofs+=dummy_int[2]; //new xofs change
    yofs+=dummy_int[3]; //new yofs change
    enemy::draw(dest);
    xofs=tempx;
    yofs=tempy;
}

int eDodongo2::takehit(weapon *w)
{
    int wpnId = w->id;
    int power = w->power;
    int wpnx = w->x;
    int wpny = w->y;
    
    if(dying || clk<0 || clk2>0 || superman)
        return 0;
        
    switch(wpnId)
    {
    case wPhantom:
        return 0;
        
    case wFire:
    case wBait:
    case wWhistle:
    case wWind:
    case wSSparkle:
    case wFSparkle:
        return 0;
        
    case wLitBomb:
    case wLitSBomb:
        switch(dir)
        {
        case up:
            if(abs(wpnx-x) > 7 || abs(wpny-(y-8)) > 7)
                return 0;
                
            break;
            
        case down:
            if(abs(wpnx-x) > 7 || abs(wpny-(y+8)) > 7)
                return 0;
                
            break;
            
        case left:
            if(abs(wpnx-(x-8)) > 7 || abs(wpny-y) > 7)
                return 0;
                
            break;
            
        case right:
            if(abs(wpnx-(x+8)) > 7 || abs(wpny-y) > 7)
                return 0;
                
            break;
        }
        
        //          if(abs(wpnx-((dir==right)?x+8:(dir==left)?x-8:0)) > 7 || abs(wpny-((dir==down)?y+8:(dir==up)?y-8:0)) > 7)
        //            return 0;
        clk2=96;
        misc=power;
        
        if(wpnId==wLitSBomb)
            item_set=isSBOMB100;
            
        return 1;
        
    case wBomb:
    case wSBomb:
        switch(dir)
        {
        case up:
            if(abs(wpnx-x) > 7 || abs(wpny-(y-8)) > 7)
                return 0;
                
            break;
            
        case down:
            if(abs(wpnx-x) > 7 || abs(wpny-(y+8)) > 7)
                return 0;
                
            break;
            
        case left:
            if(abs(wpnx-(x-8)) > 7 || abs(wpny-y) > 7)
                return 0;
                
            break;
            
        case right:
            if(abs(wpnx-(x+8)) > 7 || abs(wpny-y) > 7)
                return 0;
                
            break;
        }
        
        stunclk=160;
        misc=wpnId;                                           // store wpnId
        return 1;
        
    case wSword:
        if(stunclk)
        {
            sfx(WAV_EHIT,pan(int(x)));
            hp=0;
            item_set = (misc==wSBomb) ? isSBOMB100 : isBOMB100;
            fading=0;                                           // don't flash
            return 1;
        }
        
    default:
        sfx(WAV_CHINK,pan(int(x)));
    }
    
    return 1;
}

eAquamentus::eAquamentus(fix X,fix Y,int Id,int Clk) : enemy((fix)176,(fix)64,Id,Clk)
{
    //these are here to bypass compiler warnings about unused arguments
    X=X;
    Y=Y;
    
    if(dmisc1)
    {
        x=64;
    }
    
    if(q30_eflag5(Id))      // (2.55/3.0: where the screen places it)
    {
        x=X;
        y=Y;
    }

    //nets+5940;
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
    }
    else
    {
        if(dmisc1)
        {
            flip=1;
        }
    }
    
    yofs=playing_field_offset+1;
    clk3=32;
    clk2=0;
    clk4=clk;
    dir=left;
}

bool eAquamentus::animate(int index)
{
    if(dying)
        return Dead(index);
        
    //  fbx=x+((id==eRAQUAM)?4:-4);
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    fbx=x;
    
    /*
      if (get_bit(quest_rules,qr_NEWENEMYTILES)&&id==eLAQUAM)
      {
      fbx+=16;
      }
      */
    if(--clk3==0)
    {
//    addEwpn(fbx,y,z,ewFireball,0,d->wdp,up+1);
//    addEwpn(fbx,y,z,ewFireball,0,d->wdp,0);
//    addEwpn(fbx,y,z,ewFireball,0,d->wdp,down+1);
        addEwpn(fbx,y,z,wpn,2,wdp,up,getUID(),q30_fz_px());
        addEwpn(fbx,y,z,wpn,2,wdp,8,getUID(),q30_fz_px());
        addEwpn(fbx,y,z,wpn,2,wdp,down,getUID(),q30_fz_px());
        sfx(fire_sfx(this,wpn),pan(int(x)));
    }
    
    if(clk3<-80 && !(zc_game_rand()&63))
    {
        clk3=32;
    }
    
    if(!((clk4+1)&63))
    {
        int d2=(zc_game_rand()%3)+1;
        
        if(d2>=left)
        {
            dir=d2;
        }
        
        if(dmisc1)
        {
            if(x<=40)
            {
                dir=right;
            }
            
            if(x>=104)
            {
                dir=left;
            }
        }
        else
        {
            if(x<=136)
            {
                dir=right;
            }
            
            if(x>=200)
            {
                dir=left;
            }
        }
    }
    
    if(clk4>=-1 && !((clk4+1)&7))
    {
        if(dir==left)
        {
            x-=1;
        }
        else
        {
            x+=1;
        }
    }
    
    clk4=(clk4+1)%256;
    
    return enemy::animate(index);
}

void eAquamentus::draw(BITMAP *dest)
{
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        xofs=(dmisc1?-16:0);
        tile=o_tile+((clk&24)>>2)+(clk3>-32?(clk3>0?40:80):0);
        
        if(dying)
        {
            xofs=0;
            enemy::draw(dest);
        }
        else
        {
            drawblock(dest,15);
        }
    }
    else
    {
        int xblockofs=((dmisc1)?-16:16);
        xofs=0;
        
        if(clk<0 || dying)
        {
            enemy::draw(dest);
            return;
        }
        
        // face (0=firing, 2=resting)
        tile=o_tile+((clk3>0)?0:2);
        enemy::draw(dest);
        // tail (
        tile=o_tile+((clk&16)?1:3);
        xofs=xblockofs;
        enemy::draw(dest);
        // body
        yofs+=16;
        xofs=0;
        tile=o_tile+((clk&16)?20:22);
        enemy::draw(dest);
        xofs=xblockofs;
        tile=o_tile+((clk&16)?21:23);
        enemy::draw(dest);
        yofs-=16;
    }
}

bool eAquamentus::hit(weapon *w)
{
    if(!(w->scriptcoldet&1)) return false;
    
    switch(w->id)
    {
    case wBeam:
    case wRefBeam:
    case wMagic:
        hysz=32;
    }
    
    bool ret = (dying || hclk>0) ? false : sprite::hit(w);
    hysz=16;
    return ret;
    
}

eGohma::eGohma(fix X,fix Y,int Id,int Clk) : enemy((fix)128,(fix)48,Id,0)
{
    //these are here to bypass compiler warnings about unused arguments
    X=X;
    Y=Y;
    Clk=Clk;
    
    if(q30_eflag5(Id))      // (2.55/3.0: where the screen places it)
    {
        x=X;
        y=Y;
    }

    // 2.55/3.0: the screen's spawn clock and the enemy's spawn type, as upstream (2.53 starts at 0)
    if(q30_active())
    {
        clk=Clk;

        if(flags & guy_fadeflicker)
        {
            clk=0;
            superman=1;
            fading=fade_flicker;

            if(!q30_eflag(3))     // (ENEMY_FLAG3: it still counts)
                count_enemy=false;
        }
        else if(flags & guy_fadeinstant)
            clk=0;
    }

    hxofs=-16;
    hxsz=48;
    clk4=0;
    yofs=playing_field_offset+1;
    dir=zc_game_rand()%3+1;
    
    //nets+5340;
}

bool eGohma::animate(int index)
{
    if(dying)
        return Dead(index);

    // 2.55/3.0: it flickers in, then waits out its spawn poof, as upstream
    if(q30_active() && fading)
    {
        if(++clk4 > 60)
        {
            clk4=0;
            superman=0;
            fading=0;
            clk=0;
        }
        else return enemy::animate(index);
    }
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(q30_active() && clk<0)
        return enemy::animate(index);

    // Movement clk must be separate from animation clk because of the Clock item
    if(!watch)
        clk4++;
        
    if((clk4&63)==0)
    {
        if(clk4&64)
            dir^=1;
        else
            dir=zc_game_rand()%3+1;
    }
    
    if((clk&63)==3)
    {
        switch(dmisc1)
        {
        case 1:
            addEwpn(x,y+2,z,wpn,3,wdp,left,getUID(),q30_fz_px());
            addEwpn(x,y+2,z,wpn,3,wdp,8,getUID(),q30_fz_px());
            addEwpn(x,y+2,z,wpn,3,wdp,right,getUID(),q30_fz_px());
            sfx(fire_sfx(this,wpn),pan(int(x)));
            break;
            
        default:
            if(dmisc1 != 1 && dmisc1 != 2)
            {
                addEwpn(x,y+2,z,wpn,3,wdp,8,getUID(),q30_fz_px());
                sfx(fire_sfx(this,wpn),pan(int(x)));
                sfx(fire_sfx(this,wpn),pan(int(x)));
            }
            
            break;
        }
    }
    
    if((dmisc1 == 2)&& clk3>=16 && clk3<116)
    {
        if(!(clk3%8))
        {
            FireBreath(true);
        }
    }
    
    if(clk4&1)
        move((fix)1);
        
    if(++clk3>=400)
        clk3=0;
        
    return enemy::animate(index);
}

void eGohma::draw(BITMAP *dest)
{
    tile=o_tile;
    
    if(clk<0 || dying)
    {
        enemy::draw(dest);
        return;
    }
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        // left side
        xofs=-16;
        flip=0;
        //      if(clk&16) tile=180;
        //      else { tile=182; flip=1; }
        tile+=(3*((clk&48)>>4));
        enemy::draw(dest);
        
        // right side
        xofs=16;
        //      tile=(180+182)-tile;
        tile=o_tile;
        tile+=(3*((clk&48)>>4))+2;
        enemy::draw(dest);
        
        // body
        xofs=0;
        tile=o_tile;
        
        //      tile+=(3*((clk&24)>>3))+2;
        if(clk3<16)
            tile+=7;
        else if(clk3<116)
            tile+=10;
        else if(clk3<132)
            tile+=7;
        else
            tile+=((clk3-132)&24)?4:1;
            
        enemy::draw(dest);
        
    }
    else
    {
        // left side
        xofs=-16;
        flip=0;
        
        if(!(clk&16))
        {
            tile+=2;
            flip=1;
        }
        
        enemy::draw(dest);
        
        // right side
        tile=o_tile;
        xofs=16;
        
        if((clk&16)) tile+=2;
        
        //      tile=(180+182)-tile;
        enemy::draw(dest);
        
        // body
        tile=o_tile;
        xofs=0;
        
        if(clk3<16)
            tile+=4;
        else if(clk3<116)
            tile+=5;
        else if(clk3<132)
            tile+=4;
        else tile+=((clk3-132)&8)?3:1;
        
        enemy::draw(dest);
        
    }
}

int eGohma::takehit(weapon *w)
{
    int wpnId = w->id;
    int power = w->power;
    int wpnx = w->x;
    int wpnDir = w->dir;
    int def;

    if(q30_active())    // (the type it acts as, and its defences, as enemy::takehit)
    {
        const int imitated = q30_weapon_imitates(w);
        def = q30_defend_events(imitated ? imitated : wpnId, &power, q30_weapon_edef(w), w);
    }
    else
        def = defenditemclass(wpnId, &power);
    
    if(def < 0)
    {
        if(!((wpnDir==up || wpnDir==l_up || wpnDir==r_up) && abs(int(x)-wpnx)<=8 && clk3>=16 && clk3<116))
        {
            sfx(WAV_CHINK,pan(int(x)));
            return 1;
        }
    }
    
    return enemy::takehit(w);
}

eLilDig::eLilDig(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    count_enemy=(id==(id&0xFFF));
    //nets+4360+(((id&0xFF)-eDIGPUP2)*40);
}

bool eLilDig::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(misc<=128)
    {
        if(!(++misc&31))
            step+=0.25;
    }
    
    variable_walk_8(rate,homing,hrate,spw_floater);
    return enemy::animate(index);
}

void eLilDig::draw(BITMAP *dest)
{
    tile = o_tile;
    //    tile = 160;
    int fdiv = frate/4;
    int efrate = fdiv == 0 ? 0 : clk/fdiv;
    int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
           efrate:((clk>=(frate>>1))?1:0);
           
           
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        switch(dir-8)                                           //directions get screwed up after 8.  *shrug*
        {
        case up:                                              //u
            flip=0;
            break;
            
        case l_up:                                            //d
            flip=0;
            tile+=4;
            break;
            
        case l_down:                                          //l
            flip=0;
            tile+=8;
            break;
            
        case left:                                            //r
            flip=0;
            tile+=12;
            break;
            
        case r_down:                                          //ul
            flip=0;
            tile+=20;
            break;
            
        case down:                                            //ur
            flip=0;
            tile+=24;
            break;
            
        case r_up:                                            //dl
            flip=0;
            tile+=28;
            break;
            
        case right:                                           //dr
            flip=0;
            tile+=32;
            break;
        }
        
        tile+=f2;
    }
    else
    {
        tile+=(clk>=6)?1:0;
    }
    
    enemy::draw(dest);
}

eBigDig::eBigDig(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    superman=1;
    hxofs=hyofs=-8;
    hxsz=hysz=32;
    hzsz=16; // hard to jump.
}

bool eBigDig::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    switch(misc)
    {
    case 0:
        variable_walk_8(rate,homing,hrate,spw_floater,-8,-16,23,23);
        break;
        
    case 1:
        ++misc;
        break;
        
    case 2:
        if(q30_active() && !q30_version_rule(566) && !q30_enemy_death_event(getUID()))   // (2.55/3.0: a script saved it)
        {
            misc = 0;
            break;
        }

        for(int i=0; i<dmisc5; i++)
        {
            addenemy(x,y,dmisc1+0x1000,-15);
        }
        
        for(int i=0; i<dmisc6; i++)
        {
            addenemy(x,y,dmisc2+0x1000,-15);
        }
        
        for(int i=0; i<dmisc7; i++)
        {
            addenemy(x,y,dmisc3+0x1000,-15);
        }
        
        for(int i=0; i<dmisc8; i++)
        {
            addenemy(x,y,dmisc4+0x1000,-15);
        }
        
        if(itemguy) // Hand down the carried item
        {
            guycarryingitem = guys.Count()-1;
            ((enemy*)guys.spr(guycarryingitem))->itemguy = true;
            itemguy = false;
        }
        
        stop_bgsfx(index);
        
        if(deadsfx > 0) sfx(deadsfx,pan(int(x)));
        
        return true;
    }
    
    return enemy::animate(index);
}

void eBigDig::draw(BITMAP *dest)
{
    if(anim!=aDIG)
    {
        update_enemy_frame();
        xofs-=8;
        yofs-=8;
        drawblock(dest,15);
        xofs+=8;
        yofs+=8;
        return;
    }
    
    tile = o_tile;
    int fdiv = frate/4;
    int efrate = fdiv == 0 ? 0 : clk/fdiv;
    
    int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
           efrate:((clk>=(frate>>1))?1:0);
           
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        switch(dir-8)                                           //directions get screwed up after 8.  *shrug*
        {
        case up:                                              //u
            flip=0;
            break;
            
        case l_up:                                            //d
            flip=0;
            tile+=8;
            break;
            
        case l_down:                                          //l
            flip=0;
            tile+=40;
            break;
            
        case left:                                            //r
            flip=0;
            tile+=48;
            break;
            
        case r_down:                                          //ul
            flip=0;
            tile+=80;
            break;
            
        case down:                                            //ur
            flip=0;
            tile+=88;
            
            break;
            
        case r_up:                                            //dl
            flip=0;
            tile+=120;
            break;
            
        case right:                                           //dr
            flip=0;
            tile+=128;
            break;
        }
        
        tile+=(f2*2);
    }
    else
    {
        tile+=(f2)?0:2;
        flip=(clk&1)?1:0;
    }
    
    xofs-=8;
    yofs-=8;
    drawblock(dest,15);
    xofs+=8;
    yofs+=8;
}

int eBigDig::takehit(weapon *w)
{
    int wpnId = w->id;
    
    if(wpnId==wWhistle && misc==0)
        misc=1;
        
    return 0;
}

eGanon::eGanon(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    hxofs=hyofs=8;

    if(q30_eflag(3))    // (2.55/3.0's flag: a bigger hit box)
    {
        hxofs=hyofs=4;
        hxsz=hysz=24;
        q30_sizeflags |= 0x004 | 0x008;     // OVERRIDE_HIT_WIDTH, _HEIGHT
    }

    hzsz=16; //can't be jumped.
    clk2=70;
    misc=-1;
    mainguy=!getmapflag() || q30_below_returns();
}

bool eGanon::animate(int index)
{
    if(dying)
    {
	//hxofs = -32768; //Don't hurt Link when he is dying. -Z ( 24th January, 2019 )
	    //disabling this, for now, because it changes NES behaviour. 
	    //We'll fix this all with a rule or flags in 2.55, for all enemies. 
        return Dead(index);
    }
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    switch(misc)
    {
    case -1:
        misc=0;
        
    case 0:
        if(++clk2>72 && !(zc_game_rand()&3))
        {
            addEwpn(x,y,z,wpn,3,wdp,dir,getUID(),q30_fz_px());
            sfx(fire_sfx(this,wpn),pan(int(x)));
            clk2=0;
        }
        
        Stunclk=0;
        constant_walk(rate,homing,spw_none);
        break;
        
    case 1:
    case 2:
        if(--Stunclk<=0)
        {
            int r=zc_game_rand();
            
            if(r&1)
            {
                y=96;
                
                if(r&2)
                    x=160;
                else
                    x=48;
                    
                if(tooclose(x,y,48))
                    x=208-x;
            }
            
            loadpalset(csBOSS,pSprite(d->bosspal));
            misc=0;
        }
        
        break;
        
    case 3:
    {
        if(hclk>0)
            break;
            
        misc=4;
        clk=0;
        hxofs=1000;
        loadpalset(9,pSprite(spPILE));
        music_stop();
        stop_sfx(WAV_ROAR);
        
        if(deadsfx>0) sfx(deadsfx,pan(int(x)));
        
        sfx(WAV_GANON);
	//Ganon's dustpile; fall in sideview. -Z
            //item *dustpile = new item(x+8,y+8,(fix)0,iPile,ipDUMMY,0);
	    //dustpile->miscellaneous[15] = eeGANON;
        items.add(new item(x+8,y+8,(fix)0,iPile,ipDUMMY,0));
	item *dustpile = NULL;
	//dustpile = (item *)items.spr(items.Count() - 1)->getUID();
	dustpile = (item *)items.spr(items.Count() - 1);
	dustpile->miscellaneous[15] = eeGANON;
        break;
    }
    case 4:
        if(clk>=80)
        {
            misc=5;
            
            if(getmapflag())
            {
                game->lvlitems[dlevel]|=liBOSS;
                //play_DmapMusic();
                playLevelMusic();
                return true;
            }
            
            sfx(WAV_CLEARED);
            items.add(new item(x+8,y+8,(fix)0,iBigTri,ipBIGTRI,0));
            setmapflag();
        }
        
        break;
    }
    
    return enemy::animate(index);
}


int eGanon::takehit(weapon *w)
{
    //these are here to bypass compiler warnings about unused arguments
    int wpnId = w->id;
    int power = w->power;
    int enemyHitWeapon = w->parentitem;
    
    switch(misc)
    {
    case 0:
        if(wpnId!=wSword)
            return 0;
            
        hp-=power;
        
        if(hp>0)
        {
            misc=1;
            Stunclk=64;
        }
        else
        {
            loadpalset(csBOSS,pSprite(spBROWN));
            misc=2;
            Stunclk=284;
            hp=guysbuf[id&0xFFF].hp;                              //16*zc_hero_dmgmult();
        }
        
        sfx(WAV_EHIT,pan(int(x)));
        
        if(hitsfx>0) sfx(hitsfx,pan(int(x)));
        
        return 1;
        
    case 2:
        if(wpnId!=wArrow || (enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].power : current_item_power(itype_arrow))<4)
            return 0;
            
        misc=3;
        hclk=81;
        loadpalset(9,pSprite(spBROWN));
        return 1;
    }
    
    return 0;
}

void eGanon::draw(BITMAP *dest)
{
    switch(misc)
    {
    case 0:
        if((clk&3)==3)
            tile=(zc_game_rand()%5)*2+o_tile;

        // 2.55/3.0: he can be seen with flag 1 and a level 2 amulet, or with flag 2 and the item of
        // attribute 13; cloaked with flag 16
        if((q30_eflag(1) && current_item_power(itype_amulet) >= 2)
                || (q30_eflag(2) && dmisc13 >= 0 && dmisc13 < q30_items_end() && game->get_item(dmisc13)))
        {
            const int odraw = drawstyle;

            if(q30_eflag(16))
                drawstyle = 2;

            drawblock(dest,15);
            drawstyle = odraw;
            break;
        }
            
        if(db!=999)
            break;
            
    case 2:
        if(Stunclk<64 && (Stunclk&1))
            break;
            
    case -1:
        tile=o_tile;
        
        //fall through
    case 1:
    case 3:
        drawblock(dest,15);
        break;
        
    case 4:
        draw_guts(dest);
        draw_flash(dest);
        break;
    }
}

void eGanon::draw_guts(BITMAP *dest)
{
    int c = zc_min(clk>>3,8);
    tile = clk<24 ? 74 : 75;
    // (through a 3.0 scrolling region's camera, as sprite::draw; 0 otherwise)
    const int x = int(this->x) - q30_draw_cam_x, pfo = playing_field_offset - q30_draw_cam_y;
    overtile16(dest,tile,x+8,y+c+pfo,9,0);
    overtile16(dest,tile,x+8,y+16-c+pfo,9,0);
    overtile16(dest,tile,x+c,y+8+pfo,9,0);
    overtile16(dest,tile,x+16-c,y+8+pfo,9,0);
    overtile16(dest,tile,x+c,y+c+pfo,9,0);
    overtile16(dest,tile,x+16-c,y+c+pfo,9,0);
    overtile16(dest,tile,x+c,y+16-c+pfo,9,0);
    overtile16(dest,tile,x+16-c,y+16-c+pfo,9,0);
}

void eGanon::draw_flash(BITMAP *dest)
{

    int c = clk-(clk>>2);
    cs = (q30_flash_frame()&3)+6;
    // (through a 3.0 scrolling region's camera, as sprite::draw; 0 otherwise)
    const int x = int(this->x) - q30_draw_cam_x, pfo = playing_field_offset - q30_draw_cam_y;
    overtile16(dest,194,x+8,y+8-clk+pfo,cs,0);
    overtile16(dest,194,x+8,y+8+clk+pfo,cs,2);
    overtile16(dest,195,x+8-clk,y+8+pfo,cs,0);
    overtile16(dest,195,x+8+clk,y+8+pfo,cs,1);
    overtile16(dest,196,x+8-c,y+8-c+pfo,cs,0);
    overtile16(dest,196,x+8+c,y+8-c+pfo,cs,1);
    overtile16(dest,196,x+8-c,y+8+c+pfo,cs,2);
    overtile16(dest,196,x+8+c,y+8+c+pfo,cs,3);
}

void getBigTri(int id2)
{
    /*
      *************************
      * BIG TRIFORCE SEQUENCE *
      *************************
      0 BIGTRI out, WHITE flash in
      4 WHITE flash out, PILE cset white
      8 WHITE in
      ...
      188 WHITE out
      191 PILE cset red
      200 top SHUTTER opens
      209 bottom SHUTTER opens
      */
    sfx(itemsbuf[id2].playsound);
    guys.clear();
    
    if(itemsbuf[id2].flags & ITEM_GAMEDATA)
    {
        game->lvlitems[dlevel]|=liTRIFORCE;
    }
    
    if(q30_active())        // (it doesn't come back)
        setmapflag((currscr < 128 && get_bit(quest_rules, qr_ITEMPICKUPSETSBELOW)) ? mITEM : mBELOW);

    draw_screen(tmpscr);
    
    for(int f=0; f<24*8 && !Quit; f++)
    {
        if(f==4)
        {
            for(int i=1; i<16; i++)
            {
                RAMpal[CSET(9)+i]=_RGB(63,63,63);
            }
        }
        
        if((f&7)==0)
        {
            for(int cs=2; cs<5; cs++)
            {
                for(int i=1; i<16; i++)
                {
                    RAMpal[CSET(cs)+i]=_RGB(63,63,63);
                }
            }
            
            refreshpal=true;
        }
        
        if((f&7)==4)
        {
            if(currscr<128) loadlvlpal(DMaps[currdmap].color);
            else loadlvlpal(0xB);
        }
        
        if(f==191)
        {
            loadpalset(9,pSprite(spPILE));
        }
        
        advanceframe(true);
    }
    
    //play_DmapMusic();
    playLevelMusic();
    
    if(itemsbuf[id2].flags & ITEM_FLAG1 && currscr < 128)
    {
        Link.dowarp(1,0); //side warp
    }
}

/**********************************/
/***  Multiple-Segment Enemies  ***/
/**********************************/

eMoldorm::eMoldorm(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    if(!q30_eflag5(Id))     // (2.55/3.0 flag 5: where the screen places it)
    {
        x=128;
        y=48;
    }
    dir=(zc_game_rand()&7)+8;
    superman=1;
    fading=fade_invisible;
    hxofs=1000;
    segcnt=clk;
    segid=Id|0x1000;
    clk=0;
    id=guys.Count();
    yofs=playing_field_offset;
    tile=o_tile;
    q30_stickclk=0;
    /*
      if (get_bit(quest_rules,qr_NEWENEMYTILES))
      {
        tile=nets+1220;
      }
      else
      {
        tile=57;
      }
    */
}

bool eMoldorm::animate(int index)
{
    // 2.55/3.0 (upstream): a Moldorm kept low on the screen (the region's bottom) for 45 frames
    // turns, so it doesn't pace the bottom row or leave by the bottom edge
    if(q30_active())
    {
        int rl, rt, rr, rb;
        q30_region_bounds(&rl, &rt, &rr, &rb);

        if(y > rb - (isdungeon() ? 76 : 48))
            ++q30_stickclk;

        if(q30_stickclk > 45)
        {
            q30_stickclk = 0;
            g_q30_turn_old = true;
            newdir_8(rate,homing,spw_floater);
        }
    }

    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(clk2)
    {
        if(--clk2 == 0)
        {
            if(flags&guy_neverret)
                never_return(index);
                
            // 1.92/2.10: every segment drops and the Moldorm drops once more at the end.
            if(!dmisc2 || q30_eflag(6) || quest_192_210() || ( quest_header_zelda_version >= 0x210 && emulation_patches[emuITEMPERSEG]) )
                leave_item();
                
            stop_bgsfx(index);

            if(q30_active() && !q30_version_rule(566))
                q30_enemy_death_event(getUID());    // (nothing can stop it here, upstream)

            return true;
        }
    }
    else
    {
        if(stunclk>0)
            stunclk=0;
        constant_walk_8(rate,homing,spw_floater);
        misc=dir;
        
        // If any higher-numbered segments were killed, segcnt can be too high,
        // leading to a crash
        if(index+segcnt>=guys.Count())
            segcnt=guys.Count()-index-1;
        
        for(int i=index+1; i<index+segcnt+1; i++)
        {
            enemy* segment=((enemy*)guys.spr(i));
            
            // More validation - if segcnt was wrong, this may not
            // actually be a Moldorm segment
            if(segment->id!=segid)
            {
                segcnt=i-index-1;
                break;
            }
            
            if(i==index+1)
            {
                x=segment->x;
                y=segment->y;
            }
            
            segment->o_tile=tile;
            
            if((i==index+segcnt)&&(i!=index+1))                   //tail
            {
                segment->dummy_int[1]=2;
            }
            else
            {
                segment->dummy_int[1]=1;
            }
            
            if(i==index+1)                                        //head
            {
                segment->dummy_int[1]=0;
            }
            
            if(segment->hp <= 0)
            {
                int offset=1;
                
                for(int j=i; j<index+segcnt; j++)
                {
                    // Triple-check
                    if(((enemy*)guys.spr(j+1))->id!=segid)
                    {
                        segcnt=j-index+1; // Add 1 because of --segcnt below
                        break;
                    }
                    zc_swap(((enemy*)guys.spr(j))->hp,((enemy*)guys.spr(j+1))->hp);
                    zc_swap(((enemy*)guys.spr(j))->hclk,((enemy*)guys.spr(j+1))->hclk);
                }
                
                segment->hclk=33;
                --segcnt;
                --i; // Recheck the same index in case multiple segments died at once
            }
        }
        
        if(segcnt==0)
        {
            clk2=19;
            
            x=guys.spr(index+1)->x;
            y=guys.spr(index+1)->y;
        }
    }
    
    return false;
}

esMoldorm::esMoldorm(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    if(!q30_eflag5(Id))     // (2.55/3.0 flag 5: where the screen places it)
    {
        x=128;
        y=48;
    }
    yofs=playing_field_offset;
    hyofs=4;
    hxsz=hysz=8;
    hxofs=1000;
    mainguy=count_enemy=false;
    parentclk = 0;
    bgsfx=-1;
    flags&=~guy_neverret;
    //deadsfx = WAV_EDEAD;
}

bool esMoldorm::animate(int index)
{
    // Shouldn't be possible, but better to be sure
    if(index==0)
        dying=true;
    
    if(dying)
    {
        if(!dmisc2 && !quest_192_210())
            item_set=0;

        return Dead(index);
    }
    
    if(clk>=0)
    {
        hxofs=4;
        step=((enemy*)guys.spr(index-1))->step;
        
        if(parentclk == 0)
        {
            misc=dir;
            dir=((enemy*)guys.spr(index-1))->misc;
            //do alignment, as in parent's animation :-/ -DD
            x.v&=0xFFFF0000;
            y.v&=0xFFFF0000;
        }
        
        parentclk=(parentclk+1)%((int)(8.0/step));
        
        if(!watch)
        {
            sprite::move(step);
        }
    }
    
    return enemy::animate(index);
}

int esMoldorm::takehit(weapon *w)
{
    if(enemy::takehit(w))
        return (w->id==wSBomb) ? 1 : 2;                         // force it to wait a frame before checking sword attacks again
        
    return 0;
}

void esMoldorm::draw(BITMAP *dest)
{
    tile=o_tile;
    int fdiv = frate/4;
    int efrate = fdiv == 0 ? 0 : clk/fdiv;
    
    int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
           efrate:((clk>=(frate>>1))?1:0);
           
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        tile+=dummy_int[1]*40;
        
        if(dir<8)
        {
            flip=0;
            tile+=4*zc_max(dir, 0); // dir is -1 if trapped
            
            if(dir>3) // Skip to the next row for diagonals
                tile+=4;
        }
        else
        {
            switch(dir-8)                                           //directions get screwed up after 8.  *shrug*
            {
            case up:                                              //u
                flip=0;
                break;
                
            case l_up:                                            //d
                flip=0;
                tile+=4;
                break;
                
            case l_down:                                          //l
                flip=0;
                tile+=8;
                break;
                
            case left:                                            //r
                flip=0;
                tile+=12;
                break;
                
            case r_down:                                          //ul
                flip=0;
                tile+=20;
                break;
                
            case down:                                            //ur
                flip=0;
                tile+=24;
                break;
                
            case r_up:                                            //dl
                flip=0;
                tile+=28;
                break;
                
            case right:                                           //dr
                flip=0;
                tile+=32;
                break;
            }
        }
        
        tile+=f2;
    }
    
    if(clk>=0)
        enemy::draw(dest);
}

// upstream's enemy::m_walkflag_simple: no place for a Lanmola to come out
static bool q30_walkflag_simple(enemy *e, int dx, int dy)
{
    const int nb = get_bit(quest_rules, qr_NOBORDER) ? 16 : 0;
    int l, t, r, b;
    q30_region_bounds(&l, &t, &r, &b);

    if(dx < l+16-nb || dy < zc_max(t+16-nb, t) || dx >= r-16+nb || dy >= b-16+nb)
        return true;

    if(isdungeon() && (dy < t+32 || dy >= b-32 || dx < l+32 || dx >= r-32))
        return true;

    if(!(q30_npc_moveflags(e) & 0x06) && q30_pit4(dx, dy))     // (neither walks over pits nor falls in)
        return true;

    if(_walkflag(dx,dy+8,1) || _walkflag(dx+8,dy+8,1) || groundblocked(dx,dy+8) || groundblocked(dx+8,dy+8))
        return true;

    return !q30_version_rule(177) && (_walkflag(dx,dy,1) || _walkflag(dx+8,dy,1) || groundblocked(dx,dy) || groundblocked(dx+8,dy));
}

eLanmola::eLanmola(fix X,fix Y,int Id,int Clk) : eBaseLanmola(X,Y,Id,Clk)
{
    if(!q30_eflag5(Id))     // (2.55/3.0 flag 5: where the screen places it)
    {
        x=64;
        y=80;
    }

    // 2.55/3.0: not in a wall or over a pit; the nearest free spot, 16 pixels further each time
    if(q30_active() && q30_walkflag_simple(this, x, y))
    {
        static const signed char spot[8][2] = { {-1,0}, {1,0}, {-1,-1}, {1,-1}, {0,-1}, {0,1}, {-1,1}, {1,1} };
        bool found = false;

        for(int incr = 16; incr < 240 && !found; incr += 16)
            for(int q = 0; q < 8 && !found; ++q)
            {
                const int nx = int(x) + spot[q][0] * incr, ny = int(y) + spot[q][1] * incr;

                if(!q30_walkflag_simple(this, nx, ny))
                {
                    x = nx;
                    y = ny;
                    found = true;
                }
            }
    }

    dir=up;
    superman=1;
    fading=fade_invisible;
    hxofs=1000;
    segcnt=clk;
    clk=0;
    
    //set up move history
    for(int i=0; i <= (1<<dmisc2); i++)
        prevState.push_back(std::pair<std::pair<fix, fix>, int>(std::pair<fix,fix>(x,y), dir));
}

bool eLanmola::animate(int index)
{
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(clk2)
    {
        if(--clk2 == 0)
        {
	    //al_trace("Thinking about leaving a lanmola drop: %s\n"," ");
            //if( ( !dmisc3 && quest_header_zelda_version > 0x210 ) || ( quest_header_zelda_version <= 0x210 && emulation_patches[emuITEMPERSEG] == 1 ) )
	    //{
		//al_trace("Leaving a lanmola drop\n");
             //   leave_item();
	    //}
	    if(!dmisc3 || quest_192_210()) //1.92/2.10: the core drops as well as every segment
                leave_item(); //oh, is this for the CORE? Flidd. I think this is to leave a drop for the CORE.
		//I'm unsure if the core left a drop in all older versions, but I suspect that it did. 
		//The decision to drop per segment is in esLanmola::animate(), and the way this works, is that
		//the engine sets the dropset to 0 if we are not leaving a segment-drop. 
                
            stop_bgsfx(index);

            if(q30_active() && !q30_version_rule(566))
                q30_enemy_death_event(getUID());

            return true;
        }
        
        return false;
    }
    
    
    //this animation style plays ALL KINDS of havoc on the Lanmola segments, since it causes
    //the direction AND x,y position of the lanmola to vary in uncertain ways.
    //I've added a complete movement history to this enemy to compensate -DD
    constant_walk(rate,homing,spw_none);
    prevState.pop_front();
    prevState.push_front(std::pair<std::pair<fix, fix>, int>(std::pair<fix, fix>(x,y), dir));
    
    // This could cause a crash with Moldorms. I didn't see the same problem
    // with Lanmolas, but it looks like it ought to be possible, so here's
    // the same solution. - Saf
    if(index+segcnt>=guys.Count())
        segcnt=guys.Count()-index-1;
    
    for(int i=index+1; i<index+segcnt+1; i++)
    {
        enemy* segment=((enemy*)guys.spr(i));
        
        // More validation in case segcnt is wrong
        if((segment->id&0xFFF)!=(id&0xFFF))
        {
            segcnt=i-index-1;
            break;
        }
        
        segment->o_tile=o_tile;
        
        if((i==index+segcnt)&&(i!=index+1))
        {
            segment->dummy_int[1]=1;                //tail
        }
        else
        {
            segment->dummy_int[1]=0;
        }
        
        if(segment->hp <= 0)
        {
            for(int j=i; j<index+segcnt; j++)
            {
                // Triple-check
                if((((enemy*)guys.spr(j+1))->id&0xFFF)!=(id&0xFFF))
                {
                    segcnt=j-index+1; // Add 1 because of --segcnt below
                    break;
                }
                zc_swap(((enemy*)guys.spr(j))->hp,((enemy*)guys.spr(j+1))->hp);
                zc_swap(((enemy*)guys.spr(j))->hclk,((enemy*)guys.spr(j+1))->hclk);
            }
            
            ((enemy*)guys.spr(i))->hclk=33;
            --segcnt;
            --i; // Recheck the same index in case multiple segments died at once
        }
    }
    
    if(segcnt==0)
    {
        clk2=19;
        x=guys.spr(index+1)->x;
        y=guys.spr(index+1)->y;
        setmapflag(mTMPNORET);
    }
    
    //this enemy is invincible.. BUT scripts don't know that, and can "kill" it by setting the hp negative.
    //which is... disastrous.
    hp = 1;
    return enemy::animate(index);
}

esLanmola::esLanmola(fix X,fix Y,int Id,int Clk) : eBaseLanmola(X,Y,Id,Clk)
{
    if(!q30_eflag5(Id))     // (2.55/3.0 flag 5: where the screen places it)
    {
        x=64;
        y=80;
    }
    hxofs=1000;
    hxsz=8;
    mainguy=false;
    count_enemy=(id<0x2000)?true:false;
    
    //set up move history
    for(int i=0; i <= (1<<dmisc2); i++)
        prevState.push_back(std::pair<std::pair<fix, fix>, int>(std::pair<fix,fix>(x,y), dir));
        
    bgsfx = -1;
    flags&=~guy_neverret;
}

bool esLanmola::animate(int index)
{
    // Shouldn't be possible, but who knows
    if(index==0)
        dying=true;
    
    if(dying)
    {
        xofs=0;
        //al_trace("Thinking about leaving a esLanmola drop: %s\n"," ");
        if( !quest_192_210() && ( ( !dmisc3 ) || ( quest_header_zelda_version <= 0x210 && emulation_patches[emuITEMPERSEG] == 0 ) ) )
	{
	    //al_trace("Setting a esLanmola dropset %d to 0.\n",item_set);
            item_set=0;
	}
            
        return Dead(index);
    }
    
    if(clk>=0)
    {
        hxofs=4;
        
        if(!watch)
        {
            std::pair<std::pair<fix, fix>, int> newstate = ((eBaseLanmola*)guys.spr(index-1))->prevState.front();
            prevState.pop_front();
            prevState.push_back(newstate);
            x = newstate.first.first;
            y = newstate.first.second;
            dir = newstate.second;
        }
    }
    
    return enemy::animate(index);
}

int esLanmola::takehit(weapon *w)
{
    if(enemy::takehit(w))
        return (w->id==wSBomb) ? 1 : 2;                         // force it to wait a frame before checking sword attacks again
        
    return 0;
}

void esLanmola::draw(BITMAP *dest)
{
    tile=o_tile;
    int fdiv = frate/4;
    int efrate = fdiv == 0 ? 0 : clk/fdiv;
    
    int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
           efrate:((clk>=(frate>>1))?1:0);
           
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        if(id>=0x2000)
        {
            tile+=20;
            
            if(dummy_int[1]==1)
            {
                tile+=20;
            }
        }
        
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
        
        tile+=f2;
    }
    else
    {
        if(id>=0x2000)
        {
            tile+=1;
        }
    }
    
    if(clk>=0)
        enemy::draw(dest);
}

eManhandla::eManhandla(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,0)
{
    //these are here to bypass compiler warnings about unused arguments
    Clk=Clk;
    
    superman=1;
    dir=(zc_game_rand()&7)+8;
    armcnt=dmisc2?8:4;//((id==eMANHAN)?4:8);
    
    for(int i=0; i<armcnt; i++)
        arm[i]=i;
        
    fading=fade_blue_poof;
    //nets+4680;
    adjusted=false;
}

bool eManhandla::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    
    // check arm status, move dead ones to end of group
    for(int i=0; i<armcnt; i++)
    {
        if(!adjusted)
        {
            if(!dmisc2)
            {
                ((enemy*)guys.spr(index+i+1))->o_tile=o_tile+40;
            }
            else
            {
                ((enemy*)guys.spr(index+i+1))->o_tile=o_tile+160;
            }
        }
        
        if(((enemy*)guys.spr(index+i+1))->dying)
        {
            for(int j=i; j<armcnt-1; j++)
            {
                zc_swap(arm[j],arm[j+1]);
                guys.swap(index+j+1,index+j+2);
                
            }
	    //al_trace("Manhandla arm died in quest version: %d\n", quest_header_zelda_version);
	    //al_trace("emulation_patches[emuITEMPERSEG] is: %d\n",emulation_patches[emuITEMPERSEG]);
	    // 1.92/2.10 quests: each arm drops its own item where it dies (esManhandla keeps its item set).
	    if( ( quest_header_zelda_version <= 0x210 && emulation_patches[emuITEMPERSEG] && !quest_192_210() ) || q30_eflag(6) ) //They only did this in 2.10; 2.55/3.0: flag 6
	    {
                leave_item();
	    }
            
            --armcnt;

            if(q30_active())    // (upstream: the arm moved into its place is looked at too)
                --i;
        }
    }
    
    adjusted=true;
    
    // move or die
    if(armcnt==0)
        hp=0;
    else
    {
        // Speed starts at 0.5, and increases by 0.5 for each head lost. Max speed is 4.5.
        step=zc_min(4.5,(((!dmisc2)?4:8)-armcnt)*0.5+(dstep/100.0));
        int dx1=0, dy1=-8, dx2=15, dy2=15;
        
        if(!dmisc2)
        {
            for(int i=0; i<armcnt; i++)
            {
                switch(arm[i])
                {
                case 0:
                    dy1=-24;
                    break;
                    
                case 1:
                    dy2=31;
                    break;
                    
                case 2:
                    dx1=-16;
                    break;
                    
                case 3:
                    dx2=31;
                    break;
                }
            }
        }
        else
        {
            dx1=-8, dy1=-16, dx2=23, dy2=23;
            
            for(int i=0; i<armcnt; i++)
            {
                switch(arm[i]&3)
                {
                case 0:
                    dy1=-32;
                    break;
                    
                case 1:
                    dy2=39;
                    break;
                    
                case 2:
                    dx1=-24;
                    break;
                    
                case 3:
                    dx2=39;
                    break;
                }
            }
        }
        
        variable_walk_8(rate,homing,hrate,spw_floater,dx1,dy1,dx2,dy2);
        
        for(int i=0; i<armcnt; i++)
        {
            fix dx=(fix)0,dy=(fix)0;
            
            if(!dmisc2)
            {
                switch(arm[i])
                {
                case 0:
                    dy=-16;
                    break;
                    
                case 1:
                    dy=16;
                    break;
                    
                case 2:
                    dx=-16;
                    break;
                    
                case 3:
                    dx=16;
                    break;
                }
            }
            else
            {
                switch(arm[i])
                {
                case 0:
                    dy=-24;
                    dx=-8;
                    break;
                    
                case 1:
                    dy=24;
                    dx=8;
                    break;
                    
                case 2:
                    dx=-24;
                    dy=8;
                    break;
                    
                case 3:
                    dx=24;
                    dy=-8;
                    break;
                    
                case 4:
                    dy=-24;
                    dx=8;
                    break;
                    
                case 5:
                    dy=24;
                    dx=-8;
                    break;
                    
                case 6:
                    dx=-24;
                    dy=-8;
                    break;
                    
                case 7:
                    dx=24;
                    dy=8;
                    break;
                }
            }
            
            guys.spr(index+i+1)->x = x+dx;
            guys.spr(index+i+1)->y = y+dy;
        }
    }
    
    return enemy::animate(index);
}


int eManhandla::takehit(weapon *w)
{
    int wpnId = w->id;
    
    if(dying)
        return 0;

    // 2.55/3.0: its body ignores melee weapons and explosions, and makes the hit sound only with the
    // old rule (qr_MANHANDLA_BLOCK_SFX)
    if(q30_active() && (wpnId==wBomb || wpnId==wSBomb || wpnId==wSword || wpnId==wHammer || wpnId==wWand))
    {
        if(q30_version_rule(328))
            sfx(WAV_EHIT,pan(int(x)));

        return 0;
    }
        
    switch(wpnId)
    {
    case wLitBomb:
    case wLitSBomb:
    case wBait:
    case wWhistle:
    case wFire:
    case wWind:
    case wSSparkle:
    case wFSparkle:
    case wPhantom:
        return 0;
        
    case wHookshot:
    case wBrang:
        sfx(WAV_CHINK,pan(int(x)));
        break;
        
    default:
        sfx(q30_version_rule(328) ? WAV_EHIT : WAV_CHINK,pan(int(x)));
        
    }
    
    return 1;
}

void eManhandla::draw(BITMAP *dest)
{
    // 2.55/3.0 (upstream 35452893f): sprite::real_x nudges a sprite facing up-right or down-left
    // one pixel to the right, and the arms never face those ways, so the body is drawn as if
    // facing up to stay centred between them. 2.53 quests keep the nudge.
    const int real_dir = dir;

    if(q30_active())
        dir = up;

    tile=o_tile;
    int fdiv = frate/4;
    int efrate = fdiv == 0 ? 0 : clk/fdiv;
    
    int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
           efrate:((clk>=(frate>>1))?1:0);
           
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        if(!dmisc2)
        {
            switch(real_dir-8)                                    //directions get screwed up after 8.  *shrug*
            {
            case up:                                            //u
                flip=0;
                break;
                
            case l_up:                                          //d
                flip=0;
                tile+=4;
                break;
                
            case l_down:                                        //l
                flip=0;
                tile+=8;
                break;
                
            case left:                                          //r
                flip=0;
                tile+=12;
                break;
                
            case r_down:                                        //ul
                flip=0;
                tile+=20;
                break;
                
            case down:                                          //ur
                flip=0;
                tile+=24;
                break;
                
            case r_up:                                          //dl
                flip=0;
                tile+=28;
                break;
                
            case right:                                         //dr
                flip=0;
                tile+=32;
                break;
            }
            
            tile+=f2;
            enemy::draw(dest);
        }                                                       //manhandla 2, big body
        else
        {
        
            switch(real_dir-8)                                    //directions get screwed up after 8.  *shrug*
            {
            case up:                                            //u
                flip=0;
                break;
                
            case l_up:                                          //d
                flip=0;
                tile+=8;
                break;
                
            case l_down:                                        //l
                flip=0;
                tile+=40;
                break;
                
            case left:                                          //r
                flip=0;
                tile+=48;
                break;
                
            case r_down:                                        //ul
                flip=0;
                tile+=80;
                break;
                
            case down:                                          //ur
                flip=0;
                tile+=88;
                break;
                
            case r_up:                                          //dl
                flip=0;
                tile+=120;
                break;
                
            case right:                                         //dr
                flip=0;
                tile+=128;
                break;
            }
            
            tile+=(f2*2);
            xofs-=8;
            yofs-=8;
            drawblock(dest,15);
            xofs+=8;
            yofs+=8;
        }
    }
    else
    {
        if(!dmisc2)
        {
            enemy::draw(dest);
        }
        else
        {
            xofs-=8;
            yofs-=8;
            enemy::draw(dest);
            xofs+=16;
            enemy::draw(dest);
            yofs+=16;
            enemy::draw(dest);
            xofs-=16;
            enemy::draw(dest);
            xofs+=8;
            yofs-=8;
        }
    }

    dir = real_dir;
}

esManhandla::esManhandla(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    id=misc=clk;
    
    dir = clk & 3;
    clk=0;
    mainguy=count_enemy=false;
    dummy_bool[0]=false;

    if(!quest_192_210()) // 1.92/2.10: arms use the Manhandla's item set
        item_set=0;

    bgsfx=-1;
    deadsfx = WAV_EDEAD;
    flags &= (~guy_neverret);
}

bool esManhandla::animate(int index)

{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(--clk2<=0)
    {
        clk2=unsigned(zc_game_rand())%5+5;
        clk3^=1;
    }
    
    if(!(zc_game_rand()&127))
    {
        addEwpn(x,y,z,wpn,3,wdp,dir,getUID(),q30_fz_px());
        sfx(fire_sfx(this,wpn),pan(int(x)));
    }
    
    return enemy::animate(index);
}

void esManhandla::draw(BITMAP *dest)
{
    tile=o_tile;
    int fdiv = frate/4;
    int efrate = fdiv == 0 ? 0 : clk/fdiv;
    int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
           efrate:((clk>=(frate>>1))?1:0);
           
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        switch(misc&3)
        {
        case up:
            break;
            
        case down:
            tile+=4;
            break;
            
        case left:
            tile+=8;
            break;
            
        case right:
            tile+=12;
            break;
        }
        
        tile+=f2;
    }
    else
    {
        switch(misc&3)
        {
        case down:
            flip=2;
            
        case up:
            tile=(clk3)?188:189;
            break;
            
        case right:
            flip=1;
            
        case left:
            tile=(clk3)?186:187;
            break;
        }
    }
    
    enemy::draw(dest);
}

eGleeok::eGleeok(fix X,fix Y,int Id,int Clk) : enemy((fix)120,(fix)48,Id,Clk)
{
    if(q30_eflag5(Id))      // (2.55/3.0: where the screen places it; flag 6 half a tile right)
    {
        const Q30GuyData *g = q30_guy_data(Id & 0xFFF);
        x = (g->editorflags & 0x20) ? X+8 : X;
        y = Y;
    }
    hzsz = 32; // can't be jumped.
    flameclk=0;
    misc=clk;                                                 // total head count
    clk3=clk;                                                 // live head count
    clk=0;
    clk2=60;                                                  // fire ball clock
    //    hp=(guysbuf[eGLEEOK2+(misc-2)].misc2)*(misc-1)*zc_hero_dmgmult()+guysbuf[eGLEEOK2+(misc-2)].hp;
    hp=(guysbuf[id&0xFFF].misc2)*(misc-1)*zc_hero_dmgmult()+guysbuf[id&0xFFF].hp;
    dir = down;
    hxofs=4;
    hxsz=8;
    //    frate=17*4;
    fading=fade_blue_poof;
    
    //nets+5420;
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        /*
            necktile=o_tile+8;
            if (dmisc3)
            {
              necktile+=8;
            }
        */
        necktile=o_tile+dmisc6;
    }
    else
    {
        necktile=s_tile;
    }
}

bool eGleeok::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    // Check if a head was killed somehow...
    if(index+1+clk3>=guys.Count())
        clk3=guys.Count()-index-1;
    if(index+1+misc>=guys.Count())
        misc=guys.Count()-index-1;
    
    //fix for the "kill all enemies" item
    if(hp==-1000)
    {
        for(int i=0; i<clk3; ++i)
        {
            // I haven't seen this fail, but it seems like it ought to be
            // possible, so I'm checking for it. - Saf
            if((((enemy*)guys.spr(index+i+1))->id&0xFFF)!=(id&0xFFF))
                break;
            ((enemy*)guys.spr(index+i+1))->hp=1;                   // re-animate each head,
            ((enemy*)guys.spr(index+i+1))->misc = -1;              // disconnect it,
            ((enemy*)guys.spr(index+i+1))->animate(index+i+1);     // let it animate one frame,
            ((enemy*)guys.spr(index+i+1))->hp=-1000;               // and kill it for good
        }
        
        clk3=0;
        
        for(int i=0; i<misc; i++)
        {
            if((((enemy*)guys.spr(index+i+1))->id&0xFFF)!=(id&0xFFF))
                break;
            ((enemy*)guys.spr(index+i+1))->misc = -2;             // give the signal to disappear
        }
    }
    
    for(int i=0; i<clk3; i++)
    {
        enemy *head = ((enemy*)guys.spr(index+i+1));
        head->dummy_int[1]=necktile;
        
        if(get_bit(quest_rules,qr_NEWENEMYTILES))
        {
            head->dummy_int[2]=o_tile+dmisc8; //connected head tile
            head->dummy_int[3]=o_tile+dmisc9; //flying head tile
        }
        else
        {
            head->dummy_int[2]=necktile+1; //connected head tile
            head->dummy_int[3]=necktile+2; //flying head tile
        }
        
        head->dmisc5=dmisc5; //neck segments
        
        /*
            if (dmisc3)
            {
              head->dummy_bool[0]=true;
            }
        */
        if(head->hclk)
        {
            if(hclk==0)
            {
                hp -= 1000 - head->hp;
                hclk = 33;
                
                if(hitsfx>0) sfx(hitsfx,pan(int(head->x)));
                
                sfx(WAV_EHIT,pan(int(head->x)));
            }
            
            head->hclk = 0;
        }
        
        // Must be set in case of naughty ZScripts
        head->hp = 1000;
    }
    
    if(hp<=(guysbuf[id&0xFFF].misc2)*(clk3-1)*zc_hero_dmgmult())
    {
        ((enemy*)guys.spr(index+clk3))->misc = -1;              // give signal to fly off
        hp=(guysbuf[id&0xFFF].misc2)*(--clk3)*zc_hero_dmgmult();
    }
    
    if(!dmisc3)
    {
        if(++clk2>72 && !(zc_game_rand()&3))
        {
            int i=zc_game_rand()%misc;
            enemy *head = ((enemy*)guys.spr(index+i+1));
            addEwpn(head->x,head->y,head->z,wpn,3,wdp,dir,getUID(),head->q30_fz_px());
            sfx(fire_sfx(this,wpn),pan(int(x)));
            clk2=0;
        }
    }
    else
    {
        if(++clk2>100 && !(zc_game_rand()&3))
        {
            enemy *head = ((enemy*)guys.spr(zc_game_rand()%misc+index+1));
            head->timer=zc_game_rand()%50+50;
            clk2=0;
        }
    }
    
    if(q30_out_of_hp(this))
    {
        for(int i=0; i<misc; i++)
            ((enemy*)guys.spr(index+i+1))->misc = -2;             // give the signal to disappear
            
        if(flags&guy_neverret) never_return(index);
    }
    
    return enemy::animate(index);
}

int eGleeok::takehit(weapon*)
{
    return 0;
}

void eGleeok::draw(BITMAP *dest)
{
    tile=o_tile;
    
    if(dying)
    {
        enemy::draw(dest);
        return;
    }
    
    int f=clk/17;
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        // body
        xofs=-8;
        yofs=32;
        
        switch(f)
        
        {
        case 0:
            tile+=0;
            break;
            
        case 1:
            tile+=2;
            break;
            
        case 2:
            tile+=4;
            break;
            
        default:
            tile+=6;
            break;
        }
    }
    else
    {
        // body
        xofs=-8;
        yofs=32;
        
        switch(f)
        {
        case 0:
            tile+=0;
            break;
            
        case 2:
            tile+=4;
            break;
            
        default:
            tile+=2;
            break;
        }
    }
    
    enemy::drawblock(dest,15);
}

void eGleeok::draw2(BITMAP *dest)
{
    // the neck stub
    tile=necktile;
    xofs=0;
    yofs=playing_field_offset;
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        tile+=((clk&24)>>3);
    }
    
    /*
      else
      {
        tile=145;
      }
    */
    /*
      if(hp>0 && !dont_draw())
      sprite::draw(dest);
      */
    if(hp > 0 && !dont_draw())
    {
        if((tmpscr->flags3&fINVISROOM)&& !(current_item(itype_amulet)))
            sprite::drawcloaked(dest);
        else
            sprite::draw(dest);
    }
}

esGleeok::esGleeok(fix X,fix Y,int Id,int Clk, sprite * prnt) : enemy(X,Y,Id,Clk), parent(prnt)
{
    xoffset=0;
    yoffset=(fix)((dmisc5*4+2));
//  dummy_bool[0]=false;
    timer=0;
    /*  fixing */
    hp=1000;
    step=1;
    item_set=0;
    //x=120; y=70;
    x = xoffset+parent->x;
    y = yoffset+parent->y;
    hxofs=4;
    hxsz=8;
    yofs=playing_field_offset;
    clk2=clk;                                                 // how long to wait before moving first time
    clk=0;
    mainguy=count_enemy=false;
    dir=zc_game_rand();
    clk3=((dir&2)>>1)+2;                                      // left or right
    dir&=1;                                                   // up or down
    dmisc5=vbound(dmisc5,1,255);
    
    for(int i=0; i<dmisc5; i++)
    {
        nxoffset[i] = 0;
        nyoffset[i] = 0;
        nx[i] = ((((i*(int)x) + (dmisc5-i)*((int)parent->x))) /dmisc5);
        ny[i] = ((((i*(int)y) + (dmisc5-i)*((int)parent->y))) /dmisc5);
    }
    
    necktile=0;
    //TODO compatibility? -DD
    /*
    for(int i=0; i<4; i++)
    {
      nx[i]=124;
      ny[i]=i*6+48;
    }*/
    bgsfx=-1;
    //no need for deadsfx
}

bool esGleeok::animate(int index)
{
    // don't call removearmos() - it's a segment.
    
    dmisc5=vbound(dmisc5,1,255);
    
    if(misc == 0)
    {
        x = (xoffset+parent->x);
        y = (yoffset+parent->y);
        
        for(int i=0; i<dmisc5; i++)
        {
            nx[i] = ((((i*(int)x) + (dmisc5-i)*((int)parent->x))) /dmisc5) + 3 + nxoffset[i];
            ny[i] = ((((i*(int)y) + (dmisc5-i)*((int)parent->y))) /dmisc5) + nyoffset[i];
        }
    }
    
    //  set up the head tiles
//  headtile=nets+5588;                                       //5580, actually.  must adjust for direction later on
    /*
      if (dummy_bool[0])                                        //if this is a flame gleeok
      {
        headtile+=180;
      }
    */
    headtile=dummy_int[2];                                       //5580, actually.  must adjust for direction later on
    flyingheadtile=dummy_int[3];
    
    //  set up the neck tiles
    necktile=dummy_int[1];
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        necktile+=((clk&24)>>3);
    }
    
    /*
      else
      {
        necktile=145;
      }
    */
    //    ?((dummy_bool[0])?(nets+4052+(16+((clk&24)>>3))):(nets+4040+(8+((clk&24)>>3)))):145)
    
    switch(misc)
    {
    case 0:                                                 // live head
        //  set up the attached head tiles
        tile=headtile;
        
        if(get_bit(quest_rules,qr_NEWENEMYTILES))
        {
            tile+=((clk&24)>>3);
            /*
              if (dummy_bool[0]) {
              tile+=1561;
              }
              */
        }
        
        /*
            else
            {
              tile=146;
            }
        */
        if(++clk2>=0 && !(clk2&3))
        {
            if(y<= (int)parent->y + 8) dir=down;
            
            if(y>= (int)parent->y + dmisc5*8) dir = up;
            
            if(y<= (int)parent->y + 10 && !(zc_game_rand()&31))
            {
                dir^=1;
            }
            
            fix tempx = x;
            fix tempy = y;
            
            sprite::move(step);
            xoffset += (x-tempx);
            yoffset += (y-tempy);
            
            if(clk2>=4)
            {
                clk3^=1;
                clk2=-4;
            }
            else
            {
                if(x <= (int)parent->x-(dmisc5*6))
                {
                    clk3=right;
                }
                
                if(x >= (int)parent->x+(dmisc5*6))
                {
                    clk3=left;
                }
                
                if(y <= (int)parent->y+(dmisc5*6) && !(zc_game_rand()&15))
                {
                    clk3^=1;                                        // x jig
                }
                else
                {
                    if(y<=(int)parent->y+(dmisc5*4) && !(zc_game_rand()&31))
                    {
                        clk3^=1;                                      // x switch back
                    }
                    
                    clk2=-4;
                }
            }
            
            zc_swap(dir,clk3);
            tempx = x;
            tempy = y;
            sprite::move(step);
            xoffset += (x-tempx);
            yoffset += (y-tempy);
            zc_swap(dir,clk3);
            
            for(int i=1; i<dmisc5; i++)
            {
                nxoffset[i] = (zc_game_rand()%3);
                nyoffset[i] = (zc_game_rand()%3);
            }
        }
        
        break;
        
    case 1:                                                 // flying head
        if(clk>=0)
        
        {
            variable_walk_8(rate,homing,hrate,spw_floater);
        }
        
        break;
        
        // the following are messages sent from the main guy...
    case -1:                                                // got chopped off
    {
        misc=1;
        superman=1;
        hxofs=xofs=0;
        hxsz=16;
        cs=8;
        clk=-24;
        clk2=40;
        dir=(zc_game_rand()&7)+8;
        step=8.0/9.0;
    }
    break;
    
    case -2:                                                // the big guy is dead
        return true;
    }
    
    if(timer)
    {
        if(!(timer%8))
        {
            FireBreath(true);
        }
        
        --timer;
    }
    
    return enemy::animate(index);
}

int esGleeok::takehit(weapon *w)
{
    if(misc == 1 && q30_eflag(7))   // (2.55/3.0's flag: weapons do nothing to a flying head)
    {
        if(dying)
            return 0;

        switch(w->id)
        {
        case wLitBomb: case wLitSBomb: case wBait: case wWhistle: case wFire: case wWind:
        case wSSparkle: case wFSparkle: case wPhantom:
            return 0;

        case wHookshot: case wBrang: case wBeam: case wArrow: case wMagic: case wBomb: case wSBomb:
            sfx(WAV_CHINK,pan(int(x)));
        }

        return 1;
    }

    int ret = enemy::takehit(w);
    
    if(ret==-1)
        return q30_active() ? -2 : 2; // force it to wait a frame before checking sword attacks again
        
    return ret;
}

void esGleeok::draw(BITMAP *dest)
{
    dmisc5=vbound(dmisc5,1,255);
    
    switch(misc)
    {
    case 0:                                                 //neck
        if(!dont_draw())
        {
            // (through a 3.0 scrolling region's camera, as sprite::draw; 0 otherwise)
            const int camx = q30_draw_cam_x, pfo = playing_field_offset - q30_draw_cam_y;

            for(int i=1; i<dmisc5; i++)                              //draw the neck
            {
                if(get_bit(quest_rules,qr_NEWENEMYTILES))
                {
                    if((tmpscr->flags3&fINVISROOM)&& !(current_item(itype_amulet)))
                        overtilecloaked16(dest,necktile+(i*dmisc7),nx[i]-4-camx,ny[i]+pfo,0);
                    else
                        overtile16(dest,necktile+(i*dmisc7),nx[i]-4-camx,ny[i]+pfo,cs,0);
                }
                else
                {
                    if((tmpscr->flags3&fINVISROOM)&& !(current_item(itype_amulet)))
                        overtilecloaked16(dest,necktile,nx[i]-4-camx,ny[i]+pfo,0);
                    else
                        overtile16(dest,necktile,nx[i]-4-camx,ny[i]+pfo,cs,0);
                }
            }
        }
        
        break;
        
    case 1:                                                 //flying head
        tile=flyingheadtile;
        
        if(get_bit(quest_rules,qr_NEWENEMYTILES))
        {
            tile+=((clk&24)>>3);
            break;
        }
        
        /*
            else
            {
              tile=(clk&1)?147:148;
              break;
            }
        */
    }
}

void esGleeok::draw2(BITMAP *dest)
{
    enemy::draw(dest);
}

ePatra::ePatra(fix ,fix ,int Id,int Clk) : enemy((fix)128,(fix)48,Id,Clk)
{
    adjusted=false;
    dir=(zc_game_rand()&7)+8;
    //step=0.25;
    flycnt=dmisc1;
    flycnt2=dmisc2;
    loopcnt=0;

    if(dmisc6<short(1))dmisc6=1; // ratio cannot be 0!

    // 2.55/3.0 (upstream ePatra::init_size_flags over the enemy's own): the size tab's draw Y
    // offset takes the playing field's offset once more
    if(q30_sizeflags & 0x100)
        yofs += q30_quest_rule(319) ? playing_field_offset : original_playing_field_offset;
}

// A Patra ring's angle, diff*PI/half, the way x64 computes it: /fp:fast makes the division a
// multiply by 1/half and folds PI*(1/half) into one constant (for 42 that is an ulp under
// PI/42), where GCC and Clang would multiply by PI and then divide. The volatile temps hold
// every compiler and CPU to the x64 steps. (The ring's cos/sin products need none: no build
// fuses them, see ZC_SAME_RESULTS_OPTIONS.)
static double patra_ring_angle(double diff, double half)
{
    volatile double d = diff;
    volatile double inv = 1.0/half;
    volatile double scale = PI*inv;
    return d*scale;
}

bool ePatra::animate(int index)
{
    if(dying)
    {
        for(int i=index+1; i<index+flycnt+flycnt2+1; i++)
        {
            ((enemy*)guys.spr(i))->hp = -1000;
        }
        
        return Dead(index);
    }
    
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    variable_walk_8(rate,homing,hrate,spw_floater);
    
    if(++clk2>84)
    {
        clk2=0;
        
        if(loopcnt)
            --loopcnt;
        else
        {
            if((misc%dmisc6)==0)
                loopcnt=dmisc7;
        }
        
        ++misc;
    }
    
    double size=1;
    
    for(int i=index+1; i<index+flycnt+1; i++)
    {
        //outside ring
        if(!adjusted)
        {
            if(get_bit(quest_rules,qr_NEWENEMYTILES))
            {
                ((enemy*)guys.spr(i))->o_tile=o_tile+dmisc8;
            }
            else
            {
                ((enemy*)guys.spr(i))->o_tile=o_tile+1;
            }
            
            ((enemy*)guys.spr(i))->cs=dmisc9;
            ((enemy*)guys.spr(i))->hp=dmisc3;
        }
        
        if(((enemy*)guys.spr(i))->hp <= 0)
        {
            for(int j=i; j<index+flycnt+flycnt2; j++)
            {
                guys.swap(j,j+1);
            }
            
            --flycnt;
        }
        else
        {
            int pos2 = ((enemy*)guys.spr(i))->misc;
            double a2 = patra_ring_angle(clk2-pos2*84.0/(dmisc1 == 0 ? 1 : dmisc1), 42);
            
            if(!dmisc4)
            {
                //maybe playing_field_offset here?
                if(loopcnt>0)
                {
                    guys.spr(i)->x =  zc_cos(a2+PI/2)*56*size - zc_sin(pos2*PI*2/(dmisc1 == 0 ? 1 : dmisc1))*28*size;
                    guys.spr(i)->y = -zc_sin(a2+PI/2)*56*size + zc_cos(pos2*PI*2/(dmisc1 == 0 ? 1 : dmisc1))*28*size;
                }
                else
                {
                    guys.spr(i)->x =  zc_cos(a2+PI/2)*28*size;
                    guys.spr(i)->y = -zc_sin(a2+PI/2)*28*size;
                }
                
                temp_x=guys.spr(i)->x;
                temp_y=guys.spr(i)->y;
            }
            else
            {
                circle_x =  zc_cos(a2+PI/2)*42;
                circle_y = -zc_sin(a2+PI/2)*42;
                
                if(loopcnt>0)
                {
                    guys.spr(i)->x =  zc_cos(a2+PI/2)*42;
                    guys.spr(i)->y = (-zc_sin(a2+PI/2)-zc_cos(pos2*PI*2/(dmisc1 == 0 ? 1 : dmisc1)))*21;
                }
                else
                {
                    guys.spr(i)->x = circle_x;
                    guys.spr(i)->y = circle_y;
                }
                
                temp_x=circle_x;
                temp_y=circle_y;
            }
            
            double ddir=zc_atan2(double(temp_y),double(temp_x));
            
            if((ddir<=(((-5)*PI)/8))&&(ddir>(((-7)*PI)/8)))
            {
                guys.spr(i)->dir=l_down;
            }
            else if((ddir<=(((-3)*PI)/8))&&(ddir>(((-5)*PI)/8)))
            {
                guys.spr(i)->dir=left;
            }
            else if((ddir<=(((-1)*PI)/8))&&(ddir>(((-3)*PI)/8)))
            {
                guys.spr(i)->dir=l_up;
            }
            else if((ddir<=(((1)*PI)/8))&&(ddir>(((-1)*PI)/8)))
            {
                guys.spr(i)->dir=up;
            }
            else if((ddir<=(((3)*PI)/8))&&(ddir>(((1)*PI)/8)))
            {
                guys.spr(i)->dir=r_up;
            }
            else if((ddir<=(((5)*PI)/8))&&(ddir>(((3)*PI)/8)))
            {
                guys.spr(i)->dir=right;
            }
            else if((ddir<=(((7)*PI)/8))&&(ddir>(((5)*PI)/8)))
            {
                guys.spr(i)->dir=r_down;
            }
            else
            {
                guys.spr(i)->dir=down;
            }
            
            guys.spr(i)->x += x;
            guys.spr(i)->y += y;
        }
    }
    
    if(dmisc5==1)
    {
        if(!(zc_game_rand()&127))
        {
            addEwpn(x,y,z,wpn,3,wdp,dir,getUID(),q30_fz_px());
            sfx(fire_sfx(this,wpn),pan(int(x)));
        }
    }
    
    size=.5;
    
    if(flycnt2)
    {
        for(int i=index+flycnt+1; i<index+flycnt+flycnt2+1; i++)//inner ring
        {
            if(!adjusted)
            {
                ((enemy*)guys.spr(i))->hp=12*zc_hero_dmgmult();
                
                if(get_bit(quest_rules,qr_NEWENEMYTILES))
                {
                    switch(dmisc5)
                    {
                        // Center eye shoots projectiles; make room for its firing tiles
                    case 1:
                        ((enemy*)guys.spr(i))->o_tile=o_tile+120;
                        break;
                        
                        // Center eyes does not shoot; use tiles two rows below for inner eyes.
                    default:
                    case 2:
                        ((enemy*)guys.spr(i))->o_tile=o_tile+40;
                        break;
                    }
                }
                else
                {
                    ((enemy*)guys.spr(i))->o_tile=o_tile+1;
                }
                
                ((enemy*)guys.spr(i))->cs=dmisc9;
            }
            
            if(flycnt>0)
            {
                ((enemy*)guys.spr(i))->superman=true;
            }
            else
            {
                ((enemy*)guys.spr(i))->superman=false;
            }
            
            if(((enemy*)guys.spr(i))->hp <= 0)
            {
                for(int j=i; j<index+flycnt+flycnt2; j++)
                {
                    guys.swap(j,j+1);
                }
                
                --flycnt2;
            }
            else
            {
                if(dmisc5==2)
                {
                    if(!(zc_game_rand()&127))
                    {
                        addEwpn(guys.spr(i)->x,guys.spr(i)->y,guys.spr(i)->z,wpn,3,wdp,dir,getUID(),guys.spr(i)->q30_fz_px());
                        sfx(fire_sfx(this,wpn),pan(int(x)));
                    }
                }
                
                int pos2 = ((enemy*)guys.spr(i))->misc;
                double a2 = patra_ring_angle(clk2-pos2*84/(dmisc2==0 ? 1 : dmisc2), 42);
                
                if(dmisc4==0)
                {
                    if(loopcnt>0)
                    {
                        guys.spr(i)->x =  zc_cos(a2+PI/2)*56*size - zc_sin(pos2*PI*2/(dmisc2==0? 1 : dmisc2))*28*size;
                        guys.spr(i)->y = -zc_sin(a2+PI/2)*56*size + zc_cos(pos2*PI*2/(dmisc2==0?1:dmisc2))*28*size;
                    }
                    else
                    {
                        guys.spr(i)->x =  zc_cos(a2+PI/2)*28*size;
                        guys.spr(i)->y = -zc_sin(a2+PI/2)*28*size;
                    }
                    
                    temp_x=guys.spr(i)->x;
                    temp_y=guys.spr(i)->y;
                }
                else
                {
                    circle_x =  zc_cos(a2+PI/2)*42*size;
                    circle_y = -zc_sin(a2+PI/2)*42*size;
                    
                    if(loopcnt>0)
                    {
                        guys.spr(i)->x =  zc_cos(a2+PI/2)*42*size;
                        guys.spr(i)->y = (-zc_sin(a2+PI/2)-zc_cos(pos2*PI*2/(dmisc2 == 0 ? 1 : dmisc2)))*21*size;
                    }
                    else
                    {
                        guys.spr(i)->x = circle_x;
                        guys.spr(i)->y = circle_y;
                    }
                    
                    temp_x=circle_x;
                    temp_y=circle_y;
                }
                
                double ddir=zc_atan2(double(temp_y),double(temp_x));
                
                if((ddir<=(((-5)*PI)/8))&&(ddir>(((-7)*PI)/8)))
                {
                    guys.spr(i)->dir=l_down;
                }
                else if((ddir<=(((-3)*PI)/8))&&(ddir>(((-5)*PI)/8)))
                {
                    guys.spr(i)->dir=left;
                }
                else if((ddir<=(((-1)*PI)/8))&&(ddir>(((-3)*PI)/8)))
                {
                    guys.spr(i)->dir=l_up;
                }
                else if((ddir<=(((1)*PI)/8))&&(ddir>(((-1)*PI)/8)))
                {
                    guys.spr(i)->dir=up;
                }
                else if((ddir<=(((3)*PI)/8))&&(ddir>(((1)*PI)/8)))
                {
                    guys.spr(i)->dir=r_up;
                }
                else if((ddir<=(((5)*PI)/8))&&(ddir>(((3)*PI)/8)))
                {
                    guys.spr(i)->dir=right;
                }
                else if((ddir<=(((7)*PI)/8))&&(ddir>(((5)*PI)/8)))
                {
                    guys.spr(i)->dir=r_down;
                }
                else
                {
                    guys.spr(i)->dir=down;
                }
                
                guys.spr(i)->x += x;
                guys.spr(i)->y = y-guys.spr(i)->y;
                
            }
        }
    }
    
    adjusted=true;
    return enemy::animate(index);
}

void ePatra::draw(BITMAP *dest)
{
    tile=o_tile;
    update_enemy_frame();
    enemy::draw(dest);
}

int ePatra::defend(int wpnId, int *power, int edef, int unblockable)
{
    int ret = enemy::defend(wpnId, power, edef, unblockable);
    
    if(ret < 0 && (flycnt||flycnt2))
        return 0;
        
    return ret;
}

esPatra::esPatra(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    //cs=8;
    item_set=0;
    misc=clk;
    clk = -((misc*21)>>1)-1;
    yofs=playing_field_offset;
    hyofs=2;
    hxsz=hysz=12;
    hxofs=2;

    if(q30_active())    // (upstream: one tile, whatever the size tab says; the draw offset as the quest's rule)
    {
        extend = 0;
        txsz = tysz = 1;
        yofs = q30_quest_rule(319) ? playing_field_offset : original_playing_field_offset;
    }
mainguy=count_enemy=false;
    bgsfx=-1;
    //o_tile=0;
    flags &= (~guy_neverret);
    deadsfx = WAV_EDEAD;
    hitsfx = WAV_EHIT;
}

bool esPatra::animate(int index)
{
    if(dying)
        return Dead(index);
        
    return enemy::animate(index);
}

void esPatra::draw(BITMAP *dest)
{
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        tile = o_tile+(clk&3);
        
        switch(dir)                                             //directions get screwed up after 8.  *shrug*
        {
        case up:                                              //u
            flip=0;
            break;
            
        case down:                                            //d
            flip=0;
            tile+=4;
            break;
            
        case left:                                            //l
            flip=0;
            tile+=8;
            break;
            
        case right:                                           //r
            flip=0;
            tile+=12;
            break;
            
        case l_up:                                            //ul
            flip=0;
            tile+=20;
            break;
            
        case r_up:                                            //ur
            flip=0;
            tile+=24;
            break;
            
        case l_down:                                          //dl
            flip=0;
            tile+=28;
            break;
            
        case r_down:                                          //dr
            flip=0;
            tile+=32;
            break;
        }
    }
    else
    {
        tile = o_tile+((clk&2)>>1);
    }
    
    if(clk>=0)
        enemy::draw(dest);
}

#include "port/game/q30_patra.h"     // 2.55/3.0: upstream's reworked Patra

ePatraBS::ePatraBS(fix ,fix ,int Id,int Clk) : enemy((fix)128,(fix)48,Id,Clk)
{
    adjusted=false;
    dir=(zc_game_rand()&7)+8;
    step=0.25;
    //flycnt=6; flycnt2=0;
    flycnt=dmisc1;
    flycnt2=0; // PatraBS doesn't have inner rings!
    loopcnt=0;
    hxsz = 32;
    hxofs=-8;

    if(q30_sizeflags)   // (2.55/3.0, upstream ePatraBS::init_size_flags: the size tab's hit width and X offset, else these)
    {
        q30_init_size_flags();

        if(!(q30_sizeflags & 0x004)) hxsz = 32;
        if(!(q30_sizeflags & 0x020)) hxofs = -8;
    }

    if(dmisc6<short(1))dmisc6=1; // ratio cannot be 0!

    //nets+4480;
}

bool ePatraBS::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    variable_walk_8(rate,homing,hrate,spw_floater);
    
    if(++clk2>90)
    {
        clk2=0;
        
        if(loopcnt)
            --loopcnt;
        else
        {
            if((misc%dmisc6)==0)
                loopcnt=dmisc7;
        }
        
        ++misc;
    }
    
    //    double size=1;;
    for(int i=index+1; i<index+flycnt+1; i++)
    {
        if(!adjusted)
        {
            ((enemy*)guys.spr(i))->hp=dmisc3;
            
            if(get_bit(quest_rules,qr_NEWENEMYTILES))
            {
                ((enemy*)guys.spr(i))->o_tile=o_tile+dmisc8;
            }
            else
            {
                ((enemy*)guys.spr(i))->o_tile=o_tile+1;
            }
            
            ((enemy*)guys.spr(i))->cs = dmisc9;
        }
        
        if(((enemy*)guys.spr(i))->hp <= 0)
        {
            for(int j=i; j<index+flycnt+flycnt2; j++)
            {
                guys.swap(j,j+1);
            }
            
            --flycnt;
        }
        else
        {
            int pos2 = ((enemy*)guys.spr(i))->misc;
            double a2 = patra_ring_angle(clk2-pos2*90/(dmisc1==0?1:dmisc1), 45);
            temp_x =  zc_cos(a2+PI/2)*45;
            temp_y = -zc_sin(a2+PI/2)*45;
            
            if(loopcnt>0)
            {
                guys.spr(i)->x =  zc_cos(a2+PI/2)*45;
                guys.spr(i)->y = (-zc_sin(a2+PI/2)-zc_cos(pos2*PI*2/(dmisc1==0?1:dmisc1)))*22.5;
            }
            else
            {
                guys.spr(i)->x = temp_x;
                guys.spr(i)->y = temp_y;
            }
            
            double ddir=zc_atan2(double(temp_y),double(temp_x));
            
            if((ddir<=(((-5)*PI)/8))&&(ddir>(((-7)*PI)/8)))
            {
                guys.spr(i)->dir=l_down;
            }
            else if((ddir<=(((-3)*PI)/8))&&(ddir>(((-5)*PI)/8)))
            {
                guys.spr(i)->dir=left;
            }
            else if((ddir<=(((-1)*PI)/8))&&(ddir>(((-3)*PI)/8)))
            {
                guys.spr(i)->dir=l_up;
            }
            else if((ddir<=(((1)*PI)/8))&&(ddir>(((-1)*PI)/8)))
            {
                guys.spr(i)->dir=up;
            }
            else if((ddir<=(((3)*PI)/8))&&(ddir>(((1)*PI)/8)))
            {
                guys.spr(i)->dir=r_up;
            }
            else if((ddir<=(((5)*PI)/8))&&(ddir>(((3)*PI)/8)))
            {
                guys.spr(i)->dir=right;
            }
            else if((ddir<=(((7)*PI)/8))&&(ddir>(((5)*PI)/8)))
            {
                guys.spr(i)->dir=r_down;
            }
            else
            {
                guys.spr(i)->dir=down;
            }
            
            guys.spr(i)->x += x;
            guys.spr(i)->y += y;
        }
    }
    
    adjusted=true;
    return enemy::animate(index);
}

void ePatraBS::draw(BITMAP *dest)
{
    tile=o_tile;
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        double ddir=zc_atan2(double(y-(Link.y)),double(Link.x-x));
        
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
        
        switch(lookat)                                          //directions get screwed up after 8.  *shrug*
        {
        case up:                                              //u
            flip=0;
            break;
            
        case down:                                            //d
            flip=0;
            tile+=8;
            break;
            
        case left:                                            //l
            flip=0;
            tile+=40;
            break;
            
        case right:                                           //r
            flip=0;
            tile+=48;
            break;
            
        case l_up:                                            //ul
            flip=0;
            tile+=80;
            break;
            
        case r_up:                                            //ur
            flip=0;
            tile+=88;
            break;
            
        case l_down:                                          //dl
            flip=0;
            tile+=120;
            break;
            
        case r_down:                                          //dr
            flip=0;
            tile+=128;
            break;
        }
        
        tile+=(2*(clk&3));
        xofs-=8;
        yofs-=8;
        drawblock(dest,15);
        xofs+=8;
        yofs+=8;
    }
    else
    {
        flip=(clk&1);
        xofs-=8;
        yofs-=8;
        enemy::draw(dest);
        xofs+=16;
        enemy::draw(dest);
        yofs+=16;
        enemy::draw(dest);
        xofs-=16;
        enemy::draw(dest);
        xofs+=8;
        yofs-=8;
    }
}

int ePatraBS::defend(int wpnId, int *power, int edef, int unblockable)
{
    int ret = enemy::defend(wpnId, power, edef, unblockable);
    
    if(ret < 0 && (flycnt||flycnt2))
        return 0;
        
    return ret;
}

// 2.55/3.0: the big Patra whose orbiters are being made (upstream passes it to esPatraBS)
static enemy *q30_patra_parent = NULL;

esPatraBS::esPatraBS(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    //cs=csBOSS;
    item_set=0;
    misc=clk;
    clk = -((misc*21)>>1)-1;
    yofs=playing_field_offset;
    hyofs=2;
    hxsz=hysz=16;

    // 2.55/3.0 (upstream's esPatraBS): what the Patra's size tab overrides, the orbiter takes
    // from the Patra (its hit size 16x16, Y offset 2 and the playing field's draw offset else)
    if(const enemy *p = q30_active() ? q30_patra_parent : NULL)
    {
        const long pf = p->q30_sizeflags;
        if((pf & 0x001) && txsz > 0) { txsz = p->txsz; if(txsz > 1) extend = 3; }
        if((pf & 0x002) && tysz > 0) { tysz = p->tysz; if(tysz > 1) extend = 3; }
        if(pf & 0x004) hxsz = p->hxsz;
        if(pf & 0x008) hysz = p->hysz;
        if((pf & 0x010) && hzsz >= 0) hzsz = p->hzsz;
        if(pf & 0x020) hxofs = p->hxofs;
        if(pf & 0x040) hyofs = p->hyofs;
        if(pf & 0x080) xofs = p->xofs;
        yofs = (pf & 0x100) ? p->yofs : (q30_quest_rule(319) ? playing_field_offset : original_playing_field_offset);
    }
bgsfx=-1;
    mainguy=count_enemy=false;
    deadsfx = WAV_EDEAD;
    hitsfx = WAV_EHIT;
    flags &= ~guy_neverret;
}

bool esPatraBS::animate(int index)
{
    if(dying)
        return Dead(index);
    
    return enemy::animate(index);
}

void esPatraBS::draw(BITMAP *dest)
{
    tile=o_tile;
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        switch(dir)                                             //directions get screwed up after 8.  *shrug*
        {
        case up:                                              //u
            flip=0;
            break;
            
        case down:                                            //d
            flip=0;
            tile+=4;
            break;
            
        case left:                                            //l
            flip=0;
            tile+=8;
            break;
            
        case right:                                           //r
            flip=0;
            tile+=12;
            break;
            
        case l_up:                                            //ul
            flip=0;
            tile+=20;
            break;
            
        case r_up:                                            //ur
            flip=0;
            tile+=24;
            break;
            
        case l_down:                                          //dl
            flip=0;
            tile+=28;
            break;
            
        case r_down:                                          //dr
            flip=0;
            tile+=32;
            break;
        }
        
        tile += ((clk&6)>>1);
    }
    else
    {
        tile += (clk&4)?1:0;
    }
    
    if(clk>=0)
        enemy::draw(dest);
}


/**********************************/
/**********  Misc Code  ***********/
/**********************************/

void addEwpn(int x,int y,int z,int id,int type,int power,int dir, int parentid, int fakez)
{
    if(id>wEnemyWeapons || (id >= wScript1 && id <= wScript10))
        Ewpns.add(new weapon((fix)x,(fix)y,(fix)z,id,type,power,dir, -1, parentid));

    if(fakez > 0 && Ewpns.Count() > 0)
        Ewpns.spr(Ewpns.Count()-1)->fakez = long(fakez) * 10000;
}

int hit_enemy(int index, int wpnId,int power,int wpnx,int wpny,int dir, int enemyHitWeapon)
{
    // Kludge
    weapon *w = new weapon((fix)wpnx,(fix)wpny,(fix)0,wpnId,0,power,dir,enemyHitWeapon,-1,false);
    int ret= ((enemy*)guys.spr(index))->takehit(w);
    delete w;
    return ret;
}

void enemy_scored(int index)
{
    ((enemy*)guys.spr(index))->scored=true;
}

void addguy(int x,int y,int id,int clk,bool mainguy)
{
    guy *g = new guy((fix)x,(fix)(y+(isdungeon()?1:0)),id,get_bit(quest_rules,qr_NOGUYPOOF)?0:clk,mainguy);
    guys.add(g);
}

void additem(int x,int y,int id,int pickup)
{
    item *i = new item(fix(x), fix(y - get_bit(quest_rules, qr_NOITEMOFFSET)), fix(0), id, pickup, 0);
    items.add(i);
}

void additem(int x,int y,int id,int pickup,int clk)
{
    item *i = new item((fix)x,(fix)y-(get_bit(quest_rules, qr_NOITEMOFFSET)),(fix)0,id,pickup,clk);
    items.add(i);
}

void kill_em_all()
{
    for(int i=0; i<guys.Count(); i++)
    {
        enemy *e = ((enemy*)guys.spr(i));
        
        if(e->flags&(1<<3) && !(e->family == eeGHINI && e->dmisc1 == 1)) continue;
        
        e->kickbucket();
    }
}

bool q30_can_kill_em_all()
{
    for(int i=0; i<guys.Count(); i++)
    {
        enemy *e = ((enemy*)guys.spr(i));

        if((e->flags&(1<<3)) && !(e->family == eeGHINI && e->dmisc1 == 1)) continue;

        if(!e->superman)
            return true;
    }

    return false;
}

// For Link's hit detection. Don't count them if they are stunned or are guys.
int GuyHit(int tx,int ty,int tz,int txsz,int tysz,int tzsz)
{
    for(int i=0; i<guys.Count(); i++)
    {
        if(guys.spr(i)->hit(tx,ty,tz,txsz,tysz,tzsz))
        {
	    if(((enemy*)guys.spr(i))->stunclk==0 && ((enemy*)guys.spr(i))->q30_frozenclock==0     // (2.55/3.0: nor frozen)
                    && (!get_bit(quest_rules, qr_SAFEENEMYFADE) || ((enemy*)guys.spr(i))->fading != fade_flicker)
                    &&(((enemy*)guys.spr(i))->d->family != eeGUY || ((enemy*)guys.spr(i))->dmisc1)
                    && !(q30_active() && (((enemy*)guys.spr(i))->flags & Q30_GUY_NO_CONTACT)))     // (2.55/3.0: "No Contact Damage")
            {
                return i;
            }
        }
    }
    
    return -1;
}

// For Link's hit detection. Count them if they are dying. //This needs a quest rule, or enemy flag, Dying Enemy Doesn't  Hurt Link
int GuyHit(int index,int tx,int ty,int tz,int txsz,int tysz,int tzsz)
{
    enemy *e = (enemy*)guys.spr(index);
    
    if(e->hp > 0)
        return -1;
        
    bool d = e->dying;
    int hc = e->hclk;
    e->dying = false;
    e->hclk = 0;
    bool hit = e->hit(tx,ty,tz,txsz,tysz,tzsz);
    e->dying = d;
    e->hclk = hc;
    
    return hit ? index : -1;
}

bool hasMainGuy()
{
    for(int i=0; i<guys.Count(); i++)
    {
        if(((enemy*)guys.spr(i))->mainguy)
        {
            // (a 3.0 scrolling region: another screen's enemies don't keep this one's room shut)
            const int scr = q30_region_sprite_screen(guys.spr(i)->getUID());

            if(scr >= 0 && scr != currscr)
                continue;

            return true;
        }
    }
    
    return false;
}

void EatLink(int index)
{
    ((eStalfos*)guys.spr(index))->eatlink();
}

void GrabLink(int index)
{
    ((eWallM*)guys.spr(index))->grablink();
}

bool CarryLink()
{
    for(int i=0; i<guys.Count(); i++)
    {
        if(((guy*)(guys.spr(i)))->family==eeWALLM)
        {
            if(((eWallM*)guys.spr(i))->haslink)
            {
                Link.x=guys.spr(i)->x;
                Link.y=guys.spr(i)->y;
                return ((eWallM*)guys.spr(i))->misc > 0;
            }
        }
        
        // Like Likes currently can't carry Link.
        /*
        if(((guy*)(guys.spr(i)))->family==eeLIKE)
        {
          if(((eLikeLike*)guys.spr(i))->haslink)
          {
            Link.x=guys.spr(i)->x;
            Link.y=guys.spr(i)->y;
            return (true);
          }
        }*/
    }
    
    return false;
}

// Move item with guy
void movefairy(fix &x,fix &y,int misc)
{
    int i = guys.idFirst(eITEMFAIRY+0x1000*misc);
    
    if(i!=-1)
    {
        x = guys.spr(i)->x;
        y = guys.spr(i)->y;
    }
}

// Move guy with item (used by FFC scripts and hookshot-dragged fairies)
void movefairy2(fix x,fix y,int misc)
{
    int i = guys.idFirst(eITEMFAIRY+0x1000*misc);
    
    if(i!=-1)
    {
        guys.spr(i)->x = x;
        guys.spr(i)->y = y;
    }
}

void killfairy(int misc)
{
    int i = guys.idFirst(eITEMFAIRY+0x1000*misc);
    guys.del(i);
}

int addenemy(int x,int y,int id,int clk)
{
    return addenemy(x,y,0,id,clk);
}

// Returns number of enemies/segments created
int addenemy(int x,int y,int z,int id,int clk)
{
    if(id <= 0) return 0;
    
    int ret = 0;
    sprite *e=NULL;
    
    switch(guysbuf[id&0xFFF].family)
    {
        //Fixme: possible enemy memory leak. (minor)
    case eeWALK:
        e = new eStalfos((fix)x,(fix)y,id,clk);
        break;
        
    case eeLEV:
        e = new eLeever((fix)x,(fix)y,id,clk);
        break;
        
    case eeTEK:
        e = new eTektite((fix)x,(fix)y,id,clk);
        break;
        
    case eePEAHAT:
        e = new ePeahat((fix)x,(fix)y,id,clk);
        break;
        
    case eeZORA:
        e = new eZora((fix)x,(fix)y,id,clk);
        break;
        
    case eeGHINI:
        e = new eGhini((fix)x,(fix)y,id,clk);
        break;
        
    case eeKEESE:
        e = new eKeese((fix)x,(fix)y,id,clk);
        break;
        
    case eeWIZZ:
        e = new eWizzrobe((fix)x,(fix)y,id,clk);
        break;
        
    case eePROJECTILE:
        e = new eProjectile((fix)x,(fix)y,id,clk);
        break;
        
    case eeWALLM:
        e = new eWallM((fix)x,(fix)y,id,clk);
        break;
        
    case eeAQUA:
        e = new eAquamentus((fix)x,(fix)y,id,clk);
        break;
        
    case eeMOLD:
        e = new eMoldorm((fix)x,(fix)y,id,zc_max(1,zc_min(254,guysbuf[id&0xFFF].misc1)));
        break;
        
    case eeMANHAN:
        e = new eManhandla((fix)x,(fix)y,id,clk);
        break;
        
    case eeGLEEOK:
        e = new eGleeok((fix)x,(fix)y,id,zc_max(1,zc_min(254,guysbuf[id&0xFFF].misc1)));
        break;
        
    case eeGHOMA:
        e = new eGohma((fix)x,(fix)y,id,clk);
        break;
        
    case eeLANM:
        e = new eLanmola((fix)x,(fix)y,id,zc_max(1,zc_min(253,guysbuf[id&0xFFF].misc1)));
        break;
        
    case eeGANON:
        e = new eGanon((fix)x,(fix)y,id,clk);
        break;
        
    case eeFAIRY:
        e = new eItemFairy((fix)x,(fix)y,id+0x1000*clk,clk);
        break;
        
    case eeFIRE:
        e = new eFire((fix)x,(fix)y,id,clk);
        break;
        
    case eeOTHER:
        e = new eOther((fix)x,(fix)y,id,clk);
        break;
        
    case eeSPINTILE:
        e = new eSpinTile((fix)x,(fix)y,id,clk);
        break;
        
        // and these enemies use the misc10/misc2 value
    case eeROCK:
    {
        switch(guysbuf[id&0xFFF].misc10)
        {
        case 1:
            e = new eBoulder((fix)x,(fix)y,id,clk);
            break;
            
        case 0:
        default:
            e = new eRock((fix)x,(fix)y,id,clk);
            break;
        }
        
        break;
    }
    
    case eeTRAP:
    {
        switch(guysbuf[id&0xFFF].misc2)
        {
        case 1:
            e = new eTrap2((fix)x,(fix)y,id,clk);
            break;
            
        case 0:
        default:
            e = new eTrap((fix)x,(fix)y,id,clk);
            break;
        }
        
        break;
    }
    
    case eeDONGO:
    {
        switch(guysbuf[id&0xFFF].misc10)
        {
        case 1:
            e = new eDodongo2((fix)x,(fix)y,id,clk);
            break;
            
        case 0:
        default:
            e = new eDodongo((fix)x,(fix)y,id,clk);
            break;
        }
        
        break;
    }
    
    case eeDIG:
    {
        switch(guysbuf[id&0xFFF].misc10)
        {
        case 1:
            e = new eLilDig((fix)x,(fix)y,id,clk);
            break;
            
        case 0:
        default:
            e = new eBigDig((fix)x,(fix)y,id,clk);
            break;
        }
        
        break;
    }
    
    case eePATRA:
    {
        switch(guysbuf[id&0xFFF].misc10)
        {
        case 1:
            if(q30_patra_reworked(id))  // (2.55/3.0 without qr_HARDCODED_BS_PATRA: upstream's ePatra)
            {
                e = new ePatra30((fix)x,(fix)y,id,clk);
                break;
            }

            e = new ePatraBS((fix)x,(fix)y,id,clk);
            break;
            
        case 0:
        default:
            if(q30_patra_reworked(id))
                e = new ePatra30((fix)x,(fix)y,id,clk);
            else
                e = new ePatra((fix)x,(fix)y,id,clk);
            break;
        }
        
        break;
    }
    
    case eeGUY:
    {
        switch(guysbuf[id&0xFFF].misc10)
        {
        case 1:
            e = new eTrigger((fix)x,(fix)y,id,clk);
            break;
            
        case 0:
        default:
            e = new eNPC((fix)x,(fix)y,id,clk);
            break;
        }
        
        break;
    }
    
    case eeNONE:
        if(guysbuf[id&0xFFF].misc10 ==1)
        {
            e = new eTrigger((fix)x,(fix)y,id,clk);
            break;
            break;
        }
        
    default:
        // 2.55/3.0 quests: the Script 01-20 and Friendly 01-10 enemy families (43-72), which do
        // nothing of their own and are built as upstream's eScript and eFriendly are, the same
        // way as eOther; a friendly one starts with no hitbox. Not with the rule that turns them
        // off (qr_SCRIPT_FRIENDLY_ENEMY_TYPES), which upstream's loader also sets for quests saved
        // by 2.55 builds before 46.
        if(quest_header_zelda_version >= 0x255 && guysbuf[id&0xFFF].family >= 43 && guysbuf[id&0xFFF].family <= 72
           && !q30_quest_rule(Q30_QR_SCRIPT_FRIENDLY_ENEMY_TYPES)
           && !(quest_header_zelda_version == 0x255 && q255_header_build < 46))
        {
            e = new eOther((fix)x,(fix)y,id,clk);
    
            if(guysbuf[id&0xFFF].family >= 63)
                e->hyofs = -32768;

            break;
        }

        // diagnostics (newer quests): an enemy no class is made for, which upstream's addenemy
        // refuses too (a "None" family one whose attribute 10 isn't 1, say)
        if(quest_header_zelda_version >= 0x255 && getenv("ZC_Q30_TRACE"))
            al_trace("q30: addenemy makes nothing for enemy %d (family %d, attribute 10 = %ld)\n", id&0xFFF,
                     (int)guysbuf[id&0xFFF].family, (long)guysbuf[id&0xFFF].misc10);

        return 0;
    }
    
    ret++; // Made one enemy.
    
    if(z && canfall(id))
    {
        e->z = (fix)z;
    }
    
    ((enemy*)e)->ceiling = (z && canfall(id));

    // 2.55/3.0: upstream's class constructors apply the size tab again over their own sizes
    // (init_size_flags), all but Ganon's, Moldorm's, Lanmola's, Gleeok's and Patra's
    if(((enemy*)e)->q30_sizeflags)
    {
        switch(guysbuf[id&0xFFF].family)
        {
        case eeGANON: case eeMOLD: case eeLANM: case eeGLEEOK: case eePATRA:
            break;

        default:
            ((enemy*)e)->q30_init_size_flags();
        }
    }
    
    if(!guys.add(e))
    {
        return 0;
    }
    
    // add segments of segmented enemies
    int c=0;
    
    switch(guysbuf[id&0xFFF].family)
    {
    case eeMOLD:
    {
        byte is=((enemy*)guys.spr(guys.Count()-1))->item_set;
        id &= 0xFFF;
        
        for(int i=0; i<zc_max(1,zc_min(254,guysbuf[id].misc1)); i++)
        {
            //christ this is messy -DD
            int segclk = -i*((int)(8.0/(fix(guysbuf[id&0xFFF].step/100.0))));
            
            if(!guys.add(new esMoldorm((fix)x,(fix)y,id+0x1000,segclk)))
            {
                al_trace("Moldorm segment %d could not be created!\n",i+1);
                
                for(int j=0; j<i+1; j++)
                    guys.del(guys.Count()-1);
                    
                return 0;
            }
            
            if(i>0)
                ((enemy*)guys.spr(guys.Count()-1))->item_set=is;
                
            ret++;
        }
        
        break;
    }
    
    case eeLANM:
    {
        id &= 0xFFF;
        int shft = guysbuf[id].misc2;
        byte is=((enemy*)guys.spr(guys.Count()-1))->item_set;
        
        if(!guys.add(new esLanmola((fix)x,(fix)y,id+0x1000,0)))
        {
            al_trace("Lanmola segment 1 could not be created!\n");
            guys.del(guys.Count()-1);
            return 0;
        }
        
        ret++;
        
        for(int i=1; i<zc_max(1,zc_min(253,guysbuf[id&0xFFF].misc1)); i++)
        {
            if(!guys.add(new esLanmola((fix)x,(fix)y,id+0x2000,-(i<<shft))))
            {
                al_trace("Lanmola segment %d could not be created!\n",i+1);
                
                for(int j=0; j<i+1; j++)
                    guys.del(guys.Count()-1);
                    
                return 0;
            }
            
            ((enemy*)guys.spr(guys.Count()-1))->item_set=is;
            ret++;
        }
    }
    break;
    
    case eeMANHAN:
        id &= 0xFFF;
        
        for(int i=0; i<((!(guysbuf[id].misc2))?4:8); i++)
        {
            enemy *head = new esManhandla((fix)x,(fix)y,id+0x1000,i);
            head->q30_init_size_flags();    // (2.55/3.0: as upstream's esManhandla constructor)

            if(!guys.add(head))
            {
                al_trace("Manhandla head %d could not be created!\n",i+1);
                
                for(int j=0; j<i+1; j++)
                {
                    guys.del(guys.Count()-1);
                }
                
                return 0;
            }
            
            ret++;
            ((enemy*)guys.spr(guys.Count()-1))->frate=guysbuf[id].misc1;
        }
        
        break;
        
    case eeGLEEOK:
    {
        id &= 0xFFF;
        
        for(int i=0; i<zc_max(1,zc_min(254,guysbuf[id&0xFFF].misc1)); i++)
        {
            if(!guys.add(new esGleeok((fix)x,(fix)y,id+0x1000,c, e)))
            {
                al_trace("Gleeok head %d could not be created!\n",i+1);
                
                for(int j=0; j<i+1; j++)
                {
                    guys.del(guys.Count()-1);
                }
                
                return false;
            }
            
            c-=guysbuf[id].misc4;
            ret++;
        }
    }
    break;
    
    
    case eePATRA:
    {
        id &= 0xFFF;
        int outeyes = 0;
        q30_patra_parent = (enemy*)e;
        const bool q30_reworked = q30_patra_reworked(id);   // (its orbiters: upstream's esPatra)

        for(int i=0; i<zc_min(254,guysbuf[id&0xFFF].misc1); i++)
        {
            if(!(q30_reworked?guys.add(new esPatra30((fix)x,(fix)y,id+0x1000,i)):guysbuf[id].misc10?guys.add(new esPatraBS((fix)x,(fix)y,id+0x1000,i)):guys.add(new esPatra((fix)x,(fix)y,id+0x1000,i))))
            {
                al_trace("Patra outer eye %d could not be created!\n",i+1);
                q30_patra_parent = NULL;

                for(int j=0; j<i+1; j++)
                    guys.del(guys.Count()-1);
                    
                return 0;
            }
            else
                outeyes++;

            ret++;
        }

        q30_patra_parent = NULL;

        for(int i=0; i<zc_min(254,guysbuf[id&0xFFF].misc2); i++)
        {
            if(!(q30_reworked?guys.add(new esPatra30((fix)x,(fix)y,id+0x1000,i)):guys.add(new esPatra((fix)x,(fix)y,id+0x1000,i))))
            {
                al_trace("Patra inner eye %d could not be created!\n",i+1);
                
                for(int j=0; j<i+1+zc_min(254,outeyes); j++)
                    guys.del(guys.Count()-1);
                    
                return 0;
            }
            
            ret++;
        }
        
        break;
    }
    }
    
    return ret;
}

bool isjumper(int id)
{
    switch(guysbuf[id&0xFFF].family)
    {
    case eeROCK:
    case eeTEK:
        return true;
        
    case eeWALK:
        if(guysbuf[id&0xFFF].misc9==e9tVIRE || guysbuf[id&0xFFF].misc9==e9tPOLSVOICE) return true;
    }
    
    return false;
}


bool isfixedtogrid(int id)
{
    switch(guysbuf[id&0xFFF].family)
    {
    case eeWALK:
    case eeLEV:
    case eeZORA:
    case eeDONGO:
    case eeGANON:
    case eeROCK:
    case eeGLEEOK:
    case eeAQUA:
    case eeLANM:
        return true;
    }
    
    return false;
}

// Can't fall, can have Z value.
bool isflier(int id)
{
    switch(guysbuf[id&0xFFF].family) //id&0x0FFF)
    {
    case eePEAHAT:
    case eeKEESE:
    case eePATRA:
    case eeFAIRY:
    case eeGHINI:
    
        // Could theoretically have their Z set by a script
    case eeFIRE:
        return true;
        break;
    }
    
    return false;
}

// Can't have Z position
bool never_in_air(int id)
{
    switch(guysbuf[id&0xFFF].family)
    {
    case eeMANHAN:
    case eeMOLD:
    case eeLANM:
    case eeGLEEOK:
    case eeZORA:
    case eeLEV:
    case eeAQUA:
    case eeROCK:
    case eeGANON:
    case eeTRAP:
    case eePROJECTILE:
    case eeSPINTILE:
        return true;
    }
    
    return false;
}

bool canfall(int id)
{
    switch(guysbuf[id&0xFFF].family)
    {
    case eeGUY:
    {
        if(id < eOCTO1S)
            return false;
            
        switch(guysbuf[id&0xFFF].misc10)
        {
        case 1:
        case 2:
            return true;
            
        case 0:
        case 3:
        default:
            return false;
        }
        
        case eeGHOMA:
        case eeDIG:
            return false;
        }
    }
    
    return !never_in_air(id) && !isflier(id) && !isjumper(id);
}

void addfires()
{
    if(!get_bit(quest_rules,qr_NOGUYFIRES))
    {
        int bs = get_bit(quest_rules,qr_BSZELDA);
        // (a 3.0 scrolling region: upstream puts them on the region's top-left screen, cur_screen,
        // whichever screen's guy came out)
        const int ox = q30_region_offset_x(), oy = q30_region_offset_y();
        addguy((bs? 64: 72)-ox,64-oy,gFIRE,-17,false);
        addguy((bs?176:168)-ox,64-oy,gFIRE,-18,false);
    }
}

// 2.55/3.0 (upstream's addguy with a parent screen): the screen's guy tile and cset replace
// the look of the guy just added; tile -1 keeps the enemy's own.
static void q30_guy_look(bool use, long tile, int cs)
{
    if(!use || tile < 0 || guys.Count() == 0)
        return;

    enemy *g = (enemy*)guys.spr(guys.Count() - 1);
    g->o_tile = (int)tile;

    if(tile != 0)
        g->flags &= ~guy_invisible;

    g->cs = cs;
}

void loadguys()
{
    if(loaded_guys)
        return;

    // a 3.0 scrolling region: every screen's, as upstream (it calls back here for each)
    if(q30_region_loadguys())
        return;
        
    loaded_guys=true;
    
    byte Guy=0;
    // When in caves/item rooms, use mBELOW and ipONETIME2
    // Else use mITEM and ipONETIME
    int mf = (currscr>=128) ? mBELOW : mITEM;
    int onetime = (currscr>=128) ? ipONETIME2 : ipONETIME;
    
    repaircharge=0;
    adjustmagic=false;
    learnslash=false;
    
    for(int i=0; i<3; i++)
    {
        prices[i]=0;
    }
    
    hasitem=0;
    
    int guy_screen = currscr;   // the screen the Guy comes from (2.55/3.0 guy look)

    if(currscr>=128 && DMaps[currdmap].flags&dmfGUYCAVES)
    {
        if(DMaps[currdmap].flags&dmfCAVES)
        {
            Guy=tmpscr[1].guy;
            guy_screen=homescr;
        }
    }
    else
    {
        Guy=tmpscr->guy;
        
        // (2.55/3.0: upstream's mark_visited marks every screen unless qr_ONLY_MARK_SCREENS_VISITED_IF_MAP_VIEWABLE)
        if((DMaps[currdmap].flags&dmfVIEWMAP) || (q30_active() && !q30_compat_rule(475)))
            game->maps[(currmap*MAPSCRSNORMAL)+currscr] |= mVISITED;          // mark as visited

        // 2.55/3.0, a scrolling region under REGION_MAPPING_FULL: upstream's loadguys runs for each
        // of its screens as it loads, and each is marked visited and charted
        if(q30_active() && q255_region_mapping == 0 && q30_region_on())
        {
            const int org = q30_region_origin();

            for(int sy = 0; sy < q30_region_screens_high(); ++sy)
                for(int sx = 0; sx < q30_region_screens_wide(); ++sx)
                    q30_mark_visited(org + sx + sy * 16);
        }
    }

    // 2.55/3.0 screens (MAP v27+, without qr_OLD_GUY_HANDLING) say themselves whether the Guy
    // has fires and whether it appears outside caves, and may give it another look (upstream's
    // loadguys). False for 2.53 quests, which keep the checks below.
    long q30_gtile = -1;
    int q30_gcs = 0, q30_rflags = 0;
    const bool q30_guy = q30_screen_guy(currmap*MAPSCRS + guy_screen, &q30_gtile, &q30_gcs, &q30_rflags);
    const bool guyfires = q30_guy ? (q30_rflags & 2) != 0 : (Guy!=gFAIRY || !get_bit(quest_rules,qr_NOFAIRYGUYFIRES));

    // The Guy appears if 'Link is in cave' equals 'Guy is in cave'.
    if(Guy && ((currscr>=128) == !!(DMaps[currdmap].flags&dmfGUYCAVES)))
    {
        if(tmpscr->room==rZELDA)
        {
            addguy(120,72,Guy,-15,true);
            q30_guy_look(q30_guy, q30_gtile, q30_gcs);
            guys.spr(0)->hxofs=1000;
            addenemy(128,96,eFIRE,-15);
            addenemy(112,96,eFIRE,-15);
            addenemy(96,120,eFIRE,-15);
            addenemy(144,120,eFIRE,-15);
            return;
        }
        
        if(guyfires)
            addfires();
            
        if(currscr>=128)
            if(getmapflag() && !q30_below_returns())
                Guy=0;

        switch(tmpscr->room)
        {
        case rSP_ITEM:
        case rGRUMBLE:
        case rBOMBS:
        case rARROWS:
        case rSWINDLE:
        case rMUPGRADE:
        case rLEARNSLASH:
        case rTAKEONE:
            if(getmapflag() && !q30_below_returns())
                Guy=0;

            break;

        case rMONEY:
        case rREPAIR:
        case rRP_HC:
            // Before 2.11 these rooms only went away in caves (handled above); on other
            // screens Door Repair charged on every visit and the money or potion/heart
            // container guy came back.
            // (2.55/3.0: qr_OLD_SECRETMONEY, qr_OLD_DOORREPAIR and qr_OLD_POTION_OR_HC)
            if(q30_quest_rule(tmpscr->room==rMONEY ? 284 : tmpscr->room==rREPAIR ? 285 : 286))
                break;

            if(getmapflag() && !(quest_header_zelda_version < 0x211 && currscr<128) && !q30_below_returns())
                Guy=0;

            break;
            
        case rTRIFORCE:
        {
            int tc = TriforceCount();
            
            if(get_bit(quest_rules,qr_4TRI))
            {
                if((get_bit(quest_rules,qr_3TRI) && tc>=3) || tc>=4)
                    Guy=0;
            }
            else
            {
                if((get_bit(quest_rules,qr_3TRI) && tc>=6) || tc>=8)
                    Guy=0;
            }
        }
        break;
        }
        
        if(Guy)
        {
            if(guyfires)
                blockpath=true;
                
            if(currscr<128)
                sfx(WAV_SCALE);
                
            addguy(120,64,Guy, (dlevel||BSZ)?-15:startguy[zc_game_rand()&7], true);
            q30_guy_look(q30_guy, q30_gtile, q30_gcs);
            Link.Freeze();
        }
    }
    else if(q30_guy ? (Guy && (q30_rflags & 1)) : Guy==gFAIRY)  // The only Guy that somewhat ignores the "Guys In Caves Only" DMap flag (2.55/3.0: RFL_ALWAYS_GUY)
    {
        sfx(WAV_SCALE);
        addguy(120,62,gFAIRY,-14,false);
        q30_guy_look(q30_guy, q30_gtile, q30_gcs);
    }
    
    loaditem();
    
    // Collecting a rupee in a '10 Rupees' screen sets the mITEM screen state if
    // it doesn't appear in a Cave/Item Cellar, and the mBELOW screen state if it does.
    if(tmpscr->room==r10RUPIES && !getmapflag(mf))
    {
        //setmapflag();
        for(int i=0; i<10; i++)
            additem(ten_rupies_x[i],ten_rupies_y[i],0,ipBIGRANGE+onetime,-14);
    }
}

void loaditem()
{
    int Item = 0;   // (2.53 kept it in a byte; the catchall below still is, for 2.53 quests)
    
    if(currscr<128)
    {
        Item=mapscr_item(tmpscr);   // (256 and up in a 2.55/3.0 quest)

        if((!getmapflag(mITEM) || q30_item_returns()) && (tmpscr->hasitem != 0))
        {
            if(q30_active() && (tmpscr->flags8 & 0x40))     // 2.55/3.0 fSECRETITEM: appears with the secrets
                hasitem=8;
            else if(tmpscr->flags&fITEM)
                hasitem=1;
            else if(tmpscr->enemyflags&efCARRYITEM)
                hasitem=4; // Will be set to 2 by roaming_item
            else
                items.add(new item((fix)tmpscr->itemx,
                                   (tmpscr->flags7&fITEMFALLS && q30_sideview_gravity(tmpscr)) ? (fix)-170 : (fix)tmpscr->itemy+(get_bit(quest_rules, qr_NOITEMOFFSET)?0:1),
                                   (tmpscr->flags7&fITEMFALLS && !(q30_sideview_gravity(tmpscr))) ? (fix)170 : (fix)0,
                                   Item,ipONETIME+ipBIGRANGE+((itemsbuf[Item].family==itype_triforcepiece ||
                                           (tmpscr->flags3&fHOLDITEM)) ? ipHOLDUP : 0) | q30_item_secret_flag(),0));
        }
    }
    else if(!(DMaps[currdmap].flags&dmfCAVES))
    {
        if((!getmapflag() || q30_below_returns(1)) && tmpscr[1].room==rSP_ITEM
                && (currscr==128 || !get_bit(quest_rules,qr_ITEMSINPASSAGEWAYS)))
        {
            Item=q30_active() ? tmpscr[1].catchall : (byte)tmpscr[1].catchall;    // (a newer quest's items past 255)
            
            if(Item)
                items.add(new item((fix)tmpscr->itemx,
                                   (tmpscr->flags7&fITEMFALLS && q30_sideview_gravity(tmpscr)) ? (fix)-170 : (fix)tmpscr->itemy+(get_bit(quest_rules, qr_NOITEMOFFSET)?0:1),
                                   (tmpscr->flags7&fITEMFALLS && !(q30_sideview_gravity(tmpscr))) ? (fix)170 : (fix)0,
                                   Item,(ipONETIME2|ipBIGRANGE|ipHOLDUP) | q30_item_secret_flag(),0));
        }
    }
}

void never_return(int index)
{
    if(!get_bit(quest_rules,qr_KILLALL))
        goto doit;
        
    for(int i=0; i<guys.Count(); i++)
        if(((((enemy*)guys.spr(i))->d->flags)&guy_neverret) && i!=index)
        {
            goto dontdoit;
        }
        
doit:
    setmapflag(mNEVERRET);
dontdoit:
    return;
}

bool slowguy(int id)
{
//return (guysbuf[id].step<100);
    switch(id)
    {
    case eOCTO1S:
    case eOCTO2S:
    case eOCTO1F:
    case eOCTO2F:
    case eLEV1:
    case eLEV2:
    case eROCK:
    case eBOULDER:
        return true;
    }
    
    return false;
}

bool countguy(int id)
{
    id=id; //This is here to prevent a compiler warning.
    //The only argument this ever receives is tmpscr->enemy[i], which means
    // an entry in the screen's enemy list. Thus, it should always be counted. Right? - L.
    return true;
}

bool ok2add(int id)
{
    if(getmapflag(mNEVERRET) && (guysbuf[id].flags & guy_neverret))
        return false;
        
    switch(guysbuf[id].family)
    {
        // I added a special case for shooters because having traps on the same screen
        // was preventing them from spawning due to TMPNORET. This means they will
        // never stay dead, though, so it may not be the best solution. - Saf
    case eePROJECTILE:
        return true;
        
    case eeGANON:
    case eeTRAP:
        // 2.55/3.0: the screen places them with qr_CAN_PLACE_GANON / qr_CAN_PLACE_TRAPS (upstream's ok2add)
        if(!q30_quest_rule(guysbuf[id].family == eeGANON ? 292 : 293))
            return false;

        break;
        
    case eeDIG:
    {
        switch(guysbuf[id].misc10)
        {
        case 1:
            if(!get_bit(quest_rules,qr_NOTMPNORET))
                return !getmapflag(mTMPNORET);
                
            return true;
            
        case 0:
        default:
            return true;
        }
    }
    }
    
    if(q30_active() && (guysbuf[id].flags2 & 0x10000))     // (2.55/3.0: the enemy's "ignore tmpnr" flag)
        return true;

    if(!get_bit(quest_rules,qr_NOTMPNORET))
        return !getmapflag(mTMPNORET);
        
    return true;
}

void activate_fireball_statue(int pos)
{
    if(!(tmpscr->enemyflags&efFIREBALLS) || statueID<0)
    {
        return;
    }
    
    int cx=-1000, cy=-1000;
    int x = (pos&15)<<4;
    int y = pos&0xF0;
    
    int ctype = combobuf[MAPCOMBO(x,y)].type;
    
    if(!isfixedtogrid(statueID))
    {
        if(ctype==cL_STATUE)
        {
            cx=x+4;
            cy=y+7;
        }
        else if(ctype==cR_STATUE)
        {
            cx=x-8;
            cy=y-1;
        }
        else if(ctype==cC_STATUE)
        {
            cx=x;
            cy=y;
        }
    }
    else if(ctype==cL_STATUE || ctype==cR_STATUE || ctype==cC_STATUE)
    {
        cx=x;
        cy=y;
    }
    
    if(cx!=-1000)  // No point creating it if this is false
    {
        for(int j=0; j<guys.Count(); j++)
        {
            if((int(guys.spr(j)->x)==cx)&&(int(guys.spr(j)->y)==cy))
            {
                if((guys.spr(j)->id&0xFFF) == statueID)  // There's already a matching enemy here!
                    return; // No point deleting it. A script might be toying with it in some way.
                else
                    guys.del(j);
            }
        }
        
        addenemy(cx, cy, statueID, !isfixedtogrid(statueID) ? 24 : 0);
    }
}

void activate_fireball_statues()
{
    if(!(tmpscr->enemyflags&efFIREBALLS))
    {
        return;
    }
    
    for(int i=0; i<176; i++)
    {
        activate_fireball_statue(i);
    }
}

void load_default_enemies()
{
    wallm_load_clk=frame-80;
    int Id=0;
    
    if(tmpscr->enemyflags&efZORA)
    {
        if(zoraID>=0)
            addenemy(-16, -16, zoraID, 0);
    }
    
    if(tmpscr->enemyflags&efTRAP4)
    {
        if(cornerTrapID>=0)
        {
            addenemy(32, 32, cornerTrapID, -14);
            addenemy(208, 32, cornerTrapID, -14);
            addenemy(32, 128, cornerTrapID, -14);
            addenemy(208, 128, cornerTrapID, -14);
        }
    }
    
    for(int y=0; y<176; y+=16)
    {
        for(int x=0; x<256; x+=16)
        {
            int ctype = combobuf[MAPCOMBO(x,y)].type;
            int cflag = MAPFLAG(x, y);
            int cflag2 = MAPCOMBOFLAG(x, y);
            
            if(ctype==cTRAP_H || cflag==mfTRAP_H || cflag2==mfTRAP_H)
            {
                if(trapLOSHorizontalID>=0)
                    addenemy(x, y, trapLOSHorizontalID, -14);
            }
            else if(ctype==cTRAP_V || cflag==mfTRAP_V || cflag2==mfTRAP_V)
            {
                if(trapLOSVerticalID>=0)
                    addenemy(x, y, trapLOSVerticalID, -14);
            }
            else if(ctype==cTRAP_4 || cflag==mfTRAP_4 || cflag2==mfTRAP_4)
            {
                if(trapLOS4WayID>=0)
                {
                    if(addenemy(x, y, trapLOS4WayID, -14))
                        guys.spr(guys.Count()-1)->dummy_int[1]=2;
                }
            }
            
            else if(ctype==cTRAP_LR || cflag==mfTRAP_LR || cflag2==mfTRAP_LR)
            {
                if(trapConstantHorizontalID>=0)
                    addenemy(x, y, trapConstantHorizontalID, -14);
            }
            else if(ctype==cTRAP_UD || cflag==mfTRAP_UD || cflag2==mfTRAP_UD)
            {
                if(trapConstantVerticalID>=0)
                    addenemy(x, y, trapConstantVerticalID, -14);
            }
            
            if(ctype==cSPINTILE1)
            {
                // Awaken spinning tile
                awaken_spinning_tile(tmpscr,COMBOPOS(x,y));
            }
        }
    }
    
    if(tmpscr->enemyflags&efTRAP2)
    {
        if(centerTrapID>=-1)
        {
            if(addenemy(64, 80, centerTrapID, -14))
                guys.spr(guys.Count()-1)->dummy_int[1]=1;
            
            if(addenemy(176, 80, centerTrapID, -14))
                guys.spr(guys.Count()-1)->dummy_int[1]=1;
        }
    }
    
    if(tmpscr->enemyflags&efROCKS)
    {
        if(rockID>=0)
        {
            addenemy(zc_game_rand()&0xF0, 0, rockID, 0);
            addenemy(zc_game_rand()&0xF0, 0, rockID, 0);
            addenemy(zc_game_rand()&0xF0, 0, rockID, 0);
        }
    }
    
    activate_fireball_statues();
}


// Everything that must be done before we change a screen's combo to another combo, or a combo's type to another type.
// There's 2 routines because it's unclear if combobuf or tmpscr->data gets modified. -L
void screen_combo_modify_preroutine(mapscr *s, int pos)
{
    delete_fireball_shooter(s, pos);
}

// Everything that must be done after we change a screen's combo to another combo. -L
void screen_combo_modify_postroutine(mapscr *s, int pos)
{
    activate_fireball_statue(pos);
    
    if(combobuf[s->data[pos]].type==cSPINTILE1)
    {
        // Awaken spinning tile
        awaken_spinning_tile(s,pos);
    }
}

void awaken_spinning_tile(mapscr *s, int pos)
{
    addenemy((pos&15)<<4,pos&0xF0,(s->cset[pos]<<12)+eSPINTILE1,animated_combo_table[s->data[pos]][1]+zc_max(1,combobuf[s->data[pos]].frames));

    // 2.55/3.0: the next combo takes its place (qr_BROKEN_SPINTILE_COMBO_CHANGE off)
    if(q30_active() && !q30_version_rule(574))
        s->data[pos]++;
}


// It stands for next_side_pos
void nsp(bool random)
// moves sle_x and sle_y to the next position
{
    if(random)
    {
        if(zc_game_rand()%2)
        {
            sle_x = (zc_game_rand()%2) ? 0 : 240;
            sle_y = (zc_game_rand()%10)*16;
        }
        else
        {
            sle_y = (zc_game_rand()%2) ? 0 : 160;
            sle_x = (zc_game_rand()%15)*16;
        }
        
        return;
    }
    
    if(sle_x==0)
    {
        if(sle_y<160)
            sle_y+=16;
        else
            sle_x+=16;
    }
    else if(sle_y==160)
    {
        if(sle_x<240)
            sle_x+=16;
        else
            sle_y-=16;
    }
    else if(sle_x==240)
    {
        if(sle_y>0)
            sle_y-=16;
        else
            sle_x-=16;
    }
    else if(sle_y==0)
    {
        if(sle_x>0)
            sle_x-=16;
        else
            sle_y+=16;
    }
}

int next_side_pos(bool random)
// moves sle_x and sle_y to the next available position
// returns the direction the enemy should face
{
    bool blocked;
    int c=0;
    
    do
    {
        nsp(c>35 ? false : random);
        blocked = _walkflag(sle_x,sle_y,2) || _walkflag(sle_x,sle_y+8,2) ||
                  (combo_class_buf[COMBOTYPE(sle_x,sle_y)].block_enemies ||
                   MAPFLAG(sle_x,sle_y) == mfNOENEMY || MAPCOMBOFLAG(sle_x,sle_y)==mfNOENEMY ||
                   MAPFLAG(sle_x,sle_y) == mfNOGROUNDENEMY || MAPCOMBOFLAG(sle_x,sle_y)==mfNOGROUNDENEMY ||
                   iswater(MAPCOMBO(sle_x,sle_y)));
                   
        if(++c>50)
            return -1;
    }
    while(blocked);
    
    int dir=0;
    
    if(sle_x==0)    dir=right;
    
    if(sle_y==0)    dir=down;
    
    if(sle_x==240)  dir=left;
    
    if(sle_y==168)  dir=up;
    
    return dir;
}

bool can_side_load(int id)
{
    switch(guysbuf[id].family) //id&0x0FFF)
    {
        //case eTEK1:
        //case eTEK2:
        //case eTEK3:
        //case eLEV1:
        //case eLEV2:
        //case eLEV3:
        //case eRAQUAM:
        //case eLAQUAM:
        //case eDODONGO:
        //case eMANHAN:
        //case eGLEEOK1:
        //case eGLEEOK2:
        //case eGLEEOK3:
        //case eGLEEOK4:
        //case eDIG1:
        //case eDIG3:
        //case eGOHMA1:
        //case eGOHMA2:
        //case eCENT1:
        //case eCENT2:
        //case ePATRA1:
        //case ePATRA2:
        //case eGANON:
        //case eMANHAN2:
        //case eCEILINGM: later
        //case eFLOORM: later
        //case ePATRABS:
        //case ePATRAL2:
        //case ePATRAL3:
        //case eGLEEOK1F:
        //case eGLEEOK2F:
        //case eGLEEOK3F:
        //case eGLEEOK4F:
        //case eDODONGOBS:
        //case eDODONGOF:
        //case eGOHMA3:
        //case eGOHMA4:
        //case eSHOOTMAGIC:
        //case eSHOOTROCK:
        //case eSHOOTSPEAR:
        //case eSHOOTSWORD:
        //case eSHOOTFLAME:
        //case eSHOOTFLAME2:
        //case eSHOOTFBALL:
    case eeTEK:
    case eeLEV:
    case eeAQUA:
    case eeDONGO:
    case eeMANHAN:
    case eeGLEEOK:
    case eeDIG:
    case eeGHOMA:
    case eeLANM:
    case eePATRA:
    case eeGANON:
    case eePROJECTILE:
        return false;
        break;
    }
    
    return true;
}


// diagnostics (ZC_ENEMY_TRACE=<file>): the enemies after each frame's animate and the side loader's steps
FILE *q31_enemy_trace_file()
{
    static FILE *f = getenv("ZC_ENEMY_TRACE") ? fopen(getenv("ZC_ENEMY_TRACE"), "w") : NULL;
    return (f && frame <= 420) ? f : NULL;
}

void q31_enemy_watch(int stage)  // the frame stage where an enemy's x, y or dir changed
{
    FILE *f = q31_enemy_trace_file();

    if(!f)
        return;

    static std::map<long, int> last;

    for(int i = 0; i < guys.Count(); i++)
    {
        enemy *e = (enemy*)guys.spr(i);
        const int key = (int(e->x) & 0x3FF) | ((int(e->y) & 0x3FF) << 10) | ((e->dir & 0xFF) << 20);
        std::map<long, int>::iterator it = last.find(e->getUID());

        if(it != last.end() && it->second != key)
            fprintf(f, "  watch stage %d: %d x %d y %d dir %d\n", stage, i, int(e->x), int(e->y), e->dir);

        last[e->getUID()] = key;
    }
}

void q31_enemy_trace_pre()     // the same before guys.animate (one line per enemy)
{
    FILE *f = q31_enemy_trace_file();

    if(!f)
        return;

    for(int i = 0; i < guys.Count(); i++)
    {
        enemy *e = (enemy*)guys.spr(i);
        fprintf(f, "  pre %d id %d x %d y %d dir %d clk %d\n", i, e->id & 0xFFF, int(e->x), int(e->y), e->dir, e->clk);
    }
}

void q31_enemy_trace_frame()
{
    FILE *f = q31_enemy_trace_file();

    if(!f)
        return;

    fprintf(f, "%d scr %d n %d le %d pat %d\n", frame, currscr, guys.Count(), loaded_enemies ? 1 : 0, tmpscr->pattern);

    for(int i = 0; i < guys.Count(); i++)
    {
        enemy *e = (enemy*)guys.spr(i);
        fprintf(f, "  %d id %d fam %d x %d y %d clk %d sspr %d sclk %d sfrm %d fad %d dir %d hx %d tile %d cs %d anim %d\n", i, e->id & 0xFFF, e->family,
                int(e->x), int(e->y), e->clk, e->q30_spawn_spr, e->q30_spawn_clk, e->q30_spawn_frm, e->fading, e->dir, int(e->hxofs),
                e->tile, e->cs, e->anim);
    }

    fflush(f);
}

// 2.55/3.0: do all a screen's enemies come back once it has been left long enough, though some were
// left alive (qr_NO_LEAVE_ONE_ENEMY_ALIVE_TRICK, 312) or only ones that can't be beaten were
// (qr_UNBEATABLES_DONT_KEEP_DEAD, 311)?
static bool q30_all_enemies_return(bool beenhere, int count)
{
    if(beenhere || !q30_active())
        return false;

    if(q30_quest_rule(312))
        return true;

    if(!q30_quest_rule(311))
        return false;

    for(int i=0; i<count && i<10 && tmpscr->enemy[i]>0; i++)
        if(!(guysbuf[tmpscr->enemy[i]].flags & guy_doesntcount))
            return false;

    return true;
}

void side_load_enemies()
{
    if(sle_clk==0)
    {
        sle_cnt = 0;
        int guycnt = 0;
        short s = (currmap<<7)+currscr;
        bool beenhere=false;
        bool reload=true;
        bool reloadspecial = false;
        
        load_default_enemies();
        
        for(int i=0; i<6; i++)
            if(visited[i]==s)
                beenhere=true;
                
        if(!beenhere)
        {
            visited[vhead]=s;
            vhead = (vhead+1)%6;
        }
        else if(game->guys[s]==0)
        {
            sle_cnt=0;
            reload=false;
            reloadspecial = true;
        }
        
        if(reload)
        {
            sle_cnt = game->guys[s];
            
            if(sle_cnt==0 || q30_all_enemies_return(beenhere, sle_cnt))
            {
                while(sle_cnt<10 && tmpscr->enemy[sle_cnt]!=0)
                    ++sle_cnt;
            }
            else
                reloadspecial = true;
        }
        
        if((get_bit(quest_rules,qr_ALWAYSRET)) || (tmpscr->flags3&fENEMIESRETURN))
        {
            sle_cnt = 0;
            reloadspecial = false;
            
            while(sle_cnt<10 && tmpscr->enemy[sle_cnt]!=0)
                ++sle_cnt;
        }
        
        if(reloadspecial)
        {
            for(int i=0; !countguy(tmpscr->enemy[i]) && sle_cnt<10; i++)
                ++sle_cnt;
        }
        
        for(int i=0; i<sle_cnt; i++)
            if(countguy(tmpscr->enemy[i]))
                ++guycnt;
                
        game->guys[s] = guycnt;
    }
    
    if((++sle_clk+8)%24 == 0)
    {
        int dir = next_side_pos(tmpscr->pattern==pSIDESR);
        
        if(FILE *tf = q31_enemy_trace_file())
            fprintf(tf, "%d sle clk %d cnt %d dir %d at %d,%d close %d\n", frame, sle_clk, sle_cnt, dir, sle_x, sle_y, tooclose(sle_x,sle_y,32) ? 1 : 0);

        if(dir==-1 || tooclose(sle_x,sle_y,32))
        {
            return;
        }
        
        int enemy_slot=guys.Count();
        
        while(sle_cnt > 0 && !ok2add(tmpscr->enemy[sle_cnt-1]))
            sle_cnt--;
            
        if(sle_cnt > 0)
        {
            if(addenemy(sle_x,sle_y,tmpscr->enemy[--sle_cnt],0))
            {
                guys.spr(enemy_slot)->dir = dir;
                q30_npc_spawn_script(guys.spr(enemy_slot));   // (2.55/3.0 only)
            }
        }
    }
    
    if(sle_cnt<=0)
        loaded_enemies=true;
}

dword q30_guy_moveflags(int guy);       // an enemy's move flags in the quest

bool is_starting_pos(int i, int x, int y, int t)
{
    // No corner enemies
    if((x==0 || x==240) && (y==0 || y==160))
        return false;
        
    // 2.55/3.0: a "No Enemy Spawn" combo or screen flag
    {
        bool q30_no_enemy_spawn_at(int x, int y);   // q30_triggers.cpp

        if(q30_no_enemy_spawn_at(x+8, y+8))
            return false;
    }
        
    // No enemies in dungeon walls
    if(isdungeon() && (x<32 || x>=224 || y<32 || y>=144))
        return false;
        
    // Too close
    if(tooclose(x,y,40) && t<11)
        return false;
        
    // Can't fly onto it?
    if(isflier(tmpscr->enemy[i])&&
            ((q30_active() ? q30_flyerblocked(q30_guy_moveflags(tmpscr->enemy[i]) & ~0x1000, x+8, y+8, spw_floater, false) : flyerblocked(x+8,y+8,spw_floater))||
             (_walkflag(x,y+8,2)&&!get_bit(quest_rules,qr_WALLFLIERS))))
        return false;
        
    // Can't jump onto it?
    if(guysbuf[tmpscr->enemy[i]].family==eeTEK &&
            (COMBOTYPE(x+8,y+8)==cNOJUMPZONE||
             COMBOTYPE(x+8,y+8)==cNOENEMY||
             MAPFLAG(x+8,y+8)==mfNOENEMY||
             MAPCOMBOFLAG(x+8,y+8)==mfNOENEMY))
        return false;
        
    // 2.55+ quests (upstream is_starting_pos and enemy::groundblocked): no jumper starts over a
    // pitfall, nor a walker whose move flags don't let it walk on pits (4, 0x80)
    {
        if(q30_active() && !isflier(tmpscr->enemy[i]) && guysbuf[tmpscr->enemy[i]].family!=eeZORA && q30_pitfall_at(x+8,y+8)
                && (guysbuf[tmpscr->enemy[i]].family==eeTEK || !(q30_guy_moveflags(tmpscr->enemy[i]) & 0x84)))
            return false;
    }
        
    // Other off-limit combos
    const Q30Ask q30_ask(q30_active() ? q30_guy_moveflags(tmpscr->enemy[i]) & 0x10 : 0, false);     // (one that walks on water starts there)

    if((!isflier(tmpscr->enemy[i])&& guysbuf[tmpscr->enemy[i]].family!=eeTEK &&
            (_walkflag(x,y+8,2) || groundblocked(x+8,y+8))) &&
            guysbuf[tmpscr->enemy[i]].family!=eeZORA)
        return false;
        
    // Don't ever generate enemies on these combos!
    if(COMBOTYPE(x+8,y+8)==cARMOS||COMBOTYPE(x+8,y+8)==cBSGRAVE)
        return false;
        
    //BS Dodongos need at least 2 spaces.
    if((guysbuf[tmpscr->enemy[i]].family==eeDONGO)&&(guysbuf[tmpscr->enemy[i]].misc10==1))
    {
        if(((x<16) ||_walkflag(x-16,y+8, 2))&&
                ((x>224)||_walkflag(x+16,y+8, 2))&&
                ((y<16) ||_walkflag(x,   y-8, 2))&&
                ((y>144)||_walkflag(x,   y+24,2)))
        {
            return false;
        }
    }
    
    return true;
}

bool is_ceiling_pattern(int i)
{
    return (i==pCEILING || i==pCEILINGR);
}

int placeenemy(int i)
{
    std::map<int, int> freeposcache;
    int frees = 0;
    
    for(int y=0; y<176; y+=16)
    {
        for(int x=0; x<256; x+=16)
        {
            if(is_starting_pos(i,x,y,0))
            {
                freeposcache[frees++] = (y&0xF0)+(x>>4);
            }
        }
    }
    
    if(frees > 0)
        return freeposcache[zc_game_rand()%frees];
        
    return -1;
}

dword q30_screen_states(int mi);        // q30_triggers.cpp: with 3.0's 17th state, mNO_ENEMIES_RETURN

void loadenemies()
{
    if(loaded_enemies)
        return;
        
    // 2.55/3.0: a screen whose enemies stay dead (its flag, a script or a string set the state)
    if(q30_active() && (q30_screen_states((currmap<<7) + (currscr >= 128 ? homescr : currscr)) & 0x10000))
    {
        loaded_enemies = true;
        return;
    }

    // check if it's the dungeon boss and it has been beaten before
    if(tmpscr->enemyflags&efBOSS && game->lvlitems[dlevel]&liBOSS)
    {
        loaded_enemies = true;
        return;
    }
    
    if(tmpscr->pattern==pSIDES || tmpscr->pattern==pSIDESR)
    {
        side_load_enemies();
        return;
    }
    
    loaded_enemies=true;
    
    // do enemies that are always loaded
    load_default_enemies();
    
    // dungeon basements
    
    static byte dngn_enemy_x[4] = {32,96,144,208};
    
    if(currscr>=128)
    {
        if(DMaps[currdmap].flags&dmfCAVES) return;
        
        // 2.55/3.0's "New Cellar Enemies" (dmfNEWCELLARENEMIES): the screen's own ten, and none where it has none
        if(q30_active() && (DMaps[currdmap].flags & 0x080000))
        {
            for(int i=0; i<10; i++)
            {
                if(!tmpscr->enemy[i])
                    continue;

                const int pre = guys.Count();
                addenemy(dngn_enemy_x[i%4],96,tmpscr->enemy[i],-14-i);

                if(guys.Count() > pre)
                    q30_npc_spawn_script(guys.spr(guys.Count()-1));
            }

            return;
        }

        for(int i=0; i<4; i++)
        {
            const int pre = guys.Count();
            addenemy(dngn_enemy_x[i],96,tmpscr->enemy[i]?tmpscr->enemy[i]:(int)eKEESE1,-14-i);

            if(guys.Count() > pre)
                q30_npc_spawn_script(guys.spr(guys.Count()-1));   // (2.55/3.0 only)
        }
            
        return;
    }
    
    // check if it's been long enough to reload all enemies
    
    int loadcnt = 10;
    short s = (currmap<<7)+currscr;
    bool beenhere = false;
    bool reload = true;
    
    for(int i=0; i<6; i++)
        if(visited[i]==s)
            beenhere = true;
            
    if(!beenhere)
    {
        visited[vhead]=s;
        vhead = (vhead+1)%6;
    }
    else if(game->guys[s]==0)
    {
        loadcnt = 0;
        reload  = false;
    }
    
    if(reload)
    {
        loadcnt = game->guys[s];
        
        if(loadcnt==0 || q30_all_enemies_return(beenhere, loadcnt))
            loadcnt = 10;
    }
    
    if((get_bit(quest_rules,qr_ALWAYSRET)) || (tmpscr->flags3&fENEMIESRETURN))
        loadcnt = 10;
        
    for(int i=0; !countguy(tmpscr->enemy[i]) && loadcnt<10; i++)
        ++loadcnt;
        
    // load enemies
    
    //if(true)                    // enemies appear at random places
    //{
    //int set=loadside*9;
    int pos=zc_game_rand()%9;
    int clk=-15,x=0,y=0,fastguys=0;
    int i=0,guycnt=0;
    
    if(FILE *tf = q31_enemy_trace_file())   // diagnostics (ZC_ENEMY_TRACE): the screen's enemies and spawn flags
    {
        fprintf(tf, "%d loadenemies loadcnt %d pos %d pattern %d enemies", frame, loadcnt, pos, tmpscr->pattern);
        for(int k = 0; k < 10; ++k)
            fprintf(tf, " %d", tmpscr->enemy[k]);
        fprintf(tf, "\n");
        for(int sy = 0; sy < 176; sy += 16)
            for(int sx = 0; sx < 256; sx += 16)
            {
                const int f1 = MAPFLAG(sx, sy), f2 = MAPCOMBOFLAG(sx, sy);
                if((f1 >= mfENEMY0 && f1 <= mfENEMY0 + 9) || (f2 >= mfENEMY0 && f2 <= mfENEMY0 + 9) || f1 == 164 || f2 == 164)
                    fprintf(tf, "  flag at %d,%d screen %d combo %d\n", sx, sy, f1, f2);
            }
    }
    
    for(; i<loadcnt && tmpscr->enemy[i]>0; i++)             /* i=0 */
    {
        bool placed=false;
        int t=-1;
        const int preguycount = guys.Count();
        
        // First: enemy combo flags
        const bool q30_flag_all = q30_active();    // 2.55/3.0: the "Enemy (All)" flag (mfENEMYALL, 164) takes any of them
        
        for(int sy=0; sy<176; sy+=16)
        {
            for(int sx=0; sx<256; sx+=16)
            {
                int cflag = MAPFLAG(sx, sy);
                int cflag2 = MAPCOMBOFLAG(sx, sy);
                
                if(((q30_flag_all && (cflag==164 || cflag2==164))||(cflag==mfENEMY0+i)||(cflag2==mfENEMY0+i)) && (!placed))
                {
                    if(!ok2add(tmpscr->enemy[i]))
                        ++loadcnt;
                    else
                    {
                        addenemy(sx,
                                 (is_ceiling_pattern(tmpscr->pattern) && q30_sideview_gravity(tmpscr)) ? -(150+50*guycnt) : sy,
                                 (is_ceiling_pattern(tmpscr->pattern) && !(q30_sideview_gravity(tmpscr))) ? 150+50*guycnt : 0,tmpscr->enemy[i],-15);
                                 
                        if(countguy(tmpscr->enemy[i]))
                            ++guycnt;
                            
                        placed=true;
                        goto placed_enemy;
                    }
                }
            }
        }
        
        // Next: enemy pattern
        if((tmpscr->pattern==pRANDOM || tmpscr->pattern==pCEILING) && !(q30_sideview_gravity(tmpscr)))
        {
            do
            {
                // NES positions
                pos%=9;
                x=stx[loadside][pos];
                y=sty[loadside][pos];
                ++pos;
                ++t;
            }
            while((t< 20) && !is_starting_pos(i,x,y,t));
        }
        
        if(t<0 || t >= 20) // above enemy pattern failed
        {
            // Final chance: find a random position anywhere onscreen
            int randpos = placeenemy(i);
            
            if(randpos>-1)
            {
                x=(randpos&15)<<4;
                y= randpos&0xF0;
            }
            else // All opportunities failed - abort
            {
                --clk;
                continue;
            }
        }
        
        {
            int c=0;
            c=clk;
            
            if(!slowguy(tmpscr->enemy[i]))
                ++fastguys;
            else if(fastguys>0)
                c=-15*(i-fastguys+2);
            else
                c=-15*(i+1);
                
            if(BSZ)
            {
                // Special case for blue leevers
                if(guysbuf[tmpscr->enemy[i]].family==eeLEV && guysbuf[tmpscr->enemy[i]].misc1==1)
                    c=-15*(i+1);
                else
                    c=-15;
            }
            
            if(!ok2add(tmpscr->enemy[i]))
                ++loadcnt;
            else
            {
                addenemy(x,(is_ceiling_pattern(tmpscr->pattern) && q30_sideview_gravity(tmpscr)) ? -(150+50*guycnt) : y,
                         (is_ceiling_pattern(tmpscr->pattern) && !(q30_sideview_gravity(tmpscr))) ? 150+50*guycnt : 0,tmpscr->enemy[i],c);
                         
                if(countguy(tmpscr->enemy[i]))
                    ++guycnt;
            }
            
            placed=true;
        }                                                     // if(t < 20)
        
placed_enemy:
        
        // I don't like this, but it seems to work...
        static bool foundCarrier;
        
        if(i==0)
            foundCarrier=false;
        
        if(placed)
        {
            if(i==0 && tmpscr->enemyflags&efLEADER)
            {
                int index = guys.idFirst(tmpscr->enemy[i],0xFFF);

                // 2.55/3.0: a Lanmola's second segment leads (it dies last), unless qr_NO_LANMOLA_RINGLEADER
                if(index!=-1 && !q30_version_rule(287) && ((enemy*)guys.spr(index))->family == eeLANM)
                {
                    int n = 2;
                    index = -1;

                    for(int g=0; g<guys.Count(); g++)
                        if((guys.spr(g)->id&0xFFF)==(tmpscr->enemy[i]&0xFFF) && !--n)
                        {
                            index = g;
                            break;
                        }
                }
                
                if(index!=-1)
                {
                    ((enemy*)guys.spr(index))->leader = true;
                }
            }
            
            if(!foundCarrier && (hasitem&(4|2)))     // (2.55: a bit test, as hasitem 8 now exists)
            {
                int index = guys.idFirst(tmpscr->enemy[i],0xFFF);
                
                if(index!=-1 && (((enemy*)guys.spr(index))->flags&guy_doesntcount)==0)
                {
                    ((enemy*)guys.spr(index))->itemguy = true;
                    foundCarrier=true;
                }
            }
        }
        
        if(guys.Count() > preguycount)
        {
            if(FILE *tf = q31_enemy_trace_file())
                fprintf(tf, "  placed %d id %d at %d,%d clk %d\n", i, tmpscr->enemy[i], int(guys.spr(guys.Count()-1)->x), int(guys.spr(guys.Count()-1)->y), ((enemy*)guys.spr(guys.Count()-1))->clk);
            q30_npc_spawn_script(guys.spr(guys.Count()-1));   // (2.55/3.0 only)
        }

        --clk;
    }                                                       // for
    
    game->guys[s] = guycnt;
    //} //if(true)
}

void moneysign()
{
    additem(48,108,iRupy,ipDUMMY);
    //  textout(scrollbuf,zfont,"X",64,112,CSET(0)+1);
    set_clip_state(pricesdisplaybuf, 0);
    textout_ex(pricesdisplaybuf,zfont,"X",64,112,CSET(0)+1,-1);
}

void putprices(bool sign)
{
    // refresh what's under the prices
    // for(int i=5; i<12; i++)
    //   putcombo(scrollbuf,i<<4,112,tmpscr->data[112+i],tmpscr->cpage);
    
    rectfill(pricesdisplaybuf, 72, 112, pricesdisplaybuf->w-1, pricesdisplaybuf->h-1, 0);
    int step=32;
    int x=80;
    
    if(prices[2]==0)
    {
        step<<=1;
        
        if(prices[1]==0)
        {
            x=112;
        }
    }
    
    for(int i=0; i<3; i++)
    {
        // Kind of stupid, but it works: 100000 is used to indicate that an item
        // has a price of zero rather than there being no item.
        // 100000 isn't a valid price, so this doesn't cause problems.
        if(prices[i]!=0 && prices[i]<100000)
        {
            char buf[8];
            sprintf(buf,sign?"%+3d":"%3d",prices[i]);
            
            int l=(int)strlen(buf);
            set_clip_state(pricesdisplaybuf, 0);
            textout_ex(pricesdisplaybuf,zfont,buf,x-(l>3?(l-3)<<3:0),112,CSET(0)+1,-1);
        }
        
        x+=step;
    }
}

// 2.55+ bottle shop (upstream's rBOTTLESHOP): up to three fills, each shown as its combo's
// tile on a dummy item; buying one fills an empty bottle (LinkClass::checkitems).
static void q30_setup_bottle_shop(int shop)
{
    const Q30BottleShop *bs = q30_bottle_shop(shop);

    if(!bs)
        return;

    int count = 0;
    int base  = 88;
    int step  = 5;

    moneysign();

    for(int i=0; i<3; ++i)
    {
        if(bs->fill[count] != 0)
            ++count;
        else
            break;
    }

    if(count==1)
        base = 88+32;

    if(count==2)
        step = 6;

    for(int i=0; i<count; i++)
    {
        additem((i<<step)+base, 89, 0, ipHOLDUP+ipFADE+ipCHECK);   // item 0 as the dummy, as upstream
        item *it = (item*)items.spr(items.Count()-1);
        const newcombo &cmb = combobuf[bs->comb[i]];
        it->PriceIndex = i;
        it->o_tile = it->tile = cmb.tile;
        it->o_cset = bs->cset[i];
        it->cs = it->o_cset & 15;
        it->o_speed = cmb.speed;
        it->o_delay = 0;
        it->frames = cmb.frames;
        it->flip = cmb.flip;
        it->anim = true;
        it->flash = false;
        it->twohand = false;
        it->txsz = it->tysz = 1;

        prices[i] = bs->price[i];
        if(prices[i]==0)
            prices[i]=100000; // So putprices() knows there's an item here and positions the price correctly
        int itemid = current_item_id(itype_wealthmedal);

        if(itemid>=0 && prices[i]!=100000)
        {
            if(itemsbuf[itemid].flags & ITEM_FLAG1)
                prices[i]=((prices[i]*itemsbuf[itemid].misc1)/100);
            else
                prices[i]+=itemsbuf[itemid].misc1;
            prices[i]=vbound(prices[i], 0, 99999);
            if(prices[i]==0)
                prices[i]=100000;
        }

        if(bs->price[i]>1 && prices[i]<1)
            prices[i]=1;
    }
}

void q30_msg_from_return_screen();     // q30_msg.cpp

// Setting up special rooms
// Also called when the Letter is used successfully.
void setupscreen()
{
    boughtsomething=false;
    int t=currscr<128?0:1;
    word str=tmpscr[t].str;
    int q30_shop = -1;

    if(q30_bottle_shop_here(&q30_shop))
        q30_setup_bottle_shop(q30_shop);

    // Prices are already set to 0 in dowarp()
    switch(tmpscr[t].room)
    {
    case rSP_ITEM:                                          // special item
        additem(120,89,tmpscr[t].catchall,ipONETIME2+ipHOLDUP+ipCHECK);
        break;
        
    case rINFO:                                             // pay for info
    {
        int count = 0;
        int base  = 88;
        int step  = 5;
        
        moneysign();
        
        for(int i=0; i<3; i++)
        {
            if(q30_room_info(tmpscr[t].catchall).str[i])
            {
                ++count;
            }
            else
                break;
        }
        
        if(count)
        {
            if(count==1)
            {
                base = 88+32;
            }
            
            if(count==2)
            {
                step = 6;
            }
            
            for(int i=0; i < count; i++)
            {
                additem((i << step)+base, 89, iRupy, ipMONEY + ipDUMMY);
                ((item*)items.spr(items.Count()-1))->PriceIndex = i;
                prices[i] = -(q30_room_info(tmpscr[t].catchall).price[i]);
                if(prices[i]==0)
                    prices[i]=100000; // So putprices() knows there's an item here and positions the price correctly
                int itemid = current_item_id(itype_wealthmedal);
                
                if(itemid>=0 && prices[i]!=100000)
                {
                    if(itemsbuf[itemid].flags & ITEM_FLAG1)
                        prices[i]=((prices[i]*itemsbuf[itemid].misc1)/100);
                    else
                        prices[i]-=itemsbuf[itemid].misc1;
                    prices[i]=vbound(prices[i], -99999, 0);
                    if(prices[i]==0)
                        prices[i]=100000;
                }
                
                if((q30_room_info(tmpscr[t].catchall).price[i])>1 && prices[i]>-1 && prices[i]!=100000)
                    prices[i]=-1;
            }
        }
        
        break;
    }
    
    case rMONEY:                                            // secret money
        additem(120,89,iRupy,ipONETIME+ipDUMMY+ipMONEY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 0;
        break;
        
    case rGAMBLE:                                           // gambling
        prices[0]=prices[1]=prices[2]=-10;
        moneysign();
        additem(88,89,iRupy,ipMONEY+ipDUMMY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 0;
        additem(120,89,iRupy,ipMONEY+ipDUMMY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 1;
        additem(152,89,iRupy,ipMONEY+ipDUMMY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 2;
        break;
        
    case rREPAIR:                                           // door repair
        setmapflag();
        //  }
        repaircharge=tmpscr[t].catchall;
        break;
        
    case rMUPGRADE:                                         // upgrade magic
        adjustmagic=true;
        break;
        
    case rLEARNSLASH:                                       // learn slash attack
        learnslash=true;
        break;
        
    case rRP_HC:                                            // heart container or red potion
        additem(88,89,iRPotion,ipONETIME2+ipHOLDUP+ipFADE);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 0;
        additem(152,89,iHeartC,ipONETIME2+ipHOLDUP+ipFADE);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 1;
        break;
        
    case rP_SHOP:                                           // potion shop
        if(current_item(itype_letter)<i_letter_used)
        {
            str=0;
            break;
        }
        
        // fall through
        
    case rTAKEONE:                                          // take one
    case rSHOP:                                             // shop
    {
        int count = 0;
        int base  = 88;
        int step  = 5;
        
        if(tmpscr[t].room != rTAKEONE)
            moneysign();
            
        //count and align the stuff
        for(int i=0; i<3; ++i)
        {
            if(q30_room_shop(tmpscr[t].catchall).hasitem[count] != 0)
            {
                ++count;
            }
            else
            {
                break;
            }
        }
        
        if(count==1)
        {
            base = 88+32;
        }
        
        if(count==2)
        {
            step = 6;
        }
        
        for(int i=0; i<count; i++)
        {
            // (q30_shop_item: QMisc's byte, or a 2.55/3.0 quest's item of 256 and up)
            additem((i<<step)+base, 89, q30_shop_item(tmpscr[t].catchall, i), ipHOLDUP+ipFADE+(tmpscr[t].room == rTAKEONE ? ipONETIME2 : ipCHECK));
            ((item*)items.spr(items.Count()-1))->PriceIndex = i;
            
            if(tmpscr[t].room != rTAKEONE)
            {
                prices[i] = q30_room_shop(tmpscr[t].catchall).price[i];
                if(prices[i]==0)
                    prices[i]=100000; // So putprices() knows there's an item here and positions the price correctly
                int itemid = current_item_id(itype_wealthmedal);
                
                if(itemid>=0 && prices[i]!=100000)
                {
                    if(itemsbuf[itemid].flags & ITEM_FLAG1)
                        prices[i]=((prices[i]*itemsbuf[itemid].misc1)/100);
                    else
                        prices[i]+=itemsbuf[itemid].misc1;
                    prices[i]=vbound(prices[i], 0, 99999);
                    if(prices[i]==0)
                        prices[i]=100000;
                }
                
                if((q30_room_shop(tmpscr[t].catchall).price[i])>1 && prices[i]<1)
                    prices[i]=1;
            }
        }
        
        break;
    }
    
    case rBOMBS:                                            // more bombs
        additem(120,89,iRupy,ipDUMMY+ipMONEY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 0;
        prices[0]=-tmpscr[t].catchall;
        break;
        
    case rARROWS:                                            // more arrows
        additem(120,89,iRupy,ipDUMMY+ipMONEY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 0;
        prices[0]=-tmpscr[t].catchall;
        break;
        
    case rSWINDLE:                                          // leave heart container or money
        additem(88,89,iHeartC,ipDUMMY+ipMONEY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 0;
        prices[0]=-1;
        additem(152,89,iRupy,ipDUMMY+ipMONEY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 1;
        prices[1]=-tmpscr[t].catchall;
        break;
        
    }
    
    if(tmpscr[t].room == rBOMBS || tmpscr[t].room == rARROWS)
    {
        int i = (tmpscr[t].room == rSWINDLE ? 1 : 0);
        int itemid = current_item_id(itype_wealthmedal);
        
        if(itemid >= 0)
        {
            if(itemsbuf[itemid].flags & ITEM_FLAG1)
                prices[i]*=(itemsbuf[itemid].misc1/100.0);
            else
                prices[i]+=itemsbuf[itemid].misc1;
        }
        
        if(tmpscr[t].catchall>1 && prices[i]>-1)
            prices[i]=-1;
    }
    
    putprices(false);
    
    if(str)
    {
        donewmsg(str);
        q30_msg_from_return_screen();   // (2.55/3.0: the guy's string is the screen's outside, in a cave)
    }
    else
    {
        Link.unfreeze();
    }
}

// The text of string str as the message code reads it. A 3.0 string longer than 2.53's
// MSGSIZE keeps its whole text beside MsgStrings (q30_msg_long_text) and reads up to
// Q30_MSG_TEXT_MAX; every other string is MsgStrings[str].s, as before.
static inline char *msgtext(int str)
{
    char *t = q30_msg_long_text(str);
    return t ? t : MsgStrings[str].s;
}

static inline int msgsize(int str)
{
    return q30_msg_long_text(str) ? Q30_MSG_TEXT_MAX : MSGSIZE;
}

bool q30_active();

// Whether a space that would run past the right edge (while the cursor is still inside it)
// starts a new line. 2.53 asks of s3, the word printed last; upstream (msg_layout::
// char_wrap_needed) asks of the space itself, so it stays on the line and the next one wraps.
static inline bool msg_space_wraps(const char *s3)
{
    return q30_active() ? false : strcmp(s3," ")!=0;
}

// Increments msgptr and returns the control code argument pointed at.
word grab_next_argument()
{
    byte val=msgtext(msgstr)[++msgptr]-1;
    word ret=val;
    
    // If an argument is succeeded by 255, then it's a three-byte argument -
    // between 254 and 65535 (or whatever the maximum actually is)
    if((unsigned char)(msgtext(msgstr)[msgptr+1]) == 255)
    {
        val=msgtext(msgstr)[msgptr+2];
        word next=val;
        ret += 254*next;
        msgptr+=2;
    }
    
    return ret;
}

bool parsemsgcode()
{
    if(msgptr>=msgsize(msgstr)-2) return false;
    
    switch(msgtext(msgstr)[msgptr]-1)
    {
    case MSGC_NEWLINE:
        cursor_y += text_height(msgfont) + MsgStrings[msgstr].vspace;
        cursor_x=0;
        return true;
        
    case MSGC_COLOUR:
    {
        int cset = (grab_next_argument());
        msgcolour = CSET(cset)+(grab_next_argument());
        return true;
    }
    
    case MSGC_SPEED:
        msgspeed=grab_next_argument();
        return true;
        
    case MSGC_CTRUP:
    {
        int a1 = grab_next_argument();
        int a2 = grab_next_argument();
        game->change_counter(a2, a1);
        return true;
    }
    
    case MSGC_CTRDN:
    {
        int a1 = grab_next_argument();
        int a2 = grab_next_argument();
        game->change_counter(-a2, a1);
        return true;
    }
    
    case MSGC_CTRSET:
    {
        int a1 = grab_next_argument();
        int a2 = grab_next_argument();
        game->set_counter(vbound(a2, 0, game->get_maxcounter(a1)), a1);
        return true;
    }
    
    case MSGC_CTRUPPC:
    case MSGC_CTRDNPC:
    case MSGC_CTRSETPC:
    {
        int code = msgtext(msgstr)[msgptr]-1;
        int counter = grab_next_argument();
        int amount = grab_next_argument();
        amount = (int)(vbound(amount*0.01, 0, 1)*game->get_maxcounter(counter));
        
        if(code==MSGC_CTRDNPC)
            amount*=-1;
            
        if(code==MSGC_CTRSETPC)
            game->set_counter(amount, counter);
        else
            game->change_counter(amount, counter);
            
        return true;
    }
    
    case MSGC_GIVEITEM:
        getitem(grab_next_argument(), true);
        return true;
        
    case MSGC_TAKEITEM:
        takeitem(grab_next_argument());
        return true;
        
    case MSGC_SFX:
        sfx((int)grab_next_argument(),128);
        return true;
        
    case MSGC_MIDI:
    {
        int music = (int)(grab_next_argument());
        
        if(music==0)
            music_stop();
        else
            jukebox(music+(ZC_MIDI_COUNT-1));
            
        return true;
    }
    
    /*
        case MSGC_NAME:
          if (!((cBbtn()&&get_bit(quest_rules,qr_ALLOWMSGBYPASS)) || msgspeed==0))
            sfx(MsgStrings[msgstr].sfx);
          textprintf_ex(msgdisplaybuf,msgfont,((msgpos%24)<<3)+32,((msgpos/24)<<3)+zc_min(MsgStrings[msgstr].y,136)+8,msgcolour,-1,
                        "%s",game->get_name());
          return true;
    */
    case MSGC_GOTOIFRAND:
    {
        int odds = (int)(grab_next_argument());
        
        if(!((zc_game_rand()%(2*odds))/odds))
            goto switched;
            
        (void)grab_next_argument();
        return true;
    }
    
    case MSGC_GOTOIFGLOBAL:
    {
        int arg = (int)grab_next_argument();
        int d = zc_min(7,arg);
        int s = ((get_currdmap())<<7) + get_currscr()-(DMaps[get_currdmap()].type==dmOVERW ? 0 : DMaps[get_currdmap()].xoff);
        arg = (int)grab_next_argument();
        
        if(game->screen_d[s][d] >= arg)
            goto switched;
            
        (void)grab_next_argument();
        return true;
    }
    
    case MSGC_GOTOIF:
    {
        int it = (int)grab_next_argument();
        
        if(it<q30_items_end() && game->get_item(it))     // (a 2.55/3.0 quest's items past 255 too)
            goto switched;
            
        (void)grab_next_argument();
        return true;
    }
    
    case MSGC_GOTOIFCTR:
        if(game->get_counter(grab_next_argument())>=grab_next_argument())
            goto switched;
            
        (void)grab_next_argument();
        return true;
        
    case MSGC_GOTOIFCTRPC:
    {
        int counter = grab_next_argument();
        int amount = (int)(((grab_next_argument())/100)*game->get_maxcounter(counter));
        
        if(game->get_counter(counter)>=amount)
            goto switched;
            
        (void)grab_next_argument();
        return true;
    }
    
    case MSGC_GOTOIFTRICOUNT:
        if(TriforceCount() >= (int)(grab_next_argument()))
            goto switched;
            
        (void)grab_next_argument();
        return true;
        
    case MSGC_GOTOIFTRI:
    {
        int lev = (int)(grab_next_argument());
        
        if(lev<MAXLEVELS && game->lvlitems[lev]&liTRIFORCE)
            goto switched;
            
        (void)grab_next_argument();
        return true;
    }
    
#if 0
    
    case MSGC_GOTOIFYN:
    {
        bool done=false;
        int pos = 0;
        set_clip_state(msgdisplaybuf, 0);
        
        do // Copied from title.cpp...
        {
            int f=-1;
            bool done2=false;
            // TODO: Lower Y value limit
            textout_ex(msgdisplaybuf, msgfont,"YES",112,MsgStrings[msgstr].y+36,msgcolour,-1);
            textout_ex(msgdisplaybuf, msgfont,"NO",112,MsgStrings[msgstr].y+48,msgcolour,-1);
            
            do
            {
                load_control_state();
                
                if(f==-1)
                {
                    if(rUp())
                    {
                        sfx(WAV_CHINK);
                        pos=0;
                    }
                    
                    if(rDown())
                    {
                        sfx(WAV_CHINK);
                        pos=1;
                    }
                    
                    if(rSbtn()) ++f;
                }
                
                if(f>=0)
                {
                    if(++f == 65)
                        done2=true;
                        
                    if(!(f&3))
                    {
                        int c = (f&4) ? msgcolour : QMisc.colors.caption;
                        
                        switch(pos)
                        {
                        case 0:
                            textout_ex(msgdisplaybuf, msgfont,"YES",112,MsgStrings[msgstr].y+36,c,-1);
                            break;
                            
                        case 1:
                            textout_ex(msgdisplaybuf, msgfont,"NO",112,MsgStrings[msgstr].y+48,c,-1);
                            break;
                        }
                    }
                }
                
                rectfill(msgdisplaybuf,96,MsgStrings[msgstr].y+36,136,MsgStrings[msgstr].y+60,0);
                overtile8(msgdisplaybuf,2,96,(pos*16)+MsgStrings[msgstr].y+36,1,0);
                advanceframe(true);
            }
            while(!Quit && !done2);
            
            clear_bitmap(msgdisplaybuf);
            done=true;
        }
        while(!Quit && !done);
        
        if(pos==0)
            goto switched;
            
        ++msgptr;
        return true;
    }
    
#endif
switched:
    int lev = (int)(grab_next_argument());
    donewmsg(lev);
    msgptr--; // To counteract it being incremented after this routine is called.
    putprices(false);
    return true;
    }
    
    return false;
}

bool q30_active();

// Wraps the message string... probably.
void wrapmsgstr(char *s3)
{
    int j=0;

    if(MsgStrings[msgstr].stringflags & STRINGFLAG_WRAP)
    {
        if(msgspace)
        {
            // 2.55/3.0 (upstream's fix): another space after a space is not a word, so the
            // word after a run of spaces is still measured whole. 2.53 takes the space as an
            // empty word, and after an even run of spaces measures the next word a letter at a
            // time; 2.53 quests keep that, as their strings and replays were made with it.
            if(msgtext(msgstr)[msgptr] >= 32 && msgtext(msgstr)[msgptr] <= 126 &&
               !(msgtext(msgstr)[msgptr] == ' ' && q30_active()))
            {
                for(int k=0; msgtext(msgstr)[msgptr+k] && msgtext(msgstr)[msgptr+k] != ' '; k++)
                {
                    // (j < 144: s3 holds 145; only a 3.0 string's longer text can reach it)
                    if(msgtext(msgstr)[msgptr+k] >= 32 && msgtext(msgstr)[msgptr+k] <= 126 && j < 144) s3[j++] = msgtext(msgstr)[msgptr+k];
                }
                
                s3[j] = 0;
                msgspace = false;
            }
            else
            {
                s3[0] = msgtext(msgstr)[msgptr];
                s3[1] = 0;
            }
        }
        else
        {
            s3[0] = msgtext(msgstr)[msgptr];
            s3[1] = 0;
            
            if(s3[0] == ' ') msgspace=true;
        }
    }
    else
    {
        s3[0] = msgtext(msgstr)[msgptr];
        s3[1] = 0;
    }
}

// Returns true if the pointer is at a string's
// null terminator or a trailing space
bool atend(char *str)
{
    int i=0;
    
    while(str[i]==' ')
        i++;
        
    return str[i]=='\0';
}

// 2.55/3.0 (upstream's enqueued_str): a string to show after the current one ends, as an
// item's pickup string after a shop's. Only 2.55+ quests ever set it.
int q30_enqueued_str = 0;

void putmsg()
{
    if(!msgorig) msgorig=msgstr;

    if(linkedmsgclk>0)
    {
        if(linkedmsgclk==1)
        {
            if(cAbtn()||cBbtn())
            {
                msgstr=MsgStrings[msgstr].nextstring;

                if(!msgstr && q30_enqueued_str)
                {
                    msgstr = q30_enqueued_str;
                    q30_enqueued_str = 0;
                }

                if(!msgstr)
                {
                    msgfont=zfont;
                    
                    if(tmpscr->room!=rGRUMBLE)
                        blockpath=false;
                        
                    dismissmsg();
                    goto disappear;
                }
                
                donewmsg(msgstr);
                putprices(false);
            }
        }
        else
        {
            --linkedmsgclk;
        }
    }
    
    if(!msgstr || msgpos>=10000 || msgptr>=msgsize(msgstr) || cursor_y >= msg_h+q30_msg_height_extra(msgstr))
    {
        if(!msgstr)
            msgorig=0;
            
        msg_active = false;
        return;
    }
    
    msg_onscreen = true; // Now the message is onscreen (see donewmsg()).
    
    char s3[145];
    int tlength;
    
    // Bypass the string with the B button!
    if(((cBbtn())&&(get_bit(quest_rules,qr_ALLOWMSGBYPASS))) || msgspeed==0)
    {
        //finish writing out the string
        while(msgptr<msgsize(msgstr) && !atend(msgtext(msgstr)+msgptr))
        {
            if(msgspeed && !(cBbtn() && get_bit(quest_rules,qr_ALLOWMSGBYPASS)))
                goto breakout; // break out if message speed was changed to non-zero
            else if(!parsemsgcode())
            {
                if(cursor_y >= msg_h+q30_msg_height_extra(msgstr))
                    break;
                    
                wrapmsgstr(s3);
                
                if(msgtext(msgstr)[msgptr]==' ')
                {
                    tlength = msgfont->vtable->char_length(msgfont, msgtext(msgstr)[msgptr]) + MsgStrings[msgstr].hspace;
                    
                    if(cursor_x+tlength > msg_w+q30_msg_wrap_extra(msgstr) && ((cursor_x > msg_w+q30_msg_wrap_extra(msgstr) || !(MsgStrings[msgstr].stringflags & STRINGFLAG_WRAP)) ? true : strcmp(s3," ")!=0))
                    {
                        cursor_y += text_height(msgfont) + MsgStrings[msgstr].vspace;
                        cursor_x=0;
                    }
                    
                    textprintf_ex(msgbmpbuf,msgfont,cursor_x+q30_msg_text_x(msgstr),cursor_y+q30_msg_text_y(msgstr),msgcolour,-1,
                                  "%c",msgtext(msgstr)[msgptr]);
                    cursor_x+=tlength;
                }
                else
                {
                    tlength = text_length(msgfont, s3) + ((int)strlen(s3)*MsgStrings[msgstr].hspace);
                    
                    if(cursor_x+tlength > msg_w+q30_msg_wrap_extra(msgstr) && ((cursor_x > msg_w+q30_msg_wrap_extra(msgstr) || !(MsgStrings[msgstr].stringflags & STRINGFLAG_WRAP)) ? true : strcmp(s3," ")!=0))
                    {
                        cursor_y += text_height(msgfont) + MsgStrings[msgstr].vspace;
                        cursor_x=0;
                    }
                    
                    sfx(MsgStrings[msgstr].sfx);
                    textprintf_ex(msgbmpbuf,msgfont,cursor_x+q30_msg_text_x(msgstr),cursor_y+q30_msg_text_y(msgstr),msgcolour,-1,
                                  "%c",msgtext(msgstr)[msgptr]);
                    cursor_x += msgfont->vtable->char_length(msgfont, msgtext(msgstr)[msgptr]);
                    cursor_x += MsgStrings[msgstr].hspace;
                }
                
                msgpos++;
            }
            
            ++msgptr;
            
            if(atend(msgtext(msgstr)+msgptr))
            {
                if(MsgStrings[msgstr].nextstring)
                {
                    if(MsgStrings[MsgStrings[msgstr].nextstring].stringflags & STRINGFLAG_CONT)
                    {
                        msgstr=MsgStrings[msgstr].nextstring;
                        msgpos=msgptr=0;
                        msgfont=setmsgfont();
                    }
                }
            }
        }
        
        msgclk=72;
        msgpos=10000;
    }
    else
    {
breakout:

        if(((msgclk++)%(msgspeed+1)<msgspeed)&&((!cAbtn())||(!get_bit(quest_rules,qr_ALLOWFASTMSG))))
            return;
    }
    
    // Start writing the string
    if(msgptr == 0)
    {
        while(msgtext(msgstr)[msgptr]==' ')
        {
            tlength = msgfont->vtable->char_length(msgfont, msgtext(msgstr)[msgptr]) + MsgStrings[msgstr].hspace;
            
            if(cursor_x+tlength > msg_w+q30_msg_wrap_extra(msgstr) && ((cursor_x > msg_w+q30_msg_wrap_extra(msgstr) || !(MsgStrings[msgstr].stringflags & STRINGFLAG_WRAP)) ? 1 : msg_space_wraps(s3)))
            {
                cursor_y += text_height(msgfont) + MsgStrings[msgstr].vspace;
                cursor_x=0;
            }
            
            cursor_x+=tlength;
            ++msgptr;
            ++msgpos;
            
            // The "Continue From Previous" feature
            if(atend(msgtext(msgstr)+msgptr))
            {
                if(MsgStrings[msgstr].nextstring)
                {
                    if(MsgStrings[MsgStrings[msgstr].nextstring].stringflags & STRINGFLAG_CONT)
                    {
                        msgstr=MsgStrings[msgstr].nextstring;
                        msgpos=msgptr=0;
                        msgfont=setmsgfont();
                    }
                }
            }
        }
    }
    
    // Continue printing the string!
    if(!atend(msgtext(msgstr)+msgptr) && cursor_y < msg_h+q30_msg_height_extra(msgstr))
    {
        if(!parsemsgcode())
        {
            wrapmsgstr(s3);

            tlength = text_length(msgfont, s3) + ((int)strlen(s3)*MsgStrings[msgstr].hspace);


            if(cursor_x+tlength > msg_w+q30_msg_wrap_extra(msgstr) && ((cursor_x > msg_w+q30_msg_wrap_extra(msgstr) || !(MsgStrings[msgstr].stringflags & STRINGFLAG_WRAP)) ? true : strcmp(s3," ")!=0))
            {
                cursor_y += text_height(msgfont) + MsgStrings[msgstr].vspace;
                cursor_x=0;
                //if(space) s3[0]=0;
            }
            
            sfx(MsgStrings[msgstr].sfx);
            textprintf_ex(msgbmpbuf,msgfont,cursor_x+q30_msg_text_x(msgstr),cursor_y+q30_msg_text_y(msgstr),msgcolour,-1,
                          "%c",msgtext(msgstr)[msgptr]);
            cursor_x += msgfont->vtable->char_length(msgfont, msgtext(msgstr)[msgptr]);
            cursor_x += MsgStrings[msgstr].hspace;
            msgpos++;
        }
        
        msgptr++;
        
        if(atend(msgtext(msgstr)+msgptr))
        {
            if(MsgStrings[msgstr].nextstring)
            {
                if(MsgStrings[MsgStrings[msgstr].nextstring].stringflags & STRINGFLAG_CONT)
                {
                    msgstr=MsgStrings[msgstr].nextstring;
                    msgpos=msgptr=0;
                    msgfont=setmsgfont();
                }
            }
        }
        
        if((msgtext(msgstr)[msgptr]==' ') && (msgtext(msgstr)[msgptr+1]==' '))
            while(msgtext(msgstr)[msgptr]==' ')
            {
                // 2.55/3.0 (upstream): the word after a run of spaces is measured whole, so it
                // goes to the next line together rather than a letter at a time
                if(q30_active())
                    msgspace = true;

                tlength = msgfont->vtable->char_length(msgfont, msgtext(msgstr)[msgptr]) + MsgStrings[msgstr].hspace;
                
                if(cursor_x+tlength > msg_w+q30_msg_wrap_extra(msgstr) && ((cursor_x > msg_w+q30_msg_wrap_extra(msgstr) || !(MsgStrings[msgstr].stringflags & STRINGFLAG_WRAP)) ? true : msg_space_wraps(s3)))
                {
                    cursor_y += text_height(msgfont) + MsgStrings[msgstr].vspace;
                    cursor_x=0;
                }
                
                cursor_x+=tlength;
                ++msgpos;
                ++msgptr;
                
                if(atend(msgtext(msgstr)+msgptr))
                {
                    if(MsgStrings[msgstr].nextstring)
                    {
                        if(MsgStrings[MsgStrings[msgstr].nextstring].stringflags & STRINGFLAG_CONT)
                        {
                            msgstr=MsgStrings[msgstr].nextstring;
                            msgpos=msgptr=0;
                            msgfont=setmsgfont();
                        }
                    }
                }
            }
    }
    
    // Done printing the string
    if((msgpos>=10000 || msgptr>=msgsize(msgstr) || cursor_y >= msg_h+q30_msg_height_extra(msgstr) || atend(msgtext(msgstr)+msgptr)) && !linkedmsgclk)
    {
        while(parsemsgcode()) // Finish remaining control codes
            ;
            
        // Go to next string, or make it disappear by going to string 0.
        if(MsgStrings[msgstr].nextstring!=0 || get_bit(quest_rules,qr_MSGDISAPPEAR) || q30_enqueued_str)
        {
            linkedmsgclk=51;
        }
        
        if(MsgStrings[msgstr].nextstring==0)
        {
            if(!get_bit(quest_rules,qr_MSGDISAPPEAR))
            {
disappear:
                msg_active = false;
                Link.finishedmsg();
            }
            
            if(repaircharge)
            {
                //       if (get_bit(quest_rules,qr_REPAIRFIX)) {
                //         fixed_door=true;
                //       }
                game->change_drupy(-tmpscr[currscr<128?0:1].catchall);
                repaircharge = 0;
            }
            
            if(adjustmagic)
            {
                if(game->get_magicdrainrate())
                    game->set_magicdrainrate(1);
                    
                adjustmagic = false;
                sfx(WAV_SCALE);
                setmapflag();
            }
            
            if(learnslash)
            {
                game->set_canslash(1);
                learnslash = false;
                sfx(WAV_SCALE);
                setmapflag();
            }
        }
    }
}

int message_more_y()
{
    //Is the flag ticked, do we really want a message more y larger than 160?
    int msgy=zc_min((zinit.msg_more_is_offset==0)?zinit.msg_more_y:zinit.msg_more_y+MsgStrings[msgstr].y ,160);
    msgy+=playing_field_offset;
    return msgy;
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

