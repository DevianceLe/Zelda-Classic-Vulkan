// The minimap of 2.55's and 3.0's main screens: a right click makes it three (Compact) or four times as
// large, over the map. A click picks the screen; a right click, a click beside it or Escape makes it small
// again. Included by zquest.cpp, before its refresh().
//
// Written for the port (behavior and sizes from upstream ZQuest Classic, GPL).

static int clock_ms();

static bool minimap_large=false;

struct MinimapPlace
{
    int x, y, w, h;         // with its frame
    int left, top, cell;    // the screens
    
    int screen_at(int mx, int my) const     // -1: none
    {
        if(mx<left || my<top)
            return -1;
            
        const int col=(mx-left)/cell, row=(my-top)/cell;
        return col>15 || row>8 || (row==8 && col>7) ? -1 : row*16+col;
    }
};

static MinimapPlace minimap_place()
{
    MinimapPlace p;
    p.cell=3*BMM;
    
    if(!minimap_large)
    {
        p.x=minimap.x;
        p.y=minimap.y;
        p.w=minimap.w;
        p.h=minimap.h;
        p.left=minimap.x+3;
        p.top=minimap.y+12;
        return p;
    }
    
    p.cell*=zq_ui_compact() ? 3 : 4;
    p.w=16*p.cell+10;
    p.h=9*p.cell+10;
    p.x=minimap.x;
    p.y=zq_screen_h-p.h;
    p.left=p.x+5;
    p.top=p.y+5;
    return p;
}

static void draw_large_minimap(BITMAP *dest)
{
    if(!minimap_large)
        return;
        
    if(!zq_ui_has_modes())      // (another interface was picked)
    {
        minimap_large=false;
        return;
    }
    
    const MinimapPlace p=minimap_place();
    const int half=p.cell/2, in=p.cell/4;
    rectfill(dest,p.x,p.y,p.x+p.w-1,p.y+p.h-1,jwin_pal[jcBOX]);
    jwin_draw_frame(dest,p.x,p.y,p.w,p.h,FR_WIN);
    jwin_draw_frame(dest,p.left-2,p.top-2,16*p.cell+4,9*p.cell+4,FR_DEEP);
    
    if(Map.getCurrMap()>=Map.getMapCount())
        return;
        
    for(int i=0; i<MAPSCRS; ++i)
    {
        const int x=p.left+i%16*p.cell, y=p.top+i/16*p.cell, x2=x+p.cell-1, y2=y+p.cell-1;
        const mapscr *m=Map.Scr(i);
        
        if(m->valid&mVALID)
        {
            const int color=m->color&15;
            rectfill(dest,x,y,x2,y2,lc1(color));
            
            if(color)
                rectfill(dest,x+in,y+in,x+in+half,y+in+half,lc2(color));
            else                // (black, as in the small one)
                safe_rect(dest,x,y,x2,y2,vc(15));
        }
        else if(zq_checkers(dest,x,y,p.cell,p.cell,p.cell))
        {
        }
        else if(InvalidStatic)
        {
            for(int dy=0; dy<p.cell; dy+=3)
                for(int dx=0; dx<p.cell; dx+=3)
                    rectfill(dest,x+dx,y+dy,x+dx+2,y+dy+2,vc((rand()&1 ? 8 : 0)+(rand()&1 ? 7 : 0)));
        }
        else
            rectfill(dest,x,y,x2,y2,vc(0));
    }
    
    const bool second=(clock_ms()/333)&1;
    const int marker=zq_opt.minimap_cursor==0 ? vc(15) : zq_opt.minimap_cursor==1 ? vc(second ? 0 : 15) : vc(second ? 12 : 9);
    const int s=Map.getCurrScr();
    
    for(int d=0; d<2; ++d)
    {
        if(zq_view_many())
        {
            view_follow();
            const int x=p.left+ViewScr%16*p.cell, y=p.top+ViewScr/16*p.cell;
            safe_rect(dest,x+d,y+d,x+view_cols()/16*p.cell-1-d,y+view_rows()/11*p.cell-1-d,marker);
        }
        
        const int x=p.left+s%16*p.cell, y=p.top+s/16*p.cell;
        safe_rect(dest,x+d,y+d,x+p.cell-1-d,y+p.cell-1-d,marker);
    }
    
    // "M 1  S 0x00 (0)", in the last row's free half
    if(BITMAP *text=create_bitmap_ex(8,p.cell*4,p.cell/2))
    {
        char number[32];
        int x=0;
        clear_bitmap(text);
        
        for(int part=0; part<2; ++part)
        {
            sprintf(number,part ? "0x%02X (%d)" : "%d",part ? s : Map.getCurrMap()+1,s);
            textprintf_disabled(text,lfont_l,x,1,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"%s",part ? "S" : "M");
            x+=text_length(lfont_l,"M")+3;
            textprintf_ex(text,lfont_l,x,1,jwin_pal[jcBOXFG],-1,"%s",number);
            x+=text_length(lfont_l,part ? number : "255")+6;
        }
        
        rectfill(dest,p.left+8*p.cell,p.top+8*p.cell,p.left+16*p.cell-1,p.top+9*p.cell-1,jwin_pal[jcBOX]);
        masked_stretch_blit(text,dest,0,0,text->w,text->h,p.left+8*p.cell+4,p.top+8*p.cell+1,text->w*2,text->h*2);
        destroy_bitmap(text);
    }
}

static void minimap_wait_release()
{
    while(gui_mouse_b())
    {
        do_animations();
        refresh(rCLEAR|rALL);
    }
}

static void minimap_change_size(bool large)
{
    minimap_large=large;
    clear_tooltip();
    refresh(rCLEAR|rALL);
    minimap_wait_release();
}

// Before anything else that the mouse does. True: this was the minimap's.
static bool minimap_mouse(int x, int y)
{
    static int held=0;
    const int buttons=gui_mouse_b(), pressed=buttons&~held;
    held=buttons;
    
    if(!zq_ui_has_modes())
        return false;
        
    const MinimapPlace p=minimap_place();
    const int s=p.screen_at(x,y);
    
    if(s>=0)
    {
        char tip[32];
        sprintf(tip,"0x%02X (%d)",s,s);
        update_tooltip(x,y,p.left+s%16*p.cell,p.top+s/16*p.cell,p.cell,p.cell,tip);
    }
    
    if(!minimap_large)
    {
        if(s<0 || !(pressed&2) || (buttons&1))
            return false;
            
        minimap_change_size(true);
        held=0;
        return true;
    }
    
    const bool over=isinRect(x,y,p.x,p.y,p.x+p.w-1,p.y+p.h-1);
    
    if(!pressed)
    {
        if(!over)
            return false;
            
        for(; mouse_z>0; position_mouse_z(mouse_z-1))
            onIncMap();
            
        for(; mouse_z<0; position_mouse_z(mouse_z+1))
            onDecMap();
            
        return true;
    }
    
    if(!over || (s>=0 && (pressed&2)))
        minimap_change_size(false);
    else if(s>=0 && Map.getCurrMap()<Map.getMapCount())
    {
        clear_tooltip();
        
        while(gui_mouse_b())
        {
            const int now=p.screen_at(gui_mouse_x(),gui_mouse_y());
            
            if(now>=0 && now!=Map.getCurrScr())
                Map.setCurrScr(now);
                
            do_animations();
            refresh(rALL);
        }
    }
    else
        minimap_wait_release();
        
    held=0;
    return true;
}

// Escape in the main window.
int onEscape()
{
    if(!minimap_large)
        return onExit();
        
    minimap_change_size(false);
    return D_O_K;
}

// A right click on another page tab (upstream's "Screen Bookmarks") sets it back to map 1's first screen.
static bool reset_map_tab(int x, int y)
{
    for(int btn=0; zq_opt_on() && is_large && btn<(showedges?9:8); ++btn)
    {
        const size_and_pos &at=map_page_bar[btn];
        
        if(btn==current_mappage || !isinRect(x,y,at.x,at.y,at.x+at.w-1,at.y+at.h-1))
            continue;
            
        char text[10];
        sprintf(text,"%d:%02X",map_page[btn].map+1,map_page[btn].screen);
        
        if(do_text_button(at.x,at.y,at.w,at.h,text,vc(1),vc(14),true))
        {
            map_page[btn].map=0;
            map_page[btn].screen=0;
        }
        
        refresh(rALL);
        return true;
    }
    
    return false;
}
