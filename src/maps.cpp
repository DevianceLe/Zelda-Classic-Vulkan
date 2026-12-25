//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  maps.cc
//
//  Map and screen scrolling stuff for zelda.cc
//
//--------------------------------------------------------

#ifndef __GTHREAD_HIDE_WIN32API
#define __GTHREAD_HIDE_WIN32API 1
#endif                            //prevent indirectly including windows.h

#include "precompiled.h" //always first

#include <string.h>
#include <assert.h>
#include <math.h>
#include <algorithm>
#include <vector>
#include <deque>
#include <string>

//#include "zc_math.h"
#include "maps.h"
#include "zelda.h"
#include "tiles.h"
#include "sprite.h"
#include "jwin.h"
#include "zsys.h"
#include "subscr.h"
#include "zc_subscr.h"
#include "link.h"
#include "guys.h"
#include "items.h"
#include "ffscript.h"
#include "particles.h"
#include "mem_debug.h"
#include "port/game/q30_triggers.h"
#include "port/game/q30_show.h"
#include "port/game/q30_regions.h"
void q30_markBmap_dmap(int dir, int sc, int dmap);  // zc_subscr.cpp: 2.55/3.0 only
bool q30_msg_blit(BITMAP *dest, int dy, int h);    // q30_msg.cpp: 2.55/3.0 strings, translucent ones too
bool q30_msg_blit_screen(BITMAP *dest, int dy, int h, int stage);  // ... at their draw layer
bool q30_screen_lens_hides(int index, int layer, bool lens);    // (the same place) and the ones the Lens of Truth hides or shows
int q30_screen_hidden_layers(int index, bool script);   // q30_scripts_data.h: a 2.55/3.0 screen's hidden layers
int q30_screen_index(const mapscr *s);          // q30_regions.cpp: which screen this is while drawn, -1 not known (2.53 quests: always)
static mapscr *q30_layer_draws_only = NULL;   // do_layer: this screen's script drawing on the layer without its combos


#define EPSILON 0.01 // Define your own tolerance
#define FLOAT_EQ(x,v) (((v - EPSILON) < x) && (x <( v + EPSILON)))
#define DegtoFix(d)     ((d)*0.71111111)


//MSVC does not provide a log2 funcion in <cmath>
// adjust version number as needed. MSVC 2015 (1900) does *not* need these functions
#if defined(_MSC_VER) && _MSC_VER < 1900
double log2(double n)
{
    return log(n) / log(2.0);
}
float log2(float n)
{
    return log(n) / log(2.f);
}
#endif


FONT *get_zc_font(int index);

extern sprite_list  guys, items, Ewpns, Lwpns, Sitems, chainlinks, decorations, particles;
extern movingblock mblock2;                                 //mblock[4]?
extern zinitdata zinit;
extern LinkClass Link;
int current_ffcombo=-1;

// FFC changer state, one per FFC slot (up to 2.55/3.0's 128; loadscr resets every one)
short ffposx[Q30_MAXFFCS]= {-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,
                   -1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000
                  };
short ffposy[Q30_MAXFFCS]= {-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,
                   -1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000,-1000
                  };
long ffprvx[Q30_MAXFFCS]= {-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,
                  -10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000
                 };
long ffprvy[Q30_MAXFFCS]= {-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,
                  -10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000,-10000000
                 };




void Z_message_d(const char *format,...)
{
#ifdef _DEBUG
    char buf[512];
    va_list ap;
    va_start(ap, format);
    vsprintf(buf, format, ap);
    va_end(ap);
    
    al_trace("%s",buf);
#else
    format=format;
#endif
}



//bool draw_screen_clip_rect_show_link=true;
//bool draw_screen_clip_rect_show_guys=false;
bool checktrigger=false;

void debugging_box(int x1, int y1, int x2, int y2)
{
    //reference/optimization: the start of the unused drawing command index can now be queried. -Gleeok
    int index = script_drawing_commands.GetNext();
    
    if(index < 0)
        return;
        
    int *sdci = &script_drawing_commands[index][0];
    
    sdci[0] = RECTR;
    sdci[1] = 30000;
    sdci[2] = x1*10000;
    sdci[3] = y1*10000;
    sdci[4] = x2*10000;
    sdci[5] = y2*10000;
    sdci[6] = 10000;
    sdci[7] = 10000;
    sdci[8] = 0;
    sdci[9] = 0;
    sdci[10] = 0;
    sdci[11] = 10000;
    sdci[12] = 1280000;
}

void clear_dmap(word i)
{
    memset(&DMaps[i],0,sizeof(dmap));
}

void clear_dmaps()
{
    for(int i=0; i<MAXDMAPS; i++)
    {
        clear_dmap(i);
    }
}

int isdungeon(int dmap, int scr) // The arg is only used by loadscr2 and loadscr
{
    if(scr < 0) scr=currscr;
    
    if(dmap < 0) dmap = currdmap;
    
    // dungeons can have any dlevel above 0
    if((DMaps[dmap].type&dmfTYPE) == dmDNGN)
    {
        if(TheMaps[(currmap*MAPSCRS)+scr].flags6&fCAVEROOM)
            return 0;
            
        return 1;
    }
    
    // dlevels that aren't dungeons are caves
    if(TheMaps[(currmap*MAPSCRS)+scr].flags6&fDUNGEONROOM)
        return 1;
        
    return 0;
}

int MAPCOMBO(int x,int y)
{
    //extend combos outwards if out of bounds -DD
    x = vbound(x, 0, (16*16)-1);
    y = vbound(y, 0, (11*16)-1);
    int combo = COMBOPOS(x,y);
    
    if(combo>175 || combo < 0)
        return 0;
        
    return tmpscr->data[combo];                               // entire combo code
}

// True if the FFC covers x, y and is not ethereal or a changer.
// Used by MAPFFCOMBO(), MAPFFCOMBOFLAG, and getFFCAt().
inline bool ffcIsAt(int index, int x, int y)
{
    int fx=q30_ffc_px(tmpscr->ffx[index]);   // (2.55/3.0: rounded, upstream's getInt)
    if(x<fx || x>fx+(tmpscr->ffwidth[index]&63)) // FFC sizes are weird.
        return false;
    
    int fy=q30_ffc_px(tmpscr->ffy[index]);
    if(y<fy || y>fy+(tmpscr->ffheight[index]&63))
        return false;
    
    if((tmpscr->ffflags[index]&(ffCHANGER|ffETHEREAL))!=0)
        return false;
    
    return true;
}

int MAPFFCOMBO(int x,int y)
{
    for(int i=0; i<tmpscr->ffc_count(); i++)
    {
        if(ffcIsAt(i, x, y))
            return tmpscr->ffdata[i];
    }

    // a 3.0 scrolling region: an FFC of another screen of it may be here (q30_regions.h); 0 else
    return q30_region_ffcombo_at(x, y);
}

int MAPCSET(int x,int y)
{
    if(x<0 || x>255 || y<0 || y>175)
        return 0;
        
    int combo = COMBOPOS(x,y);
    return tmpscr->cset[combo];                               // entire combo code
}

int MAPFLAG(int x,int y)
{
    if(x<0 || x>255 || y<0 || y>175)
        return 0;
        
    int combo = COMBOPOS(x,y);
    return tmpscr->sflag[combo];                              // flag
}

int COMBOTYPE(int x,int y)
{
    return combobuf[MAPCOMBO(x,y)].type;
}

int FFCOMBOTYPE(int x,int y)
{
    return combobuf[MAPFFCOMBO(x,y)].type;
}

int MAPCOMBOFLAG(int x,int y)
{
    if(x<0 || x>255 || y<0 || y>175)
        return 0;
        
    int combo = COMBOPOS(x,y);
    return combobuf[tmpscr->data[combo]].flag;                               // entire combo code
}

int MAPFFCOMBOFLAG(int x,int y)
{
    for(int i=0; i<tmpscr->ffc_count(); i++)
    {
        if(ffcIsAt(i, x, y))
        {
            current_ffcombo = i;
            return combobuf[tmpscr->ffdata[i]].flag;
        }
    }
    
    current_ffcombo=-1;
    return 0;
}

int getFFCAt(int x, int y)
{
    for(int i=0; i<tmpscr->ffc_count(); i++)
    {
        if(ffcIsAt(i, x, y))
            return i;
    }
    
    return -1;
}

int MAPCOMBO2(int layer,int x,int y)
{
    if(layer<=-1) return MAPCOMBO(x,y);
    
    if(tmpscr2[layer].data.empty()) return 0;
    
    if(tmpscr2[layer].valid==0) return 0;
    
    int combo = COMBOPOS(x,y);
    
    if(combo>175 || combo < 0)
        return 0;
        
    return tmpscr2[layer].data[combo];                        // entire combo code
}

int MAPCSET2(int layer,int x,int y)
{
    if(layer==-1) return MAPCSET(x,y);
    
    if(tmpscr2[layer].cset.empty()) return 0;
    
    if(tmpscr2[layer].valid==0) return 0;
    
    int combo = COMBOPOS(x,y);
    
    if(combo>175 || combo < 0)
        return 0;
        
    return tmpscr2[layer].cset[combo];                        // entire combo code
}

int MAPFLAG2(int layer,int x,int y)
{
    if(layer==-1) return MAPFLAG(x,y);
    
    // 2.55/3.0 without qr_BUGGED_LAYERED_FLAGS: none past the screen's edge (2.53 finds the next row's)
    if((x<0 || x>255 || y<0 || y>175) && !q30_version_rule(402)) return 0;
    
    if(tmpscr2[layer].sflag.empty()) return 0;
    
    if(tmpscr2[layer].valid==0) return 0;
    
    int combo = COMBOPOS(x,y);
    
    if(combo>175 || combo < 0)
        return 0;
        
    return tmpscr2[layer].sflag[combo];                       // flag
}

int COMBOTYPE2(int layer,int x,int y)
{
    if(layer==-1) return COMBOTYPE(x,y);
    
    if(tmpscr2[layer].valid==0)
    {
        return 0;
    }
    
    return combobuf[MAPCOMBO2(layer,x,y)].type;
}

int MAPCOMBOFLAG2(int layer,int x,int y)
{
    if(layer==-1) return MAPCOMBOFLAG(x,y);
    
    if(tmpscr2[layer].data.empty()) return 0;
    
    if(tmpscr2[layer].valid==0) return 0;
    
    int combo = COMBOPOS(x,y);
    
    if(combo>175 || combo < 0)
        return 0;
        
    return combobuf[tmpscr2[layer].data[combo]].flag;                        // entire combo code
}

void setmapflag(int flag)
{
    setmapflag((currmap*MAPSCRSNORMAL)+homescr,flag);
}

const char *screenstate_string[15] =
{
    "Door Up", "Door Down", "Door Left", "Door Right", "Item", "Special Item", "No Return",
    "Temporary No Return", "Lock Blocks", "Boss Lock Blocks", "Treasure Chests", "Locked Chests",
    "Boss Locked Chests", "Secrets", "Visited"
};

// The event log's name for a state flag ("<Unknown>" for none, or past the 15 named ones)
static const char *screenstate_name(int flag)
{
    const int i = flag > 0 ? (int)log2((float)flag) : -1;
    return (i >= 0 && i < 15) ? screenstate_string[i] : "<Unknown>";
}

void eventlog_mapflag_line(word* g, word flag, int ss_s_index)
{
    if((*g)&flag)
    {
        (*g)&=~flag;
        Z_eventlog("%s%s", screenstate_string[ss_s_index], (*g)!=0 ? ", " : "");
    }
}

void eventlog_mapflags()
{
    word g = game->maps[(currmap*MAPSCRSNORMAL)+homescr] &0x3FFF;
    word g2 = g;
    Z_eventlog("Screen (%d, %02x) %s", currmap+1, homescr, (g2) != 0 ? "[":"");
    // Print them in order of importance.
    eventlog_mapflag_line(&g, mSECRET,13);
    eventlog_mapflag_line(&g, mITEM,4);
    eventlog_mapflag_line(&g, mBELOW,5);
    eventlog_mapflag_line(&g, mLOCKBLOCK,8);
    eventlog_mapflag_line(&g, mBOSSLOCKBLOCK,9);
    eventlog_mapflag_line(&g, mCHEST,10);
    eventlog_mapflag_line(&g, mLOCKEDCHEST,11);
    eventlog_mapflag_line(&g, mBOSSCHEST,12);
    eventlog_mapflag_line(&g, mDOOR_UP,0);
    eventlog_mapflag_line(&g, mDOOR_DOWN,1);
    eventlog_mapflag_line(&g, mDOOR_LEFT,2);
    eventlog_mapflag_line(&g, mDOOR_RIGHT,3);
    eventlog_mapflag_line(&g, mNEVERRET,6);
    eventlog_mapflag_line(&g, mTMPNORET,7);
    Z_eventlog("%s\n",g2 != 0 ? "]":"");
}

dword q30_screen_states(int mi);                // q30_triggers.cpp: with upstream's 17th state, mNO_ENEMIES_RETURN
void q30_no_enemies_return(int mi, bool on);    // q30_scripts_data.h: sets or clears it

// set specific flag
void setmapflag(int mi2, int flag)
{
    if(flag == 0x10000 && q30_active())
    {
        q30_no_enemies_return(mi2, true);
        return;
    }

    byte cscr = mi2&((1<<7)-1);
    byte cmap = (mi2>>7);
    char buf[20];
    sprintf(buf,"Screen (%d, %02X)",cmap+1,cscr);
    
    game->maps[mi2] |= flag;
    Z_eventlog("%s's State was set: %s\n",
               mi2 != (currmap*MAPSCRSNORMAL)+homescr ? buf : "Current screen",
               screenstate_name(flag));
               
    if(flag==mSECRET||flag==mITEM||flag==mBELOW||flag==mLOCKBLOCK||
            flag==mBOSSLOCKBLOCK||flag==mCHEST||flag==mBOSSCHEST||flag==mLOCKEDCHEST)
    {
        byte nmap=TheMaps[((cmap)*MAPSCRS)+cscr].nextmap;
        byte nscr=TheMaps[((cmap)*MAPSCRS)+cscr].nextscr;
        
        std::vector<int> done;
        bool looped = (nmap==cmap+1 && nscr==cscr);
        
        // A carryover to a map a 2.55/3.0 quest doesn't have stops before it (upstream
        // 53e0c56d2, 2.55.18 / 3.0); for 2.53 quests the break below stops after it.
        while((nmap!=0) && !(q30_active() && nmap>map_count) && !looped && !(nscr>=128))
        {
            if((tmpscr->nocarry&flag)!=flag)
            {
                Z_eventlog("State change carried over to (%d, %02X)\n",nmap,nscr);
                game->maps[((nmap-1)<<7)+nscr] |= flag;
            }

            cmap=nmap;
            cscr=nscr;

            if(cmap>map_count) // A carry-over to a map this quest doesn't have
                break;

            nmap=TheMaps[((cmap-1)*MAPSCRS)+cscr].nextmap;
            nscr=TheMaps[((cmap-1)*MAPSCRS)+cscr].nextscr;
            
            for(std::vector<int>::iterator it = done.begin(); it != done.end(); it++)
            {
                if(*it == ((nmap-1)<<7)+nscr)
                    looped = true;
            }
            
            done.push_back(((nmap-1)<<7)+nscr);
        }
    }
}

void unsetmapflag(int flag)
{
    unsetmapflag((currmap*MAPSCRSNORMAL)+homescr,flag);
}

void unsetmapflag(int mi2, int flag, bool anyflag)
{
    if(flag == 0x10000 && q30_active())
    {
        q30_no_enemies_return(mi2, false);
        return;
    }

    if(anyflag)
        game->maps[mi2] &= ~flag;
    else if(flag==mITEM || flag==mBELOW)
    {
        if(!(tmpscr->flags4&fNOITEMRESET))
            game->maps[mi2] &= ~flag;
    }
    else game->maps[(currmap*MAPSCRSNORMAL)+homescr] &= ~flag;
    
    byte cscr = mi2&((1<<7)-1);
    byte cmap = (mi2>>7);
    char buf[20];
    sprintf(buf,"Screen (%d, %02X)",cmap+1,cscr);
    
    Z_eventlog("%s's State was unset: %s\n",
               mi2 != (currmap*MAPSCRSNORMAL)+homescr ? buf : "Current screen",
               screenstate_name(flag));
               
    if(flag==mSECRET||flag==mITEM||flag==mBELOW||flag==mLOCKBLOCK||
            flag==mBOSSLOCKBLOCK||flag==mCHEST||flag==mBOSSCHEST||flag==mLOCKEDCHEST)
    {
        byte nmap=TheMaps[((cmap)*MAPSCRS)+cscr].nextmap;
        byte nscr=TheMaps[((cmap)*MAPSCRS)+cscr].nextscr;
        
        std::vector<int> done;
        bool looped = (nmap==cmap+1 && nscr==cscr);
        
        // A carryover to a map a 2.55/3.0 quest doesn't have stops before it (upstream
        // 53e0c56d2, 2.55.18 / 3.0); for 2.53 quests the break below stops after it.
        while((nmap!=0) && !(q30_active() && nmap>map_count) && !looped && !(nscr>=128))
        {
            if((tmpscr->nocarry&flag)!=flag)
            {
                Z_eventlog("State change carried over to (%d, %02X)\n",nmap,nscr);
                game->maps[((nmap-1)<<7)+nscr] &= ~flag;
            }

            cmap=nmap;
            cscr=nscr;

            if(cmap>map_count) // A carry-over to a map this quest doesn't have
                break;

            nmap=TheMaps[((cmap-1)*MAPSCRS)+cscr].nextmap;
            nscr=TheMaps[((cmap-1)*MAPSCRS)+cscr].nextscr;
            
            for(std::vector<int>::iterator it = done.begin(); it != done.end(); it++)
            {
                if(*it == ((nmap-1)<<7)+nscr)
                    looped = true;
            }
            
            done.push_back(((nmap-1)<<7)+nscr);
        }
    }
}

bool getmapflag(int flag)
{
    if(flag == 0x10000 && q30_active())
        return (q30_screen_states((currmap*MAPSCRSNORMAL)+homescr) & flag) != 0;

    return (game->maps[(currmap*MAPSCRSNORMAL)+homescr] & flag) != 0;
}

int WARPCODE(int dmap,int scr,int dw)
// returns: -1 = not a warp screen
//          0+ = warp screen code ( high byte=dmap, low byte=scr )
{
    mapscr *s = &TheMaps[DMaps[dmap].map*MAPSCRS+scr];
    
    if(s->room!=rWARP)
        return -1;
        
    int ring=s->catchall;
    
    // 2.55/3.0, as upstream (aa30a0f29): a quest or script can set the catchall to anything.
    if(q30_active() && unsigned(ring) >= 9)
        return -2;
        
    int size=QMisc.warp[ring].size;
    
    if(size==0)
        return -2;
        
    int index=-1;
    
    for(int i=0; i<size; i++)
        if(dmap==QMisc.warp[ring].dmap[i] && scr==
                (QMisc.warp[ring].scr[i] + DMaps[dmap].xoff))
            index=i;
            
    if(index==-1)
        return -3;
        
    index = (index+dw)%size;
    return (QMisc.warp[ring].dmap[index] << 8) + QMisc.warp[ring].scr[index];
}

static int newdata[176];
static int newcset[176];
static int newdata2[176];
static int newcset2[176];
static bool restartanim[MAXCOMBOS];
static bool restartanim2[MAXCOMBOS];
static void update_screen_combo_cycling(int);
bool q30_combo_should_cycle(int cid);       // tiles.cpp (2.55/3.0: upstream's newcombo::should_cycle)
void q30_combo_reset_animation(int cid);    // (and newcombo::reset_animation)

// 2.55/3.0 (upstream's update_combo_cycling): a combo with AF_CYCLEUNDERCOMBO (0x10) cycles to the
// screen's under combo and cset, one with AF_CYCLENOCSET (0x04) keeps its cset (-1)
static void q30_cycle_target(const mapscr *scr, int x, int &data, int &cset)
{
    const bool under = (combobuf[x].animflags & 0x10) != 0;

    data = under ? scr->undercombo : combobuf[x].nextcombo;

    if(combobuf[x].animflags & 0x04)
        cset = -1;
    else
        cset = under ? scr->undercset : combobuf[x].nextcset;
}

void update_combo_cycling()
{
    static bool initialized=false;
    
    // Just a simple bit of optimization
    if(!initialized)
    {
        for(int i=0; i<176; i++)
        {
            newdata[i]=-1;
            newcset[i]=-1;
            newdata2[i]=-1;
            newcset2[i]=-1;
        }
        
        memset(restartanim, 0, MAXCOMBOS);
        memset(restartanim2, 0, MAXCOMBOS);
        initialized=true;
    }

    // In a 3.0 scrolling region the combos of every screen of it cycle (q30_regions.h); anywhere
    // else this screen's, as before. The animations they restart restart once, below.
    if(!q30_region_each_screen(Q30_EACH_COMBO_CYCLE, update_screen_combo_cycling, 0))
        update_screen_combo_cycling(0);

    for(int i=0; i<MAXCOMBOS; i++)
    {
        if(tiles_newer_combo_flags && (restartanim[i] || restartanim2[i]))
        {
            q30_combo_reset_animation(i);   // (2.55/3.0: frame and clock of its own table)
            restartanim[i]=restartanim2[i]=false;
            continue;
        }

        if(restartanim[i])
        {
            combobuf[i].tile = animated_combo_table[i][1];
            animated_combo_table4[animated_combo_table[i][0]][1]=0;
            restartanim[i]=false;
        }

        if(restartanim2[i])
        {
            combobuf[i].tile = animated_combo_table2[i][1];
            animated_combo_table4[animated_combo_table[i][0]][1]=0;
            restartanim2[i]=false;
        }
    }

    q30_trig_update();
}

// The current screen's combos (its layers' with qr_CMBCYCLELAYERS) and FFCs that finished their
// animation change to their next combo.
static void update_screen_combo_cycling(int)
{
    int x,y;
    
    for(int i=0; i<176; i++)
    {
        x=tmpscr->data[i];
        y=animated_combo_table[x][0];
        
        if(combobuf[x].animflags & AF_FRESH) continue;
        
        //time to restart
        if(tiles_newer_combo_flags ? q30_combo_should_cycle(x) : ((animated_combo_table4[y][1]>=combobuf[x].speed) &&
                (combobuf[x].tile-combobuf[x].frames>=animated_combo_table[x][1]-1) &&
                (combobuf[x].nextcombo!=0)))
        {
            newdata[i]=combobuf[x].nextcombo;
            newcset[i]=combobuf[x].nextcset;
            if(tiles_newer_combo_flags) q30_cycle_target(tmpscr, x, newdata[i], newcset[i]);
            int c=newdata[i];
            
            if(combobuf[c].animflags & AF_CYCLE)
            {
                restartanim[c]=true;
            }
        }
    }
    
    for(int i=0; i<176; i++)
    {
        x=tmpscr->data[i];
        y=animated_combo_table2[x][0];
        
        if(!(combobuf[x].animflags & AF_FRESH)) continue;
        
        //time to restart
        if(tiles_newer_combo_flags ? q30_combo_should_cycle(x) : ((animated_combo_table24[y][1]>=combobuf[x].speed) &&
                (combobuf[x].tile-combobuf[x].frames>=animated_combo_table2[x][1]-1) &&
                (combobuf[x].nextcombo!=0)))
        {
            newdata[i]=combobuf[x].nextcombo;
            newcset[i]=combobuf[x].nextcset;
            if(tiles_newer_combo_flags) q30_cycle_target(tmpscr, x, newdata[i], newcset[i]);
            int c=newdata[i];
            
            if(combobuf[c].animflags & AF_CYCLE)
            {
                restartanim2[c]=true;
            }
        }
    }
    
    for(int i=0; i<176; i++)
    {
        if(newdata[i]==-1)
            continue;
            
        screen_combo_modify_preroutine(tmpscr,i);
        tmpscr->data[i]=newdata[i];
        if(newcset[i]>-1)       // (2.55/3.0: -1 keeps the cset, AF_CYCLENOCSET)
            tmpscr->cset[i]=newcset[i];
        screen_combo_modify_postroutine(tmpscr,i);
        
        newdata[i]=-1;
        newcset[i]=-1;
    }
    
    for(int i=0; i<tmpscr->ffc_count(); i++)
    {
        x=tmpscr->ffdata[i];
        y=animated_combo_table[x][0];
        
        if(combobuf[x].animflags & AF_FRESH) continue;
        
        //time to restart
        if(tiles_newer_combo_flags ? q30_combo_should_cycle(x) : ((animated_combo_table4[y][1]>=combobuf[x].speed) &&
                (combobuf[x].tile-combobuf[x].frames>=animated_combo_table[x][1]-1) &&
                (combobuf[x].nextcombo!=0)))
        {
            newdata[i]=combobuf[x].nextcombo;
            newcset[i]=combobuf[x].nextcset;
            if(tiles_newer_combo_flags) q30_cycle_target(tmpscr, x, newdata[i], newcset[i]);
            int c=newdata[i];
            
            if(combobuf[c].animflags & AF_CYCLE)
            {
                restartanim[c]=true;
            }
        }
    }
    
    for(int i=0; i<tmpscr->ffc_count(); i++)
    {
        x=tmpscr->ffdata[i];
        y=animated_combo_table2[x][0];
        
        if(!(combobuf[x].animflags & AF_FRESH)) continue;
        
        //time to restart
        if(tiles_newer_combo_flags ? q30_combo_should_cycle(x) : ((animated_combo_table24[y][1]>=combobuf[x].speed) &&
                (combobuf[x].tile-combobuf[x].frames>=animated_combo_table2[x][1]-1) &&
                (combobuf[x].nextcombo!=0)))
        {
            newdata[i]=combobuf[x].nextcombo;
            newcset[i]=combobuf[x].nextcset;
            if(tiles_newer_combo_flags) q30_cycle_target(tmpscr, x, newdata[i], newcset[i]);
            int c=newdata[i];
            
            if(combobuf[c].animflags & AF_CYCLE)
            {
                restartanim2[c]=true;
            }
        }
    }
    
    for(int i=0; i<tmpscr->ffc_count(); i++)
    {
        if(newdata[i]==-1)
            continue;
            
        tmpscr->ffdata[i]=newdata[i];
        if(newcset[i]>-1)
            tmpscr->ffcset[i]=newcset[i];
        
        newdata[i]=-1;
        newcset[i]=-1;
    }
    
    if(get_bit(quest_rules,qr_CMBCYCLELAYERS))
    {
        for(int j=0; j<6; j++)
        {
            if(tmpscr2[j].data.empty()) continue;
            
            for(int i=0; i<176; i++)
            {
                x=(tmpscr2+j)->data[i];
                y=animated_combo_table[x][0];
                
                if(combobuf[x].animflags & AF_FRESH) continue;
                
                //time to restart
                if(tiles_newer_combo_flags ? q30_combo_should_cycle(x) : ((animated_combo_table4[y][1]>=combobuf[x].speed) &&
                        (combobuf[x].tile-combobuf[x].frames>=animated_combo_table[x][1]-1) &&
                        (combobuf[x].nextcombo!=0)))
                {
                    newdata[i]=combobuf[x].nextcombo;
                    newcset[i]=combobuf[x].nextcset;
                    if(tiles_newer_combo_flags) q30_cycle_target((tmpscr2+j), x, newdata[i], newcset[i]);
                    int c=newdata[i];
                    
                    if(combobuf[c].animflags & AF_CYCLE)
                    {
                        restartanim[c]=true;
                    }
                }
            }
            
            for(int i=0; i<176; i++)
            {
                x=(tmpscr2+j)->data[i];
                y=animated_combo_table2[x][0];
                
                if(!(combobuf[x].animflags & AF_FRESH)) continue;
                
                //time to restart
                if(tiles_newer_combo_flags ? q30_combo_should_cycle(x) : ((animated_combo_table24[y][1]>=combobuf[x].speed) &&
                        (combobuf[x].tile-combobuf[x].frames>=animated_combo_table2[x][1]-1) &&
                        (combobuf[x].nextcombo!=0)))
                {
                    newdata2[i]=combobuf[x].nextcombo;
                    newcset2[i]=combobuf[x].nextcset;
                    if(tiles_newer_combo_flags) q30_cycle_target((tmpscr2+j), x, newdata2[i], newcset2[i]);
                    int c=newdata2[i];
                    int cs=newcset2[i];
                    
                    if(combobuf[c].animflags & AF_CYCLE)
                    {
                        restartanim2[c]=true;
                    }
                    
                    if(combobuf[c].type==cSPINTILE1)
                    {
                        // Uses animated_combo_table2
                        addenemy((i&15)<<4,i&0xF0,(cs<<12)+eSPINTILE1,animated_combo_table2[c][1]+zc_max(1,combobuf[c].frames));
                    }
                }
            }
            
            for(int i=0; i<176; i++)
            {
                if(newdata[i]!=-1)
                {
                    screen_combo_modify_preroutine(tmpscr2+j,i);
                    (tmpscr2+j)->data[i]=newdata[i];
                    if(newcset[i]>-1)
                        (tmpscr2+j)->cset[i]=newcset[i];
                    screen_combo_modify_postroutine(tmpscr2+j,i);
                    
                    newdata[i]=-1;
                    newcset[i]=-1;
                }
                
                if(newdata2[i]!=-1)
                {
                    (tmpscr2+j)->data[i]=newdata2[i];
                    if(newcset2[i]>-1)
                        (tmpscr2+j)->cset[i]=newcset2[i];
                    newdata2[i]=-1;
                    newcset2[i]=-1;
                }
            }
        }
    }
}

bool iswater_type(int type)
{
//  return type==cOLD_WATER || type==cSWIMWARP || type==cDIVEWARP || type==cDIVEWARPB || type==cDIVEWARPC || type==cDIVEWARPD || type==cSWIMWARPB || type==cSWIMWARPC || type==cSWIMWARPD;
    return (combo_class_buf[type].water!=0);
}

bool iswater(int combo)
{
    return iswater_type(combobuf[combo].type) && !DRIEDLAKE;
}

bool isstepable(int combo)                                  //can use ladder on it
{
    return (combo_class_buf[combobuf[combo].type].ladder_pass!=0);
}

bool ishookshottable(int bx, int by)
{
    if(!_walkflag(bx,by,1))
        return true;
        
    bool ret = true;
    
    for(int i=2; i>=0; i--)
    {
        int c = MAPCOMBO2(i-1,bx,by);
        int t = combobuf[c].type;
        
        if(i == 0 && (t == cHOOKSHOTONLY || t == cLADDERHOOKSHOT)) return true;
        
        bool dried = (iswater_type(t) && DRIEDLAKE);
        
        int b=1;
        
        if(bx&8) b<<=2;
        
        if(by&8) b<<=1;
        
        if(combobuf[c].walk&b && !dried && !(combo_class_buf[t].ladder_pass && t!=cLADDERONLY) && t!=cHOOKSHOTONLY)
            ret = false;
    }
    
    return ret;
}

bool hiddenstair(int tmp,bool redraw)                       // tmp = index of tmpscr[]
{
    mapscr *s = tmpscr + tmp;
    
    if((s->stairx || s->stairy) && s->secretcombo[sSTAIRS])
    {
        int di = COMBOPOS(s->stairx,s->stairy);
        s->data[di] = s->secretcombo[sSTAIRS];
        s->cset[di] = s->secretcset[sSTAIRS];
        s->sflag[di] = s->secretflag[sSTAIRS];
        
        if(redraw)
            putcombo(scrollbuf,s->stairx,s->stairy,s->data[di],s->cset[di]);
            
        return true;
    }
    
    return false;
}

bool remove_screenstatecombos(int tmp, int what1, int what2)
{
    mapscr *s = tmpscr + tmp;
    mapscr *t = tmpscr2;
    bool didit=false;
    
    for(int i=0; i<176; i++)
    {
        if((combobuf[s->data[i]].type== what1) ||
                (combobuf[s->data[i]].type== what2))
        {
            s->data[i]++;
            didit=true;
        }
    }
    
    for(int j=0; j<6; j++)
    {
        if(t[j].data.empty()) continue;
        
        for(int i=0; i<176; i++)
        {
            if((combobuf[t[j].data[i]].type== what1) ||
                    (combobuf[t[j].data[i]].type== what2))
            {
                t[j].data[i]++;
                didit=true;
            }
        }
    }
    
    return didit;
}

bool remove_lockblocks(int tmp)
{
    return remove_screenstatecombos(tmp, cLOCKBLOCK, cLOCKBLOCK2);
}

bool remove_bosslockblocks(int tmp)
{
    return remove_screenstatecombos(tmp, cBOSSLOCKBLOCK, cBOSSLOCKBLOCK2);
}

bool remove_chests(int tmp)                 // tmp = index of tmpscr[]
{
    return remove_screenstatecombos(tmp, cCHEST, cCHEST2);
}

bool remove_lockedchests(int tmp)                 // tmp = index of tmpscr[]
{
    return remove_screenstatecombos(tmp, cLOCKEDCHEST, cLOCKEDCHEST2);
}

bool remove_bosschests(int tmp)                 // tmp = index of tmpscr[]
{
    return remove_screenstatecombos(tmp, cBOSSCHEST, cBOSSCHEST2);
}


bool overheadcombos(mapscr *s)
{
    for(int i=0; i<176; i++)
    {
//    if (combobuf[s->data[i]].type==cOLD_OVERHEAD)
        if(combo_class_buf[combobuf[s->data[i]].type].overhead)
        {
            return true;
        }
    }
    
    return false;
}

void delete_fireball_shooter(mapscr *s, int i)
{
    int cx=0, cy=0;
    int ct=combobuf[s->data[i]].type;
    
    if(ct!=cL_STATUE && ct!=cR_STATUE && ct!=cC_STATUE)
        return;
        
    switch(ct)
    {
    case cL_STATUE:
        cx=((i&15)<<4)+4;
        cy=(i&0xF0)+7;
        break;
        
    case cR_STATUE:
        cx=((i&15)<<4)-8;
        cy=(i&0xF0)-1;
        break;
        
    case cC_STATUE:
        cx=((i&15)<<4);
        cy=(i&0xF0);
        break;
    }
    
    for(int j=0; j<guys.Count(); j++)
    {
        // Finds the smallest enemy ID
        if((int(guys.spr(j)->x)==cx)&&(int(guys.spr(j)->y)==cy)&&(guysbuf[(guys.spr(j)->id)&0xFFF].flags2 & eneflag_fire))
        {
            guys.del(j);
        }
    }
}

word q30_next_combo(int id) { return id + 1 < MAXCOMBOS ? id + 1 : id; }    // (for 2.55/3.0's "Next" secrets)

int findtrigger(int scombo, bool ff)
{
    int checkflag=0;
    int iter;
    int ret = 0;
    
    for(int j=0; j<(ff?tmpscr->ffc_count():176); j++)
    {
        if(ff)
        {
            checkflag=combobuf[tmpscr->ffdata[j]].flag;
            iter=1;
        }
        else iter=2;
        
        for(int layer=-1; !ff && layer<6; layer++)
        {
            if(layer>-1 && tmpscr2[layer].valid==0) continue;
            
            for(int i=0; i<iter; i++)
            {
                if(i==0&&!ff)
                    checkflag = (layer>-1 ? combobuf[tmpscr2[layer].data[j]].flag : combobuf[tmpscr->data[j]].flag);
                else if(i==1&&!ff)
                    checkflag = (layer>-1 ? tmpscr2[layer].sflag[j] : tmpscr->sflag[j]);
                    
                switch(checkflag)
                {
                case mfBCANDLE:
                case mfRCANDLE:
                case mfWANDFIRE:
                case mfDINSFIRE:
                case mfARROW:
                case mfSARROW:
                case mfGARROW:
                case mfSBOMB:
                case mfBOMB:
                case mfBRANG:
                case mfMBRANG:
                case mfFBRANG:
                case mfWANDMAGIC:
                case mfREFMAGIC:
                case mfREFFIREBALL:
                case mfSWORD:
                case mfWSWORD:
                case mfMSWORD:
                case mfXSWORD:
                case mfSWORDBEAM:
                case mfWSWORDBEAM:
                case mfMSWORDBEAM:
                case mfXSWORDBEAM:
                case mfHOOKSHOT:
                case mfWAND:
                case mfHAMMER:
                case mfSTRIKE:
                    if(scombo!=j)
                        ret += 1;
                        
                default:
                    break;
                }
            }
        }
    }
    
    return ret;
}

// single:
// >-1 : the singular triggering combo
// -1: triggered by some other cause
// -2: triggered by Enemies->Secret
// -3: triggered by Secrets screen state
// -4: Screen->TriggerSecrets()
void hidden_entrance(int tmp,bool , bool high16only,int single) //Perhaps better known as 'Trigger Secrets'
{
    if(tmp==0)
    {
        q30_note_secrets(single);
        q30_trig_secrets();
    }

//There are no calls to 'hidden_entrance' in the code where tmp != 0
    Z_eventlog("%sScreen Secrets triggered%s.\n",
               single>-1? "Restricted ":"",
               single==-2? " by the 'Enemies->Secret' screen flag":
               single==-3? " by the 'Secrets' screen state" :
               single==-4? " by a script":"");
    mapscr *s = tmpscr + tmp;
    mapscr *t = tmpscr2;
    int ft=0; //Flag trigger?
    int msflag=0; // Misc. secret flag
    
    for(int i=0; i<176; i++) //Do the 'trigger flags' (non 16-31)
    {
        if(single>=0 && i!=single) continue; //If it's got a singular flag and i isn't where the flag is
        
        bool putit;
        
        // Remember the misc. secret flag; if triggered, use this instead
        if(s->sflag[i]>=mfSECRETS01 && s->sflag[i]<=mfSECRETS16)
            msflag=sSECRET01+(s->sflag[i]-mfSECRETS01);
        else if(combobuf[s->data[i]].flag>=mfSECRETS01 && combobuf[s->data[i]].flag<=mfSECRETS16)
            msflag=sSECRET01+(combobuf[s->data[i]].flag-mfSECRETS01);
        else
            msflag=0;
            
        if(!high16only || single>=0)
        {
            int newflag = -1;
            
            
            for(int iter=0; iter<2; ++iter)
            {
                putit=true;
                int checkflag=combobuf[s->data[i]].flag; //Inherent
                
                if(iter==1) checkflag=s->sflag[i]; //Placed
                
                switch(checkflag)
                {
                case mfBCANDLE:
                    ft=sBCANDLE;
                    break;
                    
                case mfRCANDLE:
                    ft=sRCANDLE;
                    break;
                    
                case mfWANDFIRE:
                    ft=sWANDFIRE;
                    break;
                    
                case mfDINSFIRE:
                    ft=sDINSFIRE;
                    break;
                    
                case mfARROW:
                    ft=sARROW;
                    break;
                    
                case mfSARROW:
                    ft=sSARROW;
                    break;
                    
                case mfGARROW:
                    ft=sGARROW;
                    break;
                    
                case mfSBOMB:
                    ft=sSBOMB;
                    break;
                    
                case mfBOMB:
                    ft=sBOMB;
                    break;
                    
                case mfBRANG:
                    ft=sBRANG;
                    break;
                    
                case mfMBRANG:
                    ft=sMBRANG;
                    break;
                    
                case mfFBRANG:
                    ft=sFBRANG;
                    break;
                    
                case mfWANDMAGIC:
                    ft=sWANDMAGIC;
                    break;
                    
                case mfREFMAGIC:
                    ft=sREFMAGIC;
                    break;
                    
                case mfREFFIREBALL:
                    ft=sREFFIREBALL;
                    break;
                    
                case mfSWORD:
                    ft=sSWORD;
                    break;
                    
                case mfWSWORD:
                    ft=sWSWORD;
                    break;
                    
                case mfMSWORD:
                    ft=sMSWORD;
                    break;
                    
                case mfXSWORD:
                    ft=sXSWORD;
                    break;
                    
                case mfSWORDBEAM:
                    ft=sSWORDBEAM;
                    break;
                    
                case mfWSWORDBEAM:
                    ft=sWSWORDBEAM;
                    break;
                    
                case mfMSWORDBEAM:
                    ft=sMSWORDBEAM;
                    break;
                    
                case mfXSWORDBEAM:
                    ft=sXSWORDBEAM;
                    break;
                    
                case mfHOOKSHOT:
                    ft=sHOOKSHOT;
                    break;
                    
                case mfWAND:
                    ft=sWAND;
                    break;
                    
                case mfHAMMER:
                    ft=sHAMMER;
                    break;
                    
                case mfSTRIKE:
                    ft=sSTRIKE;
                    break;
                    
                case 165:       // 2.55/3.0's mfSECRETSNEXT: the next combo
                    ft = sSTRIKE + 1;     // (upstream's sSECNEXT)
                    putit = q30_active();
                    break;
                
                default:
                    putit = false;
                    break;
                }
                
                if(putit)  //Change the combos for the secret
                {
                    // Use misc. secret flag instead if one is present
                    if(msflag!=0)
                        ft=msflag;
                        
                    screen_combo_modify_preroutine(s,i);

                    if(ft == sSTRIKE + 1)
                        s->data[i] = q30_next_combo(s->data[i]);
                    else
                    {
                    s->data[i] = s->secretcombo[ft];
                    s->cset[i] = s->secretcset[ft];
                    }

                    newflag = s->secretflag[ft];
                    screen_combo_modify_postroutine(s,i);
                }
            }
            
            if(newflag >-1) s->sflag[i] = newflag; //Tiered secret
            
            for(int j=0; j<6; j++)  //Layers
            {
                if(t[j].data.empty()||t[j].cset.empty()) continue; //If layer isn't used
                
                if(single>=0 && i!=single) continue; //If it's got a singular flag and i isn't where the flag is
                
                int newflag2 = -1;
                
                // Remember the misc. secret flag; if triggered, use this instead
                if(t[j].sflag[i]>=mfSECRETS01 && t[j].sflag[i]<=mfSECRETS16)
                    msflag=sSECRET01+(t[j].sflag[i]-mfSECRETS01);
                else if(combobuf[t[j].data[i]].flag>=mfSECRETS01 && combobuf[t[j].data[i]].flag<=mfSECRETS16)
                    msflag=sSECRET01+(combobuf[t[j].data[i]].flag-mfSECRETS01);
                else
                    msflag=0;
                    
                for(int iter=0; iter<2; ++iter)
                {
                    putit=true;
                    int checkflag=combobuf[t[j].data[i]].flag; //Inherent
                    
                    if(iter==1) checkflag=t[j].sflag[i];  //Placed
                    
                    switch(checkflag)
                    {
                    case mfBCANDLE:
                        ft=sBCANDLE;
                        break;
                        
                    case mfRCANDLE:
                        ft=sRCANDLE;
                        break;
                        
                    case mfWANDFIRE:
                        ft=sWANDFIRE;
                        break;
                        
                    case mfDINSFIRE:
                        ft=sDINSFIRE;
                        break;
                        
                    case mfARROW:
                        ft=sARROW;
                        break;
                        
                    case mfSARROW:
                        ft=sSARROW;
                        break;
                        
                    case mfGARROW:
                        ft=sGARROW;
                        break;
                        
                    case mfSBOMB:
                        ft=sSBOMB;
                        break;
                        
                    case mfBOMB:
                        ft=sBOMB;
                        break;
                        
                    case mfBRANG:
                        ft=sBRANG;
                        break;
                        
                    case mfMBRANG:
                        ft=sMBRANG;
                        break;
                        
                    case mfFBRANG:
                        ft=sFBRANG;
                        break;
                        
                    case mfWANDMAGIC:
                        ft=sWANDMAGIC;
                        break;
                        
                    case mfREFMAGIC:
                        ft=sREFMAGIC;
                        break;
                        
                    case mfREFFIREBALL:
                        ft=sREFFIREBALL;
                        break;
                        
                    case mfSWORD:
                        ft=sSWORD;
                        break;
                        
                    case mfWSWORD:
                        ft=sWSWORD;
                        break;
                        
                    case mfMSWORD:
                        ft=sMSWORD;
                        break;
                        
                    case mfXSWORD:
                        ft=sXSWORD;
                        break;
                        
                    case mfSWORDBEAM:
                        ft=sSWORDBEAM;
                        break;
                        
                    case mfWSWORDBEAM:
                        ft=sWSWORDBEAM;
                        break;
                        
                    case mfMSWORDBEAM:
                        ft=sMSWORDBEAM;
                        break;
                        
                    case mfXSWORDBEAM:
                        ft=sXSWORDBEAM;
                        break;
                        
                    case mfHOOKSHOT:
                        ft=sHOOKSHOT;
                        break;
                        
                    case mfWAND:
                        ft=sWAND;
                        break;
                        
                    case mfHAMMER:
                        ft=sHAMMER;
                        break;
                        
                    case mfSTRIKE:
                        ft=sSTRIKE;
                        break;
                        
                    case 165:       // 2.55/3.0's mfSECRETSNEXT: the next combo
                        ft = sSTRIKE + 1;     // (upstream's sSECNEXT)
                        putit = q30_active();
                        break;
                    
                    default:
                        putit = false;
                        break;
                    }
                    
                    if(putit)  //Change the combos for the secret
                    {
                        // Use misc. secret flag instead if one is present
                        if(msflag!=0)
                            ft=msflag;
                            
                        if(ft == sSTRIKE + 1)
                            t[j].data[i] = q30_next_combo(t[j].data[i]);
                        else
                        {
                        t[j].data[i] = t[j].secretcombo[ft];
                        t[j].cset[i] = t[j].secretcset[ft];
                        }

                        newflag2 = t[j].secretflag[ft];
                        int c=t[j].data[i];
                        int cs=t[j].cset[i];
                        
                        if(combobuf[c].type==cSPINTILE1)  //Surely this means we can have spin tiles on layers 3+? Isn't that bad? ~Joe123
                            addenemy((i&15)<<4,i&0xF0,(cs<<12)+eSPINTILE1,animated_combo_table[c][1]+zc_max(1,combobuf[c].frames));
                    }
                }
                
                if(newflag2 >-1) t[j].sflag[i] = newflag2;  //Tiered secret
            }
        }
    }
    
    for(int i=0; i<s->ffc_count(); i++) //FFC 'trigger flags'
    {
        if(single>=0) if(i+176!=single) continue;
        
        bool putit;
        
        if((!high16only)||(single>=0))
        {
            //for (int iter=0; iter<1; ++iter) // Only one kind of FFC flag now.
            {
                putit=true;
                int checkflag=combobuf[s->ffdata[i]].flag; //Inherent
                
                //No placed flags yet
                switch(checkflag)
                {
                case mfBCANDLE:
                    ft=sBCANDLE;
                    break;
                    
                case mfRCANDLE:
                    ft=sRCANDLE;
                    break;
                    
                case mfWANDFIRE:
                    ft=sWANDFIRE;
                    break;
                    
                case mfDINSFIRE:
                    ft=sDINSFIRE;
                    break;
                    
                case mfARROW:
                    ft=sARROW;
                    break;
                    
                case mfSARROW:
                    ft=sSARROW;
                    break;
                    
                case mfGARROW:
                    ft=sGARROW;
                    break;
                    
                case mfSBOMB:
                    ft=sSBOMB;
                    break;
                    
                case mfBOMB:
                    ft=sBOMB;
                    break;
                    
                case mfBRANG:
                    ft=sBRANG;
                    break;
                    
                case mfMBRANG:
                    ft=sMBRANG;
                    break;
                    
                case mfFBRANG:
                    ft=sFBRANG;
                    break;
                    
                case mfWANDMAGIC:
                    ft=sWANDMAGIC;
                    break;
                    
                case mfREFMAGIC:
                    ft=sREFMAGIC;
                    break;
                    
                case mfREFFIREBALL:
                    ft=sREFFIREBALL;
                    break;
                    
                case mfSWORD:
                    ft=sSWORD;
                    break;
                    
                case mfWSWORD:
                    ft=sWSWORD;
                    break;
                    
                case mfMSWORD:
                    ft=sMSWORD;
                    break;
                    
                case mfXSWORD:
                    ft=sXSWORD;
                    break;
                    
                case mfSWORDBEAM:
                    ft=sSWORDBEAM;
                    break;
                    
                case mfWSWORDBEAM:
                    ft=sWSWORDBEAM;
                    break;
                    
                case mfMSWORDBEAM:
                    ft=sMSWORDBEAM;
                    break;
                    
                case mfXSWORDBEAM:
                    ft=sXSWORDBEAM;
                    break;
                    
                case mfHOOKSHOT:
                    ft=sHOOKSHOT;
                    break;
                    
                case mfWAND:
                    ft=sWAND;
                    break;
                    
                case mfHAMMER:
                    ft=sHAMMER;
                    break;
                    
                case mfSTRIKE:
                    ft=sSTRIKE;
                    break;
                    
                case 165:       // 2.55/3.0's mfSECRETSNEXT: the next combo
                    ft = sSTRIKE + 1;     // (upstream's sSECNEXT)
                    putit = q30_active();
                    break;
                
                default:
                    putit = false;
                    break;
                }
                
                if(putit)  //Change the ffc's combo
                {
                    if(ft == sSTRIKE + 1)
                        s->ffdata[i] = q30_next_combo(s->ffdata[i]);
                    else
                    {
                    s->ffdata[i] = s->secretcombo[ft];
                    s->ffcset[i] = s->secretcset[ft];
                    }
                }
            }
        }
    }
    
    if(checktrigger) //Hit all triggers->16-31
    {
        checktrigger=false;
        
        if(tmpscr->flags6&fTRIGGERF1631)
        {
            int tr = findtrigger(-1,false);  //Normal flags
            
            if(tr)
            {
                Z_eventlog("Hit All Triggers->16-31 not fulfilled (%d trigger flag%s remain).\n", tr, tr>1?"s":"");
                goto endhe;
            }
            
            int ftr = findtrigger(-1,true); //FFCs
            
            if(ftr)
            {
                Z_eventlog("Hit All Triggers->16-31 not fulfilled (%d trigger FFC%s remain).\n", ftr, ftr>1?"s":"");
                goto endhe;
            }
        }
    }
    
    for(int i=0; i<176; i++) // Do the 16-31 secrets
    {
        //If it's an enemies->secret screen, only do the high 16 if told to
        //That way you can have secret and burn/bomb entrance separately
        if((!(q30_compat_rule(Q30_QR_ENEMIES_SECRET_ONLY_16_31) && (s->flags2&fCLEARSECRET)) /*Enemies->Secret*/ && single < 0) || high16only || s->flags4&fENEMYSCRTPERM)
        {
            int newflag = -1;
            
            for(int iter=0; iter<2; ++iter)
            {
                int checkflag=combobuf[s->data[i]].flag; //Inherent
                
                if(iter==1) checkflag=s->sflag[i];  //Placed
                
                if((checkflag > 15)&&(checkflag < 32)) //If we've got a 16->32 flag change the combo
                {
                    screen_combo_modify_preroutine(s,i);
                    s->data[i] = s->secretcombo[checkflag-16+4];
                    s->cset[i] = s->secretcset[checkflag-16+4];
                    newflag = s->secretflag[checkflag-16+4];
                    screen_combo_modify_postroutine(s,i);
                }
            }
            
            if(newflag >-1) s->sflag[i] = newflag;  //Tiered flag
            
            for(int j=0; j<6; j++)  //Layers
            {
                if(t[j].data.empty()||t[j].cset.empty()) continue; //If layer is not valid (surely checking for 'valid' would be better?)
                
                int newflag2 = -1;
                
                for(int iter=0; iter<2; ++iter)
                {
                    int checkflag=combobuf[t[j].data[i]].flag; //Inherent
                    
                    if(iter==1) checkflag=t[j].sflag[i];  //Placed
                    
                    if((checkflag > 15)&&(checkflag < 32)) //If we've got a 16->32 flag change the combo
                    {
                        t[j].data[i] = t[j].secretcombo[checkflag-16+4];
                        t[j].cset[i] = t[j].secretcset[checkflag-16+4];
                        newflag2 = t[j].secretflag[checkflag-16+4];
                    }
                }
                
                if(newflag2 >-1) t[j].sflag[i] = newflag2;  //Tiered flag
            }
        }
        
        /*
          if(putit && refresh)
          putcombo(scrollbuf,(i&15)<<4,i&0xF0,s->data[i],s->cset[i]);
          */
    }
    
    for(int i=0; i<s->ffc_count(); i++) // FFCs
    {
        if((!(q30_compat_rule(Q30_QR_ENEMIES_SECRET_ONLY_16_31) && (s->flags2&fCLEARSECRET)) /*Enemies->Secret*/ && single < 0) || high16only || s->flags4&fENEMYSCRTPERM)
        {
            for(int iter=0; iter<1; ++iter)  // Only one kind of FFC flag now.
            {
                int checkflag=combobuf[s->ffdata[i]].flag; //Inherent
                
                //No placed flags yet
                if((checkflag > 15)&&(checkflag < 32)) //If we find a flag, change the combo
                {
                    s->ffdata[i] = s->secretcombo[checkflag-16+4];
                    s->ffcset[i] = s->secretcset[checkflag-16+4];
                }
            }
        }
    }
    
endhe:

    if(tmpscr->flags4&fDISABLETIME) //Finish timed warp if 'Secrets Disable Timed Warp'
    {
        activated_timed_warp=true;
        tmpscr->timedwarptics = 0;
    }
}


bool findentrance(int x, int y, int flag, bool setflag)
{
    // (a 3.0 scrolling region, a box across a screen border: as upstream, corner by corner in this
    // order, each on its own screen; the first with the flag is the screen whose secrets go)
    if(q30_region_screen_at(x, y) != q30_region_screen_at(x + 15, y + 15))
    {
        const int cx[4] = { x, x + 15, x, x + 15 }, cy[4] = { y, y, y + 15, y + 15 };
        int rl, rt, rr, rb;
        q30_region_bounds(&rl, &rt, &rr, &rb);

        for(int k = 0; k < 4; ++k)
            if(cx[k] >= rl && cy[k] >= rt && cx[k] < rr && cy[k] < rb      // (none past the region)
               && findentrance(cx[k] & ~15, cy[k] & ~15, flag, setflag))  // (that corner's combo alone)
                return true;

        return false;
    }

    // (a 3.0 scrolling region: a place past the screen's edge is the other screen's, q30_region_point)
    struct Q30At { int flag; bool setflag; } q30_at = { flag, setflag };
    int q30_found = 0;

    if(q30_region_point(x, y, [](int px, int py, void *c) -> int { Q30At *a = (Q30At *)c; return findentrance(px, py, a->flag, a->setflag); }, &q30_at, &q30_found))
        return q30_found != 0;

    bool foundflag=false;
    bool foundcflag=false;
    bool foundnflag=false;
    bool foundfflag=false;
    //bool ffcombosingle = false;
    int ffcombos[4] = {-1, -1, -1, -1};
    bool single16=false;
    int scombo=-1;
    
    for(int i=-1; i<6; i++)  // Layers. -1 = screen.
    {
        if(MAPFLAG2(i,x,y)==flag || MAPFLAG2(i,x+15,y)==flag ||
                MAPFLAG2(i,x,y+15)==flag || MAPFLAG2(i,x+15,y+15)==flag)
        {
            foundflag=true;
            foundnflag=true;
        }
    }
    
    for(int i=-1; i<6; i++)  // Layers. -1 = screen.
    {
        if(MAPCOMBOFLAG2(i,x,y)==flag || MAPCOMBOFLAG2(i,x+15,y)==flag ||
                MAPCOMBOFLAG2(i,x,y+15)==flag || MAPCOMBOFLAG2(i,x+15,y+15)==flag)
        {
            foundflag=true;
            foundcflag=true;
        }
    }
    
    if(MAPFFCOMBOFLAG(x,y)==flag)
    {
        foundflag=true;
        foundfflag=true;
    }
    
    ffcombos[0] = current_ffcombo;
    
    if(MAPFFCOMBOFLAG(x+15,y)==flag)
    {
        foundflag=true;
        foundfflag=true;
    }
    
    ffcombos[1] = current_ffcombo;
    
    if(MAPFFCOMBOFLAG(x,y+15)==flag)
    {
        foundflag=true;
        foundfflag=true;
    }
    
    ffcombos[2] = current_ffcombo;
    
    if(MAPFFCOMBOFLAG(x+15,y+15)==flag)
    {
        foundflag=true;
        foundfflag=true;
    }
    
    ffcombos[3] = current_ffcombo;
    
    if(!foundflag)
    {
        return false;
    }
    
    for(int i=-1; i<6; i++)  // Look for Trigger->Self on all layers
    {
        if(foundnflag) // Trigger->Self (a.k.a Singular) is inherent
        {
            if((MAPCOMBOFLAG2(i,x,y)==mfSINGLE)&&(MAPFLAG2(i,x,y)==flag))
            {
                scombo=COMBOPOS(x,y);
            }
            else if((MAPCOMBOFLAG2(i,x,y)==mfSINGLE16)&&(MAPFLAG2(i,x,y)==flag))
            {
                scombo=COMBOPOS(x,y);
                single16=true;
            }
            else if((MAPCOMBOFLAG2(i,x+15,y)==mfSINGLE)&&(MAPFLAG2(i,x+15,y)==flag))
            {
                scombo=COMBOPOS(x+15,y);
            }
            else if((MAPCOMBOFLAG2(i,x+15,y)==mfSINGLE16)&&(MAPFLAG2(i,x+15,y)==flag))
            {
                scombo=COMBOPOS(x+15,y);
                single16=true;
            }
            else if((MAPCOMBOFLAG2(i,x,y+15)==mfSINGLE)&&(MAPFLAG2(i,x,y+15)==flag))
            {
                scombo=COMBOPOS(x,y+15);
            }
            else if((MAPCOMBOFLAG2(i,x,y+15)==mfSINGLE16)&&(MAPFLAG2(i,x,y+15)==flag))
            {
                scombo=COMBOPOS(x,y+15);
                single16=true;
            }
            else if((MAPCOMBOFLAG2(i,x+15,y+15)==mfSINGLE)&&(MAPFLAG2(i,x+15,y+15)==flag))
            {
                scombo=COMBOPOS(x+15,y+15);
            }
            else if((MAPCOMBOFLAG2(i,x+15,y+15)==mfSINGLE16)&&(MAPFLAG2(i,x+15,y+15)==flag))
            {
                scombo=COMBOPOS(x+15,y+15);
                single16=true;
            }
        }
        
        if(foundcflag) // Trigger->Self (a.k.a Singular) is non-inherent
        {
            if((MAPFLAG2(i,x,y)==mfSINGLE)&&(MAPCOMBOFLAG2(i,x,y)==flag))
            {
                scombo=COMBOPOS(x,y);
            }
            else if((MAPFLAG2(i,x,y)==mfSINGLE16)&&(MAPCOMBOFLAG2(i,x,y)==flag))
            {
                scombo=COMBOPOS(x,y);
                single16=true;
            }
            else if((MAPFLAG2(i,x+15,y)==mfSINGLE)&&(MAPCOMBOFLAG2(i,x+15,y)==flag))
            {
                scombo=COMBOPOS(x+15,y);
            }
            else if((MAPFLAG2(i,x+15,y)==mfSINGLE16)&&(MAPCOMBOFLAG2(i,x+15,y)==flag))
            {
                scombo=COMBOPOS(x+15,y);
                single16=true;
            }
            else if((MAPFLAG2(i,x,y+15)==mfSINGLE)&&(MAPCOMBOFLAG2(i,x,y+15)==flag))
            {
                scombo=COMBOPOS(x,y+15);
            }
            else if((MAPFLAG2(i,x,y+15)==mfSINGLE16)&&(MAPCOMBOFLAG2(i,x,y+15)==flag))
            {
                scombo=COMBOPOS(x,y+15);
                single16=true;
            }
            else if((MAPFLAG2(i,x+15,y+15)==mfSINGLE)&&(MAPCOMBOFLAG2(i,x+15,y+15)==flag))
            {
                scombo=COMBOPOS(x+15,y+15);
            }
            else if((MAPFLAG2(i,x+15,y+15)==mfSINGLE16)&&(MAPCOMBOFLAG2(i,x+15,y+15)==flag))
            {
                scombo=COMBOPOS(x+15,y+15);
                single16=true;
            }
        }
    }
    
    if(scombo<0)
    {
        checktrigger=true;
        hidden_entrance(0,true);
    }
    else
    {
        checktrigger=true;
        hidden_entrance(0,true,single16,scombo);
    }
    
    sfx(tmpscr->secretsfx);
    
    if(tmpscr->flags6&fTRIGGERFPERM)
    {
        int tr = findtrigger(-1,false);  //Normal flags
        
        if(tr)
        {
            Z_eventlog("Hit All Triggers->Perm Secret not fulfilled (%d trigger flag%s remain).\n", tr, tr>1?"s":"");
            setflag=false;
        }
        
        int ftr = findtrigger(-1,true); //FFCs
        
        if(ftr)
        {
            Z_eventlog("Hit All Triggers->Perm Secret not fulfilled (%d trigger FFC%s remain).\n", ftr, ftr>1?"s":"");
            setflag=false;
        }

        // 2.55+: with the rule off, finishing the last trigger fires the screen's secrets.
        if(!tr && !ftr && !q30_compat_rule(Q30_QR_ALLTRIG_PERMSEC_NO_TEMP))
            hidden_entrance(0,true,(tmpscr->flags6&fTRIGGERF1631)!=0,-1);
    }

    if(setflag && !isdungeon())
        if(!(tmpscr->flags5&fTEMPSECRETS))
            setmapflag(mSECRET);

    return true;
}

static void update_ffc_movement(int);

void update_freeform_combos()
{
    ffscript_engine(false);

    if(q30_game_suspended(Z30SUS_UPDATEFFC))
        return;

    // In a 3.0 scrolling region the FFCs of every screen of it move (q30_regions.h); anywhere
    // else this screen's, as before.
    if(!q30_region_each_screen(Q30_EACH_FFC_MOVE, update_ffc_movement, 0))
        update_ffc_movement(0);
}

// 2.55/3.0 (qr_BROKEN_FFC_WRAP_CHANGERS off): an FFC that came round to the other side is looked for changers
// from there on, not along the whole way back
static void q30_ffc_wrapped(int i)
{
    if(q30_active() && !q30_version_rule(490))
    {
        ffprvx[i] = tmpscr->ffx[i];
        ffprvy[i] = tmpscr->ffy[i];
    }

    q30_ffc_moved(i, false);
}

void q30_ffc_timers(const mapscr *m, int i);    // q30_scripts_regs.h (2.55/3.0)

// The current screen's FFCs move, meet changers, and wrap or go when they are 32 pixels past the
// screen (in a 3.0 scrolling region, past the region: q30_region_bounds is the screen elsewhere).
static void update_ffc_movement(int)
{
    int bl, bt, br, bb;
    q30_region_bounds(&bl, &bt, &br, &bb);
    const long wrap_l = (bl - 32) * 10000L, wrap_t = (bt - 32) * 10000L;
    const long wrap_r = (br + 32) * 10000L, wrap_b = (bb + 32) * 10000L;
    const long gone_l = (bl - 64) * 10000L, gone_t = (bt - 64) * 10000L;
    
    const int nffc = tmpscr->ffc_count();   // 32, or 128 on a 2.55/3.0 screen

    for(int i=0; i<nffc; i++)
    {
        // Combo 0?
        if(tmpscr->ffdata[i]==0)
            continue;
            
        // Changer?
        if(tmpscr->ffflags[i]&ffCHANGER)
            continue;
            
        // 2.55/3.0: its script timers run (unless it waits as below), stationary too
        if(sprite::uid_lazy && !(Link.getHoldClk()>0 && (tmpscr->ffflags[i]&ffIGNOREHOLDUP)==0) && !q30_vp_ffc_beyond(i, false))
            q30_ffc_timers(tmpscr, i);
            
        // Stationary?
        if(tmpscr->ffflags[i]&ffSTATIONARY)
            continue;
            
        // Frozen because Link's holding up an item?
        if(Link.getHoldClk()>0 && (tmpscr->ffflags[i]&ffIGNOREHOLDUP)==0)
            continue;

        // a 3.0 FFC past its viewport suspend range waits where it is
        if(q30_vp_ffc_beyond(i, false))
            continue;

        // Check for changers
        if(tmpscr->fflink[i]==0)
        {
            for(int j=0; j<nffc; j++)
            {
                // Combo 0?
                if(tmpscr->ffdata[j]==0)
                    continue;
                    
                // Not a changer?
                if(!(tmpscr->ffflags[j]&ffCHANGER))
                    continue;
                    
                // Ignore this changer? (ffposx and ffposy are last changer position)
                if(q30_ffc_px(tmpscr->ffx[j])==ffposx[i]&&q30_ffc_px(tmpscr->ffy[j])==ffposy[i])
                    continue;
                    
                // 2.55/3.0 FFC flags (upstream's ffc_ignorechanger and ffc_imprecisionchanger): the
                // FFC ignores changers, or meets one it is within a pixel of
                extern long zasm30_ffscript_version;     // ffscript.cpp: 0 for a 2.53 quest

                if(zasm30_ffscript_version && (tmpscr->ffflags[i]&0x800))
                    continue;

                const bool q30_near_changer = zasm30_ffscript_version && (tmpscr->ffflags[i]&0x1000)
                                              && abs(tmpscr->ffx[i]-tmpscr->ffx[j]) < 10000 && abs(tmpscr->ffy[i]-tmpscr->ffy[j]) < 10000;

                if((isonline(tmpscr->ffx[i], tmpscr->ffy[i], ffprvx[i],ffprvy[i], tmpscr->ffx[j], tmpscr->ffy[j]) || // Along the line, or...
                        (tmpscr->ffx[i]==tmpscr->ffx[j] && tmpscr->ffy[i]==tmpscr->ffy[j]) || q30_near_changer) && // At exactly the same position, and...
                        (ffprvx[i]>-10000000 && ffprvy[i]>-10000000)) // This isn't the first frame on this screen
                {
                    if(tmpscr->ffflags[j]&ffCHANGETHIS)
                    {
                        tmpscr->ffdata[i] = tmpscr->ffdata[j];
                        tmpscr->ffcset[i] = tmpscr->ffcset[j];
                    }
                    
                    if(tmpscr->ffflags[j]&ffCHANGENEXT)
                        tmpscr->ffdata[i]++;
                        
                    if(tmpscr->ffflags[j]&ffCHANGEPREV)
                        tmpscr->ffdata[i]--;
                        
                    tmpscr->ffdelay[i]=tmpscr->ffdelay[j];
                    tmpscr->ffx[i]=tmpscr->ffx[j];
                    tmpscr->ffy[i]=tmpscr->ffy[j];
                    tmpscr->ffxdelta[i]=tmpscr->ffxdelta[j];
                    tmpscr->ffydelta[i]=tmpscr->ffydelta[j];
                    tmpscr->ffxdelta2[i]=tmpscr->ffxdelta2[j];
                    tmpscr->ffydelta2[i]=tmpscr->ffydelta2[j];
                    tmpscr->fflink[i]=tmpscr->fflink[j];
                    tmpscr->ffwidth[i]=tmpscr->ffwidth[j];
                    tmpscr->ffheight[i]=tmpscr->ffheight[j];
                    
                    if(tmpscr->ffflags[i]&ffCARRYOVER)
                        tmpscr->ffflags[i]=tmpscr->ffflags[j]|ffCARRYOVER;
                    else
                        tmpscr->ffflags[i]=tmpscr->ffflags[j];
                        
                    tmpscr->ffflags[i]&=~ffCHANGER;
                    ffposx[i]=(short)q30_ffc_px(tmpscr->ffx[j]);
                    ffposy[i]=(short)q30_ffc_px(tmpscr->ffy[j]);
                    
                    if(combobuf[tmpscr->ffdata[j]].flag>15 && combobuf[tmpscr->ffdata[j]].flag<32)
                        tmpscr->ffdata[j]=tmpscr->secretcombo[combobuf[tmpscr->ffdata[j]].flag-16+4];
                        
                    if((tmpscr->ffflags[j]&ffSWAPNEXT)||(tmpscr->ffflags[j]&ffSWAPPREV))
                    {
                        int k=0;
                        
                        if(tmpscr->ffflags[j]&ffSWAPNEXT)
                            k=j<nffc-1?j+1:0;
                            
                        if(tmpscr->ffflags[j]&ffSWAPPREV)
                            k=j>0?j-1:nffc-1;
                            
                        zc_swap(tmpscr->ffdata[j],tmpscr->ffdata[k]);
                        zc_swap(tmpscr->ffcset[j],tmpscr->ffcset[k]);
                        zc_swap(tmpscr->ffdelay[j],tmpscr->ffdelay[k]);
                        zc_swap(tmpscr->ffxdelta[j],tmpscr->ffxdelta[k]);
                        zc_swap(tmpscr->ffydelta[j],tmpscr->ffydelta[k]);
                        zc_swap(tmpscr->ffxdelta2[j],tmpscr->ffxdelta2[k]);
                        zc_swap(tmpscr->ffydelta2[j],tmpscr->ffydelta2[k]);
                        zc_swap(tmpscr->fflink[j],tmpscr->fflink[k]);
                        zc_swap(tmpscr->ffwidth[j],tmpscr->ffwidth[k]);
                        zc_swap(tmpscr->ffheight[j],tmpscr->ffheight[k]);
                        zc_swap(tmpscr->ffflags[j],tmpscr->ffflags[k]);
                    }
                    
                    break;
                }
            }
        }
        
        q30_ffc_solidity(i);        // (2.55/3.0)

        // (a linked FFC waits for the delay of the one it is linked to; 2.53 looks at the one after that)
        if(tmpscr->fflink[i] ? !tmpscr->ffdelay[tmpscr->fflink[i] - (q30_active() ? 1 : 0)] : !tmpscr->ffdelay[i])
        {
            if(tmpscr->fflink[i]&&(tmpscr->fflink[i]-1)!=i)
            {
                ffprvx[i] = tmpscr->ffx[i];
                ffprvy[i] = tmpscr->ffy[i];

                // (the FFC it is linked to waits past its suspend range: so does this one)
                if(!q30_vp_ffc_beyond(tmpscr->fflink[i]-1, false))
                {
                    tmpscr->ffx[i]+=tmpscr->ffxdelta[tmpscr->fflink[i]-1];
                    tmpscr->ffy[i]+=tmpscr->ffydelta[tmpscr->fflink[i]-1];
                }
            }
            else
            {
                ffprvx[i] = tmpscr->ffx[i];
                ffprvy[i] = tmpscr->ffy[i];
                tmpscr->ffx[i]+=tmpscr->ffxdelta[i];
                tmpscr->ffy[i]+=tmpscr->ffydelta[i];
                tmpscr->ffxdelta[i]+=tmpscr->ffxdelta2[i];
                tmpscr->ffydelta[i]+=tmpscr->ffydelta2[i];
                
                if(q30_version_rule(353))       // (none in 2.55/3.0 with qr_OLD_FFC_SPEED_CAP off)
                {
                    if(tmpscr->ffxdelta[i]>1280000) tmpscr->ffxdelta[i]=1280000;
                    if(tmpscr->ffxdelta[i]<-1280000) tmpscr->ffxdelta[i]=-1280000;
                    if(tmpscr->ffydelta[i]>1280000) tmpscr->ffydelta[i]=1280000;
                    if(tmpscr->ffydelta[i]<-1280000) tmpscr->ffydelta[i]=-1280000;
                }
            }
        }
        else
        {
            if(!tmpscr->fflink[i] || (tmpscr->fflink[i]-1)==i)
                tmpscr->ffdelay[i]--;
        }
        
        // Check if the FFC's off the side of the screen
        
        // Left (wrap_l is -320000 on a screen of its own; gone_l -640000, wrap_r 2880000)
        if(tmpscr->ffx[i]<wrap_l)
        {
            if(tmpscr->flags6&fWRAPAROUNDFF)
            {
                tmpscr->ffx[i] = wrap_r+(tmpscr->ffx[i]-wrap_l);
                ffprvy[i] = tmpscr->ffy[i];
                q30_ffc_wrapped(i);
                ffposx[i]=-1000; // Re-enable previous changer
                ffposy[i]=-1000;
            }
            else if(tmpscr->ffx[i]<gone_l)
            {
                tmpscr->ffdata[i]=0;
                tmpscr->ffflags[i]&=~ffCARRYOVER;
            }
        }
        
        // Right
        else if(tmpscr->ffx[i]>=wrap_r)
        {
            if(tmpscr->flags6&fWRAPAROUNDFF)
            {
                tmpscr->ffx[i] = tmpscr->ffx[i]-wrap_r+wrap_l;
                ffprvy[i] = tmpscr->ffy[i];
                q30_ffc_wrapped(i);
                ffposx[i]=-1000;
                ffposy[i]=-1000;
            }
            else
            {
                tmpscr->ffdata[i]=0;
                tmpscr->ffflags[i]&=~ffCARRYOVER;
            }
        }
        
        // Top (wrap_t -320000, gone_t -640000, wrap_b 2080000)
        if(tmpscr->ffy[i]<wrap_t)
        {
            if(tmpscr->flags6&fWRAPAROUNDFF)
            {
                tmpscr->ffy[i] = wrap_b+(tmpscr->ffy[i]-wrap_t);
                ffprvx[i] = tmpscr->ffx[i];
                q30_ffc_wrapped(i);
                ffposx[i]=-1000;
                ffposy[i]=-1000;
            }
            else if(tmpscr->ffy[i]<gone_t)
            {
                tmpscr->ffdata[i]=0;
                tmpscr->ffflags[i]&=~ffCARRYOVER;
            }
        }
        
        // Bottom
        else if(tmpscr->ffy[i]>=wrap_b)
        {
            if(tmpscr->flags6&fWRAPAROUNDFF)
            {
                tmpscr->ffy[i] = tmpscr->ffy[i]-wrap_b+wrap_t;
                ffprvy[i] = tmpscr->ffy[i];
                q30_ffc_wrapped(i);
                ffposx[i]=-1000;
                ffposy[i]=-1000;
            }
            else
            {
                tmpscr->ffdata[i]=0;
                tmpscr->ffflags[i]&=~ffCARRYOVER;
            }
        }

        // a 3.0 FFC past its viewport despawn range is gone
        if(tmpscr->ffdata[i] && q30_vp_ffc_beyond(i, true))
        {
            tmpscr->ffdata[i]=0;
            tmpscr->ffflags[i]&=~ffCARRYOVER;
        }

        q30_ffc_moved(i, true);     // (2.55/3.0: a solid one pushes, a platform carries)
    }
}

bool hitcombo(int x, int y, int combotype)
{
    // in a 3.0 scrolling region a point past the screen's edge (a mirror or prism there) reads
    // the region's screen it is on, as upstream's region-wide combo lookup does
    int cid;

    if(q30_region_combo_past(x, y, &cid))
        return combobuf[cid].type == combotype;

    return (COMBOTYPE(x,y)==combotype);
}

bool hitflag(int x, int y, int flagtype)
{
    return (MAPFLAG(x,y)==flagtype||MAPCOMBOFLAG(x,y)==flagtype);
}

int nextscr(int dir)
{
    int m = currmap;
    int s = currscr;
    
    switch(dir)
    {
    case up:
        s-=16;
        break;
        
    case down:
        s+=16;
        break;
        
    case left:
        s-=1;
        break;
        
    case right:
        s+=1;
        break;
    }
    
    // need to check for screens on other maps, 's' not valid, etc.
    
    int index = (tmpscr->sidewarpindex >> (dir*2))&3;
    
    // Fun fact: when a scrolling warp is triggered, this function
    // is never even called! - Saf
    if(tmpscr->sidewarptype[index] == 3)                                // scrolling warp
    {
        switch(dir)
        {
        case up:
            if(!(tmpscr->flags2&wfUP))    goto nowarp;
            
            break;
            
        case down:
            if(!(tmpscr->flags2&wfDOWN))  goto nowarp;
            
            break;
            
        case left:
            if(!(tmpscr->flags2&wfLEFT))  goto nowarp;
            
            break;
            
        case right:
            if(!(tmpscr->flags2&wfRIGHT)) goto nowarp;
            
            break;
        }
        
        m = DMaps[tmpscr->sidewarpdmap[index]].map;
        s = tmpscr->sidewarpscr[index] + DMaps[tmpscr->sidewarpdmap[index]].xoff;
    }
    
nowarp:
    if(s<0||s>=128)
        return 0xFFFF;

    return (m<<7) + s;
}

void bombdoor(int x,int y)
{
    if(tmpscr->door[0]==dBOMB && isinRect(x,y,100,0,139,48))
    {
        tmpscr->door[0]=dBOMBED;
        putdoor(scrollbuf,0,0,dBOMBED);
        setmapflag(mDOOR_UP);
        markBmap(-1);
        
        if(nextscr(up)!=0xFFFF)
        {
            setmapflag(nextscr(up), mDOOR_DOWN);
            markBmap(-1,nextscr(up)-(get_currdmap()<<7));
        }
    }
    
    if(tmpscr->door[1]==dBOMB && isinRect(x,y,100,112,139,176))
    {
        tmpscr->door[1]=dBOMBED;
        putdoor(scrollbuf,0,1,dBOMBED);
        setmapflag(mDOOR_DOWN);
        markBmap(-1);
        
        if(nextscr(down)!=0xFFFF)
        {
            setmapflag(nextscr(down), mDOOR_UP);
            markBmap(-1,nextscr(down)-(get_currdmap()<<7));
        }
    }
    
    if(tmpscr->door[2]==dBOMB && isinRect(x,y,0,60,48,98))
    {
        tmpscr->door[2]=dBOMBED;
        putdoor(scrollbuf,0,2,dBOMBED);
        setmapflag(mDOOR_LEFT);
        markBmap(-1);
        
        if(nextscr(left)!=0xFFFF)
        {
            setmapflag(nextscr(left), mDOOR_RIGHT);
            markBmap(-1,nextscr(left)-(get_currdmap()<<7));
        }
    }
    
    if(tmpscr->door[3]==dBOMB && isinRect(x,y,192,60,240,98))
    {
        tmpscr->door[3]=dBOMBED;
        putdoor(scrollbuf,0,3,dBOMBED);
        setmapflag(mDOOR_RIGHT);
        markBmap(-1);
        
        if(nextscr(right)!=0xFFFF)
        {
            setmapflag(nextscr(right), mDOOR_LEFT);
            markBmap(-1,nextscr(right)-(get_currdmap()<<7));
        }
    }
}

// 2.55/3.0 FFC draw layers (mapscr fflayer): the layers the FFC pass (-3) draws, all of them
// unless draw_screen's q30_ffc_layer picks one (newer quests). 2.53 draws every FFC after layer 1;
// so do screen scrolling and the map view here.
enum { Q30_FFC_ALL = 100 };
static int q30_ffc_pass = Q30_FFC_ALL, q30_ffc_pass_also = Q30_FFC_ALL;

// A combo drawn over the screen (layers 1-6, push blocks, overhead combos): opaque, or translucent
// at the layer's opacity. 2.55/3.0 quests (upstream's draw_cmb): a combo with the "transparent"
// animation flag (AF_TRANSPARENT) flips the layer's translucency, and translucent is always 128.
bool combo_transparent(int cmbdat);     // tiles.cpp
static void layer_overcombo(BITMAP *bmp, int x, int y, int cmbdat, int cset, int opacity)
{
    if(tiles_newer_combo_flags)
    {
        if((opacity != 255) != combo_transparent(cmbdat))
            overcombotranslucent(bmp, x, y, cmbdat, cset, 128);
        else
            overcombo(bmp, x, y, cmbdat, cset);
    }
    else if(opacity == 255)
        overcombo(bmp, x, y, cmbdat, cset);
    else
        overcombotranslucent(bmp, x, y, cmbdat, cset, opacity);
}

// 2.55/3.0: a layer the screen has no map for, on which a script put a combo (upstream's
// screen_combo_modify_postroutine makes it valid: q30_scripts_regs.h), is drawn as a layer.
// (A layer without a map is zeroed when its screen loads, so never for 2.53 quests.)
static bool q30_script_made_layer(int type, int tempscreen)
{
    const mapscr &l = (tempscreen == 2 ? tmpscr2 : tmpscr3)[type];
    return (l.valid & mVALID) && !l.data.empty() && q30_active();
}

bool q30_ffc_look(const mapscr *m, int i, int *tx, int *ty, bool *trans);  // q30_scripts_regs.h (2.55/3.0)

bool q30_layer_is_bg(const mapscr *scr, int layer);    // maps.cpp: layer 2 or 3 is a background layer
bool q30_bg_xor(bool flag, int layer);                 // maps.cpp: that flag, flipped by the DMap's

void do_scrolling_layer(BITMAP *bmp, int type, mapscr* layer, int x, int y, bool scrolling, int tempscreen)
{
    static int mf;
    
    switch(type)
    {
    case -4: //overhead FFCs
    case -3:                                                //freeform combos
        for(int i = layer->ffc_count()-1; i >= 0; i--)
        {
            if(type == -3 && q30_ffc_pass != Q30_FFC_ALL && layer->fflayer[i] + 1 != q30_ffc_pass && layer->fflayer[i] + 1 != q30_ffc_pass_also)
                continue;

            if(layer->ffdata[i])
            {
                // (2.55/3.0: upstream's FFCs are sprites, and one drawn takes its uid then, changers
                // and FFCs hidden by the lens too)
                if(sprite::uid_lazy && !(scrolling && (layer->ffflags[i] & ffCARRYOVER) != 0 && tempscreen == 3)
                   && !!(layer->ffflags[i]&ffOVERLAY) == (type==-4))
                    q30_ffc_uid(layer, i);

                if(!(layer->ffflags[i]&ffCHANGER) && (!(layer->ffflags[i]&ffLENSVIS) || lensclk)
                   && !(lensclk && q30_active() && (layer->ffflags[i]&0x2000)))     // (upstream's ffc_lensinvis)
                {
                    if(scrolling && (layer->ffflags[i] & ffCARRYOVER) != 0 && tempscreen == 3)
                        continue; //If scrolling, only draw carryover ffcs from newscr and not oldscr,
                        
                    //otherwise we'll draw the same one twice
                    
                    if(!!(layer->ffflags[i]&ffOVERLAY) == (type==-4)) //what exactly is this supposed to mean?
                    {
                        // (2.55/3.0: upstream's draw_ffc takes the rounded pixel, of where it goes on
                        // the bitmap: a half above the play field or left of it rounds down or right)
                        int tx=q30_ffc_px(layer->ffx[i]);
                        int ty=q30_ffc_px(layer->ffy[i])+playing_field_offset;

                        if(q30_active())
                        {
                            tx=q30_zfix_int(layer->ffx[i]-x*10000L)+x;
                            ty=q30_zfix_int(layer->ffy[i]+(playing_field_offset-y)*10000L)+y;
                        }

                        bool trans=(layer->ffflags[i]&ffTRANS)!=0;
                        
                        // (2.55/3.0: and what a script set of it as a sprite)
                        if(!q30_ffc_look(layer, i, &tx, &ty, &trans))
                            continue;
                        
                        if(trans)
                        {
                            overcomboblocktranslucent(bmp, tx-x, ty-y, layer->ffdata[i], layer->ffcset[i], 1+(layer->ffwidth[i]>>6), 1+(layer->ffheight[i]>>6),128);
                        }
                        else
                        {
                            overcomboblock(bmp, tx-x, ty-y, layer->ffdata[i], layer->ffcset[i], 1+(layer->ffwidth[i]>>6), 1+(layer->ffheight[i]>>6));
                        }
                    }
                }
            }
        }
        
        break;
        
    case -2:                                                //push blocks
        for(int i=0; i<176; i++)
        {
            mf=layer->sflag[i];
            
            if(mf==mfPUSHUD || mf==mfPUSH4 || mf==mfPUSHED || ((mf>=mfPUSHLR)&&(mf<=mfPUSHRINS)))
            {
                layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,layer->data[i],layer->cset[i],255);
            }
            else
            {
                mf=combobuf[layer->data[i]].flag;
                
                if(mf==mfPUSHUD || mf==mfPUSH4 || mf==mfPUSHED || ((mf>=mfPUSHLR)&&(mf<=mfPUSHRINS)))
                {
                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,layer->data[i],layer->cset[i],255);
                }
            }
        }
        
        break;
        
    case -1:                                                //over combo
        for(int i=0; i<176; i++)
        {
//        if (combobuf[layer->data[i]].type==cOLD_OVERHEAD)
            // (2.55/3.0: a combo with the "overhead" animation flag, AF_OVERHEAD 0x40, too)
            if(combo_class_buf[combobuf[layer->data[i]].type].overhead
               || (tiles_newer_combo_flags && (combobuf[layer->data[i]].animflags & 0x40)))
            {
                layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,layer->data[i],layer->cset[i],255);
            }
        }
        
        break;
        
    case 0:
    
        //case 1:
        //case 2:
    case 3:
    case 4:
    case 5:
        if(TransLayers || layer->layeropacity[type]==255)
        {
            if(layer->layermap[type]>0 || q30_script_made_layer(type, tempscreen))
            {
                if(scrolling)
                {
                    if(layer->layeropacity[type]==255)
                    {
                        if(tempscreen==2)
                        {
                            for(int i=0; i<176; i++)
                            {
                                layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i],255);
                            }
                        }
                        else
                        {
                            for(int i=0; i<176; i++)
                            {
                                layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i],255);
                            }
                        }
                    }
                    else
                    {
                        if(tempscreen==2)
                        {
                            for(int i=0; i<176; i++)
                            {
                                layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i],layer->layeropacity[type]);
                            }
                        }
                        else
                        {
                            for(int i=0; i<176; i++)
                            {
                                layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i],layer->layeropacity[type]);
                            }
                        }
                    }
                }
                else
                {
                    if(layer->layeropacity[type]==255)
                    {
                        if(tempscreen==2)
                        {
                            for(int i=0; i<176; i++)
                            {
                                layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i],255);
                            }
                        }
                        else
                        {
                            for(int i=0; i<176; i++)
                            {
                                layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i],255);
                            }
                        }
                    }
                    else
                    {
                        if(tempscreen==2)
                        {
                            for(int i=0; i<176; i++)
                            {
                                layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i],layer->layeropacity[type]);
                            }
                        }
                        else
                        {
                            for(int i=0; i<176; i++)
                            {
                                layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i],layer->layeropacity[type]);
                            }
                        }
                    }
                }
            }
        }
        
        break;
        
    case 1:
        if(TransLayers || layer->layeropacity[type]==255)
        {
            if(layer->layermap[type]>0 || q30_script_made_layer(type, tempscreen))
            {
                if(scrolling)
                {
                    if(layer->layeropacity[type]==255)
                    {
                        if(q30_layer_is_bg(layer, 2))
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i]);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i]);
                                }
                            }
                        }
                        else
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i],255);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i],255);
                                }
                            }
                        }
                    }
                    else
                    {
                        if(q30_layer_is_bg(layer, 2))
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i]);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i]);
                                }
                            }
                        }
                        else
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i],layer->layeropacity[type]);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i],layer->layeropacity[type]);
                                }
                            }
                        }
                    }
                }
                else
                {
                    if(layer->layeropacity[type]==255)
                    {
                        if(q30_layer_is_bg(layer, 2))
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i]);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i]);
                                }
                            }
                        }
                        else
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i],255);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i],255);
                                }
                            }
                        }
                    }
                    else
                    {
                        if(q30_layer_is_bg(layer, 2))
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i]);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i]);
                                }
                            }
                        }
                        else
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i],layer->layeropacity[type]);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i],layer->layeropacity[type]);
                                }
                            }
                        }
                    }
                }
            }
        }
        
        break;
        
    case 2:
        if(TransLayers || layer->layeropacity[type]==255)
        {
            if(layer->layermap[type]>0 || q30_script_made_layer(type, tempscreen))
            {
                if(scrolling)
                {
                    if(layer->layeropacity[type]==255)
                    {
                        if(q30_layer_is_bg(layer, 3)&&!q30_layer_is_bg(layer, 2))
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i]);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i]);
                                }
                            }
                        }
                        else
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i],255);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i],255);
                                }
                            }
                        }
                    }
                    else
                    {
                        if(q30_layer_is_bg(layer, 3)&&!q30_layer_is_bg(layer, 2))
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i]);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i]);
                                }
                            }
                        }
                        else
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i],layer->layeropacity[type]);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i],layer->layeropacity[type]);
                                }
                            }
                        }
                    }
                }
                else
                {
                    if(layer->layeropacity[type]==255)
                    {
                        if(q30_layer_is_bg(layer, 3)&&!q30_layer_is_bg(layer, 2))
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i]);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i]);
                                }
                            }
                        }
                        else
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i],255);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i],255);
                                }
                            }
                        }
                    }
                    else
                    {
                        if(q30_layer_is_bg(layer, 3)&&!q30_layer_is_bg(layer, 2))
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i]);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    putcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i]);
                                }
                            }
                        }
                        else
                        {
                            if(tempscreen==2)
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr2[type].data[i],tmpscr2[type].cset[i],layer->layeropacity[type]);
                                }
                            }
                            else
                            {
                                for(int i=0; i<176; i++)
                                {
                                    layer_overcombo(bmp,((i&15)<<4)-x,(i&0xF0)+playing_field_offset-y,tmpscr3[type].data[i],tmpscr3[type].cset[i],layer->layeropacity[type]);
                                }
                            }
                        }
                    }
                }
            }
        }
        
        break;
    }
}


// 2.55+ push blocks. qr_PUSHBLOCK_SPRITE_LAYER off: the moving block is drawn with the
// layer it belongs to. On (and in every 2.53 quest) it stays with the sprites.
static void q30_draw_block_on(BITMAP *dest, int layer)
{
    if(!q30_compat_rule(Q30_QR_PUSHBLOCK_SPRITE_LAYER) && q30_mblock_layer() == layer)
        mblock2.draw(dest);
}

// Push blocks on layers 1 and 2 go on the push block layer too.
static void q30_draw_layer_blocks(BITMAP *dest, int x, int y)
{
    if(!q30_quest_rule(Q30_QR_PUSHBLOCK_LAYER_1_2))
        return;

    for(int i = 0; i < 2; ++i)
        if(tmpscr2[i].valid && !tmpscr2[i].data.empty())
            do_layer(dest, -2, &tmpscr2[i], x, y, 2);
}

void do_layer(BITMAP *bmp, int type, mapscr* layer, int x, int y, int tempscreen, bool scrolling, bool drawprimitives)
{
    bool showlayer = true;
    
    switch(type)
    {
    case -4:
    case -3:
        if(!show_ffcs)
        {
            showlayer = false;
        }
        
        break;
        
    case -2:
        if(!show_layer_push)
        {
            showlayer = false;
        }
        
        break;
        
    case -1:
        if(!show_layer_over)
        {
            showlayer = false;
        }
        
        break;
        
    case 0:
        if(!show_layer_1)
        {
            showlayer = false;
        }
        
        break;
        
    case 1:
        if(!show_layer_2)
        {
            showlayer = false;
        }
        
        break;
        
    case 2:
        if(!show_layer_3)
        {
            showlayer = false;
        }
        
        break;
        
    case 3:
        if(!show_layer_4)
        {
            showlayer = false;
        }
        
        break;
        
    case 4:
        if(!show_layer_5)
        {
            showlayer = false;
        }
        
        break;
        
    case 5:
        if(!show_layer_6)
        {
            showlayer = false;
        }
        
        break;
    }
    
    if(type==(int)(layer->lens_layer&7) && ((layer->lens_layer&llLENSSHOWS && !lensclk) || (layer->lens_layer&llLENSHIDES && lensclk))
       && (!q30_active() || q30_version_rule(420)))
    {
        showlayer = false;
    }

    // 2.55/3.0: any number of layers, and any screen drawn (a region's others, the two of a scroll):
    // the combos by its own settings, scripts' drawing by the region's top-left screen's
    bool q30_combos = true, q30_draws = true;

    if(type >= 0 && type <= 5 && q30_active())
    {
        const int index = q30_screen_index(layer);

        q30_combos = index < 0 || !(q30_screen_lens_hides(index, type + 1, lensclk != 0)
                                    || (q30_screen_hidden_layers(index, false) & (1 << (type + 1))));
        q30_draws = !q30_screen_lens_hides(currmap * MAPSCRS + q30_region_origin(), type + 1, lensclk != 0);
    }
    
    if(showlayer)
    {
        // a 2.55/3.0 screen's hidden layer: its combos aren't drawn, its script drawing still is
        // (upstream do_layer; none for 2.53 quests)
        if(layer != q30_layer_draws_only && q30_combos)
            do_scrolling_layer(bmp, type, layer, x, y, scrolling, tempscreen);

        if(drawprimitives && type >= 0 && type <= 5 && q30_draws)
        {
            // (a scrolling region's camera moves them with the screen; 0 otherwise)
            do_primitives(bmp, type+1, layer, -q30_draw_cam_x,  playing_field_offset - q30_draw_cam_y);
        }
    }
}


// Called by do_walkflags
void put_walkflags(BITMAP *dest,int x,int y,int xofs,int yofs, word cmbdat,int lyr)
{
    newcombo c = combobuf[cmbdat];
    
    int xx = x-xofs;
    int yy = y+playing_field_offset-yofs;
    
    for(int i=0; i<4; i++)
    {
        int tx=((i&2)<<2)+xx;
        int ty=((i&1)<<3)+yy;
        
        if(lyr==0 && iswater(cmbdat)!=0 && get_bit(quest_rules, qr_DROWN))
            rectfill(dest,tx,ty,tx+7,ty+7,makecol(85,85,255));
            
        if(c.walk&(1<<i) && !(iswater_type(c.type) && DRIEDLAKE))  // Check for dried lake (watertype && not water)
        {
            if(c.type==cLADDERHOOKSHOT && isstepable(cmbdat) && ishookshottable(xx,yy))
            {
                for(int k=0; k<8; k+=2)
                    for(int j=0; j<8; j+=2)
                        rectfill(dest,tx+k,ty+j,tx+k+1,ty+j+1,((k+j)/2)%2 ? makecol(165,105,8) : makecol(170,170,170));
            }
            else
            {
                int color = makecol(255,85,85);
                
                if(isstepable(cmbdat))
                    color=makecol(165,105,8);
                else if((c.type==cHOOKSHOTONLY || c.type==cLADDERHOOKSHOT) && ishookshottable(xx,yy))
                    color=makecol(170,170,170);
                    
                rectfill(dest,tx,ty,tx+7,ty+7,color);
            }
        }
    }
    
    // Draw damage combos
    bool dmg = combo_class_buf[combobuf[MAPCOMBO2(-1,xx,yy)].type].modify_hp_amount
               || combo_class_buf[combobuf[MAPCOMBO2(0,xx,yy)].type].modify_hp_amount
               || combo_class_buf[combobuf[MAPCOMBO2(1,xx,yy)].type].modify_hp_amount;
               
    if(dmg)
    {
        for(int k=0; k<16; k+=2)
            for(int j=0; j<16; j+=2)
                if(((k+j)/2)%2)
                    rectfill(dest,x+k,y+j,x+k+1,y+j+1,vc(14));
    }
}

// Walkflags L4 cheat
void do_walkflags(BITMAP *dest,mapscr* layer,int x, int y, int tempscreen)
{
    if(q30_active())    // (2.55/3.0: draw_screen shows them as 3.0 does when it is done; here a scroll's screens)
    {
        if(dest==framebuf)
            q30_show_scroll(dest, layer, tempscreen==3, x, y);
            
        return;
    }
    
    if(show_walkflags)
    {
        for(int i=0; i<176; i++)
        {
            put_walkflags(dest,((i&15)<<4),(i&0xF0),x,y,layer->data[i], 0);
        }
        
        int layermap;
        
        for(int k=0; k<2; k++)
        {
            layermap=layer->layermap[k%2];
            
            if(layermap>0)
            {
                if(tempscreen==2)
                {
                    for(int i=0; i<176; i++)
                    {
                        put_walkflags(temp_buf,((i&15)<<4),(i&0xF0),x,y,tmpscr2[k].data[i], k%2+1);
                        put_walkflags(scrollbuf,((i&15)<<4),(i&0xF0),x,y,tmpscr2[k].data[i], k%2+1);
                    }
                }
                else
                {
                    for(int i=0; i<176; i++)
                    {
                        put_walkflags(temp_buf,((i&15)<<4),(i&0xF0),x,y,tmpscr3[k].data[i], k%2+1);
                        put_walkflags(scrollbuf,((i&15)<<4),(i&0xF0),x,y,tmpscr3[k].data[i], k%2+1);
                    }
                }
            }
        }
    }
}

static bool q30_classic_drawing_order();
void q30_draw_script_layer(BITMAP *bmp, int layer);

// A loopy maze in a 3.0 scrolling region: the maze is drawn again all around, and what stands on the
// screens next to it must not show there. As upstream has it: in the classic drawing order the
// enemies and items of other screens, and scripts' drawings on their layers, stay within the maze's
// screen (its draw_smooth_maze); in the newer one all it sorts does.
class q30_maze_clip
{
    BITMAP *under;
    const bool on;
    
public:
    q30_maze_clip(bool want) : under(NULL), on(want && q30_region_on() && q30_maze_repeats(0,0)) {}
    ~q30_maze_clip()
    {
        clip(false);
    }
    
    void clip(bool within)
    {
        if(!on || within == (under != NULL))
            return;
            
        if(within)
            under = q30_region_maze_sprites_begin(framebuf);
        else
        {
            q30_region_maze_sprites_end(framebuf, under);
            under = NULL;
        }
    }
    static bool foreign(sprite *s)
    {
        const int scr = q30_region_sprite_screen(s->getUID());
        return scr >= 0 && scr != currscr;
    }
    void draw(sprite_list &list)
    {
        if(!on)
        {
            list.draw(framebuf,true);
            return;
        }
        
        for(int i=0; i<list.Count(); i++)
        {
            clip(foreign(list.spr(i)));
            list.spr(i)->draw(framebuf);
        }
        
        clip(false);
    }
    void drawshadow(sprite_list &list, bool trans)
    {
        if(!on)
        {
            list.drawshadow(framebuf,trans,true);
            return;
        }
        
        for(int i=0; i<list.Count(); i++)
        {
            if(foreign(list.spr(i)))
                clip(true);     // (and the rest of the list with it, as upstream's drawshadow_smooth_maze)
                
            list.spr(i)->drawshadow(framebuf,trans);
        }
        
        clip(false);
    }
    void script_layer(int layer)
    {
        clip(true);
        q30_draw_script_layer(framebuf, layer);
        clip(false);
    }
};

// 2.55+ quest rules qr_WEAPONSHADOWS (649) and qr_ITEMSHADOWS (650): weapons and items in the
// air cast the shadow sprite, drawn just before them as upstream's draw() does. Off for 2.53.
static bool q30_casts_air_shadow(sprite *s, bool items_list)
{
    if(double(s->z) + s->q30_fz_px() <= 0 || !q30_quest_rule(items_list ? 650 : 649))
        return false;

    return !items_list || !((((item *)s)->pickup & ipNODRAW) || ((item *)s)->tile == 0);
}

static void q30_draw_air_shadow(BITMAP *dest, sprite *s, bool items_list, bool trans);

static void q30_draw_air_shadows(sprite_list &list, bool items_list, int behind, q30_maze_clip *maze = NULL)
{
    if(!q30_quest_rule(items_list ? 650 : 649))
        return;

    bool trans = get_bit(quest_rules, qr_TRANSSHADOWS) != 0;

    for(int i = 0; i < list.Count(); ++i)
    {
        sprite *s = list.spr(i);

        if(s->q30_hz() <= 0)
            continue;

        if(items_list)
        {
            item *it = (item *)s;

            if((it->pickup & ipNODRAW) || it->tile == 0)
                continue;
        }
        else if(behind >= 0 && ((weapon *)s)->behind != (behind != 0))
            continue;

        if(maze)
            maze->clip(q30_maze_clip::foreign(s));

        q30_draw_air_shadow(framebuf, s, items_list, trans);
    }

    if(maze)
        maze->clip(false);
}

static void q30_draw_air_shadow(BITMAP *dest, sprite *s, bool items_list, bool trans)
{
    int aframe = 0;

    if(items_list)
        aframe = ((item *)s)->aframe;
    else
    {
        // upstream weapon::animate_graphics: the shadow sprite plays its own frames, a step
        // each game frame the weapon is in the air
        struct ShadowAnim { int last, clk, fr; };
        static std::map<long, ShadowAnim> anims;

        if(anims.size() > 256)
            anims.clear();

        ShadowAnim &a = anims[s->getUID()];

        if(a.last != frame)
        {
            a.last = frame;

            if(++a.clk >= zc_max((int)wpnsbuf[iwShadow].speed, 1))
            {
                a.clk = 0;

                if(++a.fr >= zc_max((int)wpnsbuf[iwShadow].frames, 1))
                    a.fr = 0;
            }
        }

        aframe = a.fr;
    }

    int keep = s->shadowtile;
    s->shadowtile = wpnsbuf[iwShadow].tile + aframe;
    s->sprite::drawshadow(dest, trans);
    s->shadowtile = keep;
}

extern long zasm30_ffscript_version;     // ffscript.cpp: 0 for a 2.53 quest
extern dword q255_compat_rule_version;

void q30_draw_script_layer(BITMAP *bmp, int layer)
{
    if(!zasm30_ffscript_version || !script_drawing_commands.Count())
        return;

    do_primitives(bmp, layer, tmpscr, -q30_draw_cam_x, playing_field_offset - q30_draw_cam_y);
}

// (upstream turns the rule on for quests saved before compat version 90)
static bool q30_classic_drawing_order()
{
    enum { QR_CLASSIC_DRAWING_ORDER = 469 };
    return q255_compat_rule_version < 90 || q30_quest_rule(QR_CLASSIC_DRAWING_ORDER);
}

// ---- 2.55/3.0's newer drawing order (qr_CLASSIC_DRAWING_ORDER off) -------------------------------
//
// Upstream's draw_screen puts the sprites, their shadows, Link and the moving push block in one list, by
// height, and draws it in parts between the layers: up to each of the init data's Z thresholds.
extern word q30_sprite_z_thresholds[5];     // q255_init.cpp: ground, 3, 4, overhead, 5

struct Q30Sorted
{
    enum Kind { SHADOW, SPRITE, ENEMY, HERO, BLOCK, PORTALS };
    Kind kind;
    sprite *s;
    double z, y;
    bool behind;
    long uid;

    // upstream's SpriteSorter
    bool operator<(const Q30Sorted &o) const
    {
        if(z != o.z)
            return z < o.z;

        if((kind == SHADOW) != (o.kind == SHADOW))
            return kind == SHADOW;

        if(behind != o.behind)
            return behind;

        if(q30_quest_rule(470) && y != o.y)     // qr_YSORT_SPRITES
            return y < o.y;

        const bool hero = s == &Link, ohero = o.s == &Link;     // (Link over whatever is level with him)

        if(hero || ohero)
            return !hero;

        return uid < o.uid;
    }
};

static std::vector<Q30Sorted> q30_sorted;
static size_t q30_sorted_at = 0;

static void q30_sort_add(Q30Sorted::Kind kind, sprite *s, bool behind = false)
{
    Q30Sorted e;
    e.kind = kind;
    e.s = s;
    e.behind = behind;
    e.uid = s ? s->getUID() : 0;
    e.z = kind == Q30Sorted::SHADOW || !s ? 0 : double(s->z) + s->q30_fz_px();
    e.y = s ? double(s->y) + (kind == Q30Sorted::SHADOW ? 0 : (double)s->yofs) + s->tysz * 8 : 0;
    q30_sorted.push_back(e);
}

static void q30_sort_sprites(bool link, bool shadows_now)
{
    q30_sorted.clear();
    q30_sorted_at = 0;

    if(drawguys)
    {
        for(int i = 0; i < chainlinks.Count(); ++i)
            q30_sort_add(Q30Sorted::SPRITE, chainlinks.spr(i));

        sprite_list *lists[3] = { &Lwpns, &Ewpns, &items };

        for(int l = 0; l < 3; ++l)
            for(int i = 0; i < lists[l]->Count(); ++i)
            {
                sprite *s = lists[l]->spr(i);
                q30_sort_add(Q30Sorted::SPRITE, s, l < 2 && ((weapon *)s)->behind);

                if(q30_casts_air_shadow(s, l == 2))
                    q30_sort_add(Q30Sorted::SHADOW, s);
            }

        const bool enemy_shadows = get_bit(quest_rules, qr_SHADOWS) && shadows_now;

        for(int i = 0; i < guys.Count(); ++i)
        {
            sprite *s = guys.spr(i);
            q30_sort_add(Q30Sorted::ENEMY, s);

            if(enemy_shadows && double(s->z) + s->q30_fz_px() > 0)
                q30_sort_add(Q30Sorted::SHADOW, s);
        }
    }

    if(link)
    {
        q30_sort_add(Q30Sorted::HERO, &Link);

        if(double(Link.getZ()) + Link.q30_fz_px() > 0 && shadows_now)
            q30_sort_add(Q30Sorted::SHADOW, &Link);
    }

    q30_sort_add(Q30Sorted::PORTALS, NULL);

    if(q30_compat_rule(Q30_QR_PUSHBLOCK_SPRITE_LAYER))
        q30_sort_add(Q30Sorted::BLOCK, &mblock2);

    std::stable_sort(q30_sorted.begin(), q30_sorted.end());
}

// upstream's draw_sprites: those left that are lower than upto (65535: all)
static void q30_draw_sorted(BITMAP *dest, word upto)
{
    void q30_draw_script_portals(BITMAP *dest);     // q30_scripts_sys.h
    const bool trans = get_bit(quest_rules, qr_TRANSSHADOWS) != 0;

    for(; q30_sorted_at < q30_sorted.size(); ++q30_sorted_at)
    {
        const Q30Sorted &e = q30_sorted[q30_sorted_at];

        if(upto != 0xFFFF && e.z >= upto)
            break;

        switch(e.kind)
        {
        case Q30Sorted::SHADOW:
            if(e.s == &Link)
                Link.drawshadow(dest, trans);
            else if(dynamic_cast<enemy *>(e.s))
                e.s->drawshadow(dest, trans);
            else
                q30_draw_air_shadow(dest, e.s, dynamic_cast<item *>(e.s) != NULL, trans);
            break;

        case Q30Sorted::HERO:
            decorations.draw2(dest, true);
            Link.draw(dest);
            q30_draw_lift(dest);
            decorations.draw(dest, true);
            q30_draw_bugnet(dest);

            for(int i = 0; i < guys.Count(); ++i)   // (an enemy that holds him goes over him)
            {
                enemy *g = (enemy *)guys.spr(i);

                if((g->family == eeWALK && ((eStalfos *)g)->haslink) || (g->family == eeWALLM && ((eWallM *)g)->haslink))
                    guys.spr(i)->draw(dest);
            }
            break;

        case Q30Sorted::BLOCK:
            mblock2.draw(dest);
            q30_draw_script_layer(dest, Q30_SPLAYER_MOVINGBLOCK);
            break;

        case Q30Sorted::PORTALS:
            q30_draw_mirror_portal(dest);
            q30_draw_script_portals(dest);
            break;

        case Q30Sorted::ENEMY:
            e.s->draw(dest);
            e.s->draw2(dest);
            break;

        default:
            e.s->draw(dest);
        }
    }
}

bool q30_new_layer_draw_order()
{
    enum { QR_OLD_LAYER_DRAW_ORDER = 581 };

    if(!zasm30_ffscript_version)
        return false;

    // upstream turns the rule on for quests saved before it, when they draw in the classic order
    const bool classic = q30_classic_drawing_order();
    const bool old_order = q30_quest_rule(QR_OLD_LAYER_DRAW_ORDER) || (q255_compat_rule_version < 110 && classic);
    return !old_order;
}

// The script drawings over an open subscreen (upstream's do_script_draws after draw_subscrs in
// dosubscr): every layer in its order, at the playing field offset. Nothing for 2.53 quests.
void q30_draw_subscreen_scripts(BITMAP *bmp)
{
    if(!zasm30_ffscript_version || !script_drawing_commands.Count())
        return;

    mapscr *scr = &tmpscr[0];
    const bool l2 = (q30_layer_is_bg(scr, 2)) != 0, l3 = (q30_layer_is_bg(scr, 3)) != 0;
    const bool new_order = q30_new_layer_draw_order();
    const int y = playing_field_offset;

    if(new_order)
        for(int l = -7; l <= -4; ++l)
            do_primitives(bmp, l, scr, 0, y);

    if(!new_order && l2) do_primitives(bmp, 2, scr, 0, y);
    if(l3) do_primitives(bmp, 3, scr, 0, y);

    if(new_order)
    {
        do_primitives(bmp, -3, scr, 0, y);
        if(l2) do_primitives(bmp, 2, scr, 0, y);
        do_primitives(bmp, -2, scr, 0, y);
        do_primitives(bmp, -1, scr, 0, y);
    }

    do_primitives(bmp, 0, scr, 0, y);
    do_primitives(bmp, 1, scr, 0, y);
    if(!l2) do_primitives(bmp, 2, scr, 0, y);
    if(!l3) do_primitives(bmp, 3, scr, 0, y);

    for(int l = 4; l <= 7; ++l)
        do_primitives(bmp, l, scr, 0, y);
}

// Is layer 2 or 3 of the screen a background layer? Its "layer is background" flag, which in a
// 2.55/3.0 quest the DMap's flips (upstream's XOR with dmfLAYER2BG / dmfLAYER3BG).
bool q30_layer_is_bg(const mapscr *scr, int layer)
{
    return q30_bg_xor((scr->flags7 & (layer == 3 ? fLAYER3BG : fLAYER2BG)) != 0, layer);
}

// `flag` (a screen's "layer is background", or of either of two screens while scrolling) flipped by
// the DMap's own in a 2.55/3.0 quest (upstream's XOR with dmfLAYER2BG / dmfLAYER3BG); 2.53 has no such flag.
bool q30_bg_xor(bool flag, int layer)
{
    return zasm30_ffscript_version && (DMaps[currdmap].flags & (layer == 3 ? 0x020000 : 0x040000)) ? !flag : flag;
}

// Is the script drawing (and the particles) on layer 2 or 3 drawn with the background layers?
// 2.55/3.0: by the region's origin screen's flag (upstream's origin_scr), which can differ from
// the flag of the screen Link is on; 2.53: by this screen's, as its combos.
static bool q30_layer_draws_bg(mapscr *this_screen, int layer)
{
    if(!zasm30_ffscript_version)
        return q30_layer_is_bg(this_screen, layer);

    const int o = q30_region_origin();
    const size_t idx = (size_t)currmap * MAPSCRS + o;
    return q30_layer_is_bg((o == currscr || idx >= TheMaps.size()) ? this_screen : &TheMaps[idx], layer);
}

// Layer type+1 (2 or 3) with its combos, its script drawing, or both (do_layer).
static void q30_layer_parts(BITMAP *bmp, int type, mapscr *scr, int x, int y, bool combos, bool draws)
{
    if(combos)
        do_layer(bmp, type, scr, x, y, 2, false, draws);
    else if(draws)
    {
        q30_layer_draws_only = scr;
        do_layer(bmp, type, scr, x, y, 2, false, true);
        q30_layer_draws_only = NULL;
    }
}

// The newer drawing order: a layer's combos (combos), the sprites lower than upto, then its script drawing (draws)
static void q30_layer_sprites(BITMAP *bmp, int type, mapscr *scr, bool combos, bool draws, word upto)
{
    int cx = 0, cy = 0;

    if(q30_region_camera_used())
    {
        q30_region_camera(int(Link.getX()), int(Link.getY()), &cx, &cy);
        q30_layer_draws_only = combos ? NULL : scr;     // (the other screens' combos by their own flags)
        q30_region_upper_layer(bmp, type, scr, false);
        q30_layer_draws_only = NULL;
    }
    else if(combos)
        do_layer(bmp, type, scr, 0, 0, 2);

    q30_draw_sorted(bmp, upto);
    q30_layer_parts(bmp, type, scr, cx, cy, false, draws);
}

// 2.55/3.0 scrolling: a layer's script drawing alone, once that layer of both screens is drawn
// (upstream's do_layer_primitives)
void q30_layer_draws(BITMAP *bmp, int type, mapscr *scr)
{
    q30_layer_parts(bmp, type, scr, 0, 0, false, true);
}

// Layer 2 or 3 drawn as a background layer: its combos (combos) and its script drawing and
// particles (draws), which 2.55/3.0 quests decide apart (draw_screen).
static void draw_background_layer2(BITMAP *lower, mapscr* this_screen, bool combos, bool draws)
{
    q30_layer_parts(lower, 1, this_screen, q30_draw_cam_x, q30_draw_cam_y, combos, draws);

    if(combos)
        q30_draw_block_on(lower, 2);

    for(int pcounter=0; draws && pcounter<particles.Count(); pcounter++)
    {
        if(((particle*)particles.spr(pcounter))->layer==1)
        {
            particles.spr(pcounter)->draw(lower);
        }
    }
}

static void draw_background_layer3(BITMAP *lower, mapscr* this_screen, bool combos, bool draws)
{
    q30_layer_parts(lower, 2, this_screen, q30_draw_cam_x, q30_draw_cam_y, combos, draws);

    for(int pcounter=0; draws && pcounter<particles.Count(); pcounter++)
    {
        if(((particle*)particles.spr(pcounter))->layer==2)
        {
            particles.spr(pcounter)->draw(lower);
        }
    }
}

// Newer quests: the FFCs of draw layer `pass` (and `also`: a background layer 2 or 3 draws those
// on -2 or -3), as upstream's do_ffc_layer, on the lower canvas (lower) or on temp_buf and
// scrollbuf with the layers above the sprites. Nothing for 2.53 quests, whose FFCs all draw on 1.
static void q30_ffc_layer(BITMAP *bmp, int pass, int also, mapscr *scr, bool lower)
{
    if(!zasm30_ffscript_version)
        return;

    q30_ffc_pass = pass;
    q30_ffc_pass_also = also;

    if(lower)
    {
        q30_region_lower_layer(bmp, Q30_LOWER_FFCS);
        do_layer(bmp, -3, scr, q30_draw_cam_x, q30_draw_cam_y, 2);
    }
    else
    {
        if(q30_region_camera_used()) q30_region_upper_layer(bmp, -3, scr, false);
        else do_layer(bmp, -3, scr, 0, 0, 2);
        if(bmp != scrollbuf)
            do_layer(scrollbuf, -3, scr, 0, 0, 2);
    }

    q30_ffc_pass = q30_ffc_pass_also = Q30_FFC_ALL;
}

void draw_screen(mapscr* this_screen, bool showlink)
{

    //The Plan:
    //1. Draw some layers onto scrollbuf with clipping
    //2. Blit scrollbuf onto framebuf
    //3. Draw some sprites onto framebuf
    //4. Blit framebuf onto temp_buf
    //5. Draw some layers onto temp_buf and scrollbuf
    //6. Blit temp_buf onto framebuf with clipping
    //6b. Draw the subscreen onto temp_buf, without clipping
    //7. Draw some flying sprites onto framebuf
    //8. Blit frame_buf onto temp_buf
    //9. Draw some layers onto temp_buf
    //10. Blit temp_buf onto framebuf with clipping
    //11. Draw some text on framebuf and scrollbuf
    //12. Draw the subscreen onto framebuf, without clipping
    clear_bitmap(framebuf);
    set_clip_rect(framebuf,0,0,256,zc_view_h);
    
    clear_bitmap(temp_buf);
    set_clip_state(temp_buf,1);
    set_clip_rect(temp_buf,draw_screen_clip_rect_x1,draw_screen_clip_rect_y1,draw_screen_clip_rect_x2,draw_screen_clip_rect_y2);
    
    int cmby2=0;
    int pcounter;
    
    //1. Draw some layers onto temp_buf
    clear_bitmap(scrollbuf);
    // 3.0 scrolling region with the camera off the screen's grid: the lower layers of this screen
    // and the others it shows go on a canvas around this one (q30_draw_cam_x/y place this screen
    // on it), and the camera's window of it goes to scrollbuf at the end. Otherwise scrollbuf, at 0.
    // (q30_region_lower_layer: that layer of the other screens in view, before this screen's;
    // nothing otherwise)
    BITMAP *lower = q30_region_lower_begin(scrollbuf);

    // Layers 2 and 3 as background layers: the combos by this screen's flag, the script drawing
    // and particles on them by the region origin's in 2.55/3.0 quests (q30_layer_draws_bg; the
    // same flag for 2.53 quests).
    const bool l2bg = q30_layer_is_bg(this_screen, 2), l3bg = q30_layer_is_bg(this_screen, 3);
    const bool l2bg_draws = q30_layer_draws_bg(this_screen, 2), l3bg_draws = q30_layer_draws_bg(this_screen, 3);

    // Newer quests in upstream's layer order: script layers -7..-4 under everything, background
    // layer 3, script layer -3, background layer 2, script layers -2 and -1, then layer 0.
    // 2.53 quests (and newer ones with the old order) keep background layer 2 under 3.
    if(q30_new_layer_draw_order())
    {
        for(int l = -7; l <= -4; ++l)
        {
            q30_ffc_layer(lower, l, l, this_screen, true);
            q30_draw_script_layer(lower, l);
        }

        q30_region_lower_layer(lower, Q30_LOWER_BG3);
        if(l3bg || l3bg_draws)
            draw_background_layer3(lower, this_screen, l3bg, l3bg_draws);

        q30_ffc_layer(lower, -3, l3bg ? 3 : -3, this_screen, true);
        q30_draw_script_layer(lower, -3);

        q30_region_lower_layer(lower, Q30_LOWER_BG2);
        if(l2bg || l2bg_draws)
            draw_background_layer2(lower, this_screen, l2bg, l2bg_draws);

        q30_ffc_layer(lower, -2, l2bg ? 2 : -2, this_screen, true);
        q30_draw_script_layer(lower, -2);
        q30_ffc_layer(lower, -1, -1, this_screen, true);
        q30_draw_script_layer(lower, -1);
    }
    else
    {
        q30_region_lower_layer(lower, Q30_LOWER_BG2);
        if(l2bg || l2bg_draws)
            draw_background_layer2(lower, this_screen, l2bg, l2bg_draws);

        q30_ffc_layer(lower, -2, l2bg ? 2 : -2, this_screen, true);

        q30_region_lower_layer(lower, Q30_LOWER_BG3);
        if(l3bg || l3bg_draws)
            draw_background_layer3(lower, this_screen, l3bg, l3bg_draws);

        q30_ffc_layer(lower, -3, l3bg ? 3 : -3, this_screen, true);
    }
    
    q30_region_lower_layer(lower, Q30_LOWER_LAYER0);
    putscr(lower,-q30_draw_cam_x,playing_field_offset-q30_draw_cam_y,this_screen);
    q30_draw_block_on(lower, 0);
    
    // Lens hints, then primitives, then particles.
    if((lensclk || (get_debug() && key[KEY_L])) && !get_bit(quest_rules, qr_OLDLENSORDER))
    {
        draw_lens_under(q30_region_lower_local(lower), false);
        q30_draw_script_layer(lower, Q30_SPLAYER_LENS_UNDER_1);
    }
    
    if(show_layer_0 && !(q30_active() && q30_screen_lens_hides(currmap * MAPSCRS + currscr, 0, lensclk != 0)))
        do_primitives(lower, 0, this_screen, -q30_draw_cam_x, playing_field_offset-q30_draw_cam_y);
        
    for(pcounter=0; pcounter<particles.Count(); pcounter++)
    {
        if(((particle*)particles.spr(pcounter))->layer==-3)
        {
            particles.spr(pcounter)->draw(lower);
        }
    }
    
    q30_ffc_layer(lower, 0, 0, this_screen, true);
    
    set_clip_rect(scrollbuf,draw_screen_clip_rect_x1,draw_screen_clip_rect_y1,draw_screen_clip_rect_x2,draw_screen_clip_rect_y2);
    
    if(!(get_bit(quest_rules,qr_LAYER12UNDERCAVE)))
    {
        if(showlink &&
                ((Link.getAction()==climbcovertop)||(Link.getAction()==climbcoverbottom)))
        {
            if(Link.getAction()==climbcovertop)
            {
                cmby2=16;
            }
            else if(Link.getAction()==climbcoverbottom)
            {
                cmby2=-16;
            }
            
            decorations.draw2(lower,true);
            Link.draw(lower);
            decorations.draw(lower,true);
            int ccx = (int)(Link.getClimbCoverX());
            int ccy = (int)(Link.getClimbCoverY());
            
            overcombo(lower,ccx-q30_draw_cam_x,ccy+cmby2+playing_field_offset-q30_draw_cam_y,MAPCOMBO(ccx,ccy+cmby2),MAPCSET(ccx,ccy+cmby2));
            putcombo(lower,ccx-q30_draw_cam_x,ccy+playing_field_offset-q30_draw_cam_y,MAPCOMBO(ccx,ccy),MAPCSET(ccx,ccy));
            
            if(int(Link.getX())&15)
            {
                overcombo(lower,ccx+16-q30_draw_cam_x,ccy+cmby2+playing_field_offset-q30_draw_cam_y,MAPCOMBO(ccx+16,ccy+cmby2),MAPCSET(ccx+16,ccy+cmby2));
                putcombo(lower,ccx+16-q30_draw_cam_x,ccy+playing_field_offset-q30_draw_cam_y,MAPCOMBO(ccx+16,ccy),MAPCSET(ccx+16,ccy));
            }
        }
    }
    
    // 2.55/3.0, qr_HERO_DIVE_UNDER_LAYER_1
    const bool q30_dived = showlink && q30_quest_rule(468) && Link.isDiving() && Link.getAction()!=climbcovertop && Link.getAction()!=climbcoverbottom;

    if(q30_dived)
    {
        Link.draw_under(lower);
        decorations.draw2(lower,true);
        Link.draw(lower);
        decorations.draw(lower,true);
    }

    q30_region_lower_layer(lower, Q30_LOWER_LAYER1);
    do_layer(lower,0, this_screen, q30_draw_cam_x, q30_draw_cam_y, 2, false, true); // LAYER 1
    q30_draw_block_on(lower, 1);
    
    for(pcounter=0; pcounter<particles.Count(); pcounter++)
    {
        if(((particle*)particles.spr(pcounter))->layer==0)
        {
            particles.spr(pcounter)->draw(lower);
        }
    }
    
    if(zasm30_ffscript_version)
        q30_ffc_layer(lower, 1, 1, this_screen, true);  // newer quests: only those on layer 1 here
    else
    {
        q30_region_lower_layer(lower, Q30_LOWER_FFCS);
        do_layer(lower,-3, this_screen, q30_draw_cam_x, q30_draw_cam_y, 2); // freeform combos!
    }
    
    q30_region_lower_layer(lower, Q30_LOWER_LAYER2);
    if(!l2bg || !l2bg_draws)
    {
        q30_layer_parts(lower, 1, this_screen, q30_draw_cam_x, q30_draw_cam_y, !l2bg, !l2bg_draws); // LAYER 2

        if(!l2bg)
            q30_draw_block_on(lower, 2);

        for(pcounter=0; !l2bg_draws && pcounter<particles.Count(); pcounter++)
        {
            if(((particle*)particles.spr(pcounter))->layer==1)
            {
                particles.spr(pcounter)->draw(lower);
            }
        }

        if(!l2bg)
            q30_ffc_layer(lower, 2, 2, this_screen, true);
    }

    q30_draw_script_layer(lower, Q30_SPLAYER_FFC_DRAW);

    if(get_bit(quest_rules,qr_LAYER12UNDERCAVE))
    {
        if(showlink &&
                ((Link.getAction()==climbcovertop)||(Link.getAction()==climbcoverbottom)))
        {
            if(Link.getAction()==climbcovertop)
            {
                cmby2=16;
            }
            else if(Link.getAction()==climbcoverbottom)
            {
                cmby2=-16;
            }
            
            decorations.draw2(lower,true);
            Link.draw(lower);
            decorations.draw(lower,true);
            int ccx = (int)(Link.getClimbCoverX());
            int ccy = (int)(Link.getClimbCoverY());
            
            overcombo(lower,ccx-q30_draw_cam_x,ccy+cmby2+playing_field_offset-q30_draw_cam_y,MAPCOMBO(ccx,ccy+cmby2),MAPCSET(ccx,ccy+cmby2));
            putcombo(lower,ccx-q30_draw_cam_x,ccy+playing_field_offset-q30_draw_cam_y,MAPCOMBO(ccx,ccy),MAPCSET(ccx,ccy));
            
            if(int(Link.getX())&15)
            {
                overcombo(lower,ccx+16-q30_draw_cam_x,ccy+cmby2+playing_field_offset-q30_draw_cam_y,MAPCOMBO(ccx+16,ccy+cmby2),MAPCSET(ccx+16,ccy+cmby2));
                putcombo(lower,ccx+16-q30_draw_cam_x,ccy+playing_field_offset-q30_draw_cam_y,MAPCOMBO(ccx+16,ccy),MAPCSET(ccx+16,ccy));
            }
        }
    }
    
    if(q30_compat_rule(Q30_QR_PUSHBLOCK_SPRITE_LAYER))
    {
        do_layer(lower,-2, this_screen, q30_draw_cam_x, q30_draw_cam_y, 2); // push blocks!
        q30_draw_layer_blocks(lower, q30_draw_cam_x, q30_draw_cam_y);
        q30_draw_script_layer(lower, Q30_SPLAYER_PUSHBLOCK);
    }
    
    //Show walkflags cheat
    do_walkflags(temp_buf,this_screen,0,0,2);
    do_walkflags(lower,this_screen,q30_draw_cam_x,q30_draw_cam_y,2);
    
    putscrdoors(lower,-q30_draw_cam_x,playing_field_offset-q30_draw_cam_y,this_screen);
    
    // Lens hints, doors etc.
    if(lensclk || (get_debug() && key[KEY_L]))
    {
        if(get_bit(quest_rules, qr_OLDLENSORDER))
        {
            draw_lens_under(q30_region_lower_local(lower), false);
            q30_draw_script_layer(lower, Q30_SPLAYER_LENS_UNDER_1);
        }

        draw_lens_under(q30_region_lower_local(lower), true);
        q30_draw_script_layer(lower, Q30_SPLAYER_LENS_UNDER_2);
    }
    
    // 3.0 scrolling region: the camera's window of the canvas onto scrollbuf
    q30_region_lower_end(scrollbuf);

    //2. Blit those layers onto framebuf


    set_clip_rect(framebuf,draw_screen_clip_rect_x1,draw_screen_clip_rect_y1,draw_screen_clip_rect_x2,draw_screen_clip_rect_y2);
    masked_blit(scrollbuf, framebuf, 0, 0, 0, 0, 256, zc_view_h);


    //3. Draw some sprites onto framebuf (in a scrolling region, through its camera)
    q30_region_begin_sprites();
    set_clip_rect(framebuf,0,0,256,zc_view_h);
    
    if(!(pricesdisplaybuf->clip))
    {
        masked_blit(pricesdisplaybuf,framebuf,0,0,0,playing_field_offset,256,zc_field_h());
    }
    
    // (a loopy maze in a 3.0 scrolling region shows no sprites past the maze's own screen)
    q30_maze_clip q30_maze_all(!q30_classic_drawing_order()), q30_maze_some(q30_classic_drawing_order());
    q30_maze_all.clip(true);

    const bool q30_by_height = q30_active() && !q30_classic_drawing_order();

    if(showlink && !q30_dived && ((Link.getAction()!=climbcovertop)&&(Link.getAction()!=climbcoverbottom)))
    {
        Link.draw_under(framebuf);
        
        if(Link.isSwimming())
        {
            decorations.draw2(framebuf,true);
            Link.draw(framebuf);

            if(q30_by_height)
                q30_draw_lift(framebuf);

            decorations.draw(framebuf,true);
        }
    }
    
    if(q30_by_height)
    {
        q30_sort_sprites(showlink && Link.getAction()!=climbcovertop && Link.getAction()!=climbcoverbottom && !Link.isSwimming(),
                         !get_bit(quest_rules,qr_SHADOWSFLICKER) || (frame&1));
        q30_draw_sorted(framebuf, q30_sprite_z_thresholds[0]);
    }

    if(drawguys && !q30_by_height)
    {
        if(get_bit(quest_rules,qr_NOFLICKER) || (frame&1))
        {
            q30_draw_air_shadows(Ewpns, false, 1);
            q30_draw_air_shadows(Lwpns, false, 1);

            for(int i=0; i<Ewpns.Count(); i++)
            {
                if(((weapon *)Ewpns.spr(i))->behind)
                    Ewpns.spr(i)->draw(framebuf);
            }
            q30_draw_script_layer(framebuf, Q30_SPLAYER_EWEAP_BEHIND_DRAW);
	    
	    for(int i=0; i<Lwpns.Count(); i++)
            {
                if(((weapon *)Lwpns.spr(i))->behind)
                    Lwpns.spr(i)->draw(framebuf);
            }
            q30_draw_script_layer(framebuf, Q30_SPLAYER_LWEAP_BEHIND_DRAW);
            
            if(get_bit(quest_rules,qr_SHADOWS)&&(!get_bit(quest_rules,qr_SHADOWSFLICKER)||frame&1))
            {
                q30_maze_some.drawshadow(guys,get_bit(quest_rules,qr_TRANSSHADOWS)!=0);
            }
            
            q30_maze_some.draw(guys);
            q30_maze_some.script_layer(Q30_SPLAYER_NPC_DRAW);
            chainlinks.draw(framebuf,true);
            q30_draw_script_layer(framebuf, Q30_SPLAYER_CHAINLINK_DRAW);
            //Lwpns.draw(framebuf,true);
            
            q30_draw_air_shadows(Ewpns, false, 0);
            q30_draw_air_shadows(Lwpns, false, 0);

            for(int i=0; i<Ewpns.Count(); i++)
            {
                if(!((weapon *)Ewpns.spr(i))->behind)
                    Ewpns.spr(i)->draw(framebuf);
            }
            q30_draw_script_layer(framebuf, Q30_SPLAYER_EWEAP_FRONT_DRAW);
	    
	    for(int i=0; i<Lwpns.Count(); i++)
            {
                if(!((weapon *)Lwpns.spr(i))->behind)
                    Lwpns.spr(i)->draw(framebuf);
            }
            q30_draw_script_layer(framebuf, Q30_SPLAYER_LWEAP_FRONT_DRAW);
	    
            
            q30_draw_air_shadows(items, true, -1, &q30_maze_some);
            q30_maze_some.draw(items);
            q30_maze_some.script_layer(Q30_SPLAYER_ITEMSPRITE_DRAW);
        }
        else
        {
            q30_draw_air_shadows(Ewpns, false, 1);
            q30_draw_air_shadows(Lwpns, false, 1);

            for(int i=0; i<Ewpns.Count(); i++)
            {
                if(((weapon *)Ewpns.spr(i))->behind)
                    Ewpns.spr(i)->draw(framebuf);
            }
            q30_draw_script_layer(framebuf, Q30_SPLAYER_EWEAP_BEHIND_DRAW);
	    
	    for(int i=0; i<Lwpns.Count(); i++)
            {
                if(((weapon *)Lwpns.spr(i))->behind)
                    Lwpns.spr(i)->draw(framebuf);
            }
            q30_draw_script_layer(framebuf, Q30_SPLAYER_LWEAP_BEHIND_DRAW);
            
            if(get_bit(quest_rules,qr_SHADOWS)&&(!get_bit(quest_rules,qr_SHADOWSFLICKER)||frame&1))
            {
                guys.drawshadow(framebuf,get_bit(quest_rules,qr_TRANSSHADOWS)!=0,true);
            }
            
            q30_draw_air_shadows(items, true, -1);
            items.draw(framebuf,false);
            q30_draw_script_layer(framebuf, Q30_SPLAYER_ITEMSPRITE_DRAW);
            chainlinks.draw(framebuf,false);
            q30_draw_script_layer(framebuf, Q30_SPLAYER_CHAINLINK_DRAW);
            //Lwpns.draw(framebuf,false);
            guys.draw(framebuf,false);
            q30_draw_script_layer(framebuf, Q30_SPLAYER_NPC_DRAW);
            
            q30_draw_air_shadows(Ewpns, false, 0);
            q30_draw_air_shadows(Lwpns, false, 0);

            for(int i=0; i<Ewpns.Count(); i++)
            {
                if(!((weapon *)Ewpns.spr(i))->behind)
                {
                    Ewpns.spr(i)->draw(framebuf);
                }
            }
            q30_draw_script_layer(framebuf, Q30_SPLAYER_EWEAP_FRONT_DRAW);
	    
	    for(int i=0; i<Lwpns.Count(); i++)
            {
                if(!((weapon *)Lwpns.spr(i))->behind)
                {
                    Lwpns.spr(i)->draw(framebuf);
                }
            }
            q30_draw_script_layer(framebuf, Q30_SPLAYER_LWEAP_FRONT_DRAW);
        }
        
        guys.draw2(framebuf,true);
    }

    void q30_draw_script_portals(BITMAP *dest);     // q30_scripts_sys.h: 2.55/3.0 scripts' portals

    if(!q30_by_height)
    {
        q30_draw_mirror_portal(framebuf);   // 2.55/3.0 (upstream draws it here)
        q30_draw_script_portals(framebuf);
    }

    if(showlink && !q30_by_height && ((Link.getAction()!=climbcovertop)&& (Link.getAction()!=climbcoverbottom)))
    {
        if(q30_compat_rule(Q30_QR_PUSHBLOCK_SPRITE_LAYER))
        {
            mblock2.draw(framebuf);
            q30_draw_script_layer(framebuf, Q30_SPLAYER_MOVINGBLOCK);
        }

        if(!Link.isSwimming())
        {
            if(Link.q30_hz()>0 &&(!get_bit(quest_rules,qr_SHADOWSFLICKER)||frame&1))
            {
                Link.drawshadow(framebuf,get_bit(quest_rules,qr_TRANSSHADOWS)!=0);
            }
            
            decorations.draw2(framebuf,true);
            Link.draw(framebuf);
            decorations.draw(framebuf,true);
        }
    }

    if(!q30_by_height)
        q30_draw_bugnet(framebuf);  // 2.55/3.0: the bug net Link is swinging

    for(int i=0; i<guys.Count() && !q30_by_height; i++)
    {
        if(((enemy*)guys.spr(i))->family == eeWALK)
        {
            if(((eStalfos*)guys.spr(i))->haslink)
            {
                guys.spr(i)->draw(framebuf);
            }
        }
        
        if(((enemy*)guys.spr(i))->family == eeWALLM)
        {
            if(((eWallM*)guys.spr(i))->haslink)
            {
                guys.spr(i)->draw(framebuf);
            }
        }
        
        // (2.55/3.0: with the script's FakeZ of each, as upstream)
        if(q30_active() ? guys.spr(i)->z + guys.spr(i)->q30_fz_px() > Link.getZ() + Link.q30_fz_px()
                        : guys.spr(i)->z > Link.getZ())
        {
            //Jumping enemies in front of Link.
            guys.spr(i)->draw(framebuf);
        }

        // (once for each enemy, as upstream does)
        q30_draw_script_layer(framebuf, Q30_SPLAYER_NPC_ABOVEPLAYER_DRAW);
    }
    
    q30_maze_all.clip(false);

    //4. Blit framebuf onto temp_buf
    
    //you have to do this, because do_layer calls overcombo, which doesn't respect the clipping rectangle, which messes up the triforce curtain. -DD
    blit(framebuf, temp_buf, 0, 0, 0, 0, 256, zc_view_h);
    
    //5. Draw some layers onto temp_buf and scrollbuf
    
    if(!l3bg || !l3bg_draws)
    {
        if(q30_by_height)
            q30_layer_sprites(temp_buf, 2, this_screen, !l3bg, !l3bg_draws, q30_sprite_z_thresholds[1]);
        else if(q30_region_camera_used())
        {
            q30_layer_draws_only = l3bg ? this_screen : NULL;   // (the other screens' by their own flags)
            q30_region_upper_layer(temp_buf, 2, this_screen, !l3bg_draws);
            q30_layer_draws_only = NULL;
        }
        else q30_layer_parts(temp_buf, 2, this_screen, 0, 0, !l3bg, !l3bg_draws);

        if(!l3bg)
            do_layer(scrollbuf, 2, this_screen, 0, 0, 2);

        for(pcounter=0; !l3bg_draws && pcounter<particles.Count(); pcounter++)
        {
            if(((particle*)particles.spr(pcounter))->layer==2)
            {
                particles.spr(pcounter)->draw(temp_buf);
            }
        }

        if(!l3bg)
            q30_ffc_layer(temp_buf, 3, 3, this_screen, false);
    }

    if(q30_by_height)   // (layer 3 is all in the background)
        q30_draw_sorted(temp_buf, q30_sprite_z_thresholds[1]);
    
    if(q30_by_height) q30_layer_sprites(temp_buf, 3, this_screen, true, true, q30_sprite_z_thresholds[2]);
    else if(q30_region_camera_used()) q30_region_upper_layer(temp_buf, 3, this_screen, true);
    else do_layer(temp_buf,3, this_screen, 0, 0, 2, false, true);
    do_layer(scrollbuf, 3, this_screen, 0, 0, 2);
    //do_primitives(temp_buf, 3, this_screen, 0,playing_field_offset);//don't uncomment me
    
    for(pcounter=0; pcounter<particles.Count(); pcounter++)
    {
        if(((particle*)particles.spr(pcounter))->layer==3)
        {
            particles.spr(pcounter)->draw(temp_buf);
        }
    }
    
    q30_ffc_layer(temp_buf, 4, 4, this_screen, false);
    
    if(q30_region_camera_used()) q30_region_upper_layer(temp_buf, -1, this_screen, false);
    else do_layer(temp_buf,-1, this_screen, 0, 0, 2);
    do_layer(scrollbuf,-1, this_screen, 0, 0, 2);

    // 3.0 qr_OVERHEAD_COMBOS_L1_L2: the overhead combos of layers 1 and 2 too (this screen's and,
    // in a scrolling region, the others in view), over the FFCs of layer 1 among others
    if(q30_quest_rule(Q30_QR_OVERHEAD_COMBOS_L1_L2))
    {
        q30_region_overhead_layers(temp_buf);

        for(int l = 0; l < 2; ++l)
            if(tmpscr2[l].valid & mVALID)
                do_layer(scrollbuf, -1, &tmpscr2[l], 0, 0, 2);
    }
    q30_draw_script_layer(temp_buf, Q30_SPLAYER_OVERHEAD_CMB);

    for(pcounter=0; pcounter<particles.Count(); pcounter++)
    {
        if(((particle*)particles.spr(pcounter))->layer==-1)
        {
            particles.spr(pcounter)->draw(temp_buf);
        }
    }
    
    //6. Blit temp_buf onto framebuf with clipping
    
    set_clip_rect(framebuf,draw_screen_clip_rect_x1,draw_screen_clip_rect_y1,draw_screen_clip_rect_x2,draw_screen_clip_rect_y2);
    blit(temp_buf, framebuf, 0, 0, 0, 0, 256, zc_view_h);
    if(!q30_by_height)
        q30_draw_lift(framebuf);
    
    //6b. Draw the subscreen, without clipping
    if(!get_bit(quest_rules,qr_SUBSCREENOVERSPRITES))
    {
        set_clip_rect(framebuf,draw_screen_clip_rect_x1,draw_screen_clip_rect_y1,draw_screen_clip_rect_x2,draw_screen_clip_rect_y2);
        q30_region_end_sprites();   // (the subscreen's items are no part of the playfield)
        put_passive_subscr(framebuf, &QMisc, 0, passive_subscreen_offset, false, sspUP);
        q30_region_begin_sprites();
    }
    
    
    //7. Draw some flying sprites onto framebuf
    set_clip_rect(framebuf,0,0,256,zc_view_h);
    
    if(q30_by_height)
        q30_draw_sorted(framebuf, q30_sprite_z_thresholds[3]);

    //Jumping Link and jumping enemies are drawn on this layer.
    if(!q30_by_height && Link.getZ() > (fix)zinit.jump_link_layer_threshold)
    {
        decorations.draw2(framebuf,false);
        Link.draw(framebuf);
        chainlinks.draw(framebuf,true);
        q30_draw_script_layer(framebuf, Q30_SPLAYER_CHAINLINK_DRAW);

        for(int i=0; i<Lwpns.Count(); i++)
        {
            if(Lwpns.spr(i)->z + Lwpns.spr(i)->q30_fz() > (fix)zinit.jump_link_layer_threshold)
            {
                Lwpns.spr(i)->draw(framebuf);
            }
        }
        q30_draw_script_layer(framebuf, Q30_SPLAYER_LWEAP_ABOVE_DRAW);

        decorations.draw(framebuf,false);
    }
    
    if(q30_by_height) {}
    else if(!get_bit(quest_rules,qr_ENEMIESZAXIS)) for(int i=0; i<guys.Count(); i++)
        {
            if((isflier(guys.spr(i)->id)) || guys.spr(i)->z + guys.spr(i)->q30_fz() > (fix)zinit.jump_link_layer_threshold)
            {
                guys.spr(i)->draw(framebuf);
            }
        }
    else
    {
        for(int i=0; i<guys.Count(); i++)
        {
            if((isflier(guys.spr(i)->id)) || guys.spr(i)->q30_hz() > 0)
            {
                guys.spr(i)->draw(framebuf);
            }
        }
    }
    if(!q30_by_height)
        q30_draw_script_layer(framebuf, Q30_SPLAYER_NPC_AIRBORNE_DRAW);

    // Draw the Moving Fairy above layer 3
    for(int i=0; i<items.Count(); i++)
        if(itemsbuf[items.spr(i)->id].family == itype_fairy && itemsbuf[items.spr(i)->id].misc3)
            items.spr(i)->draw(framebuf);
    q30_draw_script_layer(framebuf, Q30_SPLAYER_FAIRYITEM_DRAW);

    // 2.55/3.0 light beams: over the flying sprites, under layers 5 and 6 (upstream's order).
    // Kept to the playing field: a scrolling region's camera can shift them up past its top,
    // where they would land on the passive subscreen (upstream's beam bitmap is the view alone).
    set_clip_rect(framebuf,draw_screen_clip_rect_x1,zc_max(draw_screen_clip_rect_y1,playing_field_offset),
                  draw_screen_clip_rect_x2,zc_min(draw_screen_clip_rect_y2,playing_field_offset+175));
    q30_draw_beams(framebuf);
    set_clip_rect(framebuf,0,0,256,zc_view_h);

    //8. Blit framebuf onto temp_buf
    
    masked_blit(framebuf, temp_buf, 0, 0, 0, 0, 256, zc_view_h);
    
    //9. Draw some layers onto temp_buf and scrollbuf
    
    set_clip_rect(framebuf,draw_screen_clip_rect_x1,draw_screen_clip_rect_y1,draw_screen_clip_rect_x2,draw_screen_clip_rect_y2);
    
    if(q30_by_height) q30_layer_sprites(temp_buf, 4, this_screen, true, true, q30_sprite_z_thresholds[4]);
    else if(q30_region_camera_used()) q30_region_upper_layer(temp_buf, 4, this_screen, true);
    else do_layer(temp_buf,4, this_screen, 0, 0, 2, false, true);
    do_layer(scrollbuf, 4, this_screen, 0, 0, 2);
    
    for(pcounter=0; pcounter<particles.Count(); pcounter++)
    {
        if(((particle*)particles.spr(pcounter))->layer==4)
        {
            particles.spr(pcounter)->draw(temp_buf);
        }
    }
    
    q30_ffc_layer(temp_buf, 5, 5, this_screen, false);
    
    if(q30_region_camera_used()) q30_region_upper_layer(temp_buf, -4, this_screen, false);
    else do_layer(temp_buf,-4, this_screen, 0, 0, 2); // overhead freeform combos!
    do_layer(scrollbuf, -4, this_screen, 0, 0, 2);
    q30_draw_script_layer(temp_buf, Q30_SPLAYER_OVERHEAD_FFC);

    if(q30_by_height) q30_layer_sprites(temp_buf, 5, this_screen, true, true, 0xFFFF);
    else if(q30_region_camera_used()) q30_region_upper_layer(temp_buf, 5, this_screen, true);
    else do_layer(temp_buf,5, this_screen, 0, 0, 2, false, true);
    do_layer(scrollbuf, 5, this_screen, 0, 0, 2);
    
    for(pcounter=0; pcounter<particles.Count(); pcounter++)
    {
        if(((particle*)particles.spr(pcounter))->layer==5)
        {
            particles.spr(pcounter)->draw(temp_buf);
        }
    }
    
    q30_ffc_layer(temp_buf, 6, 6, this_screen, false);
    
    //10. Blit temp_buf onto framebuf with clipping
    
    set_clip_rect(framebuf,draw_screen_clip_rect_x1,draw_screen_clip_rect_y1,draw_screen_clip_rect_x2,draw_screen_clip_rect_y2);
    blit(temp_buf, framebuf, 0, 0, 0, 0, 256, zc_view_h);

    // 2.55/3.0 new dark rooms: over every layer up to 6 and the sprites above them, as upstream
    // draws them (with qr_NEWDARK_L6 here, under the message text and the subscreen; else below)
    q30_draw_darkness(framebuf, false);

    //11. Draw some text on framebuf
    q30_region_end_sprites();   // the playfield is done; text and the subscreen don't move

    set_clip_rect(framebuf,0,0,256,zc_view_h);
    set_clip_rect(scrollbuf,0,0,256,zc_view_h);
    
    if(!(msgdisplaybuf->clip))
    {
        // 2.55/3.0: the string's parts as upstream draws them, translucent ones too, here when its
        // draw layer goes under the subscreen (q30_msg.cpp)
        if(!q30_msg_blit_screen(framebuf, playing_field_offset, zc_field_h(), 0))
            masked_blit(msgdisplaybuf,framebuf,0,0,0,playing_field_offset,256,zc_field_h());
        if(!q30_msg_blit(scrollbuf, playing_field_offset, zc_field_h()))
            masked_blit(msgdisplaybuf,scrollbuf,0,0,0,playing_field_offset,256,zc_field_h());
    }
    
    //12. Draw the subscreen, without clipping
    
    if(get_bit(quest_rules,qr_SUBSCREENOVERSPRITES))
    {
        put_passive_subscr(framebuf, &QMisc, 0, passive_subscreen_offset, false, sspUP);
        
        // Draw primitives over subscren
        do_primitives(framebuf, 7, this_screen, 0, playing_field_offset); //Layer '7' appears above subscreen if quest rule is set
    }
    
    // 2.55/3.0, as upstream's draw_screen_post_passive_subscreen (nothing for 2.53 quests): a
    // layer 6 string over the subscreen and layer 7's drawing (q30_msg.cpp), the new dark rooms
    // without qr_NEWDARK_L6 (over that string too), FFCs on layer 7, then a layer 7 string
    q30_msg_blit_screen(framebuf, playing_field_offset, zc_field_h(), 1);
    q30_draw_darkness(framebuf, true);
    
    // FFCs on layer 7 go over the subscreen, as upstream's
    q30_ffc_layer(framebuf, 7, 7, this_screen, false);
    
    q30_msg_blit_screen(framebuf, playing_field_offset, zc_field_h(), 2);
    q30_show_draw(framebuf);    // 2.55/3.0: the Show cheats' overlays
    
    set_clip_rect(scrollbuf, 0, 0, scrollbuf->w, scrollbuf->h);
}

void put_door(BITMAP *dest,int t,int pos,int side,int type,bool redraw,bool even_walls)
{
    int d=tmpscr[t].door_combo_set;
    
    switch(type)
    {
    case dt_wall:
    case dt_walk:
        if(!even_walls)
            break;
            
    case dt_pass:
        if(!get_bit(quest_rules, qr_REPLACEOPENDOORS) && !even_walls)
            break;
            
    case dt_lock:
    case dt_shut:
    case dt_boss:
    case dt_olck:
    case dt_osht:
    case dt_obos:
    case dt_bomb:
        switch(side)
        {
        case up:
            tmpscr[t].data[pos]   = DoorComboSets[d].doorcombo_u[type][0];
            tmpscr[t].cset[pos]   = DoorComboSets[d].doorcset_u[type][0];
            tmpscr[t].sflag[pos]  = 0;
            tmpscr[t].data[pos+1]   = DoorComboSets[d].doorcombo_u[type][1];
            tmpscr[t].cset[pos+1]   = DoorComboSets[d].doorcset_u[type][1];
            tmpscr[t].sflag[pos+1]  = 0;
            tmpscr[t].data[pos+16]   = DoorComboSets[d].doorcombo_u[type][2];
            tmpscr[t].cset[pos+16]   = DoorComboSets[d].doorcset_u[type][2];
            tmpscr[t].sflag[pos+16]  = 0;
            tmpscr[t].data[pos+16+1]   = DoorComboSets[d].doorcombo_u[type][3];
            tmpscr[t].cset[pos+16+1]   = DoorComboSets[d].doorcset_u[type][3];
            tmpscr[t].sflag[pos+16+1]  = 0;
            
            if(redraw)
            {
                putcombo(dest,(pos&15)<<4,pos&0xF0,
                         DoorComboSets[d].doorcombo_u[type][0],
                         DoorComboSets[d].doorcset_u[type][0]);
                putcombo(dest,((pos&15)<<4)+16,pos&0xF0,
                         DoorComboSets[d].doorcombo_u[type][1],
                         DoorComboSets[d].doorcset_u[type][1]);
            }
            
            break;
            
        case down:
            tmpscr[t].data[pos]   = DoorComboSets[d].doorcombo_d[type][0];
            tmpscr[t].cset[pos]   = DoorComboSets[d].doorcset_d[type][0];
            tmpscr[t].sflag[pos]  = 0;
            tmpscr[t].data[pos+1]   = DoorComboSets[d].doorcombo_d[type][1];
            tmpscr[t].cset[pos+1]   = DoorComboSets[d].doorcset_d[type][1];
            tmpscr[t].sflag[pos+1]  = 0;
            tmpscr[t].data[pos+16]   = DoorComboSets[d].doorcombo_d[type][2];
            tmpscr[t].cset[pos+16]   = DoorComboSets[d].doorcset_d[type][2];
            tmpscr[t].sflag[pos+16]  = 0;
            tmpscr[t].data[pos+16+1]   = DoorComboSets[d].doorcombo_d[type][3];
            tmpscr[t].cset[pos+16+1]   = DoorComboSets[d].doorcset_d[type][3];
            tmpscr[t].sflag[pos+16+1]  = 0;
            
            if(redraw)
            {
                putcombo(dest,(pos&15)<<4,(pos&0xF0)+16,
                         DoorComboSets[d].doorcombo_d[type][2],
                         DoorComboSets[d].doorcset_d[type][2]);
                putcombo(dest,((pos&15)<<4)+16,(pos&0xF0)+16,
                         DoorComboSets[d].doorcombo_d[type][3],
                         DoorComboSets[d].doorcset_d[type][3]);
            }
            
            break;
            
        case left:
            tmpscr[t].data[pos]   = DoorComboSets[d].doorcombo_l[type][0];
            tmpscr[t].cset[pos]   = DoorComboSets[d].doorcset_l[type][0];
            tmpscr[t].sflag[pos]  = 0;
            tmpscr[t].data[pos+1]   = DoorComboSets[d].doorcombo_l[type][1];
            tmpscr[t].cset[pos+1]   = DoorComboSets[d].doorcset_l[type][1];
            tmpscr[t].sflag[pos+1]  = 0;
            tmpscr[t].data[pos+16]   = DoorComboSets[d].doorcombo_l[type][2];
            tmpscr[t].cset[pos+16]   = DoorComboSets[d].doorcset_l[type][2];
            tmpscr[t].sflag[pos+16]  = 0;
            tmpscr[t].data[pos+16+1]   = DoorComboSets[d].doorcombo_l[type][3];
            tmpscr[t].cset[pos+16+1]   = DoorComboSets[d].doorcset_l[type][3];
            tmpscr[t].sflag[pos+16+1]  = 0;
            tmpscr[t].data[pos+32]   = DoorComboSets[d].doorcombo_l[type][4];
            tmpscr[t].cset[pos+32]   = DoorComboSets[d].doorcset_l[type][4];
            tmpscr[t].sflag[pos+32]  = 0;
            tmpscr[t].data[pos+32+1]   = DoorComboSets[d].doorcombo_l[type][5];
            tmpscr[t].cset[pos+32+1]   = DoorComboSets[d].doorcset_l[type][5];
            tmpscr[t].sflag[pos+32+1]  = 0;
            
            if(redraw)
            {
                putcombo(dest,(pos&15)<<4,pos&0xF0,
                         DoorComboSets[d].doorcombo_l[type][0],
                         DoorComboSets[d].doorcset_l[type][0]);
                putcombo(dest,(pos&15)<<4,(pos&0xF0)+16,
                         DoorComboSets[d].doorcombo_l[type][2],
                         DoorComboSets[d].doorcset_l[type][2]);
                putcombo(dest,(pos&15)<<4,(pos&0xF0)+32,
                         DoorComboSets[d].doorcombo_l[type][4],
                         DoorComboSets[d].doorcset_l[type][4]);
            }
            
            break;
            
        case right:
            tmpscr[t].data[pos]   = DoorComboSets[d].doorcombo_r[type][0];
            tmpscr[t].cset[pos]   = DoorComboSets[d].doorcset_r[type][0];
            tmpscr[t].sflag[pos]  = 0;
            tmpscr[t].data[pos+1]   = DoorComboSets[d].doorcombo_r[type][1];
            tmpscr[t].cset[pos+1]   = DoorComboSets[d].doorcset_r[type][1];
            tmpscr[t].sflag[pos+1]  = 0;
            tmpscr[t].data[pos+16]   = DoorComboSets[d].doorcombo_r[type][2];
            tmpscr[t].cset[pos+16]   = DoorComboSets[d].doorcset_r[type][2];
            tmpscr[t].sflag[pos+16]  = 0;
            tmpscr[t].data[pos+16+1]   = DoorComboSets[d].doorcombo_r[type][3];
            tmpscr[t].cset[pos+16+1]   = DoorComboSets[d].doorcset_r[type][3];
            tmpscr[t].sflag[pos+16+1]  = 0;
            tmpscr[t].data[pos+32]   = DoorComboSets[d].doorcombo_r[type][4];
            tmpscr[t].cset[pos+32]   = DoorComboSets[d].doorcset_r[type][4];
            tmpscr[t].sflag[pos+32]  = 0;
            tmpscr[t].data[pos+32+1]   = DoorComboSets[d].doorcombo_r[type][5];
            tmpscr[t].cset[pos+32+1]   = DoorComboSets[d].doorcset_r[type][5];
            tmpscr[t].sflag[pos+32+1]  = 0;
            
            if(redraw)
            {
                putcombo(dest,(pos&15)<<4,pos&0xF0,
                         DoorComboSets[d].doorcombo_r[type][0],
                         DoorComboSets[d].doorcset_r[type][0]);
                putcombo(dest,(pos&15)<<4,(pos&0xF0)+16,
                         DoorComboSets[d].doorcombo_r[type][2],
                         DoorComboSets[d].doorcset_r[type][2]);
                putcombo(dest,(pos&15)<<4,(pos&0xF0)+32,
                         DoorComboSets[d].doorcombo_r[type][4],
                         DoorComboSets[d].doorcset_r[type][4]);
            }
            
            break;
        }
        
        break;
        
    default:
        break;
    }
}

void over_door(BITMAP *dest,int t, int pos,int side, int xoff, int yoff)
{
    int d=tmpscr[t].door_combo_set;
    int x=(pos&15)<<4;
    int y=(pos&0xF0);
    
    switch(side)
    {
    case up:
        overcombo2(dest,x+xoff,y+yoff,
                   DoorComboSets[d].bombdoorcombo_u[0],
                   DoorComboSets[d].bombdoorcset_u[0]);
        overcombo2(dest,x+16+xoff,y+yoff,
                   DoorComboSets[d].bombdoorcombo_u[1],
                   DoorComboSets[d].bombdoorcset_u[1]);
        break;
        
    case down:
        overcombo2(dest,x+xoff,y+yoff,
                   DoorComboSets[d].bombdoorcombo_d[0],
                   DoorComboSets[d].bombdoorcset_d[0]);
        overcombo2(dest,x+16+xoff,y+yoff,
                   DoorComboSets[d].bombdoorcombo_d[1],
                   DoorComboSets[d].bombdoorcset_d[1]);
        break;
        
    case left:
        overcombo2(dest,x+xoff,y+yoff,
                   DoorComboSets[d].bombdoorcombo_l[0],
                   DoorComboSets[d].bombdoorcset_l[0]);
        overcombo2(dest,x+xoff,y+yoff+16,
                   DoorComboSets[d].bombdoorcombo_l[1],
                   DoorComboSets[d].bombdoorcset_l[1]);
        overcombo2(dest,x+xoff,y+yoff+16,
                   DoorComboSets[d].bombdoorcombo_l[2],
                   DoorComboSets[d].bombdoorcset_l[2]);
        break;
        
    case right:
        overcombo2(dest,x+xoff,y+yoff,
                   DoorComboSets[d].bombdoorcombo_r[0],
                   DoorComboSets[d].bombdoorcset_r[0]);
        overcombo2(dest,x+xoff,y+yoff+16,
                   DoorComboSets[d].bombdoorcombo_r[1],
                   DoorComboSets[d].bombdoorcset_r[1]);
        overcombo2(dest,x+xoff,y+yoff+16,
                   DoorComboSets[d].bombdoorcombo_r[2],
                   DoorComboSets[d].bombdoorcset_r[2]);
        break;
    }
}

void putdoor(BITMAP *dest,int t,int side,int door,bool redraw,bool even_walls)
{
    /*
      #define dWALL           0  //  000    0
      #define dBOMB           6  //  011    0
      #define              8  //  100    0
      enum {dt_pass=0, dt_lock, dt_shut, dt_boss, dt_olck, dt_osht, dt_obos, dt_wall, dt_bomb, dt_walk, dt_max};
      */
    
    if(!even_walls&&(door==dWALL||door==dWALK))
    {
        return;
    }
    
    int doortype;
    
    switch(door)
    {
    case dWALL:
        doortype=dt_wall;
        break;
        
    case dWALK:
        doortype=dt_walk;
        break;
        
    case dOPEN:
        doortype=dt_pass;
        break;
        
    case dLOCKED:
        doortype=dt_lock;
        break;
        
    case dUNLOCKED:
        doortype=dt_olck;
        break;
        
    case dSHUTTER:
        if(screenscrolling && ((LinkDir()^1)==side))
        {
            doortype=dt_osht;
            opendoors=-4;
            break;
        }
        
        //fallthrough
    case d1WAYSHUTTER:
        doortype=dt_shut;
        break;
        
    case dOPENSHUTTER:
        doortype=dt_osht;
        break;
        
    case dBOSS:
        doortype=dt_boss;
        break;
        
    case dOPENBOSS:
        doortype=dt_obos;
        break;
        
    case dBOMBED:
        doortype=dt_bomb;
        break;
        
    default:
        return;
    }
    
    switch(side)
    {
    case up:
        switch(door)
        {
        case dBOMBED:
            if(redraw)
            {
                over_door(dest,t,39,side,0,0);
            }
            
        default:
            put_door(dest,t,7,side,doortype,redraw, even_walls);
            break;
        }
        
        break;
        
    case down:
        switch(door)
        {
        case dBOMBED:
            if(redraw)
            {
                over_door(dest,t,135,side,0,0);
            }
            
        default:
            put_door(dest,t,151,side,doortype,redraw, even_walls);
            break;
        }
        
        break;
        
    case left:
        switch(door)
        {
        case dBOMBED:
            if(redraw)
            {
                over_door(dest,t,66,side,0,0);
            }
            
        default:
            put_door(dest,t,64,side,doortype,redraw, even_walls);
            break;
        }
        
        break;
        
    case right:
        switch(door)
        {
        case dBOMBED:
            if(redraw)
            {
                over_door(dest,t,77,side,0,0);
            }
            
        default:
            put_door(dest,t,78,side,doortype,redraw, even_walls);
            break;
        }
        
        break;
    }
}

void putcombo_not_zero(BITMAP *dest, int x, int y, int combo, int cset)
{
    if(combo!=0)
    {
        putcombo(dest,x, y, combo, cset);
    }
}

void overcombo_not_zero(BITMAP *dest, int x, int y, int combo, int cset)
{
    if(combo!=0)
    {
        overcombo(dest,x, y, combo, cset);
    }
}

void showbombeddoor(BITMAP *dest, int side)
{
    int d=tmpscr->door_combo_set;
    
    switch(side)
    {
    case up:
        putcombo_not_zero(dest,(7&15)<<4,(7&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_u[dt_bomb][0],
                          DoorComboSets[d].doorcset_u[dt_bomb][0]);
        putcombo_not_zero(dest,(8&15)<<4,(8&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_u[dt_bomb][1],
                          DoorComboSets[d].doorcset_u[dt_bomb][1]);
        putcombo_not_zero(dest,(23&15)<<4,(23&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_u[dt_bomb][2],
                          DoorComboSets[d].doorcset_u[dt_bomb][2]);
        putcombo_not_zero(dest,(24&15)<<4,(24&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_u[dt_bomb][3],
                          DoorComboSets[d].doorcset_u[dt_bomb][3]);
        overcombo_not_zero(dest,(39&15)<<4,(39&0xF0)+playing_field_offset,
                           DoorComboSets[d].bombdoorcombo_u[0],
                           DoorComboSets[d].bombdoorcset_u[0]);
        overcombo_not_zero(dest,(40&15)<<4,(40&0xF0)+playing_field_offset,
                           DoorComboSets[d].bombdoorcombo_u[1],
                           DoorComboSets[d].bombdoorcset_u[1]);
        break;
        
    case down:
        putcombo_not_zero(dest,(151&15)<<4,(151&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_d[dt_bomb][0],
                          DoorComboSets[d].doorcset_d[dt_bomb][0]);
        putcombo_not_zero(dest,(152&15)<<4,(152&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_d[dt_bomb][1],
                          DoorComboSets[d].doorcset_d[dt_bomb][1]);
        putcombo_not_zero(dest,(167&15)<<4,(167&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_d[dt_bomb][2],
                          DoorComboSets[d].doorcset_d[dt_bomb][2]);
        putcombo_not_zero(dest,(168&15)<<4,(168&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_d[dt_bomb][3],
                          DoorComboSets[d].doorcset_d[dt_bomb][3]);
        overcombo_not_zero(dest,(135&15)<<4,(135&0xF0)+playing_field_offset,
                           DoorComboSets[d].bombdoorcombo_d[0],
                           DoorComboSets[d].bombdoorcset_d[0]);
        overcombo_not_zero(dest,(136&15)<<4,(136&0xF0)+playing_field_offset,
                           DoorComboSets[d].bombdoorcombo_d[1],
                           DoorComboSets[d].bombdoorcset_d[1]);
        break;
        
    case left:
        putcombo_not_zero(dest,(64&15)<<4,(64&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_l[dt_bomb][0],
                          DoorComboSets[d].doorcset_l[dt_bomb][0]);
        putcombo_not_zero(dest,(65&15)<<4,(65&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_l[dt_bomb][1],
                          DoorComboSets[d].doorcset_l[dt_bomb][1]);
        putcombo_not_zero(dest,(80&15)<<4,(80&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_l[dt_bomb][2],
                          DoorComboSets[d].doorcset_l[dt_bomb][2]);
        putcombo_not_zero(dest,(81&15)<<4,(81&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_l[dt_bomb][3],
                          DoorComboSets[d].doorcset_l[dt_bomb][3]);
        putcombo_not_zero(dest,(96&15)<<4,(96&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_l[dt_bomb][4],
                          DoorComboSets[d].doorcset_l[dt_bomb][4]);
        putcombo_not_zero(dest,(97&15)<<4,(97&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_l[dt_bomb][5],
                          DoorComboSets[d].doorcset_l[dt_bomb][5]);
        overcombo_not_zero(dest,(66&15)<<4,(66&0xF0)+playing_field_offset,
                           DoorComboSets[d].bombdoorcombo_l[0],
                           DoorComboSets[d].bombdoorcset_l[0]);
        overcombo_not_zero(dest,(82&15)<<4,(82&0xF0)+playing_field_offset,
                           DoorComboSets[d].bombdoorcombo_l[1],
                           DoorComboSets[d].bombdoorcset_l[1]);
        overcombo_not_zero(dest,(98&15)<<4,(98&0xF0)+playing_field_offset,
                           DoorComboSets[d].bombdoorcombo_l[2],
                           DoorComboSets[d].bombdoorcset_l[2]);
        break;
        
    case right:
        putcombo_not_zero(dest,(78&15)<<4,(78&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_r[dt_bomb][0],
                          DoorComboSets[d].doorcset_r[dt_bomb][0]);
        putcombo_not_zero(dest,(79&15)<<4,(79&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_r[dt_bomb][1],
                          DoorComboSets[d].doorcset_r[dt_bomb][1]);
        putcombo_not_zero(dest,(94&15)<<4,(94&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_r[dt_bomb][2],
                          DoorComboSets[d].doorcset_r[dt_bomb][2]);
        putcombo_not_zero(dest,(95&15)<<4,(95&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_r[dt_bomb][3],
                          DoorComboSets[d].doorcset_r[dt_bomb][3]);
        putcombo_not_zero(dest,(110&15)<<4,(110&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_r[dt_bomb][4],
                          DoorComboSets[d].doorcset_r[dt_bomb][4]);
        putcombo_not_zero(dest,(111&15)<<4,(111&0xF0)+playing_field_offset,
                          DoorComboSets[d].doorcombo_r[dt_bomb][5],
                          DoorComboSets[d].doorcset_r[dt_bomb][5]);
        overcombo_not_zero(dest,(77&15)<<4,(77&0xF0)+playing_field_offset,
                           DoorComboSets[d].bombdoorcombo_r[0],
                           DoorComboSets[d].bombdoorcset_r[0]);
        overcombo_not_zero(dest,(93&15)<<4,(93&0xF0)+playing_field_offset,
                           DoorComboSets[d].bombdoorcombo_r[1],
                           DoorComboSets[d].bombdoorcset_r[1]);
        overcombo_not_zero(dest,(109&15)<<4,(109&0xF0)+playing_field_offset,
                           DoorComboSets[d].bombdoorcombo_r[2],
                           DoorComboSets[d].bombdoorcset_r[2]);
        break;
    }
}

void openshutters()
{
    for(int i=0; i<4; i++)
        if(tmpscr->door[i]==dSHUTTER)
        {
            putdoor(scrollbuf,0,i,dOPENSHUTTER);
            tmpscr->door[i]=dOPENSHUTTER;
        }

    q30_trig_shutters();
    sfx(WAV_DOOR,128);

    if(getenv("ZC_EVENTLOG"))
        al_trace("shutters: frame %d: screen 0x%02X's open\n", frame, currscr);
}

void loadscr(int tmp,int destdmap, int scr,int ldir,bool overlay=false)
{
    // 3.0 scrolling regions: another screen of the region loading beside the current one, as it
    // stands in for it (q30_regions.h). That is no change of screen: no events, no FFC arrays
    // freed, and its own trigger setup. Never for 2.53 quests.
    const bool region_other = tmp==0 && q30_region_loading_other();

    if(tmp==0 && !region_other)
    {
        q30_clear_secrets_note();
        q30_dark_screen_loaded();
        q30_screen_change_events(false);    // 2.55+ generic scripts: DMap, level, screen changes

        if(!q30_region_handing_off())       // (that is no screen load in upstream)
            zasm30_screens_load();          // 2.55+ screen scripts: as the quest has them
    }

    //  introclk=intropos=msgclk=msgpos=dmapmsgclk=0;
    for(word x=0; x<animated_combos; x++)
    {
        if(combobuf[animated_combo_table4[x][0]].nextcombo!=0)
        {
            animated_combo_table4[x][1]=0;
        }
    }
    
    for(word x=0; x<animated_combos2; x++)
    {
        if(combobuf[animated_combo_table24[x][0]].nextcombo!=0)
        {
            animated_combo_table24[x][1]=0;
        }
    }
    
    reset_combo_animations2();
    
    
    mapscr ffscr = tmpscr[tmp];
    tmpscr[tmp] = TheMaps[currmap*MAPSCRS+scr];
    
    // 2.55/3.0: every screen has upstream's 128 FFC slots, used or not (scripts may fill any)
    if(q30_active())
    {
        tmpscr[tmp].q30_extend_ffcs();

        // (a screen loaded anew is new FFC sprites: no uids yet, as upstream's)
        for(int i = 0; i < tmpscr[tmp].ffc_count(); ++i)
            tmpscr[tmp].ffuid[i] = 0;
    }
    
    
    const int _mapsSize = ZCMaps[currmap].tileHeight*ZCMaps[currmap].tileWidth;
    tmpscr[tmp].data = TheMaps[currmap*MAPSCRS+scr].data;
    tmpscr[tmp].sflag = TheMaps[currmap*MAPSCRS+scr].sflag;
    tmpscr[tmp].cset = TheMaps[currmap*MAPSCRS+scr].cset;
    
    tmpscr[tmp].data.resize(_mapsSize, 0);
    tmpscr[tmp].sflag.resize(_mapsSize, 0);
    tmpscr[tmp].cset.resize(_mapsSize, 0);
    
    if(overlay)
    {
        for(int c=0; c< ZCMaps[currmap].tileHeight*ZCMaps[currmap].tileWidth; ++c)
        {
            if(tmpscr[tmp].data[c]==0)
            {
                tmpscr[tmp].data[c]=ffscr.data[c];
                tmpscr[tmp].sflag[c]=ffscr.sflag[c];
                tmpscr[tmp].cset[c]=ffscr.cset[c];
            }
        }
        
        for(int i=0; i<6; i++)
        {
            if(ffscr.layermap[i]>0 && tmpscr[tmp].layermap[i]>0)
            {
                int lm = (tmpscr[tmp].layermap[i]-1)*MAPSCRS+tmpscr[tmp].layerscreen[i];
                int fm = (ffscr.layermap[i]-1)*MAPSCRS+ffscr.layerscreen[i];
                
                if(!TheMaps[lm].data.empty() && !TheMaps[fm].data.empty())
                {
                    for(int c=0; c< ZCMaps[currmap].tileHeight*ZCMaps[currmap].tileWidth; ++c)
                    {
                        if(TheMaps[lm].data[c]==0)
                        {
                            TheMaps[lm].data[c] = TheMaps[fm].data[c];
                            TheMaps[lm].sflag[c] = TheMaps[fm].sflag[c];
                            TheMaps[lm].cset[c] = TheMaps[fm].cset[c];
                        }
                    }
                }
            }
        }
    }
    
    if(tmp==0)
    {
        // Before loading new FFCs, deallocate the arrays used by those that aren't carrying over
        for(long i = 1; i < MAX_ZCARRAY_SIZE && !region_other; i++)
        {
            if(arrayOwner[i]<ffscr.ffc_count() && (!(ffscr.ffflags[arrayOwner[i]]&ffCARRYOVER) || ffscr.flags5&fNOFFCARRYOVER))
                deallocateArray(i);
        }
        
        for(int i = 0; i < tmpscr[tmp].ffc_count(); i++)
        {
            // If these aren't reset, changers may not work right
            ffposx[i]=-1000;
            ffposy[i]=-1000;
            ffprvx[i]=-10000000;
            ffprvy[i]=-10000000;
            
            if((ffscr.ffflags[i]&ffCARRYOVER) && !(ffscr.flags5&fNOFFCARRYOVER))
            {
                tmpscr[tmp].ffdata[i] = ffscr.ffdata[i];
                tmpscr[tmp].ffx[i] = ffscr.ffx[i];
                tmpscr[tmp].ffy[i] = ffscr.ffy[i];
                tmpscr[tmp].ffxdelta[i] = ffscr.ffxdelta[i];
                tmpscr[tmp].ffydelta[i] = ffscr.ffydelta[i];
                tmpscr[tmp].ffxdelta2[i] = ffscr.ffxdelta2[i];
                tmpscr[tmp].ffydelta2[i] = ffscr.ffydelta2[i];
                tmpscr[tmp].fflink[i] = ffscr.fflink[i];
                tmpscr[tmp].ffdelay[i] = ffscr.ffdelay[i];
                tmpscr[tmp].ffcset[i] = ffscr.ffcset[i];
                tmpscr[tmp].ffwidth[i] = ffscr.ffwidth[i];
                tmpscr[tmp].ffheight[i] = ffscr.ffheight[i];
                tmpscr[tmp].ffflags[i] = ffscr.ffflags[i];
                tmpscr[tmp].ffscript[i] = ffscr.ffscript[i];
                tmpscr[tmp].ffinst[i] = ffscr.ffinst[i];
                tmpscr[tmp].fflayer[i] = ffscr.fflayer[i];
                tmpscr[tmp].ffvpsuspend[i] = ffscr.ffvpsuspend[i];
                tmpscr[tmp].ffvpdespawn[i] = ffscr.ffvpdespawn[i];
                tmpscr[tmp].ffuid[i] = ffscr.ffuid[i];     // (upstream's carryover FFC keeps its uid)
                
                for(int j=0; j<2; ++j)
                {
                    tmpscr[tmp].inita[i][j] = ffscr.inita[i][j];
                }
                
                for(int j=0; j<8; ++j)
                {
                    tmpscr[tmp].initd[i][j] = ffscr.initd[i][j];
                }
                
                if(!(ffscr.ffflags[i]&ffSCRIPTRESET))
                {
                    tmpscr[tmp].ffscript[i] = ffscr.ffscript[i]; // Restart script if it has halted.
                    tmpscr[tmp].initialized[i] = ffscr.initialized[i];
                }
                else
                {
                    tmpscr[tmp].initialized[i] = false;
                    
                    ffcScriptData[i].pc = 0;
                    ffcScriptData[i].sp = 0;
                    ffcScriptData[i].ffcref = 0;
                }
            }
            else
            {
                memset(ffmisc[i], 0, 16 * sizeof(long));
                ffcScriptData[i].Clear();
                clear_ffc_stack(i);
            }

            q30_ffc_moved(i, false);
        }

        q30_clear_platform();
    }
    
    
    if(tmp==0)
    {
        for(int i=0; i<6; i++)
        {
            mapscr layerscr = tmpscr2[i];
            
            // Don't delete the old tmpscr2's data yet!
            if(tmpscr[tmp].layermap[i]>0 && (ZCMaps[tmpscr[tmp].layermap[i]-1].tileWidth==ZCMaps[currmap].tileWidth)
                    && (ZCMaps[tmpscr[tmp].layermap[i]-1].tileHeight==ZCMaps[currmap].tileHeight))
            {
                // const int _mapsSize = (ZCMaps[currmap].tileWidth)*(ZCMaps[currmap].tileHeight);
                
                tmpscr2[i]=TheMaps[(tmpscr[tmp].layermap[i]-1)*MAPSCRS+tmpscr[tmp].layerscreen[i]];
                
                tmpscr2[i].data.resize(_mapsSize, 0);
                tmpscr2[i].sflag.resize(_mapsSize, 0);
                tmpscr2[i].cset.resize(_mapsSize, 0);
                
                if(overlay)
                {
                    for(int y=0; y<ZCMaps[currmap].tileHeight; ++y)
                    {
                        for(int x=0; x<ZCMaps[currmap].tileWidth; ++x)
                        {
                            int c=y*ZCMaps[currmap].tileWidth+x;
                            
                            if(tmpscr2[i].data[c]==0)
                            {
                                tmpscr2[i].data[c]=layerscr.data[c];
                                tmpscr2[i].sflag[c]=layerscr.sflag[c];
                                tmpscr2[i].cset[c]=layerscr.cset[c];
                            }
                        }
                    }
                }
            }
            else
            {
                (tmpscr2+i)->zero_memory();
            }
        }
    }
    
    if(!isdungeon(destdmap,scr)/*||TheMaps[(currmap*MAPSCRS)+currscr].flags6&fTRIGGERFPERM*/)
    {
        if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&mSECRET)               // if special stuff done before
        {
            hiddenstair(tmp,false);
            hidden_entrance(tmp,false,false,-3);
        }
    }
    
    
    if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&mLOCKBLOCK)              // if special stuff done before
    {
        remove_lockblocks(tmp);
    }
    
    if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&mBOSSLOCKBLOCK)          // if special stuff done before
    {
        remove_bosslockblocks(tmp);
    }
    
    if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&mCHEST)              // if special stuff done before
    {
        remove_chests(tmp);
    }
    
    if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&mLOCKEDCHEST)              // if special stuff done before
    {
        remove_lockedchests(tmp);
    }
    
    if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&mBOSSCHEST)              // if special stuff done before
    {
        remove_bosschests(tmp);
    }
    
    // check doors
    if(isdungeon(destdmap,scr))
    {
        for(int i=0; i<4; i++)
        {
            int door=tmpscr[tmp].door[i];
            bool putit=true;
            
            switch(door)
            {
            case d1WAYSHUTTER:
            case dSHUTTER:
                if((ldir^1)==i)
                {
                    tmpscr[tmp].door[i]=dOPENSHUTTER;
                    //          putit=false;
                }
                
                opendoors = -4;
                break;
                
            case dLOCKED:
                if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&(1<<i))
                {
                    tmpscr[tmp].door[i]=dUNLOCKED;
                    //          putit=false;
                }
                
                break;
                
            case dBOSS:
                if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&(1<<i))
                {
                    tmpscr[tmp].door[i]=dOPENBOSS;
                    //          putit=false;
                }
                
                break;
                
            case dBOMB:
                if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&(1<<i))
                {
                    tmpscr[tmp].door[i]=dBOMBED;
                }
                
                break;
            }
            
            if(putit)
            {
                putdoor(scrollbuf,tmp,i,tmpscr[tmp].door[i],false);
            }
            
            if(door==dSHUTTER||door==d1WAYSHUTTER)
            {
                tmpscr[tmp].door[i]=door;
            }
        }
    }
    
    
    for(int j=-1; j<6; ++j)  // j == -1 denotes the current screen
    {
        if(j<0 || ((tmpscr[tmp].layermap[j]>0)&&(ZCMaps[tmpscr[tmp].layermap[j]-1].tileWidth==ZCMaps[currmap].tileWidth) && (ZCMaps[tmpscr[tmp].layermap[j]-1].tileHeight==ZCMaps[currmap].tileHeight)))
        {
            mapscr *layerscreen= (j<0 ? &tmpscr[tmp] : !tmpscr2[j].data.empty() ? &tmpscr2[j] :
                                  &TheMaps[(tmpscr[tmp].layermap[j]-1)*MAPSCRS]+tmpscr[tmp].layerscreen[j]);
                                  
            for(int i=0; i<(ZCMaps[currmap].tileWidth)*(ZCMaps[currmap].tileHeight); ++i)
            {
                int c=layerscreen->data[i];
                int cs=layerscreen->cset[i];
                
                // New screen flag: Cycle Combos At Screen Init
                if(combobuf[c].nextcombo != 0 && (tmpscr[tmp].flags3 & fCYCLEONINIT) && (j<0 || get_bit(quest_rules,qr_CMBCYCLELAYERS)))
                {
                    int r = 0;
                    
                    while(combobuf[c].nextcombo != 0 && r++ < 10)
                    {
                        layerscreen->data[i] = combobuf[c].nextcombo;
                        layerscreen->cset[i] = combobuf[c].nextcset;
                        c=layerscreen->data[i];
                        cs=layerscreen->cset[i];
                    }
                }
            }
        }
    }

    if(tmp==0 && region_other)
        q30_trig_screen_load_other();   // (its own trigger state, swapped in)
    else if(tmp==0)
    {
        q30_trig_screen_load();
        const bool handoff = q30_region_handing_off();  // (no screen load in upstream: the portals stay)
        q30_region_screen_loaded(destdmap); // 3.0 scrolling regions: which one this screen is in

        if(!handoff && q30_active())
        {
            q30_dark_decide();          // ... whether sprites give light here
            q30_portals_loadscr();      // 2.55/3.0 scripts' portals
        }

        q30_screen_change_events(true); // 2.55+ generic scripts: CHANGE_SCREEN

        if(!handoff)
            q30_lift_screen_loaded();

        // 2.55/3.0 (upstream's loadscr): the screen is charted as it loads, with the DMap it loads
        // into (2.53 charts it after a scroll)
        q30_markBmap_dmap(-1, scr, destdmap);

        if(!handoff)
            Link.q30_maze_screen_loaded();  // 2.55/3.0: a maze with options
    }
}



// Screen is being viewed by the Overworld Map viewer.
void loadscr2(int tmp,int scr,int)
{
    for(word x=0; x<animated_combos; x++)
    {
        if(combobuf[animated_combo_table4[x][0]].nextcombo!=0)
        {
            animated_combo_table4[x][1]=0;
        }
    }
    
    const int _mapsSize = (ZCMaps[currmap].tileWidth)*(ZCMaps[currmap].tileHeight);
    
    tmpscr[tmp] = TheMaps[currmap*MAPSCRS+scr];
    
    tmpscr[tmp].data.resize(_mapsSize, 0);
    tmpscr[tmp].sflag.resize(_mapsSize, 0);
    tmpscr[tmp].cset.resize(_mapsSize, 0);
    
    if(tmp==0)
    {
        for(int i=0; i<6; i++)
        {
            if(tmpscr[tmp].layermap[i]>0)
            {
            
                if((ZCMaps[tmpscr[tmp].layermap[i]-1].tileWidth==ZCMaps[currmap].tileWidth) && (ZCMaps[tmpscr[tmp].layermap[i]-1].tileHeight==ZCMaps[currmap].tileHeight))
                {
                    tmpscr2[i]=TheMaps[(tmpscr[tmp].layermap[i]-1)*MAPSCRS+tmpscr[tmp].layerscreen[i]];
                    
                    tmpscr2[i].data.resize(_mapsSize, 0);
                    tmpscr2[i].sflag.resize(_mapsSize, 0);
                    tmpscr2[i].cset.resize(_mapsSize, 0);
                }
                else
                {
                    (tmpscr2+i)->zero_memory();
                }
            }
            else
            {
                (tmpscr2+i)->zero_memory();
            }
        }
    }
    
    if(!isdungeon(scr))
    {
        if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&mSECRET)               // if special stuff done before
        {
            hiddenstair(tmp,false);
            hidden_entrance(tmp,false,false,-3);
        }
    }
    
    if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&mLOCKBLOCK)              // if special stuff done before
    {
        remove_lockblocks(tmp);
    }
    
    if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&mBOSSLOCKBLOCK)          // if special stuff done before
    {
        remove_bosslockblocks(tmp);
    }
    
    if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&mCHEST)              // if special stuff done before
    {
        remove_chests(tmp);
    }
    
    if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&mLOCKEDCHEST)              // if special stuff done before
    {
        remove_lockedchests(tmp);
    }
    
    if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&mBOSSCHEST)              // if special stuff done before
    {
        remove_bosschests(tmp);
    }
    
    // check doors
    if(isdungeon(scr))
    {
        for(int i=0; i<4; i++)
        {
            int door=tmpscr[tmp].door[i];
            bool putit=true;
            
            switch(door)
            {
            case d1WAYSHUTTER:
            case dSHUTTER:
                /*
                        if((ldir^1)==i)
                        {
                          tmpscr[tmp].door[i]=dOPENSHUTTER;
                          //          putit=false;
                        }
                */
                break;
                
            case dLOCKED:
                if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&(1<<i))
                {
                    tmpscr[tmp].door[i]=dUNLOCKED;
                    //          putit=false;
                }
                
                break;
                
            case dBOSS:
                if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&(1<<i))
                {
                    tmpscr[tmp].door[i]=dOPENBOSS;
                    //          putit=false;
                }
                
                break;
                
            case dBOMB:
                if(game->maps[(currmap*MAPSCRSNORMAL)+scr]&(1<<i))
                {
                    tmpscr[tmp].door[i]=dBOMBED;
                }
                
                break;
            }
            
            if(putit)
            {
                putdoor(scrollbuf,tmp,i,tmpscr[tmp].door[i],false);
            }
            
            if(door==dSHUTTER||door==d1WAYSHUTTER)
            {
                tmpscr[tmp].door[i]=door;
            }
        }
    }
    
    for(int j=-1; j<6; ++j)  // j == -1 denotes the current screen
    {
        if(j<0 || ((tmpscr[tmp].layermap[j]>0)&&(ZCMaps[tmpscr[tmp].layermap[j]-1].tileWidth==ZCMaps[currmap].tileWidth) && (ZCMaps[tmpscr[tmp].layermap[j]-1].tileHeight==ZCMaps[currmap].tileHeight)))
        {
            mapscr *layerscreen= (j<0 ? &tmpscr[tmp]
                                  : &(TheMaps[(tmpscr[tmp].layermap[j]-1)*MAPSCRS+tmpscr[tmp].layerscreen[j]]));
                                  
            for(int i=0; i<(ZCMaps[currmap].tileWidth)*(ZCMaps[currmap].tileHeight); ++i)
            {
                int c=layerscreen->data[i];
                int cs=layerscreen->cset[i];
                
                // New screen flag: Cycle Combos At Screen Init
                if((tmpscr[tmp].flags3 & fCYCLEONINIT) && (j<0 || get_bit(quest_rules,qr_CMBCYCLELAYERS)))
                {
                    int r = 0;
                    
                    while(combobuf[c].nextcombo != 0 && r++ < 10)
                    {
                        layerscreen->data[i] = combobuf[c].nextcombo;
                        layerscreen->cset[i] = combobuf[c].nextcset;
                        c=layerscreen->data[i];
                        cs=layerscreen->cset[i];
                    }
                }
            }
        }
    }
    
}

void putscr(BITMAP* dest,int x,int y, mapscr* scrn)
{
    // (a 2.55/3.0 screen's hidden layer 0 is left black, as upstream's putscr; one the Lens of Truth
    // hides isn't drawn at all, so the background layers show)
    const int q30_index = q30_active() ? q30_screen_index(scrn) : -1;

    if(q30_index >= 0 && scrn->valid && show_layer_0 && (q30_layer_is_bg(scrn, 2) || q30_layer_is_bg(scrn, 3))
       && q30_screen_lens_hides(q30_index, 0, lensclk != 0))
        return;

    if(scrn->valid==0||!show_layer_0||(q30_index >= 0 && ((q30_screen_hidden_layers(q30_index, false) & 1)
                                                          || q30_screen_lens_hides(q30_index, 0, lensclk != 0))))
    {
        rectfill(dest,x,y,x+255,y+175,0);
        return;
    }
    
    // Color 0 of its combos shows what is behind them when a background layer is (in a 2.55/3.0
    // quest the DMap can flip which are), and always in the newer layer order: black there, not
    // the CSet's own color 0.
    const bool over = q30_layer_is_bg(scrn, 2) || q30_layer_is_bg(scrn, 3) || q30_new_layer_draw_order();

    for(int i=0; i<176; i++)
    {
        if(over)
        {
            overcombo(dest,((i&15)<<4)+x,(i&0xF0)+y,scrn->data[i],scrn->cset[i]);
        }
        else
        {
            putcombo(dest,((i&15)<<4)+x,(i&0xF0)+y,scrn->data[i],scrn->cset[i]);
        }
    }
}

void putscrdoors(BITMAP *dest,int x,int y, mapscr* scrn)
{
    if(scrn->valid==0||!show_layer_0)
    {
        return;
    }
    
    if(scrn->door[0]==dBOMBED)
    {
        over_door(dest,0,39,up,x,y);
    }
    
    if(scrn->door[1]==dBOMBED)
    {
        over_door(dest,0,135,down,x,y);
    }
    
    if(scrn->door[2]==dBOMBED)
    {
        over_door(dest,0,66,left,x,y);
    }
    
    if(scrn->door[3]==dBOMBED)
    {
        over_door(dest,0,77,right,x,y);
    }
}

bool _walkflag(int x,int y,int cnt)
{
    //  walkflagx=x; walkflagy=y;
    bool q30_quest = q30_active();

    if(q30_quest)   // a point past the screen, in a scrolling region: the neighbouring screen's combos
    {
        const int r = q30_region_walkflag(x, y, cnt);

        if(r >= 0)
            return r != 0;
    }

if(get_bit(quest_rules,qr_LTTPWALK))
    {
        if(x<0||y<0) return false;
        
        if(x>255) return false;
        
        if(x>247&&cnt==2) return false;
        
        if(y>175) return false;
    }
    else
    {
        if(x<0||y<0) return false;
        
        if(x>248) return false;
        
        if(x>240&&cnt==2) return false;
        
        if(y>168) return false;
    }
    
    if(q30_quest)   // (upstream: solid FFCs too)
        return q30_walkflag(x,y,cnt) || q30_solid_ffc_at(x,y) || (cnt==2 && q30_solid_ffc_at(x+8,y));

    mapscr *s1, *s2;
    s1=(((*tmpscr).layermap[0]-1)>=0)?tmpscr2:tmpscr;
    s2=(((*tmpscr).layermap[1]-1)>=0)?tmpscr2+1:tmpscr;
    //  s2=TheMaps+((*tmpscr).layermap[1]-1)MAPSCRS+((*tmpscr).layerscreen[1]);

    int bx=(x>>4)+(y&0xF0);
    newcombo c = combobuf[tmpscr->data[bx]];
    newcombo c1 = combobuf[s1->data[bx]];
    newcombo c2 = combobuf[s2->data[bx]];
    bool dried = (((iswater_type(c.type)) || (iswater_type(c1.type)) ||
                   (iswater_type(c2.type))) && DRIEDLAKE);
    int b=1;
    
    if(x&8) b<<=2;
    
    if(y&8) b<<=1;
    
    if(((c.walk&b) || (c1.walk&b) || (c2.walk&b)) && !dried)
        return true;
        
    if(cnt==1) return false;
    
    ++bx;
    
    if(!(x&8))
        b<<=2;
    else
    {
        c  = combobuf[tmpscr->data[bx]];
        c1 = combobuf[s1->data[bx]];
        c2 = combobuf[s2->data[bx]];
        dried = (((iswater_type(c.type)) || (iswater_type(c1.type)) ||
                  (iswater_type(c2.type))) && DRIEDLAKE);
        b=1;
        
        if(y&8) b<<=1;
    }
    
    return ((c.walk&b)||(c1.walk&b)||(c2.walk&b)) ? !dried : false;
}

bool water_walkflag(int x,int y,int cnt)
{
    if(get_bit(quest_rules,qr_LTTPWALK))
    {
        if(x<0||y<0) return false;
        
        if(x>255) return false;
        
        if(x>247&&cnt==2) return false;
        
        if(y>175) return false;
    }
    else
    {
        if(x<0||y<0) return false;
        
        if(x>248) return false;
        
        if(x>240&&cnt==2) return false;
        
        if(y>168) return false;
    }
    
    mapscr *s1, *s2;
    /*
      s1=(((*tmpscr).layermap[0]-1)>=0)?
      (TheMaps+((*tmpscr).layermap[0]-1)*MAPSCRS+((*tmpscr).layerscreen[0])):
      tmpscr;
      s2=(((*tmpscr).layermap[1]-1)>=0)?
      (TheMaps+((*tmpscr).layermap[1]-1)*MAPSCRS+((*tmpscr).layerscreen[1])):
      tmpscr;
      */
    s1=(((*tmpscr).layermap[0]-1)>=0)?tmpscr2:tmpscr;
    s2=(((*tmpscr).layermap[1]-1)>=0)?tmpscr2+1:tmpscr;
    
    int bx=(x>>4)+(y&0xF0);
    newcombo c = combobuf[tmpscr->data[bx]];
    newcombo c1 = combobuf[s1->data[bx]];
    newcombo c2 = combobuf[s2->data[bx]];
    int b=1;
    
    if(x&8) b<<=2;
    
    if(y&8) b<<=1;
    
    if((c.walk&b) && (q30_quest_rule(Q30_QR_NO_SOLID_SWIM) || !iswater_type(c.type)))
        return true;
        
    if((c1.walk&b) && (q30_quest_rule(Q30_QR_NO_SOLID_SWIM) || !iswater_type(c1.type)))
        return true;
        
    if((c2.walk&b) && (q30_quest_rule(Q30_QR_NO_SOLID_SWIM) || !iswater_type(c2.type)))
        return true;
        
    if(cnt==1) return false;
    
    if(x&8)
        b<<=2;
    else
    {
        c = combobuf[tmpscr->data[++bx]];
        c1 = combobuf[s1->data[bx]];
        c2 = combobuf[s2->data[bx]];
        b=1;
        
        if(y&8) b<<=1;
    }
    
    return (c.walk&b) ? (q30_quest_rule(Q30_QR_NO_SOLID_SWIM) || !iswater_type(c.type)) :
           (c1.walk&b) ? (q30_quest_rule(Q30_QR_NO_SOLID_SWIM) || !iswater_type(c1.type)) :
           (c2.walk&b) ? (q30_quest_rule(Q30_QR_NO_SOLID_SWIM) || !iswater_type(c2.type)) :false;
}

bool hit_walkflag(int x,int y,int cnt)
{
    if(dlevel)
        if(x<32 || y<40 || (x+(cnt-1)*8)>=224 || y>=144)
            return true;
            
    if(blockpath && y<((get_bit(quest_rules,qr_LTTPCOLLISION))?80:88))
        return true;
        
    if(x<16 || y<16 || (x+(cnt-1)*8)>=240 || y>=160)
        return true;
        
    //  for(int i=0; i<4; i++)
    if(mblock2.clk && mblock2.hit(x,y,0,cnt*8,1,16))
        return true;
        
    return _walkflag(x,y,cnt);
}

void map_bkgsfx(bool on)
{
    if(on)
    {
        cont_sfx(tmpscr->oceansfx);
        
        if(tmpscr->bosssfx && !(game->lvlitems[dlevel]&liBOSS))
            cont_sfx(tmpscr->bosssfx);
    }
    else
    {
        adjust_sfx(tmpscr->oceansfx,128,false);
        adjust_sfx(tmpscr->bosssfx,128,false);
        
        for(int i=0; i<guys.Count(); i++)
        {
            if(((enemy*)guys.spr(i))->bgsfx)
                stop_sfx(((enemy*)guys.spr(i))->bgsfx);
        }
    }
}

/****  View Map  ****/

//BITMAP *mappic = NULL;
int mapres = 0;

bool displayOnMap(int x, int y)
{
    int s = (y<<4) + x;
    if(!(game->maps[(currmap*MAPSCRSNORMAL)+s]&mVISITED))
        return false;

    // Don't display if not part of DMap
    if(((DMaps[currdmap].flags&dmfDMAPMAP) &&
       (DMaps[currdmap].type != dmOVERW) &&
       !(x >= DMaps[currdmap].xoff &&
         x < DMaps[currdmap].xoff+8 &&
         DMaps[currdmap].grid[y]&(128>>(x-DMaps[currdmap].xoff)))))
        return false;
    else
        return true;
}

// int(span + pos*scale)/2 the way x64 computes it: the product rounded before the add. The
// volatile temp keeps ARM64 from fusing the two into one fma, which can land the truncation on
// the other side of a whole number and shift the map a pixel at some zoom levels.
static int view_map_coord(int span, int pos, double scale)
{
    volatile double prod = pos*scale;
    return int(span+prod)/2;
}

void ViewMap()
{
    mapscr tmpscr_b[2];
    mapscr tmpscr_c[6];
    
    for(int i=0; i<6; ++i)
    {
        tmpscr_c[i] = tmpscr2[i];
        tmpscr2[i].zero_memory();
        
        if(i>=2)
        {
            continue;
        }
        
        tmpscr_b[i] = tmpscr[i];
        tmpscr[i].zero_memory();
    }
    
    BITMAP* mappic = NULL;
    static double scales[17] =
    {
        0.03125, 0.04419, 0.0625, 0.08839, 0.125, 0.177, 0.25, 0.3535,
        0.50, 0.707, 1.0, 1.414, 2.0, 2.828, 4.0, 5.657, 8.0
    };
    
    int px = ((8-(currscr&15)) << 9)  - 256;
    int py = ((4-(currscr>>4)) * 352) - 176;
    int lx = ((currscr&15)<<8)  + LinkX()+8;
    int ly = ((currscr>>4)*176) + LinkY()+8;
    int sc = 6;
    
    bool done=false, redraw=true;
    
    mappic = create_bitmap_ex(8,(256*16)>>mapres,(176*8)>>mapres);
    
    if(!mappic)
    {
        system_pal();
        jwin_alert("View Map","Not enough memory.",NULL,NULL,"OK",NULL,13,27,lfont);
        game_pal();
        return;
    }
    
    // draw the map
    set_clip_rect(scrollbuf, 0, 0, scrollbuf->w, scrollbuf->h);
    
    for(int y=0; y<8; y++)
    {
        for(int x=0; x<16; x++)
        {
            if(!displayOnMap(x, y))
            {
                rectfill(scrollbuf, 256, 0, 511, 223, WHITE);
            }
            else
            {
                int s = (y<<4) + x;
                loadscr2(1,s,-1);
                
                for(int i=0; i<6; i++)
                {
                    if(tmpscr[1].layermap[i]<=0)
                        continue;
                    
                    if((ZCMaps[tmpscr[1].layermap[i]-1].tileWidth==ZCMaps[currmap].tileWidth) &&
                       (ZCMaps[tmpscr[1].layermap[i]-1].tileHeight==ZCMaps[currmap].tileHeight))
                    {
                        const int _mapsSize = (ZCMaps[currmap].tileWidth)*(ZCMaps[currmap].tileHeight);
                        
                        tmpscr2[i]=TheMaps[(tmpscr[1].layermap[i]-1)*MAPSCRS+tmpscr[1].layerscreen[i]];
                        
                        tmpscr2[i].data.resize(_mapsSize, 0);
                        tmpscr2[i].sflag.resize(_mapsSize, 0);
                        tmpscr2[i].cset.resize(_mapsSize, 0);
                    }
                }
                
                if(q30_layer_is_bg((tmpscr+1), 2)) do_layer(scrollbuf, 1, tmpscr+1, -256, playing_field_offset, 2);
                
                if(q30_layer_is_bg((tmpscr+1), 3)) do_layer(scrollbuf, 2, tmpscr+1, -256, playing_field_offset, 2);
                
                putscr(scrollbuf,256,0,tmpscr+1);
                do_layer(scrollbuf, 0, tmpscr+1, -256, playing_field_offset, 2);
                
                if(!q30_layer_is_bg((tmpscr+1), 2)) do_layer(scrollbuf, 1, tmpscr+1, -256, playing_field_offset, 2);
                
                putscrdoors(scrollbuf,256,0,tmpscr+1);
                if(q30_compat_rule(Q30_QR_PUSHBLOCK_SPRITE_LAYER))
                {
                    do_layer(scrollbuf,-2, tmpscr+1, -256, playing_field_offset, 2);
                    q30_draw_layer_blocks(scrollbuf, -256, playing_field_offset);
                }
                do_layer(scrollbuf,-3, tmpscr+1, -256, playing_field_offset, 2); // Freeform combos!
                
                if(!q30_layer_is_bg((tmpscr+1), 3)) do_layer(scrollbuf, 2, tmpscr+1, -256, playing_field_offset, 2);
                
                do_layer(scrollbuf, 3, tmpscr+1, -256, playing_field_offset, 2);
                do_layer(scrollbuf,-1, tmpscr+1, -256, playing_field_offset, 2);
                do_layer(scrollbuf, 4, tmpscr+1, -256, playing_field_offset, 2);
                do_layer(scrollbuf, 5, tmpscr+1, -256, playing_field_offset, 2);

                // 2.55/3.0 (qr_MAP_SPOILS_DARKROOMS off): a dark room is black here too
                if(q30_active() && !q30_version_rule(582) && (tmpscr[1].flags&fDARK) && !q30_new_darkroom())
                    rectfill(scrollbuf, 256, 0, 511, 223, BLACK);
            }
            
            stretch_blit(scrollbuf, mappic, 256, 0, 256, 176, x<<(8-mapres), (y*176)>>mapres, 256>>mapres, 176>>mapres);
        }
    }
    
    for(int i=0; i<6; ++i)
    {
        tmpscr2[i]=tmpscr_c[i];
        
        if(i>=2)
        {
            continue;
        }
        
        tmpscr[i]=tmpscr_b[i];
    }
    
    
    clear_keybuf();
    pause_all_sfx();
    
    // view it
    int delay = 0;
    static int show  = 3;
    
    do
    {
        load_control_state();
        int step = int(16.0/scales[sc]);
        step = (step>>1) + (step&1);
        bool r = cRbtn();
        
        if(cLbtn())
        {
            step <<= 2;
            delay = 0;
        }
        
        if(r)
        {
            if(rUp())
            {
                py+=step;
                redraw=true;
            }
            
            if(rDown())
            {
                py-=step;
                redraw=true;
            }
            
            if(rLeft())
            {
                px+=step;
                redraw=true;
            }
            
            if(rRight())
            {
                px-=step;
                redraw=true;
            }
        }
        else
        {
            if(Up())
            {
                py+=step;
                redraw=true;
            }
            
            if(Down())
            {
                py-=step;
                redraw=true;
            }
            
            if(Left())
            {
                px+=step;
                redraw=true;
            }
            
            if(Right())
            {
                px-=step;
                redraw=true;
            }
        }
        
        if(delay)
            --delay;
        else
        {
            bool a = cAbtn();
            bool b = cBbtn();
            
            if(a && !b)
            {
                sc=zc_min(sc+1,16);
                delay=8;
                redraw=true;
            }
            
            if(b && !a)
            {
                sc=zc_max(sc-1,0);
                delay=8;
                redraw=true;
            }
        }
        
        if(rPbtn())
            --show;
            
        px = vbound(px,-4096,4096);
        py = vbound(py,-1408,1408);
        
        double scale = scales[sc];
        
        if(!redraw)
        {
            blit(scrollbuf,framebuf,256,0,0,0,256,zc_view_h);
        }
        else
        {
            clear_to_color(framebuf,BLACK);
            stretch_blit(mappic,framebuf,0,0,mappic->w,mappic->h,
                         view_map_coord(256,px-mappic->w,scale),view_map_coord(224,py-mappic->h,scale),
                         int(mappic->w*scale),int(mappic->h*scale));
                         
            blit(framebuf,scrollbuf,0,0,256,0,256,zc_view_h);
            redraw=false;
        }
        
        int x = view_map_coord(256,px-((2048-lx)*2),scale);
        int y = view_map_coord(224,py-((704-ly)*2),scale);
        
        if(show&1)
        {
            line(framebuf,x-7,y-7,x+7,y+7,(frame&3)+252);
            line(framebuf,x+7,y-7,x-7,y+7,(frame&3)+252);
        }
        
        //    text_mode(BLACK);
        
        if(show&2 || r)
            textprintf_ex(framebuf,font,224,216,WHITE,BLACK,"%1.2f",scale);
            
        if(r)
        {
            textprintf_ex(framebuf,font,0,208,WHITE,BLACK,"m: %d %d",px,py);
            textprintf_ex(framebuf,font,0,216,WHITE,BLACK,"x: %d %d",x,y);
        }
        
        //since stuff in here accesses tmpscr and tmpscr2... -DD
        advanceframe(false, false);
        
        
        if(rSbtn())
            done = true;
            
    }
    while(!done && !Quit);
    
    destroy_bitmap(mappic);
    
    resume_all_sfx();
}

int onViewMap()
{
    // a newer quest's dmap can have a map script or a map subscreen instead
    bool q30_run_map_script();
    bool q30_open_map_subscreen();
    if(q30_run_map_script() || q30_open_map_subscreen())
        return D_O_K;

    if(Playing && currscr<128 && DMaps[currdmap].flags&dmfVIEWMAP)
    {
        clear_to_color(framebuf,BLACK);
        //      text_mode(BLACK);
        textout_centre_ex(framebuf,font,"Drawing map...",128,108,WHITE,BLACK);
        advanceframe(true);
        ViewMap();
    }
    
    return D_O_K;
}

bool isGrassType(int type)
{
    switch(type)
    {
    case cTALLGRASS:
    case cTALLGRASSNEXT:
    case cTALLGRASSTOUCHY:
        return true;
    }
    
    return false;
}

bool isFlowersType(int type)
{
    switch(type)
    {
    case cFLOWERS:
    case cFLOWERSTOUCHY:
        return true;
    }
    
    return false;
}

bool isBushType(int type)
{
    switch(type)
    {
    case cBUSH:
    case cBUSHNEXT:
    case cBUSHTOUCHY:
    case cBUSHNEXTTOUCHY:
        return true;
    }
    
    return false;
}

bool isSlashType(int type)
{
    switch(type)
    {
    case cSLASH:
    case cSLASHITEM:
    case cSLASHTOUCHY:
    case cSLASHITEMTOUCHY:
    case cSLASHNEXT:
    case cSLASHNEXTITEM:
    case cSLASHNEXTTOUCHY:
    case cSLASHNEXTITEMTOUCHY:
        return true;
    }
    
    return false;
}

bool isCuttableNextType(int type)
{
    switch(type)
    {
    case cSLASHNEXT:
    case cSLASHNEXTITEM:
    case cTALLGRASSNEXT:
    case cBUSHNEXT:
    case cSLASHNEXTTOUCHY:
    case cSLASHNEXTITEMTOUCHY:
    case cBUSHNEXTTOUCHY:
        return true;
    }
    
    return false;
}

bool isTouchyType(int type)
{
    switch(type)
    {
    case cSLASHTOUCHY:
    case cSLASHITEMTOUCHY:
    case cBUSHTOUCHY:
    case cFLOWERSTOUCHY:
    case cTALLGRASSTOUCHY:
    case cSLASHNEXTTOUCHY:
    case cSLASHNEXTITEMTOUCHY:
    case cBUSHNEXTTOUCHY:
        return true;
    }
    
    return false;
}

bool isCuttableType(int type)
{
    switch(type)
    {
    case cSLASH:
    case cSLASHITEM:
    case cBUSH:
    case cFLOWERS:
    case cTALLGRASS:
    case cTALLGRASSNEXT:
    case cSLASHNEXT:
    case cSLASHNEXTITEM:
    case cBUSHNEXT:
    
    case cSLASHTOUCHY:
    case cSLASHITEMTOUCHY:
    case cBUSHTOUCHY:
    case cFLOWERSTOUCHY:
    case cTALLGRASSTOUCHY:
    case cSLASHNEXTTOUCHY:
    case cSLASHNEXTITEMTOUCHY:
    case cBUSHNEXTTOUCHY:
        return true;
    }
    
    return false;
}

bool isCuttableItemType(int type)
{
    switch(type)
    {
    case cSLASHITEM:
    case cBUSH:
    case cFLOWERS:
    case cTALLGRASS:
    case cTALLGRASSNEXT:
    case cSLASHNEXTITEM:
    case cBUSHNEXT:
    
    case cSLASHITEMTOUCHY:
    case cBUSHTOUCHY:
    case cFLOWERSTOUCHY:
    case cTALLGRASSTOUCHY:
    case cSLASHNEXTITEMTOUCHY:
    case cBUSHNEXTTOUCHY:
        return true;
    }
    
    return false;
}


/*** end of maps.cc ***/

