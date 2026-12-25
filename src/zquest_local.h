// zquest_local.h: what the files of ZQuest's main program share among themselves (zquest.cpp and zquest_*.cpp).
// Nothing else includes it: zquest.h is what the rest of the editor sees.

#ifndef _ZQUEST_LOCAL_H_
#define _ZQUEST_LOCAL_H_


#define MIDI_TRACK_BUFFER_SIZE 50

#include "precompiled.h" //always first
#include "zq_page.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sstream>
#include <ctype.h>
#include <assert.h>
#include <time.h>
#include <chrono>
#include <vector>

#include "zcport/video_settings.h" // Etc > Video Settings, the fullscreen toggle
#include "parser/Compiler.h"
#include "zc_alleg.h"
#include "mem_debug.h"
#include "port/game/ui_dialogs.h"

#include <loadpng.h>
#include <jpgalleg.h>

#include "gui.h"
#include "load_gif.h"
#include "save_gif.h"
#include "editbox.h"
#include "zq_misc.h"
#include "zq_tiles.h"                                       // tile and combo code

#include "zquest.h"
#include "zquestdat.h"
#include "ffasm.h"
#include "port/zqeditor/zq_q255.h"
#include "port/zqeditor/zq_writers.h"
#include "port/zqeditor/zq_tile_refs.h"
#include "port/zqeditor/zq_exports.h"

// the following are used by both zelda.cc and zquest.cc
#include "zdefs.h"
#include "tiles.h"
#include "colors.h"
#include "qst.h"
#include "zsys.h"
#include "zcmusic.h"

#include "midi.h"
#include "sprite.h"
#include "items.h"
#include "fontsdat.h"
#include "jwinfsel.h"
#include "zq_class.h"
#include "subscr.h"
#include "zq_subscr.h"
#include "ffscript.h"
#include "EditboxNew.h"
#include "sfx.h"

#include "zq_custom.h" // custom items and guys
#include "zq_strings.h"

#include "zqscale.h"

#include "questReport.h"

#include "win32.h" //win32 fixes

#include "zq_init.h"
#include "zq_doors.h"
#include "zq_rules.h"
#include "zq_cset.h"

#ifdef _MSC_VER
#include <crtdbg.h>
#define stricmp _stricmp
#define unlink _unlink

#endif

#define zc_max(a,b)  ((a)>(b)?(a):(b))
#define zc_min(a,b)  ((a)<(b)?(a):(b))

#ifdef _MSC_VER
#if (_MSC_VER <= 1600)
#define snprintf _snprintf
#endif
#endif

#include "port/zqeditor/zq_ui_profile.h"     // the interface per build
#include "port/zqeditor/zq_quest_browser.h"
#include "port/zqeditor/zq_editor_help.h"
#include "port/zqeditor/zq_hotkeys.h"        // 2.55's and 3.0's hotkeys and favourite commands
#include "port/zqeditor/zq_flags.h"          // flags and combo types by the open quest's numbers and names
#include "port/zqeditor/zq_options.h"        // the options 2.55 and 3.0 have and 2.53 doesn't
#include "port/zqeditor/zq_lists.h"          // their list windows (items, enemies, DMaps...)
#include "port/zqeditor/zq_sounds.h"         // and their sounds and MIDIs
#include "port/zqeditor/zq_color_names.h"    // and the names of colors

#include "zq_files.h"

// ---- types


typedef struct map_and_screen
{
    int map;
    int screen;
} map_and_screen;

typedef int (*intF)();
typedef struct command_pair
{
    char name[80];
    int flags;
    intF command;
} command_pair;
// The buttons of 2.55's and 3.0's main screens, left of the drawing mode's: Compact or Expand, 3.0's zoom,
// and over the combo lists the one that merges their columns.
enum { lbCOMPACT, lbZOOM_IN, lbZOOM_OUT, lbMERGE, lbCOUNT };

// 3.0's pages of the aliases, pools and autocombos (port/zqeditor/zq_object_pages.h), in the interfaces of 2.55 and 3.0:
// from the menu where they were left, from the combo list at what is picked there. Closed with Done, that is drawn with.
enum { PAGES_ALIASES, PAGES_POOLS, PAGES_AUTOS };

enum {dm_normal, dm_relational, dm_dungeon, dm_alias, dm_cpool, dm_auto, dm_max};
enum { sqITEM, sqSTAIRS, sqARRIVAL, sqFLAGS, sqRETURN, sqENEMIES=sqRETURN+4, sqCOUNT };
struct SquarePlace
{
    int x, y, w, h;     // with its frame of 2 dots
    int cell, columns;  // 16 or 32; the enemies' columns
    bool beside;        // its numbers are beside it, not under it
};
struct CommandPlaces
{
    int x, y, columns, rows, w, h;      // w, h: a button's
};

// ---- variables (in zquest.cpp where nothing else is said)
extern bool cancelgetnum;
extern int tooltip_timer, tooltip_maxtimer, tooltip_current_combo, tooltip_current_ffc;
extern int mousecomboposition;
extern bool disable_saving, OverwriteProtection;
extern int scale_arg;
extern int sfx_voice[WAV_COUNT];
extern word compile_success_sample;
extern word compile_error_sample;
extern word compile_finish_sample;
extern word compile_audio_volume;
extern std::map<int, pair<string,string> > ffcmap;
extern std::vector<string> asffcscripts;
extern std::map<int, pair<string,string> > globalmap;
extern std::vector<string> asglobalscripts;
extern std::map<int, pair<string, string> > itemmap;
extern std::vector<string> asitemscripts;
extern int coord_timer, coord_frame;
extern int blackout_color, zq_screen_w, zq_screen_h;
extern int draw_mode;
extern size_and_pos minimap;
extern size_and_pos map_page_bar[9];
extern size_and_pos combolist[4];
extern size_and_pos combolistscrollers[4];
extern size_and_pos comboaliaslist[4];
extern size_and_pos comboalias_preview[4];
extern size_and_pos combo_preview;
extern size_and_pos combolist_window;
extern size_and_pos panel[9];
extern size_and_pos favorites_window;
extern size_and_pos favorites_list;
extern size_and_pos commands_window;
extern size_and_pos commands_list;
extern size_and_pos layer_panel;
extern size_and_pos tooltip_box;
extern size_and_pos tooltip_trigger;
extern int command_buttonwidth;
extern int command_buttonheight;
extern int layerpanel_buttonwidth;
extern int layerpanel_buttonheight;
extern int favorite_combos[MAXFAVORITECOMBOS];
extern int favorite_comboaliases[MAXFAVORITECOMBOALIASES];
extern int favorite_commands[MAXFAVORITECOMMANDS];
extern int mapscreen_x, mapscreen_y, mapscreensize, showedges, showallpanels;
extern int zq_combo_columns;
extern int zq_combo_cell;
extern int mouse_scroll_h;
extern int showxypos_x;
extern int showxypos_y;
extern int showxypos_w;
extern int showxypos_h;
extern int showxypos_color;
extern int showxypos_ffc;
extern bool showxypos_icon;
extern int showxypos_cursor_x;
extern int showxypos_cursor_y;
extern bool showxypos_cursor_icon;
extern bool showxypos_dummy;
extern bool close_button_quit;
extern bool canfill;
extern DATAFILE *zcdata, *fontsdata, *sfxdata;
extern MIDI *song;
extern FONT *nfont, *zfont, *z3font, *z3smallfont, *deffont, *lfont, *lfont_l, *pfont, *mfont, *ztfont, *sfont, *sfont2, *sfont3, *spfont, *ssfont1, *ssfont2, *ssfont3, *ssfont4, *gblafont, *goronfont, *zoranfont, *hylian1font, *hylian2font, *hylian3font, *hylian4font, *gboraclefont, *gboraclepfont, *dsphantomfont, *dsphantompfont;
extern BITMAP *menu1, *menu3, *mapscreenbmp, *tmp_scr, *screen2, *mouse_bmp[MOUSE_BMP_MAX][4], *icon_bmp[ICON_BMP_MAX][4], *select_bmp[2], *dmapbmp_small, *dmapbmp_large;
extern BITMAP *arrow_bmp[MAXARROWS], *brushbmp, *brushscreen, *tooltipbmp;
extern byte *colordata, *trashbuf;
extern itemdata *itemsbuf;
extern wpndata *wpnsbuf;
extern comboclass *combo_class_buf;
extern guydata *guysbuf;
extern item_drop_object item_drop_sets[MAXITEMDROPSETS];
extern PALETTE RAMpal;
extern midi_info Midi_Info;
extern bool zq_showpal;
extern bool combo_cols;
extern bool is_large;
extern byte BMM;
extern BITMAP *hw_screen, *scrtmp;
extern ffscript *ffscripts[NUMSCRIPTFFC];
extern ffscript *itemscripts[NUMSCRIPTITEM];
extern ffscript *globalscripts[NUMSCRIPTGLOBAL];
extern std::string zScript;
extern char zScriptBytes[512];
extern SAMPLE customsfxdata[WAV_COUNT];
extern unsigned char customsfxflag[WAV_COUNT>>3];
extern int sfxdat;
extern zinitdata zinit;
extern map_and_screen map_page[9];
extern int Flip, Combo, CSet, First[4], current_combolist, current_comboalist, current_mappage;
extern int Flags, Flag, menutype;
extern int MouseScroll, SavePaths, CycleOn, ShowGrid, GridColor, TileProtection, InvalidStatic, UseSmall, RulesetDialog, EnableTooltips, ShowFFScripts, ShowSquares, ShowInfo;
extern int FlashWarpSquare, FlashWarpClk;
extern bool Vsync, ShowFPS;
extern int ComboBrush;
extern int ComboBrushPause;
extern int FloatBrush;
extern int OpenLastQuest;
extern int ShowMisalignments;
extern int AnimationOn;
extern int AutoBackupRetention;
extern int AutoSaveInterval;
extern int UncompressedAutoSaves;
extern int KeyboardRepeatDelay;
extern int KeyboardRepeatRate;
extern time_t auto_save_time_start, auto_save_time_current;
extern int AutoSaveRetention;
extern int BrushWidth, BrushHeight;
extern bool quit, saved;
extern int LayerMaskInt[7];
extern int CurrentLayer;
extern int SnapshotFormat;
extern byte Color;
extern int jwin_pal[jcMAX];
extern combo_alias combo_aliases[MAXCOMBOALIASES];
extern int combo_apos;
extern int combo_alistpos[4];
extern int combo_pool_pos, combo_auto_pos;
extern int combo_pool_listpos[4];
extern int combo_auto_listpos[4];
extern int alias_origin;
extern int alias_cset_mod;
extern int fill_type;
extern char *filepath, *temppath, *midipath, *datapath, *imagepath, *tmusicpath, *last_timed_save;
extern string helpstr;
extern ZCMUSIC *zcmusic;
extern int midi_volume;
extern int prv_mode;
extern int prv_twon;
extern int ff_combo;
extern volatile int lastfps;
extern zquestheader header;
extern byte quest_rules[QUESTRULES_SIZE];
extern word map_count;
extern miscQdata misc;
extern std::vector<mapscr> TheMaps;
extern dmap *DMaps;
extern MsgStr *MsgStrings;
extern zctune *customtunes;
extern ZCHEATS zcheats;
extern char palnames[MAXLEVELS][17];
extern int gme_track;
extern bool gotoless_not_equal;
extern MENU file_menu[];    // zquest_menus.cpp
extern MENU maps_menu[];    // zquest_menus.cpp
extern MENU defs_menu[];    // zquest_menus.cpp
extern MENU paste_menu[];    // zquest_menus.cpp
extern MENU paste_item_menu[];    // zquest_menus.cpp
extern MENU edit_menu[];    // zquest_menus.cpp
extern MENU drawing_mode_menu[];    // zquest_menus.cpp
extern MENU tool_menu[];    // zquest_menus.cpp
extern MENU view_menu[];    // zquest_menus.cpp
extern MENU data_menu[];    // zquest_menus.cpp
extern MENU etc_menu[];    // zquest_menus.cpp
extern int zqwin_scale;
extern int fullscreen;    // zquest_menus.cpp
extern int ShowFFCs, ActiveLayerHighlight;    // zquest_menus.cpp
extern bool NoHighlightLayer0;    // zquest_menus.cpp
extern byte ViewLayer2BG, ViewLayer3BG;    // zquest_menus.cpp
extern int zq_view_highlight, zq_view_dither;   // zq_class.cpp
extern DIALOG dialogs[];    // zquest_menus.cpp
extern DIALOG getnum_dlg[];    // zquest_menus.cpp
extern DIALOG options_dlg[];    // zquest_menus.cpp
extern const char *dm_names[dm_max];    // zquest_menus.cpp
extern const int ZQ_MAXCOMBOPOOLS, ZQ_MAXAUTOCOMBOS;    // zquest_menus.cpp
extern int zq_autocombo_height;                 // Pancake and Complex Mountains' height
extern byte relational_tile_grid[11+(rtgyo*2)][16+(rtgxo*2)];    // zquest_menus.cpp
extern DIALOG change_track_dlg[];    // zquest_menus.cpp
extern BITMAP *pic;    // zquest_menus.cpp
extern BITMAP *bmap;    // zquest_menus.cpp
extern PALETTE picpal;    // zquest_menus.cpp
extern PALETTE mappal;    // zquest_menus.cpp
extern int picx, picy, mapx, mapy, pblack, pwhite;    // zquest_menus.cpp
extern double picscale, mapscale;    // zquest_menus.cpp
extern bool vp_showpal, vp_showsize, vp_center;    // zquest_menus.cpp
extern DIALOG loadmap_dlg[];    // zquest_draw.cpp
extern const char *dirstr[4];    // zquest_draw.cpp
extern bool autocombo_brush_dirty;    // zquest_draw.cpp
extern MENU brush_width_menu[];    // zquest_edit.cpp
extern MENU brush_height_menu[];    // zquest_edit.cpp
extern MENU fill_menu[];    // zquest_edit.cpp
extern int comboa_cnt;    // zquest_edit.cpp
extern int layer_cnt;    // zquest_edit.cpp
extern DIALOG clist_dlg[];    // zquest_edit.cpp
extern bool ffcombo_done;    // zquest_edit.cpp
extern DIALOG showpal_dlg[];    // zquest_screen.cpp
extern DIALOG csetfix_dlg[];    // zquest_screen.cpp
extern DIALOG template_dlg[];    // zquest_screen.cpp
extern DIALOG cpage_dlg[];    // zquest_screen.cpp
extern DIALOG secret_dlg[];    // zquest_screen.cpp
extern DIALOG under_dlg[];    // zquest_screen.cpp
extern DIALOG list_dlg[];    // zquest_screen.cpp
extern DIALOG ilist_dlg[];    // zquest_screen.cpp
extern DIALOG wlist_dlg[];    // zquest_screen.cpp
extern DIALOG rlist_dlg[];    // zquest_screen.cpp
extern item_struct bii[iMax+1];    // zquest_screen.cpp
extern int bii_cnt;    // zquest_screen.cpp
extern ListData sfx_list;    // zquest_screen.cpp
extern DIALOG scrdata_dlg[];    // zquest_screen.cpp
extern int number_list_size;    // zquest_screen.cpp
extern bool number_list_zero;    // zquest_screen.cpp
extern int dmap_list_size;    // zquest_screen.cpp
extern bool dmap_list_zero;    // zquest_screen.cpp
extern int shop_list_size;    // zquest_screen.cpp
extern int info_list_size;    // zquest_screen.cpp
extern ListData levelnum_list;    // zquest_screen.cpp
extern DIALOG screen_pal_dlg[];    // zquest_screen.cpp
extern DIALOG tp_dlg[];    // zquest_screen.cpp
extern bool small_dmap;    // zquest_screen.cpp
extern DIALOG dmapmaps_dlg[];    // zquest_dmaps.cpp
extern DIALOG editdmap_dlg[];    // zquest_dmaps.cpp
extern ListData dmap_list;    // zquest_dmaps.cpp
extern DIALOG selectdmap_dlg[];    // zquest_dmaps.cpp
extern DIALOG editmidi_dlg[];    // zquest_dmaps.cpp
extern DIALOG selectmidi_dlg[];    // zquest_dmaps.cpp
extern DIALOG editmusic_dlg[];    // zquest_dmaps.cpp
extern DIALOG selectmusic_dlg[];    // zquest_dmaps.cpp
extern DIALOG warp_dlg[];    // zquest_warps.cpp
extern DIALOG path_dlg[];    // zquest_warps.cpp
extern DIALOG editinfo_dlg[];    // zquest_warps.cpp
extern DIALOG editshop_dlg[];    // zquest_warps.cpp
extern DIALOG warpring_dlg[];    // zquest_warps.cpp
extern DIALOG pattern_dlg[];    // zquest_warps.cpp
extern DIALOG elist_dlg[];    // zquest_screen.cpp
extern DIALOG glist_dlg[];    // zquest_screen.cpp
extern DIALOG enemy_dlg[];    // zquest_screen.cpp
extern char author[65], title[65], password[32];    // zquest_screen.cpp
extern DIALOG header_dlg[];    // zquest_quest.cpp
extern DIALOG password_dlg[];    // zquest_quest.cpp
extern DIALOG cheats_dlg[];    // zquest_quest.cpp
extern DIALOG subscreen_type_dlg[];    // zquest_quest.cpp
extern combo_alias temp_aliases[MAXCOMBOALIASES];    // zquest_aliases.cpp
extern DIALOG orgcomboa_dlg[];    // zquest_aliases.cpp
extern DIALOG newcomboa_dlg[];    // zquest_aliases.cpp
extern DIALOG editcomboa_dlg[];    // zquest_aliases.cpp
extern int ffc_list_slots;    // zquest_aliases.cpp
extern char ffcombo_str_buf[32];    // zquest_aliases.cpp
extern char fflink_str_buf[32];    // zquest_aliases.cpp
extern BITMAP* ffcur;    // zquest_aliases.cpp
extern DIALOG ffcombo_sel_dlg[];    // zquest_scripts.cpp
extern DIALOG ffcombo_dlg[];    // zquest_scripts.cpp
extern DIALOG compile_dlg[];    // zquest_scripts.cpp
extern DIALOG assignscript_dlg[];    // zquest_scripts.cpp
extern DIALOG edit_zscript_dlg[];    // zquest_scripts.cpp
extern DIALOG ffscript_sel_dlg[];    // zquest_scripts.cpp
extern DIALOG itemscript_sel_dlg[];    // zquest_scripts.cpp
extern DIALOG gscript_sel_dlg[];    // zquest_scripts.cpp
extern DIALOG sfxlist_dlg[];    // zquest_quest.cpp
extern DIALOG sfx_edit_dlg[];    // zquest_quest.cpp
extern DIALOG mapstyles_dlg[];    // zquest_quest.cpp
extern DIALOG misccolors_dlg[];    // zquest_quest.cpp
extern DIALOG help_dlg[];    // zquest_quest.cpp
extern DIALOG layerdata_dlg[];    // zquest_screen.cpp
extern DIALOG autolayer_dlg[];    // zquest_screen.cpp
extern command_pair commands[cmdMAX];
extern int ShowScreenGrid, ShowRegionGrid, ShowCurScreenOutline;    // zquest_draw.cpp (a file it includes)
extern bool placing_flags;    // zquest_draw.cpp (a file it includes)

// ---- functions (likewise)
int layer_panel_button_y();
int onImport_ComboAlias();
int onExport_ComboAlias();
int onExport_Package();     // zq_package.cpp
void loadlvlpal(int level);
bool get_debug();
void link_lists(int *first, const size_and_pos *list, int &current, int selected);
bool layout_button(int b, size_and_pos &at, const char *&text);
void draw_layout_button(int b);
bool click_layout_buttons(int x, int y);
MENU linked_scrolling_entry();
void toggle_linked_scrolling();
bool zq255_screen_ffc_layer(int index, int ffc, int layer);     // port/zqeditor/zqw_maps.cpp
void zq255_screen_ffc_script_new(int index, int ffc);           // port/zqeditor/zqw_maps.cpp
bool zq255_quest_is_newer();
int zq_ffc_slots();      // (the FFCs a screen of the open quest can have: 32, or 128)
bool zq_edit_layers(int map, int screen);           // and 3.0's Layer Data and Undercombos windows
bool zq_edit_undercombos(int map, int screen);
int onSaveAs();
int onComboPools();    // zquest_menus.cpp
int onAutocombos();    // zquest_menus.cpp
int zq_object_pages(int kind, int at);
int zq255_map_version();                    // port/zqeditor/zqw_maps.cpp
void zq_audit_poll();
int onResetTransparency();    // zquest_menus.cpp
int onFullScreen();    // zquest_menus.cpp
int onToggleGrid();    // zquest_menus.cpp
int zq_ui_profile_gen();                        // port/zqeditor/zq_ui_profile.cpp
bool zq_newer_view();    // zquest_menus.cpp
void zq_history_poll();                         // port/zqeditor/zq_undo.cpp
void zq_log_start();                            // port/zqeditor/zq_log_window.cpp
void zq_log_poll();
int getnumber(const char *prompt,int initialval);    // zquest_menus.cpp
void update_freeform_combos();    // zquest_menus.cpp
bool layers_valid(mapscr *tempscr);    // zquest_menus.cpp
void fix_layers(mapscr *tempscr, bool showwarning);    // zquest_menus.cpp
int onOptions();    // zquest_menus.cpp
bool alias_list_mode();    // zquest_menus.cpp
int *alias_listpos();    // zquest_menus.cpp
int &alias_sel();    // zquest_menus.cpp
int zq_autocombo_default_height(int index);     // an autocombo's own (zq_autocombo_draw.cpp)
int alias_list_max();    // zquest_menus.cpp
bool zq_cpool_list_cell(int mode, int index, int &cid, int &cs, int &mark);
void zq_cpool_describe(int mode, int index, char *l1, char *l2, char *l3, int n);
void draw_cpool_list_cell(BITMAP *dest, int index, int x, int y);    // zquest_menus.cpp
int cpool_preview_combo(int *cset);    // zquest_menus.cpp
int cpool_preview_cset();    // zquest_menus.cpp
void cpool_preview_text(char *l1, char *l2, char *l3, int n);    // zquest_menus.cpp
void fix_drawing_mode_menu();    // zquest_menus.cpp
int onDrawingMode();    // zquest_menus.cpp
int onDrawingModeNormal();    // zquest_menus.cpp
int onDrawingModeRelational();    // zquest_menus.cpp
int onDrawingModeDungeon();    // zquest_menus.cpp
int onDrawingModeAlias();    // zquest_menus.cpp
int onReTemplate();    // zquest_menus.cpp
int onUndo();    // zquest_menus.cpp
int onRedo();    // zquest_menus.cpp
int onCopy();    // zquest_menus.cpp
int onPaste();    // zquest_menus.cpp
int onPasteAll();    // zquest_menus.cpp
int onPasteToAll();    // zquest_menus.cpp
int onPasteAllToAll();    // zquest_menus.cpp
int onPasteUnderCombo();    // zquest_menus.cpp
int onPasteSecretCombos();    // zquest_menus.cpp
int onPasteFFCombos();    // zquest_menus.cpp
int onPasteWarps();    // zquest_menus.cpp
int onPasteScreenData();    // zquest_menus.cpp
int onPasteWarpLocations();    // zquest_menus.cpp
int onPasteDoors();    // zquest_menus.cpp
int onPasteLayers();    // zquest_menus.cpp
int onPastePalette();    // zquest_menus.cpp
int onPasteRoom();    // zquest_menus.cpp
int onPasteGuy();    // zquest_menus.cpp
int onPasteEnemies();    // zquest_menus.cpp
int onDelete();    // zquest_menus.cpp
int onDeleteMap();    // zquest_menus.cpp
int onToggleDarkness();    // zquest_menus.cpp
int onIncMap();    // zquest_menus.cpp
int onDecMap();    // zquest_menus.cpp
int onDefault_Pals();    // zquest_menus.cpp
int onDefault_Combos();    // zquest_menus.cpp
int onDefault_Items();    // zquest_menus.cpp
int onDefault_Weapons();    // zquest_menus.cpp
int onDefault_Guys();    // zquest_menus.cpp
int onDefault_Tiles();    // zquest_menus.cpp
int onDefault_MapStyles();    // zquest_menus.cpp
bool lpal_keys_off();    // zquest_menus.cpp
int onLeft();    // zquest_menus.cpp
int onRight();    // zquest_menus.cpp
int onUp();    // zquest_menus.cpp
int onDown();    // zquest_menus.cpp
int onPgUp();    // zquest_menus.cpp
int onPgDn();    // zquest_menus.cpp
int onGotoPage();    // zquest_menus.cpp
bool getname(const char *prompt,const char *ext,EXT_LIST *list,const char *def,bool usefilename);    // zquest_menus.cpp
int changeTrack();    // zquest_menus.cpp
int playMusic();    // zquest_menus.cpp
int playTune1();    // zquest_menus.cpp
int stopMusic();    // zquest_menus.cpp
int onTemplates();    // zquest_menus.cpp
int onViewPic();    // zquest_draw.cpp
int onViewMap();    // zquest_draw.cpp
char *ticksstr(int tics);    // zquest_draw.cpp
int zq_autocombo_type(int index);
bool zq_autocombo_draw(int index, int screen, int pos, bool rclick, bool pressframe, std::string &why);
void zq_autocombo_command(int index, int screen, int pos, int cmd, int arg);
const char *favorite_look(int cmd, int *flags);    // zquest_draw.cpp
bool favorite_is_hotkey(int cmd, bool changing);    // zquest_draw.cpp
void refresh(int flags);    // zquest_draw.cpp
void update_combobrush();    // zquest_edit.cpp
bool zq_cpool_pick(int pool, int &cid, int &cs);
void draw(bool justcset);    // zquest_edit.cpp
void replace(int c);    // zquest_edit.cpp
void draw_block(int start,int w,int h);    // zquest_edit.cpp
void doflags();    // zquest_edit.cpp
bool zq_autocombo_height_change(int change);    // zquest_edit.cpp
bool zq_autocombo_height_key(int change);    // zquest_edit.cpp
void restore_mouse();    // zquest_edit.cpp
void open_object_pages(int kind, bool here);    // zquest_edit.cpp
void domouse();    // zquest_edit.cpp
int onShowPal();    // zquest_screen.cpp
int onCSetFix();    // zquest_screen.cpp
int onTemplate();    // zquest_screen.cpp
void questrev_help();    // zquest_screen.cpp
void questminrev_help();    // zquest_screen.cpp
int onSecretCombo();    // zquest_screen.cpp
int onUnderCombo();    // zquest_screen.cpp
void build_bii_list(bool usenone);    // zquest_screen.cpp
const char *itemlist(int index, int *list_size);    // zquest_screen.cpp
void initDI(int index);    // zquest_screen.cpp
void insertDI(int id, int index);    // zquest_screen.cpp
void deleteDI(int id, int index);    // zquest_screen.cpp
const char *DIlist(int index, int *list_size);    // zquest_screen.cpp
int select_data(const char *prompt,int index,const char *(proc)(int,int*), FONT *title_font, void (*copyFunc)(int, int));    // zquest_screen.cpp
int select_data(const char *prompt,int index,const char *(proc)(int,int*), const char *b1, const char *b2, FONT *title_font, void (*copyFunc)(int, int));    // zquest_screen.cpp
int onScrData();    // zquest_screen.cpp
const char *numberlist(int index, int *list_size);    // zquest_screen.cpp
const char *dmaplist(int index, int *list_size);    // zquest_screen.cpp
const char *gotomaplist(int index, int *list_size);    // zquest_screen.cpp
const char *midilist(int index, int *list_size);    // zquest_screen.cpp
const char *custommidilist(int index, int *list_size);    // zquest_screen.cpp
const char *enhancedmusiclist(int index, int *list_size);    // zquest_screen.cpp
const char *shoplist(int index, int *list_size);    // zquest_screen.cpp
const char *infolist(int index, int *list_size);    // zquest_screen.cpp
int onMapCount();    // zquest_screen.cpp
int onGotoMap();    // zquest_screen.cpp
int onFlags();    // zquest_screen.cpp
int onUsedCombos();    // zquest_screen.cpp
int onItem();    // zquest_screen.cpp
int onRType();    // zquest_screen.cpp
int onGuy();    // zquest_screen.cpp
int onString();    // zquest_screen.cpp
int onEndString();    // zquest_screen.cpp
int onCatchall();    // zquest_screen.cpp
int onScreenPalette();    // zquest_screen.cpp
int onDecScrPal();    // zquest_screen.cpp
int onIncScrPal();    // zquest_screen.cpp
int onDecScrPal16();    // zquest_screen.cpp
int onIncScrPal16();    // zquest_screen.cpp
int d_ndroplist_proc(int msg,DIALOG *d,int c);    // zquest_screen.cpp
int d_idroplist_proc(int msg,DIALOG *d,int c);    // zquest_screen.cpp
int d_nidroplist_proc(int msg,DIALOG *d,int c);    // zquest_screen.cpp
int onTriPieces();    // zquest_screen.cpp
int d_hexedit_proc(int msg,DIALOG *d,int c);    // zquest_dmaps.cpp
int xtoi(char *hexstr);    // zquest_dmaps.cpp
void drawdmap(int dmap);    // zquest_dmaps.cpp
void drawdmap_screen(int x, int y, int w, int h, int dmap);    // zquest_dmaps.cpp
int d_dropdmaplist_proc(int msg,DIALOG *d,int c);    // zquest_dmaps.cpp
int onDmaps();    // zquest_dmaps.cpp
int onMidis();    // zquest_dmaps.cpp
int onEnhancedMusic();    // zquest_dmaps.cpp
int onTileWarpIndex(int index);    // zquest_warps.cpp
int d_ticsedit_proc(int msg,DIALOG *d,int c);    // zquest_warps.cpp
int onTileWarp();    // zquest_warps.cpp
int onSideWarp();    // zquest_warps.cpp
int onPath();    // zquest_warps.cpp
int onInfoTypes();    // zquest_warps.cpp
int onShopTypes();    // zquest_warps.cpp
int onItemDropSets();    // zquest_warps.cpp
int onWarpRings();    // zquest_warps.cpp
int onPattern();    // zquest_warps.cpp
int efrontfacingtile(int id);    // zquest_screen.cpp
int onEnemies();    // zquest_screen.cpp
int onHeader();    // zquest_quest.cpp
int onCheats();    // zquest_quest.cpp
int onSubscreen();    // zquest_quest.cpp
int d_dummy_proc(int, DIALOG*, int);    // zquest_aliases.cpp
int d_maptile_proc(int msg, DIALOG *d, int);    // zquest_aliases.cpp
void draw_combo_alias_thumbnail(BITMAP *dest, combo_alias *combo, int x, int y, int size);    // zquest_aliases.cpp
int onEditComboAlias();    // zquest_aliases.cpp
int onSelectFFCombo();    // zquest_scripts.cpp
int onCompileScript();    // zquest_scripts.cpp
int onImportFFScript();    // zquest_scripts.cpp
int onImportItemScript();    // zquest_scripts.cpp
int onImportGScript();    // zquest_scripts.cpp
int onEditFFCombo(int ffcombo);    // zquest_scripts.cpp
void change_sfx(SAMPLE *sfx1, SAMPLE *sfx2);    // zquest_quest.cpp
int onSelectSFX();    // zquest_quest.cpp
int onMapStyles();    // zquest_quest.cpp
int onMiscColors();    // zquest_quest.cpp
void cycle_palette();    // zquest_quest.cpp
int onOldHelp();    // zquest_quest.cpp
int onHelp();    // zquest_quest.cpp
int onLayers();    // zquest_screen.cpp
void rebuild_trans_table();
int isFullScreen();
void custom_vsync();
void switch_out();
void switch_in();
int current_item(int item_type);
void animate_coords();
void do_animations();
void do_previewtext();
int d_nbmenu_proc(int msg,DIALOG *d,int c);
void zq_switch_layout(bool large);
int onZQVidMode();
int save_config_file();
int d_timer_proc(int msg, DIALOG *d, int c);
void update_tooltip(int x, int y, int trigger_x, int trigger_y, int trigger_w, int trigger_h, char *tipmsg);
void clear_tooltip();
bool square_column();    // zquest_draw.cpp (a file it includes)
bool square_place(int q, SquarePlace &p);    // zquest_draw.cpp (a file it includes)
int square_at(int x, int y);    // zquest_draw.cpp (a file it includes)
void turn_square_page(int by);    // zquest_draw.cpp (a file it includes)
bool click_square_button(int x, int y);    // zquest_draw.cpp (a file it includes)
bool on_square_panel(int x, int y);    // zquest_draw.cpp (a file it includes)
CommandPlaces command_places();    // zquest_draw.cpp (a file it includes)
int command_at(int x, int y);    // zquest_draw.cpp (a file it includes)
bool click_command_button(int x, int y);    // zquest_draw.cpp (a file it includes)
bool zq_view_many();    // zquest_draw.cpp (a file it includes)
double view_scale();    // zquest_draw.cpp (a file it includes)
double view_left(int scr=-1);    // zquest_draw.cpp (a file it includes)
double view_top(int scr=-1);    // zquest_draw.cpp (a file it includes)
int view_combo(int v);    // zquest_draw.cpp (a file it includes)
int view_screen_at_mouse();    // zquest_draw.cpp (a file it includes)
void view_click();    // zquest_draw.cpp (a file it includes)
bool view_draw(bool justcset);    // zquest_draw.cpp (a file it includes)
void view_replace(int c);    // zquest_draw.cpp (a file it includes)
void view_draw_block(int start, int w, int h);    // zquest_draw.cpp (a file it includes)
void view_fill(int kind, bool diagonal, bool rclick);    // zquest_draw.cpp (a file it includes)
void zq_view_poll();    // zquest_draw.cpp (a file it includes)
int onZoomIn();    // zquest_draw.cpp (a file it includes)
int onZoomOut();    // zquest_draw.cpp (a file it includes)
void place_flags();    // zquest_draw.cpp (a file it includes)
bool minimap_mouse(int x, int y);    // zquest_draw.cpp (a file it includes)
int onEscape();    // zquest_draw.cpp (a file it includes)
bool reset_map_tab(int x, int y);    // zquest_draw.cpp (a file it includes)
bool favorites_newer_panel();    // zquest_edit.cpp (a file it includes)
void draw_favorites();    // zquest_edit.cpp (a file it includes)

// ---- small ones
static inline bool combo_list_shown(int j)
{
    return j==0 || (is_large && j < zq_combo_columns);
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

#endif
