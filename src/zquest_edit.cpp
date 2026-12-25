//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  zquest_edit.cpp
//
//  Editing with the mouse: picking combos, brushes, fills, FFCs, and domouse().
//  (part of zquest.cpp until X.18)
//
//--------------------------------------------------------

#include "zquest_local.h"

static void autobrush_single();

void select_scr()
{
    if(Map.getCurrMap()>=Map.getMapCount())
        return;
        
    int tempcb=ComboBrush;
    ComboBrush=0;
    
    //scooby
    while(gui_mouse_b())
    {
        /*
            int x=gui_mouse_x();
            if(x>minimap.x+(minimap.w-6)*BMM)   x=minimap.x+3+(minimap.w-6)*BMM;
            if(x<minimap.x+3)   x=minimap.x+3;
            int y=gui_mouse_y();
            if(y>minimap.y+9+3+(minimap.h-6)*BMM) y=minimap.y+9+3+(minimap.h-6)*BMM;
            if(y<minimap.y+9+3) y=minimap.y+9+3;
            int s=(((y-(minimap.y+9+3))/(3*BMM))<<4)+((x-(minimap.x+3))/(3*BMM));
        */
        
        int x=gui_mouse_x();
        int y=gui_mouse_y();
        int s=(vbound(((y-(minimap.y+9+3))/(3*BMM)),0,8)  <<4)+ vbound(((x-(minimap.x+3))/(3*BMM)),0,15);
        
        if(s>=MAPSCRS)
            s-=16;
            
        if(s!=Map.getCurrScr())
        {
            Map.setCurrScr(s);
            //      vsync();
            //      refresh(rALL);
        }
        
        do_animations();
        refresh(rALL);
    }
    
    ComboBrush=tempcb;
}

bool select_favorite()
{
    int tempcb=ComboBrush;
    ComboBrush=0;
    bool valid=false;
    
    while(gui_mouse_b())
    {
        valid=false;
        int x=gui_mouse_x();
        
        if(x<favorites_list.x) x=favorites_list.x;
        
        if(x>favorites_list.x+(favorites_list.w*16)-1) x=favorites_list.x+(favorites_list.w*16)-1;
        
        int y=gui_mouse_y();
        
        if(y<favorites_list.y) y=favorites_list.y;
        
        if(y>favorites_list.y+(favorites_list.h*16)-1) y=favorites_list.y+(favorites_list.h*16)-1;
        
        int tempc=(((y-favorites_list.y)>>4)*favorites_list.w)+((x-favorites_list.x)>>4);
        
        if(draw_mode!=dm_alias)
        {
            if(favorite_combos[tempc]!=-1)
            {
                Combo=favorite_combos[tempc];
                autobrush_single();
                valid=true;
            }
        }
        else
        {
            if(favorite_comboaliases[tempc]!=-1)
            {
                combo_apos=favorite_comboaliases[tempc];
                valid=true;
            }
        }
        
        do_animations();
        refresh(rALL);
    }
    
    ComboBrush=tempcb;
    return valid;
}

void set_brush_width(int width);
void set_brush_height(int height);

// 2.55's and 3.0's AutoBrush: the combos dragged over size the brush (zq_draw_menu.h).
static bool autobrush_once=false;               // (Alt: until something was drawn)

static bool autobrush_on()
{
    return zq_opt_on() && zq_opt.auto_brush;
}

// A single combo was picked.
static void autobrush_single()
{
    if(autobrush_on() && (BrushWidth!=1 || BrushHeight!=1))
    {
        set_brush_width(1);
        set_brush_height(1);
    }
}

static void autobrush_drawn()
{
    if(autobrush_once)
    {
        autobrush_once=false;
        set_brush_width(1);
        set_brush_height(1);
    }
}

static void select_combo_area(int clist)
{
    const size_and_pos &list=combolist[clist];
    const int tempcb=ComboBrush, first=First[clist];
    int fromx=-1, fromy=-1;
    ComboBrush=0;
    autobrush_once=key[KEY_ALT]||key[KEY_ALTGR];
    
    while(gui_mouse_b())
    {
        const int cx=vbound((gui_mouse_x()-list.x)/zq_combo_cell,0,list.w-1);
        const int cy=vbound((gui_mouse_y()-list.y)/zq_combo_cell,0,list.h-1);
        
        if(fromx<0)
        {
            fromx=cx;
            fromy=cy;
        }
        
        set_brush_width(vbound(abs(fromx-cx)+1,1,16));
        set_brush_height(vbound(abs(fromy-cy)+1,1,11));
        Combo=first+(cy<fromy ? cy : fromy)*list.w+(cx<fromx ? cx : fromx);
        do_animations();
        refresh(rALL);
        First[clist]=first;                     // (the bars above and below don't scroll meanwhile)
    }
    
    if(key[KEY_ALT]||key[KEY_ALTGR])
        autobrush_once=true;
        
    ComboBrush=tempcb;
}

void select_combo(int clist)
{
    current_combolist=clist;
    
    if(autobrush_on())
    {
        select_combo_area(clist);
        return;
    }
    
    int tempcb=ComboBrush;
    ComboBrush=0;
    
    while(gui_mouse_b())
    {
        int x=gui_mouse_x();
        
        if(x<combolist[current_combolist].x) x=combolist[current_combolist].x;
        
        if(x>combolist[current_combolist].x+(combolist[current_combolist].w*zq_combo_cell)-1) x=combolist[current_combolist].x+(combolist[current_combolist].w*zq_combo_cell)-1;
        
        int y=gui_mouse_y();
        
        if(y<combolist[current_combolist].y) y=combolist[current_combolist].y;
        
        if(y>combolist[current_combolist].y+(combolist[current_combolist].h*zq_combo_cell)-1) y=combolist[current_combolist].y+(combolist[current_combolist].h*zq_combo_cell)-1;
        
        Combo=(((y-combolist[current_combolist].y)/zq_combo_cell)*combolist[current_combolist].w)+((x-combolist[current_combolist].x)/zq_combo_cell)+First[current_combolist];
        do_animations();
        refresh(rALL);
    }
    
    ComboBrush=tempcb;
}

void select_comboa(int clist)
{
    current_comboalist=clist;
    int tempcb=ComboBrush;
    ComboBrush=0;
    alias_cset_mod=0;
    
    while(gui_mouse_b())
    {
        int x=gui_mouse_x();
        
        if(x<comboaliaslist[current_comboalist].x) x=comboaliaslist[current_comboalist].x;
        
        if(x>comboaliaslist[current_comboalist].x+(comboaliaslist[current_comboalist].w*zq_combo_cell)-1) x=comboaliaslist[current_comboalist].x+(comboaliaslist[current_comboalist].w*zq_combo_cell)-1;
        
        int y=gui_mouse_y();
        
        if(y<comboaliaslist[current_comboalist].y) y=comboaliaslist[current_comboalist].y;
        
        if(y>comboaliaslist[current_comboalist].y+(comboaliaslist[current_comboalist].h*zq_combo_cell)-1) y=comboaliaslist[current_comboalist].y+(comboaliaslist[current_comboalist].h*zq_combo_cell)-1;
        
        // (in the Pool and Autocombo modes: a pool or an autocombo)
        alias_sel()=(((y-comboaliaslist[current_comboalist].y)/zq_combo_cell)*comboaliaslist[current_comboalist].w)+((x-comboaliaslist[current_comboalist].x)/zq_combo_cell)+alias_listpos()[current_comboalist];
        
        if(draw_mode==dm_auto)
            zq_autocombo_height=zq_autocombo_default_height(combo_auto_pos);
            
        do_animations();
        refresh(rALL);
    }
    
    ComboBrush=tempcb;
}

int zq_cpool_brush_entry(int pool, int index, int &cid, int &cs);   // zq_autocombo_draw.cpp
int zq_autocombo_floating_cid(int index, int screen, int pos);      // zq_autocombo_draw.cpp

// The Autocombo mode's brush (upstream's combobrushoverride, get_autocombo_floating_cid): with
// the mouse over the map, the combo the autocombo would place there. Worked out again when the
// position, the autocombo, its height, the layer or the screen changes, and after each placement
// (autocombo_brush_dirty); a pattern picking from a pool would otherwise change every frame.
// Elsewhere, the autocombo's own combo.
static int autocombo_brush_key[6]={-1,-1,-1,-1,-1,-1};
static int autocombo_brush_cid=-1;

static int autocombo_brush_combo()
{
    int x=gui_mouse_x();
    int y=gui_mouse_y();
    const int at=view_screen_at_mouse();
    int startxint=int(view_left(at));
    int startyint=int(view_top(at));
    int pos=-1;

    if(isinRect(x,y,startxint,startyint,startxint+int(256*view_scale())-1,startyint+int(176*view_scale())-1))
        pos=(int((y-startyint)/(16*view_scale())))*16+int((x-startxint)/(16*view_scale()));

    const int key[6]={pos,combo_auto_pos,zq_autocombo_height,CurrentLayer,Map.getCurrMap(),at};

    if(autocombo_brush_dirty || memcmp(key,autocombo_brush_key,sizeof(key)))
    {
        memcpy(autocombo_brush_key,key,sizeof(key));
        autocombo_brush_dirty=false;
        autocombo_brush_cid=pos<0 ? -1 : zq_autocombo_floating_cid(combo_auto_pos,at,pos);

        if(getenv("ZQ_AUTOCOMBO_TRACE"))
            al_trace("autocombo brush: autocombo %d at %d: combo %d\n",combo_auto_pos,pos,autocombo_brush_cid);
    }

    return autocombo_brush_cid>=0 ? autocombo_brush_cid : cpool_preview_combo(NULL);
}

void update_combobrush()
{
    clear_bitmap(brushbmp);
    
    if(draw_mode==dm_cpool)
    {
        // the pool's combos in a 4x4 grid, as the alias preview shows them (the brush itself
        // is the top left one: a pool places one random combo at a time)
        for(int i=0; i<16; ++i)
        {
            int cid=0, cs=CSet;

            if(zq_cpool_brush_entry(combo_pool_pos, i, cid, cs))
                put_combo(brushbmp,(i&3)<<4,(i>>2)<<4,cid,cs,Flags&(cFLAGS|cWALK),0);
        }
    }
    else if(draw_mode==dm_auto)
    {
        put_combo(brushbmp,0,0,autocombo_brush_combo(),CSet,Flags&(cFLAGS|cWALK),0);
    }
    else if(draw_mode==dm_alias)
    {
        //int count=(combo_aliases[combo_apos].width+1)*(combo_aliases[combo_apos].height+1)*(comboa_lmasktotal(combo_aliases[combo_apos].layermask));
        for(int z=0; z<=comboa_lmasktotal(combo_aliases[combo_apos].layermask); z++)
        {
            for(int y=0; y<=combo_aliases[combo_apos].height; y++)
            {
                for(int x=0; x<=combo_aliases[combo_apos].width; x++)
                {
                    int position = ((y*(combo_aliases[combo_apos].width+1))+x)+((combo_aliases[combo_apos].width+1)*(combo_aliases[combo_apos].height+1)*z);
                    
                    if(combo_aliases[combo_apos].combos[position])
                    {
                        if(z==0)
                        {
                            putcombo(brushbmp,x<<4,y<<4,combo_aliases[combo_apos].combos[position],wrap(combo_aliases[combo_apos].csets[position]+alias_cset_mod, 0, zq_last_cset()));
                        }
                        else
                        {
                            overcombo(brushbmp,x<<4,y<<4,combo_aliases[combo_apos].combos[position],wrap(combo_aliases[combo_apos].csets[position]+alias_cset_mod, 0, zq_last_cset()));
                        }
                    }
                }
            }
        }
        
        switch(alias_origin)
        {
        case 0:
            //if(!(combo_aliases[combo_apos].combos[0]))
            textprintf_shadowed_ex(brushbmp, sfont, 6, 6, vc(15), vc(0), -1, "x");
            break;
            
        case 1:
            //if(!(combo_aliases[combo_apos].combos[combo_aliases[combo_apos].width]))
            textprintf_shadowed_ex(brushbmp, sfont, 6+(combo_aliases[combo_apos].width*16), 6, vc(15), vc(0), -1, "x");
            break;
            
        case 2:
            //if(!(combo_aliases[combo_apos].combos[(combo_aliases[combo_apos].width+1)*combo_aliases[combo_apos].height]))
            textprintf_shadowed_ex(brushbmp, sfont, 6, 6+(combo_aliases[combo_apos].height*16), vc(15), vc(0), -1, "x");
            break;
            
        case 3:
            //if(!(combo_aliases[combo_apos].combos[(combo_aliases[combo_apos].width+1)*(combo_aliases[combo_apos].height)-1]))
            textprintf_shadowed_ex(brushbmp, sfont, 6+(combo_aliases[combo_apos].width*16), 6+(combo_aliases[combo_apos].height*16), vc(15), vc(0), -1, "x");
            break;
        }
    }
    else
    {
        if(combo_cols==false)
        {
            for(int i=0; i<256; i++)
            {
                if(((i%COMBOS_PER_ROW)<BrushWidth)&&((i/COMBOS_PER_ROW)<BrushHeight))
                {
                    put_combo(brushbmp,(i%COMBOS_PER_ROW)<<4,(i/COMBOS_PER_ROW)<<4,Combo+i,CSet,Flags&(cFLAGS|cWALK),0);
                }
            }
        }
        else
        {
            int c = 0;
            
            for(int i=0; i<256; i++)
            {
                if(((i%COMBOS_PER_ROW)<BrushWidth)&&((i/COMBOS_PER_ROW)<BrushHeight))
                {
                    put_combo(brushbmp,(i%COMBOS_PER_ROW)<<4,(i/COMBOS_PER_ROW)<<4,Combo+c,CSet,Flags&(cFLAGS|cWALK),0);
                }
                
                ++c;
                
                if((i&3)==3)
                    c+=48;
                    
                if((i%COMBOS_PER_ROW)==(COMBOS_PER_ROW-1))
                    c-=256;
            }
        }
    }
}

byte relational_source_grid[256]=
{
    0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15,
    16, 16, 17, 17, 18, 18, 19, 19, 16, 16, 17, 17, 18, 18, 19, 19,
    20, 20, 20, 20, 21, 21, 21, 21, 22, 22, 22, 22, 23, 23, 23, 23,
    24, 24, 24, 24, 25, 25, 25, 25, 24, 24, 24, 24, 25, 25, 25, 25,
    26, 27, 26, 27, 26, 27, 26, 27, 28, 29, 28, 29, 28, 29, 28, 29,
    30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
    31, 31, 31, 31, 31, 31, 31, 31, 32, 32, 32, 32, 32, 32, 32, 32,
    33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33, 33,
    34, 35, 36, 37, 34, 35, 36, 37, 34, 35, 36, 37, 34, 35, 36, 37,
    38, 38, 39, 39, 38, 38, 39, 39, 38, 38, 39, 39, 38, 38, 39, 39,
    40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40,
    41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41,
    42, 43, 42, 43, 42, 43, 42, 43, 42, 43, 42, 43, 42, 43, 42, 43,
    44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44,
    45, 45, 45, 45, 45, 45, 45, 45, 45, 45, 45, 45, 45, 45, 45, 45,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46
};


// The Pool and Autocombo modes (port/zqeditor/zq_autocombo_draw.cpp; upstream's draw() for
// dm_cpool and dm_auto). While a button is held, each position the mouse moves onto gets a
// weighted random pick of the combo pool (Shift: only its cset), or the autocombo's pattern run
// there (the right button erases with it). Fence and Pancake Mountain only move in straight
// lines, as upstream's do.

static void draw_cpool_mode(bool justcset)
{
    int test_cid=Combo, test_cs=CSet;

    if(draw_mode==dm_cpool && !zq_cpool_pick(combo_pool_pos, test_cid, test_cs))
        return;

    Map.Ugo();
    saved=false;
    int drawmap, drawscr;

    if(CurrentLayer==0)
    {
        drawmap=Map.getCurrMap();
        drawscr=Map.getCurrScr();
    }
    else
    {
        drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
        drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];

        if(drawmap<0)
        {
            return;
        }
    }

    if(!(Map.AbsoluteScr(drawmap, drawscr)->valid&mVALID))
    {
        Map.CurrScr()->valid|=mVALID;
        Map.AbsoluteScr(drawmap, drawscr)->valid|=mVALID;
        Map.setcolor(Color);
    }

    refresh(rMAP+rSCRMAP);
    int lastx=-1, lasty=-1;
    bool pressframe=true;
    std::string why;

    while(gui_mouse_b())
    {
        int x=gui_mouse_x();
        int y=gui_mouse_y();
        double startx=view_left();
        double starty=view_top();
        int startxint=int(view_left());
        int startyint=int(view_top());

        if(isinRect(x,y,startxint,startyint,int(startx+(256*view_scale())-1),int(starty+(176*view_scale())-1)))
        {
            int cx=int((x-startxint)/(16*view_scale()));
            int cy=int((y-startyint)/(16*view_scale()));

            if(!pressframe && cx==lastx && cy==lasty)
            {
                do_animations();
                refresh(rALL);
                continue;
            }

            const int type=draw_mode==dm_auto ? zq_autocombo_type(combo_auto_pos) : -1;

            // Fence (3) and Pancake Mountain (4): a diagonal step goes to the side the mouse is
            // nearer first
            if(!pressframe && (type==3 || type==4) && abs(cx-lastx)==1 && abs(cy-lasty)==1)
            {
                int ccx=lastx*int(16*view_scale())+8, ccy=lasty*int(16*view_scale())+8;
                int nx=x-startxint, ny=y-startyint;

                if(abs(nx-ccx)<abs(ny-ccy))
                {
                    cx=lastx;
                    cy=vbound(lasty+((ny-ccy)<0 ? -1 : 1),0,10);
                }
                else
                {
                    cx=vbound(lastx+((nx-ccx)<0 ? -1 : 1),0,15);
                    cy=lasty;
                }
            }

            lastx=cx;
            lasty=cy;
            int c=(cy*16)+cx;

            if(draw_mode==dm_cpool)
            {
                int cid=Combo, cs=CSet;

                if(zq_cpool_pick(combo_pool_pos, cid, cs))
                {
                    if(!justcset) Map.AbsoluteScr(drawmap, drawscr)->data[c]=cid;

                    Map.AbsoluteScr(drawmap, drawscr)->cset[c]=cs;
                }
            }
            else if(!zq_autocombo_draw(combo_auto_pos, Map.getCurrScr(), c, (gui_mouse_b()&2)!=0, pressframe, why))
            {
                break;
            }
            else
            {
                // the brush shows what would go here now (upstream: get_autocombo_floating_cid
                // after each draw_autocombo)
                autocombo_brush_dirty=true;
                update_combobrush();

                if(getenv("ZQ_AUTOCOMBO_TRACE"))
                    al_trace("autocombo placed: autocombo %d at %d: combo %d\n",combo_auto_pos,c,(int)Map.AbsoluteScr(drawmap, drawscr)->data[c]);
            }

            pressframe=false;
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

        // up to three lines of reasons
        std::string l[3];
        size_t at=0;

        for(int i=0; i<3 && at<=why.size(); ++i)
        {
            size_t nl=why.find('\n',at);
            l[i]=why.substr(at,nl==std::string::npos ? std::string::npos : nl-at);
            at=nl==std::string::npos ? why.size()+1 : nl+1;
        }

        jwin_alert("Autocombo",l[0].c_str(),l[1].empty() ? NULL : l[1].c_str(),l[2].empty() ? NULL : l[2].c_str(),"O&K",NULL,'k',0,lfont);
    }
}

void draw(bool justcset)
{
    if(zq_view_many() && view_draw(justcset))
        return;
        
    if(draw_mode==dm_cpool || draw_mode==dm_auto)
    {
        draw_cpool_mode(justcset);
        return;
    }

    Map.Ugo();
    saved=false;
    int drawmap, drawscr;
    
    if(CurrentLayer==0)
    {
        drawmap=Map.getCurrMap();
        drawscr=Map.getCurrScr();
    }
    else
    {
        drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
        drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
        
        if(drawmap<0)
        {
            return;
        }
    }
    
    if(!(Map.AbsoluteScr(drawmap, drawscr)->valid&mVALID))
    {
        Map.CurrScr()->valid|=mVALID;
        Map.AbsoluteScr(drawmap, drawscr)->valid|=mVALID;
        Map.setcolor(Color);
    }
    
    refresh(rMAP+rSCRMAP);
    
    while(gui_mouse_b())
    {
        int x=gui_mouse_x();
        int y=gui_mouse_y();
        double startx=view_left();
        double starty=view_top();
        int startxint=int(view_left());
        int startyint=int(view_top());
        
        if(isinRect(x,y,startxint,startyint,int(startx+(256*view_scale())-1),int(starty+(176*view_scale())-1)))
        {
            int cxstart=int((x-startxint)/(16*view_scale()));
            int cystart=int((y-startyint)/(16*view_scale()));
            int cstart=(cystart*16)+cxstart;
            combo_alias *combo = &combo_aliases[combo_apos];
            
            switch(draw_mode)
            {
            case dm_normal:
            {
                int cc=Combo;
                
                if(!combo_cols)
                {
                    for(int cy=0; cy+cystart<11&&cy<BrushHeight; cy++)
                    {
                        for(int cx=0; cx+cxstart<16&&cx<BrushWidth; cx++)
                        {
                            int c=cstart+(cy*16)+cx;
                            
                            if(!(key[KEY_LSHIFT]||key[KEY_RSHIFT]))
                            {
                                if(!justcset) Map.AbsoluteScr(drawmap, drawscr)->data[c]=cc+cx;
                            }
                            
                            Map.AbsoluteScr(drawmap, drawscr)->cset[c]=CSet;
                        }
                        
                        cc+=20;
                    }
                }
                else
                {
                    int p=Combo/256;
                    int pc=Combo%256;
                    
                    for(int cy=0; cy+cystart<11&&cy<BrushHeight; cy++)
                    {
                        for(int cx=0; cx+cxstart<16&&cx<BrushWidth; cx++)
                        {
                            int c=cstart+(cy*16)+cx;
                            cc=((cx/4)*52)+(cy*4)+(cx%4)+pc;
                            
                            if(cc>=0&&cc<256)
                            {
                                cc+=(p*256);
                                
                                if(!justcset) Map.AbsoluteScr(drawmap, drawscr)->data[c]=cc;
                                
                                Map.AbsoluteScr(drawmap, drawscr)->cset[c]=CSet;
                            }
                        }
                    }
                }
                
                update_combobrush();
            }
            break;
            
            case dm_relational:
            {
                int c2,c3;
                int cx, cy, cx2, cy2;
                cy=cstart>>4;
                cx=cstart&15;
                
                if(key[KEY_LSHIFT]||key[KEY_RSHIFT])
                {
                    relational_tile_grid[(cy+rtgyo)][cx+rtgxo]=1;
                    Map.AbsoluteScr(drawmap, drawscr)->data[cstart]=Combo+47;
                    Map.AbsoluteScr(drawmap, drawscr)->cset[cstart]=CSet;
                }
                else
                {
                    relational_tile_grid[(cy+rtgyo)][cx+rtgxo]=0;
                }
                
                for(int y2=-1; y2<2; ++y2)
                {
                    cy2=cy+y2;
                    
                    if((cy2>11)||(cy2<0))
                    {
                        continue;
                    }
                    
                    for(int x2=-1; x2<2; ++x2)
                    {
                        cx2=cx+x2;
                        
                        if((cx2>15)||(cx2<0))
                        {
                            continue;
                        }
                        
                        c2=cstart+(y2*16)+x2;
                        c3=((relational_tile_grid[((cy2-1)+rtgyo)][(cx2+1)+rtgxo]?1:0)<<0)+
                           ((relational_tile_grid[((cy2-1)+rtgyo)][(cx2-1)+rtgxo]?1:0)<<1)+
                           ((relational_tile_grid[((cy2+1)+rtgyo)][(cx2-1)+rtgxo]?1:0)<<2)+
                           ((relational_tile_grid[((cy2+1)+rtgyo)][(cx2+1)+rtgxo]?1:0)<<3)+
                           ((relational_tile_grid[((cy2)+rtgyo)][(cx2+1)+rtgxo]?1:0)<<4)+
                           ((relational_tile_grid[((cy2-1)+rtgyo)][(cx2)+rtgxo]?1:0)<<5)+
                           ((relational_tile_grid[((cy2)+rtgyo)][(cx2-1)+rtgxo]?1:0)<<6)+
                           ((relational_tile_grid[((cy2+1)+rtgyo)][(cx2)+rtgxo]?1:0)<<7);
                           
                        if(relational_tile_grid[((c2>>4)+rtgyo)][(c2&15)+rtgxo]==0)
                        {
                            Map.AbsoluteScr(drawmap, drawscr)->data[c2]=Combo+relational_source_grid[c3];
                            Map.AbsoluteScr(drawmap, drawscr)->cset[c2]=CSet;
                        }
                    }
                }
            }
            break;
            
            case dm_dungeon:
            {
                int c2,c3,c4;
                int cx, cy, cx2, cy2;
                cy=cstart>>4;
                cx=cstart&15;
                
                if(key[KEY_LSHIFT]||key[KEY_RSHIFT])
                {
                    relational_tile_grid[(cy+rtgyo)][cx+rtgxo]=0;
                    
                    for(int y2=-1; y2<2; ++y2)
                    {
                        cy2=cy+y2;
                        
                        if((cy2>11)||(cy2<0))
                        {
                            continue;
                        }
                        
                        for(int x2=-1; x2<2; ++x2)
                        {
                            cx2=cx+x2;
                            
                            if((cx2>15)||(cx2<0))
                            {
                                continue;
                            }
                            
                            if(relational_tile_grid[(cy2+rtgyo)][cx2+rtgxo]!=0)
                            {
                                relational_tile_grid[(cy2+rtgyo)][cx2+rtgxo]=1;
                            };
                        }
                    }
                    
                    Map.AbsoluteScr(drawmap, drawscr)->data[cstart]=Combo;
                    Map.AbsoluteScr(drawmap, drawscr)->cset[cstart]=CSet;
                }
                else
                {
                    relational_tile_grid[(cy+rtgyo)][cx+rtgxo]=2;
                    
                    for(int y2=-1; y2<2; ++y2)
                    {
                        cy2=cy+y2;
                        
                        if((cy2>11)||(cy2<0))
                        {
                            continue;
                        }
                        
                        for(int x2=-1; x2<2; ++x2)
                        {
                            cx2=cx+x2;
                            
                            if((cx2>15)||(cx2<0))
                            {
                                continue;
                            }
                            
                            if(relational_tile_grid[(cy2+rtgyo)][cx2+rtgxo]==0)
                            {
                                relational_tile_grid[(cy2+rtgyo)][cx2+rtgxo]=1;
                            };
                        }
                    }
                    
                    Map.AbsoluteScr(drawmap, drawscr)->data[cstart]=Combo+48+47;
                    Map.AbsoluteScr(drawmap, drawscr)->cset[cstart]=CSet;
                }
                
                for(int y2=0; y2<11; ++y2)
                {
                    for(int x2=0; x2<16; ++x2)
                    {
                        c2=(y2*16)+x2;
                        c4=relational_tile_grid[((y2)+rtgyo)][(x2)+rtgxo];
                        c3=(((relational_tile_grid[((y2-1)+rtgyo)][(x2+1)+rtgxo]>c4)?1:0)<<0)+
                           (((relational_tile_grid[((y2-1)+rtgyo)][(x2-1)+rtgxo]>c4)?1:0)<<1)+
                           (((relational_tile_grid[((y2+1)+rtgyo)][(x2-1)+rtgxo]>c4)?1:0)<<2)+
                           (((relational_tile_grid[((y2+1)+rtgyo)][(x2+1)+rtgxo]>c4)?1:0)<<3)+
                           (((relational_tile_grid[((y2)+rtgyo)][(x2+1)+rtgxo]>c4)?1:0)<<4)+
                           (((relational_tile_grid[((y2-1)+rtgyo)][(x2)+rtgxo]>c4)?1:0)<<5)+
                           (((relational_tile_grid[((y2)+rtgyo)][(x2-1)+rtgxo]>c4)?1:0)<<6)+
                           (((relational_tile_grid[((y2+1)+rtgyo)][(x2)+rtgxo]>c4)?1:0)<<7);
                           
                        if(relational_tile_grid[(y2+rtgyo)][x2+rtgxo]<2)
                        {
                            Map.AbsoluteScr(drawmap, drawscr)->data[c2]=Combo+relational_source_grid[c3]+(48*c4);
                            Map.AbsoluteScr(drawmap, drawscr)->cset[c2]=CSet;
                        }
                    }
                }
            }
            break;
            
            case dm_alias:
                if(!combo->layermask)
                {
                    int ox=0, oy=0;
                    
                    switch(alias_origin)
                    {
                    case 0:
                        ox=0;
                        oy=0;
                        break;
                        
                    case 1:
                        ox=(combo->width);
                        oy=0;
                        break;
                        
                    case 2:
                        ox=0;
                        oy=(combo->height);
                        break;
                        
                    case 3:
                        ox=(combo->width);
                        oy=(combo->height);
                        break;
                    }
                    
                    for(int cy=0; cy-oy+cystart<11&&cy<=combo->height; cy++)
                    {
                        for(int cx=0; cx-ox+cxstart<16&&cx<=combo->width; cx++)
                        {
                            if((cx+cxstart-ox>=0)&&(cy+cystart-oy>=0))
                            {
                                int c=cstart+((cy-oy)*16)+cx-ox;
                                int p=(cy*(combo->width+1))+cx;
                                
                                if(combo->combos[p])
                                {
                                    Map.AbsoluteScr(drawmap, drawscr)->data[c]=combo->combos[p];
                                    Map.AbsoluteScr(drawmap, drawscr)->cset[c]=wrap(combo->csets[p]+alias_cset_mod, 0, zq_last_cset());
                                }
                            }
                        }
                    }
                }
                else
                {
                    int amap=0, ascr=0;
                    int lcheck = 1;
                    int laypos = 0;
                    int ox=0, oy=0;
                    
                    switch(alias_origin)
                    {
                    case 0:
                        ox=0;
                        oy=0;
                        break;
                        
                    case 1:
                        ox=(combo->width);
                        oy=0;
                        break;
                        
                    case 2:
                        ox=0;
                        oy=(combo->height);
                        break;
                        
                    case 3:
                        ox=(combo->width);
                        oy=(combo->height);
                        break;
                    }
                    
                    for(int cz=0; cz<7; cz++, lcheck<<=1)
                    {
                        if(!cz)
                        {
                            amap = Map.getCurrMap();
                            ascr = Map.getCurrScr();
                        }
                        else
                        {
                            if(cz==1) lcheck>>=1;
                            
                            if(combo->layermask&lcheck)
                            {
                                amap = Map.CurrScr()->layermap[cz-1]-1;
                                ascr = Map.CurrScr()->layerscreen[cz-1];
                                laypos++;
                            }
                        }
                        
                        for(int cy=0; cy-oy+cystart<11&&cy<=combo->height; cy++)
                        {
                            for(int cx=0; cx-ox+cxstart<16&&cx<=combo->width; cx++)
                            {
                                if((!cz)||/*(Map.CurrScr()->layermap[cz>0?cz-1:0])*/amap>=0)
                                {
                                    if((cz==0)||(combo->layermask&lcheck))
                                    {
                                        if((cx+cxstart-ox>=0)&&(cy+cystart-oy>=0))
                                        {
                                            int c=cstart+((cy-oy)*16)+cx-ox;
                                            int p=((cy*(combo->width+1))+cx)+((combo->width+1)*(combo->height+1)*laypos);
                                            
                                            if((combo->combos[p])&&(amap>=0))
                                            {
                                                Map.AbsoluteScr(amap, ascr)->data[c]=combo->combos[p];
                                                Map.AbsoluteScr(amap, ascr)->cset[c]=wrap(combo->csets[p]+alias_cset_mod, 0, zq_last_cset());
                                            }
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
        
        do_animations();
        refresh(rALL);
    }
}




void replace(int c)
{
    if(zq_view_many())
    {
        view_replace(c);
        return;
    }
    
    saved=false;
    Map.Ugo();
    int drawmap, drawscr;
    
    if(CurrentLayer==0)
    {
        drawmap=Map.getCurrMap();
        drawscr=Map.getCurrScr();
    }
    else
    {
        drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
        drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
        
        if(drawmap<0)
        {
            return;
        }
    }
    
    int targetcombo = Map.AbsoluteScr(drawmap, drawscr)->data[c];
    int targetcset  = Map.AbsoluteScr(drawmap, drawscr)->cset[c];
    
    if(key[KEY_LSHIFT] || key[KEY_RSHIFT])
    {
        for(int i=0; i<176; i++)
        {
            if((Map.AbsoluteScr(drawmap, drawscr)->cset[i])==targetcset)
            {
                Map.AbsoluteScr(drawmap, drawscr)->cset[i]=CSet;
            }
        }
    }
    else
    {
        for(int i=0; i<176; i++)
        {
            if(((Map.AbsoluteScr(drawmap, drawscr)->data[i])==targetcombo) &&
                    ((Map.AbsoluteScr(drawmap, drawscr)->cset[i])==targetcset))
            {
                Map.AbsoluteScr(drawmap, drawscr)->data[i]=Combo;
                Map.AbsoluteScr(drawmap, drawscr)->cset[i]=CSet;
            }
        }
    }
    
    refresh(rMAP);
}

void draw_block(int start,int w,int h)
{
    if(zq_view_many())
    {
        view_draw_block(start,w,h);
        return;
    }
    
    saved=false;
    Map.Ugo();
    int drawmap, drawscr;
    
    if(CurrentLayer==0)
    {
        drawmap=Map.getCurrMap();
        drawscr=Map.getCurrScr();
    }
    else
    {
        drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
        drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
        
        if(drawmap<0)
        {
            return;
        }
    }
    
    if(!(Map.AbsoluteScr(drawmap, drawscr)->valid&mVALID))
    {
        Map.CurrScr()->valid|=mVALID;
        Map.AbsoluteScr(drawmap, drawscr)->valid|=mVALID;
        Map.setcolor(Color);
    }
    
    for(int y=0; y<h && (y<<4)+start < 176; y++)
        for(int x=0; x<w && (start&15)+x < 16; x++)
        {
            Map.AbsoluteScr(drawmap, drawscr)->data[start+(y<<4)+x]=Combo+(y*4)+x;
            Map.AbsoluteScr(drawmap, drawscr)->cset[start+(y<<4)+x]=CSet;
            
        }
        
    refresh(rMAP+rSCRMAP);
}

void fill(mapscr* fillscr, int targetcombo, int targetcset, int sx, int sy, int dir, int diagonal, bool only_cset)
{
    if(!only_cset)
    {
        if((fillscr->data[((sy<<4)+sx)])!=targetcombo)
            return;
    }
    
    if((fillscr->cset[((sy<<4)+sx)])!=targetcset)
        return;
        
    if(!only_cset)
    {
        fillscr->data[((sy<<4)+sx)]=Combo;
    }
    
    fillscr->cset[((sy<<4)+sx)]=CSet;
    
    if((sy>0) && (dir!=down))                                 // && ((Map.CurrScr()->data[(((sy-1)<<4)+sx)]&0x7FF)==target))
        fill(fillscr, targetcombo, targetcset, sx, sy-1, up, diagonal, only_cset);
        
    if((sy<10) && (dir!=up))                                  // && ((Map.CurrScr()->data[(((sy+1)<<4)+sx)]&0x7FF)==target))
        fill(fillscr, targetcombo, targetcset, sx, sy+1, down, diagonal, only_cset);
        
    if((sx>0) && (dir!=right))                                // && ((Map.CurrScr()->data[((sy<<4)+sx-1)]&0x7FF)==target))
        fill(fillscr, targetcombo, targetcset, sx-1, sy, left, diagonal, only_cset);
        
    if((sx<15) && (dir!=left))                                // && ((Map.CurrScr()->data[((sy<<4)+sx+1)]&0x7FF)==target))
        fill(fillscr, targetcombo, targetcset, sx+1, sy, right, diagonal, only_cset);
        
    if(diagonal==1)
    {
        if((sy>0) && (sx>0) && (dir!=r_down))                   // && ((Map.CurrScr()->data[(((sy-1)<<4)+sx-1)]&0x7FF)==target))
            fill(fillscr, targetcombo, targetcset, sx-1, sy-1, l_up, diagonal, only_cset);
            
        if((sy<10) && (sx<15) && (dir!=l_up))                   // && ((Map.CurrScr()->data[(((sy+1)<<4)+sx+1)]&0x7FF)==target))
            fill(fillscr, targetcombo, targetcset, sx+1, sy+1, r_down, diagonal, only_cset);
            
        if((sx>0) && (sy<10) && (dir!=r_up))                    // && ((Map.CurrScr()->data[(((sy+1)<<4)+sx-1)]&0x7FF)==target))
            fill(fillscr, targetcombo, targetcset, sx-1, sy+1, l_down, diagonal, only_cset);
            
        if((sx<15) && (sy>0) && (dir!=l_down))                  // && ((Map.CurrScr()->data[(((sy-1)<<4)+sx+1)]&0x7FF)==target))
            fill(fillscr, targetcombo, targetcset, sx+1, sy-1, r_up, diagonal, only_cset);
    }
    
}


void fill2(mapscr* fillscr, int targetcombo, int targetcset, int sx, int sy, int dir, int diagonal, bool only_cset)
{
    if(!only_cset)
    {
        if((fillscr->data[((sy<<4)+sx)])==targetcombo)
            return;
    }
    
    if((fillscr->cset[((sy<<4)+sx)])==targetcset)
        return;
        
    if(!only_cset)
    {
        fillscr->data[((sy<<4)+sx)]=Combo;
    }
    
    fillscr->cset[((sy<<4)+sx)]=CSet;
    
    if((sy>0) && (dir!=down))                                 // && ((Map.CurrScr()->data[(((sy-1)<<4)+sx)]&0x7FF)!=target))
        fill2(fillscr, targetcombo, targetcset, sx, sy-1, up, diagonal, only_cset);
        
    if((sy<10) && (dir!=up))                                  // && ((Map.CurrScr()->data[(((sy+1)<<4)+sx)]&0x7FF)!=target))
        fill2(fillscr, targetcombo, targetcset, sx, sy+1, down, diagonal, only_cset);
        
    if((sx>0) && (dir!=right))                                // && ((Map.CurrScr()->data[((sy<<4)+sx-1)]&0x7FF)!=target))
        fill2(fillscr, targetcombo, targetcset, sx-1, sy, left, diagonal, only_cset);
        
    if((sx<15) && (dir!=left))                                // && ((Map.CurrScr()->data[((sy<<4)+sx+1)]&0x7FF)!=target))
        fill2(fillscr, targetcombo, targetcset, sx+1, sy, right, diagonal, only_cset);
        
    if(diagonal==1)
    {
        if((sy>0) && (sx>0) && (dir!=r_down))                   // && ((Map.CurrScr()->data[(((sy-1)<<4)+sx-1)]&0x7FF)!=target))
            fill2(fillscr, targetcombo, targetcset, sx-1, sy-1, l_up, diagonal, only_cset);
            
        if((sy<10) && (sx<15) && (dir!=l_up))                   // && ((Map.CurrScr()->data[(((sy+1)<<4)+sx+1)]&0x7FF)!=target))
            fill2(fillscr, targetcombo, targetcset, sx+1, sy+1, r_down, diagonal, only_cset);
            
        if((sx>0) && (sy<10) && (dir!=r_up))                    // && ((Map.CurrScr()->data[(((sy+1)<<4)+sx-1)]&0x7FF)!=target))
            fill2(fillscr, targetcombo, targetcset, sx-1, sy+1, l_down, diagonal, only_cset);
            
        if((sx<15) && (sy>0) && (dir!=l_down))                  // && ((Map.CurrScr()->data[(((sy-1)<<4)+sx+1)]&0x7FF)!=target))
            fill2(fillscr, targetcombo, targetcset, sx+1, sy-1, r_up, diagonal, only_cset);
    }
}


/**************************/
/*****     Mouse      *****/
/**************************/

// Where a square dragged to x,y goes. 2.53: by the mask. 2.55's and 3.0's interface: every 8 dots, freeform
// combos as well, and anywhere with Shift (not the stairs); 3.0 keeps it on the screen, and takes the
// nearest place when squares hang by their center (Etc > Options).
static void snap_square(int &x, int &y, int mask)
{
    const int gen=zq_ui_profile_gen();
    
    if(gen>=0x255)
    {
        if(mask==0xFF)
            mask=0xF8;
            
        if(mask==0xF8 && (key[KEY_LSHIFT] || key[KEY_RSHIFT]))
            mask=0xFF;
    }
    
    if(gen<0x300)
    {
        x&=mask;
        y&=mask;
        return;
    }
    
    const int r=0x100-mask, up=zq_opt.drag_from_center ? r/2 : 0;
    x=vbound((x+up)&~(r-1),0,256-r);
    y=vbound((y+up)&~(r-1),0,176-r);
}

void doxypos(byte &px2,byte &py2,int color,int mask)
{
    doxypos(px2,py2,color,mask,false,0,0,16,16);
}

void doxypos(byte &px2,byte &py2,int color,int mask, bool immediately, int cursoroffx, int cursoroffy, int iconw, int iconh)
{
    int tempcb=ComboBrush;
    ComboBrush=0;
    scare_mouse();
    set_mouse_sprite(mouse_bmp[MOUSE_BMP_POINT_BOX][0]);
    unscare_mouse();
    
    int oldpx=px2, oldpy=py2;
    double startx=view_left();
    double starty=view_top();
    int startxint=int(view_left());
    int startyint=int(view_top());
    showxypos_x=px2;
    showxypos_y=py2;
    showxypos_w=iconw;
    showxypos_h=iconh;
    showxypos_color=vc(color);
    showxypos_icon=!showxypos_dummy;
    bool canedit=false;
    bool done=false;
    
    if(zq_ui_profile_gen()>=0x300)      // (a freeform combo hangs at the pointer by its corner, or everything by its center)
    {
        cursoroffx=zq_opt.drag_from_center ? iconw/2 : 0;
        cursoroffy=zq_opt.drag_from_center ? iconh/2 : 0;
    }
    
    while(!done && (!(gui_mouse_b()&2) || immediately))
    {
        int x=gui_mouse_x();
        int y=gui_mouse_y();
        
        if(!gui_mouse_b() || immediately)
        {
            canedit=true;
        }
        
        if(canedit && gui_mouse_b()==1 && isinRect(x,y,startxint,startyint,int(startx+(256*view_scale())-1),int(starty+(176*view_scale())-1)))
        {
            scare_mouse();
            zq_set_mouse_range(startxint,startyint,int(startxint+(256*view_scale())-1),int(startyint+(176*view_scale())-1));
            
            while(gui_mouse_b()==1)
            {
                x=(zq_view_many() ? int((gui_mouse_x()-view_left())/view_scale()) : int((gui_mouse_x()-(showedges?int(16*mapscreensize):0))/mapscreensize))-cursoroffx;
                y=(zq_view_many() ? int((gui_mouse_y()-view_top())/view_scale()) : int((gui_mouse_y()-16-(showedges?int(16*mapscreensize):0))/mapscreensize))-cursoroffy;
                showxypos_cursor_icon=true;
                showxypos_cursor_x=x;
                showxypos_cursor_y=y;
                snap_square(showxypos_cursor_x,showxypos_cursor_y,mask);
                do_animations();
                refresh(rALL | rNOCURSOR);
                int xpos, ypos;
                
                if(is_large)
                {
                    xpos = 450;
                    ypos = 405;
                }
                else
                {
                    xpos = 700;
                    ypos = 500;
                }
                
                if(zq_opt_on())
                {
                    char was[32], now[64];
                    sprintf(was,"%d %d",oldpx,oldpy);
                    sprintf(now,"%d %d (%d %d)",x,y,showxypos_cursor_x,showxypos_cursor_y);
                    const char *const top=showxypos_dummy ? "DUMMY MEASURING" : was;
                    rectfill(screen,xpos-4,ypos-2,xpos+zc_max(text_length(font,top),text_length(font,now)),ypos+12+text_height(font),vc(0));
                    textprintf_ex(screen,font,xpos,ypos,vc(15),vc(0),"%s",top);
                    textprintf_ex(screen,font,xpos,ypos+10,vc(15),vc(0),"%s",now);
                    continue;
                }
                
                textprintf_ex(screen,font,xpos,ypos,vc(15),vc(0),"%d %d %d %d",startxint,startyint,int(startxint+(256*view_scale())-1),int(startyint+(176*view_scale())-1));
                textprintf_ex(screen,font,xpos,ypos+10,vc(15),vc(0),"%d %d %d %d %d %d",x,y,gui_mouse_x(),gui_mouse_y(),showxypos_cursor_x,showxypos_cursor_y);
            }
            
            if(gui_mouse_b()==0)
            {
                if(zq_opt_on())
                {
                    x=vbound(x,0,255);
                    y=vbound(y,0,175);
                }
                
                snap_square(x,y,mask);
                px2=byte(x);
                py2=byte(y);
            }
            
            zq_set_mouse_range(0,0,zq_screen_w-1,zq_screen_h-1);
            unscare_mouse();
            done=true;
        }
        
        if(keypressed())
        {
            switch(readkey()>>8)
            {
            case KEY_ESC:
            case KEY_ENTER:
                goto finished;
            }
        }
        
        do_animations();
        refresh(rALL | rNOCURSOR);
        //if(zqwin_scale > 1)
        {
            //stretch_blit(screen, hw_screen, 0, 0, screen->w, screen->h, 0, 0, hw_screen->w, hw_screen->h);
        }
        // else
        {
            //blit(screen, hw_screen, 0, 0, 0, 0, screen->w, screen->h);
        }
    }
    
finished:
    set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
    refresh(rMAP+rMENU);
    
    while(gui_mouse_b())
    {
        /* do nothing */
    }
    
    showxypos_x=-1000;
    showxypos_y=-1000;
    showxypos_color=-1000;
    showxypos_ffc=-1000;
    showxypos_icon=false;
    showxypos_cursor_x=-1000;
    showxypos_cursor_y=-1000;
    showxypos_cursor_icon=false;
    
    if((px2!=oldpx||py2!=oldpy) && !showxypos_dummy)
    {
        saved=false;
    }
    
    ComboBrush=tempcb;
}

// One of the squares of the panel (item, stairs, arrival, flags, returns, enemies) at x,y?
static bool on_square(int x, int y)
{
    if(is_large)
        return square_at(x,y)>=0;
    
    if(menutype!=m_coords && menutype!=m_coords2)
        return false;
        
    const int p=menutype==m_coords ? 0 : 7;
    
    for(int i=0; i<4; ++i)
        if(isinRect(x,y,panel[p].x+16+32*i,panel[p].y+6,panel[p].x+16+32*i+15,panel[p].y+6+15))
            return true;
            
    return false;
}

// A click on one of the Large screen's squares
static void press_square(int q)
{
    mapscr *const scr=Map.CurrScr();
    
    switch(q)
    {
    case -1:
        return;
        
    case sqITEM:
        onItem();
        
        if(Map.CurrScr()->hasitem)
            doxypos(Map.CurrScr()->itemx,Map.CurrScr()->itemy,11,0xF8);
            
        return;
        
    case sqSTAIRS:
        doxypos(scr->stairx,scr->stairy,14,0xF0);
        return;
        
    case sqARRIVAL:
        if(get_bit(quest_rules,qr_NOARRIVALPOINT))
            jwin_alert("Obsolete Square","The arrival square is obsolete if you use the recommended",
                       "quest rule, 'Use Warp Return Points Only' It is included",
                       "only for backwards-compatibility purposes.","O&K",NULL,'k',0,lfont);
                       
        doxypos(scr->warparrivalx,scr->warparrivaly,10,0xF8);
        return;
        
    case sqFLAGS:
        onFlags();
        return;
        
    case sqENEMIES:
        onEnemies();
        return;
    }
    
    doxypos(scr->warpreturnx[q-sqRETURN],scr->warpreturny[q-sqRETURN],9,0xF8);
}

// Shift+click on one of them in 2.55's and 3.0's interface: a square of no use, to measure with.
static bool measure_square(int x, int y)
{
    if(!zq_opt_on() || !(key[KEY_LSHIFT] || key[KEY_RSHIFT]) || !on_square(x,y))
        return false;
        
    byte at[2]={0,0};
    showxypos_dummy=true;
    doxypos(at[0],at[1],13,0xF8);
    showxypos_dummy=false;
    return true;
}

void doflags()
{
    if(zq_opt_on())
    {
        place_flags();
        return;
    }
    
    set_mouse_sprite(mouse_bmp[MOUSE_BMP_FLAG][0]);
    int of=Flags;
    Flags=cFLAGS;
    refresh(rMAP | rNOCURSOR);
    
    bool canedit=false;
    
    while(!(gui_mouse_b()&2))
    {
        if(canedit && gui_mouse_b()==1)
            view_click();
            
        int x=gui_mouse_x();
        int y=gui_mouse_y();
        double startx=view_left();
        double starty=view_top();
        int startxint=int(view_left());
        int startyint=int(view_top());
        int cx=int((x-startxint)/(16*view_scale()));
        int cy=int((y-startyint)/(16*view_scale()));
        int c=(cy*16)+cx;
        
        if(!gui_mouse_b())
            canedit=true;
            
        if(canedit && gui_mouse_b()==1 && isinRect(x,y,startxint,startyint,int(startx+(256*view_scale())-1),int(starty+(176*view_scale())-1)))
        {
            saved=false;
            
            if(CurrentLayer==0)
            {
                Map.CurrScr()->sflag[c]=Flag;
            }
            else
            {
                // Notify if they are using a flag that doesn't work on this layer.
                if((Flag >= mfTRAP_H && Flag <= mfNOBLOCKS) || (Flag == mfFAIRY) || (Flag == mfMAGICFAIRY)
                        || (Flag == mfALLFAIRY) || (Flag == mfRAFT) || (Flag == mfRAFT_BRANCH)
                        || (Flag == mfDIVE_ITEM) || (Flag == mfARMOS_SECRET) || (Flag == mfNOENEMY)
                        || (Flag == mfBLOCKHOLE) || (Flag == mfZELDA))
                {
                    char buf[38];
                    sprintf(buf, "You are currently working on layer %d.", CurrentLayer);
                    jwin_alert("Notice",buf,"This combo flag only functions when placed on layer 0.",NULL,"O&K",NULL,'k',0,lfont);
                }
                
                if(Map.CurrScr()->layermap[CurrentLayer-1]>0)
                    TheMaps[(Map.CurrScr()->layermap[CurrentLayer-1]-1)*MAPSCRS+(Map.CurrScr()->layerscreen[CurrentLayer-1])].sflag[c]=Flag;
                //      Map.CurrScr()->sflag[c]=Flag;
            }
            
            refresh(rMAP | rNOCURSOR);
        }
        
        if(mouse_z)
        {
            for(int i=0; i<abs(mouse_z); ++i)
            {
                if(mouse_z>0)
                {
                    onIncreaseFlag();
                }
                else
                {
                    onDecreaseFlag();
                }
            }
            
            position_mouse_z(0);
        }
        
        if(keypressed())
        {
            switch(readkey()>>8)
            {
            case KEY_ESC:
            case KEY_ENTER:
                goto finished;
                
            case KEY_ASTERISK:
            case KEY_CLOSEBRACE:
                onIncreaseFlag();
                break;
                
            case KEY_SLASH_PAD:
            case KEY_OPENBRACE:
                onDecreaseFlag();
                break;
                
            case KEY_UP:
                onUp();
                break;
                
            case KEY_DOWN:
                onDown();
                break;
                
            case KEY_LEFT:
                onLeft();
                break;
                
            case KEY_RIGHT:
                onRight();
                break;
                
            case KEY_PGUP:
                onPgUp();
                break;
                
            case KEY_PGDN:
                onPgDn();
                break;
                
            case KEY_COMMA:
                onDecMap();
                break;
                
            case KEY_STOP:
                onIncMap();
                break;
            }
            
            // The cursor could've been overwritten by the Combo Brush?
            set_mouse_sprite(mouse_bmp[MOUSE_BMP_FLAG][0]);
        }
        
        do_animations();
        refresh(rALL | rNOCURSOR);
        //if(zqwin_scale > 1)
        {
            //stretch_blit(screen, hw_screen, 0, 0, screen->w, screen->h, 0, 0, hw_screen->w, hw_screen->h);
        }
        // else
        {
            //blit(screen, hw_screen, 0, 0, 0, 0, screen->w, screen->h);
        }
    }
    
finished:
    Flags=of;
    set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
    refresh(rMAP+rMENU);
    
    while(gui_mouse_b())
    {
        /* do nothing */
    }
}

// Drag FFCs around
void moveffc(int i, int cx, int cy)
{
    int ffx = int(Map.CurrScr()->ffx[i]/10000.0);
    int ffy = int(Map.CurrScr()->ffy[i]/10000.0);
    showxypos_ffc = i;
    doxypos((byte&)ffx,(byte&)ffy,15,0xFF,true,cx-ffx,cy-ffy,((1+(Map.CurrScr()->ffwidth[i]>>6))*16),((1+(Map.CurrScr()->ffheight[i]>>6))*16));
    
    if((ffx != int(Map.CurrScr()->ffx[i]/10000.0)) || (ffy != int(Map.CurrScr()->ffy[i]/10000.0)))
    {
        Map.CurrScr()->ffx[i] = ffx*10000;
        Map.CurrScr()->ffy[i] = ffy*10000;
        saved = false;
    }
}

void set_brush_width(int width);
void set_brush_height(int height);

int set_brush_width_1()
{
    set_brush_width(1);
    return D_O_K;
}
int set_brush_width_2()
{
    set_brush_width(2);
    return D_O_K;
}
int set_brush_width_3()
{
    set_brush_width(3);
    return D_O_K;
}
int set_brush_width_4()
{
    set_brush_width(4);
    return D_O_K;
}
int set_brush_width_5()
{
    set_brush_width(5);
    return D_O_K;
}
int set_brush_width_6()
{
    set_brush_width(6);
    return D_O_K;
}
int set_brush_width_7()
{
    set_brush_width(7);
    return D_O_K;
}
int set_brush_width_8()
{
    set_brush_width(8);
    return D_O_K;
}
int set_brush_width_9()
{
    set_brush_width(9);
    return D_O_K;
}
int set_brush_width_10()
{
    set_brush_width(10);
    return D_O_K;
}
int set_brush_width_11()
{
    set_brush_width(11);
    return D_O_K;
}
int set_brush_width_12()
{
    set_brush_width(12);
    return D_O_K;
}
int set_brush_width_13()
{
    set_brush_width(13);
    return D_O_K;
}
int set_brush_width_14()
{
    set_brush_width(14);
    return D_O_K;
}
int set_brush_width_15()
{
    set_brush_width(15);
    return D_O_K;
}
int set_brush_width_16()
{
    set_brush_width(16);
    return D_O_K;
}

int set_brush_height_1()
{
    set_brush_height(1);
    return D_O_K;
}
int set_brush_height_2()
{
    set_brush_height(2);
    return D_O_K;
}
int set_brush_height_3()
{
    set_brush_height(3);
    return D_O_K;
}
int set_brush_height_4()
{
    set_brush_height(4);
    return D_O_K;
}
int set_brush_height_5()
{
    set_brush_height(5);
    return D_O_K;
}
int set_brush_height_6()
{
    set_brush_height(6);
    return D_O_K;
}
int set_brush_height_7()
{
    set_brush_height(7);
    return D_O_K;
}
int set_brush_height_8()
{
    set_brush_height(8);
    return D_O_K;
}
int set_brush_height_9()
{
    set_brush_height(9);
    return D_O_K;
}
int set_brush_height_10()
{
    set_brush_height(10);
    return D_O_K;
}
int set_brush_height_11()
{
    set_brush_height(11);
    return D_O_K;
}

MENU brush_width_menu[] =
{
    { (char *)"1",          set_brush_width_1,    NULL, 0, NULL },
    { (char *)"2",          set_brush_width_2,    NULL, 0, NULL },
    { (char *)"3",          set_brush_width_3,    NULL, 0, NULL },
    { (char *)"4",          set_brush_width_4,    NULL, 0, NULL },
    { (char *)"5",          set_brush_width_5,    NULL, 0, NULL },
    { (char *)"6",          set_brush_width_6,    NULL, 0, NULL },
    { (char *)"7",          set_brush_width_7,    NULL, 0, NULL },
    { (char *)"8",          set_brush_width_8,    NULL, 0, NULL },
    { (char *)"9",          set_brush_width_9,    NULL, 0, NULL },
    { (char *)"10",         set_brush_width_10,   NULL, 0, NULL },
    { (char *)"11",         set_brush_width_11,   NULL, 0, NULL },
    { (char *)"12",         set_brush_width_12,   NULL, 0, NULL },
    { (char *)"13",         set_brush_width_13,   NULL, 0, NULL },
    { (char *)"14",         set_brush_width_14,   NULL, 0, NULL },
    { (char *)"15",         set_brush_width_15,   NULL, 0, NULL },
    { (char *)"16",         set_brush_width_16,   NULL, 0, NULL },
    { NULL,                 NULL,                 NULL, 0, NULL }
};

MENU brush_height_menu[] =
{

    { (char *)"1",          set_brush_height_1,   NULL, 0, NULL },
    { (char *)"2",          set_brush_height_2,   NULL, 0, NULL },
    { (char *)"3",          set_brush_height_3,   NULL, 0, NULL },
    { (char *)"4",          set_brush_height_4,   NULL, 0, NULL },
    { (char *)"5",          set_brush_height_5,   NULL, 0, NULL },
    { (char *)"6",          set_brush_height_6,   NULL, 0, NULL },
    { (char *)"7",          set_brush_height_7,   NULL, 0, NULL },
    { (char *)"8",          set_brush_height_8,   NULL, 0, NULL },
    { (char *)"9",          set_brush_height_9,   NULL, 0, NULL },
    { (char *)"10",         set_brush_height_10,  NULL, 0, NULL },
    { (char *)"11",         set_brush_height_11,  NULL, 0, NULL },
    { NULL,                 NULL,                 NULL, 0, NULL }
};

int set_flood();
int set_fill_4();
int set_fill_8();
int set_fill2_4();
int set_fill2_8();

void flood()
{
    // int start=0, w=0, h=0;
    int drawmap, drawscr;
    
    if(CurrentLayer==0)
    {
        drawmap=Map.getCurrMap();
        drawscr=Map.getCurrScr();
    }
    else
    {
        drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
        drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
        
        if(drawmap<0)
        {
            return;
        }
    }
    
    saved=false;
    Map.Ugo();
    
    if(!(Map.AbsoluteScr(drawmap, drawscr)->valid&mVALID))
    {
        Map.CurrScr()->valid|=mVALID;
        Map.AbsoluteScr(drawmap, drawscr)->valid|=mVALID;
        Map.setcolor(Color);
    }
    
    /* for(int y=0; y<h && (y<<4)+start < 176; y++)
      for(int x=0; x<w && (start&15)+x < 16; x++)
      */
    if(!(key[KEY_LSHIFT]||key[KEY_RSHIFT]))
    {
        for(int i=0; i<176; i++)
        {
            Map.AbsoluteScr(drawmap, drawscr)->data[i]=Combo;
        }
    }
    
    for(int i=0; i<176; i++)
    {
        Map.AbsoluteScr(drawmap, drawscr)->cset[i]=CSet;
    }
    
    refresh(rMAP+rSCRMAP);
}

void fill_4()
{
    int drawmap, drawscr;
    
    if(CurrentLayer==0)
    {
        drawmap=Map.getCurrMap();
        drawscr=Map.getCurrScr();
    }
    else
    {
        drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
        drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
        
        if(drawmap<0)
        {
            return;
        }
    }
    
    int x=int(gui_mouse_x()-view_left());
    int y=int(gui_mouse_y()-view_top());
    int by= view_combo(y);
    int bx= view_combo(x);
    
    if(Map.AbsoluteScr(drawmap,drawscr)->cset[(by<<4)+bx]!=CSet ||
            (Map.AbsoluteScr(drawmap,drawscr)->data[(by<<4)+bx]!=Combo &&
             !(key[KEY_LSHIFT]||key[KEY_RSHIFT])))
    {
        saved=false;
        Map.Ugo();
        
        if(!(Map.AbsoluteScr(drawmap, drawscr)->valid&mVALID))
        {
            Map.CurrScr()->valid|=mVALID;
            Map.AbsoluteScr(drawmap, drawscr)->valid|=mVALID;
            Map.setcolor(Color);
        }
        
        fill(Map.AbsoluteScr(drawmap, drawscr),
             (Map.AbsoluteScr(drawmap, drawscr)->data[(by<<4)+bx]),
             (Map.AbsoluteScr(drawmap, drawscr)->cset[(by<<4)+bx]), bx, by, 255, 0, (key[KEY_LSHIFT]||key[KEY_RSHIFT]));
        refresh(rMAP+rSCRMAP);
    }
}

void fill_8()
{
    int drawmap, drawscr;
    
    if(CurrentLayer==0)
    {
        drawmap=Map.getCurrMap();
        drawscr=Map.getCurrScr();
    }
    else
    {
        drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
        drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
        
        if(drawmap<0)
        {
            return;
        }
    }
    
    int x=int(gui_mouse_x()-view_left());
    int y=int(gui_mouse_y()-view_top());
    int by= view_combo(y);
    int bx= view_combo(x);
    
    if(Map.AbsoluteScr(drawmap,drawscr)->cset[(by<<4)+bx]!=CSet ||
            (Map.AbsoluteScr(drawmap,drawscr)->data[(by<<4)+bx]!=Combo &&
             !(key[KEY_LSHIFT]||key[KEY_RSHIFT])))
    {
        saved=false;
        Map.Ugo();
        
        if(!(Map.AbsoluteScr(drawmap, drawscr)->valid&mVALID))
        {
            Map.CurrScr()->valid|=mVALID;
            Map.AbsoluteScr(drawmap, drawscr)->valid|=mVALID;
            Map.setcolor(Color);
        }
        
        fill(Map.AbsoluteScr(drawmap, drawscr),
             (Map.AbsoluteScr(drawmap, drawscr)->data[(by<<4)+bx]),
             (Map.AbsoluteScr(drawmap, drawscr)->cset[(by<<4)+bx]), bx, by, 255, 1, (key[KEY_LSHIFT]||key[KEY_RSHIFT]));
        refresh(rMAP+rSCRMAP);
    }
}

void fill2_4()
{
    int drawmap, drawscr;
    
    if(CurrentLayer==0)
    {
        drawmap=Map.getCurrMap();
        drawscr=Map.getCurrScr();
    }
    
    else
    {
        drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
        drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
        
        if(drawmap<0)
        {
            return;
        }
    }
    
    int x=int(gui_mouse_x()-view_left());
    int y=int(gui_mouse_y()-view_top());;
    int by= view_combo(y);
    int bx= view_combo(x);
    
    saved=false;
    Map.Ugo();
    
    if(!(Map.AbsoluteScr(drawmap, drawscr)->valid&mVALID))
    {
        Map.CurrScr()->valid|=mVALID;
        Map.AbsoluteScr(drawmap, drawscr)->valid|=mVALID;
        Map.setcolor(Color);
    }
    
    fill2(Map.AbsoluteScr(drawmap, drawscr), Combo, CSet, bx, by, 255, 0, (key[KEY_LSHIFT]||key[KEY_RSHIFT]));
    refresh(rMAP+rSCRMAP);
}

void fill2_8()
{
    int drawmap, drawscr;
    
    if(CurrentLayer==0)
    {
        drawmap=Map.getCurrMap();
        drawscr=Map.getCurrScr();
    }
    else
    {
        drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
        drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
        
        if(drawmap<0)
        {
            return;
        }
    }
    
    int x=int(gui_mouse_x()-view_left());
    int y=int(gui_mouse_y()-view_top());;
    int by= view_combo(y);
    int bx= view_combo(x);
    
    saved=false;
    Map.Ugo();
    
    if(!(Map.AbsoluteScr(drawmap, drawscr)->valid&mVALID))
    {
        Map.CurrScr()->valid|=mVALID;
        Map.AbsoluteScr(drawmap, drawscr)->valid|=mVALID;
        Map.setcolor(Color);
    }
    
    fill2(Map.AbsoluteScr(drawmap, drawscr), Combo, CSet, bx, by, 255, 1, (key[KEY_LSHIFT]||key[KEY_RSHIFT]));
    refresh(rMAP+rSCRMAP);
}

bool zq_cpool_fill(int mode, int index, int drawmap, int drawscr, int sx, int sy, int kind, bool diagonal,
                   bool only_cset, bool rclick, std::string &why);

// Ctrl+click in the Pool and Autocombo modes, as upstream's flood, fill_4, fill_8, fill2_4 and
// fill2_8 do in dm_cpool and dm_auto. Pool mode: Flood places the brush's combo (2.53's flood),
// the fills a random pick of the pool at every position they cover (Shift: only the csets).
// Autocombo mode: Flood and the fills run the autocombo's pattern at each position they cover
// (with the right button, erasing); Fill (4-way) on a Fence or Pancake Mountain instead flips
// what's connected to the position between facing in and out (either button); Fill2 places the
// brush's combo (2.53's fill2).
static void fill_cpool_mode(bool rclick)
{
    if(draw_mode==dm_cpool && fill_type==0)
    {
        flood();
        return;
    }
    
    if(draw_mode==dm_auto && fill_type>=3)
    {
        if(fill_type==3)
            fill2_4();
        else
            fill2_8();
            
        return;
    }
    
    int drawmap, drawscr;
    
    if(CurrentLayer==0)
    {
        drawmap=Map.getCurrMap();
        drawscr=Map.getCurrScr();
    }
    else
    {
        drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
        drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
        
        if(drawmap<0)
        {
            return;
        }
    }
    
    int x=int(gui_mouse_x()-view_left());
    int y=int(gui_mouse_y()-view_top());
    int by= view_combo(y);
    int bx= view_combo(x);
    
    if(bx<0 || by<0 || bx>15 || by>10)
        return;
        
    saved=false;
    Map.Ugo();
    
    if(!(Map.AbsoluteScr(drawmap, drawscr)->valid&mVALID))
    {
        Map.CurrScr()->valid|=mVALID;
        Map.AbsoluteScr(drawmap, drawscr)->valid|=mVALID;
        Map.setcolor(Color);
    }
    
    const int kind = fill_type==0 ? 0 : fill_type<=2 ? 1 : 2;     // flood, fill, fill2
    const bool diagonal = fill_type==2 || fill_type==4;
    const int type = draw_mode==dm_auto ? zq_autocombo_type(combo_auto_pos) : -1;
    std::string why;
    
    if((type==3 || type==4) && fill_type==1)        // Fence, Pancake Mountain: Fill (4-way) flips
    {
        zq_autocombo_command(combo_auto_pos, Map.getCurrScr(), (by<<4)+bx, 0, 0);
    }
    else
    {
        zq_cpool_fill(draw_mode==dm_auto ? 1 : 0, draw_mode==dm_auto ? combo_auto_pos : combo_pool_pos, drawmap, drawscr,
                      bx, by, kind, diagonal, draw_mode==dm_cpool && (key[KEY_LSHIFT]||key[KEY_RSHIFT]), rclick, why);
    }
    
    refresh(rMAP+rSCRMAP);
    
    if(!why.empty())
    {
        size_t nl=why.find('\n');
        jwin_alert("Autocombo",why.substr(0,nl).c_str(),nl==std::string::npos ? NULL : why.substr(nl+1).c_str(),NULL,"O&K",NULL,'k',0,lfont);
    }
}

// Shift+] / Shift+[ in the Autocombo mode with a Pancake or Complex Mountain (upstream's
// change_autocombo_height): the height it draws with, one higher or lower (1-9); a Pancake
// Mountain under the mouse changes to the new height.
bool zq_autocombo_height_change(int change)
{
    if(draw_mode!=dm_auto)
        return false;
        
    const int type=zq_autocombo_type(combo_auto_pos);
    
    if(type!=4 && type!=7)      // Pancake Mountain, Complex Mountain
        return false;
        
    int x=int(gui_mouse_x()-view_left());
    int y=int(gui_mouse_y()-view_top());
    int by= view_combo(y);
    int bx= view_combo(x);
    
    if(type==4 && x>=0 && y>=0 && bx<16 && by<11)
    {
        Map.Ugo();
        saved=false;
        zq_autocombo_command(combo_auto_pos, Map.getCurrScr(), (by<<4)+bx, 1, zq_autocombo_height+change);
    }
    
    zq_autocombo_height=vbound(zq_autocombo_height+change,1,9);
    refresh(rALL);
    return true;
}

bool zq_autocombo_height_key(int change)
{
    return (key[KEY_LSHIFT]||key[KEY_RSHIFT]) && zq_autocombo_height_change(change);
}

MENU fill_menu[] =
{
    { (char *)"Flood",                   set_flood,   NULL, 0, NULL },
    { (char *)"Fill (4-way)",            set_fill_4,  NULL, 0, NULL },
    { (char *)"Fill (8-way)",            set_fill_8,  NULL, 0, NULL },
    { (char *)"Fill2 (4-way)",           set_fill2_4, NULL, 0, NULL },
    { (char *)"Fill2 (8-way)",           set_fill2_8, NULL, 0, NULL },
    { NULL,                              NULL,        NULL, 0, NULL }
};

int set_flood()
{
    for(int x=0; x<5; x++)
    {
        fill_menu[x].flags=0;
    }
    
    fill_menu[0].flags=D_SELECTED;
    fill_type=0;
    return D_O_K;
}

int set_fill_4()
{
    for(int x=0; x<5; x++)
    {
        fill_menu[x].flags=0;
    }
    
    fill_menu[1].flags=D_SELECTED;
    fill_type=1;
    return D_O_K;
}

int set_fill_8()
{
    for(int x=0; x<5; x++)
    {
        fill_menu[x].flags=0;
    }
    
    fill_menu[2].flags=D_SELECTED;
    fill_type=2;
    return D_O_K;
}

int set_fill2_4()
{
    for(int x=0; x<5; x++)
    {
        fill_menu[x].flags=0;
    }
    
    fill_menu[3].flags=D_SELECTED;
    fill_type=3;
    return D_O_K;
}

int set_fill2_8()
{
    for(int x=0; x<5; x++)
    {
        fill_menu[x].flags=0;
    }
    
    fill_menu[4].flags=D_SELECTED;
    fill_type=4;
    return D_O_K;
}

int draw_block_1_2()
{
    draw_block(mousecomboposition,1,2);
    return D_O_K;
}

int draw_block_2_1()
{
    draw_block(mousecomboposition,2,1);
    return D_O_K;
}

int draw_block_2_2()
{
    draw_block(mousecomboposition,2,2);
    return D_O_K;
}

int draw_block_2_3()
{
    draw_block(mousecomboposition,2,3);
    return D_O_K;
}

int draw_block_3_2()
{
    draw_block(mousecomboposition,3,2);
    return D_O_K;
}

int draw_block_4_2()
{
    draw_block(mousecomboposition,4,2);
    return D_O_K;
}

int draw_block_4_4()
{
    draw_block(mousecomboposition,4,4);
    return D_O_K;
}

static MENU draw_block_menu[] =
{
    { (char *)"1x2",                     draw_block_1_2,  NULL,    0, NULL },
    { (char *)"2x1",                     draw_block_2_1,  NULL,    0, NULL },
    { (char *)"2x2",                     draw_block_2_2,  NULL,    0, NULL },
    { (char *)"2x3",                     draw_block_2_3,  NULL,    0, NULL },
    { (char *)"3x2",                     draw_block_3_2,  NULL,    0, NULL },
    { (char *)"4x2",                     draw_block_4_2,  NULL,    0, NULL },
    { (char *)"4x4",                     draw_block_4_4,  NULL,    0, NULL },
    { NULL,                              NULL,            NULL,    0, NULL }
};

static MENU draw_rc_menu[] =
{
    { (char *)"Select Combo",            NULL,  NULL,              0, NULL },
    { (char *)"Scroll to Combo",         NULL,  NULL,              0, NULL },
    { (char *)"Edit Combo",              NULL,  NULL,              0, NULL },
    { (char *)"",                        NULL,  NULL,              0, NULL },
    { (char *)"Replace All",             NULL,  NULL,              0, NULL },
    { (char *)"Draw Block",		       NULL,  draw_block_menu,	0, NULL },
    { (char *)"Set Brush Width\t ",      NULL,  brush_width_menu,  0, NULL },
    { (char *)"Set Brush Height\t ",     NULL,  brush_height_menu, 0, NULL },
    { (char *)"Set Fill Type\t ",        NULL,  fill_menu,         0, NULL },
    { (char *)"",                        NULL,  NULL,              0, NULL },
    { (char *)"Follow Tile Warp",        NULL,  NULL,              0, NULL },
    { (char *)"Edit Tile Warp",          NULL,  NULL,              0, NULL },
    { (char *)"",                        NULL,  NULL,              0, NULL },
    { (char *)"Place + Edit FFC 1",      NULL,  NULL,              0, NULL },
    { (char *)"Paste FFC as FFC 1",      NULL,  NULL,              0, NULL },
    { NULL,                              NULL,  NULL,              0, NULL }
};

#include "port/zqeditor/zq_draw_menu.h"          // the menu of 2.55's and 3.0's interfaces in its place

static MENU draw_ffc_rc_menu[] =
{
    { (char *)"Copy FFC",            NULL,  NULL,              0, NULL },
    { (char *)"Paste FFC data",           NULL,  NULL,              0, NULL },
    { (char *)"Edit FFC",            NULL,  NULL,              0, NULL },
    { (char *)"Clear FFC",           NULL,  NULL,              0, NULL },
    { NULL,                          NULL,  NULL,              0, NULL }
};

static MENU combosel_rc_menu[] =
{
    { (char *)"Edit Combo",         NULL,  NULL, 0, NULL },
    { (char *)"Open Combo Page",    NULL,  NULL, 0, NULL },
    { (char *)"Open Tile Page",     NULL,  NULL, 0, NULL },
    { (char *)"Combo Locations",    NULL,  NULL, 0, NULL },
    { (char *)"",                   NULL,  NULL, 0, NULL },
    { (char *)"Scroll to Page...",      NULL,  NULL, 0, NULL },
    { NULL,                         NULL,  NULL, 0, NULL }
};

static MENU fav_rc_menu[] =
{
    { (char *)"Scroll to Combo  ",       NULL,  NULL, 0, NULL },
    { (char *)"Edit Combo  ",         NULL,  NULL, 0, NULL },
    { (char *)"Remove Combo  ",          NULL,  NULL, 0, NULL },
    { NULL,                              NULL,  NULL, 0, NULL }
};

void set_brush_width(int width)
{
    for(int x=0; x<16; x++)
    {
        brush_width_menu[x].flags=0;
    }
    
    BrushWidth=width;
    brush_width_menu[width-1].flags=D_SELECTED;
    refresh(rALL);
}

void set_brush_height(int height)
{
    for(int x=0; x<11; x++)
    {
        brush_height_menu[x].flags=0;
    }
    
    BrushHeight=height;
    brush_height_menu[height-1].flags=D_SELECTED;
    refresh(rALL);
}

void restore_mouse()
{
    ComboBrushPause=1;
    scare_mouse();
    set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
    unscare_mouse();
}

int comboa_cnt=0;
int layer_cnt=0;

DIALOG clist_dlg[] =
{
    // (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,     60-12,   40,   200+24,  148,  vc(14),  vc(1),  0,       D_EXIT,          0,             0,       NULL, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_abclist_proc,       72-12-4,   60+4,   176+24+8,  92+3,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       D_EXIT,     0,             0,       NULL, NULL, NULL },
    { jwin_button_proc,     90,   163,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     170,  163,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};


command_struct bic[cmdMAX];
int bic_cnt=-1;

void build_bic_list()
{
    int start=bic_cnt=0;
    
    for(int i=start; i<cmdMAX; i++)
    {
        if(commands[i].name[strlen(commands[i].name)-1]!=' ')
        {
            bic[bic_cnt].s = (char *)commands[i].name;
            bic[bic_cnt].i = i;
            ++bic_cnt;
        }
    }
    
    for(int i=start; i<bic_cnt; i++)
    {
        for(int j=i+1; j<bic_cnt; j++)
        {
            if(stricmp(bic[i].s,bic[j].s)>0 && strcmp(bic[j].s,""))
            {
                zc_swap(bic[i],bic[j]);
            }
        }
    }
}

const char *commandlist(int index, int *list_size)
{
    if(index<0)
    {
        *list_size = bic_cnt;
        return NULL;
    }
    
    return bic[index].s;
}

int select_command(const char *prompt,int cmd)
{
    if(bic_cnt==-1)
        build_bic_list();
        
    int index=0;
    
    for(int j=0; j<bic_cnt; j++)
    {
        if(bic[j].i == cmd)
        {
            index=j;
        }
    }
    
    clist_dlg[0].dp=(void *)prompt;
    clist_dlg[0].dp2=lfont;
    clist_dlg[2].d1=index;
    static ListData command_list(commandlist, &font);
    clist_dlg[2].dp=(void *) &command_list;
    
    if(is_large)
        large_dialog(clist_dlg);
        
    int ret=zc_popup_dialog(clist_dlg,2);
    
    if(ret==0||ret==4)
    {
        position_mouse_z(0);
        return -1;
    }
    
    index = clist_dlg[2].d1;
    position_mouse_z(0);
    return bic[index].i;
}


int onCommand(int cmd)
{
    restore_mouse();
    build_bic_list();
    int ret=select_command("Select Command",cmd);
    refresh(rALL);
    
    if(ret>=0)
    {
        saved=false;
    }
    else if(ret == -1)
    {
        return cmd;
    }
    
    return ret;
}

// "Place + Edit" and "Paste" of a freeform combo at a place on the map, as 2.55 and 3.0 do them: every 8
// dots, and nothing placed when the dialog is left with Cancel. In 3.0 a new one can take the layer
// drawn on and be solid where its combo is (Etc > Options, "Smart FFC Placement").
bool ffcombo_done=false;     // (onEditFFCombo ended with OK)

static void place_ffc(int slot, int x, int y, bool paste)
{
    mapscr before(*Map.CurrScr());
    Map.RoomForFFC(slot);
    mapscr *const m=Map.CurrScr();
    m->ffx[slot]=x*10000;
    m->ffy[slot]=y*10000;
    
    if(paste)
    {
        Map.PasteOneFFC(slot);
        return;
    }
    
    const bool smart=zq_ui_profile_gen()>=0x300 && zq_opt.smart_ffcs && zqx_is_30();
    m->ffdata[slot]=Combo;
    m->ffcset[slot]=CSet;
    
    if(smart)
        m->ffflags[slot]=m->ffflags[slot]|0x8000;       // (3.0's ffc_cmb_solid)
        
    ffcombo_done=false;
    onEditFFCombo(slot);
    
    if(!ffcombo_done)
        *Map.CurrScr()=before;
    else if(smart)
        zq255_screen_ffc_layer(Map.getCurrMap()*MAPSCRS+Map.getCurrScr(),slot,CurrentLayer);
}

static char paste_ffc_menu_text[21];
static char paste_ffc_menu_text2[21];
static char follow_warp_menu_text[21];
static char follow_warp_menu_text2[21];
void zq_draw_with_combo(int combo, int cset);

// The combo and CSet to draw with, the combo in view in the current list (zq_screen_triggers.cpp).
void zq_draw_with_combo(int combo, int cset)
{
    Combo = combo;
    CSet = cset;
    autobrush_single();
    First[current_combolist]=vbound((Combo/combolist[0].w*combolist[0].w)-(combolist[0].w*combolist[0].h/2),0,MAXCOMBOS-(combolist[0].w*combolist[0].h));
}

#include "port/zqeditor/zq_favorites_panel.h"    // the favorites of 2.55's and 3.0's interfaces and quests

void open_object_pages(int kind, bool here)
{
    int &pos=kind==PAGES_ALIASES ? combo_apos : kind==PAGES_POOLS ? combo_pool_pos : combo_auto_pos;
    const int picked=zq_object_pages(kind,here ? pos : -1);
    
    if(picked>=0)
    {
        pos=picked;
        
        if(draw_mode==(kind==PAGES_ALIASES ? dm_alias : kind==PAGES_POOLS ? dm_cpool : dm_auto))
            fav_scroll_to();
    }
    
    zq_autocombo_height=zq_autocombo_default_height(combo_auto_pos);
    refresh(rALL);
}

// Edits the alias, pool or autocombo picked in the combo list.
static void edit_list_object()
{
    if(draw_mode==dm_cpool)
        onComboPools();
    else if(draw_mode==dm_auto)
    {
        onAutocombos();
        zq_autocombo_height=zq_autocombo_default_height(combo_auto_pos);
    }
    else
    {
        comboa_cnt=combo_apos;
        onEditComboAlias();
    }
}

// The right click menu of the list of aliases, pools or autocombos: 3.0's; 2.53's interface edits at once.
static void list_object_menu(int x, int y)
{
    if(!zq_opt_on())
    {
        edit_list_object();
        return;
    }
    
    static char edit[24], page[32];
    const char *const type=draw_mode==dm_cpool ? "Pool" : draw_mode==dm_auto ? "Autocombo" : "Alias";
    sprintf(edit,"Edit %s",type);
    sprintf(page,"Open %s Page",type);
    MENU menu[6];
    memset(menu,0,sizeof(menu));
    menu[4]=linked_scrolling_entry();
    menu[0].text=edit;
    menu[1].text=page;
    menu[2].text=(char *)"";
    menu[3].text=(char *)"Scroll to Page...";
    
    switch(popup_menu(menu,x,y))
    {
    case 0:
        edit_list_object();
        break;
        
    case 1:
        open_object_pages(draw_mode==dm_cpool ? PAGES_POOLS : draw_mode==dm_auto ? PAGES_AUTOS : PAGES_ALIASES,true);
        break;
        
    case 3:
    {
        const int per_page=260;                 // (the pages' and 3.0's)
        const int page=getnumber("Scroll to Page",0);
        
        if(!cancelgetnum)
            alias_listpos()[current_comboalist]=vbound(page,0,alias_list_max()/per_page-1)*per_page;
            
        break;
    }
    
    case 4:
        toggle_linked_scrolling();
        break;
    }
}

void domouse()
{
    static bool mouse_down = false;
    static int scrolldelay = 0;
    int x=gui_mouse_x();
    int y=gui_mouse_y();
    const int at=view_screen_at_mouse();        // (3.0's view of several screens: the one under the mouse)
    double startx=view_left(at);
    double starty=view_top(at);
    int startxint=int(startx);
    int startyint=int(starty);
    int cx=int((x-startxint)/(16*view_scale()));
    int cy=int((y-startyint)/(16*view_scale()));
    int c=(cy*16)+cx;
    mousecomboposition=c;
    
    int redraw=0;
    
    update_combobrush();
    //  put_combo(brushbmp,0,0,Combo,CSet,0,0);
    
    if(!isinRect(x,y,tooltip_trigger.x,tooltip_trigger.y,tooltip_trigger.x+tooltip_trigger.w-1,tooltip_trigger.y+tooltip_trigger.h-1))
    {
        clear_tooltip();
    }
    
    if(minimap_mouse(x,y))
        return;
        
    // For some reason, this causes an invisible cursor in a windowed ZQuest...
    /*if(!isinRect(x,y,startxint,startyint,int(startx+(256*view_scale())-1),int(starty+(176*view_scale())-1)))
    {
      restore_mouse();
    }*/
    
    ++scrolldelay;
    
    if(MouseScroll &&
            (
                ((x>=combolist[0].x) && (x<combolist[0].x+(zq_combo_cell*combolist[0].w)))||
                ((x>=combolist[1].x) && (x<combolist[1].x+(zq_combo_cell*combolist[1].w)))||
                ((x>=combolist[2].x) && (x<combolist[2].x+(zq_combo_cell*combolist[2].w)))||
                (zq_combo_columns>3 && (x>=combolist[3].x) && (x<combolist[3].x+(zq_combo_cell*combolist[3].w)))
            ) && (key[KEY_LSHIFT] || key[KEY_RSHIFT] || (scrolldelay&3)==0))
    {
    
        int test_list=0;
        
        const int lists=zc_max(zq_combo_columns,3);
        
        for(test_list=0; test_list<lists; ++test_list)
        {
            if((x>=combolist[test_list].x) && (x<combolist[test_list].x+(zq_combo_cell*combolist[test_list].w)))
            {
                break;
            }
        }
        
        if(test_list<lists)
        {
            if(y>=combolist[test_list].y-mouse_scroll_h && y<=combolist[test_list].y && First[test_list])
            {
                if((key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])&&(key[KEY_ALT] || key[KEY_ALTGR]))
                {
                    First[test_list]=0;
                }
                else if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
                {
                    First[test_list]-=zc_min(First[test_list],256);
                }
                else if(key[KEY_ALT] || key[KEY_ALTGR])
                {
                    First[test_list]-=zc_min(First[test_list],(combolist[test_list].w*combolist[test_list].h));
                }
                else
                {
                    First[test_list]-=zc_min(First[test_list],combolist[test_list].w);
                }
                
                redraw|=rCOMBOS;
            }
            
            if(y>=combolist[test_list].y+(combolist[test_list].h*zq_combo_cell)-1 && y<combolist[test_list].y+(combolist[test_list].h*zq_combo_cell)+mouse_scroll_h-1 && First[test_list]<(MAXCOMBOS-(combolist[test_list].w*combolist[test_list].h)))
            {
                int offset = combolist[test_list].w*combolist[test_list].h;
                
                if((key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])&&(key[KEY_ALT] || key[KEY_ALTGR]))
                {
                    First[test_list]=MAXCOMBOS-offset;
                }
                else if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
                {
                    First[test_list] = zc_min(MAXCOMBOS-offset, First[test_list]+256);
                }
                else if(key[KEY_ALT] || key[KEY_ALTGR])
                {
                    First[test_list] = zc_min(MAXCOMBOS-offset, First[test_list]+ offset);
                }
                else
                {
                    First[test_list] = zc_min(MAXCOMBOS - offset, First[test_list] + combolist[test_list].w);
                }
                
                redraw|=rCOMBOS;
            }
        }
    }
    
//-------------
//tooltip stuff
//-------------
    if(isinRect(x,y,startxint,startyint,int(startx+(256*view_scale())-1),int(starty+(176*view_scale())-1)))
    {
        bool did_ffc_tip=false;
        
        for(int i=Map.Scr(at)->ffc_count()-1; i>=0; i--)
            if(Map.Scr(at)->ffdata[i]!=0 && (CurrentLayer<2 || (Map.Scr(at)->ffflags[i]&ffOVERLAY)))
            {
                int ffx = int(Map.Scr(at)->ffx[i]/10000.0);
                int ffy = int(Map.Scr(at)->ffy[i]/10000.0);
                int cx2 = (x-startxint)/view_scale();
                int cy2 = (y-startyint)/view_scale();
                
                if(cx2 >= ffx && cx2 < ffx+((1+(Map.Scr(at)->ffwidth[i]>>6))*16) && cy2 >= ffy && cy2 < ffy+((1+(Map.Scr(at)->ffheight[i]>>6))*16))
                {
                    // FFC tooltip
                    if(tooltip_current_ffc != i)
                    {
                        clear_tooltip();
                    }
                    
                    tooltip_current_ffc = i;
                    
                    if(zq_opt_on())     // 3.0's: the freeform combo's instead of the square's
                    {
                        std::string tip=zq_tip_ffc(*Map.Scr(at),i);
                        update_tooltip(x, y, startxint+int(ffx*view_scale()), startyint+int(ffy*view_scale()),
                                       int((1+(Map.Scr(at)->ffwidth[i]>>6))*16*view_scale()),
                                       int((1+(Map.Scr(at)->ffheight[i]>>6))*16*view_scale()), &tip[0]);
                        did_ffc_tip=true;
                        break;
                    }
                    
                    char msg[700];
                    sprintf(msg,"FFC: %d Combo: %d\nCSet: %d Type: %s\nScript: %.400s",
                            i+1, Map.Scr(at)->ffdata[i],Map.Scr(at)->ffcset[i],
                            zq_combo_type_name(Map.Scr(at)->ffdata[i]),
                            Map.Scr(at)->ffscript[i]<=0 ? "(None)" : ffcmap[Map.Scr(at)->ffscript[i]-1].second.c_str());
                    update_tooltip(x, y, startxint, startyint, int(256*view_scale()),int(176*view_scale()), msg);
                    break;
                }
            }
            
        if(zq_opt_on() && !did_ffc_tip && tooltip_current_ffc>=0)    // off the freeform combo, maybe on the same square
        {
            clear_tooltip();
            tooltip_current_ffc=-1;
        }
        
        int drawmap;
        int drawscr;
        
        if(CurrentLayer==0)
        {
            drawmap=Map.getCurrMap();
            drawscr=at;
        }
        else
        {
            drawmap=Map.Scr(at)->layermap[CurrentLayer-1]-1;
            drawscr=Map.Scr(at)->layerscreen[CurrentLayer-1];
            
            if(drawmap<0)
            {
                drawmap=Map.getCurrMap();
                drawscr=at;
            }
        }
        
        if(tooltip_current_combo != c && !did_ffc_tip)
        {
            clear_tooltip();
        }
        
        tooltip_current_combo = c;
        
        if(zq_opt_on())                 // 3.0's: none on a layer without a screen, all of it that layer's
        {
            const mapscr *shown=CurrentLayer==0 || Map.Scr(at)->layermap[CurrentLayer-1]>0 ? Map.AbsoluteScr(drawmap, drawscr) : NULL;
            std::string tip;
            
            if(!did_ffc_tip && shown && c>=0 && c<176)
                tip=zq_tip_square(*shown,c);
                
            if(!tip.empty())
                update_tooltip(x, y, startxint+int((c%16)*16*view_scale()), startyint+int((c/16)*16*view_scale()),
                               int(16*view_scale()), int(16*view_scale()), &tip[0]);
        }
        else
        {
            char msg[400];
            sprintf(msg,"Pos: %d Combo: %d\nCSet: %d Flags: %d, %d\nCombo type: %s",
                    c, Map.AbsoluteScr(drawmap, drawscr)->data[c],
                    Map.AbsoluteScr(drawmap, drawscr)->cset[c], zq_flag_number(Map.Scr(at)->sflag[c]),
                    zq_flag_number(combobuf[Map.Scr(at)->data[c]].flag),
                    zq_combo_type_name(Map.AbsoluteScr(drawmap, drawscr)->data[c]));
            update_tooltip(x, y, startxint, startyint, int(256*view_scale()),int(176*view_scale()), msg);
        }
    }
    
    if(is_large && favorites_newer_panel())
        favorites_tooltip(x,y);
        
    if(is_large)
    {
        const int q=square_at(x,y);
        SquarePlace p;
        
        if(q>=0 && square_place(q,p))
        {
            char msg[160];
            
            if(q>=sqRETURN && q<sqENEMIES)
                sprintf(msg,"Warp Return Square %c\nLink's destination after warping to this screen.",(char)('A'+q-sqRETURN));
            else
                sprintf(msg,
                        q==sqITEM ? "Item Location" :
                        q==sqSTAIRS ? "Stairs Secret\nTriggered when a Trigger Push Block is pushed." :
                        q==sqARRIVAL ? "Arrival Square\nLink's location when he begins/resumes the game." :
                        q==sqFLAGS ? "Combo Flags" : "Enemies that appear on this screen.");
                        
            update_tooltip(x,y,p.x,p.y,p.w,p.h,msg);
        }
        
        const int cmd=command_at(x,y);
        std::string about;
        
        if(cmd>=0 && zq_favorite_tip(cmd,about))
        {
            const CommandPlaces c=command_places();
            update_tooltip(x,y,c.x+cmd%c.columns*c.w,c.y+cmd/c.columns*c.h,c.w,c.h,&about[0]);
        }
    }
    
    if(!alias_list_mode())
    {
        // 2.55 and 3.0: the colors of the combo that is drawn with
        if(is_large && zq_opt_on() && Combo<MAXCOMBOS && combo_preview.w>0
           && isinRect(x,y,combo_preview.x,combo_preview.y,combo_preview.x+combo_preview.w-1,combo_preview.y+combo_preview.h-1))
        {
            std::string tip="Combo Colors:\n"+zq_combo_color_names(Combo,CSet);
            update_tooltip(x,y,combo_preview.x,combo_preview.y,combo_preview.w,combo_preview.h,&tip[0]);
        }
        
        for(int j=0; j<4; ++j)
        {
            if(combo_list_shown(j))
            {
                if(isinRect(x,y,combolist[j].x,combolist[j].y,combolist[j].x+(combolist[j].w*zq_combo_cell)-1,combolist[j].y+(combolist[j].h*zq_combo_cell)-1))
                {
                    int cc=((x-combolist[j].x)/zq_combo_cell);
                    int cr=((y-combolist[j].y)/zq_combo_cell);
                    int c2=(cr*combolist[j].w)+cc+First[j];
                    std::string tip;
                    
                    if(zq_flags_listed())
                        tip=zq_tip_combo(c2);
                    else
                    {
                        char msg[160];
                        
                        if(combobuf[c2].flag != 0)
                            sprintf(msg, "Combo %d: %s\nInherent flag:%s", c2, zq_combo_type_name(c2), zq_flag_name(combobuf[c2].flag));
                        else
                            sprintf(msg, "Combo %d: %s", c2, zq_combo_type_name(c2));
                            
                        tip=msg;
                    }
                    
                    if(c2<MAXCOMBOS && !tip.empty())
                        update_tooltip(x,y,combolist[j].x+(cc*zq_combo_cell),combolist[j].y+(cr*zq_combo_cell),zq_combo_cell,zq_combo_cell, &tip[0]);
                }
            }
        }
    }
    else
    {
        for(int j=0; j<4; ++j)
        {
            if(combo_list_shown(j))
            {
                if(isinRect(x,y,comboaliaslist[j].x,comboaliaslist[j].y,comboaliaslist[j].x+(comboaliaslist[j].w*zq_combo_cell)-1,comboaliaslist[j].y+(comboaliaslist[j].h*zq_combo_cell)-1))
                {
                    int cc=((x-comboaliaslist[j].x)/zq_combo_cell);
                    int cr=((y-comboaliaslist[j].y)/zq_combo_cell);
                    int c2=(cr*comboaliaslist[j].w)+cc+alias_listpos()[j];
                    char msg[80];
                    
                    if(draw_mode==dm_alias)
                        sprintf(msg, "Combo alias %d", c2);
                    else
                    {
                        // "Combo pool 3: 4 combos" / "Autocombo 2: Fence"
                        char l2[80], l3[80];
                        zq_cpool_describe(draw_mode==dm_auto ? 3 : 2, c2, msg, l2, l3, 80);
                    }

                    update_tooltip(x,y,comboaliaslist[j].x+(cc*zq_combo_cell),comboaliaslist[j].y+(cr*zq_combo_cell),zq_combo_cell,zq_combo_cell, msg);
                }
            }
        }
    }
    
    // Mouse clicking stuff
    if(gui_mouse_b()==0)
    {
        mouse_down = false;
        canfill=true;
    }
    else if(gui_mouse_b()&1)
    {
        view_click();
        
        //on the map screen
        if(isinRect(x,y,startxint,startyint,int(startx+(256*view_scale())-1),int(starty+(176*view_scale())-1)))
        {
            int cx2 = (x-startxint)/view_scale();
            int cy2 = (y-startyint)/view_scale();
            
            // Move items
            if(Map.CurrScr()->hasitem)
            {
                int ix = Map.CurrScr()->itemx;
                int iy = Map.CurrScr()->itemy;
                
                if(cx2 >= ix && cx2 < ix+16 && cy2 >= iy && cy2 < iy+16)
                    doxypos(Map.CurrScr()->itemx,Map.CurrScr()->itemy,11,0xF8,true,0,0,16,16);
            }
            
            // Move FFCs
            for(int i=Map.CurrScr()->ffc_count()-1; i>=0; i--)
                if(Map.CurrScr()->ffdata[i]!=0 && (CurrentLayer<2 || (Map.CurrScr()->ffflags[i]&ffOVERLAY)))
                {
                    int ffx = int(Map.CurrScr()->ffx[i]/10000.0);
                    int ffy = int(Map.CurrScr()->ffy[i]/10000.0);
                    
                    if(cx2 >= ffx && cx2 < ffx+((1+(Map.CurrScr()->ffwidth[i]>>6))*16) && cy2 >= ffy && cy2 < ffy+((1+(Map.CurrScr()->ffheight[i]>>6))*16))
                    {
                        moveffc(i,cx2,cy2);
                        break;
                    }
                }
            
            if(key[KEY_ALT]||key[KEY_ALTGR])
            {
                int drawmap, drawscr;
                if(CurrentLayer==0)
                {
                    drawmap=Map.getCurrMap();
                    drawscr=Map.getCurrScr();
                }
                else
                {
                    drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
                    drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
                }
                if(drawmap<0)
                    return;
                
                Combo=Map.AbsoluteScr(drawmap, drawscr)->data[c];
                autobrush_single();
                if(key[KEY_LSHIFT]||key[KEY_RSHIFT])
                    CSet=Map.AbsoluteScr(drawmap, drawscr)->cset[c];
                if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
                    First[current_combolist]=vbound(
                      (Map.AbsoluteScr(drawmap, drawscr)->data[c]/combolist[0].w*combolist[0].w)-(combolist[0].w*combolist[0].h/2),
                      0,
                      MAXCOMBOS-(combolist[0].w*combolist[0].h));
            }
            else if((key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL]) && (draw_mode==dm_cpool || draw_mode==dm_auto))
            {
                // the fills with a pool or an autocombo (Fence and Pancake Mountain: flip
                // what's connected between facing in and out)
                if(canfill && zq_view_many())
                {
                    view_fill(fill_type==0 ? 0 : fill_type<=2 ? 1 : 2, fill_type==2 || fill_type==4, false);
                    canfill=false;
                }
                
                if(canfill)
                {
                    fill_cpool_mode(false);
                    canfill=false;
                }
            }
            else if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
            {
                if(canfill && zq_view_many())
                {
                    view_fill(fill_type==0 ? 0 : fill_type<=2 ? 1 : 2, fill_type==2 || fill_type==4, false);
                    canfill=false;
                }
                
                if(canfill)
                {
                    switch(fill_type)
                    {
                    case 0:
                        flood();
                        break;
                        
                    case 1:
                        fill_4();
                        break;
                        
                    case 2:
                        fill_8();
                        break;
                        
                    case 3:
                        fill2_4();
                        break;
                        
                    case 4:
                        fill2_8();
                        break;
                    }
                    
                    canfill=false;
                }
            }
            else
            {
                draw(key[KEY_LSHIFT] || key[KEY_RSHIFT]);
                autobrush_drawn();
            }
        }
        
        //on the map tabs
        if(is_large)
        {
            for(int btn=0; btn<(showedges?9:8); ++btn)
            {
                char tbuf[10];
		int maxmapid = 0;
		
                sprintf(tbuf, "%d:%02X", map_page[btn].map+1, map_page[btn].screen);
                
                if(isinRect(x,y,mapscreen_x+(btn*16*2*mapscreensize),mapscreen_y+((showedges?13:11)*16*mapscreensize),mapscreen_x+(btn*16*2*mapscreensize)+map_page_bar[btn].w,mapscreen_y+((showedges?13:11)*16*mapscreensize)+map_page_bar[btn].h))
                {
                    if(do_text_button(map_page_bar[btn].x,map_page_bar[btn].y,map_page_bar[btn].w,map_page_bar[btn].h,tbuf,vc(1),vc(14),true))
                    {
                        map_page[current_mappage].map=Map.getCurrMap();
                        map_page[current_mappage].screen=Map.getCurrScr();
                        current_mappage=btn;
                        Map.setCurrMap(map_page[current_mappage].map);
                        Map.setCurrScr(map_page[current_mappage].screen);
                    }
                }
            }
        }
        
        //on the drawing mode button
        if(is_large)
        {
            if(isinRect(x,y,combolist_window.x-64,0,combolist_window.x-1,15))
            {
                if(do_text_button(combolist_window.x-64,0,64,16,dm_names[draw_mode],vc(1),vc(14),true))
                    onDrawingMode();
            }
            
            if(!mouse_down && (click_layout_buttons(x,y) || click_square_button(x,y) || click_command_button(x,y)))
            {
                mouse_down=true;
                return;
            }
        }
        
        //on the minimap
        if(isinRect(x,y,minimap.x+3,minimap.y+12,minimap.x+minimap.w-5,minimap.y+minimap.h-4))
        {
            select_scr();
        }
        
        if(measure_square(x,y))
            ;
        else if(is_large)
        {
            press_square(square_at(x,y));
        }
        else
        {
            if(menutype==m_coords)
            {
                if(isinRect(x,y,panel[0].x+16,panel[0].y+6,panel[0].x+16+15,panel[0].y+6+15))
                {
                    onItem();
                    
                    if(Map.CurrScr()->hasitem)
                        doxypos(Map.CurrScr()->itemx,Map.CurrScr()->itemy,11,0xF8);
                }
                
                if(isinRect(x,y,panel[0].x+48,panel[0].y+6,panel[0].x+48+15,panel[0].y+6+15))
                {
                    doxypos(Map.CurrScr()->stairx,Map.CurrScr()->stairy,14,0xF0);
                }
                
                if(isinRect(x,y,panel[0].x+80,panel[0].y+6,panel[0].x+80+15,panel[0].y+6+15))
                {
                    if(get_bit(quest_rules,qr_NOARRIVALPOINT))
                        jwin_alert("Obsolete Square","The arrival square is obsolete if you use the",
                                   "'Use Warp Return Points Only' quest rule. It is included",
                                   "only for backwards-compatibility purposes.","O&K",NULL,'k',0,lfont);
                                   
                    doxypos(Map.CurrScr()->warparrivalx,Map.CurrScr()->warparrivaly,10,0xF8);
                }
                
                if(isinRect(x,y,panel[0].x+112,panel[0].y+6,panel[0].x+112+15,panel[0].y+6+15))
                {
                    onFlags();
                }
            }
            
            if(menutype==m_coords2)
            {
                if(isinRect(x,y,panel[7].x+16,panel[7].y+6,panel[7].x+16+15,panel[7].y+6+15))
                {
                    doxypos(Map.CurrScr()->warpreturnx[0],Map.CurrScr()->warpreturny[0],9,0xF8);
                }
                
                if(isinRect(x,y,panel[7].x+48,panel[7].y+6,panel[7].x+48+15,panel[7].y+6+15))
                {
                    doxypos(Map.CurrScr()->warpreturnx[1],Map.CurrScr()->warpreturny[1],9,0xF8);
                }
                
                if(isinRect(x,y,panel[7].x+80,panel[7].y+6,panel[7].x+80+15,panel[7].y+6+15))
                {
                    doxypos(Map.CurrScr()->warpreturnx[2],Map.CurrScr()->warpreturny[2],9,0xF8);
                }
                
                if(isinRect(x,y,panel[7].x+112,panel[7].y+6,panel[7].x+112+15,panel[7].y+6+15))
                {
                    doxypos(Map.CurrScr()->warpreturnx[3],Map.CurrScr()->warpreturny[3],9,0xF8);
                }
            }
            else if(menutype==m_layers)
            {
                if(isinRect(x, y, panel[6].x+9,panel[6].y+20,panel[6].x+9+8,panel[6].y+20+8))
                {
                    do_checkbox(menu1,panel[6].x+9,panel[6].y+20,vc(1),vc(14), LayerMaskInt[0]);
                }
                
                if(isinRect(x, y, panel[6].x+34,panel[6].y+20,panel[6].x+34+8,panel[6].y+20+8))
                {
                    do_checkbox(menu1,panel[6].x+34,panel[6].y+20,vc(1),vc(14), LayerMaskInt[1]);
                }
                
                if(isinRect(x, y, panel[6].x+59,panel[6].y+20,panel[6].x+59+8,panel[6].y+20+8))
                {
                    do_checkbox(menu1,panel[6].x+59,panel[6].y+20,vc(1),vc(14), LayerMaskInt[2]);
                }
                
                if(isinRect(x, y, panel[6].x+84,panel[6].y+20,panel[6].x+84+8,panel[6].y+20+8))
                {
                    do_checkbox(menu1,panel[6].x+84,panel[6].y+20,vc(1),vc(14), LayerMaskInt[3]);
                }
                
                if(isinRect(x, y, panel[6].x+109,panel[6].y+20,panel[6].x+109+8,panel[6].y+20+8))
                {
                    do_checkbox(menu1,panel[6].x+109,panel[6].y+20,vc(1),vc(14), LayerMaskInt[4]);
                }
                
                if(isinRect(x, y, panel[6].x+134,panel[6].y+20,panel[6].x+134+8,panel[6].y+20+8))
                {
                    do_checkbox(menu1,panel[6].x+134,panel[6].y+20,vc(1),vc(14), LayerMaskInt[5]);
                }
                
                if(isinRect(x, y, panel[6].x+159,panel[6].y+20,panel[6].x+159+8,panel[6].y+20+8))
                {
                    do_checkbox(menu1,panel[6].x+159,panel[6].y+20,vc(1),vc(14), LayerMaskInt[6]);
                }
                
                if(isinRect(x, y, panel[6].x+9,panel[6].y+30, panel[6].x+9+(6*25)+8,panel[6].y+30+8))
                {
                    do_layerradio(menu1,panel[6].x+9,panel[6].y+30,vc(1),vc(14), CurrentLayer);
                }
                
                redraw|=rMENU;
            }
        }
        
        if(!alias_list_mode())
        {
            for(int temp_counter=0; temp_counter<zc_max(zq_combo_columns,3); ++temp_counter)
            {
                int temp_x1=combolistscrollers[temp_counter].x;
                int temp_y1=combolistscrollers[temp_counter].y;
                int temp_x2=combolistscrollers[temp_counter].x+combolistscrollers[temp_counter].w-1;
                int temp_y2=combolistscrollers[temp_counter].y+combolistscrollers[temp_counter].h-2;
                
                int temp_x3=combolistscrollers[temp_counter].x;
                int temp_y3=combolistscrollers[temp_counter].y+combolistscrollers[temp_counter].h-1;
                int temp_x4=combolistscrollers[temp_counter].x+combolistscrollers[temp_counter].w-1;
                int temp_y4=combolistscrollers[temp_counter].y+combolistscrollers[temp_counter].h*2-3;
                
                if(is_large)
                {
                    temp_x1=combolistscrollers[temp_counter].x;
                    temp_y1=combolistscrollers[temp_counter].y;
                    temp_x2=combolistscrollers[temp_counter].x+combolistscrollers[temp_counter].w-1;
                    temp_y2=combolistscrollers[temp_counter].y+combolistscrollers[temp_counter].h-1;
                    
                    temp_x3=combolistscrollers[temp_counter].x+combolistscrollers[temp_counter].w;
                    temp_y3=combolistscrollers[temp_counter].y;
                    temp_x4=combolistscrollers[temp_counter].x+combolistscrollers[temp_counter].w*2-1;
                    temp_y4=combolistscrollers[temp_counter].y+combolistscrollers[temp_counter].h-1;
                }
                
                if(isinRect(x,y,temp_x1,temp_y1,temp_x2,temp_y2) && First[temp_counter]>0 && !mouse_down)
                {
                    if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
                    {
                        First[temp_counter]-=zc_min(First[temp_counter],256);
                    }
                    else
                    {
                        First[temp_counter]-=zc_min(First[temp_counter],(combolist[0].w*combolist[0].h));
                    }
                    
                    redraw|=rCOMBOS;
                }
                else if(isinRect(x,y,temp_x3,temp_y3,temp_x4,temp_y4) && First[temp_counter]<(MAXCOMBOS-(combolist[0].w*combolist[0].h)) && !mouse_down)
                {
                    if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
                    {
                        First[temp_counter]+=zc_min((MAXCOMBOS-256)-First[temp_counter],256);
                    }
                    else
                    {
                        First[temp_counter]+=zc_min((MAXCOMBOS-(combolist[0].w*combolist[0].h))-First[temp_counter],(combolist[0].w*combolist[0].h));
                    }
                    
                    redraw|=rCOMBOS;
                }
            }
            
            if((isinRect(x,y,panel[0].x+panel[0].w-28,panel[0].y+32,panel[0].x+panel[0].w-28+24,panel[0].y+32+5) && menutype==m_block && !mouse_down) ||
                    (isinRect(x,y,panel[6].x+panel[6].w-28,panel[6].y+36,panel[6].x+panel[6].w-28+24,panel[6].y+36+5) && menutype==m_layers && !mouse_down))
            {
		if ( !is_large )
		{
			CSet=wrap(CSet+1,0,zq_last_cset());
			refresh(rCOMBOS+rMENU+rCOMBO);
		}
            }
            
            if(isinRect(x,y,panel[0].x+panel[0].w-32,panel[0].y+39,panel[0].x+panel[0].w-32+28,panel[0].y+39+5) && menutype==m_block && !mouse_down)
            {
		if ( !is_large )
		{
			bool validlayer=false;
			
			while(!validlayer)
			{
			    CurrentLayer=wrap(CurrentLayer+1,0,6);
			    
			    if((CurrentLayer==0)||(Map.CurrScr()->layermap[CurrentLayer-1]))
			    {
				validlayer=true;
			    }
			}
			
			refresh(rMENU);
		}
            }
            
            for(int j=0; j<4; ++j)
            {
                if(combo_list_shown(j))
                {
                    if(isinRect(x,y,combolist[j].x,combolist[j].y,combolist[j].x+(combolist[j].w*zq_combo_cell)-1,combolist[j].y+(combolist[j].h*zq_combo_cell)-1))
                    {
                        select_combo(j);
                    }
                }
            }
        }
        else
        {
            for(int j=0; j<4; ++j)
            {
                if(combo_list_shown(j))
                {
                    if(isinRect(x,y,comboaliaslist[j].x,comboaliaslist[j].y,comboaliaslist[j].x+(comboaliaslist[j].w*zq_combo_cell)-1,comboaliaslist[j].y+(comboaliaslist[j].h*zq_combo_cell)-1))
                    {
                        select_comboa(j);
                    }
                }
            }
        }
        
        //on the favorites list
        if(is_large && favorites_newer_panel())
            favorites_click(x,y,false);
        else if(isinRect(x,y,favorites_list.x,favorites_list.y,favorites_list.x+(favorites_list.w*16)-1,favorites_list.y+(favorites_list.h*16)-1))
        {
            int row=vbound(((y-favorites_list.y)>>4),0,favorites_list.h-1);
            int col=vbound(((x-favorites_list.x)>>4),0,favorites_list.w-1);
            int f=(row*favorites_list.w)+col;
            
            if(key[KEY_LSHIFT] || key[KEY_RSHIFT] ||
               (draw_mode==dm_alias?favorite_comboaliases:favorite_combos)[f]==-1)
            {
                int tempcb=ComboBrush;
                ComboBrush=0;
                
                while(gui_mouse_b())
                {
                    x=gui_mouse_x();
                    y=gui_mouse_y();
                    
                    if(draw_mode != dm_alias)
                    {
                        if(favorite_combos[f]!=Combo)
                        {
                            favorite_combos[f]=Combo;
                            saved=false;
                        }
                    }
                    else
                    {
                        if(favorite_comboaliases[f]!=combo_apos)
                        {
                            favorite_comboaliases[f]=combo_apos;
                            saved=false;
                        }
                    }
                    
                    do_animations();
                    refresh(rALL | rFAVORITES);
                    //if(zqwin_scale > 1)
                    {
                        //stretch_blit(screen, hw_screen, 0, 0, screen->w, screen->h, 0, 0, hw_screen->w, hw_screen->h);
                    }
                    //else
                    {
                        //blit(screen, hw_screen, 0, 0, 0, 0, screen->w, screen->h);
                    }
                }
                
                ComboBrush=tempcb;
            }
            else if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
            {
                int tempcb=ComboBrush;
                ComboBrush=0;
                
                while(gui_mouse_b())
                {
                    x=gui_mouse_x();
                    y=gui_mouse_y();
                    
                    if(draw_mode != dm_alias)
                    {
                        if(favorite_combos[f]!=-1)
                        {
                            favorite_combos[f]=-1;
                            saved=false;
                        }
                    }
                    else
                    {
                        if(favorite_comboaliases[f]!=-1)
                        {
                            favorite_comboaliases[f]=-1;
                            saved=false;
                        }
                    }
                    
                    do_animations();
                    refresh(rALL | rFAVORITES);
                    //if(zqwin_scale > 1)
                    {
                        //stretch_blit(screen, hw_screen, 0, 0, screen->w, screen->h, 0, 0, hw_screen->w, hw_screen->h);
                    }
                    //else
                    {
                        //blit(screen, hw_screen, 0, 0, 0, 0, screen->w, screen->h);
                    }
                }
                
                ComboBrush=tempcb;
            }
            else
            {
                select_favorite();
            }
        }
        
        //on the commands buttons
        if(is_large /*&& rALL&rCOMMANDS*/) //do we really need to check that?
        {
            const CommandPlaces cp=command_places();
            
            for(int cmd=0; cmd<cp.columns*cp.rows && cmd<MAXFAVORITECOMMANDS; ++cmd)
            {
                int check_x=cmd%cp.columns*cp.w+cp.x;
                int check_y=cmd/cp.columns*cp.h+cp.y;
                bool shift=(key[KEY_LSHIFT] || key[KEY_RSHIFT]);
                bool ctrl=(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL]);
                
                bool alt=zq_hotkeys_on()&&(key[KEY_ALT] || key[KEY_ALTGR]);
                int fav_flags=0;
                const char *fav_name=favorite_look(cmd,&fav_flags);
                
                if(isinRect(x,y,check_x,check_y,check_x+cp.w,check_y+cp.h)&&(!(fav_flags&D_DISABLED)||shift||ctrl||alt))
                {
                    FONT *tfont=font;
                    font=pfont;
                    
                    if(do_text_button_reset(check_x,check_y,cp.w, cp.h, fav_name,vc(1),vc(14),true))
                    {
                        if(favorite_is_hotkey(cmd,shift||ctrl||alt))
                        {
                            font=tfont;
                            zq_favorite_click(cmd,alt?zqfavINFO:ctrl?zqfavCLEAR:shift?zqfavCHOOSE:zqfavRUN);
                            refresh(rALL);
                        }
                        else if(ctrl)
                        {
                            favorite_commands[cmd]=0;
                        }
                        else if(shift || favorite_commands[cmd]==0)
                        {
                            favorite_commands[cmd]=onCommand(favorite_commands[cmd]);
                        }
                        else
                        {
                            font=tfont;
                            int (*pfun)();
                            pfun=commands[favorite_commands[cmd]].command;
                            pfun();
                        }
                    }
                    
                    font=tfont;
                }
            }
        }
        
        // On the layer panel
        if(is_large)
        {
            for(int i=0; i<=6; ++i)
            {
                int rx = (i * (layerpanel_buttonwidth+23)) + layer_panel.x+6;
                int ry = layer_panel_button_y();
                
                if((i==0 || Map.CurrScr()->layermap[i-1]) && isinRect(x,y,rx,ry,rx+layerpanel_buttonwidth-1,ry+layerpanel_buttonheight-1))
                {
                    char tbuf[15];
                    
                    if(i!=0 && Map.CurrScr()->layermap[i-1])
                    {
                        sprintf(tbuf, "%s%d (%d:%02X)",
                                (i==2 && Map.CurrScr()->flags7&fLAYER2BG) || (i==3 && Map.CurrScr()->flags7&fLAYER3BG) ? "-":"",
                                i, Map.CurrScr()->layermap[i-1], Map.CurrScr()->layerscreen[i-1]);
                    }
                    else
                    {
                        sprintf(tbuf, "%d", i);
                    }
                    
                    if(do_text_button(rx, ry, layerpanel_buttonwidth, layerpanel_buttonheight, tbuf,vc(1),vc(14),true))
                    {
                        CurrentLayer = i;
                    }
                }
                
                if(isinRect(x,y,rx+layerpanel_buttonwidth+4,ry+2,rx+layerpanel_buttonwidth+12,ry+10))
                    do_checkbox(menu1,rx+layerpanel_buttonwidth+4,ry+2,vc(1),vc(14), LayerMaskInt[i]);
            }
        }
        
        mouse_down = true;
    }
    else if(gui_mouse_b()&2)
    {
        ViewVisit visit;        // (its menu is for the screen under the mouse)
        
        if(reset_map_tab(x,y))
            return;
            
        if(is_large && zq_opt_on() && isinRect(x,y,combolist_window.x-64,0,combolist_window.x-1,15))
        {
            fix_drawing_mode_menu();
            popup_menu(drawing_mode_menu,x,y);
            refresh(rALL);
            return;
        }
            
        if(draw_mode==dm_auto && isinRect(x,y,startxint,startyint, int(startx+(256*view_scale())-1), int(starty+(176*view_scale())-1)))
        {
            // the Autocombo mode erases with the right button (Ctrl: the fill tool erases)
            if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
            {
                if(canfill && zq_view_many())
                {
                    view_fill(fill_type==0 ? 0 : fill_type<=2 ? 1 : 2, fill_type==2 || fill_type==4, true);
                    canfill=false;
                }
                
                if(canfill)
                {
                    fill_cpool_mode(true);
                    canfill=false;
                }
            }
            else
            {
                draw(false);
                autobrush_drawn();
            }
        }
        else if(isinRect(x,y,startxint,startyint, int(startx+(256*view_scale())-1), int(starty+(176*view_scale())-1)))
        {
            ComboBrushPause=1;
            refresh(rMAP);
            restore_mouse();
            ComboBrushPause=0;
            
            bool clickedffc = false;
            const int ffcslots = zq_ffc_slots();
            int earliestfreeffc = ffcslots;
            
            // FFC right-click menu
            // This loop also serves to find the free ffc with the smallest slot number.
            for(int i=ffcslots-1; i>=0; i--)
            {
                if(Map.CurrScr()->ffdata[i]==0 && i < earliestfreeffc)
                    earliestfreeffc = i;
                    
                if(clickedffc || !(Map.CurrScr()->valid&mVALID))
                    continue;
                    
                if(Map.CurrScr()->ffdata[i]!=0 && (CurrentLayer<2 || (Map.CurrScr()->ffflags[i]&ffOVERLAY)))
                {
                    int ffx = int(Map.CurrScr()->ffx[i]/10000.0);
                    int ffy = int(Map.CurrScr()->ffy[i]/10000.0);
                    int cx2 = (x-startxint)/view_scale();
                    int cy2 = (y-startyint)/view_scale();
                    
                    if(cx2 >= ffx && cx2 < ffx+((1+(Map.CurrScr()->ffwidth[i]>>6))*16) && cy2 >= ffy && cy2 < ffy+((1+(Map.CurrScr()->ffheight[i]>>6))*16))
                    {
                        draw_ffc_rc_menu[1].flags = (Map.getCopyFFC()>-1) ? 0 : D_DISABLED;
                        
                        int m = popup_menu(draw_ffc_rc_menu,x,y);
                        
                        switch(m)
                        {
                        case 0:
                            Map.CopyFFC(i);
                            break;
                            
                        case 1: // Paste Copied FFC
                        {
                            if(jwin_alert("Confirm Paste","Really replace the FFC with","the data of the copied FFC?",NULL,"&Yes","&No",'y','n',lfont)==1)
                            {
                                Map.PasteOneFFC(i);
                                saved=false;
                            }
                        }
                        break;
                        
                        case 2:
                            onEditFFCombo(i);
                            break;
                            
                        case 3:
                            if(jwin_alert("Confirm Clear","Really clear this Freeform Combo?",NULL,NULL,"&Yes","&No",'y','n',lfont)==1)
                            {
                                Map.CurrScr()->ffdata[i] = Map.CurrScr()->ffcset[i] = Map.CurrScr()->ffx[i] = Map.CurrScr()->ffy[i] = Map.CurrScr()->ffxdelta[i] =
                                                               Map.CurrScr()->ffydelta[i] = Map.CurrScr()->ffxdelta2[i] = Map.CurrScr()->ffydelta2[i] = Map.CurrScr()->ffflags[i] = Map.CurrScr()->ffscript[i] =
                                                                       Map.CurrScr()->fflink[i] = Map.CurrScr()->ffdelay[i] = 0;
                                Map.CurrScr()->ffwidth[i] = Map.CurrScr()->ffheight[i] = 15;
                                
                                for(int j=0; j<8; j++)
                                    Map.CurrScr()->initd[i][j] = 0;
                                    
                                for(int j=0; j<2; j++)
                                    Map.CurrScr()->inita[i][j] = 10000;
                                    
                                // (a 2.55/3.0 screen stores an empty FFC as a slot not in use)
                                if(i<MAXFFCS && zq255_quest_is_newer())
                                    Map.CurrScr()->numff &= ~(1<<i);
                                    
                                saved = false;
                            }
                            
                            break;
                        }
                        
                        clickedffc = true;
                        break;
                    }
                }
                
            }
            
            // Combo right-click menu
            if(!clickedffc)
            {
                // FFC-specific options
                if(earliestfreeffc < ffcslots)
                {
                    sprintf(paste_ffc_menu_text, "Place + Edit FFC %d",earliestfreeffc+1);
                    sprintf(paste_ffc_menu_text2,"Paste FFC as FFC %d",earliestfreeffc+1);
                    draw_rc_menu[13].text = paste_ffc_menu_text;
                    draw_rc_menu[13].flags = 0;
                    
                    if(Map.getCopyFFC()>-1)
                    {
                        draw_rc_menu[14].text = paste_ffc_menu_text2;
                        draw_rc_menu[14].flags = 0;
                    }
                    else draw_rc_menu[14].flags = D_DISABLED;
                }
                else
                {
                    draw_rc_menu[13].text = (char*)"Place + Edit FFC";
                    draw_rc_menu[14].text = (char*)"Paste FFC";
                    draw_rc_menu[14].flags = draw_rc_menu[13].flags = D_DISABLED;
                }
                
                int warpindex = Map.warpindex(Map.AbsoluteScr(Map.getCurrMap(), Map.getCurrScr())->data[c]);
                
                if(warpindex > -1)
                {
                    sprintf(follow_warp_menu_text, "Follow Tile Warp %c",warpindex==4 ? 'R' : 'A'+warpindex);
                    sprintf(follow_warp_menu_text2,"Edit Tile Warp %c",warpindex==4 ? 'R' : 'A'+warpindex);
                    draw_rc_menu[10].text = follow_warp_menu_text;
                    draw_rc_menu[11].text = follow_warp_menu_text2;
                    draw_rc_menu[10].flags = draw_rc_menu[11].flags = 0;
                }
                else
                {
                    draw_rc_menu[10].text = (char*)"Follow Tile Warp";
                    draw_rc_menu[11].text = (char*)"Edit Tile Warp";
                    draw_rc_menu[11].flags = draw_rc_menu[10].flags = D_DISABLED;
                }
                
                int m;
                
                if(zq_opt_on())
                {
                    const bool has_combo=CurrentLayer==0 || Map.CurrScr()->layermap[CurrentLayer-1]>0;
                    m = newer_draw_menu(x,y,has_combo,warpindex,earliestfreeffc<ffcslots ? earliestfreeffc : -1);
                }
                else
                    m = popup_menu(draw_rc_menu,x,y);
                
                switch(m)
                {
                case drawmCOMBOPAGE:
                case drawmTILEPAGE:
                {
                    const mapscr *from=CurrentLayer==0 ? Map.CurrScr() :
                                       Map.AbsoluteScr(Map.CurrScr()->layermap[CurrentLayer-1]-1,Map.CurrScr()->layerscreen[CurrentLayer-1]);
                    int cid=from->data[c];
                    
                    if(m==drawmCOMBOPAGE)
                        combo_screen(cid>>8,cid);
                    else
                    {
                        int t=combobuf[cid].tile, f=0, cs=from->cset[c];
                        select_tile(t,f,0,cs,true);
                    }
                    
                    refresh(rALL);
                }
                break;
                
                case drawmWARPBACK:
                    warp_back();
                    refresh(rALL);
                    break;
                    
                case 0:
                case 1:
                {
                    int drawmap, drawscr;
                    
                    if(CurrentLayer==0)
                    {
                        drawmap=Map.getCurrMap();
                        drawscr=Map.getCurrScr();
                    }
                    else
                    {
                        drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
                        drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
                        
                        if(drawmap<0)
                        {
                            return;
                        }
                    }
                    
                    if(m==0)
                    {
                        Combo=Map.AbsoluteScr(drawmap, drawscr)->data[c];
                        autobrush_single();
                    }
                    
                    if(m==1||(key[KEY_LSHIFT]||key[KEY_RSHIFT]))
                    {
                        First[current_combolist]=vbound((Map.AbsoluteScr(drawmap, drawscr)->data[c]/combolist[0].w*combolist[0].w)-(combolist[0].w*combolist[0].h/2),0,MAXCOMBOS-(combolist[0].w*combolist[0].h));
                    }
                }
                break;
                
                case 2:
                {
                    int drawmap, drawscr;
                    
                    if(CurrentLayer==0)
                    {
                    
                        drawmap=Map.getCurrMap();
                        drawscr=Map.getCurrScr();
                    }
                    else
                    {
                        drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
                        drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
                        
                        if(drawmap<0)
                        {
                            return;
                        }
                    }
                    
                    edit_combo(Map.AbsoluteScr(drawmap, drawscr)->data[c],true,Map.AbsoluteScr(drawmap, drawscr)->cset[c]);
                }
                break;
                
                case 4:
                    replace(c);
                    break;
                    
                case 10: // Follow Tile Warp
                {
                    if(warpindex>=4)
                    {
                        jwin_alert("Random Tile Warp","This is a random tile warp combo, so it chooses","randomly between the screen's four Tile Warps.",NULL,"O&K",NULL,'k',0,lfont);
                        warpindex=rand()&3;
                    }
                    
                    int tm = Map.getCurrMap();
                    int ts = Map.getCurrScr();
                    int wt = Map.CurrScr()->tilewarptype[warpindex];
                    
                    if(wt==wtCAVE || wt==wtNOWARP)
                    {
                        char buf[56];
                        sprintf(buf,"This screen's Tile Warp %c is set to %s,",'A'+warpindex,warptype_string[wt]);
                        jwin_alert(warptype_string[wt],buf,"so it doesn't lead to another screen.",NULL,"O&K",NULL,'k',0,lfont);
                        break;
                        break;
                    }
                    
                    Map.dowarp(0,warpindex);
                    
                    if(ts!=Map.getCurrScr() || tm!=Map.getCurrMap())
                    {
                        FlashWarpSquare = (TheMaps[tm*MAPSCRS+ts].warpreturnc>>(warpindex*2))&3;
                        FlashWarpClk = 32;
                    }
                    
                    break;
                }
                
                case 11: // Edit Tile Warp
                {
                    if(warpindex>=4)
                    {
                        jwin_alert("Random Tile Warp","This is a random tile warp combo, so it chooses","randomly between the screen's four Tile Warps.",NULL,"O&K",NULL,'k',0,lfont);
                        warpindex=0;
                    }
                    
                    if(warpindex > -1 && warpindex < 4)
                        onTileWarpIndex(warpindex);
                        
                    break;
                }
                
                case 13:
                {
                    if(zq_opt_on())
                    {
                        place_ffc(earliestfreeffc,int((x-startxint)/view_scale())&~7,int((y-startyint)/view_scale())&~7,false);
                        break;
                    }
                    
                    Map.RoomForFFC(earliestfreeffc);
                    Map.CurrScr()->ffx[earliestfreeffc] = (zq_view_many() ? int((x-startxint)/view_scale())&(~0x000F) : ((x-startxint)&(~0x000F))/mapscreensize)*10000;
                    Map.CurrScr()->ffy[earliestfreeffc] = (zq_view_many() ? int((y-startyint)/view_scale())&(~0x000F) : ((y-startyint)&(~0x000F))/mapscreensize)*10000;
                    Map.CurrScr()->ffdata[earliestfreeffc] = Combo;
                    Map.CurrScr()->ffcset[earliestfreeffc] = CSet;
                    onEditFFCombo(earliestfreeffc);
                }
                break;
                
                case 14:
                {
                    if(zq_opt_on())
                    {
                        place_ffc(earliestfreeffc,int((x-startxint)/view_scale())&~7,int((y-startyint)/view_scale())&~7,true);
                        break;
                    }
                    
                    Map.RoomForFFC(earliestfreeffc);
                    Map.CurrScr()->ffx[earliestfreeffc] = (zq_view_many() ? int((x-startxint)/view_scale())&(~0x000F) : ((x-startxint)&(~0x000F))/mapscreensize)*10000;
                    Map.CurrScr()->ffy[earliestfreeffc] = (zq_view_many() ? int((y-startyint)/view_scale())&(~0x000F) : ((y-startyint)&(~0x000F))/mapscreensize)*10000;
                    Map.PasteOneFFC(earliestfreeffc);
                }
                break;
                
                default:
                    break;
                }
            }
        }
        
        for(int j=0; j<4; ++j)
        {
            if(combo_list_shown(j))
            {
                if(!alias_list_mode())
                {
                    if(isinRect(x,y,combolist[j].x,combolist[j].y,combolist[j].x+(combolist[j].w*zq_combo_cell)-1,combolist[j].y+(combolist[j].h*zq_combo_cell)-1))
                    {
                        select_combo(j);
                        
                        if(isinRect(gui_mouse_x(),gui_mouse_y(),combolist[j].x,combolist[j].y,combolist[j].x+(combolist[j].w*zq_combo_cell)-1,combolist[j].y+(combolist[j].h*zq_combo_cell)-1))
                        {
                            MENU list_menu[8];
                            memset(list_menu,0,sizeof(list_menu));
                            memcpy(list_menu,combosel_rc_menu,6*sizeof(MENU));
                            
                            if(zq_opt_on())
                                list_menu[6]=linked_scrolling_entry();
                                
                            int m = popup_menu(list_menu,x,y);
                            
                            switch(m)
                            {
                            case 0:
                                reset_combo_animations();
                                reset_combo_animations2();
                                edit_combo(Combo,true,CSet);
                                setup_combo_animations();
                                setup_combo_animations2();
                                redraw|=rALL;
                                break;
                                
                            case 1:
                                combo_screen(Combo>>8,Combo);
                                redraw|=rALL;
                                break;
                                
                            case 2:
                            {
                                int t = combobuf[Combo].tile;
                                int f = 0;
                                select_tile(t,f,0,CSet,true);
                                redraw|=rALL;
                                break;
                            }
                            
                            case 3:
                                onComboLocationReport();
                                break;
                                
                            case 5:
                            {
                                onGotoPage();
                                redraw|=rALL;
                                break;
                            }
                            
                            case 6:
                                toggle_linked_scrolling();
                                break;
                            
                            break;
                            }
                        }
                    }
                }
                else
                {
                    if(isinRect(x,y,comboaliaslist[j].x,comboaliaslist[j].y,comboaliaslist[j].x+(comboaliaslist[j].w*zq_combo_cell)-1,comboaliaslist[j].y+(comboaliaslist[j].h*zq_combo_cell)-1))
                    {
                        select_comboa(j);
                        
                        if(isinRect(gui_mouse_x(),gui_mouse_y(),combolist[j].x,combolist[j].y,combolist[j].x+(combolist[j].w*zq_combo_cell)-1,combolist[j].y+(combolist[j].h*zq_combo_cell)-1))
                        {
                            list_object_menu(x,y);
                            redraw|=rALL;
                        }
                    }
                }
            }
        }
        
        // Right click main panel
        if(is_large)
        {
            if(square_at(x,y)==sqITEM)
                onItem();
        }
        else
        {
            if(menutype==m_coords)
            {
                if(isinRect(x,y,panel[0].x+16,panel[0].y+6,panel[0].x+16+15,panel[0].y+6+15))
                {
                    onItem();
                }
            }
        }
        
        if((isinRect(x,y,panel[0].x+panel[0].w-28,panel[0].y+32,panel[0].x+panel[0].w-28+24,panel[0].y+32+5) && menutype==m_block && !mouse_down) ||
                (isinRect(x,y,panel[6].x+panel[6].w-28,panel[6].y+36,panel[6].x+panel[6].w-28+24,panel[6].y+36+5) && menutype==m_layers && !mouse_down))
        {
            CSet=wrap(CSet-1,0,zq_last_cset());
            refresh(rCOMBOS+rMENU+rCOMBO);
        }
        
        if(isinRect(x,y,panel[0].x+panel[0].w-32,panel[0].y+39,panel[0].x+panel[0].w-32+28,panel[0].y+39+5) && menutype==m_block && !mouse_down)
        {
            bool validlayer=false;
            
            while(!validlayer)
            {
                CurrentLayer=wrap(CurrentLayer-1,0,6);
                
                if((CurrentLayer==0)||(Map.CurrScr()->layermap[CurrentLayer-1]))
                {
                    validlayer=true;
                }
            }
            
            refresh(rMENU);
        }
        
        if(is_large)
        {
            const CommandPlaces cp=command_places();
            
            for(int cmd=0; cmd<cp.columns*cp.rows && cmd<MAXFAVORITECOMMANDS; ++cmd)
            {
                int check_x=cmd%cp.columns*cp.w+cp.x;
                int check_y=cmd/cp.columns*cp.h+cp.y;
                
                if(isinRect(x,y,check_x,check_y,check_x+cp.w,check_y+cp.h))
                {
                    FONT *tfont=font;
                    font=pfont;
                    
                    int fav_flags=0;
                    const char *fav_name=favorite_look(cmd,&fav_flags);
                    
                    if(do_text_button_reset(check_x,check_y,cp.w, cp.h, fav_name,vc(1),vc(14),true))
                    {
                        if(favorite_is_hotkey(cmd,true))
                        {
                            font=tfont;
                            zq_favorite_click(cmd,zqfavCHOOSE);
                            refresh(rALL);
                        }
                        else
                            favorite_commands[cmd]=onCommand(favorite_commands[cmd]);
                    }
                    
                    font=tfont;
                }
            }
        }
        
        if(is_large && favorites_newer_panel())
            favorites_click(x,y,true);
        else if(isinRect(x,y,favorites_list.x,favorites_list.y,favorites_list.x+(favorites_list.w*16)-1,favorites_list.y+(favorites_list.h*16)-1))
        {
            bool valid=select_favorite();
            
            if(valid)
            {
                if(isinRect(gui_mouse_x(),gui_mouse_y(),favorites_list.x,favorites_list.y,favorites_list.x+(favorites_list.w*16)-1,favorites_list.y+(favorites_list.h*16)-1))
                {
                    int m = popup_menu(fav_rc_menu,x,y);
                    int row=vbound(((y-favorites_list.y)>>4),0,favorites_list.h-1);
                    int col=vbound(((x-favorites_list.x)>>4),0,favorites_list.w-1);
                    int f=(row*favorites_list.w)+col;
                    
                    switch(m)
                    {
                    case 0:
                        First[current_combolist]=vbound((Combo/combolist[0].w*combolist[0].w)-(combolist[0].w*combolist[0].h/2),0,MAXCOMBOS-(combolist[0].w*combolist[0].h));
                        break;
                        
                    case 1:
                        if(draw_mode != dm_alias)
                        {
                            reset_combo_animations();
                            reset_combo_animations2();
                            edit_combo(Combo,true,CSet);
                            setup_combo_animations();
                            setup_combo_animations2();
                        }
                        else
                        {
                            comboa_cnt = combo_apos;
                            onEditComboAlias();
                        }
                        
                        redraw|=rALL;
                        break;
                        
                    case 2:
                        if(draw_mode != dm_alias)
                        {
                            favorite_combos[f]=-1;
				saved = false;
                        }
                        else
                        {
                            favorite_comboaliases[f]=-1;
				saved = false;
                        }
                        
                        break;
                    }
                }
            }
        }
        
        mouse_down = true;
    }
    else if(gui_mouse_b()&4)  //not sure what to do here yet
    {
    }
    
    if(mouse_z!=0)
    {
        int z=0;
        
        for(int j=0; j<4; ++j)
        {
            z=abs(mouse_z);
            
            if(key[KEY_ALT]||key[KEY_ALTGR])
            {
                z*=combolist[j].h;
            }
            
            if(combo_list_shown(j))
            {
                if(!alias_list_mode())
                {
                    if(isinRect(x,y,combolist[j].x,combolist[j].y,combolist[j].x+(combolist[j].w*zq_combo_cell)-1,combolist[j].y+(combolist[j].h*zq_combo_cell)-1))
                    {
                        if(mouse_z<0)  //scroll down
                        {
                            First[current_combolist] = zc_min(MAXCOMBOS-combolist[j].w*combolist[j].h,
                                                              First[current_combolist] + combolist[j].w*z);
                            redraw|=rALL;
                        }
                        else //scroll up
                        {
                            if(First[current_combolist]>0)
                            {
                                First[current_combolist]-=zc_min(First[current_combolist],combolist[j].w*z);
                                //          refresh(rCOMBOS);
                                redraw|=rALL;
                            }
                        }
                    }
                }
                else
                {
                    if(isinRect(x,y,comboaliaslist[j].x,comboaliaslist[j].y,comboaliaslist[j].x+(comboaliaslist[j].w*zq_combo_cell)-1,comboaliaslist[j].y+(comboaliaslist[j].h*zq_combo_cell)-1))
                    {
                        if(mouse_z<0)  //scroll down
                        {
                            alias_listpos()[current_comboalist] = zc_min(alias_list_max() - comboaliaslist[j].w*comboaliaslist[j].h,
                                                                 alias_listpos()[current_comboalist]+comboaliaslist[j].w*z);
                            redraw|=rALL;
                        }
                        else //scroll up
                        {
                            if(alias_listpos()[current_comboalist]>0)
                            {
                                alias_listpos()[current_comboalist]-=zc_min(alias_listpos()[current_comboalist],comboaliaslist[j].w*z);
                                //          refresh(rCOMBOS);
                                redraw|=rALL;
                            }
                        }
                    }
                }
            }
        }
        
        z=abs(mouse_z);
        
        if(is_large && on_square_panel(x,y))
            turn_square_page(mouse_z>0 ? -1 : 1);
            
        if((!is_large && isinRect(x,y,minimap.x,minimap.y+8,minimap.x+63,minimap.y+8+35)) ||
                (is_large && isinRect(x,y,minimap.x,minimap.y+8,minimap.x+145,minimap.y+8+85)))
        {
            for(int i=0; i<z; ++i)
            {
                if(mouse_z>0) onIncMap();
                else onDecMap();
            }
        }
        
        if(isinRect(x,y,panel[0].x,panel[0].y,panel[0].x+191,panel[0].y+47) && !is_large)
        {
            for(int i=0; i<z; ++i)
            {
                if(mouse_z>0)
                {
                    onPgUp();
                }
                else
                {
                    onPgDn();
                }
            }
        }
        
        position_mouse_z(0);
    }
}
