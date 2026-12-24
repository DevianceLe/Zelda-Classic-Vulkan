// The keys and right-click menus that 2.55's and 3.0's tile and combo pages have and 2.53's don't: a part of
// zq_tiles.cpp (it works on that file's pages), used only while such an interface is shown. What they do with the
// tiles and combos is in zq_page_tools.cpp.
//
// Written for the port (behavior from upstream ZQuest Classic 2.55/3.0, GPL; no jwin or Allegro code).

#ifndef ZQ_PAGE_KEYS_H
#define ZQ_PAGE_KEYS_H

#include "zcport/ui.h"

bool zq_pick_turns=false;               // the tile being picked is a combo's: R turns it
static bool page_pictured=false;        // the picture key is still down
static int combopage_animate=1;

void draw_tile_list_window();
void draw_combo_list_window();
void show_blank_tile(int t);
void do_convert_tile(int tile, int tile2, int cs, bool rect_sel, bool fourbit, bool shift, bool alt, bool ask=true);
int advpaste(int tile, int tile2, int copy);
void zq_snapshot_name(char *buf);               // zq_misc.cpp
void zq_draw_with_combo(int combo, int cset);   // zquest.cpp

static bool page_shift() { return key[KEY_LSHIFT] || key[KEY_RSHIFT]; }
static bool page_ctrl() { return key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL]; }
static bool page_alt() { return key[KEY_ALT] || key[KEY_ALTGR]; }

// Both pages' variables, as select_tile(), combo_screen() and select_combo_2() keep them.
struct TilePage
{
    int &tile, &tile2, &copy, &copycnt;
    bool &rect_sel;
    int &flip, &cs;
    const int &first;
    const int type;                     // 0: the tile page itself, else a tile is picked
    const bool edit_cs;
};

struct ComboPage
{
    int &tile, &tile2, &copy, &copycnt, &cs, &done;
    const bool pick;
    
    int low() const { return zc_min(tile,tile2); }
    int high() const { return zc_max(tile,tile2); }
};

// ---- a picker opened with a key held -----------------------------------------------------------------------
//
// As upstream's swatches: Ctrl opens the page where something was picked last (a tile or combo of another
// window too, so that several alike are set quickly), Alt takes the combo that is drawn with (with Shift only
// its CSet) without the page.

static bool pick_with(int mod) { return (zcui::pressed_mods() & mod) != 0; }

struct PickStart
{
    int &value, &cs;
    const int old_value, old_cs;
    int (&last)[2];
    bool jumped;
    
    PickStart(int &v, int &c, int (&l)[2], bool with_cs, bool picks=true) : value(v), cs(c), old_value(v), old_cs(c), last(l), jumped(false)
    {
        if(!picks || !zq_opt_on() || !(page_ctrl() || pick_with(zcui::HELD_CTRL)) || last[0]<0)
            return;
            
        jumped=true;
        value=last[0];
        
        if(with_cs)
            cs=last[1];
    }
    
    int end(int picked)
    {
        if(picked>0)
        {
            last[0]=value;
            last[1]=cs;
        }
        else if(jumped)
        {
            value=old_value;
            cs=old_cs;
        }
        
        return picked;
    }
};

static int last_tile_picked[2]={ -1, 0 }, last_combo_picked[2]={ -1, 0 };

static bool pick_drawn_combo(int &combo, int &cs)
{
    if(!zq_opt_on() || !(page_alt() || pick_with(zcui::HELD_ALT)))
        return false;
        
    if(!page_shift() && !pick_with(zcui::HELD_SHIFT))
        combo=Combo;
        
    cs=CSet;
    return true;
}

// ---- menus: each entry leaves its number --------------------------------------------------------------------

static int page_choice=-1;

template<int N> static int page_entry()
{
    page_choice=N;
    return D_O_K;
}

static int page_menu(MENU *menu)
{
    page_choice=-1;
    popup_menu(menu,gui_mouse_x(),gui_mouse_y());
    return page_choice;
}

static void page_entry_on(MENU *menu, int (*entry)(), bool on)
{
    for(; menu->text; ++menu)
        if(menu->proc==entry)
            menu->flags=on ? 0 : D_DISABLED;
}

// ---- the title bar ------------------------------------------------------------------------------------------

// The "?" beside the window's X: the page's keys.
static void page_help_button()
{
    if(!is_large || !zq_opt_on())
        return;
        
    const int w=320*2, h=240*2, x=(zq_screen_w-w-12)/2, y=(zq_screen_h-h-25-6)/2;
    draw_text_button(screen,x+w+12-39,y+5,16,14,"?",jwin_pal[jcBOXFG],jwin_pal[jcBOX],0,true);
}

static bool page_help_clicked()
{
    if(!is_large || !zq_opt_on())
        return false;
        
    const int w=320*2, h=240*2, x=(zq_screen_w-w-12)/2+w+12-39, y=(zq_screen_h-h-25-6)/2+5;
    
    if(!isinRect(gui_mouse_x(),gui_mouse_y(),x,y,x+15,y+13))
        return false;
        
    const bool on=do_text_button(x,y,16,14,"?",jwin_pal[jcBOXFG],jwin_pal[jcBOX],true);
    page_help_button();
    return on;
}

// ---- the tile page ------------------------------------------------------------------------------------------

static const char *tile_page_title()
{
    switch(zq_opt_on() ? show_only_unused_tiles&3 : 0)
    {
    case 1:
        return "Select Tile (Hiding Used Tiles)";
        
    case 2:
        return "Select Tile (Hiding Unused Tiles)";
        
    case 3:
        return "Select Tile (Hiding Both)";
    }
    
    return "Select Tile";
}

// The page as a picture, with every tile on it, beside ZQuest's other pictures.
static void tile_page_picture(int first, int cs)
{
    char name[200];
    PALETTE pal;
    BITMAP *pic=create_bitmap_ex(8,16*TILES_PER_ROW,16*TILE_ROWS_PER_PAGE);
    clear_bitmap(pic);
    
    for(int i=0; i<TILES_PER_PAGE && first+i<zq_tile_limit(); ++i)
        overtile16(pic,first+i,i%TILES_PER_ROW*16,i/TILES_PER_ROW*16,cs,0);
        
    get_palette(pal);
    zq_snapshot_name(name);
    save_bitmap(name,pic,pal);
    destroy_bitmap(pic);
}

// true: the key has done something of 2.55's and 3.0's. false: it is 2.53's.
static bool newer_tile_key(int k, TilePage &p)
{
    if(!zq_opt_on())
        return false;
        
    const bool shift=page_shift(), ctrl=page_ctrl(), alt=page_alt();
    
    switch(k)
    {
    case KEY_F1:
        zq_page_keys(p.type==0 ? ZQ_KEYS_TILES : ZQ_KEYS_PICK_TILE);
        return true;
        
    case KEY_Z:
    case KEY_F12:
        if(!page_pictured)
            tile_page_picture(p.first,p.cs);
            
        page_pictured=true;
        return true;
        
    case KEY_EQUALS:
    case KEY_PLUS_PAD:
    case KEY_MINUS:
    case KEY_MINUS_PAD:
        if(ctrl || alt)
            return false;
            
        if(p.edit_cs)                   // (14 and 15 are ZQuest's own colors)
        {
            const bool up=k==KEY_EQUALS || k==KEY_PLUS_PAD;
            p.cs=up ? (p.cs<13 ? p.cs+1 : 0) : (p.cs>0 ? zc_min(p.cs-1,13) : 13);
        }
        
        return true;
        
    case KEY_8:
    case KEY_8_PAD:
        show_only_unused_tiles^=8;
        return true;
        
    case KEY_U:
        if(!ctrl)
            return false;
            
        // the used ones hidden, then the unused ones, then neither
        show_only_unused_tiles=(show_only_unused_tiles&~3)|((show_only_unused_tiles&3)==0 ? 1 : (show_only_unused_tiles&3)==1 ? 2 : 0);
        draw_tile_list_window();
        return true;
        
    case KEY_UP:
    case KEY_DOWN:
    case KEY_LEFT:
    case KEY_RIGHT:
        if(!alt)
            return false;
            
        if(p.rect_sel || tile_row(p.tile)==tile_row(p.tile2) ||
                (zc_min(p.tile,p.tile2)%TILES_PER_ROW==0 && (zc_max(p.tile,p.tile2)+1)%TILES_PER_ROW==0))
        {
            const int by=shift ? 8 : 1;
            zq_tiles_slide(p.tile,p.tile2,k==KEY_LEFT ? -by : k==KEY_RIGHT ? by : 0,k==KEY_UP ? -by : k==KEY_DOWN ? by : 0,ctrl);
        }
        
        return true;
        
    case KEY_R:
        if(p.type!=1 || ctrl)
            return false;
            
        if(zq_pick_turns)
            p.flip=rotate_value(p.flip);
            
        return true;
    }
    
    if(p.type!=0)
        return false;
        
    switch(k)
    {
    case KEY_DEL:
        if(!shift)
            return false;
            
    // fallthrough
    case KEY_I:
        zq_tiles_insert(p.tile,p.tile2,p.copy,p.copycnt,p.rect_sel,shift);
        return true;
        
    case KEY_F:
        zq_tiles_fill(p.tile,p.tile2,p.copy,p.copycnt,p.rect_sel,ctrl);
        return true;
        
    case KEY_O:
        zq_tiles_overlay(p.tile,p.tile2,p.copy,p.copycnt,p.rect_sel,p.cs,ctrl,shift,key[KEY_ALT] || key[KEY_ALTGR]);
        return true;
        
    case KEY_S:
        zq_tiles_save(p.tile,p.tile2,p.rect_sel);
        return true;
        
    case KEY_L:
        zq_tiles_load(zc_min(p.tile,p.tile2));
        return true;
    }
    
    return false;
}

static int hide_8bit_marks()
{
    show_only_unused_tiles^=8;
    return D_O_K;
}

static int hide_only_used()
{
    show_only_unused_tiles=(show_only_unused_tiles&~2)^1;
    return D_O_K;
}

static int hide_only_unused()
{
    show_only_unused_tiles=(show_only_unused_tiles&~1)^2;
    return D_O_K;
}

// The tile page's right-click menu, and what is chosen in it.
static void newer_tile_menu(TilePage &p)
{
    enum { COPY, PASTE, MOVE, CLEAR, REFERENCE, EDIT, GRAB, SCALE, TURN, BITS4, BITS8, BLANK, OVERLAY, FLIP_H, FLIP_V, COMBOS, INSERT, REMOVE };
    
    static MENU depth_menu[]=
    {
        { (char *)"4-bit",              page_entry<BITS4>,     NULL, 0, NULL },
        { (char *)"8-bit",              page_entry<BITS8>,     NULL, 0, NULL },
        { NULL,                         NULL,                  NULL, 0, NULL }
    };
    
    static MENU hide_menu[]=
    {
        { (char *)"Hide Used",          hide_only_used,        NULL, 0, NULL },
        { (char *)"Hide Unused",        hide_only_unused,      NULL, 0, NULL },
        { (char *)"Hide Blank",         hide_blank,            NULL, 0, NULL },
        { (char *)"Hide 8-bit Marker",  hide_8bit_marks,       NULL, 0, NULL },
        { NULL,                         NULL,                  NULL, 0, NULL }
    };
    
    static MENU menu[]=
    {
        { (char *)"Copy",               page_entry<COPY>,      NULL, 0, NULL },
        { (char *)"Paste",              page_entry<PASTE>,     NULL, 0, NULL },
        { (char *)"Move",               page_entry<MOVE>,      NULL, 0, NULL },
        { (char *)"Clear",              page_entry<CLEAR>,     NULL, 0, NULL },
        { (char *)"Set as Reference",   page_entry<REFERENCE>, NULL, 0, NULL },
        { (char *)"",                   NULL,                  NULL, 0, NULL },
        { (char *)"Edit",               page_entry<EDIT>,      NULL, 0, NULL },
        { (char *)"Grab",               page_entry<GRAB>,      NULL, 0, NULL },
        { (char *)"Scale...",           page_entry<SCALE>,     NULL, 0, NULL },
        { (char *)"Angular Rotation...",page_entry<TURN>,      NULL, 0, NULL },
        { (char *)"Color Depth\t ",     NULL,                  depth_menu, 0, NULL },
        { (char *)"",                   NULL,                  NULL, 0, NULL },
        { (char *)"Blank?",             page_entry<BLANK>,     NULL, 0, NULL },
        { (char *)"",                   NULL,                  NULL, 0, NULL },
        { (char *)"View\t ",            NULL,                  hide_menu, 0, NULL },
        { (char *)"Overlay",            page_entry<OVERLAY>,   NULL, 0, NULL },
        { (char *)"H-Flip",             page_entry<FLIP_H>,    NULL, 0, NULL },
        { (char *)"V-Flip",             page_entry<FLIP_V>,    NULL, 0, NULL },
        { (char *)"Create Combos",      page_entry<COMBOS>,    NULL, 0, NULL },
        { (char *)"Insert...",          page_entry<INSERT>,    NULL, 0, NULL },
        { (char *)"Remove...",          page_entry<REMOVE>,    NULL, 0, NULL },
        { NULL,                         NULL,                  NULL, 0, NULL }
    };
    
    const int low=zc_min(p.tile,p.tile2), high=zc_max(p.tile,p.tile2), hidden=show_only_unused_tiles;
    const bool eight=newtilebuf[p.tile].format==tf8Bit;
    page_entry_on(menu,page_entry<PASTE>,p.copy!=-1);
    page_entry_on(menu,page_entry<MOVE>,p.copy!=-1 && p.copy!=low);
    page_entry_on(menu,page_entry<OVERLAY>,p.copy!=-1);
    depth_menu[0].flags=eight ? 0 : D_SELECTED;
    depth_menu[1].flags=eight ? D_SELECTED : 0;
    
    for(int i=0; i<4; ++i)
        hide_menu[i].flags=hidden&(1<<i) ? D_SELECTED : 0;
        
    switch(page_menu(menu))
    {
    case COPY:
        p.copy=low;
        p.copycnt=high-low+1;
        break;
        
    case PASTE:
    case MOVE:
        copy_tiles(p.tile,p.tile2,p.copy,p.copycnt,p.rect_sel,page_choice==MOVE);
        break;
        
    case CLEAR:
        delete_tiles(p.tile,p.tile2,p.rect_sel);
        break;
        
    case REFERENCE:
        zq_reference_tile=p.tile;
        break;
        
    case EDIT:
        edit_tile(p.tile,p.flip,p.cs);
        draw_tile_list_window();
        break;
        
    case GRAB:
        grab_tile(p.tile,p.cs);
        draw_tile_list_window();
        position_mouse_z(0);
        break;
        
    case SCALE:
        zq_tiles_scale(p.tile,p.tile2,p.cs);
        break;
        
    case TURN:
        zq_tiles_turn(p.tile,p.tile2,p.cs);
        break;
        
    case BITS4:
    case BITS8:
        do_convert_tile(p.tile,p.tile2,p.cs,p.rect_sel,page_choice==BITS4,false,false,false);
        register_blank_tiles();
        break;
        
    case BLANK:
        show_blank_tile(p.tile);
        break;
        
    case OVERLAY:
        zq_tiles_overlay(p.tile,p.tile2,p.copy,p.copycnt,p.rect_sel,p.cs,false,false,key[KEY_ALT] || key[KEY_ALTGR]);
        break;
        
    case FLIP_H:
    case FLIP_V:
        go_tiles();
        normalize(p.tile,p.tile2,p.rect_sel,page_choice==FLIP_H ? 1 : 2);
        saved=false;
        break;
        
    case COMBOS:
        if(p.rect_sel)
        {
            const int left=zc_min(tile_col(low),tile_col(high));
            make_combos_rect(tile_row(low),left,tile_row(high)-tile_row(low)+1,abs(tile_col(low)-tile_col(high))+1,p.cs);
        }
        else
            make_combos(low,high,p.cs);
            
        break;
        
    case INSERT:
    case REMOVE:
        zq_tiles_insert(p.tile,p.tile2,p.copy,p.copycnt,p.rect_sel,page_choice==REMOVE);
        break;
    }
    
    if((hidden^show_only_unused_tiles)&3)
        draw_tile_list_window();
        
    clear_keybuf();
}

// ---- the combo pages ----------------------------------------------------------------------------------------

static void combo_page_changed()
{
    setup_combo_animations();
    setup_combo_animations2();
    saved=false;
}

// The copied combos change places with those from the selection on.
static void swap_combos(int &tile, int &tile2, int &copy, int copycnt)
{
    tile=tile2=zc_min(tile,tile2);
    
    if(copy>=0 && tile!=copy)
    {
        go_combos();
        
        // (not past the last combo)
        for(int i=0; i<copycnt && zc_max(copy,tile)+i<MAXCOMBOS; i++)
        {
            zc_swap(combobuf[copy+i],combobuf[tile+i]);
            zq255_combo_swap(copy+i, tile+i);
        }
        
        combo_page_changed();
    }
    
    copy=-1;
}

// Blank combos before the selected ones, as many as those are, or the selected ones taken out.
static bool insert_combos(int &tile, int &tile2, int &copy, int &copycnt, bool remove)
{
    // rev.1509; Can now insert/remove all selected combos
    int z=tile;
    int numSelected = abs(tile-tile2) + 1;
    bool done=false;
    char buf[64];
    tile=zc_min(tile,tile2);
    tile2=MAXCOMBOS;
    copy = tile + numSelected; // copy=tile+1;
    copycnt = MAXCOMBOS-tile-numSelected; // copycnt=MAXCOMBOS-tile;
    
    if(remove)
    {
        if(numSelected>1)
            sprintf(buf,"Remove combos %d - %d?",tile, copy-1);
        else
            sprintf(buf,"Remove combo %d?",tile);
            
        if(jwin_alert("Confirm Remove",buf,"This will offset all of the combos that follow!",NULL,"&Yes","&No",'y','n',lfont)==1)
        {
            move_combos(tile,tile2,copy, copycnt);
            done=true;
        }
    }
    else
    {
        if(numSelected>1)
            sprintf(buf,"Insert %d blank combos?",numSelected);
        else
            sprintf(buf,"Insert a blank combo?");
            
        if(jwin_alert("Confirm Insert",buf,"This will offset all of the combos that follow!",NULL,"&Yes","&No",'y','n',lfont)==1)
        {
            move_combos(copy,tile2,tile, copycnt);
            done=true;
        }
    }
    
    copy=-1;
    tile2=tile=z;
    
    if(done)
        saved=false;
        
    return done;
}

static bool delete_combos(int &tile, int &tile2)
{
    char buf[40];
    
    if(tile==tile2)
    {
        sprintf(buf,"Delete combo %d?",tile);
    }
    else
    {
        sprintf(buf,"Delete combos %d-%d?",zc_min(tile,tile2),zc_max(tile,tile2));
    }
    
    if(jwin_alert("Confirm Delete",buf,NULL,NULL,"&Yes","&No",'y','n',lfont)!=1)
        return false;
        
    go_combos();
    
    for(int i=zc_min(tile,tile2); i<=zc_max(tile,tile2); i++)
    {
        clear_combo(i);
        zq255_combo_clear(i);
    }
    
    tile=tile2=zc_min(tile,tile2);
    combo_page_changed();
    return true;
}

// Advanced Paste: a newer quest's window has all its combos' parts, 2.53's has six.
static bool paste_combo_parts(ComboPage &p)
{
    if(p.copy==-1)
        return false;
        
    bool done;
    
    if(zq255_quest_is_newer())
        done=zq_combos_paste_parts(p.low(),p.high(),p.copy);
    else
    {
        go_combos();
        done=advpaste(p.tile,p.tile2,p.copy)==1;
        
        if(done)
            saved=false;
    }
    
    if(done)
        p.copy=-1;
        
    return true;
}

static bool newer_combo_key(int k, ComboPage &p)
{
    const bool newer_ui=zq_opt_on(), shift=page_shift(), ctrl=page_ctrl();
    
    // (a newer quest's combos have quarters with an effect, which turn along in every interface)
    if(!p.pick && (newer_ui || zq255_quest_is_newer()) && (k==KEY_H || (k==KEY_V && p.copy==-1 && !ctrl)))
    {
        zq_combos_flip(p.low(),p.high(),k==KEY_H ? ZQC_FLIP_H : ZQC_FLIP_V);
        return true;
    }
    
    if(!p.pick && ctrl && k==KEY_V && zq255_quest_is_newer())
        return paste_combo_parts(p);
        
    if(!newer_ui)
        return false;
        
    switch(k)
    {
    case KEY_F1:
        zq_page_keys(p.pick ? ZQ_KEYS_PICK_COMBO : ZQ_KEYS_COMBOS);
        return true;
        
    case KEY_EQUALS:
    case KEY_PLUS_PAD:
    case KEY_MINUS:
    case KEY_MINUS_PAD:
    {
        const bool up=k==KEY_EQUALS || k==KEY_PLUS_PAD;
        
        if(ctrl && !p.pick)
        {
            const int by=page_alt() ? (shift ? 10*TILES_PER_PAGE : TILES_PER_PAGE) : shift ? TILES_PER_ROW : 1;
            zq_combos_add_tile(p.low(),p.high(),up ? by : -by);
        }
        else
            p.cs=up ? (p.cs<13 ? p.cs+1 : 0) : (p.cs>0 ? zc_min(p.cs-1,13) : 13);
            
        return true;
    }
    
    case KEY_W:
        Flags^=cWALK;
        return true;
        
    case KEY_F:
        Flags^=cFLAGS;
        return true;
        
    case KEY_R:
        if(p.pick)
            return false;
            
        zq_combos_flip(p.low(),p.high(),ZQC_TURN);
        return true;
        
    case KEY_V:
        if(p.pick || !ctrl)
            return false;
            
        return paste_combo_parts(p);
    }
    
    return false;
}

// The combo page's right-click menu, and what is chosen in it.
static void newer_combo_menu(ComboPage &p)
{
    enum { COPY, PASTE, PARTS, MOVE, SWAP, CLEAR, SELECT, EDIT, INSERT, REMOVE, TILES, LOCATIONS };
    
    static MENU menu[]=
    {
        { (char *)"Copy",           page_entry<COPY>,      NULL, 0, NULL },
        { (char *)"Paste",          page_entry<PASTE>,     NULL, 0, NULL },
        { (char *)"Adv. Paste...",  page_entry<PARTS>,     NULL, 0, NULL },
        { (char *)"Move",           page_entry<MOVE>,      NULL, 0, NULL },
        { (char *)"Swap",           page_entry<SWAP>,      NULL, 0, NULL },
        { (char *)"Delete",         page_entry<CLEAR>,     NULL, 0, NULL },
        { (char *)"Select",         page_entry<SELECT>,    NULL, 0, NULL },
        { (char *)"",               NULL,                  NULL, 0, NULL },
        { (char *)"Edit",           page_entry<EDIT>,      NULL, 0, NULL },
        { (char *)"Insert...",      page_entry<INSERT>,    NULL, 0, NULL },
        { (char *)"Remove...",      page_entry<REMOVE>,    NULL, 0, NULL },
        { (char *)"",               NULL,                  NULL, 0, NULL },
        { (char *)"Open Tile Page", page_entry<TILES>,     NULL, 0, NULL },
        { (char *)"Locations",      page_entry<LOCATIONS>, NULL, 0, NULL },
        { NULL,                     NULL,                  NULL, 0, NULL }
    };
    
    const bool other=p.copy!=-1 && p.copy!=p.low();
    page_entry_on(menu,page_entry<PASTE>,p.copy!=-1);
    page_entry_on(menu,page_entry<PARTS>,p.copy!=-1);
    page_entry_on(menu,page_entry<MOVE>,other);
    page_entry_on(menu,page_entry<SWAP>,other);
    
    switch(page_menu(menu))
    {
    case COPY:
        go_combos();
        p.copy=p.low();
        p.copycnt=p.high()-p.low()+1;
        break;
        
    case PASTE:
        go_combos();
        copy_combos(p.tile,p.tile2,p.copy,p.copycnt,page_shift());
        combo_page_changed();
        break;
        
    case PARTS:
        paste_combo_parts(p);
        break;
        
    case MOVE:
        move_combos(p.tile,p.tile2,p.copy,p.copycnt);
        saved=false;
        break;
        
    case SWAP:
        swap_combos(p.tile,p.tile2,p.copy,p.copycnt);
        break;
        
    case CLEAR:
        delete_combos(p.tile,p.tile2);
        break;
        
    case SELECT:
        zq_draw_with_combo(p.tile,p.cs);
        onDrawingModeNormal();
        p.done=1;
        break;
        
    case EDIT:
        go_combos();
        edit_combo(p.tile,false,p.cs);
        setup_combo_animations();
        setup_combo_animations2();
        break;
        
    case INSERT:
    case REMOVE:
        insert_combos(p.tile,p.tile2,p.copy,p.copycnt,page_choice==REMOVE);
        break;
        
    case TILES:
    {
        int t=combobuf[p.tile].tile, f=0, c=p.cs;
        select_tile(t,f,0,c,true);
        reset_combo_animations();
        reset_combo_animations2();
        draw_combo_list_window();
        break;
    }
    
    case LOCATIONS:
    {
        int z = Combo;
        Combo = p.tile;
        onComboLocationReport();
        Combo = z;
        break;
    }
    }
    
    clear_keybuf();
}

// The box that has a page's combos move or stand still.
static void draw_animate_box(BITMAP *dest, int yofs)
{
    if(!is_large || !zq_opt_on())
        return;
        
    draw_checkbox(dest,320,444+yofs,jwin_pal[jcTEXTBG],jwin_pal[jcTEXTFG],combopage_animate!=0);
    textprintf_ex(dest,lfont_l,320+14,442+yofs,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"Animate");
}

static bool click_animate_box(int x, int y, int yofs)
{
    if(!is_large || !zq_opt_on() || !isinRect(x,y,320,440+yofs,320+70,440+yofs+15))
        return false;
        
    combopage_animate=!combopage_animate;
    set_config_int("zquest","combopage_animate",combopage_animate);
    return true;
}

static bool combos_move()
{
    return zq_opt_on() && combopage_animate!=0;
}

// A combo on a page: moving, and with the solid quarters and flags that are switched on.
static void draw_page_combo(BITMAP *dest, int c, int cs)
{
    if(c>=MAXCOMBOS || !zq_opt_on())
    {
        draw_combo(dest,0,0,c,cs);
        return;
    }
    
    const tile_id t=combobuf[c].tile;
    
    if(combopage_animate)
        combobuf[c].tile=(tile_id)zq_combo_tile_now(c);
        
    put_combo(dest,0,0,c,cs,Flags&cWALK,0);
    combobuf[c].tile=t;
    
    if(Flags&cFLAGS)
        put_flags(dest,0,0,c,cs,cFLAGS,0);
}

static void page_help(TilePage &p)
{
    zq_page_keys(p.type==0 ? ZQ_KEYS_TILES : ZQ_KEYS_PICK_TILE);
    clear_keybuf();
}

static void page_help(ComboPage &p)
{
    zq_page_keys(p.pick ? ZQ_KEYS_PICK_COMBO : ZQ_KEYS_COMBOS);
    clear_keybuf();
}

#endif
