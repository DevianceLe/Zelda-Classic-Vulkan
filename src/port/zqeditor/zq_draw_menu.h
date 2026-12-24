// The brush of 2.55's and 3.0's interfaces, and the menu of the right button over the map (part of
// zquest.cpp, after its brush and fill menus). 2.53's interface keeps its own menu.
//
// AutoBrush: dragging over the combo columns sizes the brush by the combos dragged over, and picking a
// single combo makes it 1x1 again. With Alt held the size is for the next drawing only.
//
// Written for the port (behavior and labels from upstream ZQuest Classic 2.55/3.0, GPL; no jwin or
// Allegro code).

#ifndef ZQ_DRAW_MENU_H
#define ZQ_DRAW_MENU_H

// What the map's menu asks for: the numbers of 2.53's menu, and those only the newer ones have.
enum
{
    drawmSELECT, drawmSCROLL, drawmEDIT, drawmREPLACE=4, drawmFOLLOW=10, drawmEDITWARP, drawmNEWFFC=13, drawmPASTEFFC,
    drawmCOMBOPAGE=20, drawmTILEPAGE, drawmWARPBACK
};

// The screen the last warp left (zq_class.cpp); map -1: none yet.
extern int zq_warpback_map, zq_warpback_screen;

static bool can_warp_back()
{
    return zq_ui_profile_gen()>=0x300 && zq_warpback_map>=0 && zq_warpback_map<map_count
           && (zq_warpback_map!=Map.getCurrMap() || zq_warpback_screen!=Map.getCurrScr());
}

static void warp_back()
{
    const int map=Map.getCurrMap(), screen=Map.getCurrScr();
    Map.setCurrMap(zq_warpback_map);
    Map.setCurrScr(zq_warpback_screen);
    zq_warpback_map=map;
    zq_warpback_screen=screen;
}

static int toggle_autobrush()
{
    zq_opt.auto_brush=!zq_opt.auto_brush;
    set_config_int("zquest","autobrush",zq_opt.auto_brush);
    set_brush_width(1);
    set_brush_height(1);
    return D_O_K;
}

static int toggle_combobrush()
{
    ComboBrush=!ComboBrush;
    set_config_int("zquest","combo_brush",ComboBrush);
    return D_O_K;
}

static int toggle_floatbrush()
{
    FloatBrush=!FloatBrush;
    set_config_int("zquest","float_brush",FloatBrush);
    return D_O_K;
}

static MENU paste_screen_menu[] =
{
    { (char *)"Paste",              onPaste,          NULL, 0, NULL },
    { (char *)"Paste All",          onPasteAll,       NULL, 0, NULL },
    { (char *)"Paste to All",       onPasteToAll,     NULL, 0, NULL },
    { (char *)"Paste All to All",   onPasteAllToAll,  NULL, 0, NULL },
    { NULL,                         NULL,             NULL, 0, NULL }
};

// Pops the menu up and says what was picked, -1 for nothing or an entry that did its work itself.
// has_combo: the current layer has a screen here. warp: the tile warp under the pointer (4: random),
// or -1. ffc: the first slot that is free, or -1.
static int newer_draw_menu(int x, int y, bool has_combo, int warp, int ffc)
{
    const bool is30=zq_ui_profile_gen()>=0x300;
    const int no_combo=has_combo ? 0 : D_DISABLED;
    const int no_paste=Map.CanPaste() ? 0 : D_DISABLED;
    char follow[32], edit[32], new_ffc[32], paste_ffc[32];
    sprintf(follow,"Follow Tile Warp %c",warp>=4 ? 'R' : 'A'+(warp<0 ? 0 : warp));
    sprintf(edit,"Edit Tile Warp %c",warp>=4 ? 'R' : 'A'+(warp<0 ? 0 : warp));
    sprintf(new_ffc,"Edit New FFC %d",ffc+1);
    sprintf(paste_ffc,Map.getCopyFFC()>-1 ? "Paste FFC as FFC %d" : "Paste FFC",ffc+1);
    
    MENU brush[] =
    {
        { (char *)"AutoBrush",          toggle_autobrush,   NULL,              zq_opt.auto_brush ? D_SELECTED : 0, NULL },
        { (char *)"Brush Width\t ",     NULL,               brush_width_menu,  zq_opt.auto_brush ? D_DISABLED : 0, NULL },
        { (char *)"Brush Height\t ",    NULL,               brush_height_menu, zq_opt.auto_brush ? D_DISABLED : 0, NULL },
        { (char *)"ComboBrush",         toggle_combobrush,  NULL,              ComboBrush ? D_SELECTED : 0,        NULL },
        { (char *)"FloatBrush",         toggle_floatbrush,  NULL,              FloatBrush ? D_SELECTED : 0,        NULL },
        { NULL,                         NULL,               NULL,              0,                                  NULL }
    };
    MENU screen_menu[] =
    {
        { (char *)"Copy Screen",        onCopy,             NULL,              0,        NULL },
        { (char *)"Paste Screen\t ",    NULL,               paste_screen_menu, no_paste, NULL },
        { (char *)"...Advanced Paste\t ", NULL,             paste_menu,        no_paste, NULL },
        { (char *)"...Special Paste\t ", NULL,              paste_item_menu,   no_paste, NULL },
        { NULL,                         NULL,               NULL,              0,        NULL }
    };
    
    MENU menu[24];
    int id[24];
    int n=0;
    memset(menu,0,sizeof(menu));
    
    for(int i=0; i<24; ++i)
        id[i]=-1;
        
#define ADD_ENTRY(text_,child_,flags_,id_) (menu[n].text=(char *)(text_), menu[n].child=(child_), menu[n].flags=(flags_), id[n++]=(id_))
    ADD_ENTRY("Select Combo",NULL,no_combo,drawmSELECT);
    ADD_ENTRY("Scroll to Combo",NULL,no_combo,drawmSCROLL);
    ADD_ENTRY("Open Combo Page",NULL,no_combo,drawmCOMBOPAGE);
    
    if(is30)
        ADD_ENTRY("Open Tile Page",NULL,no_combo,drawmTILEPAGE);
        
    ADD_ENTRY("Edit Combo",NULL,no_combo,drawmEDIT);
    ADD_ENTRY("",NULL,0,-1);
    ADD_ENTRY("Replace All",NULL,0,drawmREPLACE);
    ADD_ENTRY("Draw Block\t ",draw_block_menu,0,-1);
    ADD_ENTRY("Brush Settings\t ",brush,0,-1);
    ADD_ENTRY("Set Fill Type\t ",fill_menu,0,-1);
    
    if(warp>-1 || can_warp_back())
        ADD_ENTRY("",NULL,0,-1);
        
    if(can_warp_back())
        ADD_ENTRY("Warp Back",NULL,0,drawmWARPBACK);
        
    if(warp>-1)
    {
        ADD_ENTRY(follow,NULL,0,drawmFOLLOW);
        ADD_ENTRY(edit,NULL,0,drawmEDITWARP);
    }
    
    if(ffc>-1)
    {
        ADD_ENTRY("",NULL,0,-1);
        ADD_ENTRY(new_ffc,NULL,0,drawmNEWFFC);
        ADD_ENTRY(paste_ffc,NULL,Map.getCopyFFC()>-1 ? 0 : D_DISABLED,drawmPASTEFFC);
    }
    
    ADD_ENTRY("",NULL,0,-1);
    ADD_ENTRY("Screen\t ",screen_menu,0,-1);
#undef ADD_ENTRY
    const int m=popup_menu(menu,x,y);
    return m>=0 && m<n ? id[m] : -1;
}

#endif
