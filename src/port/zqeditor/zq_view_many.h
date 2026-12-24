// 3.0's view of several screens at once in ZQuest's map panel (Zoom Out, up to 16 by 16), with its
// screen grid, region grid and the outline of the current screen; and the drawing tools over all the
// screens shown. A part of zquest.cpp, which includes it once (before refresh).
//
// One screen is the current one, as ever: the menus, panels and keys work on it, and a click on
// another screen shown makes that one current. The panel's own numbers (mapscreen_x, mapscreensize)
// stay what they are; the tools ask view_left, view_top and view_scale where the current screen is.
// With one screen shown those are the panel's numbers.
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0: src/zq/zquest.cpp and
// zq_class.h, GPL).

#ifndef ZQ_VIEW_MANY_H
#define ZQ_VIEW_MANY_H

#include "port/zqeditor/zq_autocombo.h"

int ViewScreens=1;              // how many screens across and down
int ViewScr=0;                  // the one at the top left
int ShowScreenGrid=0, ShowRegionGrid=1, ShowCurScreenOutline=1;

bool zq_view_many()
{
    return ViewScreens>1 && !prv_mode && zq_ui_profile_gen()>=0x300;
}

// Screens across and down as shown now (the preview and the older interfaces show one).
static int view_size()
{
    return zq_view_many() ? ViewScreens : 1;
}

// MapCursor::adjustViewScr: moves the view just enough to show the current screen.
static void view_follow()
{
    const int cx=Map.getCurrScr()%16, cy=Map.getCurrScr()/16, size=view_size();
    int vx=ViewScr%16, vy=ViewScr/16;
    
    if(cx<vx) vx=cx;
    else if(cx>=vx+size) vx=cx-size+1;
    
    if(cy<vy) vy=cy;
    else if(cy>=vy+size) vy=cy-size+1;
    
    if(vx+size>16) vx=16-size;
    if(vy+size>9) vy=9-size;
    if(vx<0) vx=0;
    if(vy<0) vy=0;
    
    ViewScr=vx+vy*16;
}

static double view_scale()
{
    return zq_view_many() ? double(mapscreensize)/ViewScreens : double(mapscreensize);
}

// Where a screen (-1: the current one) starts on the page.
static double view_left(int scr=-1)
{
    double x=mapscreen_x+(showedges?(16*mapscreensize):0);
    
    if(zq_view_many())
    {
        view_follow();
        x+=((scr<0 ? Map.getCurrScr() : scr)%16-ViewScr%16)*256*view_scale();
    }
    
    return x;
}

static double view_top(int scr=-1)
{
    double y=mapscreen_y+(showedges?(16*mapscreensize):0);
    
    if(zq_view_many())
    {
        view_follow();
        y+=((scr<0 ? Map.getCurrScr() : scr)/16-ViewScr/16)*176*view_scale();
    }
    
    return y;
}

// The combo column or row at an offset from the current screen's left or top.
static int view_combo(int v)
{
    return zq_view_many() ? int(floor(v/(16*view_scale()))) : (v>>4)/mapscreensize;
}

// Combo columns and rows shown.
static int view_cols()
{
    return 16*zc_min(view_size(),16-ViewScr%16);
}

static int view_rows()
{
    return 11*zc_min(view_size(),(ViewScr%16<=7 ? 9 : 8)-ViewScr/16);
}

// The mouse's combo in the view, from its top left; false: it isn't over a screen.
static bool view_mouse(int &gx, int &gy)
{
    view_follow();
    const double s=16*view_scale();
    gx=int(floor((gui_mouse_x()-view_left(ViewScr))/s));
    gy=int(floor((gui_mouse_y()-view_top(ViewScr))/s));
    return gx>=0 && gy>=0 && gx<view_cols() && gy<view_rows() && ViewScr+gx/16+gy/11*16<MAPSCRS;
}

// The screen under the mouse, or the current one.
static int view_screen_at_mouse()
{
    int gx, gy;
    
    if(!zq_view_many() || !view_mouse(gx,gy))
        return Map.getCurrScr();
        
    return ViewScr+gx/16+gy/11*16;
}

// A click on a screen shown makes it the current one.
static void view_click()
{
    const int scr=view_screen_at_mouse();
    
    if(scr!=Map.getCurrScr())
    {
        Map.setCurrScr(scr);
        refresh(rALL);
    }
}

// The right button works on the screen under the mouse, and the current one stays (unless its menu
// went somewhere).
struct ViewVisit
{
    int map, scr, there;
    
    ViewVisit() : map(Map.getCurrMap()), scr(Map.getCurrScr()), there(scr)
    {
        view_click();
        there=Map.getCurrScr();
    }
    
    ~ViewVisit()
    {
        if(there!=scr && Map.getCurrMap()==map && Map.getCurrScr()==there)
        {
            Map.setCurrScr(scr);
            refresh(rALL);
        }
    }
};

// The screens shown (none: only the current one is), for the undo steps (zq_undo.cpp).
void zq_view_screens(std::vector<int> &out)
{
    out.clear();
    
    if(!zq_view_many())
        return;
        
    view_follow();
    
    for(int dy=0; dy<ViewScreens; ++dy)
        for(int dx=0; dx<ViewScreens; ++dx)
        {
            const int sx=ViewScr%16+dx, sy=ViewScr/16+dy;
            
            if(sx<16 && sy<9 && sy*16+sx<MAPSCRS)
                out.push_back(sy*16+sx);
        }
}

// ---- the tools --------------------------------------------------------------------------------

// The screen that holds a combo of the view on a layer. NULL: nothing there. use: a screen not in
// use yet becomes one (upstream's AbsoluteScrMakeValid).
static mapscr *view_cell(int gx, int gy, int layer, int &pos, bool use)
{
    if(gx<0 || gy<0 || gx>=view_cols() || gy>=view_rows())
        return NULL;
        
    const int scr=ViewScr+gx/16+gy/11*16;
    
    if(scr>=MAPSCRS)
        return NULL;
        
    mapscr *m=Map.Scr(scr);
    
    if(use && !(m->valid&mVALID))
    {
        m->valid|=mVALID;
        m->color=Color;
    }
    
    if(layer>0)
    {
        const int map=m->layermap[layer-1]-1;
        
        if(map<0 || map>=map_count)
            return NULL;
            
        m=Map.AbsoluteScr(map,m->layerscreen[layer-1]);
        
        if(use && !(m->valid&mVALID))
        {
            m->valid|=mVALID;
            m->color=Color;
        }
    }
    
    pos=gy%11*16+gx%16;
    return m;
}

static void view_put(int gx, int gy, int layer, int cid, int cset)      // cid -1: only the cset
{
    int pos=0;
    mapscr *m=view_cell(gx,gy,layer,pos,true);
    
    if(!m)
        return;
        
    if(cid>=0)
        m->data[pos]=cid;
        
    m->cset[pos]=cset;
}

// The combo a brush has at a column and row (as draw has it for the two list layouts).
static bool view_brush_combo(int cx, int cy, int &cc)
{
    if(!combo_cols)
    {
        cc=Combo+cy*20+cx;
        return true;
    }
    
    cc=((cx/4)*52)+(cy*4)+(cx%4)+Combo%256;
    
    if(cc<0 || cc>=256)
        return false;
        
    cc+=Combo/256*256;
    return true;
}

static void view_alias_origin(const combo_alias &combo, int &ox, int &oy)
{
    ox=alias_origin&1 ? combo.width : 0;
    oy=alias_origin&2 ? combo.height : 0;
}

static void view_draw_alias(int gx, int gy)
{
    const combo_alias &combo=combo_aliases[combo_apos];
    int ox, oy, laypos=0;
    view_alias_origin(combo,ox,oy);
    
    for(int cz=0; cz<7; ++cz)
    {
        if(cz>0 && !(combo.layermask&(1<<(cz-1))))
            continue;
            
        if(cz>0)
            ++laypos;
            
        for(int cy=0; cy<=combo.height; ++cy)
            for(int cx=0; cx<=combo.width; ++cx)
            {
                const int p=cy*(combo.width+1)+cx+(combo.width+1)*(combo.height+1)*laypos;
                
                // (without layers it goes on the layer drawn on)
                if(combo.combos[p])
                    view_put(gx+cx-ox,gy+cy-oy,combo.layermask ? cz : CurrentLayer,combo.combos[p],wrap(combo.csets[p]+alias_cset_mod,0,zq_last_cset()));
            }
    }
}

// draw, over all the screens shown. false: this mode draws on one screen only.
static bool view_draw(bool justcset)
{
    if(draw_mode!=dm_normal && draw_mode!=dm_alias && draw_mode!=dm_cpool && draw_mode!=dm_auto)
        return false;
        
    int gx, gy, lastx=-1, lasty=-1;
    
    if(!view_mouse(gx,gy))
        return true;
        
    Map.Ugo();
    saved=false;
    bool press=true;
    std::string why;
    
    while(gui_mouse_b() && why.empty())
    {
        if(view_mouse(gx,gy) && (press || gx!=lastx || gy!=lasty))
        {
            const int type=draw_mode==dm_auto ? zq_autocombo_type(combo_auto_pos) : -1;
            
            // Fence and Pancake Mountain: a diagonal step goes to the side the mouse is nearer first
            if(!press && (type==3 || type==4) && abs(gx-lastx)==1 && abs(gy-lasty)==1)
            {
                const double s=16*view_scale();
                const double nx=gui_mouse_x()-view_left(ViewScr)-(lastx+0.5)*s, ny=gui_mouse_y()-view_top(ViewScr)-(lasty+0.5)*s;
                
                if(fabs(nx)<fabs(ny))
                    gx=lastx;
                else
                    gy=lasty;
            }
            
            lastx=gx;
            lasty=gy;
            
            switch(draw_mode)
            {
            case dm_normal:
                for(int cy=0; cy<BrushHeight; ++cy)
                    for(int cx=0; cx<BrushWidth; ++cx)
                    {
                        int cc=Combo;
                        
                        if(view_brush_combo(cx,cy,cc))
                            view_put(gx+cx,gy+cy,CurrentLayer,justcset ? -1 : cc,CSet);
                    }
                    
                break;
                
            case dm_cpool:
            {
                int cid=Combo, cs=CSet;
                
                if(zq_cpool_pick(combo_pool_pos,cid,cs))
                    view_put(gx,gy,CurrentLayer,justcset ? -1 : cid,cs);
            }
            break;
            
            case dm_alias:
                view_draw_alias(gx,gy);
                break;
                
            case dm_auto:
            {
                int pos=0;
                
                if(view_cell(gx,gy,CurrentLayer,pos,true) &&
                        !zq_autocombo_draw(combo_auto_pos,ViewScr+gx/16+gy/11*16,pos,(gui_mouse_b()&2)!=0,press,why) && why.empty())
                    why="The autocombo can't be drawn.";
                    
                autocombo_brush_dirty=true;
            }
            break;
            }
            
            update_combobrush();
            press=false;
        }
        
        do_animations();
        refresh(rALL);
    }
    
    if(!why.empty())
    {
        while(gui_mouse_b())
        {
            /* wait for the button to come up */
        }
        
        const size_t nl=why.find('\n');
        jwin_alert("Autocombo",why.substr(0,nl).c_str(),nl==std::string::npos ? NULL : why.substr(nl+1).c_str(),NULL,"O&K",NULL,'k',0,lfont);
    }
    
    return true;
}

// Replace All: a combo's like on all the screens shown (Shift: a cset's).
static void view_replace(int c)
{
    view_follow();
    int pos=0;
    mapscr *m=view_cell((Map.getCurrScr()%16-ViewScr%16)*16+c%16,(Map.getCurrScr()/16-ViewScr/16)*11+c/16,CurrentLayer,pos,false);
    
    if(!m)
        return;
        
    const int targetcombo=m->data[pos], targetcset=m->cset[pos];
    const bool only_cset=key[KEY_LSHIFT] || key[KEY_RSHIFT];
    saved=false;
    Map.Ugo();
    
    for(int y=0; y<view_rows(); ++y)
        for(int x=0; x<view_cols(); ++x)
            if((m=view_cell(x,y,CurrentLayer,pos,false))!=NULL && m->cset[pos]==targetcset && (only_cset || m->data[pos]==targetcombo))
            {
                int cid=Combo, cs=CSet;
                
                if(draw_mode!=dm_cpool || zq_cpool_pick(combo_pool_pos,cid,cs))
                    view_put(x,y,CurrentLayer,only_cset ? -1 : cid,cs);
            }
            
    refresh(rMAP);
}

static void view_draw_block(int start, int w, int h)
{
    view_follow();
    const int gx=(Map.getCurrScr()%16-ViewScr%16)*16+start%16, gy=(Map.getCurrScr()/16-ViewScr/16)*11+start/16;
    saved=false;
    Map.Ugo();
    
    for(int y=0; y<h; ++y)
        for(int x=0; x<w; ++x)
            view_put(gx+x,gy+y,CurrentLayer,Combo+y*4+x,CSet);
            
    refresh(rMAP+rSCRMAP);
}

// Ctrl+click: Flood (kind 0), Fill (1) and Fill2 (2: up to the brush's combo and cset) over all the
// screens shown that are in use, from the mouse on.
static void view_fill(int kind, bool diagonal, bool rclick)
{
    int gx, gy, pos=0;
    mapscr *m;
    
    if(!view_mouse(gx,gy))
        return;
        
    saved=false;
    Map.Ugo();
    
    if((m=view_cell(gx,gy,CurrentLayer,pos,true))==NULL)
        return;
        
    const bool only_cset=key[KEY_LSHIFT] || key[KEY_RSHIFT];
    const bool autos=draw_mode==dm_auto && kind<2;
    const int type=autos ? zq_autocombo_type(combo_auto_pos) : -1;
    const int targetcombo=m->data[pos], targetcset=m->cset[pos], cols=view_cols(), rows=view_rows();
    
    if(kind==1 && !diagonal && (type==3 || type==4))    // Fence, Pancake Mountain: Fill (4-way) flips
    {
        zq_autocombo_command(combo_auto_pos,ViewScr+gx/16+gy/11*16,pos,0,0);
        refresh(rMAP+rSCRMAP);
        return;
    }
    
    if(autos && (combo_auto_pos<0 || combo_auto_pos>=MAXAUTOCOMBOS || !combo_autos[combo_auto_pos].valid()))
        return;
        
    std::vector<int> todo, queue;
    
    if(kind==0)
    {
        for(int i=0; i<cols*rows; ++i)
            if((m=view_cell(i%cols,i/cols,CurrentLayer,pos,false))!=NULL && (m->valid&mVALID))
                todo.push_back(i);
    }
    else
    {
        std::vector<byte> seen(cols*rows,0);
        queue.push_back(gy*cols+gx);
        seen[queue[0]]=1;
        
        while(!queue.empty())
        {
            const int at=queue.back(), x=at%cols, y=at/cols;
            queue.pop_back();
            
            if((m=view_cell(x,y,CurrentLayer,pos,false))==NULL || !(m->valid&mVALID))
                continue;
                
            const int cid=m->data[pos], cset=m->cset[pos];
            bool ok;
            
            if(autos)
            {
                const combo_auto &a=combo_autos[combo_auto_pos];
                const bool ignored=a.isIgnoredCombo(cid), replace=a.getType()==AUTOCOMBO_REPLACE;
                ok=rclick ? a.containsCombo(targetcombo) && a.containsCombo(cid) && !(replace && ignored) :
                   (cid==targetcombo || ignored) && !(replace && !ignored);
                ok=(ok && (cset==targetcset || ignored)) || at==gy*cols+gx;
            }
            else if(kind==1)
                ok=(only_cset || cid==targetcombo) && cset==targetcset;
            else
                ok=(only_cset || cid!=Combo) && cset!=CSet;
                
            if(!ok)
                continue;
                
            todo.push_back(at);
            
            for(int d=0; d<9; ++d)
            {
                const int dx=d%3-1, dy=d/3-1, nx=x+dx, ny=y+dy;
                
                if((!dx && !dy) || (!diagonal && dx && dy) || nx<0 || ny<0 || nx>=cols || ny>=rows || seen[ny*cols+nx])
                    continue;
                    
                seen[ny*cols+nx]=1;
                queue.push_back(ny*cols+nx);
            }
        }
    }
    
    std::string why;
    
    for(size_t i=0; i<todo.size() && why.empty(); ++i)
    {
        const int x=todo[i]%cols, y=todo[i]/cols;
        
        if(autos)
        {
            if(view_cell(x,y,CurrentLayer,pos,false))
                zq_autocombo_draw(combo_auto_pos,ViewScr+x/16+y/11*16,pos,rclick,false,why);
                
            continue;
        }
        
        int cid=Combo, cs=CSet;
        
        if(draw_mode==dm_cpool && kind>0 && !zq_cpool_pick(combo_pool_pos,cid,cs))
            continue;
            
        view_put(x,y,CurrentLayer,only_cset ? -1 : cid,cs);
    }
    
    refresh(rMAP+rSCRMAP);
}

// ---- the picture ------------------------------------------------------------------------------

static void view_dotted_rect(BITMAP *b, int x1, int y1, int x2, int y2, int c1, int c2)
{
    for(int x=x1; x<=x2; ++x)
    {
        putpixel(b,x,y1,(x+y1)&1 ? c1 : c2);
        putpixel(b,x,y2,(x+y2)&1 ? c1 : c2);
    }
    
    for(int y=y1; y<=y2; ++y)
    {
        putpixel(b,x1,y,(x1+y)&1 ? c1 : c2);
        putpixel(b,x2,y,(x2+y)&1 ? c1 : c2);
    }
}

// What belongs to one screen besides its combos: the squares, the FFCs' outlines, the place being
// picked (all in the screen's own pixels).
static void view_draw_marks(BITMAP *b, int scr)
{
    const mapscr &m=*Map.Scr(scr);
    const bool current=scr==Map.getCurrScr();
    
    if(current && showxypos_icon)
    {
        if(showxypos_color==vc(15))
            safe_rect(b,showxypos_x,showxypos_y,showxypos_x+showxypos_w-1,showxypos_y+showxypos_h-1,showxypos_color);
        else
            rectfill(b,showxypos_x,showxypos_y,showxypos_x+showxypos_w-1,showxypos_y+showxypos_h-1,showxypos_color);
    }
    
    if(current && showxypos_cursor_icon)
        safe_rect(b,showxypos_cursor_x,showxypos_cursor_y,showxypos_cursor_x+showxypos_w-1,showxypos_cursor_y+showxypos_h-1,vc(15));
        
    if(ShowSquares && ViewScreens<4)
    {
        if(m.stairx || m.stairy)
            safe_rect(b,m.stairx,m.stairy,m.stairx+15,m.stairy+15,vc(14));
            
        if(m.warparrivalx || m.warparrivaly)
            safe_rect(b,m.warparrivalx,m.warparrivaly,m.warparrivalx+15,m.warparrivaly+15,vc(10));
            
        for(int i=0; i<4; ++i)
            if(m.warpreturnx[i] || m.warpreturny[i])
            {
                int clr=vc(9);
                
                if(current && FlashWarpSquare==i)
                {
                    if(!FlashWarpClk)
                        FlashWarpSquare=-1;
                    else if(!(--FlashWarpClk%3))
                        clr=vc(15);
                }
                
                safe_rect(b,m.warpreturnx[i],m.warpreturny[i],m.warpreturnx[i]+15,m.warpreturny[i]+15,clr);
            }
    }
    
    if(ShowFFCs)
        for(int i=m.ffc_count()-1; i>=0; --i)
            if(m.ffdata[i] && (CurrentLayer<=1 || (m.ffflags[i]&ffOVERLAY)))
            {
                const int x1=m.ffx[i]/10000, y1=m.ffy[i]/10000;
                safe_rect(b,x1,y1,x1+16*(1+(m.ffwidth[i]>>6))-1,y1+16*(1+(m.ffheight[i]>>6))-1,vc(12));
            }
}

// The brush under the mouse.
static void view_draw_brush()
{
    int gx, gy;
    
    if(!view_mouse(gx,gy))
        return;
        
    int w=BrushWidth, h=BrushHeight, sx=0, sy=0;
    
    if(draw_mode==dm_alias)
    {
        const combo_alias &combo=combo_aliases[combo_apos];
        int ox, oy;
        view_alias_origin(combo,ox,oy);
        w=combo.width+1;
        h=combo.height+1;
        gx-=ox;
        gy-=oy;
    }
    else if(draw_mode==dm_cpool || draw_mode==dm_auto)
        w=h=1;
        
    const double s=16*view_scale();
    const int lift=FloatBrush && draw_mode!=dm_alias ? zc_max(1,int(SHADOW_DEPTH*view_scale())) : 0;
    const int x1=int(view_left(ViewScr)+gx*s), y1=int(view_top(ViewScr)+gy*s);
    const int x2=int(view_left(ViewScr)+(gx+w)*s), y2=int(view_top(ViewScr)+(gy+h)*s);
    masked_stretch_blit(brushbmp,menu1,sx,sy,w*16,h*16,x1-lift,y1-lift,x2-x1,y2-y1);
    
    for(int y=y1-lift; lift && y<y2; ++y)
        for(int x=x1-lift; x<x2; ++x)
            if((x>=x2-lift || y>=y2-lift) && ((x^y)&1))
                putpixel(menu1,x,y,vc(0));
}

static void view_refresh(int flags)
{
    static BITMAP *b=NULL;
    
    if(!b)
        b=create_bitmap_ex(8,256,176);
        
    view_follow();
    Map.setCurrScr(Map.getCurrScr());
    const double s=view_scale(), left=view_left(ViewScr), top=view_top(ViewScr);
    const int vx=ViewScr%16, vy=ViewScr/16, layer=CurrentLayer;
    const int px2=mapscreen_x+(showedges?288:256)*mapscreensize-1, py2=mapscreen_y+(showedges?208:176)*mapscreensize-1;
    const int in_x1=int(left), in_y1=int(top), in_x2=in_x1+256*mapscreensize-1, in_y2=in_y1+176*mapscreensize-1;
    // around two by two screens the neighbors show, as around one
    const int around=showedges && ViewScreens==2 && !zq_opt.no_edges ? 1 : 0;
    rectfill(menu1,mapscreen_x,mapscreen_y,px2,py2,vc(0));
    set_clip_rect(menu1,mapscreen_x,mapscreen_y,px2,py2);
    
    for(int dy=-around; dy<ViewScreens+around; ++dy)
        for(int dx=-around; dx<ViewScreens+around; ++dx)
        {
            const int sx=vx+dx, sy=vy+dy, scr=sy*16+sx;
            
            if(sx<0 || sy<0 || sx>15 || sy>8 || scr>=MAPSCRS)
                continue;
                
            if(!layers_valid(Map.Scr(scr)))
                fix_layers(Map.Scr(scr),true);
                
            clear_to_color(b,vc(0));
            Map.draw(b,0,0,Flags,-1,scr);
            CurrentLayer=layer;     // (zmap::draw goes to layer 0 for a screen without this one)
            
            if(dx>=0 && dy>=0 && dx<ViewScreens && dy<ViewScreens)
                view_draw_marks(b,scr);
                
            const int x1=int(floor(left+dx*256*s)), y1=int(floor(top+dy*176*s));
            stretch_blit(b,menu1,0,0,256,176,x1,y1,int(floor(left+(dx+1)*256*s))-x1,int(floor(top+(dy+1)*176*s))-y1);
        }
        
    zq_view_highlight=-1;
    
    if(around)
        for(int y=mapscreen_y; y<=py2; ++y)
            for(int x=mapscreen_x; x<=px2; ++x)
            {
                if(x==in_x1 && y>=in_y1 && y<=in_y2)
                    x=in_x2+1;
                    
                if(((x^y)&1)==0)
                    putpixel(menu1,x,y,vc(0));
            }
            
    set_clip_rect(menu1,in_x1,in_y1,in_x2,in_y2);
    int gx, gy;
    
    if(!(flags&rNOCURSOR) && ((ComboBrush && !ComboBrushPause)||draw_mode==dm_alias) && view_mouse(gx,gy))
    {
        arrowcursor=false;
        set_mouse_sprite(mouse_bmp[zq_opt.hide_mouse ? MOUSE_BMP_BLANK : MOUSE_BMP_NORMAL][0]);
        view_draw_brush();
    }
    else if(!arrowcursor)
    {
        set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
        arrowcursor=true;
    }
    
    if(ShowGrid)
    {
        for(int x=1; x<16*ViewScreens; ++x)
            _allegro_vline(menu1,int(left+x*16*s),in_y1,in_y2,vc(GridColor));
            
        for(int y=1; y<11*ViewScreens; ++y)
            _allegro_hline(menu1,in_x1,int(top+y*16*s),in_x2,vc(GridColor));
    }
    
    if(ShowScreenGrid)
    {
        const int color=vc((GridColor+8)%16);
        
        for(int x=1; x<ViewScreens; ++x)
            _allegro_vline(menu1,int(left+x*256*s),in_y1,in_y2,color);
            
        for(int y=1; y<ViewScreens; ++y)
            _allegro_hline(menu1,in_x1,int(top+y*176*s),in_x2,color);
    }
    
    byte halves[64], ids[128];
    std::vector<ZqRegionDesc> regions;
    
    if(ShowRegionGrid && zq_region_ids(Map.getCurrMap(),halves))
    {
        for(int i=0; i<128; ++i)
            ids[i]=i&1 ? halves[i/2]&15 : halves[i/2]>>4;
            
        zq_regions_valid(ids,&regions);
    }
    
    for(size_t i=0; i<regions.size(); ++i)
    {
        const ZqRegionDesc &r=regions[i];
        const int x1=int(view_left(r.screen)), y1=int(view_top(r.screen));
        const int x2=x1+int(256*s)*r.w, y2=y1+int(176*s)*r.h;
        rect(menu1,x1+2,y1+2,x2-2,y2-2,vc(1));
        rect(menu1,x1+1,y1+1,x2-1,y2-1,vc(15));
        rect(menu1,x1,y1,x2,y2,vc(1));
    }
    
    if(ShowCurScreenOutline)
    {
        const int x1=int(view_left()), y1=int(view_top()), x2=x1+int(256*s), y2=y1+int(176*s);
        view_dotted_rect(menu1,x1+2,y1+2,x2-2,y2-2,vc(1),vc(0));
        rect(menu1,x1+1,y1+1,x2-1,y2-1,vc(14));
        view_dotted_rect(menu1,x1,y1,x2,y2,vc(1),vc(0));
    }
    
    set_clip_rect(menu1,0,0,menu1->w-1,menu1->h-1);
}

// ---- the menu's and keys' functions ------------------------------------------------------------

// The number of screens is kept for each quest, as upstream keeps it.
static std::string view_section()
{
    std::string name=filepath ? filepath : "";
    const size_t slash=name.find_last_of("/\\");
    return "qst "+(slash==std::string::npos ? name : name.substr(slash+1));
}

void zq_view_poll()
{
    static std::string quest;
    const std::string now=view_section();
    
    if(now==quest)
        return;
        
    quest=now;
    ViewScreens=vbound(get_config_int(now.c_str(),"zoom_num_screens",1),1,16);
    
    if(zq_view_many())
        refresh(rALL);
}

static int view_zoom(int change)
{
    if(prv_mode || zq_ui_profile_gen()<0x300)
        return D_O_K;
        
    ViewScreens=vbound(ViewScreens+change,1,16);
    set_config_int(view_section().c_str(),"zoom_num_screens",ViewScreens);
    refresh(rCLEAR|rALL);
    return D_O_K;
}

int onZoomIn()
{
    return view_zoom(-1);
}

int onZoomOut()
{
    return view_zoom(1);
}

int onToggleScreenGrid()
{
    ShowScreenGrid=!ShowScreenGrid;
    set_config_int("zquest","show_screen_grid",ShowScreenGrid);
    refresh(rMAP);
    return D_O_K;
}

int onToggleRegionGrid()
{
    ShowRegionGrid=!ShowRegionGrid;
    set_config_int("zquest","show_region_grid",ShowRegionGrid);
    refresh(rMAP);
    return D_O_K;
}

int onToggleCurrentScreenOutline()
{
    ShowCurScreenOutline=!ShowCurScreenOutline;
    set_config_int("zquest","show_current_screen_outline",ShowCurScreenOutline);
    refresh(rMAP);
    return D_O_K;
}

#endif
