// The panel with the squares (item, stairs, arrival, flags, the four returns, the screen's enemies) and
// the favorite commands of the Large screens. Included by zquest.cpp, before its drawpanel().
//
// 2.55.17's and 3.0's main screens place them three ways: Compact's strip under the map, the same strip
// with squares of twice the size, one group at a time ("SWP" changes between the two), and the expanded
// screen's column beside the minimap. Everything else has 2.53's strip. Their favorite commands are 4 in
// a row or, zoomed, 2 with room for the whole name.
//
// Written for the port (places and settings from upstream ZQuest Classic's load_size_poses, GPL).

#include "port/zqeditor/zq_ask.h"

// ---- where a square is ----------------------------------------------------------------------------------

enum { sqITEM, sqSTAIRS, sqARRIVAL, sqFLAGS, sqRETURN, sqENEMIES=sqRETURN+4, sqCOUNT };

struct SquarePlace
{
    int x, y, w, h;     // with its frame of 2 dots
    int cell, columns;  // 16 or 32; the enemies' columns
    bool beside;        // its numbers are beside it, not under it
};

static int square_page=0;           // of the big squares: the returns, the others, the enemies

static bool big_squares(bool toggle=false)
{
    static int on=-1;
    
    if(on<0)
        on=get_config_int("ZQ_GUI","square_panels_compact",0)!=0 ? 1 : 0;
        
    if(toggle)
    {
        on=on ? 0 : 1;
        set_config_int("ZQ_GUI","square_panels_compact",on);
    }
    
    return on && zq_ui_has_modes() && zq_ui_compact();
}

static bool square_column()
{
    return zq_ui_has_modes() && !zq_ui_compact();
}

static bool square_place(int q, SquarePlace &p)
{
    const int x=panel[8].x, y=panel[8].y;
    p.cell=16;
    p.columns=4;
    p.beside=false;
    
    if(big_squares())
    {
        if(square_page!=(q<sqRETURN ? 1 : q<sqENEMIES ? 0 : 2))
            return false;
            
        p.cell=32;
        p.columns=5;
        p.x=x+12+(q<sqENEMIES ? 48*(q%4) : 0);
        p.y=y+12;
    }
    else if(square_column())
    {
        static const int column[sqENEMIES]={ 1, 1, 1, 1, 0, 0, 1, 1 }, row[sqENEMIES]={ 0, 2, 6, 1, 4, 5, 4, 5 };
        p.beside=true;
        p.x=q<sqENEMIES ? x+4-(column[q] ? 0 : 46) : 14;
        p.y=q<sqENEMIES ? y+10+24*row[q] : y+12+minimap.h;
    }
    else
    {
        p.x=x+14+(q<sqENEMIES ? 32*(q%4) : 4*32);
        p.y=y+(q>=sqRETURN && q<sqENEMIES ? 54 : 12);
    }
    
    p.w=(q<sqENEMIES ? 1 : p.columns)*p.cell+4;
    p.h=(q<sqENEMIES ? 1 : p.columns==5 ? 2 : 3)*p.cell+4;
    return true;
}

// The square at x,y (on its picture, not its frame); -1: none.
static int square_at(int x, int y)
{
    for(int q=0; q<sqCOUNT; ++q)
    {
        SquarePlace p;
        
        if(square_place(q,p) && isinRect(x,y,p.x+2,p.y+2,p.x+p.w-3,p.y+p.h-3))
            return q;
    }
    
    return -1;
}

// ---- its buttons ----------------------------------------------------------------------------------------

enum { spSWAP, spUP, spDOWN, spCOUNT };

static bool square_button(int b, size_and_pos &at)
{
    if(!zq_ui_has_modes() || !zq_ui_compact() || (b!=spSWAP && !big_squares()))
        return false;
        
    at.w=32;
    at.h=20;
    at.x=panel[8].x+panel[8].w-at.w-3;
    at.y=b==spSWAP ? panel[8].y+panel[8].h-at.h-3 : panel[8].y+panel[8].h/2-(b==spUP ? at.h+4 : 4);
    return true;
}

static void turn_square_page(int by)
{
    if(!big_squares())
        return;
        
    square_page=(square_page+by+3)%3;
    clear_tooltip();
    refresh(rMENU);
}

static bool click_square_button(int x, int y)
{
    for(int b=0; b<spCOUNT; ++b)
    {
        size_and_pos at;
        
        if(!square_button(b,at) || !isinRect(x,y,at.x,at.y,at.x+at.w-1,at.y+at.h-1))
            continue;
            
        if(b!=spSWAP)
            turn_square_page(b==spUP ? -1 : 1);
        else if(do_text_button(at.x,at.y,at.w,at.h,"SWP",vc(1),vc(14),true))
        {
            big_squares(true);
            clear_tooltip();
            refresh(rMENU);
        }
        
        return true;
    }
    
    return false;
}

static bool on_square_panel(int x, int y)
{
    return big_squares() && isinRect(x,y,panel[8].x,panel[8].y,panel[8].x+panel[8].w-1,panel[8].y+panel[8].h-1);
}

// ---- drawing --------------------------------------------------------------------------------------------

static void square_tile(int x, int y, int cell, int tile, int cset, int back)
{
    if(cell==16)
    {
        overtile16(menu1,tile,x,y,cset,0);
        return;
    }
    
    BITMAP *one=create_bitmap_ex(8,16,16);
    clear_to_color(one,back);
    overtile16(one,tile,0,0,cset,0);
    stretch_blit(one,menu1,0,0,16,16,x,y,cell,cell);
    destroy_bitmap(one);
}

static void draw_squares(const mapscr *scr)
{
    if(square_column())
        set_clip_rect(menu1,2,panel[8].y,panel[8].x+panel[8].w-3,panel[8].y+panel[8].h);
    else
        set_clip_rect(menu1,panel[8].x,panel[8].y,panel[8].x+panel[8].w-5,panel[8].y+panel[8].h);
        
    for(int q=0; q<sqENEMIES; ++q)
    {
        SquarePlace p;
        
        if(!square_place(q,p))
            continue;
            
        const int item=q==sqITEM && scr->hasitem ? mapscr_item(scr) : 0;
        jwin_draw_frame(menu1,p.x,p.y,p.w,p.h,FR_DEEP);
        
        if(item>0)
        {
            rectfill(menu1,p.x+2,p.y+2,p.x+p.w-3,p.y+p.h-3,0);
            square_tile(p.x+2,p.y+2,p.cell,itemsbuf[item].tile,itemsbuf[item].csets&15,0);
        }
        else
            stretch_blit(icon_bmp[q<sqRETURN ? q : ICON_BMP_RETURN_A+q-sqRETURN][coord_frame],menu1,0,0,16,16,p.x+2,p.y+2,p.cell,p.cell);
            
        int a=0, b=-1;
        
        switch(q)
        {
        case sqITEM:    a=scr->itemx; b=scr->itemy; break;
        case sqSTAIRS:  a=scr->stairx; b=scr->stairy; break;
        case sqARRIVAL: a=scr->warparrivalx; b=scr->warparrivaly; break;
        case sqFLAGS:   a=zq_flag_number(Flag); break;
        default:        a=scr->warpreturnx[q-sqRETURN]; b=scr->warpreturny[q-sqRETURN];
        }
        
        if(p.beside)
        {
            textprintf_ex(menu1,font,p.x+22,p.y+(b<0 ? 6 : 2),jwin_pal[jcBOXFG],-1,"%d",a);
            
            if(b>=0)
                textprintf_ex(menu1,font,p.x+22,p.y+10,jwin_pal[jcBOXFG],-1,"%d",b);
        }
        else
        {
            textprintf_centre_ex(menu1,font,p.x+p.w/2,p.y+p.h+2,jwin_pal[jcBOXFG],-1,"%d",a);
            
            if(b>=0)
                textprintf_centre_ex(menu1,font,p.x+p.w/2,p.y+p.h+10,jwin_pal[jcBOXFG],-1,"%d",b);
        }
    }
    
    SquarePlace e;
    
    if(square_place(sqENEMIES,e))
    {
        jwin_draw_frame(menu1,e.x,e.y,e.w,e.h,FR_DEEP);
        rectfill(menu1,e.x+2,e.y+2,e.x+e.w-3,e.y+e.h-3,vc(0));
        
        for(int i=0; i<10 && scr->enemy[i]!=0; ++i)
        {
            const int id=scr->enemy[i];
            const int tile=get_bit(quest_rules,qr_NEWENEMYTILES) ? guysbuf[id].e_tile : guysbuf[id].tile;
            
            if(tile)
                square_tile(e.x+2+(i%e.columns)*e.cell,e.y+2+(i/e.columns)*e.cell,e.cell,tile+efrontfacingtile(id),guysbuf[id].cset,vc(0));
        }
    }
    
    size_and_pos at;
    
    if(square_button(spSWAP,at))
        draw_text_button(menu1,at.x,at.y,at.w,at.h,"SWP",vc(1),vc(14),0,true);
        
    for(int b=spUP; b<=spDOWN; ++b)
        if(square_button(b,at))
        {
            draw_arrow_button(menu1,at.x,at.y,at.w,at.h,b==spUP,0);
            
            if(b==spUP)
                textprintf_centre_ex(menu1,font,at.x+at.w/2,at.y-10,jwin_pal[jcBOXFG],-1,"%d",square_page+1);
        }
}

// ---- the favorite commands ------------------------------------------------------------------------------

struct CommandPlaces
{
    int x, y, columns, rows, w, h;      // w, h: a button's
};

static bool commands_zoomed(bool toggle=false)
{
    static int zoom[2]={ -1, -1 };
    
    if(!zq_ui_has_modes())
        return false;
        
    const int k=zq_ui_compact() ? 1 : 0;
    const char *const key=k ? "zoom_cmd_compact" : "zoom_cmd_large";
    
    if(zoom[k]<0)
        zoom[k]=get_config_int("ZQ_GUI",key,1)!=0 ? 1 : 0;
        
    if(toggle)
    {
        zoom[k]=zoom[k] ? 0 : 1;
        set_config_int("ZQ_GUI",key,zoom[k]);
    }
    
    return zoom[k]!=0;
}

static CommandPlaces command_places()
{
    CommandPlaces p={ commands_list.x, commands_list.y, commands_list.w, commands_list.h, command_buttonwidth, command_buttonheight };
    
    if(commands_zoomed())
    {
        p.columns/=2;
        p.w*=2;
    }
    
    return p;
}

// The favorite command at x,y; -1: none.
static int command_at(int x, int y)
{
    const CommandPlaces p=command_places();
    
    if(p.columns<=0 || !isinRect(x,y,p.x,p.y,p.x+p.columns*p.w-1,p.y+p.rows*p.h-1))
        return -1;
        
    const int cmd=(y-p.y)/p.h*p.columns+(x-p.x)/p.w;
    return cmd<MAXFAVORITECOMMANDS ? cmd : -1;
}

enum { cbCLEAR, cbHELP, cbZOOM, cbCOUNT };

static bool command_button(int b, size_and_pos &at, const char *&text)
{
    if(!zq_ui_has_modes())
        return false;
        
    text=b==cbCLEAR ? "X" : b==cbHELP ? "?" : commands_zoomed() ? "-" : "+";
    
    if(zq_ui_compact())     // (a column of their own, + at the top)
    {
        at.w=26;
        at.h=command_buttonheight;
        at.x=commands_list.x-2-at.w;
        at.y=commands_list.y+(cbZOOM-b)*at.h;
    }
    else
    {
        at.w=20;
        at.h=16;
        at.x=commands_list.x+commands_list.w*command_buttonwidth-at.w*(b+1);
        at.y=commands_list.y-at.h-3;
    }
    
    return true;
}

static void draw_command_buttons()
{
    for(int b=0; b<cbCOUNT; ++b)
    {
        size_and_pos at;
        const char *text;
        
        if(command_button(b,at,text))
            draw_text_button(menu1,at.x,at.y,at.w,at.h,text,vc(1),vc(14),0,true);
    }
}

static bool click_command_button(int x, int y)
{
    for(int b=0; b<cbCOUNT; ++b)
    {
        size_and_pos at;
        const char *text;
        
        if(!command_button(b,at,text) || !isinRect(x,y,at.x,at.y,at.x+at.w-1,at.y+at.h-1))
            continue;
            
        if(!do_text_button(at.x,at.y,at.w,at.h,text,vc(1),vc(14),true))
            return true;
            
        if(b==cbZOOM)
            commands_zoomed(true);
        else if(b==cbHELP)
            zq_tell("Favorite Commands",
                    "Left click on an empty button: choose a favorite command.\n"
                    "Left click on a favorite command: runs it.\n"
                    "Shift + left click, or right click: choose a command for the button.\n"
                    "Ctrl + left click: clears the button.\n"
                    "Alt + left click: tells about the command.\n\n"
                    "+ and - change the size. X clears all favorite commands.");
        else
        {
            ZqAsk ask;
            ask.title="Clear Favorite Commands";
            ask.text="Are you sure you want to clear all favorite commands?";
            ask.buttons.push_back("Yes");
            ask.buttons.push_back("No");
            
            if(zq_ask(ask)==0)
            {
                for(int i=0; i<MAXFAVORITECOMMANDS; ++i)
                    favorite_commands[i]=0;
                    
                zq_favorites_clear();
            }
        }
        
        clear_tooltip();
        refresh(rALL);
        return true;
    }
    
    return false;
}
