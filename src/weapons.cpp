//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  sprite.cc
//
//  Sprite classes:
//   - sprite:      base class for the guys and enemies in zelda.cc
//   - movingblock: the moving block class
//   - sprite_list: main container class for different groups of sprites
//   - item:        items class
//
//--------------------------------------------------------

#ifndef __GTHREAD_HIDE_WIN32API
#define __GTHREAD_HIDE_WIN32API 1
#endif                            //prevent indirectly including windows.h

#include "precompiled.h" //always first

#include <string.h>

#include "weapons.h"
#include "zelda.h"
#include "zsys.h"
#include "maps.h"
#include "tiles.h"
#include "pal.h"
#include "link.h"
#include "mem_debug.h"
#include "port/game/q30_triggers.h"
#include "port/game/q30_math.h"     // zc_sin & co.: upstream's deterministic trig for 2.55/3.0 quests
#include "port/game/q30_regions.h"

extern LinkClass Link;
extern zinitdata zinit;
extern int directWpn;
extern byte epilepsyFlashReduction;
extern word quest_header_zelda_version, quest_header_zelda_build;

// The fire a book adds to the wand's magic. 2.55/3.0: its power is the book's attribute 4 (at least 1)
// and its sound the book's own, in quests last saved in 2.55 or newer; 2.53's are always 1 and WAV_FIRE.
static int q30_book_fire_power(int book)
{
    return (q30_active() && book >= 0) ? zc_max(1, (int)itemsbuf[book].misc4) : 1;
}

static int q30_book_fire_sound(int book)
{
    return (q30_active() && quest_header_zelda_version >= 0x255 && book >= 0 && itemsbuf[book].usesound > 0) ? itemsbuf[book].usesound : WAV_FIRE;
}
extern byte quest_ewpn_offset_rule_saved; // qst.cpp

// A mirror's 16-pixel cell. 2.53's & 0xF0 wraps a point past the screen's edge onto it; in a 3.0
// scrolling region that point is on the next screen, so it keeps its own cell there.
static inline int q30_cell16(int v)
{
    return q30_region_on() ? (v & ~15) : (v & 0xF0);
}

// The cell a reflected weapon passes over before it can reflect again. 2.53's key wraps a point past
// the screen's edge onto a cell of it, and a 3.0 scrolling region's hand-off moves the world under it;
// there it is the point's place in the region (upstream's rpos), which neither does.
static inline int q30_mirror_key(int x, int y)
{
    if(q30_region_on())
        return 0x10000 + q30_region_rpos_at(x + q30_region_offset_x(), y + q30_region_offset_y());

    return (y & 0xF0) + (x >> 4);
}

/**************************************/
/***********  Weapon Class  ***********/
/**************************************/

// "Correct Offset Enemy Weapon Collision" in 2.50.0 and 2.50.1 (builds 20-28, their
// betas included): on gave boomerangs, rocks, swords and magic the narrow 8-pixel box,
// off a 0/15 box, and no other weapon read it. 2.50.2 turned it into "use 16x16 boxes",
// and the loader forces it on for these quests, so their own setting comes from qst.cpp.
// Returns -1 for other quests, else the rule as those versions read it. A player who
// toggles the rule (the half-tile collision menu entry) flips it here too.
static int ewpn_offset_rule_250()
{
    if(quest_header_zelda_version != 0x250 || quest_header_zelda_build < 20 || quest_header_zelda_build > 28)
        return -1;

    return quest_ewpn_offset_rule_saved ^ (get_bit(quest_rules, qr_OFFSETEWPNCOLLISIONFIX) ? 0 : 1);
}

// The 16x16 boxes of 2.50.2 and later. Never for 2.50.0/2.50.1 quests.
static bool ewpn_full_boxes()
{
    return ewpn_offset_rule_250() < 0 && get_bit(quest_rules, qr_OFFSETEWPNCOLLISIONFIX);
}

// The box of an enemy boomerang, rock, sword or magic shot.
static void ewpn_shot_box(weapon *w)
{
    const int old = ewpn_offset_rule_250();

    if(old == 0)
    {
        w->hxofs = 0;
        w->hxsz = 15;
    }
    else if(old < 0 && get_bit(quest_rules, qr_OFFSETEWPNCOLLISIONFIX))
    {
        w->hxofs = w->hyofs = 0;
        w->hxsz = w->hysz = 16;
    }
    else
    {
        w->hxofs = 4;
        w->hxsz = 8;
    }
}

byte boomframe[16] = {0,0,1,0,2,0,1,1,0,1,1,3,2,2,1,2};
byte bszboomflip[4] = {0,2,3,1};

void q30_lighting(bool existslight, bool stay);    // pal.cpp
void q30_enemy_weapon_made(weapon *w);     // q30_scripts_data.h: an enemy's weapon data for the weapon it fires
int q30_enemy_weapon_special_sfx(const weapon *w);  // q30_scripts_data.h: its special sound (-1: none)

// 2.55/3.0: the special sound of an enemy's bomb or boomerang (upstream's specialsfx), by weapon UID; noted as
// the weapon is made, while its enemy is still there (never destroyed: weapons go after it at exit)
static std::map<long, int> &q30_special_sfx = *new std::map<long, int>;

static int q30_weapon_special_sfx(weapon *w, int dflt)
{
    std::map<long, int>::const_iterator it = q30_special_sfx.find(w->getUID());
    return it == q30_special_sfx.end() ? dflt : it->second;
}
void q30_weapon_death_fx(weapon *w);       // q30_scripts_live.h: a weapon's death item, dropset, sprite, sound
bool q30_weapon_timeout_tick(weapon *w);   // q30_weapon_fx.h: the weapon data's timeout, counted down; true as it runs out
void q30_weapon_timeout_clear(weapon *w);
int q30_weapon_pierce(weapon *w, int set); // its PierceCount (set >= -1 writes it)
void q30_weapon_clear_lift(weapon *w);
void q30_weapon_burn_frame(weapon *w);     // the burning sprite for the fire it burns with
void q30_weapon_copy_data(long from, long to); // q30_weapon_fx.h: a copied weapon's weapon data goes with it
void q30_weapon_clear_script(weapon *w);   // its script ends (qr_BOMB_BOOMS_CLEAR_SCRIPTS)
void q30_weapon_default_moveflags(weapon *w);  // q30_weapon_fx.h: 3.0 height, gravity, landing and solids
void q30_weapon_fall(weapon *w);
bool q30_run_weapon_spawn_script(weapon *w);    // its script, once more as it starts; true if that removed it
void q30_weapon_solid(weapon *w);
bool q30_weapon_no_collision(weapon *w);
void q30_weapon_blast_flags(weapon *w, int how);
void q30_weapon_pits(weapon *w);          // q30_weapon_fx.h: falling into pits and drowning
int q30_weapon_falling(weapon *w);
int q30_weapon_fall_draw(weapon *w);

// ---- 2.55/3.0 bomb blasts without qr_OLD_BOMB_HITBOXES (411) --------------------------
// A blast is 7 squares of 16 pixels about the bomb, 17 for a super bomb's, or a circle when its
// item's attribute 7 is a radius (upstream's weapon::hit and getBombPositions).
static const signed char q30_bomb_dx[7] = { -16, -8, -8, 0, 8, 8, 16 };
static const signed char q30_bomb_dy[7] = { 0, -16, 16, 0, -16, 16, 0 };
static const signed char q30_sbomb_dx[17] = { -8, 8, -24, -8, 8, 24, -32, -16, 0, 16, 32, -24, -8, 8, 24, -8, 8 };
static const signed char q30_sbomb_dy[17] = { -32, -32, -16, -16, -16, -16, 0, 0, 0, 0, 0, 16, 16, 16, 16, 32, 32 };

// whether this weapon is such a blast (never in a 2.53 quest)
static bool q30_new_blast(const weapon *w)
{
    return (w->id==wBomb || w->id==wSBomb || w->id==ewBomb || w->id==ewSBomb) && !q30_version_rule(411);
}

static int q30_blast_radius(const weapon *w)
{
    return (w->parentitem >= 0 && w->parentitem < q30_items_end()) ? (int)itemsbuf[w->parentitem].misc7 : 0;
}

// The blast against a box at tx, ty whose middle is cx, cy (the heights are looked at before)
static bool q30_blast_hits(weapon *w, fix tx, fix ty, int tw, int th, int cx, int cy)
{
    const int bx = int(w->x), by = int(w->y) - w->q30_fz_px();
    const int rad = q30_blast_radius(w);

    if(rad >= 1)
        return distance(bx + 8, by + 8, cx, cy) <= rad;

    const bool big = w->id==wSBomb;     // (upstream: not an enemy's super bomb)

    for(int q = 0; q < (big ? 17 : 7); ++q)
    {
        const int sx = bx + (big ? q30_sbomb_dx : q30_bomb_dx)[q], sy = by + (big ? q30_sbomb_dy : q30_bomb_dy)[q];

        if(tx < sx + 16 && ty < sy + 16 && tx + tw > sx && ty + th > sy)
            return true;
    }

    return false;
}

// The combos the blast covers, as (y, x) of their top left corners; past the screen's edges only in a
// 3.0 scrolling region
void q30_blast_combos(weapon *w, std::set<std::pair<int, int> > &out)
{
    const int bx = int(w->x), by = int(w->y) - w->q30_fz_px();
    const int rad = q30_blast_radius(w);
    int l, t, r, b;
    q30_region_bounds(&l, &t, &r, &b);

    auto put = [&](int px, int py)
    {
        if(px >= l && py >= t && px < r && py < b)
            out.insert(std::make_pair(py & ~15, px & ~15));
    };

    if(rad >= 1)
    {
        put(bx + 8, by + 8);    // (always one)
        const int n = (rad + 15) / 16;

        for(int cy = (by >> 4) - n; cy <= (by >> 4) + n; ++cy)
            for(int cx = (bx >> 4) - n; cx <= (bx >> 4) + n; ++cx)
                if(distance(bx, by, cx * 16, cy * 16) <= rad)
                    put(cx * 16, cy * 16);

        return;
    }

    const bool big = w->id==wSBomb || w->id==ewSBomb;

    for(int q = 0; q < (big ? 17 : 7); ++q)
    {
        const int sx = bx + (big ? q30_sbomb_dx : q30_bomb_dx)[q], sy = by + (big ? q30_sbomb_dy : q30_bomb_dy)[q];
        put(sx, sy);
        put(sx + 15, sy);
        put(sx, sy + 15);
        put(sx + 15, sy + 15);
    }
}

// 2.55/3.0 without qr_BROKEN_HORIZONTAL_WEAPON_ANIM (236): a weapon facing sideways animates from
// its sideways tile (upstream's _handle_loadsprite: o_tile = tile after each update_weapon_frame)
static bool q30_horiz_base() { return q30_active() && !q30_quest_rule(236); }
static bool q30_diagonal(int d) { return q30_active() && d >= l_up && d <= r_down; }

// a flashing weapon's cset and the beam shards' flicker: 2.55/3.0 from upstream's global frame counter
extern int q30_game_frame_base;     // zelda.cpp (upstream's global_frame = frame - this during the frame)
static int q30_flash_frame() { return q30_active() ? frame - q30_game_frame_base : frame; }

//light up the screen if there is at least one "lit" weapon
//otherwise darken the screen
// perm (2.55/3.0 quests only, upstream's checkLightSources(true)): the room stays lit until the
// screen changes
void checkLightSources(bool perm = false)
{
    for(int i=0; i<Lwpns.Count(); i++)
    {
        if(((weapon *)Lwpns.spr(i))->isLit)
        {
            q30_lighting(true, perm);
            return;
        }
    }

    for(int i=0; i<Ewpns.Count(); i++)
    {
        if(((weapon *)Ewpns.spr(i))->isLit)
        {
            q30_lighting(true, perm);
            return;
        }
    }

    q30_lighting(false, perm);
}

// Whether the flames of Link's fire item light the room only while they burn. 2.53 quests go by
// qr_TEMPCANDLELIGHT; 2.55/3.0 quests by the candle's or book's own flag 5, as upstream (the
// reader sets that flag from the rule for items saved before it existed), and by the rule for
// fire with no item behind it.
static bool fire_light_temporary(int parentitem)
{
    if(!q30_active() || parentitem < 0 || parentitem >= q30_items_end())
        return get_bit(quest_rules,qr_TEMPCANDLELIGHT) != 0;

    return (itemsbuf[parentitem].flags & ITEM_FLAG5) != 0;
}

// The flames that light the room (upstream's flame_count: a reflected flame is one too)
static int flame_count()
{
    return Lwpns.idCount(wFire) + Ewpns.idCount(ewFlame) + (q30_active() ? Lwpns.idCount(Q30W_REFFIRE) : 0);
}

// A script weapon's quarter turn for its direction, its sprite pointing up (upstream)
static int q30_dir_flip(int dir)
{
    return dir==down ? 2 : dir==left ? 7 : dir==right ? 4 : 0;
}

void getdraggeditem(int j)
{
    item *it=(item*)items.spr(j);
    
    if(it==NULL)
        return;
        
    it->x = LinkX();
    it->y = LinkY();
    it->z = LinkZ();
    it->fakez = Link.fakez;
    LinkCheckItems();
}

void weapon::seekLink()
{
    angular = true;
    angle = zc_atan2(double(LinkY()-y),double(LinkX()-x));
    q30_weapon_turn(this, false, false);
    
    if(angle==-PI || angle==PI) dir=left;
    else if(angle==-PI/2) dir=up;
    else if(angle==PI/2)  dir=down;
    else if(angle==0)     dir=right;
    else if(angle<-PI/2)  dir=l_up;
    else if(angle<0)      dir=r_up;
    else if(angle>(PI/2))   dir=l_down;
    else                  dir=r_down;
    
    if(z>LinkZ()) z--;
    else if(z<LinkZ()) z++;

    if(fakez>Link.fakez) fakez-=10000;
    else if(fakez<Link.fakez) fakez+=10000;
}

void weapon::seekEnemy(int j)
{
    angular = true;
    fix mindistance=(fix)1000000;
    fix tempdistance;
    
    if((j==-1)||(j>=GuyCount()))
    {
        j=-1;
        
        for(int i=0; i<GuyCount(); i++)
        {
            //        tempdistance=sqrt(pow(abs(x-GuyX(i)),2)+pow(abs(y-GuyY(i)),2));
            tempdistance=distance(x,y,GuyX(i),GuyY(i));
            
            if((tempdistance<mindistance)&&(GuyID(i)>=10) && !GuySuperman(i))
            {
                mindistance=tempdistance;
                j=i;
            }
        }
    }
    
    if(j==-1)
    {
        return;
    }
    
    angle = zc_atan2(double(GuyY(j)-y),double(GuyX(j)-x));
    
    if(angle==-PI || angle==PI) dir=left;
    else if(angle==-PI/2) dir=up;
    else if(angle==PI/2)  dir=down;
    else if(angle==0)     dir=right;
    else if(angle<-PI/2)  dir=l_up;
    else if(angle<0)      dir=r_up;
    else if(angle>PI/2)   dir=l_down;
    else                  dir=r_down;
}

int weapon::seekEnemy2(int j)
{
    angular = true;
    fix mindistance=(fix)1000000;
    fix tempdistance;
    
    if((j==-1)||(j>=GuyCount()))
    {
        j=-1;
        
        for(int i=0; i<GuyCount(); i++)
        {
            //        tempdistance=sqrt(pow(abs(x-GuyX(i)),2)+pow(abs(y-GuyY(i)),2));
            tempdistance=distance(dummy_fix[0],dummy_fix[1],GuyX(i),GuyY(i));
            
            if((tempdistance<mindistance)&&(GuyID(i)>=10) && !GuySuperman(i))
            {
                mindistance=tempdistance;
                j=i;
            }
        }
    }
    
    if(j==-1)
    {
        return j;
    }
    
    //al_trace("Guy: %d, gx: %f, gy: %f, x: %f, y: %f\n", j, float(GuyX(j)), float(GuyY(j)), float(dummy_fix[0]), float(dummy_fix[1]));
    angle = zc_atan2(double(GuyY(j)-dummy_fix[1]),double(GuyX(j)-dummy_fix[0]));
    q30_weapon_turn(this, false, false);
    
    if(angle==-PI || angle==PI) dir=left;
    else if(angle==-PI/2) dir=up;
    else if(angle==PI/2)  dir=down;
    else if(angle==0)     dir=right;
    else if(angle<-PI/2)  dir=l_up;
    else if(angle<0)      dir=r_up;
    else if(angle>PI/2)   dir=l_down;
    else                  dir=r_down;
    
    return j;
}

weapon::weapon(weapon const & other):
    sprite(other),
    q30_stepped(other.q30_stepped),
    q30_started(other.q30_started),
    q30_dying_frame(other.q30_dying_frame),
    q30_ref_o_tile(other.q30_ref_o_tile),
    q30_wind_ends(other.q30_wind_ends),
    q30_mirrored(other.q30_mirrored),
    q30_fake(other.q30_fake),
    q30_ignoreffc(other.q30_ignoreffc),
    power(other.power),
    type(other.type),
    dead(other.dead),
    clk2(other.clk2),
    misc2(other.misc2),
    ignorecombo(other.ignorecombo),
    isLit(other.isLit),
    parentid(other.parentid),
    parentitem(other.parentitem),
    dragging(other.dragging),
    step(other.step),
    bounce(other.bounce),
    ignoreLink(other.ignoreLink),
    flash(other.flash),
    wid(other.wid),
    aframe(other.aframe),
    csclk(other.csclk),
    o_tile(other.o_tile),
    o_cset(other.o_cset),
    o_speed(other.o_speed),
    o_type(other.o_type),
    frames(other.frames),
    o_flip(other.o_flip),
    temp1(other.temp1),
	behind(other.behind),
    linkedItem(other.linkedItem)

{
    for(int i=0; i<10; ++i)
    {
        dummy_int[i]=other.dummy_int[i];
        dummy_fix[i]=other.dummy_fix[i];
        dummy_float[i]=other.dummy_float[i];
        dummy_bool[i]=other.dummy_bool[i];
    }
    
    /*for (int i=0; i<8; ++i)
    {
      d[i]=other.d[i];
    }
    for (int i=0; i<2; ++i)
    {
      a[i]=other.a[i];
    }*/
}

// Let's dispose of some sound effects!
weapon::~weapon()
{
    // 2.55/3.0: an enemy boomerang's special sound stops with it, unless another one is out with
    // qr_MORESOUNDS (upstream's cleanup_sfx)
    std::map<long, int>::iterator q30_sfx = q30_special_sfx.find(getUID());

    if(q30_sfx != q30_special_sfx.end())
    {
        const int s = q30_sfx->second;
        q30_special_sfx.erase(q30_sfx);
        bool other = false;

        for(int i = 0; id == ewBrang && get_bit(quest_rules, qr_MORESOUNDS) && i < Ewpns.Count(); ++i)
            other = other || (Ewpns.spr(i) != this && Ewpns.spr(i)->id == ewBrang);

        if(id == ewBrang && !other)
            stop_sfx(s);
    }

    // First, check for the existence of weapons that don't have parentitems
    // but make looping sounds anyway.
    if(parentitem<0 && get_bit(quest_rules, qr_MORESOUNDS))
    {
        //I am reasonably confident that I fixed these expressions. ~pkmnfrk
        if(id==ewBrang && Ewpns.idCount(ewBrang) > 0)
            return;
            
        if(id==wWind && Lwpns.idCount(wWind) > 0)
            return;
    }
    
    // Check each Lwpn to see if this weapon's sound is also allocated by it.
    if(parentitem>=0)
    {
        for(int i=0; i<Lwpns.Count(); i++)
        {
            weapon *w = ((weapon *)Lwpns.spr(i));
            
            if(w->getUID() == getUID())  // Itself!
            {
                continue;
            }
            
            int wparent = w->parentitem;
            
            if(wparent>=0 && (itemsbuf[wparent].family == itype_brang || itemsbuf[wparent].family == itype_nayruslove
                              || itemsbuf[wparent].family == itype_hookshot || itemsbuf[wparent].family == itype_cbyrna))
            {
                if(itemsbuf[wparent].usesound == itemsbuf[parentitem].usesound)
                    return;
            }
        }
    }
    
    switch(id)
    {
    case wWind:
        stop_sfx(WAV_ZN1WHIRLWIND);
        break;
        
    case ewBrang:
        //stop_sfx(WAV_BRANG); //causes a bug -L
        break;
        
    case wBrang:
    case wCByrna:
        if(parentitem>=0)
        {
            stop_sfx(itemsbuf[parentitem].usesound);
        }
        
        break;
        
    case wSSparkle:
    case wFSparkle:
        if(parentitem>=0 && itemsbuf[parentitem].family==itype_cbyrna)
        {
            stop_sfx(itemsbuf[parentitem].usesound);
        }
        
        break;
    }
}

extern int q30_shooter_sprite;          // (below: a shooter combo's sprite for LOADGFX)
extern bool q30_shooter_sprite_used;
int q30_npc_wpnsprite(sprite *e);       // q30_scripts_live.h

// upstream's _ewpn_sprite: the weapons an enemy fires in its own weapon sprite, when it has one
// (and the script weapons, which have no other: _handle_loadsprite)
static int q30_ewpn_sprite(int id, int parentid)
{
    switch(id)
    {
    case wScript1: case wScript2: case wScript3: case wScript4: case wScript5: case wScript6: case wScript7:
    case wScript8: case wScript9: case wScript10:
    case ewLitBomb: case ewBomb: case ewLitSBomb: case ewSBomb: case ewBrang: case ewFireball:
    case ewFireball2: case ewRock: case ewArrow: case ewSword: case ewMagic: case ewFlame:
    case ewFlame2: case ewFireTrail: case ewWind:
        break;

    default:
        return -1;
    }

    sprite *e = parentid > -1 ? guys.getByUID(parentid) : NULL;
    const int spr = e ? q30_npc_wpnsprite(e) : 0;
    return (spr > 0 && spr < Q30_SPRITES) ? spr : -1;
}

bool q30_enemy_sprite_anims();      // guys.cpp: 2.55/3.0 without qr_HARDCODED_ENEMY_ANIMS

weapon::weapon(fix X,fix Y,fix Z,int Id,int Type,int pow,int Dir, int Parentitem, int prntid, bool isDummy) : sprite(), parentid(prntid)
{
    q30_stepped = true;
    q30_started = false;
    q30_dying_frame = false;
    q30_ref_o_tile = 0;
    q30_wind_ends = Type==1;
    q30_mirrored = q30_fake = false;
    q30_ignoreffc = -1;
    x=X;
    y=Y;
    z=Z;
    id=Id;
    type=Type;
    power=pow;
    parentitem=Parentitem;
    dir=zc_max(Dir,0);
    clk=clk2=flip=misc=misc2=0;
    frames=flash=wid=aframe=csclk=0;
    o_tile=0;   // (LOADGFX sets it; before, a weapon that never loads its graphics held whatever
                // was in memory, which a script reads as OriginalTile: upstream 1f5bcee8b)
    ignorecombo=-1;
    step=0;
    dead=-1;
    bounce=ignoreLink=false;
    yofs=playing_field_offset - 2;
    dragging=-1;
    hxsz=15;
    hysz=15;
    hzsz=8;
    isLit = false;
	linkedItem = -1;
    
    int defaultw, itemid = parentitem;

    // 2.55/3.0: an enemy's weapon in the enemy's own weapon sprite, as upstream's _ewpn_sprite
    // (a shooter combo's sprite still comes first)
    const int q30_shooter_kept = q30_shooter_sprite;
    const bool q30_shooter_used_kept = q30_shooter_sprite_used;

    if(q30_active() && q30_shooter_sprite < 0)
        q30_shooter_sprite = q30_ewpn_sprite(id, parentid);

    if(id>wEnemyWeapons)
    {
        canfreeze=true;
        
        if(id!=ewBrang)
        {
            if(Type&2)
            {
                misc=(Type>>3)-1;
                type &= ~2;
            }
            else
                misc=-1;
        }
    }
    
    switch(id)
    {
    case wSword: // Link's sword
    {
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_sword);
        }
        
        if(itemid >-1)
            defaultw = itemsbuf[itemid].wpn;
        else
            defaultw = wSWORD;
            
        hxsz=hysz=15;
        LOADGFX(defaultw);
        break;
    }
    
    case wWand: // Link's wand, as well as the Cane itself
    {
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_wand);
        }
        
        if(itemid >-1)
            defaultw = itemsbuf[itemid].wpn;
        else
            defaultw = wWAND;
            
        hxsz=15;
        hysz=15; //hysz=24;
        LOADGFX(defaultw);
        break;
    }
    
    case wHammer:
    {
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_hammer);
        }
        
        if(itemid >-1)
            defaultw = itemsbuf[itemid].wpn;
        else
            defaultw = wHAMMER;
            
        hxsz=15;
        hysz=24;
        LOADGFX(defaultw);
        break;
    }
    
    case wCByrna: // The Cane's beam
    {
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_cbyrna);
        }
        
        if(itemid >-1)
            defaultw = itemsbuf[itemid].wpn3;
        else
            defaultw = wCBYRNA;
            
        LOADGFX(defaultw);
        int speed = parentitem>-1 ? zc_max(itemsbuf[parentitem].misc1,1) : 1;
        int qty = parentitem>-1 ? zc_max(itemsbuf[parentitem].misc3,1) : 1;
        clk = (int)((((2*type*PI)/qty)
                     // Appear on top of the cane's hook
                     + (dir==right? 3*PI/2 : dir==left? PI/2 : dir==down ? 0 : PI))*speed);
        type = 0;
        
        if(parentitem>-1)
        {
            cont_sfx(itemsbuf[parentitem].usesound); //COuld be another place where the byrna orbit sound bug originates. -Z
        }
        
        break;
    }
    
    case wWhistle:
        xofs=1000;                                            // don't show
        x=y=hxofs=hyofs=0;
        hxsz=hysz=255;                                        // hit the whole screen
        break;
        
    case wWind:
    {
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_whistle);
        }
        
        if(itemid >-1)
            defaultw = itemsbuf[itemid].wpn;
        else
            defaultw = wWIND;
            
        LOADGFX(defaultw);
        
        if(get_bit(quest_rules,qr_MORESOUNDS))
            cont_sfx(WAV_ZN1WHIRLWIND);
            
        clk=-14;
        step=2;

        // 2.55/3.0 without qr_HARDCODED_ENEMY_ANIMS: upstream's sprite::draw plays the spawn sprite once
        // through for anything whose clock is below 0, and holds the clock meanwhile
        if(q30_enemy_sprite_anims())
            q30_spawn_spr = iwSpawn;

        break;
    }
    
    case wBeam:
    case wRefBeam:
        step = 3;
        
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_sword);
        }
        
        if(itemid>-1 && id!=wRefBeam)
            defaultw = itemsbuf[itemid].wpn3;
        else
            defaultw = ewSWORD;
            
        LOADGFX(defaultw);
        flash = 1;
        cs = 6;
        
        switch(dir)
        {
        case down:
            flip=get_bit(quest_rules,qr_SWORDWANDFLIPFIX)?3:2;
            
        case up:
            hyofs=2;
            hysz=12;
            break;
            
        case left:
            flip=1;
            
        case right: /*tile=o_tile+((frames>1)?frames:1)*/
            update_weapon_frame(((frames>1)?frames:1),o_tile); if(q30_horiz_base()) o_tile=tile;
            hxofs=2;
            hxsz=12;
            yofs = playing_field_offset+(BSZ ? 3 : 1);
            break;
        }
        
        if(id==wRefBeam)
        {
            ignorecombo=q30_mirror_key((int)x, (int)y);
        }
        
        break;
        
    case wArrow:
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_arrow);
        }
        
        if(itemid >-1)
            defaultw = itemsbuf[itemid].wpn;
        else
            defaultw = wARROW;
            
        LOADGFX(defaultw);
        step=3;
        
        switch(dir)
        {
        case down:
            flip=2;
            
        case up:
            hyofs=2;
            hysz=12;
            break;
            
        case left:
            flip=1;
            
        case right: /*tile=o_tile+((frames>1)?frames:1)*/
            update_weapon_frame(((frames>1)?frames:1),o_tile); if(q30_horiz_base()) o_tile=tile;
            yofs=playing_field_offset + 1;
            hyofs=2;
            hysz=14;
            hxofs=2;
            hxsz=12;
            break;
        }
        
        if(itemid >-1)
            misc = itemsbuf[itemid].misc1;
            
        break;
        
    case wSSparkle:
        LOADGFX(type ? type : wSSPARKLE);
        step=0;
        break;
        
    case wFSparkle:
        LOADGFX(type ? type : wFSPARKLE);
        step=0;
        break;
        
    case wFire:
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_candle);
        }
        
        switch(type)
        {
        case 3: // Din's Fire. This uses magicitem rather than itemid
            if(magicitem >-1 && !isDummy)
                defaultw = itemsbuf[magicitem].wpn5;
            else defaultw = wFIRE;
            
            break;
            
        case 2: // Wand
            if(itemid>-1 && !isDummy)
                defaultw = itemsbuf[itemid].wpn2;
            else defaultw = wFIRE;
            
            break;
            
        case 0:
        case 1: // Candles
            if(itemid>-1 && !isDummy)
            {
                defaultw = itemsbuf[itemid].wpn3;
                break;
            }
            
        default:
            defaultw = wFIRE;
        }
        
        LOADGFX(defaultw);
        step = (type<2)?.5:0;

        // 2.55/3.0: a candle's fire goes at its attribute 4 (1/100 px), an item's of another class
        // stays where it is, and only a candle's has the smaller hit box
        if(q30_active())
            step = parentitem < 0 ? 0.5 : itemsbuf[parentitem].family == itype_candle ? itemsbuf[parentitem].misc4 / 100.0 : 0.0;

        if(!q30_active() || (parentitem >= 0 && itemsbuf[parentitem].family == itype_candle))
        {
        hxofs = hyofs=1;
        hxsz = hysz = 14;
        }
        
        if(BSZ)
            yofs+=2;
            
        break;
        
    case wLitBomb:
    case wBomb:
    {
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_bomb);
        }
        
        if(itemid >-1)
        {
            defaultw = itemsbuf[itemid].wpn;
            misc = (id==wBomb ? 1 : itemsbuf[itemid].misc1);
        }
        else
        {
            defaultw = wBOMB;
            misc = (id==wBomb ? 1 : 50);
        }
        
        LOADGFX(defaultw);
        hxofs=hyofs=4;
        hxsz=hysz=8;
        break;
    }
    
    case wLitSBomb:
    case wSBomb:
    {
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_sbomb);
        }
        
        if(parentitem>-1)
        {
            defaultw = itemsbuf[itemid].wpn;
            misc = (id==wSBomb ? 1 : itemsbuf[itemid].misc1);
        }
        else
        {
            // (2.55/3.0: with no item, upstream's _handle_loadsprite takes the canonical super bomb's
            // sprite, as for bombs; the fuse stays 50)
            defaultw = (q30_active() && itemid>-1) ? itemsbuf[itemid].wpn : wSBOMB;
            misc = (id==wSBomb ? 1 : 50);
        }

        LOADGFX(defaultw);
        hxofs=hyofs=4;
        hxsz=hysz=8;
        break;
    }
    
    case wBait:
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_bait);
        }
        
        if(itemid >-1)
            defaultw = itemsbuf[itemid].wpn;
        else
            defaultw = wBAIT;
            
        LOADGFX(defaultw);
        break;
        
    case wMagic:
    {
        itemid = current_item_id(itype_book);
        bool book = true;
        
        if(itemid<0)
        {
            itemid = directWpn>-1 ? directWpn : current_item_id(itype_wand);
            book = false;
        }
        
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_wand);
            book = false;
        }
        
        if(itemid >-1)
            // Book Magic sprite is wpn, Wand Magic sprite is wpn3.
            defaultw = book ? itemsbuf[itemid].wpn : itemsbuf[itemid].wpn3;
        else
            defaultw = wMAGIC;
            
        LOADGFX(defaultw);
        step = (BSZ ? 3 : 2.5);
        
        switch(dir)
        {
        case down:
            flip=2;
            
        case up:
            hyofs=2;
            hysz=12;
            break;
            
        case left:
            flip=1;
            
        case right: /*tile=o_tile+((frames>1)?frames:1)*/
            update_weapon_frame(((frames>1)?frames:1),o_tile); if(q30_horiz_base()) o_tile=tile;
            hxofs=2;
            hxsz=12;
            break;
        }
        
        break;
    }
    
    case wBrang:
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_brang);
        }
        
        if(itemid >-1)
            defaultw = itemsbuf[itemid].wpn;
        else
            defaultw = wBRANG;
            
        LOADGFX(defaultw);
        hxofs=4;
        hxsz=7;
        hyofs=2;
        hysz=11;
        dummy_bool[0]=false;                                  //grenade armed?
        break;
        
    case wHookshot:
        hookshot_used=true;
        
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_hookshot);
        }
        
        if(itemid >-1)
            defaultw = q30_diagonal(dir) ? itemsbuf[itemid].wpn5 : itemsbuf[itemid].wpn;
        else
            defaultw = wHSHEAD;
            
        LOADGFX(defaultw);
        step = 4;
        clk2=256;
        
        switch(dir)
        {
        case down:
            flip=2;
            xofs+=4;
            yofs+=1;
            hyofs=2;
            hysz=12;
            break;
            
        case up:
            yofs+=3;
            xofs-=5;
            hyofs=2;
            hysz=12;
            break;
            
        case left:
            flip=1; /*tile=o_tile+((frames>1)?frames:1)*/update_weapon_frame(((frames>1)?frames:1),o_tile); if(q30_horiz_base()) o_tile=tile;
            xofs+=2;
            yofs=playing_field_offset+4;
            hxofs=2;
            hxsz=12;
            break;
            
        case right: /*tile=o_tile+((frames>1)?frames:1)*/
            update_weapon_frame(((frames>1)?frames:1),o_tile); if(q30_horiz_base()) o_tile=tile;
            xofs-=2;
            yofs=playing_field_offset+4;
            hxofs=2;
            hxsz=12;
            break;

        case l_up: case r_up: case l_down: case r_down:
            if(!q30_active())
                break;

            update_weapon_frame(((frames>1)?frames:0),o_tile); if(q30_horiz_base()) o_tile=tile;
            flip = dir - l_up;
            xofs-=3;
            yofs+=3;
            hxsz=hysz=12;
            break;
        }
        
        break;
        
    case wHSHandle:
        step = 0;
        
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_hookshot);
        }
        
        if(itemid >-1)
            defaultw = q30_diagonal(dir) ? itemsbuf[itemid].wpn6 : itemsbuf[itemid].wpn4;
        else
            defaultw = wHSHANDLE;
            
        LOADGFX(defaultw);
        
        switch(dir)
        {
        case down:
            flip=2;
            xofs+=4;
            yofs+=1;
            hyofs=2;
            hysz=12;
            break;
            
        case up:
            yofs+=3;
            xofs-=5;
            hyofs=2;
            hysz=12;
            break;
            
        case left:
            flip=1; /*tile=o_tile+((frames>1)?frames:1)*/update_weapon_frame(((frames>1)?frames:1),o_tile); if(q30_horiz_base()) o_tile=tile;
            xofs+=2;
            yofs=playing_field_offset+4;
            hxofs=2;
            hxsz=12;
            break;
            
        case right: /*tile=o_tile+((frames>1)?frames:1)*/
            update_weapon_frame(((frames>1)?frames:1),o_tile); if(q30_horiz_base()) o_tile=tile;
            xofs-=2;
            yofs=playing_field_offset+4;
            hxofs=2;
            hxsz=12;
            break;

        case l_up: case r_up: case l_down: case r_down:
            if(!q30_active())
                break;

            update_weapon_frame(((frames>1)?frames:0),o_tile); if(q30_horiz_base()) o_tile=tile;
            flip = dir - l_up;
            xofs-=3;
            yofs+=3;
            hxsz=hysz=12;
            break;
        }
        
        break;
        
    case wHSChain:
    {
        if(isDummy || itemid<0)
        {
            itemid = getCanonicalItemID(itemsbuf, itype_hookshot);
        }
        
        if(itemid >-1)
            defaultw = q30_diagonal(dir) ? itemsbuf[itemid].wpn7 : (dir<left) ? itemsbuf[itemid].wpn3 : itemsbuf[itemid].wpn2;
        else
            defaultw = (dir<left) ? wHSCHAIN_V : wHSCHAIN_H;
            
        step = 0;
        
        switch(dir)
        {
        case down:
            LOADGFX(defaultw);
            xofs+=4;
            yofs-=7;
            break;
            
        case up:
            LOADGFX(defaultw);
            xofs-=5;
            yofs+=11;
            break;
            
        case left:
            LOADGFX(defaultw);
            xofs+=10;
            yofs=playing_field_offset+4;
            break;
            
        case right:
            LOADGFX(defaultw);
            xofs-=10;
            yofs=playing_field_offset+4;
            break;

        case l_up: case r_up: case l_down: case r_down:
            if(!q30_active())
                break;

            LOADGFX(defaultw);
            update_weapon_frame(((frames>1)?frames:0),o_tile); if(q30_horiz_base()) o_tile=tile;
            flip = dir - l_up;
            xofs += (dir == l_up || dir == l_down) ? 10 : -10;
            yofs += (dir == l_up || dir == r_up) ? 7 : -7;
            break;
        }
    }
    break;
    
    case ewLitBomb:
    case ewBomb:
        LOADGFX(ewBOMB);
        hxofs=0;
        hxsz=16;

		if(ewpn_full_boxes())
		{
			hyofs=0;
			hysz=16;
		}
        
        if(id==ewBomb)
            misc=2;
        else
            step=3;
            
        switch(dir)
        {
        case down:
            flip=2;
            
        case up:
            break;
            
        case left:
	case l_down:
	case r_down:
            flip=1;
            
        case right: /*tile=o_tile+((frames>1)?frames:1)*/
            update_weapon_frame(((frames>1)?frames:1),o_tile); if(q30_horiz_base()) o_tile=tile;
            break;
        }
        
        break;
        
    case ewLitSBomb:
    case ewSBomb:
        LOADGFX(ewSBOMB);
        hxofs=0;
        hxsz=16;
		if(ewpn_full_boxes())
		{
			hyofs=0;
			hysz=16;
		}
        
        if(id==ewSBomb)
            misc=2;
        else
            step=3;
            
        switch(dir)
        {
        case down:
	case l_down:
	case r_down:
            flip=2;
            
        case up:
            break;
            
        case left:
	//case l_down:
            flip=1;
            
        case right: /*tile=o_tile+((frames>1)?frames:1)*/
            update_weapon_frame(((frames>1)?frames:1),o_tile); if(q30_horiz_base()) o_tile=tile;
            break;
        }
        
        break;
        
    case ewBrang:
        ewpn_shot_box(this);

        wid = zc_min(zc_max(current_item(itype_brang),1),3)-1+wBRANG;
        LOADGFX(wid);
        break;
        
    case ewFireball2:
        if(dir < 8)
            misc=dir;
        else
        {
            misc = -1;
        }
        
        //fallthrough
    case ewFireball:
    case wRefFireball:
        LOADGFX(ewFIREBALL);
        step=1.75;
        
        if(Type&2)
        {
            seekLink();
        }
        else misc=-1;
        
        break;
        
    case ewRock:
        LOADGFX(ewROCK);

        ewpn_shot_box(this);

        step=3;
        break;
        
    case ewArrow:
        LOADGFX(ewARROW);
        step=2;
        
        switch(dir)
        {
        case down:
		case l_down:
		case r_down:
            flip=2;
            
        case up:
            xofs=-4;
            hxsz=8;
            break;
            
        case left:
	//case l_down:
            flip=1;
            
        case right: /*tile=o_tile+((frames>1)?frames:1)*/
            update_weapon_frame(((frames>1)?frames:1),o_tile); if(q30_horiz_base()) o_tile=tile;
            yofs=playing_field_offset+1;
            break;
        }
        
        break;
        
    case ewSword:
        LOADGFX(ewSWORD);

        ewpn_shot_box(this);

        step=3;
        
        switch(dir)
        {
        case down:
	case l_down:
	case r_down:
            flip=2;
            
        case up:
            break;
            
        case left:
	
            flip=1;
            
        case right: /*tile=o_tile+((frames>1)?frames:1)*/
            update_weapon_frame(((frames>1)?frames:1),o_tile); if(q30_horiz_base()) o_tile=tile;
            yofs=playing_field_offset+1;
            break;
        }
        
        break;
        
    case wRefMagic:
    case ewMagic:
        LOADGFX(ewMAGIC);

        ewpn_shot_box(this);

        step=3;
        
        switch(dir)
        {
        case down:
	case l_down:
        case r_down: //fix 8-way shot wizzrone magic No. 2 -Z (22FEB19)
            flip=2;
            
        case up:
            break;
            
        case left:
            flip=1;
            
        case right: /*tile=o_tile+((frames>1)?frames:1)*/
            update_weapon_frame(((frames>1)?frames:1),o_tile); if(q30_horiz_base()) o_tile=tile;
            yofs=playing_field_offset+1;
            break;
        }
        
        if(id==wRefMagic)
        {
            ignorecombo=q30_mirror_key((int)x, (int)y);
        }
        
        break;
        
    case ewFlame:
    case ewFlame2:
        if(id==ewFlame)
            LOADGFX(ewFLAME);
        else
            LOADGFX(ewFLAME2);
            
        if(dir==255)
        {
            step=2;
            seekLink();
        }
        else
        {
            /*if(Dir<0)
            {
            	step = 0;
            }*/
            if(dir>right)
            {
                step = .707;
            }
            else
            {
                step = 1;
            }
        }
        
		if(ewpn_full_boxes())
		{
			hxofs=hyofs=0;
			hxsz=hysz=16;
		}
		else
		{
			hxofs = hyofs=1; // hof of 1 means that link can use the 'half-tile trick'.
			hxsz = hysz = 14;
		}
        
        if(BSZ)
            yofs+=2;
            
        break;
        
    case ewFireTrail:
        LOADGFX(ewFIRETRAIL);
        step=0;
        dir=-1;
        
        if(ewpn_full_boxes())
		{
			hxofs=hyofs=0;
			hxsz=hysz=16;
		}
		else
		{
			hxofs = hyofs=1; // hof of 1 means that link can use the 'half-tile trick'.
			hxsz = hysz = 15;
		}
        
        if(BSZ)
            yofs+=2;
            
        break;
        
    case ewWind:
        if(ewpn_full_boxes())
		{
			hxofs=hyofs=0;
			hxsz=hysz=16;
		}
		
        LOADGFX(ewWIND);
        clk=0;
        step=3;
        break;
        
    case wPhantom:
        switch(type)
        {
        case pDINSFIREROCKET:
            if(get_bit(quest_rules,qr_MORESOUNDS))
                sfx(WAV_ZN1ROCKETUP,(int)x);
                
            LOADGFX(itemsbuf[parentitem].wpn);
            step = 4;
            break;
            
        case pDINSFIREROCKETRETURN:
            if(get_bit(quest_rules,qr_MORESOUNDS))
                sfx(WAV_ZN1ROCKETDOWN,(int)x);
                
            LOADGFX(itemsbuf[parentitem].wpn2);
            step = 4;
            break;
            
        case pDINSFIREROCKETTRAIL:
            LOADGFX(itemsbuf[parentitem].wpn3);
            break;
            
        case pDINSFIREROCKETTRAILRETURN:
            LOADGFX(itemsbuf[parentitem].wpn4);
            break;
            
        case pMESSAGEMORE:
            LOADGFX(iwMore);
            break;
            
        case pNAYRUSLOVEROCKET1:
            LOADGFX(itemsbuf[parentitem].wpn);
            
            if(get_bit(quest_rules,qr_MORESOUNDS))
                sfx(WAV_ZN1ROCKETUP,(int)x);
                
            step = 4;
            drawstyle=itemsbuf[parentitem].flags & ITEM_FLAG2 ? 1 : 0;
            break;
            
        case pNAYRUSLOVEROCKETRETURN1:
            LOADGFX(itemsbuf[parentitem].wpn2);
            
            if(get_bit(quest_rules,qr_MORESOUNDS))
                sfx(WAV_ZN1ROCKETDOWN,(int)x);
                
            step = 4;
            drawstyle=itemsbuf[parentitem].flags & ITEM_FLAG2 ? 1 : 0;
            break;
            
        case pNAYRUSLOVEROCKETTRAIL1:
            LOADGFX(itemsbuf[parentitem].wpn3);
            drawstyle=itemsbuf[parentitem].flags & ITEM_FLAG2 ? 1 : 0;
            break;
            
        case pNAYRUSLOVEROCKETTRAILRETURN1:
            LOADGFX(itemsbuf[parentitem].wpn4);
            drawstyle=itemsbuf[parentitem].flags & ITEM_FLAG2 ? 1 : 0;
            break;
            
        case pNAYRUSLOVEROCKET2:
            LOADGFX(itemsbuf[parentitem].wpn6);
            step = 4;
            drawstyle=itemsbuf[parentitem].flags & ITEM_FLAG2 ? 1 : 0;
            break;
            
        case pNAYRUSLOVEROCKETRETURN2:
            LOADGFX(itemsbuf[parentitem].wpn7);
            step = 4;
            drawstyle=itemsbuf[parentitem].flags & ITEM_FLAG2 ? 1 : 0;
            break;
            
        case pNAYRUSLOVEROCKETTRAIL2:
            LOADGFX(itemsbuf[parentitem].wpn8);
            drawstyle=itemsbuf[parentitem].flags & ITEM_FLAG2 ? 1 : 0;
            break;
            
        case pNAYRUSLOVEROCKETTRAILRETURN2:
            LOADGFX(itemsbuf[parentitem].wpn9);
            drawstyle=itemsbuf[parentitem].flags & ITEM_FLAG2 ? 1 : 0;
            break;
            
        default:
            tile=0;
            break;
        }
        
        break;
        
    default:
        // 2.55/3.0: a custom weapon item's weapon or an ice rod's has the item's sprite, turned the
        // way it goes unless the item's flag 1 is set (upstream's _handle_loadsprite)
        if(q30_active() && ((id>=wScript1 && id<=wScript10) || id==Q30W_ICE) && parentitem>-1 && parentitem<q30_items_end())
        {
            LOADGFX(itemsbuf[parentitem].wpn);

            if(!(itemsbuf[parentitem].flags & ITEM_FLAG1))
                flip = q30_dir_flip(dir);

            break;
        }

        LOADGFX(0);
        break;
    }

    if(q30_shooter_kept < 0)    // (the enemy's sprite was this weapon's alone)
    {
        q30_shooter_sprite = q30_shooter_kept;
        q30_shooter_sprite_used = q30_shooter_used_kept;
    }

    if(q30_active())
    {
        q30_weapon_default_moveflags(this); // (upstream: the weapons that fall by default)
        q30_enemy_weapon_made(this);    // the enemy's weapon data (upstream's load_weap_data)

        const int q30_sfx = q30_enemy_weapon_special_sfx(this);

        if(q30_sfx >= 0)
            q30_special_sfx[getUID()] = q30_sfx;
    }
    // 2.55/3.0: a weapon an item makes takes on the item's weapon data (upstream's load_weap_data)
    if(parentitem > -1 && q30_active())
        q30_weapon_load_item_data(this);

    if(id>wEnemyWeapons && id!=ewBrang && (Type&4)!=0)  // Increase speed of Aquamentus 2 fireballs
    {
        step *=2;
    }
}

// A 3.0 shooter combo's weapon sprite (q30_triggers.cpp, while it makes the weapon): it replaces
// the sprite the weapon would load, before the weapon's own direction handling, as upstream's
// use_sprite does. -1 otherwise; q30_shooter_sprite_used says it was taken.
int q30_shooter_sprite = -1;
bool q30_shooter_sprite_used = false;

void weapon::LOADGFX(int wpn)
{
    if(q30_shooter_sprite >= 0)
    {
        wpn = q30_shooter_sprite;
        q30_shooter_sprite_used = true;
    }
    
    if(wpn<0)
        return;
        
    wid = wpn;
    flash = wpnsbuf[wid].misc&3;
    tile  = wpnsbuf[wid].tile;
    cs = wpnsbuf[wid].csets&15;
    o_tile = wpnsbuf[wid].tile;
    q30_ref_o_tile = o_tile;
    o_cset = wpnsbuf[wid].csets;
    o_flip=(wpnsbuf[wid].misc>>2)&3;
    o_speed = wpnsbuf[wid].speed;
    o_type = wpnsbuf[wid].type;
    frames = wpnsbuf[wid].frames;
    temp1 = wpnsbuf[wFIRE].tile;
    behind = (wpnsbuf[wid].misc&WF_BEHIND)!=0;
}

bool weapon::Dead()
{
    return dead!=-1;
}

bool weapon::clip()
{
    // 2.55/3.0 quests with "Weapons Better Screen Edge Hitbox" (upstream's weapon::clip): a weapon
    // goes only once its picture and its hitbox are both wholly outside the view, with no dungeon
    // border. Without it, Mystical Harps' Red Koopa lost the script eweapon that follows it (kept
    // 16 pixels below an FFC near the top wall) as soon as it was moved there.
    // a 3.0 weapon with a viewport despawn range (its weapon data's) goes when it is past that,
    // or, without the rule below, outside the region; nowhere else
    bool vp_gone = false;

    if(q30_vp_weapon_despawn(this, &vp_gone))
    {
        if(!q30_quest_rule(Q30_QR_WEAPON_BETTER_SCREEN_EDGE_HITBOX))
        {
            int l, t, r, b;
            q30_region_bounds(&l, &t, &r, &b);

            if(x < l || y < t || x > r - 16 || y > b)
                return true;
        }

        return vp_gone;
    }

    if(q30_quest_rule(Q30_QR_WEAPON_BETTER_SCREEN_EDGE_HITBOX))
    {
        int l = 0, t = 0, r = 256, b = 176;

        if(q30_region_on())
            q30_region_view_bounds(&l, &t, &r, &b);

        return (x + xofs + txsz*16 < l || y + yofs + tysz*16 < t || x + xofs > r || y + yofs > b)
               && (x + hxofs + hxsz < l || y + hyofs + hysz < t || x + hxofs > r || y + hyofs > b);
    }

    int c[4];
    int d2=isdungeon();
    int nb1 = get_bit(quest_rules,qr_NOBORDER) ? 16 : 0;
    int nb2 = get_bit(quest_rules,qr_NOBORDER) ? 8 : 0;
    
    if(id>wEnemyWeapons && id!=ewBrang)
    {
        c[0] = d2?32:(16-nb1);
        c[1] = d2?128:(144+nb1);
        c[2] = d2?32:(16-nb1);
        c[3] = d2?208:(224+nb1);
    }
    else if(id==wHookshot||id==wHSChain)
    {
        c[0] = d2?8:0;
        c[1] = d2?152:160;
        c[2] = d2?8:0;
        c[3] = d2?248:256;
    }
    else
    {
        c[0] = d2?18:2;
        c[1] = d2?144:160;
        c[2] = d2?20:4;
        c[3] = d2?220:236;
    }
    
    if(id==wSSparkle || id==wFSparkle)
    {
        c[0] = 0;
        c[1] = 176;
        c[2] = 0;
        c[3] = 256;
    }
    
    if(id==ewFlame)
    {
        c[0] = d2?32:(16-nb1);
        c[1] = d2?128:(144+nb1);
        c[2] = d2?32:(16-nb1);
        c[3] = d2?208:(224+nb1);
    }
    
    if(id==ewFireTrail)
    {
        c[0] = d2?32:(16-nb1);
        c[1] = d2?128:(144+nb1);
        c[2] = d2?32:(16-nb1);
        c[3] = d2?208:(224+nb1);
    }
    
    if(id==ewWind)
    {
        c[0] = d2?32:(16-nb1);
        c[1] = d2?128:(144+nb1);
        c[2] = d2?32:(16-nb1);
        c[3] = d2?208:(224+nb1);
    }

    // a 3.0 scrolling region (upstream's weapon::clip): the edges are the region's (rl..rr,
    // rt..rb in this screen's pixels), and Link's weapons also go once wholly out of the camera's
    // window. Flames, fire trails and wind keep their numbers as region-wide places.
    int rl = 0, rt = 0, rr = 256, rb = 176;
    const bool region = q30_region_on();

    if(region)
    {
        q30_region_bounds(&rl, &rt, &rr, &rb);

        if(x < rl || y < rt || x > rr - 16 || y > rb)
            return true;

        if(id<wEnemyWeapons)
        {
            int vl, vt, vr, vb;
            q30_region_view_bounds(&vl, &vt, &vr, &vb);

            if(x + txsz*16 < vl || y + tysz*16 < vt || x > vr || y > vb)
                return true;
        }

        const bool fixed = id==ewFlame || id==ewFireTrail || id==ewWind;
        c[0] += rt;
        c[1] += fixed ? rt : rb - 176;
        c[2] += rl;
        c[3] += fixed ? rl : rr - 256;
    }
    
    if(x < c[2])
        if(dir==left || dir==l_up || dir==l_down)
            return true;
            
    if(x > c[3])
        if(dir==right || dir==r_up || dir==r_down)
            return true;
            
    if(y < c[0])
        if(dir==up || dir==l_up || dir==r_up)
            return true;
            
    if(y > c[1])
        if(dir==down || dir==l_down || dir==r_down)
            return true;
            
    if(id>wEnemyWeapons)
    {
        if((x<(8-nb2)+rl && dir==left)
                || (y<(8-nb2)+rt && dir==up)
                || (x>(rr-24+nb2) && dir==right)
                || (y>(rb-8+nb2) && dir==down))
            return true;
    }
    
    if(!region && (x<0||y<0||x>240||y>176))
        return true;
        
    return false;
}

bool weapon::blocked()
{
    return blocked(8, 8);
}

bool weapon::blocked(int xOffset, int yOffset)
{
    int wx = x+xOffset;
    int wy = y+yOffset;
    
    if(id == wPhantom || id == wHSHandle || id == wHSChain)  // Sanity check
    {
        return false;
    }
    
    if(get_bit(combo_class_buf[COMBOTYPE(wx,wy)].block_weapon,id)
            || get_bit(combo_class_buf[FFCOMBOTYPE(wx,wy)].block_weapon, id))
    {
        if(parentitem<0 || (combo_class_buf[COMBOTYPE(wx,wy)].block_weapon_lvl >=
                            itemsbuf[parentitem].fam_type))
        {
            return true;
        }
    }
    
    switch(dir)
    {
    case up:
        wy-=8;
        break;
        
    case down:
        wy+=8;
        break;
        
    case left:
        wx-=8;
        break;
        
    case right:
        wx+=8;
        break;
    }
    
    if(get_bit(combo_class_buf[COMBOTYPE(wx,wy)].block_weapon,id)
            || get_bit(combo_class_buf[FFCOMBOTYPE(wx,wy)].block_weapon, id))
    {
        if(parentitem<0 || (combo_class_buf[COMBOTYPE(wx,wy)].block_weapon_lvl >=
                            itemsbuf[parentitem].fam_type))
        {
            return true;
        }
    }
    
    return false;
}

// ---- 2.55/3.0's mirrors and prisms (upstream's do_mirror, _mirror_refl, _prism_dupe) ----

// Without qr_OLD_WEAPON_REFLECTION they turn arrows, fire, rocks, fireballs and script weapons too.
static bool q30_mirrors_turn_all() { return q30_active() && !q30_version_rule(461); }

// What a weapon becomes when it is sent back; the others (script weapons, wind) keep their id.
static int q30_reflected_id(int id)
{
    switch(id)
    {
    case wMagic: case ewMagic: return wRefMagic;
    case wBeam: case ewSword: return wRefBeam;
    case ewRock: return wRefRock;
    case ewFireball: case ewFireball2: return wRefFireball;
    case wArrow: case ewArrow: return Q30W_REFARROW;
    case wFire: case ewFlame: return Q30W_REFFIRE;
    case ewFlame2: return Q30W_REFFIRE2;
    }

    return id;
}

// upstream's _reflect_helper
static void q30_mirror_place(weapon *w, int x, int y, int key, int ffc)
{
    w->id = q30_reflected_id(w->id);
    w->q30_mirrored = true;     // (one of an enemy's joins Link's after Ewpns.animate: q30_move_mirrored_ewpns)
    w->ignoreLink = false;
    w->ignorecombo = key;
    w->q30_ignoreffc = ffc;
    w->x = x;
    w->y = y;
}

// a sideways weapon's tiles follow the upright one's
static void q30_mirror_side_tile(weapon *w)
{
    if(w->dir & 2)
        w->tile += w->frames>1 ? w->frames : 1;
}

// One of a prism's copies, going tdir (0-3); false with no room for it.
static bool q30_prism_copy(weapon *o, int x, int y, int key, int ffc, int tdir)
{
    weapon *w = new weapon(*o);

    if(!Lwpns.add(w))   // (it deletes what it can't add)
        return false;

    q30_weapon_copy_data(o->q30_uid(), w->getUID());
    q30_mirror_place(w, x, y, key, ffc);
    w->dir = tdir;
    q30_weapon_turn(w, true, false);

    if(o->angular && q30_quest_rule(195))   // qr_ANGULAR_REFLECTED_WEAPONS: at a right angle to the weapon's own
    {
        w->angle = o->angle + (PI/2)*tdir;

        while(w->angle > PI) w->angle -= PI*2;
        while(w->angle <= -PI) w->angle += PI*2;

        if(!q30_quest_rule(302))            // qr_ANGULAR_REFLECT_BROKEN: the direction isn't the angle's
        {
            static const int dirs[8] = { right, r_down, down, l_down, left, l_up, up, r_up };
            w->dir = dirs[(int)ceil(w->angle/(PI/4) - 0.5) & 7];
            q30_weapon_turn(w, false, false);
        }
    }

    w->o_tile = w->tile = o->q30_ref_o_tile;
    w->hyofs = w->hxofs = 0;
    w->flip = 0;

    const bool shot = o->id==wBeam || o->id==wRefBeam || o->id==ewSword || o->id==ewMagic || o->id==wMagic || o->id==wRefMagic;

    if(!shot && o->id!=wArrow && o->id!=ewArrow && o->id!=Q30W_REFARROW)
        return true;

    if(w->dir==down)
        w->flip = 2;
    else if(w->dir==left)
        w->flip = 1;

    if(w->dir==left || w->dir==right)
        q30_mirror_side_tile(w);

    if(shot && (w->dir==up || w->dir==down))
    {
        w->hyofs = 2;
        w->hysz = 12;
    }
    else if(shot && (w->dir==left || w->dir==right))
    {
        w->hxofs = 2;
        w->hxsz = 12;
    }

    return true;
}

// The weapon meets the mirror or prism cid; false: a prism took it, or its reflection had no room.
static bool q30_mirror_turn(weapon *o, int cid, int x, int y, int key, int ffc)
{
    const int type = q30_mirror_type(cid);

    if(type==cMAGICPRISM || type==cMAGICPRISM4)
    {
        const bool angled = o->angular && q30_quest_rule(195) && !q30_quest_rule(302);

        for(int tdir=0; tdir<4; tdir++)
        {
            if(type==cMAGICPRISM && (angled ? tdir==2 : o->dir==(tdir^1)))
                continue;

            if(!q30_prism_copy(o, x, y, key, ffc, tdir))
                break;
        }

        o->dead = 0;
        return false;
    }

    weapon *w = o;

    if(o->id==ewMagic && !q30_mirrors_turn_all())   // enemy magic leaves a reflected copy behind
    {
        w = new weapon(*o);
        o->dead = 0;

        if(!Lwpns.add(w))
            return false;

        q30_weapon_copy_data(o->q30_uid(), w->getUID());
        q30_weapon_turn(w, true, false);
    }

    q30_mirror_place(w, x, y, key, ffc);

    const bool beam = w->id==wRefBeam;
    const bool shot = w->id==wRefMagic || w->id==Q30W_REFARROW;
    const bool wind = w->id==wWind;

    switch(type)
    {
    case cMIRROR:
        w->dir ^= 1;

        if(beam || shot)
            w->flip ^= (w->dir&2) ? 1 : 2;

        break;

    case cMIRRORSLASH:
    case cMIRRORBACKSLASH:
        if(type==cMIRRORSLASH)
            w->dir = 3-w->dir;
        else
            w->dir ^= 2;

        q30_weapon_turn(w, true, false);

        if(shot)
        {
            if(type==cMIRRORBACKSLASH)
                w->flip ^= (w->dir&1) ? 2 : 1;
            else if(w->dir==1 || w->dir==2)
                w->flip ^= 3;
        }

        break;

    default:    // Q30C_MIRRORNEW: the combo's attributes say where to
    {
        const int newdir = q30_mirror_newdir(cid, w->dir);

        if(newdir < 0)
        {
            o->dead = 0;
            return true;
        }

        w->dir = newdir;

        if(shot)    // (its own upright, sideways and diagonal tiles)
        {
            const int step = zc_max((int)w->frames, 1);
            w->tile = w->q30_ref_o_tile;
            w->flip = 0;

            switch(o->dir)
            {
            case down: w->flip = 2; break;
            case left: w->flip = 1; w->tile += step; break;
            case right: w->tile += step; break;
            case l_up: w->tile += step*2; break;
            case r_up: w->flip = 1; w->tile += step*2; break;
            case l_down: w->flip = 2; w->tile += step*2; break;
            case r_down: w->flip = 3; w->tile += step*2; break;
            }

            w->o_tile = w->tile;
        }
    }
    }

    if(type!=cMIRROR)
    {
        if((shot && type!=Q30C_MIRRORNEW) || wind)
        {
            w->o_tile = w->tile = w->q30_ref_o_tile;
            q30_mirror_side_tile(w);
        }

        if(beam || (wind && type==cMIRRORSLASH))    // (upstream's wind falls through to the beam's flip there)
        {
            if(w->dir==right) w->flip &= ~1;
            else if(w->dir==left) w->flip |= 1;
            else if(w->dir==up) w->flip &= ~2;
            else if(w->dir==down) w->flip |= 2;

            w->tile = w->q30_ref_o_tile;
            q30_mirror_side_tile(w);
        }
    }

    // (script weapons: by the item's flag 1, the other way round from when they're made, as upstream)
    if(w->id>=wScript1 && w->id<=wScript10 && q30_item_flag(w->parentitem, ITEM_FLAG1))
        w->flip = q30_dir_flip(w->dir);

    return true;
}

// upstream's weapon::do_mirror
static void q30_do_mirror(weapon *w)
{
    if(w->q30_fake)
        return;

    long kinds = 0;             // the weapon as the shield flags name it, for the mirror's attribute 1
    const int id = w->id;
    const bool magic = id==wMagic || id==wRefMagic || id==ewMagic;
    const bool beam = id==wBeam || id==wRefBeam || id==ewSword;

    if(magic)
        kinds = shMAGIC;
    else if(beam)
        kinds = shSWORD;
    else if(id>=wScript1 && id<=wScript10)
        kinds = shSCRIPT | (Q30SH_SCRIPT1 << (id-wScript1));
    else switch(id)
    {
    case wWind: kinds = Q30SH_WIND; break;
    case ewRock: case wRefRock: kinds = shROCK; break;
    case wArrow: case ewArrow: case Q30W_REFARROW: kinds = shARROW; break;
    case ewFireball: case ewFireball2: case wRefFireball: kinds = (w->type&1) ? shFIREBALL2 : shFIREBALL; break;
    case wFire: case ewFlame: case Q30W_REFFIRE: kinds = shFLAME; break;
    case ewFlame2: case Q30W_REFFIRE2: kinds = Q30SH_FLAME2; break;
    default: return;
    }

    // the point of the weapon that has to be on the mirror: 2.53's, or with
    // qr_MIRRORS_USE_WEAPON_CENTER the middle of its hitbox
    const double wx = double(w->x), wy = double(w->y);
    const int fakez = w->q30_fz_px();
    double cx = wx, cy = wy, ox = 8, oy = 8;

    if(q30_quest_rule(196))
    {
        ox = w->hxofs + w->hxsz*0.5;
        oy = w->hyofs + w->hysz*0.5 - fakez;
        cx += ox;
        cy += oy;
    }
    else
    {
        switch(w->dir)
        {
        case up: cx += 7; cy += 8; break;
        case down: cx += 7; break;
        case left: cx += 8; cy += 7; break;
        case right: cy += 7; break;
        default: cx = cy = 0; break;    // (upstream leaves it at 0, 0 for a diagonal)
        }

        cy -= fakez;
    }

    #define Q30_ROUND(v) q30_zfix_int((long)floor((v)*10000 + 0.5))
    const int checkx = Q30_ROUND(cx), checky = Q30_ROUND(cy);
    const int key = q30_mirror_key(checkx, checky);
    const bool prisms = id!=wWind;
    bool ignored = false, turned = false;

    if(w->ignorecombo!=-1 && w->ignorecombo==key)
        ignored = true;
    else
    {
        const int cid = q30_mirror_combo(checkx, checky, kinds, prisms);

        if(cid>=0)
        {
            const bool old = beam && get_bit(quest_rules,qr_OLDMIRRORCOMBOS);
            const int posx = old ? Q30_ROUND(wx) : checkx, posy = old ? Q30_ROUND(wy) : checky;

            if(!q30_mirror_turn(w, cid, Q30_ROUND(q30_cell16(posx) + 8 - ox), Q30_ROUND(q30_cell16(posy) + 8 - oy), key, -1))
                return;

            turned = true;
        }
    }

    if(!turned && q30_quest_rule(477))      // qr_MIRROR_PRISM_FFCS
    {
        const int i = q30_mirror_ffc(checkx, checky, kinds, prisms, w->q30_ignoreffc, &ignored);

        if(i>=0)
        {
            const double fx = tmpscr->ffx[i]/10000.0 + ((tmpscr->ffwidth[i]&63)+1)/2;
            const double fy = tmpscr->ffy[i]/10000.0 + ((tmpscr->ffheight[i]&63)+1)/2;

            if(!q30_mirror_turn(w, tmpscr->ffdata[i], Q30_ROUND(fx - ox), Q30_ROUND(fy - oy), -1, i))
                return;

            turned = true;
        }
    }
    #undef Q30_ROUND

    if(ignored && !turned)
        return;

    if((magic || id==wWind) && w->blocked(0, 0))
        w->dead = 0;
}

void q30_weapon_left_ewpn_script(long uid);     // q30_scripts_engine.h

// Enemy weapons a mirror turned are Link's now. Upstream moves them as they animate; this engine's
// list can't change under its own animate, so zelda.cpp calls this right after it.
void q30_move_mirrored_ewpns()
{
    for(int i=0; i<Ewpns.Count(); )
    {
        weapon *w = (weapon*)Ewpns.spr(i);

        if(!w->q30_mirrored)
        {
            ++i;
            continue;
        }

        q30_weapon_left_ewpn_script(w->getUID());
        Ewpns.remove(w);
        Lwpns.add(w);       // (with no room there it is deleted)
    }
}

// An arrow sent back (upstream's wRefArrow): no range, and of the arrow flags only "any weapon"'s.
static void q30_reflected_arrow(weapon *w)
{
    if(w->dead>0)
        return;

    if(findentrance(w->x,w->y,mfSTRIKE,true) && w->dead<0)
        w->dead = 4;

    if(w->blocked() && w->dead<0)
        w->dead = 4;
}

// Fire a shield or mirror sent back (upstream's wRefFire; wRefFire2 gives no light): it stops and
// lights the room at 32, and at 94 it goes out and burns what any fire does.
static void q30_reflected_fire(weapon *w)
{
    const bool lights = w->id==Q30W_REFFIRE, temp = get_bit(quest_rules,qr_TEMPCANDLELIGHT) != 0;

    if(w->clk==32)
    {
        w->step = 0;

        if(lights)
        {
            w->isLit = true;
            checkLightSources(!temp);
        }
    }

    if(w->clk==94)
    {
        w->dead = 1;

        if(lights && temp && flame_count()==1)
        {
            w->isLit = false;
            checkLightSources();
        }
    }

    if(w->clk==94 || get_bit(quest_rules,qr_INSTABURNFLAGS))
    {
        findentrance(w->x,w->y,mfBCANDLE,true);
        q30_trig_fire(w, w->x, w->y, 1);
    }

    if(w->dead==0 && fire_light_temporary(w->parentitem) && flame_count()==1)   // (killed by a script)
    {
        w->isLit = false;
        checkLightSources();
    }
}

// 2.55/3.0 qr_WEAPONS_EXTRA_DEATH_FRAME (upstream's weapon_dying_frame): a weapon that dies
// stays one more frame, not drawn and touching nothing, then goes (melee weapons go at once).
// 2.55/3.0, the hookshot's flag 2 (upstream's "allow diagonal"): its parts wait a frame, then with two directions held
// they turn that way, once. True for the frame they wait.
bool weapon::q30_aim_hookshot_part(int frame)
{
    int item = parentitem;

    if(item < 0)
        item = current_item_id(itype_hookshot);

    if(item < 0 || !q30_item_flag(item, ITEM_FLAG2))
        return false;

    if(frame == 0)
        return true;

    if(frame != 1 || !(Up() || Down()) || !(Left() || Right()))
        return false;

    const bool upwards = Up(), toleft = Left();
    const int ld = Link.getDir();
    LOADGFX(id == wHookshot ? itemsbuf[item].wpn5 : id == wHSHandle ? itemsbuf[item].wpn6 : itemsbuf[item].wpn7);
    dir = upwards ? (toleft ? l_up : r_up) : (toleft ? l_down : r_down);
    q30_weapon_turn(this, true, false);
    update_weapon_frame(((frames>1)?frames:0),o_tile);

    if(q30_horiz_base())
        o_tile = tile;

    misc2 = 1;

    if(id == wHSChain)
        return false;

    flip = dir - l_up;

    // where it is drawn from there: x and y with Link facing up or down, then left or right (by its own direction)
    static const signed char head[4][4] = { { -2, 7, 5, -5 }, { 0, 7, -3, -8 }, { -2, -5, 5, -2 }, { 1, -8, -3, 2 } };
    static const signed char handle[4][4] = { { 2, 7, 6, -1 }, { -3, 5, -8, 0 }, { 0, -8, 5, -6 }, { 0, -8, -5, -3 } };
    const signed char *o = (id == wHookshot ? head : handle)[dir - l_up];

    if(ld == (upwards ? up : down))
    {
        xofs += o[0];
        yofs += o[1];
    }
    else if(ld == (toleft ? left : right))
    {
        xofs += o[2];
        yofs += o[3];
    }

    return false;
}

static bool q30_aim_hookshot(weapon *w, int frame)
{
    return q30_active() && w->q30_aim_hookshot_part(frame);
}

bool weapon::animate(int index)
{
    q30_stepped = true;

    if(!q30_started)
    {
        q30_started = true;

        if(q30_active() && q30_quest_rule(451) && q30_run_weapon_spawn_script(this))    // qr_WEAPONS_EXTRA_SPAWN_FRAME
            return false;
    }

    if(q30_dying_frame)
    {
        if(dead == 0)
        {
            q30_weapon_fall(this);      // (upstream's falls on in it: what it leaves lies there)
            q30_weapon_death_fx(this);
            return true;
        }

        q30_dying_frame = false;    // (a script brought it back)
    }

    // 2.55/3.0: a weapon being switched with Link (a switch hook or a script's Switch) stays as
    // it is until the switch is over (upstream's switch_hooked in weapon::animate)
    if(q30_switch_hooked(this, -1))
        return false;

    // 2.55/3.0: a weapon falling into a pit or drowning does only that, then goes without its
    // death effects (upstream's fallclk / drownclk in weapon::animate)
    if(q30_active())
        if(const int f = q30_weapon_falling(this))
            return f == 2;

    const bool gone = animate_body(index);

    if(gone && dead == 0 && q30_quest_rule(Q30_QR_WEAPONS_EXTRA_DEATH_FRAME))
    {
        switch(id)
        {
        case wSword: case wHammer: case wWand: case Q30W_BUGNET:
            break;

        default:
            q30_dying_frame = true;
            return false;
        }
    }

    if(gone && q30_active())
        q30_weapon_death_fx(this);

    return gone;
}

bool weapon::animate_body(int)
{
    if(q30_active())
        q30_weapon_burn_frame(this);    // (upstream: WFLAG_UPDATE_IGNITE_SPRITE)

    // do special timing stuff
    bool hooked=false;
    
    // fall down (2.55/3.0: as the move flags say, upstream's weapon::animate)
    if(q30_active())
    {
        q30_weapon_fall(this);
        q30_weapon_pits(this);
    }
    else switch(id)
    {
    case wFire:
    
        // Din's Fire shouldn't fall
        if(parentitem>=0 && itemsbuf[parentitem].family==itype_dinsfire && !(itemsbuf[parentitem].flags & ITEM_FLAG3))
        {
            break;
        }
        
    case wLitBomb:
    case wLitSBomb:
    case wBait:
    case ewFlame:
    case ewFireTrail:
        if(q30_sideview_gravity(tmpscr))
        {
            if(!_walkflag(x,y+16,0))
            {
                y+=fall/100;
                
                if(fall <= (int)zinit.terminalv)
                {
                    fall += zinit.gravity;
                }
            }
            else
            {
                if(fall!=0 && !(step>0 && dir==up))  // Don't fix pos if still moving through solidness
                    y-=(int)y%8; // Fix position
                    
                fall = 0;
            }
            
            if(y>192) dead=0;  // Out of bounds
        }
        else
        {
            z-=fall/100;
            
            if(z<=0)
            {
                z = fall = 0;
            }
            else if(fall <= (int)zinit.terminalv)
            {
                fall += zinit.gravity;
            }
        }
    }
    
    if(id>wEnemyWeapons && id!=ewBrang && id != ewFireball2 && id != ewBomb && id != ewSBomb)
        switch(misc)
        {
        case up:
            y-=.5;
            break;
            
        case down:
            y+=.5;
            break;
            
        case left:
            x-=.5;
            break;
            
        case right:
            x+=.5;
            break;
            
        case 4:
            y-=1;
            break;
            
        case 5:
            y+=1;
            break;
            
        case 6:
            x-=1;
            break;
            
        case 7:
            x+=1;
            break;
            //case l_up:  y-=.354; x-=.354; break;
            //case r_up:  y-=.354; x+=.354; break;
            //case l_down:y+=.354; x-=.354; break;
            //case r_down:y+=.354; x+=.354; break;
        }
        
    switch(id)
    {
        // Link's weapons
    case wSword:
    case wWand:
    case wHammer:
        if(LinkAction()!=attacking && LinkAction()!=ischarging && !LinkCharged())
        {
            dead=0;
        }
        
        break;
        
    case wCByrna:
    {
        if(blocked())
        {
            dead=0;
        }
        
        int speed = parentitem>-1 ? zc_max(itemsbuf[parentitem].misc1,1) : 1;
        int radius = parentitem>-1 ? zc_max(itemsbuf[parentitem].misc2,8) : 8;
        double xdiff = -(zc_sin((double)clk/speed) * radius);
        double ydiff = (zc_cos((double)clk/speed) * radius);
        
        double ddir=zc_atan2(double(ydiff),double(xdiff));
        
        if((ddir<=(((-5)*PI)/8))&&(ddir>(((-7)*PI)/8)))
            dir=r_up;
        else if((ddir<=(((-3)*PI)/8))&&(ddir>(((-5)*PI)/8)))
            dir=right;
        else if((ddir<=(((-1)*PI)/8))&&(ddir>(((-3)*PI)/8)))
            dir=r_down;
        else if((ddir<=(((1)*PI)/8))&&(ddir>(((-1)*PI)/8)))
            dir=down;
        else if((ddir<=(((3)*PI)/8))&&(ddir>(((1)*PI)/8)))
            dir=l_down;
        else if((ddir<=(((5)*PI)/8))&&(ddir>(((3)*PI)/8)))
            dir=left;
        else if((ddir<=(((7)*PI)/8))&&(ddir>(((5)*PI)/8)))
            dir=l_up;
        else
            dir=up;

        q30_weapon_turn(this, true, false);
        x = (fix)((double)LinkX() + xdiff);
        y = (fix)((double)LinkY() + ydiff);
        z = LinkZ();
        fakez = Link.fakez;
        
        if(parentitem>-1 && dead != 1) //Perhaps don't play the sound if the weapon is dead?
            sfx(itemsbuf[parentitem].usesound,pan(int(x)),true,false);
    }
    break;
    
    case wBeam:
    case wRefBeam:
        for(int i2=0; i2<=zc_min(type-1,3) && dead!=23; i2++)
        {
            if(findentrance(x,y,mfSWORDBEAM+i2,true)) dead=23;
        }
        
        if(blocked())
        {
            dead=23;
        }
        
    case ewSword:
        if(blocked())
        {
            dead=0;
        }
        
        // 2.55/3.0: Link's sword beams reflect by their sword's flag 9 (enemy ones by the rule)
        if((q30_active() && id!=ewSword && parentitem>-1) ? q30_item_flag(parentitem, Q30_ITEM_FLAG9) : get_bit(quest_rules,qr_SWORDMIRROR))
        {
            if(q30_active())
            {
                q30_do_mirror(this);
                break;
            }

            int checkx=0, checky=0;
            
            switch(dir)
            {
            case up:
                checkx=x+7;
                checky=y+8;
                break;
                
            case down:
                checkx=x+7;
                checky=y;
                break;
                
            case left:
                checkx=x+8;
                checky=y+7;
                break;
                
            case right:
                checkx=x;
                checky=y+7;
                break;
            }
            
            if(ignorecombo==q30_mirror_key(checkx, checky))
                break;

			int posx, posy;
			if(get_bit(quest_rules,qr_OLDMIRRORCOMBOS))
			{
				posx=x;
				posy=y;
			}
			else
			{
				posx=checkx;
				posy=checky;
			}
			
            if(hitcombo(checkx,checky,cMIRROR))
            {
                id = wRefBeam;
                dir ^= 1;
                
                if(dir&2)
                    flip ^= 1;
                else
                    flip ^= 2;
                    
                ignoreLink=false;
                ignorecombo=q30_mirror_key(checkx, checky);
                y=q30_cell16(posy);
                x=q30_cell16(posx);
            }
            
            if(hitcombo(checkx,checky,cMIRRORSLASH))
            {
                id = wRefBeam;
                dir = 3-dir;
                {
                    if(dir==right)
                        flip &= ~1; // not horiz
                    else if(dir==left)
                        flip |= 1;  // horiz
                    else if(dir==up)
                        flip &= ~2; // not vert
                    else if(dir==down)
                        flip |= 2;  // vert
                }
                tile=o_tile;
                
                if(dir&2)
                {
                    if(frames>1)
                    {
                        tile+=frames;
                    }
                    else
                    {
                        ++tile;
                    }
                }
                
                ignoreLink=false;
                ignorecombo=q30_mirror_key(checkx, checky);
                y=q30_cell16(posy);
                x=q30_cell16(posx);
            }
            
            if(hitcombo(checkx,checky,cMIRRORBACKSLASH))
            {
                id = wRefBeam;
                dir ^= 2;
                {
                    if(dir==right)
                        flip &= ~1; // not horiz
                    else if(dir==left)
                        flip |= 1;  // horiz
                    else if(dir==up)
                        flip &= ~2; // not vert
                    else if(dir==down)
                        flip |= 2;  // vert
                }
                tile=o_tile;
                
                if(dir&2)
                {
                    if(frames>1)
                    {
                        tile+=frames;
                    }
                    else
                    {
                        ++tile;
                    }
                }
                
                ignoreLink=false;
                ignorecombo=q30_mirror_key(checkx, checky);
                y=q30_cell16(posy);
                x=q30_cell16(posx);
            }
            
            if(hitcombo(checkx,checky,cMAGICPRISM))
            {
                int newx, newy;
                newy=q30_cell16(posy);
                newx=q30_cell16(posx);
                
                for(int tdir=0; tdir<4; tdir++)
                {
                    if(dir!=(tdir^1))
                    {
                        weapon *w=new weapon(*this);
                        w->dir=tdir;
                        w->x=newx;
                        w->y=newy;
                        w->z=z;
                        w->id=wRefBeam;
                        w->parentid=parentid;
                        w->parentitem=parentitem;
                        w->ignorecombo=q30_mirror_key(checkx, checky);
                        w->hyofs = w->hxofs = 0;
                        //also set up the magic's correct animation -DD
                        w->flip=0;
                        
                        switch(w->dir)
                        {
                        case down:
                            w->flip=2;
                            
                        case up:
                            w->tile = w->o_tile;
                            w->hyofs=2;
                            w->hysz=12;
                            break;
                            
                        case left:
                            w->flip=1;
                            
                        case right:
                            w->tile=w->o_tile+((w->frames>1)?w->frames:1);
                            w->hxofs=2;
                            w->hxsz=12;
                            break;
                        }
                        
                        Lwpns.add(w);
                    }
                }
                
                dead=0;
            }
            
            if(hitcombo(checkx,checky,cMAGICPRISM4))
            {
                int newx, newy;
                newy=q30_cell16(posy);
                newx=q30_cell16(posx);
                
                for(int tdir=0; tdir<4; tdir++)
                {
                    weapon *w=new weapon(*this);
                    w->dir=tdir;
                    w->x=newx;
                    w->y=newy;
                    w->z=z;
                    w->id=wRefBeam;
                    w->parentid=parentid;
                    w->parentitem=parentitem;
                    w->hyofs = w->hxofs = 0;
                    w->ignorecombo=q30_mirror_key(checkx, checky);
                    //also set up the magic's correct animation -DD
                    w->flip=0;
                    
                    switch(w->dir)
                    {
                    case down:
                        w->flip=2;
                        
                    case up:
                        w->tile = w->o_tile;
                        w->hyofs=2;
                        w->hysz=12;
                        break;
                        
                    case left:
                        w->flip=1;
                        
                    case right:
                        w->tile=w->o_tile+((w->frames>1)?w->frames:1);
                        w->hxofs=2;
                        w->hxsz=12;
                        break;
                    }
                    
                    Lwpns.add(w);
                }
                
                dead=0;
            }
        }
        
        break;
        
    case wWhistle:
        if(clk)
        {
            dead=1;
        }
        
        break;
        
    case wWind:
    {
        if(blocked())
        {
            dead=1;
        }
        
        int wrx;
        
        if(get_bit(quest_rules,qr_NOARRIVALPOINT))
            wrx=tmpscr->warpreturnx[0];
        else wrx=tmpscr->warparrivalx;
        
        int wry;
        
        if(get_bit(quest_rules,qr_NOARRIVALPOINT))
            wry=tmpscr->warpreturny[0];
        else wry=tmpscr->warparrivaly;
        
        int vl, vt, vr, vb;     // (a 3.0 scrolling region: the camera's edges; the screen's elsewhere)
        q30_region_view_bounds(&vl, &vt, &vr, &vb);

        if((q30_active() ? q30_wind_ends : type==1) && dead==-1 && x==(int)wrx && y==(int)wry)
        {
            if(q30_active())
                stop_sfx(WAV_ZN1WHIRLWIND);

            dead=2;
        }
        else if(LinkAction() !=inwind && ((dir==right && x>=vr-16) || (dir==down && y>=vb-16) || (dir==left && x<=vl) || (dir==up && y<=vt)))
        {
            stop_sfx(WAV_ZN1WHIRLWIND);
            dead=1;
        }
        else if(get_bit(quest_rules,qr_MORESOUNDS) && !(q30_active() && dead>=1))
            sfx(WAV_ZN1WHIRLWIND,pan(int(x)),true,false);
            
        // 2.55/3.0: by the whistle's flag 3 (the rule for wind with no item behind it)
        if((q30_active() && parentitem>-1) ? q30_item_flag(parentitem, ITEM_FLAG3) : get_bit(quest_rules,qr_WHIRLWINDMIRROR))
            goto mirrors;
            
        break;
    }
    
    // 2.55/3.0: what a shield or mirror sent back, and the weapons only new mirrors turn
    case Q30W_REFARROW:
        if(q30_active())
        {
            if(q30_mirrors_turn_all())
                q30_do_mirror(this);

            q30_reflected_arrow(this);
        }

        break;

    case Q30W_REFFIRE:
    case Q30W_REFFIRE2:
        if(q30_active())
        {
            if(q30_mirrors_turn_all())
                q30_do_mirror(this);

            if(blocked())
                dead=1;

            q30_reflected_fire(this);
        }

        break;

    case wScript1: case wScript2: case wScript3: case wScript4: case wScript5:
    case wScript6: case wScript7: case wScript8: case wScript9: case wScript10:
    case ewRock:
    case wRefRock:
    case ewArrow:
    case ewFlame2:
        if(q30_mirrors_turn_all())
            q30_do_mirror(this);

        break;

    case wFire:
    {
        if(q30_mirrors_turn_all())
            q30_do_mirror(this);

        if(blocked())
        {
            dead=1;
        }

        if(id!=wFire)   // (a mirror just turned it)
        {
            q30_reflected_fire(this);
            break;
        }
        
        if(parentitem<0 || (parentitem>-1 && itemsbuf[parentitem].family!=itype_book))
        {
            if(clk==32)
            {
                step=0;
                
                if(parentitem<0 || !(itemsbuf[parentitem].flags & ITEM_FLAG2))
                {
                    isLit = true;
                    checkLightSources(q30_active() && !fire_light_temporary(parentitem));
                }
            }

            if(clk==94)
            {
                dead=1;

                if((parentitem<0 || !(itemsbuf[parentitem].flags & ITEM_FLAG2)) &&
                   fire_light_temporary(parentitem) &&
                   flame_count()==1)
                {
                    isLit = false;
                    checkLightSources();
                }
            }
            
            if(clk==94 || get_bit(quest_rules,qr_INSTABURNFLAGS))
            {
                findentrance(x,y,mfBCANDLE,true);

                if(type>0)
                {
                    findentrance(x,y,mfRCANDLE,true);
                }

                if(type>2)
                {
                    findentrance(x,y,mfDINSFIRE,true);
                }

                q30_trig_fire(this, x, y, 1 | (type>0 ? 2 : 0) | (type>2 ? 8 : 0));
            }
}                                                     //wand fire
        else
        {
            if(clk==1)
            {
                isLit = true;
                checkLightSources(q30_active() && !fire_light_temporary(parentitem));
            }

            if(clk==80)
            {
                dead=1;
                findentrance(x,y,mfBCANDLE,true);
                findentrance(x,y,mfRCANDLE,true);
                findentrance(x,y,mfWANDFIRE,true);
                q30_trig_fire(this, x, y, 1 | 2 | 4);

                if(fire_light_temporary(parentitem) && flame_count()==1)
                {
                    isLit=false;
                    checkLightSources();
                }
            }
        }

        // Killed by script?
        if(dead==0 && fire_light_temporary(parentitem) && flame_count()==1)
        {
            isLit=false;
            checkLightSources();
        }
        
        break;
    }
    
    case wLitBomb:
    case wBomb:
    case ewLitBomb:
    case ewBomb:
    case ewLitSBomb:
    case ewSBomb:
    case wLitSBomb:
    case wSBomb:
    {
        if(!misc)
        {
            break;
        }
        
        // Naaah.
        /*if (blocked())
        {
          dead=1;
        }*/
        // 2.55/3.0: a moving bomb goes off as well, and stops, unless qr_BROKEN_MOVING_BOMBS (upstream's canboom)
        const bool q30_boom = q30_active() && !q30_quest_rule(410);

        if(clk==(misc-2) && (step==0 || q30_boom))
        {
            const bool q30_lw = id < wEnemyWeapons;
            id = (id>wEnemyWeapons ? (id==ewLitSBomb||id==ewSBomb ? ewSBomb : ewBomb)
                      : parentitem>-1 ? ((itemsbuf[parentitem].family==itype_sbomb) ? wSBomb:wBomb)
                      : (id==wLitSBomb||id==wSBomb ? wSBomb : wBomb));
            hxofs=2000;

            // 2.55/3.0: the blast has no timeout; an lweapon's can't be lifted and leaves what a
            // script set it to as it dies (upstream's rundeath: weapon::do_death_fx this frame)
            if(q30_active())
            {
                step = 0;
                q30_weapon_timeout_clear(this);
                q30_weapon_blast_flags(this, 1);

                if(q30_lw)
                {
                    q30_weapon_clear_lift(this);

                    if(q30_quest_rule(454))     // qr_BOMB_BOOMS_CLEAR_SCRIPTS
                        q30_weapon_clear_script(this);

                    q30_weapon_death_fx(this);
                }
            }
        }
        
        if(clk==(misc-1) && (step==0 || q30_boom))
    {
            if(q30_active())
            {
                step = 0;
                q30_weapon_blast_flags(this, 2);

                if(id < wEnemyWeapons)
                    q30_weapon_clear_lift(this);
            }

            sfx((id>=wEnemyWeapons || parentitem<0) ? q30_weapon_special_sfx(this, WAV_BOMB) :
                itemsbuf[parentitem].usesound,pan(int(x)));
                
            if(id==wSBomb || id==wLitSBomb || id==ewSBomb || id==ewLitSBomb)
            {
                hxofs=hyofs=-16;
                hxsz=hysz=48;
            }
            else
            {
                hxofs=hyofs=-8;
                hxsz=hysz=32;
            }
            
            hzsz=16;
        }
        
        int boomend = (misc+(((id == wBomb || id == wSBomb || id == wLitBomb || id == wLitSBomb) &&
                              (parentitem>-1 && itemsbuf[parentitem].flags & ITEM_FLAG1)) ? 35 : 31));
                              
        if(clk==boomend && (step==0 || q30_boom))
        {
            hxofs=2000;

            if(q30_active())
            {
                step = 0;
                q30_weapon_blast_flags(this, 2);

                if(id < wEnemyWeapons)
                    q30_weapon_clear_lift(this);
            }
        }
        
        if(id<wEnemyWeapons)
        {
            if(clk==(misc-1) && !q30_version_rule(411))     // 2.55/3.0: the flags of every combo the blast covers
            {
                const bool sbomb = id==wSBomb || id==wLitSBomb;
                std::set<std::pair<int, int> > cells;
                q30_blast_combos(this, cells);

                for(std::set<std::pair<int, int> >::iterator it = cells.begin(); it != cells.end(); ++it)
                {
                    findentrance(it->second, it->first, mfBOMB, true);

                    if(sbomb)
                        findentrance(it->second, it->first, mfSBOMB, true);

                    findentrance(it->second, it->first, mfSTRIKE, true);
                }
            }
            else if(clk==(misc-1))
            {
                int f1 = (id==wSBomb || id==wLitSBomb) ? 16 : 0; // Large SBomb triggerbox
                
                for(int tx=-f1; tx<=f1; tx+=8)  // -16,-8,0,8,16
                {
                    int f2 = 0;
                    
                    if(tx==-8 || tx==8)
                        f2 = f1;
                        
                    for(int ty=-f2; ty<=f2; ty+=32)
                    {
                        findentrance(x+tx,y+ty+(q30_sideview_gravity(tmpscr)?2:-3),mfBOMB,true);
                        
                        if(id==wSBomb || id==wLitSBomb)
                        {
                            findentrance(x+tx,y+ty+(q30_sideview_gravity(tmpscr)?2:-3),mfSBOMB,true);
                        }
                        
                        findentrance(x+tx,y+ty+(q30_sideview_gravity(tmpscr)?2:-3),mfSTRIKE,true);
                    }
                }
            }
            
            if(!get_bit(quest_rules,qr_NOBOMBPALFLASH) && !epilepsyFlashReduction)
            {
                if(!usebombpal)
                {
                    if(clk==misc || clk==misc+5)
                    {
                    
                        usebombpal=true;
                        memcpy(tempbombpal, RAMpal, PAL_SIZE*sizeof(RGB));
                        
                        //grayscale entire screen
                        if(get_bit(quest_rules,qr_FADE))
                        {
                            for(int i=CSET(0); i < CSET(15); i++)
                            {
                                int g = zc_min((RAMpal[i].r*42 + RAMpal[i].g*75 + RAMpal[i].b*14) >> 7, 63);
                                g = (g >> 1) + 32;
                                RAMpal[i] = _RGB(g,g,g);
                            }
                            
                        }
                        else
                        {
                            // this is awkward. NES Z1 converts colors based on the global
                            // NES palette. Something like RAMpal[i] = NESpal( reverse_NESpal(RAMpal[i]) & 0x30 );
                            for(int i=CSET(0); i < CSET(15); i++)
                            {
                                RAMpal[i] = NESpal(reverse_NESpal(RAMpal[i]) & 0x30);
                            }
                        }
                        
                        refreshpal = true;
                    }
                }
                
                if((clk==misc+4 || clk==misc+9) && usebombpal)
                {
                    // undo grayscale
                    usebombpal=false;
                    memcpy(RAMpal, tempbombpal, PAL_SIZE*sizeof(RGB));
                    refreshpal = true;
                }
            }
            
            if(clk==misc+30)
            {
                bombdoor(x,y);
            }
        }
        
        if(clk==misc+34)
        {
            if(step==0)
            {
                dead=1;
            }
        }
        
        break;
    }
    
    case wArrow:
    {
        if(q30_mirrors_turn_all())
        {
            q30_do_mirror(this);

            if(dead==0)
                break;

            if(id!=wArrow)
            {
                q30_reflected_arrow(this);
                break;
            }
        }

        if(dead>0 && !q30_quest_rule(274))  // (2.55/3.0, qr_ARROWCLIP: a stopping arrow still sets things off)
        {
            break;
        }
        
        if(misc>0 && clk > misc)
        {
            dead=4;
        }
        
        if(findentrance(x,y,mfSTRIKE,true))
        {
            dead=4;
        }
        
        if(findentrance(x,y,mfARROW,true))
        {
            dead=4;
        }
        
        if(current_item(itype_arrow)>1)
        {
            if(findentrance(x,y,mfSARROW,true))
            {
                dead=4;
            }
        }
        
        if(current_item(itype_arrow)>=3)
        {
            if(findentrance(x,y,mfGARROW,true))
            {
                dead=4;
            }
        }
        
        if(blocked())
        {
            dead=4;
        }
        
        break;
    }
    
    case wSSparkle:
        if(blocked())  //no spakle area?
        {
            dead=1;
        }
        
        if(clk>=frames*o_speed-1) //(((wpnsbuf[wSSPARKLE].frames) * (wpnsbuf[wSSPARKLE].speed))-1))
        {
            dead=1;
        }
        
        break;
        
    case wFSparkle:
        if(blocked())  //no sparkle area?
        {
            dead=1;
        }
        
        if(clk>=frames*o_speed-1) //(((wpnsbuf[wFSPARKLE].frames) * (wpnsbuf[wFSPARKLE].speed))-1))
        {
            dead=1;
        }
        
        break;
        
    case wBait:
        if(blocked())  //no bait area?
        {
            dead=23;
        }
        
        if(parentitem>-1 && clk>=itemsbuf[parentitem].misc1)
        {
            dead=1;
        }
        
        break;
        
    case wBrang:
    {
        if(dead==0)  // Set by ZScript
        {
            stop_sfx(q30_item_data(parentitem>-1 ? parentitem : current_item_id(itype_brang)).usesound);
            break;
        }
        
        else if(dead==1) // Set by ZScript
        {
            onhit(false);
        }
        
        int deadval=(q30_item_data(parentitem>-1 ? parentitem : current_item_id(itype_brang)).flags & ITEM_FLAG3)?-2:1;
        
        /* This causes brang weapons with a level > 3 to hit OTHER flags. 
	// e.g., a brang with a level of 5 would trigger mfBRANG through mfGARROW! -Z
        for(int i=0; i<current_item(itype_brang); i++)
        {
            if(findentrance(x,y,mfBRANG+i,true)) dead=deadval;
        }
	*/
	
	int branglevel = q30_item_data(parentitem>-1 ? parentitem : current_item_id(itype_brang)).fam_type;
	
	switch ( branglevel )
	{
		case 0:
		case 1:
		{
			if(findentrance(x,y,mfBRANG,true)) dead=deadval; break;
		}
		case 2: 
		{
			if(findentrance(x,y,mfBRANG,true)) dead=deadval;
			if(findentrance(x,y,mfMBRANG,true)) dead=deadval;
			break;
		}
		case 3:
		{
			goto brang_level_3_or_higher;
		}
		default: //level higher than 3
		{
			goto brang_level_3_or_higher;
		}
		brang_level_3_or_higher: 
		{
			if(findentrance(x,y,mfBRANG,true)) dead=deadval;
			if(findentrance(x,y,mfMBRANG,true)) dead=deadval;
			if(findentrance(x,y,mfFBRANG,true)) dead=deadval;
			break;
		}
	}
	
        if(findentrance(x,y,mfSTRIKE,true)) dead=deadval;
        
        if(blocked())
        {
            dead=deadval;
            onhit(false);
        }
        
        ++clk2;
        int range = q30_item_data(parentitem>-1 ? parentitem : current_item_id(itype_brang)).misc1;
        
        if(range && clk2>=range)
        {
            if(deadval==1)
            {
                misc=1;
            }
            else
            {
                dead=deadval;
            }
        }
        
        if(range && clk2>range-18 && clk2<range+16)
        {
            step=1;
        }
        else if(misc)
        {
            step=2;
        }
        else
        {
            step=3;
        }
        
        if(clk==0)                                            // delay a frame
        {
            ++clk;
            sfx(q30_item_data(parentitem>-1 ? parentitem : current_item_id(itype_brang)).usesound,pan(int(x)),true);
            return false;
        }
        
        if(clk==1)                                            // then check directional input
        {
            if(Up())
            {
                dir=up;
                
                if(Left())  dir=l_up;
                
                if(Right()) dir=r_up;
            }
            else if(Down())
            {
                dir=down;
                
                if(Left())  dir=l_down;
                
                if(Right()) dir=r_down;
            }
            else if(Left())
            {
                dir=left;
            }
            else if(Right())
            {
                dir=right;
            }

            q30_weapon_turn(this, true, false);
        }
        
        if(dead==1)
        {
            dead=-1;
            misc=1;
        }
        
        if(dead==-2)
        {
            misc=1;
        }
        
        if(misc==1)                                           // returning
        {
            if((abs(LinkY()-y)<7 && abs(LinkX()-x)<7)||dead==-2)
            {
                if(dead!=-2)
                {
                    CatchBrang();
                }
                
                if(Lwpns.idCount(wBrang)<=1 && (!get_bit(quest_rules, qr_MORESOUNDS) || !Ewpns.idCount(ewBrang)))
                    stop_sfx(q30_item_data(parentitem>-1 ? parentitem : current_item_id(itype_brang)).usesound);
                    
                /*if (dummy_bool[0])
                {
                    add_grenade(x,y,z,0,-1); //TODO: Super bombs as well?
                    dummy_bool[0]=false;
                }*/
                if(dragging!=-1)
                {
                    getdraggeditem(dragging);
                }
                
                return true;
            }
            
            seekLink();
        }
        
        sfx(q30_item_data(parentitem>-1 ? parentitem : current_item_id(itype_brang)).usesound,pan(int(x)),true,false);
        
        break;
    }
    
    case wHookshot:
    {
        if(dead==0)  // Set by ZScript
        {
            hookshot_used = false;
            
            for(int i=0; i<chainlinks.Count(); i++)
            {
                chainlinks.del(chainlinks.idFirst(wHSChain));
            }
        }
        
        if(q30_aim_hookshot(this, clk))
        {
            ++clk;
            return false;
        }

        // Hookshot grab and retract code
        if(misc==0)
        {
            const int q30_sw = q30_switchhook_frame(this);

            if(q30_sw == 1)
            {
                dead=0;
                break;
            }

            if(q30_sw == 2)     // 2.55+: held where it is while a switch hook switch runs
                break;

int maxlength=parentitem>-1 ? 16*itemsbuf[parentitem].misc1 : 0;
            
            if((abs(LinkX()-x)>maxlength)||(abs(LinkY()-y)>maxlength))
            {
                dead=1;
            }
            
            if(findentrance(x,y,mfSTRIKE,true)) dead=1;
            
            if(findentrance(x,y,mfHOOKSHOT,true)) dead=1;
            
            const int q30_dead = dead;

            if(dir==up)
            {
                if((combobuf[MAPCOMBO(x+2,y+7)].type==cHSGRAB))
                {
                    hooked=true;
                }
                
                if(get_bit(quest_rules, qr_HOOKSHOTLAYERFIX))
                    hooked = hooked || (combobuf[MAPCOMBO2(0,x+2,y+7)].type==cHSGRAB) || (combobuf[MAPCOMBO2(1,x+2,y+7)].type==cHSGRAB);
                    
                if(q30_quest_rule(Q30_QR_HOOKSHOTALLLAYER))
                    for(int q30l=2; q30l<6 && !hooked; ++q30l)
                        hooked = combobuf[MAPCOMBO2(q30l,x+2,y+7)].type==cHSGRAB;

                if(!hooked && _walkflag(x+2,y+7,1) && !ishookshottable((int)x+2,(int)y+7))
                {
                    dead=1;
                }
            }
            
            if(dir==down)
            {
                if((combobuf[MAPCOMBO(x+12,y+12)].type==cHSGRAB))
                {
                    hooked=true;
                }
                
                if(get_bit(quest_rules, qr_HOOKSHOTLAYERFIX))
                    hooked = hooked || (combobuf[MAPCOMBO2(0,x+12,y+12)].type==cHSGRAB) || (combobuf[MAPCOMBO2(1,x+12,y+12)].type==cHSGRAB);
                    
                if(q30_quest_rule(Q30_QR_HOOKSHOTALLLAYER))
                    for(int q30l=2; q30l<6 && !hooked; ++q30l)
                        hooked = combobuf[MAPCOMBO2(q30l,x+12,y+12)].type==cHSGRAB;

                if(!hooked && _walkflag(x+12,y+12,1) && !ishookshottable((int)x+12,(int)y+12))
                {
                    dead=1;
                }
            }
            
            if(dir==left)
            {
                if(get_bit(quest_rules, qr_OLDHOOKSHOTGRAB))
                {
                    if(combobuf[MAPCOMBO(x+6,y+7)].type==cHSGRAB)
                    {
                        hooked=true;
                    }
                }
                else if(combobuf[MAPCOMBO(x+6,y+13)].type==cHSGRAB)
                {
                    hooked=true;
                }
                
                if(get_bit(quest_rules, qr_HOOKSHOTLAYERFIX))
                    hooked = hooked || (combobuf[MAPCOMBO2(0,x+6,y+13)].type==cHSGRAB) || (combobuf[MAPCOMBO2(1,x+6,y+13)].type==cHSGRAB);
                    
                if(q30_quest_rule(Q30_QR_HOOKSHOTALLLAYER))
                    for(int q30l=2; q30l<6 && !hooked; ++q30l)
                        hooked = combobuf[MAPCOMBO2(q30l,x+6,y+13)].type==cHSGRAB;

                if(!hooked && _walkflag(x+6,y+13,1) && !ishookshottable((int)x+6,(int)y+13))
                {
                    dead=1;
                }
            }
            
            if(dir==right)
            {
                if(get_bit(quest_rules, qr_OLDHOOKSHOTGRAB))
                {
                    if(combobuf[MAPCOMBO(x+9,y+7)].type==cHSGRAB)
                    {
                        hooked=true;
                    }
                }
                else if((combobuf[MAPCOMBO(x+9,y+13)].type==cHSGRAB))
                {
                    hooked=true;
                }
                
                if(get_bit(quest_rules, qr_HOOKSHOTLAYERFIX))
                    hooked = hooked || (combobuf[MAPCOMBO2(0,x+9,y+13)].type==cHSGRAB) || (combobuf[MAPCOMBO2(1,x+9,y+13)].type==cHSGRAB);
                    
                if(q30_quest_rule(Q30_QR_HOOKSHOTALLLAYER))
                    for(int q30l=2; q30l<6 && !hooked; ++q30l)
                        hooked = combobuf[MAPCOMBO2(q30l,x+9,y+13)].type==cHSGRAB;

                if(!hooked && _walkflag(x+9,y+13,1) && !ishookshottable((int)x+9,(int)y+13))
                {
                    dead=1;
                }
            }

            // 2.55/3.0, flying diagonally: what is beside it, then what is above or below it
            if(q30_diagonal(dir))
            {
                const bool old = get_bit(quest_rules, qr_OLDHOOKSHOTGRAB) && !q30_weapon_is_switchhook(this);
                const bool toleft = dir == l_up || dir == l_down, upwards = dir == l_up || dir == r_up;
                const int hx[2] = { (int)x + (toleft ? 6 : 9), (int)x + (upwards ? 2 : 12) };
                const int hy[2] = { (int)y + (old ? 7 : 13), (int)y + (upwards ? 7 : 12) }, wy = (int)y + 13;
                bool wall = false;
                q30_hookshot_let_go();

                for(int n = 0; n < 2 && !hooked; ++n)
                {
                    if(!q30_weapon_is_switchhook(this))     // (it has its own: q30_switchhook_frame, above)
                        hooked = q30_hookshot_grabs(hx[n], hy[n]);

                    if(_walkflag(hx[n], wy, 1) && !ishookshottable(hx[n], wy))
                        wall = true;
                }

                if(wall && !hooked)
                    dead = 1;
            }

            // 2.55/3.0: the other things it holds on to, at the same place
            if(q30_active() && dir>=up && dir<=right)
            {
                const int side = get_bit(quest_rules, qr_OLDHOOKSHOTGRAB) ? 7 : 13;
                const int hx = (int)x + (dir==up ? 2 : dir==down ? 12 : dir==left ? 6 : 9);
                const int hy = (int)y + (dir==up ? 7 : dir==down ? 12 : side);
                q30_hookshot_let_go();

                if(q30_weapon_is_switchhook(this))      // (it has its own: q30_switchhook_frame, above)
                {
                    if(hooked && _walkflag(hx,hy,1) && !ishookshottable(hx,hy))
                        dead = 1;

                    hooked = false;
                }
                else if(q30_hookshot_grabs(hx, hy) && !hooked)
                {
                    hooked = true;
                    dead = q30_dead;
                }
            }
        }
        
        if(hooked==true)
        {
            misc=1;
            pull_link=true;
            step=0;
        }
        
        ++clk2;
        
        if(clk==0)                                            // delay a frame
        {
            ++clk;
            
            if(parentitem>-1)
            {
                sfx(itemsbuf[parentitem].usesound,pan(int(x)),true);
            }
            
            return false;
        }
        
        if(dead==1)
        {
            dead=-1;
            
            if(step > 0)
                step = -step;
                
            misc=1;
        }
        
        if(misc==1)                                           // returning
        {
            if((dir<left && abs(LinkY()-y)<9) || (dir >= left && abs(LinkX()-x)<9))
            {
                hookshot_used=false;
                
                if(pull_link)
                {
                    hs_fix=true;
                }
                
                pull_link=false;
                chainlinks.clear();
                CatchBrang();
                
                if(parentitem>-1)
                {
                    stop_sfx(itemsbuf[parentitem].usesound);
                }
                
                if(dragging!=-1)
                {
                    getdraggeditem(dragging);
                }
                
                return true;
            }
        }
        
        if(parentitem>-1)
        {
            sfx(itemsbuf[parentitem].usesound,pan(int(x)),true,false);
        }
        
        if(blocked())
        {
            //not on the return!! -DD
            if(dead != -1)
                dead=1;
        }
    }
    break;
    
    case wHSChain:      // (2.55/3.0: a link of a diagonal chain; else it only waits)
        if(q30_aim_hookshot(this, clk))
        {
            ++clk;
            return false;
        }

        break;

    case wHSHandle:
        if(hookshot_used==false)
        {
            dead=0;
        }

        if(q30_aim_hookshot(this, clk))
        {
            ++clk;
            return false;
        }
        
        if(blocked())  //no hookshot handle area?
        {
            hookshot_used=false;
            dead=0;
        }
        
        break;
        
    case wPhantom:
        switch(type)
        {
        case pDINSFIREROCKET:
            if(y <= -200)
                dead = 1;
                
            break;
            
        case pDINSFIREROCKETRETURN:                                             //Din's Fire Rocket return
            if(y>=casty)
            {
                dead=1;
                castnext=true;
            }
            
            break;
            
        case pDINSFIREROCKETTRAIL:                                             //Din's Fire Rocket trail
            if(clk>=(((wpnsbuf[wDINSFIRES1A].frames) * (wpnsbuf[wDINSFIRES1A].speed))-1))
            {
                dead=0;
            }
            
            break;
            
        case pDINSFIREROCKETTRAILRETURN:                                             //Din's Fire Rocket return trail
            if(clk>=(((wpnsbuf[wDINSFIRES1B].frames) * (wpnsbuf[wDINSFIRES1B].speed))-1))
            {
                dead=0;
            }
            
            break;
            
        case pNAYRUSLOVEROCKETRETURN1:                                             //Nayru's Love Rocket return
            if(x>=castx)
            {
                dead=1;
                castnext=true;
            }
            
            break;
            
        case pNAYRUSLOVEROCKETTRAIL1:                                             //Nayru's Love Rocket trail
            if(clk>=(((wpnsbuf[wNAYRUSLOVES1A].frames) * (wpnsbuf[wNAYRUSLOVES1A].speed))-1))
            {
                dead=0;
            }
            
            break;
            
        case pNAYRUSLOVEROCKETTRAILRETURN1:                                             //Nayru's Love Rocket return trail
            if(clk>=(((wpnsbuf[wNAYRUSLOVES1B].frames) * (wpnsbuf[wNAYRUSLOVES1B].speed))-1))
            {
                dead=0;
            }
            
            break;
            
        case pNAYRUSLOVEROCKETRETURN2:                                             //Nayru's Love Rocket return
            if(x<=castx)
            {
                dead=0;
                castnext=true;
            }
            
            break;
            
        case pNAYRUSLOVEROCKETTRAIL2:                                             //Nayru's Love Rocket trail
            if(clk>=(((wpnsbuf[wNAYRUSLOVES2A].frames) * (wpnsbuf[wNAYRUSLOVES2A].speed))-1))
            {
                dead=0;
            }
            
            break;
            
        case pNAYRUSLOVEROCKETTRAILRETURN2:                                             //Nayru's Love Rocket return trail
            if(clk>=(((wpnsbuf[wNAYRUSLOVES2B].frames) * (wpnsbuf[wNAYRUSLOVES2B].speed))-1))
            {
                dead=0;
            }
            
            break;
            
        }
        
        if(blocked()) //not really sure this is needed
        {
            dead=1;
        }
        
        break;
        
    case wRefMagic:
    case wMagic:
    case ewMagic:
    {
        if((id==wMagic)&&(findentrance(x,y,mfWANDMAGIC,true))) dead=0;
        
        if((id==wRefMagic)&&(findentrance(x,y,mfREFMAGIC,true))) dead=0;
        
        if((id!=ewMagic)&&(findentrance(x,y,mfSTRIKE,true))) dead=0;
        
        if ( get_bit(quest_rules,qr_BROKENBOOKCOST) )
		{
			if((id==wMagic && current_item(itype_book) &&
				q30_item_data(parentitem>-1 ? parentitem : current_item_id(itype_book)).flags&ITEM_FLAG1) && get_bit(quest_rules,qr_INSTABURNFLAGS))
			{
				findentrance(x,y,mfBCANDLE,true);
				findentrance(x,y,mfRCANDLE,true);
				findentrance(x,y,mfWANDFIRE,true);
			}
		}
		else
		{
			 if((id==wMagic && linkedItem && q30_item_data(linkedItem).family == itype_book &&
					q30_item_data(linkedItem).flags&ITEM_FLAG1) && get_bit(quest_rules,qr_INSTABURNFLAGS))
			{
				findentrance(x,y,mfBCANDLE,true);
				findentrance(x,y,mfRCANDLE,true);
				findentrance(x,y,mfWANDFIRE,true);
			}
		}
        
mirrors:
        if(q30_active())
        {
            q30_do_mirror(this);
            break;
        }

        int checkx=0, checky=0;
        
        switch(dir)
        {
        case up:
            checkx=x+7;
            checky=y+8;
            break;
            
        case down:
            checkx=x+7;
            checky=y;
            break;
            
        case left:
            checkx=x+8;
            checky=y+7;
            break;
            
        case right:
            checkx=x;
            checky=y+7;
            break;
        }
        
        if(ignorecombo!=q30_mirror_key(checkx, checky))
        {
            if(hitcombo(checkx,checky,cMIRROR))
{
                // Enemy magic leaves a reflected copy behind; anything else turns
                // itself. (A copy used to be made either way, and leaked.)
                weapon *w=this;

                if(id==ewMagic)
                {
                    w=new weapon(*this);
                    Lwpns.add(w);
                    dead=0;
                }
                
                
                w->dir ^= 1;
                
                if(w->id != wWind)
                {
                    w->id = wRefMagic;
                    
                    if(w->dir&2)
                        w->flip ^= 1;
                    else
                        w->flip ^= 2;
                }
                
                w->ignoreLink=false;
                w->ignorecombo=q30_mirror_key(checkx, checky);
                w->y=q30_cell16(checky);
                w->x=q30_cell16(checkx);
            }
            
            if(hitcombo(checkx,checky,cMIRRORSLASH))
            {
                // Enemy magic leaves a reflected copy behind; anything else turns
                // itself. (A copy used to be made either way, and leaked.)
                weapon *w=this;

                if(id==ewMagic)
                {
                    w=new weapon(*this);
                    Lwpns.add(w);
                    dead=0;
                }
                
                w->dir = 3-w->dir;
                
                if(w->id != wWind)
                {
                    w->id = wRefMagic;
                    
                    if((w->dir==1)||(w->dir==2))
                        w->flip ^= 3;
                }
                
                w->tile=w->o_tile;
                
                if(w->dir&2)
                {
                    if(w->frames>1)
                    {
                        w->tile+=w->frames;
                    }
                    else
                    {
                        ++w->tile;
                    }
                }
                
                w->ignoreLink=false;
                w->ignorecombo=q30_mirror_key(checkx, checky);
                w->y=q30_cell16(checky);
                w->x=q30_cell16(checkx);
            }
            
            if(hitcombo(checkx,checky,cMIRRORBACKSLASH))
            {
                // Enemy magic leaves a reflected copy behind; anything else turns
                // itself. (A copy used to be made either way, and leaked.)
                weapon *w=this;

                if(id==ewMagic)
                {
                    w=new weapon(*this);
                    Lwpns.add(w);
                    dead=0;
                }
                
                w->dir ^= 2;
                
                if(w->id != wWind)
                {
                    w->id = wRefMagic;
                    
                    if(w->dir&1)
                        w->flip ^= 2;
                    else
                        w->flip ^= 1;
                }
                
                w->tile=w->o_tile;
                
                if(w->dir&2)
                {
                    if(w->frames>1)
                    {
                        w->tile+=w->frames;
                    }
                    else
                    {
                        ++w->tile;
                    }
                }
                
                w->ignoreLink=false;
                w->ignorecombo=q30_mirror_key(checkx, checky);
                w->y=q30_cell16(checky);
                w->x=q30_cell16(checkx);
            }
            
            if(hitcombo(checkx,checky,cMAGICPRISM) && (id != wWind))
            {
                int newx, newy;
                newy=q30_cell16(checky);
                newx=q30_cell16(checkx);
                
                for(int tdir=0; tdir<4; tdir++)
                {
                    if(dir!=(tdir^1))
                    {
                        weapon *w=new weapon(*this);
                        w->dir=tdir;
                        w->x=newx;
                        w->y=newy;
                        w->z=z;
                        w->id=wRefMagic;
                        w->parentid=parentid;
                        w->parentitem=parentitem;
                        w->flip = 0;
                        w->ignoreLink = false;
                        w->hyofs = w->hxofs = 0;
                        w->ignorecombo=q30_mirror_key(checkx, checky);
                        
                        //also set up the magic's correct animation -DD
                        switch(w->dir)
                        {
                        case down:
                            w->flip=2;
                            
                        case up:
                            w->tile = w->o_tile;
                            w->hyofs=2;
                            w->hysz=12;
                            break;
                            
                        case left:
                            w->flip=1;
                            
                        case right:
                            w->tile=w->o_tile+((w->frames>1)?w->frames:1);
                            w->hxofs=2;
                            w->hxsz=12;
                            break;
                        }
                        
                        Lwpns.add(w);
                    }
                }
                
                dead=0;
            }
            
            if(hitcombo(checkx,checky,cMAGICPRISM4) && (id != wWind))
            {
                int newx, newy;
                newy=q30_cell16(checky);
                newx=q30_cell16(checkx);
                
                for(int tdir=0; tdir<4; tdir++)
                {
                    weapon *w=new weapon(*this);
                    w->dir=tdir;
                    w->x=newx;
                    w->y=newy;
                    w->z=z;
                    w->id=wRefMagic;
                    w->parentid=parentid;
                    w->parentitem=parentitem;
                    w->flip = 0;
                    w->ignoreLink = false;
                    w->hyofs = w->hxofs = 0;
                    w->ignorecombo=q30_mirror_key(checkx, checky);
                    
                    //also set up the magic's correct animation -DD
                    switch(w->dir)
                    {
                    case down:
                        w->flip=2;
                        
                    case up:
                        w->tile = w->o_tile;
                        w->hyofs=2;
                        w->hysz=12;
                        break;
                        
                    case left:
                        w->flip=1;
                        
                    case right:
                        w->tile=w->o_tile+((w->frames>1)?w->frames:1);
                        w->hxofs=2;
                        w->hxsz=12;
                        break;
                    }
                    
                    Lwpns.add(w);
                }
                
                dead=0;
            }
            
            if(blocked(0, 0))
            {
                dead=0;
            }
        }
    }
    break;
    
    // enemy weapons
    case ewFireball2:
        switch(misc)
        {
        case up:
            y-=.5;
            break;
            
        case down:
            y+=.5;
            break;
            
        case left:
            x-=.5;
            break;
            
        case right:
            x+=.5;
            break;
            
        case l_up:
            y-=.354;
            x-=.354;
            break;
            
        case r_up:
            y-=.354;
            x+=.354;
            break;
            
        case l_down:
            y+=.354;
            x-=.354;
            break;
            
        case r_down:
            y+=.354;
            x+=.354;
            break;
        }
        
        //fallthrough
    case wRefFireball:
    case ewFireball:
    {
        if(q30_mirrors_turn_all())
            q30_do_mirror(this);

        if((id==wRefFireball)&&(findentrance(x,y,mfREFFIREBALL,true))) dead=0;
        
        if((id==wRefFireball)&&(findentrance(x,y,mfSTRIKE,true))) dead=0;
        
        if(blocked())
        {
            dead=0;
        }
        
        if(clk<16)
        {
            ++clk;
            
            if(dead>0)
                --dead;
                
            return dead==0;
        }
        
        break;
    }
    
    case ewFlame:
    {
        if(q30_mirrors_turn_all())
            q30_do_mirror(this);

        if(clk==32)
        {
            step=0;
            misc = -1; // Don't drift diagonally anymore
            isLit=true;
            checkLightSources(q30_active() && !get_bit(quest_rules,qr_TEMPCANDLELIGHT));   // (upstream's)
        }
        
        if(clk==126)
        {
            dead=1;
            
            if(get_bit(quest_rules,qr_TEMPCANDLELIGHT))
            {
                isLit=false;
                checkLightSources();
            }
        }
        
        if(blocked())
        {
            dead=1;
        }
        
        // Killed by script?
        if(dead==0 && get_bit(quest_rules,qr_TEMPCANDLELIGHT) && flame_count()==1)
        {
            isLit=false;
            checkLightSources();
        }
        
        break;
    }
    
    case ewFireTrail:
    {
        if(clk==32)
        {
            step=0;  //should already be 0, but still...
            isLit=true;
            checkLightSources(q30_active() && !get_bit(quest_rules,qr_TEMPCANDLELIGHT));   // (upstream's)
        }
        
        if(clk==(q30_version_rule(295) ? 640 : 180))   // (2.55/3.0, qr_OLD_FLAMETRAIL_DURATION off)
        {
            dead=1;
            
            if(get_bit(quest_rules,qr_TEMPCANDLELIGHT))
            {
                isLit=false;
                checkLightSources();
            }
        }
        
        if(blocked())
        {
            dead=1;
        }
        
        break;
    }
    
    case ewBrang:
    {
        if(clk==0)
        {
            misc2=(dir<left)?y:x;                               // save home position
            
            if(dummy_bool[0]==true)
            {
                seekLink();
            }
            
            if(get_bit(quest_rules,qr_MORESOUNDS))
            {
                //if (step!=0)
                sfx(q30_weapon_special_sfx(this, WAV_BRANG), pan(int(x)), true);
                //else
                ;//stop_sfx(WAV_BRANG);
            }
        }
        
        ++clk2;
        
        if(clk2==45&&!dummy_bool[0])
        {
            misc=1;
            dir^=1;
        }
        
        if(dummy_bool[0])
        {
            step=5;
        }
        else
        {
            if(clk2>27 && clk2<61)
            {
                step=1;
            }
            else if(misc)
            {
                step=2;
            }
            else
            {
                step=3;
            }
        }
        
        bool killrang = false;
        
        if(misc==1)                                           // returning
        {
            if(dummy_bool[0]==true)
            {
                //no parent
                if(parentid < 0)
                    return true;
                    
                //find parent
                int index = -1;
                
                for(int i=0; i<guys.Count(); i++)
                    if(guys.spr(i)->getUID()==parentid)
                    {
                        index = i;
                        break;
                    }
                    
                //parent is not a guy
                if(index < 0)
                    return true;
                    
                seekEnemy(index);
                
                if((abs(x-GuyX(index))<7)&&(abs(y-GuyY(index))<7))
                {
                    if(get_bit(quest_rules,qr_MORESOUNDS) && !Lwpns.idCount(wBrang) && Ewpns.idCount(ewBrang)<=1)
                    {
                        stop_sfx(WAV_BRANG);
                    }
                    
                    return true;
                }
            }
            else
            {
                switch(dir)
                {
                case up:
                    if(y<misc2) killrang=true;
                    
                    break;
                    
                case down:
                    if(y>misc2) killrang=true;
                    
                    break;
                    
                case left:
                    if(x<misc2) killrang=true;
                    
                    break;
                    
                case right:
                    if(x>misc2) killrang=true;
                    
                    break;
                }
            }
        }
        else if(blocked())
        {
            //only obey block flags before the bounce
            dead=1;
        }
        
        //if the boomerang is not on its way home, it bounces
        if(dead==1 && misc != 1)
        {
            dead=-1;
            misc=1;
            dir^=1;
            clk2=zc_max(46,90-clk2);
        }
        
        //otherwise it disappears
        if(killrang || dead==1)
        {
            if(get_bit(quest_rules,qr_MORESOUNDS) && !Lwpns.idCount(wBrang) && Ewpns.idCount(ewBrang)<=1)
            {
                stop_sfx(WAV_BRANG);
            }
            
            dead = 1;
        }

        // 2.55/3.0: its sound goes on each frame, its pan following it (upstream's cont_sfx)
        if(q30_active() && dead == -1 && clk >= 0 && get_bit(quest_rules,qr_MORESOUNDS))
            sfx(q30_weapon_special_sfx(this, WAV_BRANG), pan(int(x)), true, false);
    }
    }
    
    // move sprite, check clipping
    if(dead==-1 && clk>=0)
    {
        move(step);
        
        if(clip())
        {
            onhit(true);
        }
        else if(id==ewRock && (!q30_active() || q30_version_rule(456)))    // (2.55/3.0: else only by the weapon's own flag)
        {
            if(_walkflag(x,y,2) || _walkflag(x,y+8,2))
            {
                onhit(true);
            }
        }
    }
    else if(dead==-10) // Scripting hack thing related to weapon->DeadState
    {
        if(clip())
        {
            onhit(true);
        }
    }
    
    // 2.55/3.0: WFLAG_BREAK_ON_SOLID / WFLAG_STOP_WHEN_HIT_SOLID (upstream weapon::animate)
    if(q30_active())
        q30_weapon_solid(this);

    if(bounce)
    {
        switch(dir)
        {
        case up:
            x-=1;
            y+=2;
            break;
            
        case down:
            x+=1;
            y-=2;
            break;
            
        case left:
            x+=2;
            y-=1;
            break;
            
        case right:
            x-=2;
            y-=1;
            break;
        }
    }
    
    q30_trig_weapon(this);

    // update clocks
    ++clk;

    if(dead>0)
    {
        --dead;
    }

    // 2.55/3.0: the weapon data's timeout (upstream weapon::animate)
    if(q30_active() && q30_weapon_timeout_tick(this))
        q30_kill_special();

    return dead==0;
}

// 2.55/3.0 upstream weapon::kill_weapon_special: a lit bomb stops and goes off at once (its fuse
// set to run out), anything else dies
void weapon::q30_kill_special()
{
    switch(id)
    {
    case wLitBomb: case wLitSBomb: case ewLitBomb: case ewLitSBomb:
        step = 0;

        if(misc != 50 || clk < misc - 3 || clk > misc)     // (not again if it's already been)
        {
            misc = 50;
            clk = misc - 3;
            q30_weapon_timeout_clear(this);
        }

        q30_weapon_blast_flags(this, 0);    // (it broke already, by going off)
        break;

    default:
        dead = 0;
    }
}

// 2.55/3.0 upstream weapon::hit_pierce: a weapon that hit (an enemy, or Link) uses up one of its
// pierces; with none left it hits as ever. PierceCount -1 is the old way (it hits at once), 0
// pierces forever. A bomb doesn't pierce: its blast does.
void weapon::q30_hit_pierce(bool old_hit)
{
    const int pc = q30_active() ? q30_weapon_pierce(this, -2) : -1;

    if(pc < 0)
    {
        if(old_hit)
            onhit(false);
        return;
    }

    if((scriptcoldet&1) == 0)
        return;

    switch(id)
    {
    case ewLitBomb: case ewLitSBomb: case wLitBomb: case wLitSBomb:
        q30_pierced_hit();
        return;
    }

    if(pc > 0)
    {
        q30_weapon_pierce(this, pc - 1);

        if(pc == 1)
            q30_pierced_hit();
    }
}

// upstream onhit(..., was_pierced): a blast that ran out of pierces stays but touches nothing,
// fire, bait and the whistle's wind die, a lit enemy bomb's hit counts against its blast
void weapon::q30_pierced_hit()
{
    switch(id)
    {
    case ewBomb: case ewSBomb: case wBomb: case wSBomb:
        onhit(false);
        scriptcoldet &= ~1;
        return;

    case ewLitBomb: case ewLitSBomb:
    {
        const int pc = q30_weapon_pierce(this, -2);

        if(pc > 0)
            q30_weapon_pierce(this, pc - 1);
        break;
    }

    case wWhistle: case wBait: case wFire:
        onhit(false);
        dead = 0;
        return;
    }

    onhit(false);
}

void weapon::onhit(bool clipped)
{
    onhit(clipped, 0, -1);
}

void weapon::onhit(bool clipped, int special, int linkdir)
{
    // diagnostics (newer quests): script-type weapons hitting something or the screen's edge
    static const bool q30_trace = getenv("ZC_Q30_TRACE") != NULL;
    if(q30_trace && quest_header_zelda_version >= 0x255 && id >= wScript1 && id <= wScript10)
        al_trace("q30: script weapon %ld (type %d) onhit clipped %d special %d at %d,%d dir %d coldet %d\n", (long)getUID(), id,
                 (int)clipped, special, int(x), int(y), dir, scriptcoldet);

    if((scriptcoldet&1) == 0)
    {
        // These won't hit anything, but they can still go too far offscreen...
        // Unless the compatibility rule is set.
        if(get_bit(quest_rules, qr_OFFSCREENWEAPONS) || !clipped)
            return;
        goto offscreenCheck;
    }
    
    // 2.55/3.0 quests (upstream f5034d527): a reflected enemy weapon moves to Link's weapon list
    // (LinkClass::EwpnHit, checkhit). When that list is full it can't, so the shield just blocks it.
    if(special==2 && q30_active() && Lwpns.Count() >= Lwpns.getMax() && Ewpns.getByUID(getUID()) == this)
        special = 1;
    
    if(special==2)                                            // hit Link's mirror shield
    {
        if(q30_active())
        {
            // 2.55/3.0: enemies' arrows and fire go back too without qr_BROKEN_FLAME_ARROW_REFLECTING,
            // and so do the weapons that already did once
            bool back = id==wRefRock || id==Q30W_REFARROW || id==Q30W_REFFIRE || id==Q30W_REFFIRE2;

            if((id==ewArrow || id==ewFlame || id==ewFlame2) && !q30_version_rule(438))
            {
                id = q30_reflected_id(id);
                back = true;
            }

            ignorecombo = -1;       // (a mirror may turn it again)

            if(back)
            {
                ignoreLink = true;
                goto reflect;
            }
        }

        switch(id)
        {
        case ewFireball2:
        case ewFireball:
            id = wRefFireball;
            ignoreLink=true;
            goto reflect;
            
        case ewRock:
        case ewSword:
        case wRefBeam:
        case ewMagic:
        case wRefMagic:
            //otherwise he can get hit by the newly-created projectile if he's walking into it fast enough -DD
            ignoreLink=true;
            id = ((id==ewMagic || id==wRefMagic) ? wRefMagic : id==ewRock ? wRefRock : wRefBeam);
            goto reflect;
            
        case wScript1:
        case wScript2:
        case wScript3:
        case wScript4:
        case wScript5:
        case wScript6:
        case wScript7:
        case wScript8:
        case wScript9:
        case wScript10:
            // If this isn't set, the weapon may reflect repeatedly
            ignoreLink=true;
reflect:

            if(angular)
            {
                switch(linkdir)
                {
                case up:
                    angle += (PI - angle) * 2.0;
                    break;
                    
                case down:
                    angle = -angle;
                    break;
                    
                case left:
                    angle += ((-PI/2) - angle) * 2.0;
                    break;
                    
                case right:
                    angle += ((PI/2) - angle) * 2.0;
                    break;
                    
                default:
                    angle += PI;
                    break;
                }

                q30_weapon_turn(this, false, false);
            }
            else
            {
                dir ^= 1;
                
                if(dir&2)
                    flip ^= 1;
                else
                    flip ^= 2;
            }
            
            return;
        }
    }
    
    if(special>=1)                                            // hit Link's shield
    {
        switch(id)
        {
        case ewRock:
        case ewMagic:
        case ewArrow:
        case ewSword:
            bounce=true;
            dead=16;
            return;
            
        case ewBrang:
            if(misc==0)
            {
                clk2=256;
                misc=1;
                dir^=1;
            }
            
            return;
        }
    }

    if(q30_quest_rule(191))     // 2.55/3.0, qr_WEAPONSMOVEOFFSCREEN
        return;
    
offscreenCheck:
    switch(id)
    {
    case wSword:
    case wWand:
    case wHammer:
        break;
        
    case ewBomb:
        step=0;
        break;
        
    case ewLitBomb:
        step=0;
        misc=50;
        clk=misc-3;
        hxofs=hyofs=-7;
        hxsz=hysz=30;
        break;
        
    case ewSBomb:
        step=0;
        break;
        
    case ewLitSBomb:
        step=0;
        misc=50;
        clk=misc-3;
        hxofs=hyofs=-16;
        hxsz=hysz=48;
        break;
        
    case wLitBomb:
        if(!clipped) dead=1;
        
    case wLitSBomb:
        if(!clipped) dead=1;
        
    case wWhistle:
    case wBomb:
    case wSBomb:
    case wBait:
    case wFire:
    case wHSHandle:
    case wPhantom:
        break;                                   // don't worry about clipping or hits with these
        
    case ewFireTrail:
        if(!clipped) dead=1;
        
        break;
        
    case ewFlame:
        if(!clipped) dead=1;
        
        break;
        
    case wRefBeam:
    case wBeam:
        dead=23;
        break;
        
    case wArrow:
        dead=4;
        break;                           //findentrance(x,y,mfARROW,true); break;
        
    case ewArrow:
        dead=clipped?4:1;
        break;
        
    case wCByrna:
    
        // byrna keeps going
        if(parentitem<0 || !(itemsbuf[parentitem].flags&ITEM_FLAG1))
            dead=0;
            
        break;
        
    case wWind:
        if(x>=240)
            dead=2;
            
        break;
        
    case wBrang:
        if(misc==0)
        {
            clk2=256;
            int deadval=(q30_item_data(parentitem>-1 ? parentitem : current_item_id(itype_brang)).flags & ITEM_FLAG3)?-2:4;
            
            if(clipped)
            {
                dead=deadval;
            }
            else
            {
                if(deadval==-2)
                {
                    dead=deadval;
                }
                
                misc=1;
                /*
                  if (current_item(itype_brang,true)>1) {
                  if (dummy_bool[0]) {
                  add_grenade(x,y,z,current_item(itype_brang,true)>2);
                  dummy_bool[0]=false;
                  }
                  }
                  */
            }
        }
        
        break;
        
    case wHookshot:
        if(misc==0)
        {
            clk2=256;
            
            if(clipped)
                dead=4;
            else
                dead=1;
        }
        
        break;
        
    case ewBrang:
        if(misc==0)
        {
            clk2=256;
            dead=4;
        }
        
        break;
        
    case wRefMagic:
    case wMagic:
        dead=1; //remove the dead part to make the wand only die when clipped
		
        if ( get_bit(quest_rules, qr_BROKENBOOKCOST) )
		{
			if(((id==wMagic && current_item(itype_book) &&
				(q30_item_data(current_item_id(itype_book)).flags&ITEM_FLAG1))) && Lwpns.idCount(wFire)<2)
			{
				Lwpns.add(new weapon(x,y-q30_fz(),z,wFire,2,q30_book_fire_power(current_item_id(itype_book))*zc_hero_dmgmult(),0,current_item_id(itype_book),-1));
				//if ( quest_header_zelda_version < 0x250 || ( quest_header_zelda_version == 0x250 && quest_header_zelda_build < 32 ) )
				//{
					sfx(q30_book_fire_sound(linkedItem),pan(x));
				//}
				//else
				//{
				//	sfx(itemsbuf[linkedItem].usesound > 0 ? itemsbuf[linkedItem].usesound : WAV_FIRE,pan(x));
				//}
			}
		}
		else
		{
			if(((id==wMagic && linkedItem && q30_item_data(linkedItem).family==itype_book &&
				(q30_item_data(linkedItem).flags&ITEM_FLAG1))) && Lwpns.idCount(wFire)<2)
			{
				Lwpns.add(new weapon(x,y-q30_fz(),z,wFire,2,q30_book_fire_power(linkedItem)*zc_hero_dmgmult(),0,linkedItem,-1));
				sfx(q30_book_fire_sound(linkedItem),pan(x));
				//sfx(itemsbuf[linkedItem].usesound > 0 ? itemsbuf[linkedItem].usesound : WAV_FIRE,pan(x));
			}
        }
        break;
        
    case ewWind:
        if(clipped)
        {
            if(misc==999)                                       // in enemy wind
            {
                ewind_restart=true;
            }
            
            dead=1;
        }
        
        break;
        
    case wScript1:
    case wScript2:
    case wScript3:
    case wScript4:
    case wScript5:
    case wScript6:
    case wScript7:
    case wScript8:
    case wScript9:
    case wScript10:
        // 2.55/3.0 quests with "Check Clip for Custom / Script Type Weapons on Screen Edge"
        // (upstream): one that reached the screen's edge stays. Otherwise gone, as before.
        if(!clipped || !q30_quest_rule(Q30_QR_CHECKSCRIPTWEAPONOFFSCREENCLIP))
            dead=1;

        break;

    case Q30W_REFARROW:     // 2.55/3.0: as the enemy's arrow and flame at the screen's edge
        dead = (clipped && q30_active()) ? 4 : 1;
        break;

    case Q30W_REFFIRE:
        if(!clipped || !q30_active())
            dead=1;

        break;

    default:
        dead=1;
    }
}

// override hit detection to check for invicibility, etc
bool weapon::hit(sprite *s)
{
    if(!(scriptcoldet&1)) return false;

    if(q30_active() && q30_weapon_no_collision(this))
        return false;
    
    if(id==ewBrang && misc)
        return false;

    if(q30_new_blast(this))
    {
        if((dead!=-1 && dead!=-10) || clk<0 || !(s->scriptcoldet&1) || s->id<0 || s->clk<0)
            return false;

        if(z+zofs >= s->z+s->zofs+s->hzsz || z+zofs+hzsz < s->z+s->zofs)
            return false;

        return q30_blast_hits(this, s->x+s->hxofs, s->y+s->hyofs, s->hxsz, s->hysz, int(s->x+s->hxsz/2), int(s->y+s->hysz/2));
    }
        
    return (dead!=-1&&dead!=-10) ? false : sprite::hit(s);
}

bool weapon::hit(int tx,int ty,int tz,int txsz2,int tysz2,int tzsz2)
{
    if(!(scriptcoldet&1)) return false;

    if(q30_active() && q30_weapon_no_collision(this))
        return false;
    
    if(id==ewBrang && misc)
        return false;

    if(q30_new_blast(this))
    {
        if((dead!=-1 && dead!=-10) || clk<0 || z+zofs >= tz+tzsz2 || z+zofs+hzsz < tz)
            return false;

        return q30_blast_hits(this, (fix)tx, (fix)ty, txsz2, tysz2, tx+txsz2/2, ty+tysz2/2);
    }
        
    return (dead!=-1&&dead!=-10) ? false : sprite::hit(tx,ty,tz,txsz2,tysz2,tzsz2);
}

void weapon::update_weapon_frame(int change, int orig)
{
    if(extend > 2)
    {
        byte extra_rows=(tysz-1)*(((orig%TILES_PER_ROW)+(txsz*change))/TILES_PER_ROW);
        tile=orig+(txsz*change)+(extra_rows*TILES_PER_ROW);
    }
    else
        tile=orig+change;
}

void weapon::draw(BITMAP *dest)
{
    if(q30_dying_frame)     // (upstream: a weapon in its extra death frame isn't drawn)
        return;

    if(q30_active())        // (falling or drowning: the plain sprite, upstream's weapon::draw)
        if(const int f = q30_weapon_fall_draw(this))
        {
            if(f == 1)
                sprite::draw(dest);
            return;
        }

    const bool step = (q30_stepped || !q30_active() || q30_version_rule(471)) && !q30_game_suspended(id < wEnemyWeapons ? Z30SUS_LWEAPONS : Z30SUS_EWEAPONS);     // (else drawn again: the picture stays)
    q30_stepped = false;

    if(flash==1)
    {
        if(!BSZ)
        {
            cs = (id==wBeam || id==wRefBeam) ? 6 : o_cset&15;
            cs += q30_flash_frame()&3;
        }
        else
        {
            if(id==wBeam || id==wRefBeam)
                cs = ((frame>>2)&1)+7;
            else
            {
                cs = o_cset&15;
                
                if(step && ++csclk >= 12)
                    csclk = 0;
                    
                cs += csclk>>2;
            }
        }
    }
    
    if(flash>1)
    {
        if(step && ++csclk >= (o_speed<<1))
            csclk = 0;
            
        cs = o_cset&15;
        
        if(csclk >= o_speed)
            cs = o_cset>>4;
    }
    
    if(frames)
    {
        if(id!=wBrang && id!=ewBrang)  // Brangs use clk2 for adjusting boomerang's flight range.
        {
            if(step && ++clk2 >= o_speed)
            {
                clk2 = 0;
                
                if(frames>1 && ++aframe >= frames)
                {
                    aframe = 0;
                }
            }
        }
        else
        {
            if(step && (clk2 % zc_max(1, o_speed))==0)
            {
                if(frames>1 && ++aframe >= frames)
                {
                    aframe = 0;
                }
            }
        }
        
        //tile = o_tile+aframe;
        update_weapon_frame(aframe,o_tile);
    }
    
    // do special case stuff
    switch(id)
    {
    case wSword:
    case wHammer:
        if(get_bit(quest_rules,qr_LINKFLICKER)&&((getClock()||LinkHClk())&&(frame&1)) ||
                Link.getDontDraw() || tmpscr->flags3&fINVISLINK)
            return;
            
    case wBeam:
    case wRefBeam:
    {
        if(dead==-1) break;
        
        // draw the beam shards
        int ofs=23-dead;
        int f = q30_flash_frame()&3;
        int type2 = o_type;
        // 2.55/3.0: the shards come from the sprite's own tile (upstream's ref_o_tile: a sideways
        // beam's o_tile already moved on to its horizontal frames), type 3 always shows the
        // next tile and type 4 is all four shards with type 3's flicker (upstream's animate_graphics)
        const bool q30 = q30_active();
        //tile = o_tile+((frames?frames:1)*2);
        update_weapon_frame(((frames?frames:1)*2),q30 ? q30_ref_o_tile : o_tile);
        
        if(type2)
            cs = o_cset>>4;
            
        if(q30 ? (type2==3 || (type2==4 && (f&2))) : (type2==3 && (f&2)))
            ++tile;

        if(q30 && type2==4)
            type2 = 0;
            
        if(!type2 || f==0 || (type2>1 && f==3)) overtile16(dest,tile,x-q30_draw_cam_x-2-ofs,y+playing_field_offset-q30_draw_cam_y-2-ofs-(z+zofs),cs,0);
        
        if(!type2 || f==2 || (type2>1 && f==1)) overtile16(dest,tile,x-q30_draw_cam_x+2+ofs,y+playing_field_offset-q30_draw_cam_y-2-ofs-(z+zofs),cs,1);
        
        if(!type2 || f==1 || (type2>1 && f==2)) overtile16(dest,tile,x-q30_draw_cam_x-2-ofs,y+playing_field_offset-q30_draw_cam_y+2+ofs-(z+zofs),cs,2);
        
        if(!type2 || f==3 || (type2>1 && f==0)) overtile16(dest,tile,x-q30_draw_cam_x+2+ofs,y+playing_field_offset-q30_draw_cam_y+2+ofs-(z+zofs),cs,3);
    }
    
    return;                                               // don't draw sword
    
    case wBomb:
    case wSBomb:
    case ewBomb:
    case ewSBomb:
    {
        if(!misc || clk<misc-2) break;
        
        // draw the explosion
        int id2=0;
        int boomframes = 0;
        
        switch(id)
        {
        case wBomb:
        {
            id2=wBOOM;
            
            if(parentitem>-1)
            {
                id2=itemsbuf[parentitem].wpn2;
            }
            
            break;
        }
        
        case wSBomb:
        {
            id2=wSBOOM;
            
            if(parentitem>-1)
            {
                id2=itemsbuf[parentitem].wpn2;
            }
            
            break;
        }
        
        case ewBomb:
            id2=ewBOOM;
            break;
            
        case ewSBomb:
            id2=ewSBOOM;
            break;
        }
        
        tile = wpnsbuf[id2].tile;
        cs = wpnsbuf[id2].csets&15;
        boomframes = wpnsbuf[id2].frames;
        
        if(boomframes != 0)
        {
            //equally divide up the explosion time among the frames
            int perframe = (boomframes >= 34 ? 1 : (boomframes + 34)/boomframes);
            
            if(clk > misc)
                tile += (clk-misc)/perframe;
                
            //update_weapon_frame((clk-misc)/perframe,tile);
        }
        else if(clk>misc+22)
        {
            ++tile;
            //update_weapon_frame(1,tile);
        }
        
        overtile16(dest,tile,x-q30_draw_cam_x+((clk&1)?7:-7),y+yofs-q30_draw_cam_y-13-(z+zofs)-q30_fz(),cs,0);
        overtile16(dest,tile,x-q30_draw_cam_x,y+yofs-q30_draw_cam_y-(z+zofs)-q30_fz(),cs,0);
        overtile16(dest,tile,x-q30_draw_cam_x+((clk&1)?-14:14),y+yofs-q30_draw_cam_y-(z+zofs)-q30_fz(),cs,0);
        overtile16(dest,tile,x-q30_draw_cam_x+((clk&1)?-7:7),y+yofs-q30_draw_cam_y+14-(z+zofs)-q30_fz(),cs,0);
        
        if(id==wSBomb||id==ewSBomb)
        {
            overtile16(dest,tile,x-q30_draw_cam_x+((clk&1)?7:-7),y+yofs-q30_draw_cam_y-27-(z+zofs)-q30_fz(),cs,0);
            overtile16(dest,tile,x-q30_draw_cam_x+((clk&1)?-21:21),y+yofs-q30_draw_cam_y-13-(z+zofs)-q30_fz(),cs,0);
            overtile16(dest,tile,x-q30_draw_cam_x+((clk&1)?-28:28),y+yofs-q30_draw_cam_y-(z+zofs)-q30_fz(),cs,0);
            overtile16(dest,tile,x-q30_draw_cam_x+((clk&1)?21:-21),y+yofs-q30_draw_cam_y+14-(z+zofs)-q30_fz(),cs,0);
            overtile16(dest,tile,x-q30_draw_cam_x+((clk&1)?-7:7),y+yofs-q30_draw_cam_y+28-(z+zofs)-q30_fz(),cs,0);
        }
        else
        {
            ;
        }
        
        if(get_debug() && key[KEY_O])
            rectfill(dest,x+hxofs,y+hyofs+yofs-(z+zofs)-q30_fz(),
                     x+hxofs+hxsz-1,y+hyofs+hysz-1+yofs-q30_fz(),vc(id));
                     
        return;                                               // don't draw bomb
    }
    
    case Q30W_REFARROW:
        if(!q30_active())
            break;

    case wArrow:
    case ewArrow:
        if(dead>0 && !bounce)
        {
            cs=7;
            tile=54;
            flip=0;
        }
        
        break;
        
    case ewFireTrail:
    case ewFlame:
    case wFire:
    
        //if no animation, flip tile
        if(frames==0)
            flip = o_flip & (clk>>2);
            
        break;
        
    case ewBrang:
    case wBrang:
        cs = o_cset&15;
        
        // (2.55/3.0, qr_CORRECTED_EW_BRANG_ANIM (227): an enemy's boomerang keeps its sprite's own
        // animation, as upstream draws it, instead of the old spin)
        if(!(id == ewBrang && q30_active() && q30_quest_rule(227)) && (parentitem<0 || !(itemsbuf[parentitem].flags & ITEM_FLAG1)))
        {
            tile = o_tile;
            
            if(BSZ)
                flip = bszboomflip[(clk>>2)&3];
            else
            {
                //tile = boomframe[clk&0xE] + o_tile;
                update_weapon_frame(boomframe[clk&0xE],o_tile);
                flip = boomframe[(clk&0xE)+1];
            }
            
            if(parentitem>=0 && itemsbuf[parentitem].flags & ITEM_FLAG2)
            {
                update_weapon_frame((BSZ?1:4)*dir,tile);
            }
        }
        else
        {
            if(parentitem>=0 && itemsbuf[parentitem].flags & ITEM_FLAG2)
            {
                update_weapon_frame(zc_max(frames,1)*dir,tile);
            }
        }
        
        if(dead>0)
        {
            if(parentitem>=0 && itemsbuf[parentitem].flags & ITEM_FLAG1)
            {
                tile=o_tile+(frames*(itemsbuf[parentitem].flags & ITEM_FLAG2)?8:1);
            }
            else
            {
                cs=7;
                tile=54;
                flip=0;
            }
        }
        
        break;
        
    case wHookshot:
        break;
        
    case wWind:
        if(frames==0)
            flip ^= o_flip;
            
        if((dead!=-1) && !BSZ)
            tile = temp1;//wpnsbuf[wFIRE].tile;
            
        break;
        
    case ewWind:
        /*
          if(wpnsbuf[wid].frames==0)
          flip ^= (wpnsbuf[wid].misc>>2)&3;
          */
        break;
        
    case wPhantom:
        switch(type)
        {
        case pNAYRUSLOVEROCKET1:
        case pNAYRUSLOVEROCKETRETURN1:
        case pNAYRUSLOVEROCKETTRAIL1:
        case pNAYRUSLOVEROCKETTRAILRETURN1:
        case pNAYRUSLOVEROCKET2:
        case pNAYRUSLOVEROCKETRETURN2:
        case pNAYRUSLOVEROCKETTRAIL2:
        case pNAYRUSLOVEROCKETTRAILRETURN2:
            if(parentitem>=0 && (itemsbuf[parentitem].flags & ITEM_FLAG1 ? 1 : 0)&&!(frame&1))
            {
                return;
            }
            
            break;
        }
        
        break;
    }
    
    // draw it
    sprite::draw(dest);
}

void putweapon(BITMAP *dest,int x,int y,int weapon_id, int type, int dir, int &aclk, int &aframe, int parentid)
{
    weapon temp((fix)x,(fix)y,(fix)0,weapon_id,type,0,dir,-1,parentid,true);
    temp.ignorecombo=((dir==up?y+8:y)&0xF0)+((dir==left?x+8:x)>>4); // Lens hints can sometimes create real weapons without this
    temp.ignoreLink=true;
    temp.q30_fake=true;
    temp.yofs=0;
    temp.clk2=aclk;
    temp.aframe=aframe;
    temp.animate(0);
    temp.draw(dest);
    aclk=temp.clk2;
    aframe=temp.aframe;
}

/*** end of weapons.cpp ***/

