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

#ifndef _SPRITE_H_
#define _SPRITE_H_

#include "zc_alleg.h"
#include "zdefs.h"
#include <set>
#include <map>

using std::map;
// this code needs some patching for use in zquest.cc

extern itemdata *itemsbuf;
extern wpndata  *wpnsbuf;
extern bool     freeze_guys;
extern int fadeclk;
extern int frame;
extern bool BSZ;
extern int conveyclk;

/**********************************/
/******* Sprite Base Class ********/
/**********************************/

class sprite
{
private:
    static long getNextUID();
    //unique sprite ID
    //given upon construction
    long uid;
    
public:
    long getUID()
    {
        // 2.55/3.0 quests: given on first use, as upstream's registerUID (q30_uids_start)
        if(!uid && uid_lazy)
            uid = getNextUID();
        return uid;
    }
    // A new 2.55/3.0 game numbers sprites as upstream: 1 is the hero, the rest from 2 up, each
    // given when the sprite first goes in a list or is asked for its uid. 2.53 games keep the
    // uid every sprite gets when made.
    static void q30_uids_start(bool newer, sprite *hero);
    static bool uid_lazy;
    static bool uid_side;       // (subscreen items: uids of their own, below 0)
    // the next uid, for what upstream makes a sprite and this engine doesn't (a 2.55/3.0 FFC)
    static long q30_take_uid() { return getNextUID(); }
    // the uid it has, without giving it one (0: none yet), and for a sprite made anew that keeps
    // the uid scripts know it by (the Magic Mirror's portal)
    long q30_uid() const { return uid; }
    void q30_set_uid(long u) { uid = u; }
    // 2.55/3.0: upstream draws a subscreen item (putitem3) or its selector as a new temporary
    // sprite each time, which takes the next uid as it draws (item::draw -> getUID); this
    // engine's subscreen sprites stay, so each of their draws takes one here
    static void q30_temp_draw_uid() { if(uid_lazy && !uid_side) getNextUID(); }
    fix x,y,z,fall;
    // 2.55/3.0's second height and its fall, in 1/10000 (0 in 2.53 quests): it is drawn and hit that much
    // higher up on the screen, where z only counts as height
    long fakez, fakefall;
    fix q30_fz() const { return fakez ? fix(fakez / 10000.0) : fix(0); }
    int q30_fz_px() const { return int(fakez / 10000); }
    fix q30_hz() const { const fix f = q30_fz(); return f > z ? f : z; }    // the higher of the two: above 0 it is in the air
    int tile,shadowtile,cs,flip,c_clk,clk,misc;
    // 2.55/3.0 enemies without qr_HARDCODED_ENEMY_ANIMS: the spawn sprite and its frame (upstream's
    // spr_spawn, spr_spawn_anim_clk / _frm); q30_spawn_spr -1: the 2.53 spawn puff
    int q30_spawn_spr, q30_spawn_clk, q30_spawn_frm;
    
    fix xofs,yofs,zofs;
    // no hzofs - it's always equal to zofs.
    int hxofs,hyofs,hxsz,hysz,hzsz;
    int txsz,tysz;
    /*
     * Explanation of hzsz:
     * Hzsz is how "tall" a sprite is.
     * To jump over a sprite, you must be higher than its z+hzsz.
     * Enemies have hzsz of 0 so that Link can jump over them (see LA.)
     */
    int id,dir;
    bool angular,canfreeze;
    double angle;
    int lasthit, lasthitclk;
    int dummy_int[10];
    fix dummy_fix[10];
    float dummy_float[10];
    bool dummy_bool[10];
    int drawstyle;                                          //0=normal, 1=translucent, 2=cloaked
    int extend;
    // Scripting additions
    long miscellaneous[16];
    byte scriptcoldet;
    //long stack[256];
    //Are you kidding? Really? 256 * sizeof(long) = 2048 bytes = 2kb of wasted memory for every sprite, and it'll never
    //even get used because item scripts only run for one frame. Gah! Maybe when we have npc scripts, not not now...
    
    //refInfo scriptData; //For when we have npc scripts maybe
    /*long d[8];
    long a[2];
    byte ffcref;
    dword itemref;
    dword guyref;
    dword lwpnref;
    dword ewpnref;
    byte sp;
    word pc;
    dword scriptflag;
    word doscript;
    byte itemclass;*/
    //byte guyclass; //Not implemented
    //byte lwpnclass;
    //byte ewpnclass;
    
    
    sprite();
    sprite(sprite const & other);
    sprite(fix X,fix Y,int T,int CS,int F,int Clk,int Yofs);
    virtual ~sprite();
    virtual void draw(BITMAP* dest);                        // main layer
    virtual void draw8(BITMAP* dest);                       // main layer
    virtual void drawcloaked(BITMAP* dest);                 // main layer
    virtual void drawshadow(BITMAP* dest, bool translucent);// main layer
    virtual void draw2(BITMAP* dest);                       // top layer for special needs
    virtual void drawcloaked2(BITMAP* dest);                // top layer for special needs
    virtual bool animate(int index);
    virtual void check_conveyor();
    int real_x(fix fx);
    int real_y(fix fy);
    int real_ground_y(fix fy);
    int real_z(fix fz);
    virtual bool hit(sprite *s);
    virtual bool hit(int tx,int ty,int tz,int txsz,int tysz,int tzsz);
    
    
    virtual int hitdir(int tx,int ty,int txsz,int tysz,int dir);
    virtual void move(fix dx,fix dy);
    virtual void move(fix s);
};

/***************************************************************************/

/**********************************/
/********** Sprite List ***********/
/**********************************/

#define SLMAX 255
// A 2.55/3.0 script may raise a list's limit (Game->MaxLWeapons ...) up to upstream's 1024
// (ffscript.h's MAX_LWPN_SPRITES and the others); every list starts at SLMAX, so 2.53 quests
// hold what they always did.
#define SLMAX_ALLOC 1024

class sprite_list
{
    sprite *sprites[SLMAX_ALLOC];
    int count;
    int max_count;      // SLMAX, or what a 2.55/3.0 script set (1..SLMAX_ALLOC)
    map<long, int> containedUIDs;
    // Cache requests from scripts
    mutable long lastUIDRequested;
    mutable sprite* lastSpriteRequested;
    
public:
    sprite_list();
    
    sprite *getByUID(long uid);
    void clear();
    sprite *spr(int index);
    bool swap(int a,int b);
    bool add(sprite *s);
    void setMax(int m) { max_count = m < 0 ? 0 : m > SLMAX_ALLOC ? SLMAX_ALLOC : m; }
    int getMax() const { return max_count; }
    // removes pointer from list but doesn't delete it
    bool remove(sprite *s);
    fix getX(int j);
    fix getY(int j);
    int getID(int j);
    int getMisc(int j);
    bool del(int j);
    void draw(BITMAP* dest,bool lowfirst);
    void drawshadow(BITMAP* dest,bool translucent, bool lowfirst);
    void draw2(BITMAP* dest,bool lowfirst);
    void drawcloaked2(BITMAP* dest,bool lowfirst);
    void animate();
    void check_conveyor();
    int Count();
    int hit(sprite *s);
    int hit(int x,int y,int z,int xsize, int ysize, int zsize);
    // returns the number of sprites with matching id
    int idCount(int id, int mask);
    // returns index of first sprite with matching id, -1 if none found
    int idFirst(int id, int mask);
    // returns index of last sprite with matching id, -1 if none found
    int idLast(int id, int mask);
    // returns the number of sprites with matching id
    int idCount(int id);
    // returns index of first sprite with matching id, -1 if none found
    int idFirst(int id);
    // returns index of last sprite with matching id, -1 if none found
    int idLast(int id);
    
private:

    void checkConsistency(); //for debugging
};

/**********************************/
/********** Moving Block **********/
/**********************************/

class movingblock : public sprite
{
public:
    int bcombo;
    int oldflag;
    int oldcset;
    int endx, endy;
    bool trigger;
    byte undercset;
    
    movingblock();
    void push(fix bx,fix by,int d,int f);
    virtual bool animate(int index);
    virtual void draw(BITMAP *dest);
};
#endif
/*** end of sprite.cc ***/

