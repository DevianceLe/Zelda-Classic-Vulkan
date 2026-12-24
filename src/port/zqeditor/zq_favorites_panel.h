// The favorites panel as 2.55's and 3.0's ZQuest have it, for their interfaces and for their quests'
// favorites in any interface (zq_favorites.h): what it shows, its buttons, clicks, menu and tooltips.
// 2.53's quests show their 100 combos or, in the Combo Alias mode, their 100 aliases in it, 13 to a row
// as in 2.53's own panel. A part of zquest.cpp, which includes it once (before domouse).
//
// Written for the port (behavior and texts from upstream ZQuest Classic 2.55/3.0: zq/zquest.cpp, GPL).

#ifndef ZQ_FAVORITES_PANEL_H
#define ZQ_FAVORITES_PANEL_H

#include "port/zqeditor/zq_ask.h"
#include "port/zqeditor/zq_engravings.h"
#include "port/zqeditor/zq_favorites.h"
#include "port/zqeditor/zq_flags.h"

static int FavPage=0;                       // the page shown (it stays from quest to quest, as upstream's)
static const int FAV_OLD_PER_ROW=13;        // 2.53's panel

static bool favorites_newer_panel()
{
    return zq_ui_profile_gen()>=0x255 || zq_favs_newer();
}

// ---- where things are -------------------------------------------------------------------------------

// The narrow panels (2.55's and 3.0's Compact interface, 2.53's) have short buttons.
static bool fav_narrow()
{
    return favorites_window.w<250;
}

// Twice the size: Compact's panel starts that way, as in theirs.
static bool fav_zoom(bool toggle=false)
{
    static int zoom[2]={ -1, -1 };
    const int k=fav_narrow() && zq_ui_profile_gen()>=0x255 ? 1 : 0;
    const char *const key=k ? "zoom_fav_compact" : "zoom_fav_large";
    
    if(zoom[k]<0)
        zoom[k]=get_config_int("ZQ_GUI",key,k)!=0 ? 1 : 0;
        
    if(toggle)
    {
        zoom[k]=zoom[k] ? 0 : 1;
        set_config_int("ZQ_GUI",key,zoom[k]);
    }
    
    return zoom[k]!=0;
}

struct FavPlaces
{
    int x, y, size, w, h;
};

static FavPlaces fav_places()
{
    FavPlaces p={ favorites_list.x, favorites_list.y, 16, favorites_list.w, favorites_list.h };
    
    if(fav_zoom())
    {
        if(p.w%2)
            p.x+=8;
            
        p.size=32;
        p.w/=2;
        p.h/=2;
    }
    
    return p;
}

enum { favbCLEAR, favbHELP, favbZOOM, favbNEXT, favbPREV, favbCOUNT };

static int fav_pages()
{
    return zq_favs_newer() ? int(ZQ_FAV_PAGES) : 1;
}

static bool fav_button(int b, int &x, int &y, int &w, int &h)
{
    w=fav_narrow() ? 17 : 30;
    h=14;
    x=favorites_window.x+favorites_window.w-2-w*(b+1);
    y=favorites_list.y-15;
    return fav_pages()>1 || (b!=favbNEXT && b!=favbPREV);
}

static const char *fav_button_text(int b)
{
    switch(b)
    {
    case favbCLEAR: return "X";
    case favbHELP:  return "?";
    case favbZOOM:  return fav_zoom() ? "-" : "+";
    case favbNEXT:  return fav_narrow() ? ">" : "->";
    }
    
    return fav_narrow() ? "<" : "<-";
}

// ---- what is there ------------------------------------------------------------------------------------

// The slot a place shows; -1: none.
static int fav_slot(int col, int row)
{
    if(zq_favs_newer())
        return col<ZQ_FAV_PER_ROW && row<ZQ_FAV_ROWS ? vbound(FavPage,0,ZQ_FAV_PAGES-1)*ZQ_FAV_PER_PAGE+row*ZQ_FAV_PER_ROW+col : -1;
        
    const int i=row*FAV_OLD_PER_ROW+col;
    return col<FAV_OLD_PER_ROW && i<MAXFAVORITECOMBOS ? i : -1;
}

// What a slot has; false: nothing, or nothing this quest has.
static bool fav_get(int slot, int &id, int &kind)
{
    id=-1;
    kind=dm_normal;
    
    if(slot<0)
        return false;
        
    if(zq_favs_newer())
    {
        id=zq_fav_id(slot);
        kind=zq_fav_kind(slot);         // (the numbers of the drawing modes)
    }
    else if(draw_mode==dm_alias)
    {
        id=favorite_comboaliases[slot];
        kind=dm_alias;
    }
    else
        id=favorite_combos[slot];
        
    const int most=kind==dm_alias ? int(MAXCOMBOALIASES) : kind==dm_cpool ? ZQ_MAXCOMBOPOOLS : kind==dm_auto ? ZQ_MAXAUTOCOMBOS : int(MAXCOMBOS);
    return id>=0 && id<most;
}

// Puts something there (id -1: nothing). false: this quest's file has no place for such a favorite.
static bool fav_put(int slot, int id, int kind)
{
    if(slot<0)
        return true;
        
    if(zq_favs_newer())
    {
        if(zq_fav_id(slot)==id && (id<0 || zq_fav_kind(slot)==kind))
            return true;
            
        if(!zq_fav_put(slot,id,kind))
            return false;
    }
    else
    {
        if(id>=0 && kind!=dm_normal && kind!=dm_alias)
            return false;
            
        int &was=(id<0 ? draw_mode==dm_alias : kind==dm_alias) ? favorite_comboaliases[slot] : favorite_combos[slot];
        
        if(was==id)
            return true;
            
        was=id;
    }
    
    saved=false;
    return true;
}

// What the drawing mode draws with.
static int fav_current(int &kind)
{
    kind=alias_list_mode() ? draw_mode : int(dm_normal);
    return alias_list_mode() ? alias_sel() : Combo;
}

// The combos the brush covers, from the current one on; force: over what is there too.
static void fav_put_block(int slot, bool force)
{
    const int per_row=zq_favs_newer() ? int(ZQ_FAV_PER_ROW) : FAV_OLD_PER_ROW;
    const int per_page=zq_favs_newer() ? int(ZQ_FAV_PER_PAGE) : int(MAXFAVORITECOMBOS);
    const int at=slot%per_page;
    
    for(int dy=0; dy<vbound(BrushHeight,1,7); ++dy)
        for(int dx=0; dx<vbound(BrushWidth,1,4); ++dx)
        {
            const int combo=Combo+dy*4+dx;
            int id, kind;
            
            if(Combo%4+dx>=4 || combo>=int(MAXCOMBOS) || at%per_row+dx>=per_row || at+dy*per_row+dx>=per_page)
                continue;
                
            if(force || !fav_get(slot+dy*per_row+dx,id,kind))
                fav_put(slot+dy*per_row+dx,combo,dm_normal);
        }
}

static bool fav_pick(int slot)
{
    int id, kind;
    
    if(!fav_get(slot,id,kind))
        return false;
        
    if(kind!=draw_mode && (zq_favs_newer() || alias_list_mode()!=(kind!=dm_normal)))
    {
        draw_mode=kind;
        memset(relational_tile_grid,0,(11+(rtgyo*2))*(16+(rtgxo*2)));
        fix_drawing_mode_menu();
    }
    
    if(kind==dm_normal)
    {
        Combo=id;
        autobrush_single();
    }
    else if(draw_mode==kind)            // (a mode this quest's version hasn't: not switched to)
    {
        alias_sel()=id;
        
        if(kind==dm_auto)
            zq_autocombo_height=zq_autocombo_default_height(id);
    }
    
    return true;
}

static void fav_scroll_to()
{
    if(!alias_list_mode())
    {
        zq_draw_with_combo(Combo,CSet);
        return;
    }
    
    const size_and_pos &list=comboaliaslist[current_comboalist];
    const int shown=list.w*list.h;
    
    if(list.w>0)
        alias_listpos()[current_comboalist]=vbound(alias_sel()/list.w*list.w-shown/2,0,zc_max(alias_list_max()-shown,0))/list.w*list.w;
}

// ---- drawing ------------------------------------------------------------------------------------------

// Upstream's marks for what isn't a combo (its engravings 0x3C to 0x3E).
static void draw_fav_mark(BITMAP *cell, int kind)
{
    const char *const picture=zq_engravings[kind==dm_alias ? 0x3E : kind==dm_cpool ? 0x3D : 0x3C];
    
    for(int i=0; picture && i<256; ++i)
        if(picture[i]!='0')
            putpixel(cell,i%16,i/16,vc(picture[i]=='5' || picture[i]=='6' ? 8 : picture[i]=='7' ? 7 : picture[i]=='3' || picture[i]=='8' ? 15 : 0));
}

static void draw_fav(BITMAP *cell, int slot, int x, int y, int size)
{
    int id, kind;
    
    if(slot<0)
    {
        rectfill(menu1,x,y,x+size-1,y+size-1,jwin_pal[jcBOX]);
        return;
    }
    
    if(!fav_get(slot,id,kind))
    {
        if(zq_checkers(menu1,x,y,size,size,size))
            return;
            
        if(InvalidStatic)
        {
            for(int dy=0; dy<size; dy++)
                for(int dx=0; dx<size; dx++)
                    menu1->line[y+dy][x+dx]=vc((((rand()%100)/50)?0:8)+(((rand()%100)/50)?0:7));
                    
            return;
        }
        
        rectfill(menu1,x,y,x+size-1,y+size-1,vc(0));
        safe_rect(menu1,x,y,x+size-1,y+size-1,vc(15));
        line(menu1,x,y,x+size-1,y+size-1,vc(15));
        line(menu1,x,y+size-1,x+size-1,y,vc(15));
        return;
    }
    
    clear_bitmap(cell);
    
    if(kind==dm_normal)
        put_combo(cell,0,0,id,CSet,Flags&(cFLAGS|cWALK),0);
    else if(kind==dm_alias)
        draw_combo_alias_thumbnail(cell,&combo_aliases[id],0,0,1);
    else
    {
        int cid=-1, cs=CSet, mark=0;
        zq_cpool_list_cell(kind==dm_auto ? 1 : 0,id,cid,cs,mark);
        
        if(cid>=0)
            put_combo(cell,0,0,cid,cs,0,0);
    }
    
    if(kind!=dm_normal && zq_opt.favorite_modes)
        draw_fav_mark(cell,kind);
        
    stretch_blit(cell,menu1,0,0,16,16,x,y,size,size);
}

static void draw_favorites()
{
    const FavPlaces p=fav_places();
    FONT *const before=font;
    font=lfont_l;
    
    jwin_draw_frame(menu1,favorites_window.x,favorites_window.y,favorites_window.w,favorites_window.h,FR_WIN);
    rectfill(menu1,favorites_window.x+2,favorites_window.y+2,favorites_window.x+favorites_window.w-3,favorites_window.y+favorites_window.h-3,jwin_pal[jcBOX]);
    jwin_draw_frame(menu1,p.x-2,p.y-2,p.w*p.size+4,p.h*p.size+4,FR_DEEP);
    rectfill(menu1,p.x,p.y,p.x+p.w*p.size-1,p.y+p.h*p.size-1,jwin_pal[jcBOXFG]);
    textprintf_ex(menu1,font,favorites_list.x-2,favorites_list.y-15,jwin_pal[jcBOXFG],-1,fav_narrow() ? "Favorites" : "Favorite Combos");
    
    BITMAP *cell=create_bitmap_ex(8,16,16);
    
    for(int row=0; row<p.h; ++row)
        for(int col=0; col<p.w; ++col)
            draw_fav(cell,fav_slot(col,row),p.x+col*p.size,p.y+row*p.size,p.size);
            
    destroy_bitmap(cell);
    int x, y, w, h;
    
    for(int b=0; b<favbCOUNT; ++b)
        if(fav_button(b,x,y,w,h))
            draw_text_button(menu1,x,y,w,h,fav_button_text(b),vc(1),vc(14),0,true);
            
    if(fav_button(favbPREV,x,y,w,h) && !fav_narrow())
        textprintf_right_ex(menu1,font,x-2,y,jwin_pal[jcBOXFG],-1,"%d/%d",vbound(FavPage,0,ZQ_FAV_PAGES-1)+1,int(ZQ_FAV_PAGES));
        
    font=before;
}

// ---- the mouse ------------------------------------------------------------------------------------------

// Picks what is under the mouse while a button is held: the last slot picked; -1: it was let go of
// over an empty one.
static int fav_pick_held()
{
    const int brush=ComboBrush;
    const FavPlaces p=fav_places();
    int last=-1;
    ComboBrush=0;
    
    while(gui_mouse_b())
    {
        const int col=vbound((gui_mouse_x()-p.x)/p.size,0,p.w-1), row=vbound((gui_mouse_y()-p.y)/p.size,0,p.h-1);
        const int slot=fav_slot(col,row);
        last=fav_pick(slot) ? slot : -1;
        do_animations();
        refresh(rALL);
    }
    
    ComboBrush=brush;
    return last;
}

static void fav_menu(int slot, int x, int y)
{
    static char text[4][40];
    const bool combo=!alias_list_mode();
    const char *const type=combo ? "Combo" : draw_mode==dm_cpool ? "Pool" : draw_mode==dm_auto ? "Autocombo" : "Alias";
    sprintf(text[0],"Scroll to %s",type);
    sprintf(text[1],"Edit %s",type);
    sprintf(text[2],"Open %s Page",type);
    sprintf(text[3],"Remove Fav %s",type);
    
    enum { SCROLL, EDIT, PAGE, REMOVE, LINE, TILES };
    MENU menu[7];
    int what[7], n=0;
    memset(menu,0,sizeof(menu));
    
    for(int k=SCROLL; k<=TILES; ++k)
    {
        if(!combo && k>=LINE)
            continue;
            
        menu[n].text=k<LINE ? text[k] : k==LINE ? (char *)"" : (char *)"Open Tile Page";
        what[n++]=k;
    }
    
    const int picked=popup_menu(menu,x,y);
    
    if(picked<0 || picked>=n)
        return;
        
    switch(what[picked])
    {
    case SCROLL:
        fav_scroll_to();
        break;
        
    case EDIT:
        if(combo)
        {
            reset_combo_animations();
            reset_combo_animations2();
            edit_combo(Combo,true,CSet);
            setup_combo_animations();
            setup_combo_animations2();
        }
        else if(draw_mode==dm_cpool)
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
        break;
        
    case PAGE:
        if(combo)
            combo_screen(Combo>>8,Combo);
        else
            open_object_pages(draw_mode==dm_cpool ? PAGES_POOLS : draw_mode==dm_auto ? PAGES_AUTOS : PAGES_ALIASES,true);
        break;
        
    case REMOVE:
        fav_put(slot,-1,dm_normal);
        break;
        
    case TILES:
    {
        int tile=combobuf[Combo].tile, flip=0;
        select_tile(tile,flip,0,CSet,true);
        break;
    }
    }
    
    refresh(rALL);
}

static void fav_pressed(int b, int x, int y, bool right)
{
    switch(b)
    {
    case favbCLEAR:
    {
        const bool aliases=!zq_favs_newer() && draw_mode==dm_alias;
        ZqAsk ask;
        ask.title="Clear Favorite Combos";
        ask.text=aliases ? "Are you sure you want to clear all favorite combo aliases?" : "Are you sure you want to clear all favorite combos?";
        ask.buttons.push_back("Yes");
        ask.buttons.push_back("No");
        
        if(zq_ask(ask)!=0)
            break;
            
        if(zq_favs_newer())
            zq_favs_clear();
        else
            for(int i=0; i<MAXFAVORITECOMBOS; ++i)
                (aliases ? favorite_comboaliases : favorite_combos)[i]=-1;
                
        saved=false;
        break;
    }
    
    case favbHELP:
        zq_tell("Favorite Combos",
                std::string("Left click on an empty place: puts the current combo there, or the current alias, pool or autocombo.\n"
                            "Left click on a favorite: draws with it.\n"
                            "Shift + left click: puts the current one there in any case.\n"
                            "Ctrl + left click: clears the place.\n"
                            "Alt + left click: draws with the favorite and scrolls the list to it.\n"
                            "Right click: a menu for the favorite.\n\n"
                            "+ and - change the size. X clears all favorites.")+
                (fav_pages()>1 ? "\nThe arrows go from page to page (right click: a list of the pages)." : ""));
        break;
        
    case favbZOOM:
        fav_zoom(true);
        break;
        
    case favbNEXT:
    case favbPREV:
        if(right)
        {
            static char text[ZQ_FAV_PAGES][12];
            MENU menu[ZQ_FAV_PAGES+1];
            memset(menu,0,sizeof(menu));
            
            for(int i=0; i<ZQ_FAV_PAGES; ++i)
            {
                sprintf(text[i],"Page %d",i+1);
                menu[i].text=text[i];
                menu[i].flags=i==FavPage ? D_SELECTED : 0;
            }
            
            const int picked=popup_menu(menu,x,y);
            
            if(picked>=0 && picked<ZQ_FAV_PAGES)
                FavPage=picked;
        }
        else
            FavPage=wrap(FavPage+(b==favbNEXT ? 1 : -1),0,ZQ_FAV_PAGES-1);
            
        clear_tooltip();
        break;
    }
    
    refresh(rALL);
}

static bool fav_at(int x, int y, int &col, int &row)
{
    const FavPlaces p=fav_places();
    
    if(!isinRect(x,y,p.x,p.y,p.x+p.w*p.size-1,p.y+p.h*p.size-1))
        return false;
        
    col=(x-p.x)/p.size;
    row=(y-p.y)/p.size;
    return true;
}

// A click on the panel, if it is one.
static void favorites_click(int x, int y, bool right)
{
    if(!isinRect(x,y,favorites_window.x,favorites_window.y,favorites_window.x+favorites_window.w-1,favorites_window.y+favorites_window.h-1))
        return;
        
    for(int b=0; b<favbCOUNT; ++b)
    {
        int bx, by, bw, bh;
        
        if(!fav_button(b,bx,by,bw,bh) || !isinRect(x,y,bx,by,bx+bw-1,by+bh-1))
            continue;
            
        FONT *const before=font;
        font=lfont_l;
        const bool pressed=do_text_button(bx,by,bw,bh,fav_button_text(b),vc(1),vc(14),true);
        font=before;
        
        if(pressed)
            fav_pressed(b,x,y,right);
            
        return;
    }
    
    int col, row, id, kind;
    
    if(!fav_at(x,y,col,row))
        return;
        
    const int slot=fav_slot(col,row);
    
    if(right)
    {
        const int picked=fav_pick_held();
        
        if(picked>=0)
            fav_menu(picked,x,y);
            
        return;
    }
    
    const bool shift=key[KEY_LSHIFT] || key[KEY_RSHIFT], ctrl=key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL];
    const bool alt=key[KEY_ALT] || key[KEY_ALTGR];
    
    if(slot>=0 && (ctrl || shift || !fav_get(slot,id,kind)))
    {
        const int brush=ComboBrush;
        bool held=true;
        ComboBrush=0;
        
        while(gui_mouse_b())
        {
            const int now=fav_current(kind);
            
            if(ctrl)
                fav_put(slot,-1,dm_normal);
            else if(kind==dm_normal && (BrushWidth>1 || BrushHeight>1))
                fav_put_block(slot,shift);
            else
                held=fav_put(slot,now,kind);
                
            do_animations();
            refresh(rALL|rFAVORITES);
        }
        
        ComboBrush=brush;
        clear_tooltip();
        
        if(!held)
            zq_tell("Favorite Combos",zq_favs_newer() ? "This quest's version keeps only combos as favorites." :
                    "This quest's version keeps only combos and combo aliases as favorites.");
    }
    else if(fav_pick_held()>=0 && alt)
    {
        fav_scroll_to();
        refresh(rALL);
    }
}

static void favorites_tooltip(int x, int y)
{
    static int last=-1;
    int col, row, id, kind;
    
    if(!fav_at(x,y,col,row))
        return;
        
    const int slot=fav_slot(col,row);
    
    if(slot<0)
        return;
        
    if(slot!=last)
        clear_tooltip();
        
    last=slot;
    char buf[80];
    const bool any=fav_get(slot,id,kind);
    sprintf(buf,any ? "Fav Combo %d\n%s %d" : "Fav Combo %d\nEmpty",slot,
            kind==dm_alias ? "Alias" : kind==dm_cpool ? "Pool" : kind==dm_auto ? "Autocombo" : "Combo",id);
    std::string tip=buf;
    
    if(any && kind==dm_normal && zq_combo_label(id)[0])
        tip+=std::string("\nLabel: ")+zq_combo_label(id);
        
    const FavPlaces p=fav_places();
    update_tooltip(x,y,p.x+col*p.size,p.y+row*p.size,p.size,p.size,&tip[0]);
}

#endif
