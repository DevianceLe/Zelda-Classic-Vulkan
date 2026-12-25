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

#include "zdefs.h"
#include "sprite.h"
#include "tiles.h"
#include "port/game/q30_math.h"     // zc_sin & co.: upstream's deterministic trig for 2.55/3.0 quests

extern bool get_debug();
extern bool halt;
extern bool show_sprites;
extern bool show_hitboxes;
extern bool is_zquest();
extern void debugging_box(int x1, int y1, int x2, int y2);

/**********************************/
/******* Sprite Base Class ********/
/**********************************/

sprite::sprite()
{
    uid = uid_lazy ? 0 : getNextUID();
    q30_spawn_spr = -1;
    q30_spawn_clk = q30_spawn_frm = 0;
    fakez = fakefall = 0;
    x=y=z=tile=shadowtile=cs=flip=c_clk=clk=xofs=yofs=zofs=hxofs=hyofs=fall=0;
    txsz=1;
    tysz=1;
    id=-1;
    hxsz=hysz=16;
    hzsz=1;
    yofs=playing_field_offset;
    dir=down;
    angular=canfreeze=false;
    drawstyle=0;
    extend=0;
    
    /*ewpnclass=0;
    lwpnclass=0;
    guyclass=0;*/ //Not implemented
    //ewpnref=0;
    //lwpnref=0;
    //guyref=0;
    //itemref=0;
    lasthitclk=0;
    lasthit=0;
    angle=0;
    misc=0;
    
    for(int i=0; i<10; i++)
    {
        dummy_int[i]=0;
        dummy_fix[i]=0;
        dummy_float[i]=0;
        dummy_bool[i]=0;
    }
    
    /*for(int i=0;i<8;i++)
    {
      if(i<2) a[i]=0;
      d[i]=0;
    }
    scriptflag=0;
    pc=0;
    sp=0;
    itemclass=0;
    ffcref=0; */
    //scriptData.Clear(); //when we have npc scripts we'll need this again, for now not.
    //doscript=1;
    for(int i=0; i<16; i++) miscellaneous[i] = 0;
    
    scriptcoldet = 1;
}

sprite::sprite(sprite const & other):
    q30_spawn_spr(other.q30_spawn_spr),
    q30_spawn_clk(other.q30_spawn_clk),
    q30_spawn_frm(other.q30_spawn_frm),
    x(other.x),
    y(other.y),
    z(other.z),
    fall(other.fall),
    fakez(other.fakez),
    fakefall(0),
    tile(other.tile),
    shadowtile(other.shadowtile),
    cs(other.cs),
    flip(other.flip),
    c_clk(other.c_clk),
    clk(other.clk),
    misc(other.misc),
    xofs(other.xofs),
    yofs(other.yofs),
    zofs(other.zofs),
    hxofs(other.hxofs),
    hyofs(other.hyofs),
    hxsz(other.hxsz),
    hysz(other.hysz),
    hzsz(other.hzsz),
    txsz(other.txsz),
    tysz(other.tysz),
    id(other.id),
    dir(other.dir),
    angular(other.angular),
    canfreeze(other.canfreeze),
    angle(other.angle),
    lasthit(other.lasthit),
    lasthitclk(other.lasthitclk),
    drawstyle(other.drawstyle),
    extend(other.extend)
    //scriptData(other.scriptData),
/*ffcref(other.ffcref),
itemref(other.itemref),
guyref(other.guyref),
lwpnref(other.lwpnref),
ewpnref(other.ewpnref),
sp(other.sp),
pc(other.pc),
scriptflag(other.scriptflag),
doscript(other.doscript),
itemclass(other.itemclass)
guyclass(other.guyclass),
lwpnclass(other.lwpnclass),
ewpnclass(other.ewpnclass)*/
{
    uid = uid_lazy ? 0 : getNextUID();
    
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
    for(int i=0; i<16; i++) miscellaneous[i] = other.miscellaneous[i];
    
    scriptcoldet = other.scriptcoldet;
}

sprite::sprite(fix X,fix Y,int T,int CS,int F,int Clk,int Yofs):
    x(X),y(Y),tile(T),cs(CS),flip(F),clk(Clk),yofs(Yofs)
{
    uid = uid_lazy ? 0 : getNextUID();
    q30_spawn_spr = -1;
    q30_spawn_clk = q30_spawn_frm = 0;
    fakez = fakefall = 0;
    hxsz=hysz=16;
    hxofs=hyofs=xofs=0;
    txsz=1;
    tysz=1;
    id=-1;
    dir=down;
    angular=canfreeze=false;
    extend=0;
    
    /*for(int i=0;i<8;i++)
    {
      if(i<2) a[i]=0;
      d[i]=0;
    }
    scriptflag=0;
    pc=0;
    sp=0;
    ffcref=0;
    doscript=1;*/
    //itemclass=0;
    for(int i=0; i<16; i++) miscellaneous[i] = 0;
    
    scriptcoldet = 1;
    
    //scriptData.Clear();
    /*ewpnclass=0;
    lwpnclass=0;
    guyclass=0;*/ //Not implemented
    /*ewpnref=0;
    lwpnref=0;
    guyref=0;
    itemref=0;*/
    drawstyle=0;
    lasthitclk=0;
    lasthit=0;
    angle=0;
    hzsz=1;
    misc=0;
    c_clk=0;
    shadowtile=0;
}

void (*q30_sprite_destroy_hook)(long) = NULL;

// 2.55+ quests only (the script engine installs this): what a script has set a sprite to draw as.
void (*q30_sprite_appearance_hook)(sprite *, int *, int *, fix *) = NULL;

// 2.55+ quests only (the player's q30_triggers.cpp installs these, ZQuest never does): draws a
// sprite a script has rotated, scaled or quarter-turned, returning true if it did; and moves or
// swaps the tile of a sprite's shadow.
bool (*q30_sprite_draw_hook)(sprite *, BITMAP *, int, int) = NULL;
int q30_draw_base_flip = 0;     // (for the hook: the drawn sprite's own flip, under a script's)
void (*q30_sprite_shadow_hook)(sprite *, int *, int *, int *, int *, int *) = NULL;

// 2.55+ quests only (q30_triggers.cpp installs it): a sprite taking part in a switch hook
// switch (the hook, the enemy or item being switched) flickers or rises with Link: -1 when it
// isn't drawn this frame, else how far up it is drawn.
int (*q30_sprite_switch_hook)(const sprite *) = NULL;

// A 3.0 scrolling region's camera while draw_screen draws the playfield's sprites (set by
// q30_regions.cpp; 0 otherwise, always for 2.53 quests and in ZQuest).
int q30_draw_cam_x = 0, q30_draw_cam_y = 0;

namespace
{
    // Holds a sprite's script-set appearance for one draw, then puts its own back.
    class Q30DrawScope
    {
        sprite *s;
        int tile, flip;
        fix yofs;
    public:
        bool hidden;
        Q30DrawScope(sprite *spr) : s(spr), tile(spr->tile), flip(spr->flip), yofs(spr->yofs), hidden(false)
        {
            if(q30_sprite_appearance_hook)
                q30_sprite_appearance_hook(s, &s->tile, &s->flip, &s->yofs);

            if(q30_sprite_switch_hook)
            {
                const int rise = q30_sprite_switch_hook(s);

                if(rise < 0)
                    hidden = true;
                else
                    s->yofs -= rise;
            }
        }
        int own_flip() const { return flip; }
        ~Q30DrawScope()
        {
            s->tile = tile;
            s->flip = flip;
            s->yofs = yofs;
        }
    };
}

sprite::~sprite()
{
    if(q30_sprite_destroy_hook)
        q30_sprite_destroy_hook(uid);

}

static long sprite_nextid = 0;
static long sprite_sideid = -1;
bool sprite::uid_lazy = false;
bool sprite::uid_side = false;

long sprite::getNextUID()
{
    if(uid_lazy && uid_side)
        return sprite_sideid--;
    return sprite_nextid++;
}

void sprite::q30_uids_start(bool newer, sprite *hero)
{
    uid_lazy = newer;

    if(newer)
    {
        sprite_nextid = 2;      // upstream's reset_uid_counter
        sprite_sideid = -1;
        hero->uid = 1;
    }
}

void sprite::draw2(BITMAP *)                            // top layer for special needs
{
}

void sprite::drawcloaked2(BITMAP *)                     // top layer for special needs
{
}

bool sprite::animate(int)
{
    ++c_clk;
    return false;
}
// 2.55/3.0 quests: upstream draws a sprite at its position to the nearest pixel (zfix::getInt,
// halves away from 0), where 2.53 cuts the fraction off. Their sprites stop on fractions of a
// pixel all the time (Link's 1.5 pixel step, the swim steps), so it shows.
extern word quest_header_zelda_version;     // qst.cpp

// Drawing a 3.0 scrolling region (q30_regions.cpp sets it around the play field's sprites): there
// upstream's x and y are region-wide, never below 0, so a half rounds up, also where this screen's
// own coordinates are below 0 (a sprite on a screen left of or above the current one).
bool q30_draw_region_round = false;

static inline int q30_sprite_pixel(fix f, bool region_axis = false)
{
    if(quest_header_zelda_version < 0x255)
        return f.v>>16;

    if(region_axis && q30_draw_region_round)
        return (int)((f.v + 32768) >> 16);

    int r = f.v / 65536, rem = f.v % 65536;

    if(rem >= 32768)
        ++r;
    else if(rem <= -32768)
        --r;

    return r;
}

// Whether real_x's pixel to the right for directions 9 and 13 applies. 2.53 gives it to positions with
// a fraction; 2.55/3.0 test the same 16 bits of zfix's value, which counts 1/10000ths, so there
// whole pixels get it as well.
static inline bool q30_sprite_nudge(fix f)
{
    if(quest_header_zelda_version < 0x255)
        return (f.v&0xFFFF) != 0;

    return ((int)floor(double(f) * 10000.0 + 0.5) & 0xFFFF) != 0;
}

int sprite::real_x(fix fx)
{
    int rx=q30_sprite_pixel(fx, true);
    
    switch(dir)
    {
    case 9:
    case 13:
        if(q30_sprite_nudge(fx))
            ++rx;
            
        break;
    }
    
    return rx;
}

int sprite::real_y(fix fy)
{
    return q30_sprite_pixel(fy, true);
}

int sprite::real_z(fix fz)
{
    return q30_sprite_pixel(fz);
}

bool sprite::hit(sprite *s)
{
    if(!(scriptcoldet&1)) return false;
    
    if(id<0 || s->id<0 || clk<0) return false;
    
    if(halt)
    {
    }
    
    return hit(s->x+s->hxofs,s->y+s->hyofs-s->q30_fz(),s->z+s->zofs,s->hxsz,s->hysz,s->hzsz);
}

bool sprite::hit(int tx,int ty,int tz,int txsz2,int tysz2,int tzsz2)
{
    if(!(scriptcoldet&1)) return false;
    
    if(id<0 || clk<0) return false;
    
    return tx+txsz2>x+hxofs &&
           ty+tysz2>y+hyofs-q30_fz() &&
           tz+tzsz2>z+zofs &&
           
           tx<x+hxofs+hxsz &&
           ty<y+hyofs+hysz-q30_fz() &&
           tz<z+zofs+hzsz;
}

int sprite::hitdir(int tx,int ty,int txsz2,int tysz2,int dir2)
{
    if(!(scriptcoldet&1)) return 0xFF;
    
    int cx1=x+hxofs+(hxsz>>1);
    int cy1=y+hyofs+(hysz>>1)-q30_fz();
    int cx2=tx+(txsz2>>1);
    int cy2=ty+(tysz2>>1);
    
    if(dir2>=left && abs(cy1-cy2)<=8)
        return (cx2-cx1<0)?left:right;
        
    return (cy2-cy1<0)?up:down;
}

#ifdef ZC_PLAYER_BUILD
// 2.55/3.0: a place upstream's zfix can hold (1/10000ths), so steps like 1.37 don't add up to
// something else in 2.53's 1/65536ths
static fix q30_on_grid(fix f)
{
    return fix(floor(double(f) * 10000.0 + 0.5) / 10000.0);
}
#endif

void sprite::move(fix dx,fix dy)
{
    x+=dx;
    y+=dy;

#ifdef ZC_PLAYER_BUILD
    if(q30_active())
    {
        x = q30_on_grid(x);
        y = q30_on_grid(y);
    }
#endif
}

// 2.55/3.0: upstream's zfix product of an angular move's cosine or sine and its step: the trig
// value kept to four decimals and the product cut to four, both toward zero (2.53's fix rounds).
// Player only: ZQuest compiles sprite.cpp too, and q30_active() is a player function.
#ifdef ZC_PLAYER_BUILD
static fix q30_trig_step(double t, fix s)
{
    const int64_t sv = (int64_t)floor(double(s) * 10000.0 + 0.5);
    const int64_t tv = (int64_t)(t * 10000.0);
    return fix(double(sv * tv / 10000) / 10000.0);
}
#endif

void sprite::move(fix s)
{
#ifdef ZC_PLAYER_BUILD
    if(angular && q30_active())
    {
        x += q30_trig_step(zc_cos(angle), s);
        y += q30_trig_step(zc_sin(angle), s);
        x = q30_on_grid(x);
        y = q30_on_grid(y);
        return;
    }
#endif

    if(angular)
    {
        x += zc_cos(angle)*s;
        y += zc_sin(angle)*s;
        return;
    }
    
    switch(dir)
    {
    case 8:
    case up:
        y-=s;
        break;
        
    case 12:
    case down:
        y+=s;
        break;
        
    case 14:
    case left:
        x-=s;
        break;
        
    case 10:
    case right:
        x+=s;
        break;
        
    case 15:
    case l_up:
        x-=s;
        y-=s;
        break;
        
    case 9:
    case r_up:
        x+=s;
        y-=s;
        break;
        
    case 13:
    case l_down:
        x-=s;
        y+=s;
        break;
        
    case 11:
    case r_down:
        x+=s;
        y+=s;
        break;
        
    case -1:
        break;
    }

#ifdef ZC_PLAYER_BUILD
    if(q30_active())
    {
        x = q30_on_grid(x);
        y = q30_on_grid(y);
    }
#endif
}

void sprite::draw(BITMAP* dest)
{
    if(!show_sprites)
    {
        return;
    }

    Q30DrawScope q30_scope(this);

    if(q30_scope.hidden)
        return;

    int sx = real_x(x+xofs) - q30_draw_cam_x;      // (a scrolling region's camera; 0 otherwise)
    int sy = real_y(y+yofs)-real_z(z+zofs) - q30_draw_cam_y;

    if(id<0)
        return;
        
    int e = extend>=3 ? 3 : extend;

    q30_draw_base_flip = q30_scope.own_flip();

    if(q30_sprite_draw_hook && clk>=0 && q30_sprite_draw_hook(this, dest, sx, sy))
        return;

    if(clk>=0)
    {
        switch(e)
        {
            BITMAP *temp;

        case 1:
            temp = create_bitmap_ex(8,16,32);
            blit(dest, temp, sx, sy-16, 0, 0, 16, 32);
            
            if(drawstyle==0 || drawstyle==3)
            {
                overtile16(temp,tile-TILES_PER_ROW,0,0,cs,flip);
                overtile16(temp,tile,0,16,cs,flip);
            }
            
            if(drawstyle==1)
            {
                overtiletranslucent16(temp,tile-TILES_PER_ROW,0,0,cs,flip,128);
                overtiletranslucent16(temp,tile,0,16,cs,flip,128);
            }
            
            if(drawstyle==2)
            {
                overtilecloaked16(temp,tile-TILES_PER_ROW,0,0,flip);
                overtilecloaked16(temp,tile,0,16,flip);
            }
            
            masked_blit(temp, dest, 0, 0, sx, sy-16, 16, 32);
            destroy_bitmap(temp);
            break;
            
        case 2:
            temp = create_bitmap_ex(8,48,32);
            blit(dest, temp, sx-16, sy-16, 0, 0, 48, 32);
            
            if(drawstyle==0 || drawstyle==3)
            {
                overtile16(temp,tile-TILES_PER_ROW,16,0,cs,flip);
                overtile16(temp,tile-TILES_PER_ROW-(flip?-1:1),0,0,cs,flip);
                overtile16(temp,tile-TILES_PER_ROW+(flip?-1:1),32,0,cs,flip);
                overtile16(temp,tile,16,16,cs,flip);
                overtile16(temp,tile-(flip?-1:1),0,16,cs,flip);
                overtile16(temp,tile+(flip?-1:1),32,16,cs,flip);
            }
            
            if(drawstyle==1)
            {
                overtiletranslucent16(temp,tile-TILES_PER_ROW,16,0,cs,flip,128);
                overtiletranslucent16(temp,tile-TILES_PER_ROW-(flip?-1:1),0,0,cs,flip,128);
                overtiletranslucent16(temp,tile-TILES_PER_ROW+(flip?-1:1),32,0,cs,flip,128);
                overtiletranslucent16(temp,tile,16,16,cs,flip,128);
                overtiletranslucent16(temp,tile-(flip?-1:1),0,16,cs,flip,128);
                overtiletranslucent16(temp,tile+(flip?-1:1),32,16,cs,flip,128);
            }
            
            if(drawstyle==2)
            {
                overtilecloaked16(temp,tile-TILES_PER_ROW,16,0,flip);
                overtilecloaked16(temp,tile-TILES_PER_ROW-(flip?-1:1),0,0,flip);
                overtilecloaked16(temp,tile-TILES_PER_ROW+(flip?-1:1),32,0,flip);
                overtilecloaked16(temp,tile,16,16,flip);
                overtilecloaked16(temp,tile-(flip?-1:1),0,16,flip);
                overtilecloaked16(temp,tile+(flip?-1:1),32,16,flip);
            }
            
            masked_blit(temp, dest, 8, 0, sx-8, sy-16, 32, 32);
            destroy_bitmap(temp);
            break;
            
        case 3:
        {
            int tileToDraw;
            
            switch(flip)
            {
            case 1:
                for(int i=0; i<tysz; i++)
                {
                    for(int j=txsz-1; j>=0; j--)
                    {
                        tileToDraw=tile+(i*TILES_PER_ROW)+j;
                        
                        if(tileToDraw%TILES_PER_ROW<j) // Wrapped around
                            tileToDraw+=TILES_PER_ROW*(tysz-1);
                            
                        if(drawstyle==0 || drawstyle==3) overtile16(dest,tileToDraw,sx+(txsz-j-1)*16,sy+i*16,cs,flip);
                        else if(drawstyle==1) overtiletranslucent16(dest,tileToDraw,sx+(txsz-j-1)*16,sy+i*16,cs,flip,128);
                        else if(drawstyle==2) overtilecloaked16(dest,tileToDraw,sx+(txsz-j-1)*16,sy+i*16,flip);
                    }
                }
                
                break;
                
            case 2:
                for(int i=tysz-1; i>=0; i--)
                {
                    for(int j=0; j<txsz; j++)
                    {
                        tileToDraw=tile+(i*TILES_PER_ROW)+j;
                        
                        if(tileToDraw%TILES_PER_ROW<j)
                            tileToDraw+=TILES_PER_ROW*(tysz-1);
                            
                        if(drawstyle==0 || drawstyle==3) overtile16(dest,tileToDraw,sx+j*16,sy+(tysz-i-1)*16,cs,flip);
                        else if(drawstyle==1) overtiletranslucent16(dest,tileToDraw,sx+j*16,sy+(tysz-i-1)*16,cs,flip,128);
                        else if(drawstyle==2) overtilecloaked16(dest,tileToDraw,sx+j*16,sy+(tysz-i-1)*16,flip);
                    }
                }
                
                break;
                
            case 3:
                for(int i=tysz-1; i>=0; i--)
                {
                    for(int j=txsz-1; j>=0; j--)
                    {
                        tileToDraw=tile+(i*TILES_PER_ROW)+j;
                        
                        if(tileToDraw%TILES_PER_ROW<j)
                            tileToDraw+=TILES_PER_ROW*(tysz-1);
                            
                        if(drawstyle==0 || drawstyle==3) overtile16(dest,tileToDraw,sx+(txsz-j-1)*16,sy+(tysz-i-1)*16,cs,flip);
                        else if(drawstyle==1) overtiletranslucent16(dest,tileToDraw,sx+(txsz-j-1)*16,sy+(tysz-i-1)*16,cs,flip,128);
                        else if(drawstyle==2) overtilecloaked16(dest,tileToDraw,sx+(txsz-j-1)*16,sy+(tysz-i-1)*16,flip);
                    }
                }
                
                break;
                
            case 0:
                for(int i=0; i<tysz; i++)
                {
                    for(int j=0; j<txsz; j++)
                    {
                        tileToDraw=tile+(i*TILES_PER_ROW)+j;
                        
                        if(tileToDraw%TILES_PER_ROW<j)
                            tileToDraw+=TILES_PER_ROW*(tysz-1);
                            
                        if(drawstyle==0 || drawstyle==3) overtile16(dest,tileToDraw,sx+j*16,sy+i*16,cs,flip);
                        else if(drawstyle==1) overtiletranslucent16(dest,tileToDraw,sx+j*16,sy+i*16,cs,flip,128);
                        else if(drawstyle==2) overtilecloaked16(dest,tileToDraw,sx+j*16,sy+i*16,flip);
                    }
                }
                
                break;
            }
            
            case 0:
            default:
                if(drawstyle==0 || drawstyle==3)
                    overtile16(dest,tile,sx,sy,cs,flip);
                else if(drawstyle==1)
                    overtiletranslucent16(dest,tile,sx,sy,cs,flip,128);
                else if(drawstyle==2)
                    overtilecloaked16(dest,tile,sx,sy,flip);
                    
                break;
            }
            break;
        }
    }
    else
    {
        if(e!=3)
        {
            int t  = wpnsbuf[iwSpawn].tile;
            int cs2 = wpnsbuf[iwSpawn].csets&15;
            
            if(q30_spawn_spr >= 0 && q30_spawn_spr < Q30_SPRITES)
            {
                // 2.55/3.0 enemies without qr_HARDCODED_ENEMY_ANIMS (upstream sprite::draw): the
                // enemy's spawn sprite plays once through; clk is held at -2/-1 meanwhile, and the
                // enemy comes the frame after its last frame
                const wpndata &ss = wpnsbuf[q30_spawn_spr];
                t = ss.tile;
                cs2 = ss.csets&15;

                if(clk < -2)
                {
                    q30_spawn_clk = 0;
                    clk = -1;
                }

                if(clk == -1 && q30_spawn_clk > -1)
                {
                    --clk;
                    q30_spawn_frm = q30_spawn_clk / zc_max(ss.speed, 1);

                    if(++q30_spawn_clk >= zc_max(1, ss.frames) * zc_max(1, ss.speed))
                    {
                        q30_spawn_clk = -1;
                        clk = -1;
                    }
                }

                t += q30_spawn_frm;
            }
            else if(BSZ)
            {
                if(clk>=-10) ++t;
                
                if(clk>=-5) ++t;
            }
            else
            {
                if(clk>=-12) ++t;
                
                if(clk>=-6) ++t;
            }
            
            overtile16(dest,t,sx,sy,cs2,0);
        }
        else
        {
            sprite w((fix)sx,(fix)sy,wpnsbuf[extend].tile,wpnsbuf[extend].csets&15,0,0,0);
            w.xofs = xofs;
            w.yofs = yofs;
            w.zofs = zofs;
            w.txsz = txsz;
            w.tysz = tysz;
            w.extend = 3;
            
            if(BSZ)
            {
                if(clk>=-10)
                {
                    if(tile/TILES_PER_ROW==(tile+txsz)/TILES_PER_ROW)
                        w.tile+=txsz;
                    else
                        w.tile+=txsz+(tysz-1)*TILES_PER_ROW;
                }
                
                if(clk>=-5)
                {
                    if(tile/TILES_PER_ROW==(tile+txsz)/TILES_PER_ROW)
                        w.tile+=txsz;
                    else
                        w.tile+=txsz+(tysz-1)*TILES_PER_ROW;
                }
            }
            else
            {
                if(clk>=-12)
                {
                    if(tile/TILES_PER_ROW==(tile+txsz)/TILES_PER_ROW)
                        w.tile+=txsz;
                    else
                        w.tile+=txsz+(tysz-1)*TILES_PER_ROW;
                }
                
                if(clk>=-6)
                {
                    if(tile/TILES_PER_ROW==(tile+txsz)/TILES_PER_ROW)
                        w.tile+=txsz;
                    else
                        w.tile+=txsz+(tysz-1)*TILES_PER_ROW;
                }
            }
            
            w.draw(dest);
        }
    }
    
    if(show_hitboxes && !is_zquest())
        rect(dest,x+hxofs,y+playing_field_offset+hyofs-(z+zofs),x+hxofs+hxsz-1,(y+playing_field_offset+hyofs+hysz-(z+zofs))-1,vc((id+16)%255));
}

void sprite::draw8(BITMAP* dest)
{
    int sx = real_x(x+xofs) - q30_draw_cam_x;      // (a scrolling region's camera; 0 otherwise)
    int sy = real_y(y+yofs)-real_z(z+zofs) - q30_draw_cam_y;
    
    if(id<0)
        return;
        
    if(clk>=0)
    {
        switch(drawstyle)
        {
        case 0:                                               //normal
            overtile8(dest,tile,sx,sy,cs,flip);
            break;
            
        case 1:                                               //phantom
            overtiletranslucent8(dest,tile,sx,sy,cs,flip,128);
            break;
        }
    }
}

void sprite::drawcloaked(BITMAP* dest)
{
    Q30DrawScope q30_scope(this);

    if(q30_scope.hidden)
        return;

    int sx = real_x(x+xofs) - q30_draw_cam_x;      // (a scrolling region's camera; 0 otherwise)
    int sy = real_y(y+yofs)-real_z(z+zofs) - q30_draw_cam_y;
    
    if(id<0)
        return;
        
    if(clk>=0)
    {
        overtilecloaked16(dest,tile,sx,sy,flip);
    }
    else
    {
        int t  = wpnsbuf[iwSpawn].tile;
        int cs2 = wpnsbuf[iwSpawn].csets&15;
        
        if(BSZ)
        {
            if(clk>=-10) ++t;
            
            if(clk>=-5) ++t;
        }
        else
        {
            if(clk>=-12) ++t;
            
            if(clk>=-6) ++t;
        }
        
        overtile16(dest,t,x,sy,cs2,0);
    }
    
    if(get_debug() && key[KEY_O])
        rectfill(dest,x+hxofs,sy+hyofs,x+hxofs+hxsz-1,sy+hyofs+hysz-1,vc(id));
}

void sprite::drawshadow(BITMAP* dest,bool translucent)
{
    if(extend == 4 || shadowtile==0 || id<0)
    {
        return;
    }
    
    int shadowcs = wpnsbuf[iwShadow].csets & 0xFFFF;
    int shadowflip = wpnsbuf[iwShadow].misc & 0xFF;

    int sx = real_x(x+xofs)+(txsz-1)*8 - q30_draw_cam_x;
    int sy = real_y(y+yofs+(tysz-1)*16) - q30_draw_cam_y;
    int stile = shadowtile;

    if(q30_sprite_shadow_hook)
        q30_sprite_shadow_hook(this, &stile, &shadowcs, &shadowflip, &sx, &sy);

    if(clk>=0)
    {
        if(translucent)
        {
            overtiletranslucent16(dest,stile,sx,sy,shadowcs,shadowflip,128);
        }
        else
        {
            overtile16(dest,stile,sx,sy,shadowcs,shadowflip);
        }
    }
}

/***************************************************************************/

/**********************************/
/********** Sprite List ***********/
/**********************************/

#define SLMAX 255

//class enemy;

sprite_list::sprite_list() : count(0), max_count(SLMAX) {}
void sprite_list::clear()
{
    while(count>0) del(0);
    lastUIDRequested=0;
    lastSpriteRequested=0;
}

sprite *sprite_list::spr(int index)
{
    if(index<0 || index>=count)
        return NULL;
        
    return sprites[index];
}

bool sprite_list::swap(int a,int b)
{
    if(a<0 || a>=count || b<0 || b>=count)
        return false;
        
    sprite *c = sprites[a];
    sprites[a] = sprites[b];
    sprites[b] = c;
    containedUIDs[sprites[a]->getUID()] = a;
    containedUIDs[sprites[b]->getUID()] = b;
// checkConsistency();
    return true;
}

bool sprite_list::add(sprite *s)
{
    if(count>=max_count)
    {
        delete s;
        return false;
    }
    
    containedUIDs[s->getUID()] = count;
    sprites[count++]=s;
    //checkConsistency();
    return true;
}

bool sprite_list::remove(sprite *s)
// removes pointer from list but doesn't delete it
{
    if(s==lastSpriteRequested)
    {
        lastUIDRequested=0;
        lastSpriteRequested=0;
    }
    
    map<long, int>::iterator it = containedUIDs.find(s->getUID());
    
    if(it != containedUIDs.end())
        containedUIDs.erase(it);
        
    int j=0;
    
    for(; j<count; j++)
        if(sprites[j] == s)
            goto gotit;
            
    return false;
    
gotit:

    for(int i=j; i<count-1; i++)
    {
        sprites[i]=sprites[i+1];
        containedUIDs[sprites[i]->getUID()] = i;
    }
    
    --count;
    //checkConsistency();
    return true;
}

fix sprite_list::getX(int j)
{
    if((j>=count)||(j<0))
    {
        return (fix)1000000;
    }
    
    return sprites[j]->x;
}

fix sprite_list::getY(int j)
{
    if((j>=count)||(j<0))
    {
        return (fix)1000000;
    }
    
    return sprites[j]->y;
}

int sprite_list::getID(int j)
{
    if((j>=count)||(j<0))
    {
        return -1;
    }
    
    return sprites[j]->id;
}

int sprite_list::getMisc(int j)
{
    if((j>=count)||(j<0))
    {
        return -1;
    }
    
    return sprites[j]->misc;
}

bool sprite_list::del(int j)
{
    if(j<0||j>=count)
        return false;
        
    map<long, int>::iterator it = containedUIDs.find(sprites[j]->getUID());
    
    if(it != containedUIDs.end())
        containedUIDs.erase(it);
    
    if(sprites[j]==lastSpriteRequested)
    {
        lastUIDRequested=0;
        lastSpriteRequested=0;
    }
    
    delete sprites[j];
    
    for(int i=j; i<count-1; i++)
    {
        sprites[i]=sprites[i+1];
        containedUIDs[sprites[i]->getUID()] = i;
    }
    
    --count;
    //checkConsistency();
    return true;
}

void sprite_list::draw(BITMAP* dest,bool lowfirst)
{
    switch(lowfirst)
    {
    case true:
        for(int i=0; i<count; i++)
        {
            sprites[i]->draw(dest);
        }
        
        break;
        
    case false:
        for(int i=count-1; i>=0; i--)
        {
            sprites[i]->draw(dest);
        }
        
        break;
    }
}

void sprite_list::drawshadow(BITMAP* dest,bool translucent, bool lowfirst)
{
    switch(lowfirst)
    {
    case true:
        for(int i=0; i<count; i++)
            sprites[i]->drawshadow(dest,translucent);
            
        break;
        
    case false:
        for(int i=count-1; i>=0; i--)
            sprites[i]->drawshadow(dest,translucent);
            
        break;
    }
}

void sprite_list::draw2(BITMAP* dest,bool lowfirst)
{
    switch(lowfirst)
    {
    case true:
        for(int i=0; i<count; i++)
            sprites[i]->draw2(dest);
            
        break;
        
    case false:
        for(int i=count-1; i>=0; i--)
            sprites[i]->draw2(dest);
            
        break;
    }
}

void sprite_list::drawcloaked2(BITMAP* dest,bool lowfirst)
{
    switch(lowfirst)
    {
    case true:
        for(int i=0; i<count; i++)
            sprites[i]->drawcloaked2(dest);
            
        break;
        
    case false:
    
        for(int i=count-1; i>=0; i--)
            sprites[i]->drawcloaked2(dest);
            
        break;
    }
}

// A 3.0 scrolling region (the player's q30_region_spawn.cpp sets these; NULL in ZQuest): a sprite
// too far from the camera is suspended, or removed, as upstream's viewport ranges have it.
bool (*q30_sprite_frozen_hook)(sprite_list *list, int index) = NULL;
bool (*q30_sprite_despawn_hook)(sprite_list *list, int index) = NULL;
// 2.55/3.0 enemies falling into pits (guys.cpp): phase 0 before a sprite's animation (1: it falls
// instead, 2: it is gone), phase 1 after it. NULL in ZQuest.
int (*q30_sprite_fall_hook)(sprite_list *list, int index, int phase) = NULL;
// The playing field an item must stay near (item::animate): the screen, or the player's region.
int q30_item_field[4] = { 0, 0, 256, 176 };

void sprite_list::animate()
{
    int i=0;
    
    while(i<count)
    {
        if(!(freeze_guys && sprites[i]->canfreeze) && !(q30_sprite_frozen_hook && q30_sprite_frozen_hook(this, i)))
        {
            const int fall = q30_sprite_fall_hook ? q30_sprite_fall_hook(this, i, 0) : 0;

            if(fall == 2 || (fall == 0 && (sprites[i]->animate(i) || (q30_sprite_despawn_hook && q30_sprite_despawn_hook(this, i)))))
            {
                del(i);
                --i;
            }
            else if(fall == 0 && q30_sprite_fall_hook)
                q30_sprite_fall_hook(this, i, 1);
        }
        
        ++i;
    }
}

void sprite_list::check_conveyor()
{
    int i=0;
    
    while(i<count)
    {
        sprites[i]->check_conveyor();
        ++i;
    }
}

int sprite_list::Count()
{
    return count;
}

int sprite_list::hit(sprite *s)
{
    for(int i=0; i<count; i++)
        if(sprites[i]->hit(s))
            return i;
            
    return -1;
}

int sprite_list::hit(int x,int y,int z, int xsize, int ysize, int zsize)
{
    for(int i=0; i<count; i++)
        if(sprites[i]->hit(x,y,z,xsize,ysize,zsize))
            return i;
            
    return -1;
}

// returns the number of sprites with matching id
int sprite_list::idCount(int id, int mask)
{
    int c=0;
    
    for(int i=0; i<count; i++)
    {
        if(((sprites[i]->id)&mask) == (id&mask))
        {
            ++c;
        }
    }
    
    return c;
}

// returns index of first sprite with matching id, -1 if none found
int sprite_list::idFirst(int id, int mask)
{
    for(int i=0; i<count; i++)
    {
        if(((sprites[i]->id)&mask) == (id&mask))
        {
            return i;
        }
    }
    
    return -1;
}

// returns index of last sprite with matching id, -1 if none found
int sprite_list::idLast(int id, int mask)
{
    for(int i=count-1; i>=0; i--)
    {
        if(((sprites[i]->id)&mask) == (id&mask))
        {
            return i;
        }
    }
    
    return -1;
}

// returns the number of sprites with matching id
int sprite_list::idCount(int id)
{
    return idCount(id,0xFFFF);
}

// returns index of first sprite with matching id, -1 if none found
int sprite_list::idFirst(int id)
{
    return idFirst(id,0xFFFF);
}

// returns index of last sprite with matching id, -1 if none found
int sprite_list::idLast(int id)
{
    return idLast(id,0xFFFF);
}

sprite * sprite_list::getByUID(long uid)
{
    if(uid==lastUIDRequested)
        return lastSpriteRequested;
    
    map<long, int>::iterator it = containedUIDs.find(uid);
    
    if(it != containedUIDs.end())
    {
        // Only update cache if requested sprite was found
        lastUIDRequested=uid;
        lastSpriteRequested=spr(it->second);
        return lastSpriteRequested;
    }
        
    return NULL;
}

void sprite_list::checkConsistency()
{
    assert((int)containedUIDs.size() == count);
    assert(lastUIDRequested==0 || containedUIDs.find(lastUIDRequested)!=containedUIDs.end());
    
    for(int i=0; i<count; i++)
        assert(sprites[i] == getByUID(sprites[i]->getUID()));
}

/**********************************/
/********** Moving Block **********/
/**********************************/

movingblock::movingblock() : sprite()
{
    id=1;
}

void movingblock::draw(BITMAP *dest)
{
    if(clk)
    {
        //    sprite::draw(dest);
        overcombo(dest,real_x(x+xofs) - q30_draw_cam_x,real_y(y+yofs) - q30_draw_cam_y,bcombo ,cs);
    }
}

/*** end of sprite.cc ***/

