// What the hotkeys of 2.55 and 3.0 run that no menu entry does (zq_hotkeys.h), as interface actions:
// 2.53's keys do several of these by the Shift, Ctrl and Alt held, there each has a hotkey of its own.
// A part of zquest.cpp, which includes it once (after the functions it calls).
//
// Written for the port (ported logic from upstream ZQuest Classic: src/zq/zq_hotkey.cpp and
// zquest.cpp, GPL).

#ifndef ZQ_KEY_COMMANDS_H
#define ZQ_KEY_COMMANDS_H

#include <string>

#include "port/zqeditor/zq_ask.h"
#include "port/zqeditor/zq_compile_proc.h"

int onIncreaseFlag();                       // zq_misc.cpp
int onDecreaseFlag();
int onShowComboInfoCSet();
int zq_go_back();                           // port/zqeditor/zq_undo.cpp
int zq_go_forward();
bool zq_can_go_back();
bool zq_can_go_forward();

namespace
{

// ---- the screen shown -----------------------------------------------------------------------------

template<int DIR, int WARP> int key_scroll_screen()
{
    const int before=Map.getCurrScr();
    Map.scroll(DIR, WARP);

    if(before!=Map.getCurrScr())
        memset(relational_tile_grid,(draw_mode==dm_relational?1:0),(11+(rtgyo*2))*(16+(rtgxo*2)));

    refresh(rALL);
    clear_keybuf();
    return D_O_K;
}

// ---- the combo lists --------------------------------------------------------------------------------

// by: how many combos on (negative: back)
void key_move_combos(int by)
{
    const bool alias=alias_list_mode();
    int &at=alias ? alias_listpos()[current_comboalist] : First[current_combolist];
    const size_and_pos &list=alias ? comboaliaslist[0] : combolist[0];
    const int most=zc_max((alias ? alias_list_max() : int(MAXCOMBOS))-list.w*list.h, 0);
    const int now=vbound(at+by, 0, most);

    if(now!=at)
    {
        at=now;
        clear_tooltip();
        refresh(rCOMBOS);
    }

    clear_keybuf();
}

int key_combo_row()
{
    return alias_list_mode() ? comboaliaslist[0].w : combolist[0].w;
}

int key_combo_page()
{
    return alias_list_mode() ? comboaliaslist[0].w*comboaliaslist[0].h : combolist[0].w*combolist[0].h;
}

int key_combos_up()        { key_move_combos(-key_combo_row()); return D_O_K; }
int key_combos_down()      { key_move_combos(key_combo_row()); return D_O_K; }
int key_combos_left()      { key_move_combos(-1); return D_O_K; }
int key_combos_right()     { key_move_combos(1); return D_O_K; }
int key_combos_page_up()   { key_move_combos(-key_combo_page()); return D_O_K; }
int key_combos_page_down() { key_move_combos(key_combo_page()); return D_O_K; }

// ---- the Small layout's panels ------------------------------------------------------------------------

template<int BY> int key_panel()
{
    if(!is_large)
    {
        menutype=wrap(menutype+BY,0,m_menucount-1);
        refresh(rMENU);
    }
    else
        turn_square_page(BY);

    return D_O_K;
}

// ---- CSets, layers and palettes -------------------------------------------------------------------------

template<int BY> int key_cset()
{
    if(draw_mode!=dm_alias)
    {
        CSet=wrap(CSet+BY,0,zq_last_cset());
        refresh(rCOMBOS+rMENU+rCOMBO);
    }
    else
        alias_cset_mod=wrap(alias_cset_mod+BY,0,zq_last_cset());

    return D_O_K;
}

template<int LAYER> int key_layer()
{
    // (upstream takes a layer the screen doesn't have too, and drawing then does nothing)
    if(LAYER==0 || Map.CurrScr()->layermap[LAYER-1]>0)
    {
        CurrentLayer=LAYER;
        refresh(rALL);
    }

    return D_O_K;
}

// Upstream's option "Disable Level Palette Shortcuts", which is on until the user turns it off: a key
// that changes the screen's palette is easily hit by mistake.
bool key_palettes_on()
{
    if(!get_config_int("zquest","dis_lpal_shortcut",1))
        return true;

    ZqAsk a;
    a.title="Level Palette Shortcuts";
    a.text="The keys that change the screen's level palette are turned off, as in every 2.55 and 3.0 ZQuest until they are wanted. "
           "Etc > Hotkeys... has the option too.";
    a.buttons.push_back("Turn Them On");
    a.buttons.push_back("Leave Them Off");

    if(zq_ask(a)==0)
    {
        set_config_int("zquest","dis_lpal_shortcut",0);
        flush_config_file();
    }

    return false;       // (this press only asked)
}

template<int PAL> int key_level_palette()
{
    if(!key_palettes_on())
        return D_O_K;

    saved=false;
    Map.setcolor(PAL);
    refresh(rSCRMAP);
    return D_O_K;
}

int key_palette_less()   { return key_palettes_on() ? onDecScrPal() : D_O_K; }
int key_palette_more()   { return key_palettes_on() ? onIncScrPal() : D_O_K; }
int key_palette_less16() { return key_palettes_on() ? onDecScrPal16() : D_O_K; }
int key_palette_more16() { return key_palettes_on() ? onIncScrPal16() : D_O_K; }

// ---- the rest ---------------------------------------------------------------------------------------------

int key_grid_color()
{
    GridColor=(GridColor+8)%16;
    return D_O_K;
}

int key_alias_origin()
{
    alias_origin=(alias_origin+1)%4;
    return D_O_K;
}

template<int BY> int key_autocombo_height()
{
    zq_autocombo_height_change(BY);
    return D_O_K;
}

// Etc > Take Screen Snapshot: the screen shown as it is in the map panel, without the panel's marks
// (with Ctrl held: with those of the View menu that are on), 256 by 176.
int key_screen_snapshot()
{
    const bool marks=key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL];
    char name[200];
    int num=0;

    do
    {
#ifdef ALLEGRO_MACOSX
        sprintf(name, "../../../zquest_screen%05d.%s", ++num, snapshotformat_str[SnapshotFormat][1]);
#else
        sprintf(name, "zquest_screen%05d.%s", ++num, snapshotformat_str[SnapshotFormat][1]);
#endif
    }
    while(num<99999 && exists(name));

    BITMAP *shot=create_bitmap_ex(8,256,176);

    if(!shot)
        return D_O_K;

    clear_bitmap(shot);
    Map.draw(shot, 0, 0, marks ? Flags : 0, -1, -1);
    PALETTE pal;
    get_palette(pal);
    const int scale=zq_opt_on() ? zq_opt.snapshot_scale : 1;

    if(BITMAP *big=scale>1 ? create_bitmap_ex(8,256*scale,176*scale) : NULL)
    {
        stretch_blit(shot,big,0,0,256,176,0,0,256*scale,176*scale);
        destroy_bitmap(shot);
        shot=big;
    }

    if(save_bitmap(name,shot,pal))
        zq_tell("Take Screen Snapshot", std::string("Could not write ")+name+".");

    destroy_bitmap(shot);
    return D_O_K;
}

// Media > ZC Forever (3.0's playZCForever): the song upstream ships as assets/zc/ZC_Forever_HD.mp3. It is
// theirs and doesn't come with this ZQuest; it plays when the file is put in that place.
int key_zc_forever()
{
    const std::string path = zq_program_dir() + "assets/zc/ZC_Forever_HD.mp3";

    if(!exists(path.c_str()))
    {
        zq_tell("ZC Forever", "The song comes with ZQuest Classic 3.0 and isn't part of this one. To play it here, copy that program's "
                              "assets/zc/ZC_Forever_HD.mp3 to:\n" + path);
        return D_O_K;
    }

    stopMusic();
    gme_track = 0;
    zcmusic = (ZCMUSIC*)zcmusic_load_file((char *)path.c_str());

    if(zcmusic != NULL)
    {
        etc_menu[8].flags = commands[cmdPlayTune].flags = 0;
        etc_menu[9].flags = D_SELECTED;
        commands[cmdPlayMusic].flags = 0;
        etc_menu[10].flags = commands[cmdChangeTrack].flags = D_DISABLED;
        zcmusic_play(zcmusic, midi_volume);
    }

    return D_O_K;
}

void add_key_commands()
{
    zq_ui_add_action("@flag_less", onDecreaseFlag, 0);
    zq_ui_add_action("@flag_more", onIncreaseFlag, 0);
    zq_ui_add_action("@reset_transparency", onResetTransparency, 0);
    zq_ui_add_action("@toggle_dark", onToggleDarkness, 0);
    zq_ui_add_action("@drawing_mode", onDrawingMode, 0);
    zq_ui_add_action("@goto_page", onGotoPage, 0);
    zq_ui_add_action("@combo_info", onShowComboInfoCSet, 0);
    zq_ui_add_action("@space_bar", onSpacebar, 0);
    zq_ui_add_action("@grid_color", key_grid_color, 0);
    zq_ui_add_action("@alias_origin", key_alias_origin, 0);
    zq_ui_add_action("@cset_less", key_cset<-1>, 0);
    zq_ui_add_action("@cset_more", key_cset<1>, 0);
    zq_ui_add_action("@palette_less", key_palette_less, 0);
    zq_ui_add_action("@palette_more", key_palette_more, 0);
    zq_ui_add_action("@palette_less16", key_palette_less16, 0);
    zq_ui_add_action("@palette_more16", key_palette_more16, 0);
    zq_ui_add_action("@screen_up", key_scroll_screen<up,0>, 0);
    zq_ui_add_action("@screen_down", key_scroll_screen<down,0>, 0);
    zq_ui_add_action("@screen_left", key_scroll_screen<left,0>, 0);
    zq_ui_add_action("@screen_right", key_scroll_screen<right,0>, 0);
    zq_ui_add_action("@warp_up", key_scroll_screen<up,1>, 0);
    zq_ui_add_action("@warp_down", key_scroll_screen<down,1>, 0);
    zq_ui_add_action("@warp_left", key_scroll_screen<left,1>, 0);
    zq_ui_add_action("@warp_right", key_scroll_screen<right,1>, 0);
    zq_ui_add_action("@combos_up", key_combos_up, 0);
    zq_ui_add_action("@combos_down", key_combos_down, 0);
    zq_ui_add_action("@combos_left", key_combos_left, 0);
    zq_ui_add_action("@combos_right", key_combos_right, 0);
    zq_ui_add_action("@combos_page_up", key_combos_page_up, 0);
    zq_ui_add_action("@combos_page_down", key_combos_page_down, 0);
    zq_ui_add_action("@panel_up", key_panel<-1>, 0);
    zq_ui_add_action("@panel_down", key_panel<1>, 0);
    zq_ui_add_action("@autocombo_lower", key_autocombo_height<-1>, 0);
    zq_ui_add_action("@autocombo_higher", key_autocombo_height<1>, 0);
    zq_ui_add_action("@go_back", zq_go_back, 0, NULL, zq_can_go_back);
    zq_ui_add_action("@go_forward", zq_go_forward, 0, NULL, zq_can_go_forward);
    zq_ui_add_action("@screen_snapshot", key_screen_snapshot, 0);
    zq_ui_add_action("@zc_forever", key_zc_forever, 0);
    zq_ui_add_action("@layer0", key_layer<0>, 0);
    zq_ui_add_action("@layer1", key_layer<1>, 0);
    zq_ui_add_action("@layer2", key_layer<2>, 0);
    zq_ui_add_action("@layer3", key_layer<3>, 0);
    zq_ui_add_action("@layer4", key_layer<4>, 0);
    zq_ui_add_action("@layer5", key_layer<5>, 0);
    zq_ui_add_action("@layer6", key_layer<6>, 0);
    zq_ui_add_action("@level_palette0", key_level_palette<0>, 0);
    zq_ui_add_action("@level_palette1", key_level_palette<1>, 0);
    zq_ui_add_action("@level_palette2", key_level_palette<2>, 0);
    zq_ui_add_action("@level_palette3", key_level_palette<3>, 0);
    zq_ui_add_action("@level_palette4", key_level_palette<4>, 0);
    zq_ui_add_action("@level_palette5", key_level_palette<5>, 0);
    zq_ui_add_action("@level_palette6", key_level_palette<6>, 0);
    zq_ui_add_action("@level_palette7", key_level_palette<7>, 0);
    zq_ui_add_action("@level_palette8", key_level_palette<8>, 0);
    zq_ui_add_action("@level_palette9", key_level_palette<9>, 0);
    zq_ui_add_action("@level_palette10", key_level_palette<10>, 0);
    zq_ui_add_action("@level_palette11", key_level_palette<11>, 0);
    zq_ui_add_action("@level_palette12", key_level_palette<12>, 0);
    zq_ui_add_action("@level_palette13", key_level_palette<13>, 0);
    zq_ui_add_action("@level_palette14", key_level_palette<14>, 0);
    zq_ui_add_action("@level_palette15", key_level_palette<15>, 0);
}

zq_ui_registrar key_commands_registrar(add_key_commands);

} // namespace

#endif
