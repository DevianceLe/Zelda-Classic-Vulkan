//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  zquest.cc
//
//  Main code for the quest editor.
//
//--------------------------------------------------------

/*
  #define  INTERNAL_VERSION  0xA721
  */

#include "zquest_local.h"

void setZScriptVersion(int) { } //bleh...

extern "C" void zqeditor_register_image_loaders(void); // src/port/zqeditor

//SDL_Surface *sdl_screen;

#ifdef ALLEGRO_DOS
static const char *data_path_name   = "dos_data_path";
static const char *midi_path_name   = "dos_midi_path";
static const char *image_path_name  = "dos_image_path";
static const char *tmusic_path_name = "dos_tmusic_path";
static const char *last_quest_name  = "dos_last_quest";
static const char *qtname_name      = "dos_qtname%d";
static const char *qtpath_name      = "dos_qtpath%d";
#elif defined(ALLEGRO_WINDOWS)
static const char *data_path_name   = "win_data_path";
static const char *midi_path_name   = "win_midi_path";
static const char *image_path_name  = "win_image_path";
static const char *tmusic_path_name = "win_tmusic_path";
static const char *last_quest_name  = "win_last_quest";
static const char *qtname_name      = "win_qtname%d";
static const char *qtpath_name      = "win_qtpath%d";
#elif defined(ALLEGRO_LINUX)
static const char *data_path_name   = "linux_data_path";
static const char *midi_path_name   = "linux_midi_path";
static const char *image_path_name  = "linux_image_path";
static const char *tmusic_path_name = "linux_tmusic_path";
static const char *last_quest_name  = "linux_last_quest";
static const char *qtname_name      = "linux_qtname%d";
static const char *qtpath_name      = "linux_qtpath%d";
#elif defined(ALLEGRO_MACOSX)
static const char *data_path_name   = "macosx_data_path";
static const char *midi_path_name   = "macosx_midi_path";
static const char *image_path_name  = "macosx_image_path";
static const char *tmusic_path_name = "macosx_tmusic_path";
static const char *last_quest_name  = "macosx_last_quest";
static const char *qtname_name      = "macosx_qtname%d";
static const char *qtpath_name      = "macosx_qtpath%d";
#endif

// MSVC fix
#if _MSC_VER >= 1900
FILE _iob[] = { *stdin, *stdout, *stderr };
extern "C" FILE * __cdecl __iob_func(void) { return _iob; }
#endif

byte emulation_patches[16] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};

int startdmapxy[6] = {-1000, -1000, -1000, -1000, -1000, -1000};
bool cancelgetnum=false;

int tooltip_timer=0, tooltip_maxtimer=30, tooltip_current_combo=0, tooltip_current_ffc=0;
int mousecomboposition;

int original_playing_field_offset=0;
int playing_field_offset=original_playing_field_offset;
int passive_subscreen_height=56;
int passive_subscreen_offset=0;

bool disable_saving=false, OverwriteProtection;
int scale_arg;
int zq_scale_small, zq_scale_large, zq_scale;
bool halt=false;
bool show_sprites=true;
bool show_hitboxes = false;
extern word quest_header_zelda_version; //2.53 ONLY. In 2.55, we have an array for this in FFCore! -Z
extern word quest_header_zelda_build; //2.53 ONLY. In 2.55, we have an array for this in FFCore! -Z

/*****************/
/*****  SFX  *****/
/*****************/

// array of voices, one for each sfx sample in the data file
// 0+ = voice #
// -1 = voice not allocated
int sfx_voice[WAV_COUNT];

word compile_success_sample = 0;
word compile_error_sample = 0;
word compile_finish_sample = 0;
word compile_audio_volume = 0;

// Used to find FFC script names
std::vector<string> asffcscripts;
std::vector<string> asglobalscripts;
std::vector<string> asitemscripts;

int CSET_SIZE = 16;
int CSET_SHFT = 4;
//editbox_data temp_eb_data;
/*
  #define CSET(x)         ((x)<<CSET_SHFT)
  #define csBOSS          14
  */

/*
  enum { m_block, m_coords, m_flags, m_guy, m_warp, m_misc, m_layers,
  m_menucount };
  */

/*
  #define MAXMICE 14
  #define MAXARROWS 8
  #define SHADOW_DEPTH 2
  */
int coord_timer=0, coord_frame=0;
int blackout_color, zq_screen_w, zq_screen_h;
int draw_mode=0;

size_and_pos minimap;

size_and_pos map_page_bar[9];

size_and_pos combolist[4];
size_and_pos combolistscrollers[4];

size_and_pos comboaliaslist[4];
size_and_pos comboalias_preview[4];

size_and_pos combo_preview;
size_and_pos combolist_window;
size_and_pos panel[9];
size_and_pos favorites_window;
size_and_pos favorites_list;
size_and_pos commands_window;
size_and_pos commands_list;
size_and_pos layer_panel;

// The layer panel's buttons: 16 px below its top in a panel 40 px high (2.53's), centred in a lower one.
int layer_panel_button_y()
{
    return layer_panel.h >= 40 ? layer_panel.y+16 : layer_panel.y+(layer_panel.h-layerpanel_buttonheight)/2;
}

size_and_pos tooltip_box;
size_and_pos tooltip_trigger;

int command_buttonwidth = 88;
int command_buttonheight = 19;

int layerpanel_buttonwidth = 58;
int layerpanel_buttonheight = 16;

int favorite_combos[MAXFAVORITECOMBOS];
int favorite_comboaliases[MAXFAVORITECOMBOALIASES];
int favorite_commands[MAXFAVORITECOMMANDS];

int mapscreen_x, mapscreen_y, mapscreensize, showedges, showallpanels;
// How many of the Large layout's combo lists show (2.55's and 3.0's interfaces: 1 to 4) and how large a
// combo is in them (there also 32); the Small layout shows one list.
int zq_combo_columns = 3;
int zq_combo_cell = 16;
int mouse_scroll_h;


int readsize, writesize;
bool fake_pack_writing=false;

int showxypos_x;
int showxypos_y;
int showxypos_w;
int showxypos_h;
int showxypos_color;
int showxypos_ffc=-1000;
bool showxypos_icon=false;

int showxypos_cursor_x;
int showxypos_cursor_y;
bool showxypos_cursor_icon=false;
bool showxypos_dummy=false;                          // a square that only measures (2.55's, 3.0's interface)

bool close_button_quit=false;
bool canfill=true;                                          //to prevent double-filling (which stops undos)
bool resize_mouse_pos=false;                                //for eyeball combos
int lens_hint_item[MAXITEMS][2];                            //aclk, aframe
int lens_hint_weapon[MAXWPNS][5];                           //aclk, aframe, dir, x, y
//int mode, switch_mode, orig_mode;
#ifdef ALLEGRO_MACOSX
int tempmode=GFX_AUTODETECT_FULLSCREEN;
#else
int tempmode=GFX_AUTODETECT;
#endif
RGB_MAP zq_rgb_table;
COLOR_MAP trans_table, trans_table2;
char *datafile_str;
DATAFILE *zcdata=NULL, *fontsdata=NULL, *sfxdata=NULL;
MIDI *song=NULL;
FONT       *nfont, *zfont, *z3font, *z3smallfont, *deffont, *lfont, *lfont_l, *pfont, *mfont, *ztfont, *sfont, *sfont2, *sfont3, *spfont, *ssfont1, *ssfont2, *ssfont3, *ssfont4, *gblafont,
           *goronfont, *zoranfont, *hylian1font, *hylian2font, *hylian3font, *hylian4font, *gboraclefont, *gboraclepfont, *dsphantomfont, *dsphantompfont;
BITMAP *menu1, *menu3, *mapscreenbmp, *tmp_scr, *screen2, *mouse_bmp[MOUSE_BMP_MAX][4], *icon_bmp[ICON_BMP_MAX][4], *select_bmp[2], *dmapbmp_small, *dmapbmp_large;
BITMAP *arrow_bmp[MAXARROWS],*brushbmp, *brushscreen, *tooltipbmp;//*brushshadowbmp;
byte *colordata=NULL, *trashbuf=NULL;
itemdata *itemsbuf;
wpndata  *wpnsbuf;
comboclass *combo_class_buf;
guydata  *guysbuf;
item_drop_object    item_drop_sets[MAXITEMDROPSETS];
newcombo curr_combo;
PALETTE RAMpal;
midi_info Midi_Info;
bool zq_showpal=false;
bool combo_cols=true;
bool is_large = true;
byte BMM = 3; // Big Minimap
BITMAP *hw_screen, *scrtmp;

ffscript *ffscripts[NUMSCRIPTFFC];
ffscript *itemscripts[NUMSCRIPTITEM];
ffscript *guyscripts[NUMSCRIPTGUYS];
ffscript *wpnscripts[NUMSCRIPTWEAPONS];
ffscript *globalscripts[NUMSCRIPTGLOBAL];
ffscript *linkscripts[NUMSCRIPTLINK];
ffscript *screenscripts[NUMSCRIPTSCREEN];

// Dummy - needed to compile, but unused
refInfo ffcScriptData[32];
char zScriptBytes[512];
SAMPLE customsfxdata[WAV_COUNT];
unsigned char customsfxflag[WAV_COUNT>>3];
int sfxdat=1;

extern void deallocate_biic_list();

zinitdata zinit;

map_and_screen map_page[9]= {{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0}};

// No quest this ZQuest reads keeps its map tabs, so a quest opens with them all on map 1,
// screen 0, not on those of the quest before, whose maps it may not have (upstream b7224da50).
void reset_map_tabs()
{
    for(int i=0; i<9; ++i)
    {
        map_page[i].map=0;
        map_page[i].screen=0;
    }
}

int alignment_arrow_timer=0;
int  Flip=0,Combo=0,CSet=2,First[4]= {0,0,0,0},current_combolist=0,current_comboalist=0,current_mappage=0;
int  Flags=0,Flag=1,menutype=(m_block);
int MouseScroll, SavePaths, CycleOn, ShowGrid, GridColor, TileProtection, InvalidStatic, UseSmall, RulesetDialog, EnableTooltips, ShowFFScripts, ShowSquares, ShowInfo;
int FlashWarpSquare = -1, FlashWarpClk = 0; // flash the destination warp return when ShowSquares is active
bool Vsync, ShowFPS;
int ComboBrush;                                             //show the brush instead of the normal mouse
int ComboBrushPause;                                        //temporarily disable the combo brush
int BrushPosition;                                          //top left, middle, bottom right, etc.
int FloatBrush;                                             //makes the combo brush float a few pixels up and left
//complete with shadow
int OpenLastQuest;                                          //makes the program reopen the quest that was
//open at the time you quit
int ShowMisalignments;                                      //makes the program display arrows over combos that are
//not aligned with the next screen.
int AnimationOn;                                            //animate the combos in zquest?
int AutoBackupRetention;                                    //use auto-backup feature?  if so, how many backups (1-10) to keep
int AutoSaveInterval;                                       //how often a timed autosave is made (not overwriting the current file)
int UncompressedAutoSaves;                                  //should timed saves be uncompressed/encrypted?
int KeyboardRepeatDelay;                                    //the time in milliseconds after holding down a key that the key starts to repeat
int KeyboardRepeatRate;                                     //the time in milliseconds between each repetition of a repeated key

time_t auto_save_time_start, auto_save_time_current;
double auto_save_time_diff;
int AutoSaveRetention;                                      //how many autosaves of a quest to keep
int ImportMapBias;                                          //tells what has precedence on map importing
int BrushWidth=1, BrushHeight=1;
bool quit=false,saved=true;
bool __debug=false;
//bool usetiles=true;
byte LayerMask[2];                                          //determines which layers are on or off.  0-15
int LayerMaskInt[7];
int CurrentLayer=0;
int DuplicateAction[4];
int OnlyCheckNewTilesForDuplicates;
/*
  , HorizontalDuplicateAction;
  int VerticalDuplicateAction, BothDuplicateAction;
  */
word msg_count, qt_count;
int LeechUpdate;
int LeechUpdateTiles;
int SnapshotFormat;

int memrequested;
byte Color;
int jwin_pal[jcMAX];
int gui_colorset=0;

combo_alias combo_aliases[MAXCOMBOALIASES];
int combo_apos=0; //currently selected combo
int combo_alistpos[4]= {0,0,0,0}; //first displayed combo alias
// 2.55.17 and 3.0 quests: the combo pool and the autocombo the Pool and Autocombo drawing modes
// draw with, and the first one each pane of the alias list shows in those modes
int combo_pool_pos=0, combo_auto_pos=0;
int combo_pool_listpos[4]= {0,0,0,0};
int combo_auto_listpos[4]= {0,0,0,0};

// What a 2.55 or 3.0 quest keeps with its favorites (port/zqeditor/zq_favorites.h): the first combo,
// alias and pool each combo pane shows, and the map tabs' maps and screens.
int *zq_kept_position(int which, int i)
{
    if(i<0 || i>=(which<3 ? 4 : 9))
        return NULL;
        
    switch(which)
    {
    case 0: return &First[i];
    case 1: return &combo_alistpos[i];
    case 2: return &combo_pool_listpos[i];
    case 3: return &map_page[i].map;
    case 4: return &map_page[i].screen;
    }
    
    return NULL;
}

// The map tab such a quest opens with: the one with the map and screen it was saved at, or else one
// that was never used.
void zq_pick_map_tab(int map, int screen)
{
    bool found=false;
    current_mappage=0;
    
    for(int i=0; i<9; ++i)
    {
        if(map_page[i].map==map && map_page[i].screen==screen)
        {
            current_mappage=i;
            return;
        }
        
        if(!found && (map_page[i].map<1 || (map_page[i].map==1 && map_page[i].screen<=0)))
        {
            current_mappage=i;
            found=true;
        }
    }
}
int alias_origin=0;
int alias_cset_mod=0;

bool trip=false;

int fill_type=1;

bool first_save=false;
char *filepath,*temppath,*midipath,*datapath,*imagepath,*tmusicpath,*last_timed_save;
char *helpbuf;
string helpstr;

ZCMUSIC *zcmusic = NULL;
int midi_volume = 255;
int prv_warp = 0;
int prv_twon = 0;
int ff_combo = 0;

int Frameskip = 0, RequestedFPS = 60, zqUseWin32Proc = 1, ForceExit = 0;
int zqColorDepth = 8;
byte disable_direct_updating = 0;
int joystick_index=0;

char *getBetaControlString();
bool get_debug()
{
    return __debug;
    //return true;
}

void set_debug(bool d)
{
    __debug=d;
    return;
}

// **** Timers ****

volatile int lastfps=0;
volatile int framecnt=0;
volatile int myvsync = 0;

void myvsync_callback()
{
    ++myvsync;
}

END_OF_FUNCTION(myvsync_callback)



// quest data
zquestheader header;
byte                quest_rules[QUESTRULES_SIZE];
byte                extra_rules[EXTRARULES_SIZE];
byte                midi_flags[MIDIFLAGS_SIZE];
byte                music_flags[MUSICFLAGS_SIZE];
word                map_count;
miscQdata           misc;
std::vector<mapscr> TheMaps;
zcmap               *ZCMaps;
byte                *quest_file;
dmap                *DMaps;
MsgStr              *MsgStrings;
int					msg_strings_size;
//DoorComboSet      *DoorComboSets;
zctune              *customtunes;
//emusic            *enhancedMusic;
ZCHEATS             zcheats;
byte                use_cheats;
byte                use_tiles;
char                palnames[MAXLEVELS][17];
quest_template      QuestTemplates[MAXQTS];
char                fontsdat_sig[52];
char                zquestdat_sig[52];
char                qstdat_sig[52];
char                sfxdat_sig[52];

int gme_track=0;

int dlevel; // just here until gamedata is properly done

bool gotoless_not_equal;  // Used by BuildVisitors.cpp

bool bad_version(int ver)
{
    if(ver < 0x170)
        return true;
        
    return false;
}

fix LinkModifiedX()
{
    if(resize_mouse_pos)
    {
        return (fix)((gui_mouse_x()/mapscreensize)-((8*mapscreensize)-1)+(showedges?8:0));
    }
    else
    {
        return (fix)(gui_mouse_x()-7);
    }
}

fix LinkModifiedY()
{
    if(resize_mouse_pos)
    {
        return (fix)((gui_mouse_y()/mapscreensize)-((8*mapscreensize)-1)-16+(showedges?16:0));
    }
    else
    {
        return (fix)(gui_mouse_y()-7);
    }
}

// "Linked Scrolling" (2.55's and 3.0's interfaces): the lists show one stretch, each going on where the one before ends.
static bool linked_scrolling=false;
void link_lists(int *first, const size_and_pos *list, int &current, int selected)
{
    if(!linked_scrolling || !zq_opt_on())
        return;
        
    const int count=is_large ? zq_combo_columns : 1;
    int from=vbound(current,0,count-1);
    
    for(int q=from-1; q>=0; --q)
    {
        first[q]=first[q+1]-list[q].w*list[q].h;
        
        if(first[q]<0)
        {
            from=0;
            first[0]=0;
            break;
        }
    }
    
    for(int q=from+1; q<count; ++q)
        first[q]=first[q-1]+list[q-1].w*list[q-1].h;
        
    for(int q=0; q<count; ++q)
        if(selected>=first[q] && selected<first[q]+list[q].w*list[q].h)
        {
            current=q;
            break;
        }
}
bool layout_button(int b, size_and_pos &at, const char *&text)
{
    if(!zq_ui_has_modes())
        return false;
        
    text=b==lbCOMPACT ? (zq_ui_compact() ? "< Expand" : "> Compact") : b==lbZOOM_IN ? "+" : b==lbZOOM_OUT ? "-"
         : zq_ui_merged() ? "<|>" : ">|<";
         
    if(b==lbMERGE)
    {
        at.w=at.h=20;
        at.x=combolist_window.x+(combolist_window.w-at.w)/2;
        at.y=combolist[0].y-at.h;
        return true;
    }
    
    if(b!=lbCOMPACT && zq_ui_profile_gen()<0x300)
        return false;
        
    at.y=0;
    at.h=16;
    at.x=combolist_window.x-64;
    
    for(int q=0; q<=b; ++q)
    {
        at.w=text_length(font,q==lbCOMPACT ? "> Compact" : q==lbZOOM_IN ? "+" : "-")+10;
        at.x-=at.w;
    }
    
    return true;
}
void draw_layout_button(int b)
{
    size_and_pos at;
    const char *text;
    
    if(layout_button(b,at,text))
        draw_text_button(menu1,at.x,at.y,at.w,at.h,text,vc(1),vc(14),0,true);
}
bool click_layout_buttons(int x, int y)
{
    for(int b=0; b<lbCOUNT; ++b)
    {
        size_and_pos at;
        const char *text;
        
        if(!layout_button(b,at,text) || !isinRect(x,y,at.x,at.y,at.x+at.w-1,at.y+at.h-1))
            continue;
            
        if(do_text_button(at.x,at.y,at.w,at.h,text,vc(1),vc(14),true))
        {
            if(b==lbCOMPACT)
                zq_ui_change_mode(!zq_ui_compact(),zq_ui_merged_in(!zq_ui_compact()));
            else if(b==lbMERGE)
                zq_ui_change_mode(zq_ui_compact(),!zq_ui_merged());
            else if(b==lbZOOM_IN)
                onZoomIn();
            else
                onZoomOut();
        }
        
        return true;
    }
    
    return false;
}
MENU linked_scrolling_entry()
{
    MENU m;
    memset(&m,0,sizeof(m));
    m.text=(char *)"Linked Scrolling";
    m.flags=linked_scrolling ? D_SELECTED : 0;
    return m;
}
void toggle_linked_scrolling()
{
    linked_scrolling=!linked_scrolling;
    set_config_int("zquest","linked_comboscroll",linked_scrolling);
    refresh(rALL);
}
bool zq_in_backups(const char *path);                           // zq_files.cpp


char *itoa(int i)
{
    static char itoaret[500];
    sprintf(itoaret, "%d", i);
    return itoaret;
}

void fps_callback()
{
    lastfps=framecnt;
    framecnt=0;
}

END_OF_FUNCTION(fps_callback)

//unsigned int col_diff[3*128];
/*
  void bestfit_init(void)
  {
  int i;

  for (i=1; i<64; i++)

  {
  int k = i * i;
  col_diff[0  +i] = col_diff[0  +128-i] = k * (59 * 59);
  col_diff[128+i] = col_diff[128+128-i] = k * (30 * 30);
  col_diff[256+i] = col_diff[256+128-i] = k * (11 * 11);
  }
  }
  */
void create_rgb_table2(RGB_MAP *table, AL_CONST PALETTE pal, void (*callback)(int pos))
{
#define UNUSED 65535
#define LAST 65532

    /* macro add adds to single linked list */
#define add(i)    (next[(i)] == UNUSED ? (next[(i)] = LAST, \
                                          (first != LAST ? (next[last] = (i)) : (first = (i))), \
                                          (last = (i))) : 0)
    
    /* same but w/o checking for first element */
#define add1(i)   (next[(i)] == UNUSED ? (next[(i)] = LAST, \
                                          next[last] = (i), \
                                          (last = (i))) : 0)
    /* calculates distance between two colors */
#define dist(a1, a2, a3, b1, b2, b3) \
          (col_diff[ ((a2) - (b2)) & 0x7F] + \
           (col_diff + 128)[((a1) - (b1)) & 0x7F] + \
           (col_diff + 256)[((a3) - (b3)) & 0x7F])
    
    /* converts r,g,b to position in array and back */
#define pos(r, g, b) \
          (((r) / 2) * 32 * 32 + ((g) / 2) * 32 + ((b) / 2))
    
#define depos(pal, r, g, b) \
          ((b) = ((pal) & 31) * 2, \
           (g) = (((pal) >> 5) & 31) * 2, \
           (r) = (((pal) >> 10) & 31) * 2)
    
    /* is current color better than pal1? */
#define better(r1, g1, b1, pal1) \
          (((int)dist((r1), (g1), (b1), \
                      (pal1).r, (pal1).g, (pal1).b)) > (int)dist2)
    
    /* checking of position */
#define dopos(rp, gp, bp, ts) \
          if ((rp > -1 || r > 0) && (rp < 1 || r < 61) && \
              (gp > -1 || g > 0) && (gp < 1 || g < 61) && \
              (bp > -1 || b > 0) && (bp < 1 || b < 61)) \
        {                     \
          i = first + rp * 32 * 32 + gp * 32 + bp; \
          if (!data[i])       \
          {                   \
            data[i] = val;    \
            add1(i);          \
          }                   \
          else if ((ts) && (data[i] != val)) \
            {                 \
              dist2 = (rp ? (col_diff+128)[(r+2*rp-pal[val].r) & 0x7F] : r2) + \
                (gp ? (col_diff    )[(g+2*gp-pal[val].g) & 0x7F] : g2) + \
                (bp ? (col_diff+256)[(b+2*bp-pal[val].b) & 0x7F] : b2); \
              if (better((r+2*rp), (g+2*gp), (b+2*bp), pal[data[i]])) \
              {               \
                data[i] = val; \
                add1(i);      \
              }               \
            }                 \
        }
    
    int i, curr, r, g, b, val, dist2;
    unsigned int r2, g2, b2;
    unsigned short next[32*32*32];
    unsigned char *data;
    int first = LAST;
    int last = LAST;
    int count = 0;
    int cbcount = 0;
    
#define AVERAGE_COUNT   18000
    
    if(col_diff[1] == 0)
        bestfit_init();
        
    memset(next, 255, sizeof(next));
    memset(table->data, 0, sizeof(char)*32*32*32);
    
    
    data = (unsigned char *)table->data;
    
    /* add starting seeds for floodfill */
    for(i=1; i<PAL_SIZE; i++)
    {
        curr = pos(pal[i].r, pal[i].g, pal[i].b);
        
        if(next[curr] == UNUSED)
        {
            data[curr] = i;
            add(curr);
        }
    }
    
    /* main floodfill: two versions of loop for faster growing in blue axis */
    //   while (first != LAST) {
    while(first < LAST)
    {
        depos(first, r, g, b);
        
        /* calculate distance of current color */
        val = data[first];
        r2 = (col_diff+128)[((pal[val].r)-(r)) & 0x7F];
        g2 = (col_diff)[((pal[val].g)-(g)) & 0x7F];
        b2 = (col_diff+256)[((pal[val].b)-(b)) & 0x7F];
        
        /* try to grow to all directions */
#ifdef _MSC_VER
#pragma warning(disable:4127)
#endif
        dopos(0, 0, 1, 1);
        dopos(0, 0,-1, 1);
        dopos(1, 0, 0, 1);
        dopos(-1, 0, 0, 1);
        dopos(0, 1, 0, 1);
        dopos(0,-1, 0, 1);
#ifdef _MSC_VER
#pragma warning(default:4127)
#endif
        
        /* faster growing of blue direction */
        if((b > 0) && (data[first-1] == val))
        {
            b -= 2;
            first--;
            b2 = (col_diff+256)[((pal[val].b)-(b)) & 0x7F];
            
#ifdef _MSC_VER
#pragma warning(disable:4127)
#endif
            dopos(-1, 0, 0, 0);
            dopos(1, 0, 0, 0);
            dopos(0,-1, 0, 0);
            dopos(0, 1, 0, 0);
#ifdef _MSC_VER
#pragma warning(default:4127)
#endif
            
            first++;
        }
        
        /* get next from list */
        i = first;
        first = next[first];
        next[i] = UNUSED;
        
        /* second version of loop */
        //      if (first != LAST) {
        if(first < LAST)
        {
        
            depos(first, r, g, b);
            
            val = data[first];
            r2 = (col_diff+128)[((pal[val].r)-(r)) & 0x7F];
            g2 = (col_diff)[((pal[val].g)-(g)) & 0x7F];
            b2 = (col_diff+256)[((pal[val].b)-(b)) & 0x7F];
            
#ifdef _MSC_VER
#pragma warning(disable:4127)
#endif
            dopos(0, 0, 1, 1);
            dopos(0, 0,-1, 1);
            dopos(1, 0, 0, 1);
            dopos(-1, 0, 0, 1);
            dopos(0, 1, 0, 1);
            dopos(0,-1, 0, 1);
#ifdef _MSC_VER
#pragma warning(default:4127)
#endif
            
            if((b < 61) && (data[first + 1] == val))
            {
                b += 2;
                first++;
                b2 = (col_diff+256)[((pal[val].b)-(b)) & 0x7f];
#ifdef _MSC_VER
#pragma warning(disable:4127)
#endif
                dopos(-1, 0, 0, 0);
                dopos(1, 0, 0, 0);
                dopos(0,-1, 0, 0);
                dopos(0, 1, 0, 0);
#ifdef _MSC_VER
#pragma warning(default:4127)
#endif
                
                first--;
            }
            
            i = first;
            first = next[first];
            next[i] = UNUSED;
        }
        
        count++;
        
        if(count == (cbcount+1)*AVERAGE_COUNT/256)
        {
            if(cbcount < 256)
            {
                if(callback)
                    callback(cbcount);
                    
                cbcount++;
            }
        }
        
    }
    
    /* only the transparent (pink) color can be mapped to index 0 */
    if((pal[0].r == 63) && (pal[0].g == 0) && (pal[0].b == 63))
        table->data[31][0][31] = 0;
        
    if(callback)
        while(cbcount < 256)
            callback(cbcount++);
}

void rebuild_trans_table()
{
    create_rgb_table2(&zq_rgb_table, RAMpal, NULL);
    create_zc_trans_table(&trans_table, RAMpal, 128, 128, 128);
    memcpy(&trans_table2, &trans_table, sizeof(COLOR_MAP));
    
    for(int q=0; q<PAL_SIZE; q++)
    {
        trans_table2.data[0][q] = q;
        trans_table2.data[q][q] = q;
    }
}

int isFullScreen()
{
    return zplayer_window_is_fullscreen();
}

void hit_close_button()
{
    close_button_quit=true;
    return;
}

/********************/
/******  MAIN  ******/
/********************/

/*
  enum { jcBOX, jcLIGHT, jcMEDLT, jcMEDDARK, jcDARK, jcBOXFG,
  jcTITLEL, jcTITLER, jcTITLEFG, jcTEXTBG, jcTEXTFG, jcSELBG, jcSELFG,
  jcMAX };

  enum { light gray, white, off-white, gray, dark gray, black,
  jcTITLEL, jcTITLER, jcTITLEFG, jcTEXTBG, jcTEXTFG, jcSELBG, jcSELFG,
  jcMAX };
  */

/*
  static int jwin_pal[jcMAX] =
  {
  vc(11),vc(15),vc(4),vc(7),vc(6),vc(0),
  192,223,vc(14),vc(15),vc(0),vc(1),vc(14)
  };
  */
void custom_vsync()
{
    ++framecnt;
    
    if(prv_mode)
    {
        if(Map.get_prvtime())
        {
            Map.set_prvtime(Map.get_prvtime()-1);
            
            if(!Map.get_prvtime())
            {
                prv_warp=1;
            }
        }
    }
    
    while(!myvsync) rest(1);
    
    if(zqwin_scale > 1)
    {
        stretch_blit(screen, hw_screen, 0, 0, screen->w, screen->h, 0, 0, hw_screen->w, hw_screen->h);
    }
    else
    {
        blit(screen, hw_screen, 0, 0, 0, 0, screen->w, screen->h);
    }
    
    myvsync=0;
    
    if(Vsync)
    {
        //vsync();
    }
}

void switch_out()
{
    zcmusic_pause(zcmusic, ZCM_PAUSE);
    midi_pause();
}

void switch_in()
{
    if(quit)
        return;
        
    BITMAP *ts=screen;
    screen=menu1;
    jwin_menu_proc(MSG_DRAW, &dialogs[0], 0);
    screen=ts;
    zcmusic_pause(zcmusic, ZCM_RESUME);
    midi_resume();
}

void Z_eventlog(const char *format,...)
{
    format=format; //to prevent a compiler warning
}

void PopulateInitDialog();
int get_currdmap()
{
    return zinit.start_dmap;
}

int get_dlevel()
{
    return DMaps[zinit.start_dmap].level;
}

int get_currscr()
{
    return Map.getCurrScr();
}

int get_homescr()
{
    return DMaps[zinit.start_dmap].cont;
}

int current_item(int item_type)
{
    //TODO remove as special case?? -DD
    if(item_type==itype_shield)
    {
        return 2;
    }
    
    //find lowest item of that class
    int lowestid = -1;
    int ret = 0;
    
    for(int i=0; i<MAXITEMS; i++)
    {
        if(itemsbuf[i].family == item_type && (lowestid==-1 || itemsbuf[i].fam_type < ret))
        {
            lowestid = i;
            ret = itemsbuf[i].fam_type;
        }
    }
    
    return ret;
}

int current_item_power(int itemtype)
{
    itemtype=itemtype;
    return 1;
}

int current_item_id(int itemtype, bool checkmagic)
{
    checkmagic=checkmagic;
    
    for(int i=0; i<MAXITEMS; i++)
    {
        if(itemsbuf[i].family==itemtype)
            return i;
    }
    
    return -1;
}


bool can_use_item(int item_type, int item)
{
    //these are here to bypass compiler warnings about unused arguments
    item_type=item_type;
    item=item;
    
    return true;
}

bool has_item(int item_type, int it)
{
    //these are here to bypass compiler warnings about unused arguments
    item_type=item_type;
    it=it;
    
    return true;
}

int get_bmaps(int si)
{
    //these are here to bypass compiler warnings about unused arguments
    si=si;
    
    return 255;
}

bool no_subscreen()
{
    return false;
}

int Awpn=0, Bwpn=0, Bpos=0;
sprite_list Sitems, Lwpns;

extern void (*zcport_before_center_dialog)(DIALOG *);
void zq_remember_dialog(DIALOG *d);
void zq_restore_dialogs();
extern DIALOG integrity_report_dlg[];

// Where the editor's panels go, for the layout is_large says.
static void zq_apply_layout()
{
    if(is_large)
    {
        blackout_color=8;
        zq_screen_w=800;
        zq_screen_h=600;
        
        combolist_window.x=576;
        combolist_window.y=0;
        combolist_window.w=224;
        combolist_window.h=464;
        combo_preview.x=combolist_window.x+96-24;
        combo_preview.y=combolist_window.y+6;
        combo_preview.w=32;
        combo_preview.h=32;
        
        combolist[0].x=combolist_window.x+8;
        combolist[0].y=combolist_window.y+64;
        combolist[0].w=4;
        combolist[0].h=24;
        combolist[1].x=combolist[0].x+72;
        combolist[1].y=combolist[0].y;
        combolist[1].w=combolist[0].w;
        combolist[1].h=combolist[0].h;
        combolist[2].x=combolist[1].x+72;
        combolist[2].y=combolist[1].y;
        combolist[2].w=combolist[1].w;
        combolist[2].h=combolist[1].h;
        
        comboaliaslist[0].x=combolist[0].x;
        comboaliaslist[0].y=combolist[0].y;
        comboaliaslist[0].w=combolist[0].w;
        comboaliaslist[0].h=combolist[0].h-5;
        comboalias_preview[0].x=comboaliaslist[0].x;
        comboalias_preview[0].y=comboaliaslist[0].y+(comboaliaslist[0].h<<4)+16;
        comboalias_preview[0].w=comboaliaslist[0].w<<4;
        comboalias_preview[0].h=64;
        
        comboaliaslist[1].x=combolist[1].x;
        comboaliaslist[1].y=combolist[1].y;
        comboaliaslist[1].w=comboaliaslist[0].w;
        comboaliaslist[1].h=comboaliaslist[0].h;
        comboalias_preview[1].x=comboaliaslist[1].x;
        comboalias_preview[1].y=comboaliaslist[1].y+(comboaliaslist[1].h<<4)+16;
        comboalias_preview[1].w=comboaliaslist[1].w<<4;
        comboalias_preview[1].h=64;
        
        comboaliaslist[2].x=combolist[2].x;
        comboaliaslist[2].y=combolist[2].y;
        comboaliaslist[2].w=comboaliaslist[1].w;
        comboaliaslist[2].h=comboaliaslist[1].h;
        comboalias_preview[2].x=comboaliaslist[2].x;
        comboalias_preview[2].y=comboaliaslist[2].y+(comboaliaslist[2].h<<4)+16;
        comboalias_preview[2].w=comboaliaslist[2].w<<4;
        comboalias_preview[2].h=64;
        
        mapscreen_x=0;
        mapscreen_y=16;
        mapscreensize=2;
        showedges=1;
        showallpanels=0;
        
        for(int i=0; i<=8; i++)
        {
            map_page_bar[i].x = mapscreen_x+(i*16*2*mapscreensize);
            map_page_bar[i].y = mapscreen_y+((showedges?13:11)*16*mapscreensize);
            map_page_bar[i].w = 64;
            map_page_bar[i].h = 20;
        }
        
        minimap.w=7+48*BMM;
        minimap.h=16+27*BMM;
        
        layer_panel.x=map_page_bar[0].x;
        layer_panel.y=map_page_bar[0].y+map_page_bar[0].h;
        layer_panel.w=map_page_bar[8].x+map_page_bar[8].w;
        layer_panel.h=40;
        
        for(int i=0; i<9; i++)
        {
            panel[i].x=10+48*BMM;
            panel[i].y=layer_panel.y+layer_panel.h;
            panel[i].w=(map_page_bar[6].x)-(minimap.w+3);
            panel[i].h=76+32;
        }
        
        minimap.x=3;
        minimap.y=panel[0].y+4;
        
        combolistscrollers[0].w=11;
        combolistscrollers[0].h=11;
        combolistscrollers[0].x=combolist[0].x+21;
        combolistscrollers[0].y=combolist[0].y-combolistscrollers[0].h-11;
        combolistscrollers[1].w=11;
        combolistscrollers[1].h=11;
        combolistscrollers[1].x=combolist[1].x+21;
        combolistscrollers[1].y=combolist[1].y-combolistscrollers[1].h-11;
        combolistscrollers[2].w=11;
        combolistscrollers[2].h=11;
        combolistscrollers[2].x=combolist[2].x+21;
        combolistscrollers[2].y=combolist[2].y-combolistscrollers[2].h-11;
        
        mouse_scroll_h=10;
        
        favorites_window.x=combolist_window.x;
        favorites_window.y=464;
        favorites_window.w=combolist_window.w;
        favorites_window.h=136;
        
        favorites_list.x=favorites_window.x+8;
        favorites_list.y=favorites_window.y+16;
        favorites_list.w=(favorites_window.w-16)>>4;
        favorites_list.h=(favorites_window.h-24)>>4;
        
        commands_window.w=combolist_window.x-(panel[0].x+panel[0].w);
        commands_window.h=zq_screen_h-panel[0].y;
        commands_window.x=favorites_window.x-commands_window.w;
        commands_window.y=panel[0].y;
        
        commands_list.x=commands_window.x+8;
        commands_list.y=commands_window.y+20;
        commands_list.w=2;
        commands_list.h=4;
        
        
        help_dlg[0].w=800;
        help_dlg[0].h=600;
        help_dlg[1].w=800-8;
        help_dlg[1].h=600-27;
        help_dlg[2].w=800-8-4;
        help_dlg[2].h=600-27-4;
        
        edit_zscript_dlg[0].w=800;
        edit_zscript_dlg[0].h=600;
        edit_zscript_dlg[1].w=800-8;
        edit_zscript_dlg[1].h=600-27;
        edit_zscript_dlg[2].w=800-8-4;
        edit_zscript_dlg[2].h=600-27-4;
        
        editmsg_help_dlg[0].w=800;
        editmsg_help_dlg[0].h=600;
        editmsg_help_dlg[1].w=800-8;
        editmsg_help_dlg[1].h=600-27;
        editmsg_help_dlg[2].w=800-8-4;
        editmsg_help_dlg[2].h=600-27-4;
        
        enlargeIntegrityReportDialog();
    }
    else
    {
        blackout_color=0;
        zq_screen_w=320;
        zq_screen_h=240;
        minimap.x=3;
        minimap.y=195;
        minimap.w=55;
        minimap.h=43;
        combolist[0].x=256;
        combolist[0].y=16;
        combolist[0].w=4;
        combolist[0].h=14;
        combolist[1].x=-1;
        combolist[1].y=-1;
        combolist[1].w=-1;
        combolist[1].h=-1;
        combolist[2].x=-1;
        combolist[2].y=-1;
        combolist[2].w=-1;
        combolist[2].h=-1;
        
        comboaliaslist[0].x=256;
        comboaliaslist[0].y=16;
        comboaliaslist[0].w=4;
        comboaliaslist[0].h=10;
        comboalias_preview[0].x=256;
        comboalias_preview[0].y=176;
        comboalias_preview[0].w=64;
        comboalias_preview[0].h=64;
        comboaliaslist[1].x=-1;
        comboaliaslist[1].y=-1;
        comboaliaslist[1].w=-1;
        comboaliaslist[1].h=-1;
        comboalias_preview[1].x=-1;
        comboalias_preview[1].y=-1;
        comboalias_preview[1].w=-1;
        comboalias_preview[1].h=-1;
        comboaliaslist[2].x=-1;
        comboaliaslist[2].y=-1;
        comboaliaslist[2].w=-1;
        comboaliaslist[2].h=-1;
        comboalias_preview[2].x=-1;
        comboalias_preview[2].y=-1;
        comboalias_preview[2].w=-1;
        comboalias_preview[2].h=-1;
        
        mapscreen_x=0;
        mapscreen_y=16;
        mapscreensize=1;
        showedges=0;
        showallpanels=0;
        
        for(int i=0; i<9; i++)
        {
            panel[i].x=58;
            panel[i].y=192;
            panel[i].w=198;
            panel[i].h=48;
        }
        
        combolist_window.x=-1;
        combolist_window.y=-1;
        combolist_window.w=-1;
        combolist_window.h=-1;
        combo_preview.x=304;
        combo_preview.y=0;
        combo_preview.w=16;
        combo_preview.h=16;
        combolistscrollers[0].w=11;
        combolistscrollers[0].h=11;
        combolistscrollers[0].x=panel[0].x+panel[0].w-15;
        combolistscrollers[0].y=panel[0].y+9;
        combolistscrollers[1].w=-1;
        combolistscrollers[1].h=-1;
        combolistscrollers[1].x=-1;
        combolistscrollers[1].y=-1;
        combolistscrollers[2].w=-1;
        combolistscrollers[2].h=-1;
        combolistscrollers[2].x=-1;
        combolistscrollers[2].y=-1;
        
        mouse_scroll_h=16;
        
        favorites_window.x=-1;
        favorites_window.y=-1;
        favorites_window.w=-1;
        favorites_window.h=-1;
        
        favorites_list.x=-1;
        favorites_list.y=-1;
        favorites_list.w=-1;
        favorites_list.h=-1;
        
        commands_window.x=-1;
        commands_window.y=-1;
        commands_window.w=-1;
        commands_window.h=-1;
        
        commands_list.x=-1;
        commands_list.y=-1;
        commands_list.w=-1;
        commands_list.h=-1;
        
        layer_panel.x=-1;
        layer_panel.y=-1;
        layer_panel.w=-1;
        layer_panel.h=-1;
    }
    zq_ui_after_layout();       // the shown build's own panel places
}

void zq_test_switches(int argc, char **argv);  // port/zqeditor/zq_test_switches.cpp

int main(int argc,char **argv)
{
    switch(IS_BETA)
    {
    case -1:
        Z_title("ZQuest %s Alpha (Build %d)",VerStr(ZELDA_VERSION), VERSION_BUILD);
        break;
        
    case 1:
        Z_title("ZQuest %s Beta (Build %d)",VerStr(ZELDA_VERSION), VERSION_BUILD);
        break;
        
    case 0:
        Z_title("ZQuest %s (Build %d)",VerStr(ZELDA_VERSION), VERSION_BUILD);
    }
    
    scrtmp = NULL;
    
    //turn on MSVC memory checks
    //this should be interesting...
    
    //InitCrtDebug();
    
    
    // Before anything else, let's register our custom trace handler:
    register_trace_handler(zc_trace_handler);
    zq_log_start();     // the Debug Console's lines
    
    /*
    	// Initialize SDL
    	if ( SDL_Init(SDL_INIT_VIDEO) < 0 ) {
    		fprintf(stderr, "Couldn't initialize SDL: %s\n",SDL_GetError());
    		return(1);
    	}
    
    	// Initialize the display
    	int w=800, h=600;
    	int desired_bpp=8;
    	Uint32 video_flags=SDL_HWSURFACE|SDL_HWPALETTE;
    	sdl_screen = SDL_SetVideoMode(w, h, desired_bpp, video_flags);
    	if ( sdl_screen == NULL ) {
    		fprintf(stderr, "Couldn't set %dx%dx%d video mode: %s\n",
    					w, h, desired_bpp, SDL_GetError());
    		exit(1);
    	}
    
    	// Set the window manager title bar
    	SDL_WM_SetCaption("SDL test window", "testwin");
    */
    PopulateInitDialog();
    
    memrequested+=sizeof(zctune)*MAXCUSTOMMIDIS_ZQ;
    Z_message("Allocating tunes buffer (%s)... ", byte_conversion2(sizeof(zctune)*MAXCUSTOMMIDIS_ZQ,memrequested,-1,-1));
    customtunes = (zctune*)zc_malloc(sizeof(class zctune)*MAXCUSTOMMIDIS_ZQ);
    memset(customtunes, 0, sizeof(class zctune)*MAXCUSTOMMIDIS_ZQ);
    
    if(!customtunes)
    {
        Z_error("Error");
        quit_game();
    }
    
    Z_message("OK\n");                                      // Allocating MIDI buffer...
    
    /*memrequested+=sizeof(emusic)*MAXMUSIC;
    Z_message("Allocating Enhanced Music buffer (%s)... ", byte_conversion2(sizeof(emusic)*MAXMUSIC,memrequested,-1,-1));
    enhancedMusic = (emusic*)zc_malloc(sizeof(emusic)*MAXMUSIC);
    if(!enhancedMusic)
    {
      Z_error("Error");
    }
    Z_message("OK\n");                                      // Allocating Enhanced Music buffer...
    */
    if(!get_qst_buffers())
    {
        Z_error("Error");
        quit_game();
    }
    
    memrequested+=sizeof(newcombo)*MAXCOMBOS;
    Z_message("Allocating combo undo buffer (%s)... ", byte_conversion2(sizeof(newcombo)*MAXCOMBOS,memrequested,-1,-1));
    undocombobuf = (newcombo*)zc_malloc(sizeof(newcombo)*MAXCOMBOS);
    
    if(!undocombobuf)
    {
        Z_error("Error: no memory for combo undo buffer!");
        quit_game();
    }
    
    Z_message("OK\n");                                      // Allocating combo undo buffer...
    
    memrequested+=(NEWMAXTILES*sizeof(tiledata));
    Z_message("Allocating new tile undo buffer (%s)... ", byte_conversion2(NEWMAXTILES*sizeof(tiledata),memrequested,-1,-1));
    
    if((newundotilebuf=(tiledata*)zc_malloc(NEWMAXTILES*sizeof(tiledata)))==NULL)
    {
        Z_error("Error: no memory for tile undo buffer!");
        quit_game();
    }
    
    memset(newundotilebuf, 0, NEWMAXTILES*sizeof(tiledata));
    Z_message("OK\n");                                        // Allocating new tile buffer...
    
    Z_message("Resetting new tile buffer...");
    // get_qst_buffers() already made one, with data for every tile: about 30 MB at 825 pages
    if(newtilebuf)
    {
        for(int j=0; j<NEWMAXTILES; j++)
            if(newtilebuf[j].data)
                zc_free(newtilebuf[j].data);

        zc_free(newtilebuf);
    }
    newtilebuf = (tiledata*)zc_malloc(NEWMAXTILES*sizeof(tiledata));
    
    for(int j=0; j<NEWMAXTILES; j++)
        newtilebuf[j].data=NULL;
        
    Z_message("OK\n");
    
    memrequested+=(2048*5);
    Z_message("Allocating file path buffers (%s)... ", byte_conversion2(2048*7,memrequested,-1,-1));
    filepath=(char*)zc_malloc(2048);
    temppath=(char*)zc_malloc(2048);
    datapath=(char*)zc_malloc(2048);
    midipath=(char*)zc_malloc(2048);
    imagepath=(char*)zc_malloc(2048);
    tmusicpath=(char*)zc_malloc(2048);
    last_timed_save=(char*)zc_malloc(2048);
    
    if(!filepath || !datapath || !temppath || !imagepath || !midipath || !tmusicpath || !last_timed_save)
    {
        Z_error("Error: no memory for file paths!");
        quit_game();
    }
    
    Z_message("OK\n");                                      // Allocating file path buffers...
    
    srand(time(0));
    
    
    set_uformat(U_ASCII);
    Z_message("Initializing Allegro... ");
    
    // No video device (started on Linux with no display, for example): stop here as the
    // player does. Going on without a window ended in an abort.
    if(allegro_init() != 0)
    {
        Z_message("Failed Init!\n");
        exit(1);
    }
    three_finger_flag=false;
    zcui_dialogs_enable_canvases(is_large ? 1.35f : 1.0f);
    register_bitmap_file_type("GIF",  load_gif, save_gif);
    jpgalleg_init();
    loadpng_init();
    zqeditor_register_image_loaders();
    
    //set_config_file("ag.cfg");
    set_config_file("zquest.cfg");
    if(install_timer() < 0)
    {
        Z_error(allegro_error);
        quit_game();
    }
    
    if(install_keyboard() < 0)
    {
        Z_error(allegro_error);
        quit_game();
    }
    
    if(install_mouse() < 0)
    {
        Z_error(allegro_error);
        quit_game();
    }
    
    enable_hardware_cursor();
    
    LOCK_VARIABLE(lastfps);
    
    LOCK_VARIABLE(framecnt);
    LOCK_FUNCTION(fps_callback);
    
    if(install_int_ex(fps_callback,SECS_TO_TIMER(1)))
    {
        Z_error("couldn't allocate timer");
        quit_game();
    }
    
    
    LOCK_VARIABLE(dclick_status);
    LOCK_VARIABLE(dclick_time);
    lock_dclick_function();
    install_int(dclick_check, 20);
    
    set_gfx_mode(GFX_TEXT,80,50,0,0);
    
    Z_message("OK\n");                                      // Initializing Allegro...
    
    Z_message("Loading data files:\n");
    
    resolve_password(datapwd);
    packfile_password(datapwd);
    
    
    sprintf(fontsdat_sig,"Fonts.Dat %s Build %d",VerStr(FONTSDAT_VERSION), FONTSDAT_BUILD);
    
    Z_message("Fonts.Dat...");
    
    if((fontsdata=load_datafile("fonts.dat"))==NULL)
    {
        Z_error("failed");
        quit_game();
    }
    
    if(strncmp((char*)fontsdata[0].dat,fontsdat_sig,24))
    {
        Z_error("\nIncompatible version of fonts.dat.\nPlease upgrade to %s Build %d",VerStr(FONTSDAT_VERSION), FONTSDAT_BUILD);
        quit_game();
    }
    
    Z_message("OK\n");
    
    Z_message("ZQuest.Dat...");
    
    if((zcdata=load_datafile("zquest.dat"))==NULL)
    {
        Z_error("failed");
        quit_game();
    }
    
    datafile_str=(char *)"zquest.dat";
    Z_message("OK\n");
    
    
    sprintf(qstdat_sig,"QST.Dat %s Build %d",VerStr(QSTDAT_VERSION), QSTDAT_BUILD);
    
    Z_message("QST.Dat...");
    PACKFILE *f=pack_fopen_password("qst.dat#_SIGNATURE", F_READ_PACKED, datapwd);
    
    if(!f)
    {
        Z_error("failed");
        quit_game();
    }
    
    char qstdat_read_sig[52];
    memset(qstdat_read_sig, 0, 52);
    int pos=0;
    
    while(!pack_feof(f))
    {
        if(!p_getc(&(qstdat_read_sig[pos++]),f,true))
        {
            pack_fclose(f);
            Z_error("failed");
            quit_game();
        }
    }
    
    pack_fclose(f);
    
    if(strncmp(qstdat_read_sig,qstdat_sig,22))
    {
        Z_error("\nIncompatible version of qst.dat.\nPlease upgrade to %s Build %d",VerStr(QSTDAT_VERSION), QSTDAT_BUILD);
        quit_game();
    }
    
    Z_message("OK\n");
    
    
    //setPackfilePassword(NULL);
    packfile_password("");
    
    sprintf(sfxdat_sig,"SFX.Dat %s Build %d",VerStr(SFXDAT_VERSION), SFXDAT_BUILD);
    
    Z_message("SFX.Dat...");
    
    if((sfxdata=load_datafile("sfx.dat"))==NULL)
    {
        Z_error("failed %s", allegro_error);
        quit_game();
    }
    
    if(strncmp((char*)sfxdata[0].dat,sfxdat_sig,22) || sfxdata[Z35].type != DAT_ID('S', 'A', 'M', 'P'))
    {
        Z_error("\nIncompatible version of sfx.dat.\nPlease upgrade to %s Build %d",VerStr(SFXDAT_VERSION), SFXDAT_BUILD);
        quit_game();
    }
    
    Z_message("OK\n");
    
    deffont=font;
    nfont = (FONT*)fontsdata[FONT_GUI_PROP].dat;
    font = nfont;
    pfont = (FONT*)fontsdata[FONT_8xPROP_THIN].dat;
    lfont = (FONT*)fontsdata[FONT_LARGEPROP].dat;
    lfont_l = (FONT*)fontsdata[FONT_LARGEPROP_L].dat;
    zfont = (FONT*)fontsdata[FONT_NES].dat;
    z3font = (FONT*)fontsdata[FONT_Z3].dat;
    z3smallfont = (FONT*)fontsdata[FONT_Z3SMALL].dat;
    mfont = (FONT*)fontsdata[FONT_MATRIX].dat;
    ztfont = (FONT*)fontsdata[FONT_ZTIME].dat;
    sfont = (FONT*)fontsdata[FONT_6x6].dat;
    sfont2 = (FONT*)fontsdata[FONT_6x4].dat;
    sfont3 = (FONT*)fontsdata[FONT_12x8].dat;
    spfont = (FONT*)fontsdata[FONT_6xPROP].dat;
    ssfont1 = (FONT*)fontsdata[FONT_SUBSCREEN1].dat;
    ssfont2 = (FONT*)fontsdata[FONT_SUBSCREEN2].dat;
    ssfont3 = (FONT*)fontsdata[FONT_SUBSCREEN3].dat;
    ssfont4 = (FONT*)fontsdata[FONT_SUBSCREEN4].dat;
    gblafont = (FONT*)fontsdata[FONT_GB_LA].dat;
    goronfont = (FONT*)fontsdata[FONT_GORON].dat;
    zoranfont = (FONT*)fontsdata[FONT_ZORAN].dat;
    hylian1font = (FONT*)fontsdata[FONT_HYLIAN1].dat;
    hylian2font = (FONT*)fontsdata[FONT_HYLIAN2].dat;
    hylian3font = (FONT*)fontsdata[FONT_HYLIAN3].dat;
    hylian4font = (FONT*)fontsdata[FONT_HYLIAN4].dat;
    gboraclefont = (FONT*)fontsdata[FONT_GB_ORACLE].dat;
    gboraclepfont = (FONT*)fontsdata[FONT_GB_ORACLE_P].dat;
    dsphantomfont = (FONT*)fontsdata[FONT_DS_PHANTOM].dat;
    dsphantompfont = (FONT*)fontsdata[FONT_DS_PHANTOM_P].dat;
    //Do not forhet to init the fonts! -Z
    
    for(int i=0; i<MAXCUSTOMTUNES; i++)
    {
        customtunes[i].data=NULL;
        midi_string[i+4]=customtunes[i].title;
    }
    
    for(int i=0; i<MAXCUSTOMTUNES; i++)
    {
        customtunes[i].data=NULL;
        screen_midi_string[i+5]=customtunes[i].title;
    }
    
    for(int i=0; i<4; i++)
    {
        for(int j=0; j<MAXSUBSCREENITEMS; j++)
        {
            memset(&custom_subscreen[i].objects[j],0,sizeof(subscreen_object));
        }
    }
    
    int helpsize = file_size_ex_password("zquest.txt","");
    
    if(helpsize==0)
    {
        Z_error("Error: zquest.txt not found.");
        quit_game();
    }
    
    helpbuf = (char*)zc_malloc(helpsize<65536?65536:helpsize*2+1);
    
    if(!helpbuf)
    {
        Z_error("Error allocating help buffer.");
        quit_game();
    }
    
    //if(!readfile("zquest.txt",helpbuf,helpsize))
    FILE *hb = fopen("zquest.txt", "r");
    
    if(!hb)
    {
        Z_error("Error loading zquest.txt.");
        quit_game();
    }
    
    char c = fgetc(hb);
    int index=0;
    
    while(!feof(hb))
    {
        helpbuf[index] = c;
        index++;
        c = fgetc(hb);
    }
    
    fclose(hb);
    
    helpbuf[helpsize]=0;
    helpstr = helpbuf;
    Z_message("OK\n");                                      // loading data files...
    
    init_qts();
    
    filepath[0]=temppath[0]=0;
    
#ifdef ALLEGRO_MACOSX
    const char *default_path="../../../";
    sprintf(filepath, "../../../");
    sprintf(temppath, "../");
#else
    const char *default_path="";
#endif
    
    strcpy(datapath,get_config_string("zquest",data_path_name,default_path));
    strcpy(midipath,get_config_string("zquest",midi_path_name,default_path));
    strcpy(imagepath,get_config_string("zquest",image_path_name,default_path));
    strcpy(tmusicpath,get_config_string("zquest",tmusic_path_name,default_path));
    chop_path(datapath);
    chop_path(midipath);
    chop_path(imagepath);
    chop_path(tmusicpath);
    
    MouseScroll                    = get_config_int("zquest","mouse_scroll",0);
    InvalidStatic                  = get_config_int("zquest","invalid_static",1);
    TileProtection                 = get_config_int("zquest","tile_protection",1);
    ShowGrid                       = get_config_int("zquest","show_grid",0);
    GridColor                      = get_config_int("zquest","grid_color",15);
    SnapshotFormat                 = get_config_int("zquest","snapshot_format",3);
    SavePaths                      = get_config_int("zquest","save_paths",1);
    CycleOn                        = get_config_int("zquest","cycle_on",1);
    Vsync                          = get_config_int("zquest","vsync",1)!=0;
    ShowFPS                        = get_config_int("zquest","showfps",0)!=0;
    ComboBrush                     = get_config_int("zquest","combo_brush",0);
    BrushPosition                  = get_config_int("zquest","brush_position",0);
    FloatBrush                     = get_config_int("zquest","float_brush",0);
    UseSmall                       = get_config_int("zquest","small",0);
    RulesetDialog                  = get_config_int("zquest","rulesetdialog",1);
    EnableTooltips                 = get_config_int("zquest","enable_tooltips",1);
    ShowFFScripts                  = get_config_int("zquest","showffscripts",1);
    ShowSquares                    = get_config_int("zquest","showsquares",1);
    ShowFFCs                       = get_config_int("zquest","showffcs",0);
    ShowScreenGrid                 = get_config_int("zquest","show_screen_grid",0);
    ShowRegionGrid                 = get_config_int("zquest","show_region_grid",1);
    ShowCurScreenOutline           = get_config_int("zquest","show_current_screen_outline",1);
    ViewLayer2BG                   = get_config_int("zquest","layer2_bg",0)?1:0;
    ViewLayer3BG                   = get_config_int("zquest","layer3_bg",0)?1:0;
    ActiveLayerHighlight           = get_config_int("zquest","hl_active_lyr",0);
    NoHighlightLayer0              = get_config_int("zquest","no_highlight_layer0",0)!=0;
    zq_view_dither                 = vbound(get_config_int("zquest","layer_dither_sz",3),0,16);
    ShowInfo                       = get_config_int("zquest","showinfo",1);
    InvalidStatic                  = vbound(get_config_int("zquest","invalid_bg",InvalidStatic ? 1 : 0),0,2);
    zq_options_load();
    linked_scrolling=get_config_int("zquest","linked_comboscroll",0)!=0;
    
    OpenLastQuest                  = get_config_int("zquest","open_last_quest",0);
    ShowMisalignments              = get_config_int("zquest","show_misalignments",0);
    AnimationOn                    = get_config_int("zquest","animation_on",1);
    AutoBackupRetention            = get_config_int("zquest","auto_backup_retention",2);
    AutoSaveInterval               = get_config_int("zquest","auto_save_interval",6);
    AutoSaveRetention              = get_config_int("zquest","auto_save_retention",2);
    UncompressedAutoSaves          = get_config_int("zquest","uncompressed_auto_saves",1);
    OverwriteProtection            = get_config_int("zquest","overwrite_prevention",0)!=0;
    ImportMapBias                  = get_config_int("zquest","import_map_bias",0);
    
    KeyboardRepeatDelay           = get_config_int("zquest","keyboard_repeat_delay",300);
    KeyboardRepeatRate            = get_config_int("zquest","keyboard_repeat_rate",80);
    
//  Frameskip                     = get_config_int("zquest","frameskip",0); //todo: this is not actually supported yet.
    RequestedFPS                  = get_config_int("zquest","fps",60);
    ForceExit                     = get_config_int("zquest","force_exit",0);
    
    //This is too much work to fix for 2.5. :| -Gleeok
    //zqColorDepth                  = get_config_int("zquest","zq_color_depth",8);
    
#ifdef _WIN32
    zqUseWin32Proc                 = get_config_int("zquest","zq_win_proc_fix",0);
    
    // This seems to fix some problems on Windows 7
    disable_direct_updating = (byte) get_config_int("graphics","disable_direct_updating",1);
#endif
    
    if(RequestedFPS < 12) RequestedFPS = 12;
    
    if(RequestedFPS > 60) RequestedFPS = 60;
    
    LOCK_VARIABLE(myvsync);
    LOCK_FUNCTION(myvsync_callback);
    
    if(install_int_ex(myvsync_callback,BPS_TO_TIMER(RequestedFPS)))
    {
        Z_error("couldn't allocate timer");
        quit_game();
    }
    
    // 1 <= zcmusic_bufsz <= 128
    zcmusic_bufsz = vbound(get_config_int("zquest","zqmusic_bufsz",64),1,128);
    int tempvalue                  = get_config_int("zquest","layer_mask",-1);
    int usefullscreen				 = get_config_int("zquest","fullscreen",0);
    fullscreen = usefullscreen;
    tempmode = (usefullscreen == 0 ? GFX_AUTODETECT_WINDOWED : GFX_AUTODETECT_FULLSCREEN);
    LayerMask[0]=byte(tempvalue&0xFF);
    LayerMask[1]=byte((tempvalue>>8)&0xFF);
    
    for(int x=0; x<7; x++)
    {
        LayerMaskInt[x]=get_bit(LayerMask,x);
    }
    
    DuplicateAction[0]             = get_config_int("zquest","normal_duplicate_action",2);
    DuplicateAction[1]             = get_config_int("zquest","horizontal_duplicate_action",0);
    DuplicateAction[2]             = get_config_int("zquest","vertical_duplicate_action",0);
    DuplicateAction[3]             = get_config_int("zquest","both_duplicate_action",0);
    LeechUpdate                    = get_config_int("zquest","leech_update",500);
    LeechUpdateTiles               = get_config_int("zquest","leech_update_tiles",1);
    OnlyCheckNewTilesForDuplicates = get_config_int("zquest","only_check_new_tiles_for_duplicates",0);
    gui_colorset                   = get_config_int("zquest","gui_colorset",0);
    
    strcpy(last_timed_save,get_config_string("zquest","last_timed_save",""));
    
    midi_volume                    = get_config_int("zquest", "midi", 255);
    //We need to remove all of the zeldadx refs to the config file for zquest. 
    
    set_keyboard_rate(KeyboardRepeatDelay,KeyboardRepeatRate);
    
    if(used_switch(argc,argv,"-small") || UseSmall==1)
    {
        is_large=false;
        BMM=1;
    }
    
    tooltip_box.x=-1;
    tooltip_box.y=-1;
    tooltip_box.w=0;
    tooltip_box.h=0;
    
    tooltip_trigger.x=-1;
    tooltip_trigger.y=-1;
    tooltip_trigger.w=0;
    tooltip_trigger.h=0;
    
    // what the Large layout changes, to go back to Small (zq_switch_layout)
    zcport_before_center_dialog = zq_remember_dialog;
    zq_remember_dialog(help_dlg);
    zq_remember_dialog(edit_zscript_dlg);
    zq_remember_dialog(editmsg_help_dlg);
    zq_remember_dialog(integrity_report_dlg);
    zq_apply_layout();
    
    for(int i=0; i<MAXFAVORITECOMBOS; ++i)
    {
        favorite_combos[i]=-1;
    }
    
    for(int i=0; i<MAXFAVORITECOMBOALIASES; ++i)
    {
        favorite_comboaliases[i]=-1;
    }
    
    char cmdnametitle[20];
    
    for(int x=0; x<MAXFAVORITECOMMANDS; ++x)
    {
        sprintf(cmdnametitle, "command%02d", x+1);
        favorite_commands[x]=get_config_int("zquest",cmdnametitle,0);
    }
    
    
    if(used_switch(argc,argv,"-d"))
    {
        resolve_password(zquestpwd);
        set_debug(!strcmp(zquestpwd,get_config_string("zquest","debug_this","")));
    }
    
    char qtnametitle[20];
    char qtpathtitle[20];
    
    for(int x=1; x<MAXQTS; ++x)
    {
        sprintf(qtnametitle, "%s%d", qtname_name, x);
        sprintf(qtpathtitle, "%s%d", qtpath_name, x);
        strcpy(QuestTemplates[x].name,get_config_string("zquest",qtnametitle,""));
        strcpy(QuestTemplates[x].path,get_config_string("zquest",qtpathtitle,""));
        
        if(QuestTemplates[x].name[0]==0)
        {
            qt_count=x;
            break;
        }
    }
    
    Z_message("Initializing sound driver... ");
    
    if(used_switch(argc,argv,"-s"))
    {
        Z_message("skipped\n");
    }
    else
    {
        if(install_sound(DIGI_AUTODETECT,DIGI_AUTODETECT,NULL))
        {
        
            Z_message("Sound driver not available.  Sound disabled.\n");
        }
        else
        {
            Z_message("OK\n");
        }
    }
    
    if(used_switch(argc,argv,"-q"))
    {
        Z_message("-q switch used, quitting program.\n");
        quit_game();
        exit(0);
    }
    
    zcmusic_init();
    
    switch(zqColorDepth) //defaults to 8bit
    {
    case 0:
        set_color_depth(desktop_color_depth());
        break;
        
    case 8:
        set_color_depth(8);
        break;
        
    case 15:
        set_color_depth(15);
        break;
        
    case 16:
        set_color_depth(16);
        break;
        
    case 24:
        set_color_depth(24);
        break;
        
    case 32:
        set_color_depth(32);
        break;
        
    default:
        zqColorDepth = 8;
        set_color_depth(8);
        break;
    }
    
    set_close_button_callback((void (*)()) hit_close_button);
    
#ifndef ALLEGRO_DOS
    zq_scale_small = get_config_int("zquest","scale",1);
    zq_scale_large = get_config_int("zquest","scale_large",1);
    zq_scale = is_large ? zq_scale_large : zq_scale_small;
    scale_arg = used_switch(argc,argv,"-scale");
    
    if(scale_arg && (argc>(scale_arg+1)))
    {
        scale_arg = atoi(argv[scale_arg+1]);
        
        if(scale_arg == 0)
        {
            scale_arg = 1;
        }
        
        zq_scale=scale_arg;
    }
    else
    {
        scale_arg = zq_scale;
    }
    
    zqwin_set_scale(scale_arg);
    
#endif
    
    if(used_switch(argc,argv,"-fullscreen"))
    {
        tempmode = GFX_AUTODETECT_FULLSCREEN;
        zqwin_set_scale(1);
    }
    else if(used_switch(argc,argv,"-windowed"))
    {
        tempmode=GFX_AUTODETECT_WINDOWED;
        zqwin_set_scale(scale_arg);
    }
    // The picture is scaled by the presenter: see Etc > Video Settings.
    zqwin_set_scale(1);
    
    /*if (tempmode==GFX_AUTODETECT_FULLSCREEN)
    {
    #ifdef ALLEGRO_MACOSX
    
      if(used_switch(argc,argv,"-small") || UseSmall == 1)
        scale_arg=2;
      else
        scale_arg=1;
    #else
      if (scale_arg>2)
      {
        scale_arg=1;
      }
    #endif
      zqwin_set_scale(scale_arg);
    }*/
    
    if(set_gfx_mode(tempmode,zq_screen_w*zqwin_scale,zq_screen_h*zqwin_scale,0,0)!=0)
    {
        Z_error(allegro_error);
        quit_game();
    }
    else
    {
        Z_message("gfx mode set at -%d %dbpp %d x %d \n",
                  tempmode, get_color_depth(), zq_screen_w*zqwin_scale, zq_screen_h*zqwin_scale);
        zc_place_window_on_display(get_config_int("zquest","window_display",0));
        //Z_message("OK\n");
    }
    
    scrtmp = screen;
    hw_screen = create_bitmap_ex(8, zq_screen_w, zq_screen_h);
    screen = hw_screen;
    hw_screen = scrtmp;
    scrtmp = screen;
    
    
    position_mouse(zq_screen_w/2,zq_screen_h/2);
    
    center_zq_class_dialogs();
    center_zq_custom_dialogs();
    center_zq_files_dialogs();
    center_zq_subscreen_dialogs();
    center_zq_tiles_dialogs();
    center_zquest_dialogs();
    
    screen2 = create_bitmap_ex(8,zq_screen_w,zq_screen_h);
    tmp_scr = create_bitmap_ex(8,zq_screen_w,zq_screen_h);
    menu1 = create_bitmap_ex(8,zq_screen_w,zq_screen_h);
    clear_bitmap(menu1);
    menu3 = create_bitmap_ex(8,zq_screen_w,zq_screen_h);
    mapscreenbmp = create_bitmap_ex(8,16*(showedges?18:16),16*(showedges?13:11));
    dmapbmp_small = create_bitmap_ex(8,65,33);
    dmapbmp_large = create_bitmap_ex(8,(is_large?177:113),(is_large?81:57));
    brushbmp = create_bitmap_ex(8,256*mapscreensize, 176*mapscreensize);
    brushscreen = create_bitmap_ex(8,(256+(showedges?16:0))*mapscreensize, (176+(showedges?16:0))*mapscreensize);
    tooltipbmp = create_bitmap_ex(8,256,256); // Decrease size at your own risk.
    clear_bitmap(tooltipbmp);
    
    if(!screen2 || !tmp_scr || !menu1 || !menu3 || !dmapbmp_large || !dmapbmp_large || !brushbmp || !brushscreen)// || !brushshadowbmp )
    {
        Z_message("Error creating bitmaps\n");
        allegro_exit();
        quit_game();
        return 1;
    }
    
    set_palette((RGB*)zcdata[PAL_ZQUEST].dat);
    get_palette(RAMpal);
    
    switch(gui_colorset)
    {
        /*
          enum
          {
          jcBOX, jcLIGHT, jcMEDLT, jcMEDDARK, jcDARK, jcBOXFG,
          jcTITLEL, jcTITLER, jcTITLEFG, jcTEXTBG, jcTEXTFG, jcSELBG, jcSELFG,
          jcMAX
          };
          */
    case 1:  //Windows 98
    {
        RAMpal[dvc(1)] = _RGB(0*63/255,   0*63/255,   0*63/255);
        RAMpal[dvc(2)] = _RGB(128*63/255, 128*63/255, 128*63/255);
        RAMpal[dvc(3)] = _RGB(192*63/255, 192*63/255, 192*63/255);
        RAMpal[dvc(4)] = _RGB(223*63/255, 223*63/255, 223*63/255);
        RAMpal[dvc(5)] = _RGB(255*63/255, 255*63/255, 255*63/255);
        RAMpal[dvc(6)] = _RGB(255*63/255, 255*63/255, 225*63/255);
        RAMpal[dvc(7)] = _RGB(255*63/255, 225*63/255, 160*63/255);
        RAMpal[dvc(8)] = _RGB(0*63/255,   0*63/255,  80*63/255);
        
        byte palrstart=  0*63/255, palrend=166*63/255,
             palgstart=  0*63/255, palgend=202*63/255,
             palbstart=128*63/255, palbend=240*63/255,
             paldivs=7;
             
        for(int i=0; i<paldivs; i++)
        {
            RAMpal[dvc(15-paldivs+1)+i].r = palrstart+((palrend-palrstart)*i/(paldivs-1));
            RAMpal[dvc(15-paldivs+1)+i].g = palgstart+((palgend-palgstart)*i/(paldivs-1));
            RAMpal[dvc(15-paldivs+1)+i].b = palbstart+((palbend-palbstart)*i/(paldivs-1));
        }
        
        jwin_pal[jcBOX]    =dvc(3);
        jwin_pal[jcLIGHT]  =dvc(5);
        jwin_pal[jcMEDLT]  =dvc(4);
        jwin_pal[jcMEDDARK]=dvc(2);
        jwin_pal[jcDARK]   =dvc(1);
        jwin_pal[jcBOXFG]  =dvc(1);
        jwin_pal[jcTITLEL] =dvc(9);
        jwin_pal[jcTITLER] =dvc(15);
        jwin_pal[jcTITLEFG]=dvc(7);
        jwin_pal[jcTEXTBG] =dvc(5);
        jwin_pal[jcTEXTFG] =dvc(1);
        jwin_pal[jcSELBG]  =dvc(8);
        jwin_pal[jcSELFG]  =dvc(6);
    }
    break;
    
    case 2:  //Windows 99
    {
        RAMpal[dvc(1)] = _RGB(0*63/255,   0*63/255,   0*63/255);
        RAMpal[dvc(2)] = _RGB(64*63/255,  64*63/255,  64*63/255);
        RAMpal[dvc(3)] = _RGB(128*63/255, 128*63/255, 128*63/255);
        RAMpal[dvc(4)] = _RGB(192*63/255, 192*63/255, 192*63/255);
        RAMpal[dvc(5)] = _RGB(223*63/255, 223*63/255, 223*63/255);
        RAMpal[dvc(6)] = _RGB(255*63/255, 255*63/255, 255*63/255);
        RAMpal[dvc(7)] = _RGB(255*63/255, 255*63/255, 225*63/255);
        RAMpal[dvc(8)] = _RGB(255*63/255, 225*63/255, 160*63/255);
        RAMpal[dvc(9)] = _RGB(0*63/255,   0*63/255,  80*63/255);
        
        byte palrstart=  0*63/255, palrend=166*63/255,
             palgstart=  0*63/255, palgend=202*63/255,
             palbstart=128*63/255, palbend=240*63/255,
             paldivs=6;
             
        for(int i=0; i<paldivs; i++)
        {
            RAMpal[dvc(15-paldivs+1)+i].r = palrstart+((palrend-palrstart)*i/(paldivs-1));
            RAMpal[dvc(15-paldivs+1)+i].g = palgstart+((palgend-palgstart)*i/(paldivs-1));
            RAMpal[dvc(15-paldivs+1)+i].b = palbstart+((palbend-palbstart)*i/(paldivs-1));
        }
        
        jwin_pal[jcBOX]    =dvc(4);
        jwin_pal[jcLIGHT]  =dvc(6);
        jwin_pal[jcMEDLT]  =dvc(5);
        jwin_pal[jcMEDDARK]=dvc(3);
        jwin_pal[jcDARK]   =dvc(2);
        jwin_pal[jcBOXFG]  =dvc(1);
        jwin_pal[jcTITLEL] =dvc(10);
        jwin_pal[jcTITLER] =dvc(15);
        jwin_pal[jcTITLEFG]=dvc(8);
        jwin_pal[jcTEXTBG] =dvc(6);
        jwin_pal[jcTEXTFG] =dvc(1);
        jwin_pal[jcSELBG]  =dvc(9);
        jwin_pal[jcSELFG]  =dvc(7);
    }
    break;
    
    case 3:  //Windows 2000 Blue
    {
        RAMpal[dvc(1)] = _RGB(0*63/255,   0*63/255,   0*63/255);
        RAMpal[dvc(2)] = _RGB(16*63/255,  15*63/255, 116*63/255);
        RAMpal[dvc(3)] = _RGB(82*63/255,  80*63/255, 182*63/255);
        RAMpal[dvc(4)] = _RGB(162*63/255, 158*63/255, 250*63/255);
        RAMpal[dvc(5)] = _RGB(255*63/255, 255*63/255, 255*63/255);
        RAMpal[dvc(6)] = _RGB(255*63/255, 255*63/255, 127*63/255);
        RAMpal[dvc(7)] = _RGB(255*63/255, 225*63/255,  63*63/255);
        RAMpal[dvc(8)] = _RGB(0*63/255,   0*63/255,  80*63/255);
        
        byte palrstart=  0*63/255, palrend=162*63/255,
             palgstart=  0*63/255, palgend=158*63/255,
             palbstart= 80*63/255, palbend=250*63/255,
             paldivs=7;
             
        for(int i=0; i<paldivs; i++)
        {
            RAMpal[dvc(15-paldivs+1)+i].r = palrstart+((palrend-palrstart)*i/(paldivs-1));
            RAMpal[dvc(15-paldivs+1)+i].g = palgstart+((palgend-palgstart)*i/(paldivs-1));
            RAMpal[dvc(15-paldivs+1)+i].b = palbstart+((palbend-palbstart)*i/(paldivs-1));
        }
        
        jwin_pal[jcBOX]    =dvc(4);
        jwin_pal[jcLIGHT]  =dvc(5);
        jwin_pal[jcMEDLT]  =dvc(4);
        jwin_pal[jcMEDDARK]=dvc(3);
        jwin_pal[jcDARK]   =dvc(2);
        jwin_pal[jcBOXFG]  =dvc(1);
        jwin_pal[jcTITLEL] =dvc(9);
        jwin_pal[jcTITLER] =dvc(15);
        jwin_pal[jcTITLEFG]=dvc(7);
        jwin_pal[jcTEXTBG] =dvc(5);
        jwin_pal[jcTEXTFG] =dvc(1);
        jwin_pal[jcSELBG]  =dvc(8);
        jwin_pal[jcSELFG]  =dvc(6);
    }
    break;
    
    case 687:  //Windows 2000 Gold (6-87 was the North American release date of LoZ)
    {
        RAMpal[dvc(1)] = _RGB(0*63/255,   0*63/255,   0*63/255);
        RAMpal[dvc(2)] = _RGB(64*63/255,  64*63/255,  43*63/255);
        RAMpal[dvc(3)] = _RGB(170*63/255, 154*63/255,  96*63/255);
        RAMpal[dvc(4)] = _RGB(223*63/255, 200*63/255, 128*63/255); // Old Gold
        RAMpal[dvc(5)] = _RGB(240*63/255, 223*63/255, 136*63/255);
        RAMpal[dvc(6)] = _RGB(255*63/255, 223*63/255, 128*63/255);
        RAMpal[dvc(7)] = _RGB(255*63/255, 223*63/255, 128*63/255);
        RAMpal[dvc(8)] = _RGB(255*63/255, 225*63/255, 160*63/255);
        RAMpal[dvc(9)] = _RGB(80*63/255,  80*63/255,   0*63/255);
        
        byte palrstart=128*63/255, palrend=240*63/255,
             palgstart=128*63/255, palgend=202*63/255,
             palbstart=  0*63/255, palbend=166*63/255,
             paldivs=6;
             
        for(int i=0; i<paldivs; i++)
        {
            RAMpal[dvc(15-paldivs+1)+i].r = palrstart+((palrend-palrstart)*i/(paldivs-1));
            RAMpal[dvc(15-paldivs+1)+i].g = palgstart+((palgend-palgstart)*i/(paldivs-1));
            RAMpal[dvc(15-paldivs+1)+i].b = palbstart+((palbend-palbstart)*i/(paldivs-1));
        }
        
        jwin_pal[jcBOX]    =dvc(4);
        jwin_pal[jcLIGHT]  =dvc(6);
        jwin_pal[jcMEDLT]  =dvc(5);
        jwin_pal[jcMEDDARK]=dvc(3);
        jwin_pal[jcDARK]   =dvc(2);
        jwin_pal[jcBOXFG]  =dvc(1);
        jwin_pal[jcTITLEL] =dvc(10);
        jwin_pal[jcTITLER] =dvc(15);
        jwin_pal[jcTITLEFG]=dvc(8);
        jwin_pal[jcTEXTBG] =dvc(6);
        jwin_pal[jcTEXTFG] =dvc(1);
        jwin_pal[jcSELBG]  =dvc(9);
        jwin_pal[jcSELFG]  =dvc(7);
    }
    break;
    
    case 4104:  //Windows 2000 Easter (4-1-04 is April Fools Day, the date of this release)
    {
        RAMpal[dvc(1)] = _RGB(0*63/255,   0*63/255,   0*63/255);
        RAMpal[dvc(2)] = _RGB(64*63/255,  64*63/255,  64*63/255);
        RAMpal[dvc(3)] = _RGB(128*63/255, 128*63/255, 128*63/255);
        RAMpal[dvc(4)] = _RGB(252*63/255, 186*63/255, 188*63/255);
        RAMpal[dvc(5)] = _RGB(254*63/255, 238*63/255, 238*63/255);
        RAMpal[dvc(6)] = _RGB(244*63/255, 243*63/255, 161*63/255);
        RAMpal[dvc(7)] = _RGB(120*63/255, 173*63/255, 189*63/255);
        RAMpal[dvc(8)] = _RGB(220*63/255, 183*63/255, 227*63/255);
        
        byte palrstart=244*63/255, palrend=220*63/255,
             palgstart=243*63/255, palgend=183*63/255,
             palbstart=161*63/255, palbend=227*63/255,
             paldivs=7;
             
        for(int i=0; i < paldivs; i++)
        {
            RAMpal[dvc(15-paldivs+1)+i].r = palrstart+((palrend-palrstart)*i/(paldivs-1));
            RAMpal[dvc(15-paldivs+1)+i].g = palgstart+((palgend-palgstart)*i/(paldivs-1));
            RAMpal[dvc(15-paldivs+1)+i].b = palbstart+((palbend-palbstart)*i/(paldivs-1));
        }
        
        jwin_pal[jcBOX]    =dvc(4);
        jwin_pal[jcLIGHT]  =dvc(5);
        jwin_pal[jcMEDLT]  =dvc(4);
        jwin_pal[jcMEDDARK]=dvc(3);
        jwin_pal[jcDARK]   =dvc(2);
        jwin_pal[jcBOXFG]  =dvc(7);
        jwin_pal[jcTITLEL] =dvc(9);
        jwin_pal[jcTITLER] =dvc(15);
        jwin_pal[jcTITLEFG]=dvc(7);
        jwin_pal[jcTEXTBG] =dvc(5);
        jwin_pal[jcTEXTFG] =dvc(7);
        jwin_pal[jcSELBG]  =dvc(8);
        jwin_pal[jcSELFG]  =dvc(6);
    }
    break;
    
    case 99:  //User Defined
    {
	char themefile[2048] = {0};
	strcpy(themefile,get_config_string("Theme","theme_filename",""));
	
	if ( themefile[0] == NULL )
	{
		RAMpal[dvc(1)] = _RGB(get_config_int("Theme","dvc1_r",4),get_config_int("Theme","dvc1_g",38),get_config_int("Theme","dvc1_b",46)); //box fg is text
		RAMpal[dvc(2)] = _RGB(get_config_int("Theme","dvc2_r",(16*63/255)), get_config_int("Theme","dvc2_g",(10*63/255)), get_config_int("Theme","dvc2_b",0));
		RAMpal[dvc(3)] = _RGB(get_config_int("Theme","dvc3_r",17),get_config_int("Theme","dvc3_g",20),get_config_int("Theme","dvc3_b",20)); //slate
		RAMpal[dvc(4)] = _RGB(get_config_int("Theme","dvc4_r",13),get_config_int("Theme","dvc4_g",14),get_config_int("Theme","dvc4_b",14)); //menu background
		RAMpal[dvc(5)] = _RGB(get_config_int("Theme","dvc5_r",0),get_config_int("Theme","dvc5_g",0),get_config_int("Theme","dvc5_b",0));//menu text bg
		RAMpal[dvc(6)] = _RGB(get_config_int("Theme","dvc6_r",13),get_config_int("Theme","dvc6_g",14),get_config_int("Theme","dvc6_b",14));//menu selected text
		RAMpal[dvc(7)] = _RGB(get_config_int("Theme","dvc7_r",42),get_config_int("Theme","dvc7_g",60),get_config_int("Theme","dvc7_b",48));
		RAMpal[dvc(8)] = _RGB(get_config_int("Theme","dvc8_r",6),get_config_int("Theme","dvc8_g",49),get_config_int("Theme","dvc8_b",35));//highlight on selected menu text
		
		byte palrstart= 10*63/255, palrend=166*63/255,
		     palgstart= 36*63/255, palgend=202*63/255,
		     palbstart=106*63/255, palbend=240*63/255,
		     paldivs=7;
	       
		jwin_pal[jcBOX]    =dvc(get_config_int("Theme","jcbox",4));
		jwin_pal[jcLIGHT]  =dvc(get_config_int("Theme","jclight",5));
		jwin_pal[jcMEDLT]  =dvc(get_config_int("Theme","jcmedlt",4));
		jwin_pal[jcMEDDARK]=dvc(get_config_int("Theme","jcmeddark",3));
		jwin_pal[jcDARK]   =dvc(get_config_int("Theme","jcdark",2));
		jwin_pal[jcBOXFG]  =dvc(get_config_int("Theme","jcboxfg",1));
		jwin_pal[jcTITLEL] =dvc(get_config_int("Theme","jctitlel",3));
		jwin_pal[jcTITLER] =dvc(get_config_int("Theme","jctitler",5));
		jwin_pal[jcTITLEFG]=dvc(get_config_int("Theme","jctitlefg",7));
		jwin_pal[jcTEXTBG] =dvc(get_config_int("Theme","jctextbg",5));
		jwin_pal[jcTEXTFG] =dvc(get_config_int("Theme","jctextfg",1));
		jwin_pal[jcSELBG]  =dvc(get_config_int("Theme","jcselbg",8));
		jwin_pal[jcSELFG]  =dvc(get_config_int("Theme","jcselfg",6));
		
	}
	else
	{
		set_config_file(themefile);
		RAMpal[dvc(1)] = _RGB(get_config_int("Theme","dvc1_r",4),get_config_int("Theme","dvc1_g",38),get_config_int("Theme","dvc1_b",46)); //box fg is text
		RAMpal[dvc(2)] = _RGB(get_config_int("Theme","dvc2_r",(16*63/255)), get_config_int("Theme","dvc2_g",(10*63/255)), get_config_int("Theme","dvc2_b",0));
		RAMpal[dvc(3)] = _RGB(get_config_int("Theme","dvc3_r",17),get_config_int("Theme","dvc3_g",20),get_config_int("Theme","dvc3_b",20)); //slate
		RAMpal[dvc(4)] = _RGB(get_config_int("Theme","dvc4_r",13),get_config_int("Theme","dvc4_g",14),get_config_int("Theme","dvc4_b",14)); //menu background
		RAMpal[dvc(5)] = _RGB(get_config_int("Theme","dvc5_r",0),get_config_int("Theme","dvc5_g",0),get_config_int("Theme","dvc5_b",0));//menu text bg
		RAMpal[dvc(6)] = _RGB(get_config_int("Theme","dvc6_r",13),get_config_int("Theme","dvc6_g",14),get_config_int("Theme","dvc6_b",14));//menu selected text
		RAMpal[dvc(7)] = _RGB(get_config_int("Theme","dvc7_r",42),get_config_int("Theme","dvc7_g",60),get_config_int("Theme","dvc7_b",48));
		RAMpal[dvc(8)] = _RGB(get_config_int("Theme","dvc8_r",6),get_config_int("Theme","dvc8_g",49),get_config_int("Theme","dvc8_b",35));//highlight on selected menu text
		
		byte palrstart= 10*63/255, palrend=166*63/255,
		     palgstart= 36*63/255, palgend=202*63/255,
		     palbstart=106*63/255, palbend=240*63/255,
		     paldivs=7;
	       
		jwin_pal[jcBOX]    =dvc(get_config_int("Theme","jcbox",4));
		jwin_pal[jcLIGHT]  =dvc(get_config_int("Theme","jclight",5));
		jwin_pal[jcMEDLT]  =dvc(get_config_int("Theme","jcmedlt",4));
		jwin_pal[jcMEDDARK]=dvc(get_config_int("Theme","jcmeddark",3));
		jwin_pal[jcDARK]   =dvc(get_config_int("Theme","jcdark",2));
		jwin_pal[jcBOXFG]  =dvc(get_config_int("Theme","jcboxfg",1));
		jwin_pal[jcTITLEL] =dvc(get_config_int("Theme","jctitlel",3));
		jwin_pal[jcTITLER] =dvc(get_config_int("Theme","jctitler",5));
		jwin_pal[jcTITLEFG]=dvc(get_config_int("Theme","jctitlefg",7));
		jwin_pal[jcTEXTBG] =dvc(get_config_int("Theme","jctextbg",5));
		jwin_pal[jcTEXTFG] =dvc(get_config_int("Theme","jctextfg",1));
		jwin_pal[jcSELBG]  =dvc(get_config_int("Theme","jcselbg",8));
		jwin_pal[jcSELFG]  =dvc(get_config_int("Theme","jcselfg",6));
		set_config_file("zquest.cfg"); //shift back when done
	}
    }
    break;
    
    case 2019:  //2.55 DARK Theme
    {
	   
        RAMpal[dvc(1)] = _RGB(4,38,46); //box fg is text
        RAMpal[dvc(2)] = _RGB(16*63/255, 10*63/255, 0*63/255);
        RAMpal[dvc(3)] = _RGB(17,20,20); //slate
        RAMpal[dvc(4)] = _RGB(13,14,14); //menu background
        RAMpal[dvc(5)] = _RGB(0,0,0);//menu text bg
        RAMpal[dvc(6)] = _RGB(13,14,14);//menu selected text
        RAMpal[dvc(7)] = _RGB(42,60,48);
        RAMpal[dvc(8)] = _RGB(6,49,35);//highlight on selected menu text
        
        byte palrstart= 10*63/255, palrend=166*63/255,
             palgstart= 36*63/255, palgend=202*63/255,
             palbstart=106*63/255, palbend=240*63/255,
             paldivs=7;
       
        jwin_pal[jcBOX]    =dvc(4);
        jwin_pal[jcLIGHT]  =dvc(5);
        jwin_pal[jcMEDLT]  =dvc(4);
        jwin_pal[jcMEDDARK]=dvc(3);
        jwin_pal[jcDARK]   =dvc(2);
        jwin_pal[jcBOXFG]  =dvc(1);
        jwin_pal[jcTITLEL] =dvc(3);
        jwin_pal[jcTITLER] =dvc(5);
        jwin_pal[jcTITLEFG]=dvc(7);
        jwin_pal[jcTEXTBG] =dvc(5);
        jwin_pal[jcTEXTFG] =dvc(1);
        jwin_pal[jcSELBG]  =dvc(8);
        jwin_pal[jcSELFG]  =dvc(6);
    }
    break;
    
    
    
    
    case 201018:  //20-oct-2018, PureZC Expo
    {
	    //16,10,0; dark chocolate
	    //39,19,0 chocolate
	    //63,23,0 orange
	    //46,32,4 tan
        RAMpal[dvc(1)] = _RGB(63,23,0); //box fg is text
        RAMpal[dvc(2)] = _RGB(16*63/255, 10*63/255, 0*63/255);
        RAMpal[dvc(3)] = _RGB(39,19,0);
       // pal[dvc(4)] = _RGB(212*63/255, 208*63/255, 200*63/255);
        RAMpal[dvc(4)] = _RGB(16,10,0); //menu background
        RAMpal[dvc(5)] = _RGB(0,0,0);
        //pal[dvc(5)] = _RGB(63*63/255, 23*63/255, 0*63/255);
        //pal[dvc(5)] = _
        RAMpal[dvc(6)] = _RGB(0,0,0);
        RAMpal[dvc(7)] = _RGB(255*63/255, 225*63/255, 160*63/255);
        RAMpal[dvc(8)] = _RGB(63,49,0);
        
        byte palrstart= 10*63/255, palrend=166*63/255,
             palgstart= 36*63/255, palgend=202*63/255,
             palbstart=106*63/255, palbend=240*63/255,
             paldivs=7;
        /*     
        for(int i=0; i<paldivs; i++)
        {
            pal[dvc(15-paldivs+1)+i].r = palrstart+((palrend-palrstart)*i/(paldivs-1));
            pal[dvc(15-paldivs+1)+i].g = palgstart+((palgend-palgstart)*i/(paldivs-1));
            pal[dvc(15-paldivs+1)+i].b = palbstart+((palbend-palbstart)*i/(paldivs-1));
        }
        */
        jwin_pal[jcBOX]    =dvc(4);
        jwin_pal[jcLIGHT]  =dvc(5);
        jwin_pal[jcMEDLT]  =dvc(4);
        jwin_pal[jcMEDDARK]=dvc(3);
        jwin_pal[jcDARK]   =dvc(2);
        jwin_pal[jcBOXFG]  =dvc(1);
        jwin_pal[jcTITLEL] =dvc(3);
        jwin_pal[jcTITLER] =dvc(3);
        jwin_pal[jcTITLEFG]=dvc(7);
        jwin_pal[jcTEXTBG] =dvc(5);
        jwin_pal[jcTEXTFG] =dvc(1);
        jwin_pal[jcSELBG]  =dvc(8);
        jwin_pal[jcSELFG]  =dvc(6);
    }
    break;
    
    default:  //Windows 2000
    {
        RAMpal[dvc(1)] = _RGB(0*63/255,   0*63/255,   0*63/255);
        RAMpal[dvc(2)] = _RGB(66*63/255,  65*63/255,  66*63/255);
        RAMpal[dvc(3)] = _RGB(132*63/255, 130*63/255, 132*63/255);
        RAMpal[dvc(4)] = _RGB(212*63/255, 208*63/255, 200*63/255);
        RAMpal[dvc(5)] = _RGB(255*63/255, 255*63/255, 255*63/255);
        RAMpal[dvc(6)] = _RGB(255*63/255, 255*63/255, 225*63/255);
        RAMpal[dvc(7)] = _RGB(255*63/255, 225*63/255, 160*63/255);
        RAMpal[dvc(8)] = _RGB(0*63/255,   0*63/255,  80*63/255);
        
        byte palrstart= 10*63/255, palrend=166*63/255,
             palgstart= 36*63/255, palgend=202*63/255,
             palbstart=106*63/255, palbend=240*63/255,
             paldivs=7;
             
        for(int i=0; i<paldivs; i++)
        {
            RAMpal[dvc(15-paldivs+1)+i].r = palrstart+((palrend-palrstart)*i/(paldivs-1));
            RAMpal[dvc(15-paldivs+1)+i].g = palgstart+((palgend-palgstart)*i/(paldivs-1));
            RAMpal[dvc(15-paldivs+1)+i].b = palbstart+((palbend-palbstart)*i/(paldivs-1));
        }
        
        jwin_pal[jcBOX]    =dvc(4);
        jwin_pal[jcLIGHT]  =dvc(5);
        jwin_pal[jcMEDLT]  =dvc(4);
        jwin_pal[jcMEDDARK]=dvc(3);
        jwin_pal[jcDARK]   =dvc(2);
        jwin_pal[jcBOXFG]  =dvc(1);
        jwin_pal[jcTITLEL] =dvc(9);
        jwin_pal[jcTITLER] =dvc(15);
        jwin_pal[jcTITLEFG]=dvc(7);
        jwin_pal[jcTEXTBG] =dvc(5);
        jwin_pal[jcTEXTFG] =dvc(1);
        jwin_pal[jcSELBG]  =dvc(8);
        jwin_pal[jcSELFG]  =dvc(6);
    }
    break;
    }
    
    gui_bg_color=jwin_pal[jcBOX];
    gui_fg_color=jwin_pal[jcBOXFG];
    gui_mg_color=jwin_pal[jcMEDDARK];
    
    jwin_set_colors(jwin_pal);
    zq_ui_capture_user_look();  // 2.53.1's interface shows these colours
    set_palette(RAMpal);
    clear_to_color(screen,vc(0));
    
    //clear the midis (to keep loadquest from crashing by trying to destroy a garbage midi)
    for(int i=0; i<MAXCUSTOMMIDIS_ZQ; ++i)
    {
        customtunes[i].data=NULL;
    }
    
    for(int i=0; i<WAV_COUNT; i++)
    {
        customsfxdata[i].data=NULL;
        sfx_string[i] = new char[37];   // 36 characters and the terminator (readsfx in qst.cpp)
        memset(sfx_string[i], 0, 37);
    }
    
    for(int i=0; i<WPNCNT; i++)
    {
        weapon_string[i] = new char[64];
        memset(weapon_string[i], 0, 64);
    }
    
    for(int i=0; i<ITEMCNT; i++)
    {
        item_string[i] = new char[64];
        memset(item_string[i], 0, 64);
    }
    
    for(int i=0; i<eMAXGUYS; i++)
    {
        guy_string[i] = new char[64];
        memset(guy_string[i], 0, 64);
    }
    
    for(int i=0; i<512; i++)
    {
        ffscripts[i] = new ffscript[1];
        ffscripts[i][0].command = 0xFFFF;
    }
    
    for(int i=0; i<256; i++)
    {
        itemscripts[i] = new ffscript[1];
        itemscripts[i][0].command = 0xFFFF;
    }
    
    for(int i=0; i<256; i++)
    {
        guyscripts[i] = new ffscript[1];
        guyscripts[i][0].command = 0xFFFF;
    }
    
    for(int i=0; i<256; i++)
    {
        wpnscripts[i] = new ffscript[1];
        wpnscripts[i][0].command = 0xFFFF;
    }
    
    for(int i=0; i<256; i++)
    {
        screenscripts[i] = new ffscript[1];
        screenscripts[i][0].command = 0xFFFF;
    }
    
    for(int i=0; i<3; i++)
    {
        globalscripts[i] = new ffscript[1];
        globalscripts[i][0].command = 0xFFFF;
    }
    
    for(int i=0; i<3; i++)
    {
        linkscripts[i] = new ffscript[1];
        linkscripts[i][0].command = 0xFFFF;
    }
    
    zScript = std::string();
    strcpy(zScriptBytes, "0 Bytes in Buffer");
    
    load_mice();
    gui_mouse_focus=0;
    set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
    show_mouse(screen);
    //Display annoying beta warning message
#if IS_BETA
    char *curcontrol = getBetaControlString();
    const char *oldcontrol = get_config_string("zquest", "beta_warning", "");
    
    if(strcmp(curcontrol, oldcontrol))
    {
        jwin_alert("       !!WARNING - This is BETA!!", "This version of ZQuest might corrupt your quest or crash.", "Features might change or disappear with no warning.", "Build quests at your OWN RISK!", "OK", NULL, 0, 0, lfont);
    }
    
    delete[] curcontrol;
#endif
    
    // A bit of festivity
    {
        time_t rawtime;
        time(&rawtime);
        
        if(strncmp(ctime(&rawtime)+4,"Jan  1",6)==0)
        {
            jwin_alert("Hooray!", "Happy New Year!", NULL, NULL, "OK", NULL, 0, 0, lfont);
        }
    }
    
    load_icons();
    bool load_last_timed_save=false;
    
    if((last_timed_save[0]!=0)&&(exists(last_timed_save)))
    {
        if(jwin_alert("ZQuest","It appears that ZQuest crashed last time.","Would you like to load the last timed save?",NULL,"&Yes","&No",'y','n',lfont)==1)
        {
            int ret = load_quest(last_timed_save,true,true);
            
            if(ret == qe_OK)
            {
                replace_extension(filepath,last_timed_save,"qst",2047);
                load_last_timed_save=true;
                saved=false;
            }
            else if(ret != qe_cancel)
            {
                jwin_alert("Error","Unable to reload the last timed save.",NULL,NULL,"OK",NULL,13,27,lfont);
            }
        }
    }
    
    if(!load_last_timed_save)
    {
        strcpy(filepath,get_config_string("zquest",last_quest_name,""));

        zq_test_switches(argc, argv);       // -resave, -qst-...: these end the program (port/zqeditor)

        if(argc>1 && argv[1][0]!='-')
        {
            replace_extension(temppath,argv[1],"qst",2047);
#if !defined(_WIN32)
            // Linux and macOS: a quest named "QUEST.QST" opens as itself (as on Windows);
            // "QUEST.qst" would be another file on a case-sensitive file system.
            if(!stricmp(get_extension(argv[1]),"qst") && exists(argv[1]))
            {
                strncpy(temppath,argv[1],2047);
                temppath[2047]=0;
            }
#endif
            int ret = load_quest(temppath,true,true);
            
            if(ret == qe_OK)
            {
                first_save=true;
                strcpy(filepath,temppath);
                refresh(rALL);
            }
        }
        else if(OpenLastQuest&&filepath[0]&&exists(filepath)&&!used_switch(argc,argv,"-new"))
        {
            int ret = load_quest(filepath,true,true);
            
            if(ret == qe_OK)
            {
                first_save=true;
                refresh(rALL);
            }
            else
            {
                filepath[0]=temppath[0]=0;
                first_save=false;
#ifdef ALLEGRO_MACOSX
                sprintf(filepath, "../../../");
                sprintf(temppath, "../");
#endif
            }
        }
        else
        {
            init_quest(NULL);
            
            // (not before the quest browser, which 3.0's interface starts with: below)
            if(RulesetDialog && (used_switch(argc,argv,"-new") || !zq_ui_will_show("@open_file")))
                PickRuleset();
                
            //otherwise the blank quest gets the name of the last loaded quest... not good! -DD
            filepath[0]=temppath[0]=0;
            first_save=false;
#ifdef ALLEGRO_MACOSX
            sprintf(filepath, "../../../");
            sprintf(temppath, "../");
#endif
        }
    }
    
    for(int x=0; x<MAXITEMS; x++)
    {
        lens_hint_item[x][0]=0;
        lens_hint_item[x][1]=0;
    }
    
    for(int x=0; x<MAXWPNS; x++)
    {
        lens_hint_weapon[x][0]=0;
        lens_hint_weapon[x][1]=0;
    }
    
    load_selections();
    load_arrows();
    clear_to_color(menu1,vc(0));
    refresh(rALL);
    zcui_dialogs_enable_canvases(is_large ? 1.35f : 1.0f);
    zcui_dialogs_mark_overlay(dialogs);
    DIALOG_PLAYER *player2=init_dialog(dialogs,-1);
    
    get_palette(RAMpal);
    
    rgb_map = &zq_rgb_table;
    
    Map.setCurrMap(zinit.last_map);
    Map.setCurrScr(zinit.last_screen);
    //  setup_combo_animations();
    refresh(rALL);
    brush_width_menu[0].flags=D_SELECTED;
    brush_height_menu[0].flags=D_SELECTED;
    fill_menu[1].flags=D_SELECTED;
    
    rebuild_trans_table();
    
    set_display_switch_mode(SWITCH_BACKGROUND);
    set_display_switch_callback(SWITCH_OUT, switch_out);
    set_display_switch_callback(SWITCH_IN, switch_in);
    
    quit=!update_dialog(player2);
    //clear_keybuf();
    etc_menu[10].flags=commands[cmdChangeTrack].flags=D_DISABLED;
    
    fix_drawing_mode_menu();
    zq_recent_load();
    zq_ui_follow_quest();       // the interface of the open quest's build (or the one picked)

    // Started without a quest: 3.0's interface asks for one. (Closed, ZQuest stays, with an empty quest.)
    if(!quit && !get_filename(filepath)[0] && !used_switch(argc,argv,"-new") && zq_has_quest_browser())
        zq_quest_browser();
    
    
#ifdef _WIN32
    
    if(zqUseWin32Proc != FALSE)
    {
        al_trace("Config file warning: \"zq_win_proc_fix\" enabled switch found. This can cause crashes on some computers.\n");
        win32data.zqSetDefaultThreadPriority(0);
        win32data.zqSetCustomCallbackProc(win_get_window());
    }
    
#endif
    
    time(&auto_save_time_start);
    
    while(!quit)
    {
    
#ifdef _WIN32
    
        try   // I *think* it might throw here.
        {
            if(zqUseWin32Proc != FALSE)
                win32data.Update(Frameskip); //experimental win32 fixes
        }
        catch(...)
        {
            set_gfx_mode(GFX_TEXT,0,0,0,0);
            allegro_message("ZQ-Windows Fatal Error: Set \"zq_win_proc_fix = 0\" in config file.");
            exit(1);
        }
        
#endif
        
        check_autosave();
        zq_audit_poll();        // a test driver's menu entry, if one was asked for
        zq_history_poll();      // 3.0's Go Back and Go Forward
        zq_hotkeys_poll();      // 2.55's and 3.0's hotkeys on mouse buttons
        zq_view_poll();         // the quest's number of screens shown
        
        if(placing_flags && !prv_mode)
            doflags();          // the preview interrupted it
            
        zq_log_poll();          // the Debug Console, open since last time or closed by its X
        
        
        ++alignment_arrow_timer;
        
        if(alignment_arrow_timer>63)
        {
            alignment_arrow_timer=0;
        }
        
        if(strcmp(catchall_string[Map.CurrScr()->room]," "))
        {
            static char ca_menu_str[40];
            sprintf(ca_menu_str,"%s\tA",catchall_string[Map.CurrScr()->room]);
            data_menu[13].text=ca_menu_str;
            data_menu[13].flags=commands[cmdCatchall].flags=0;
        }
        else
        {
            data_menu[13].text=(char *)"Catch All\tA";
            data_menu[13].flags=commands[cmdCatchall].flags=D_DISABLED;
        }
        
        file_menu[2].flags =
            file_menu[4].flags =
                dialogs[18].flags =
                    commands[cmdSave].flags =
                        commands[cmdRevert].flags = (saved | disable_saving|OverwriteProtection) ? D_DISABLED : 0;
                        
        file_menu[3].flags =
            commands[cmdSaveAs].flags = disable_saving ? D_DISABLED : 0;
            
        edit_menu[0].flags =
            commands[cmdUndo].flags = Map.CanUndo() ? 0 : D_DISABLED;
            
        edit_menu[1].flags =
            commands[cmdRedo].flags = Map.CanRedo() ? 0 : D_DISABLED;
            
        edit_menu[3].flags =
            edit_menu[4].flags =
                edit_menu[5].flags =
                    edit_menu[6].flags =
                        paste_menu[0].flags =
                            paste_menu[1].flags =
                                paste_item_menu[0].flags =
                                    paste_item_menu[1].flags =
                                        paste_item_menu[2].flags =
                                            paste_item_menu[3].flags =
                                                paste_item_menu[4].flags =
                                                        paste_item_menu[5].flags =
                                                                paste_item_menu[6].flags =
                                                                        paste_item_menu[7].flags =
                                                                                paste_item_menu[8].flags =
                                                                                        paste_item_menu[9].flags =
                                                                                                paste_item_menu[10].flags =
                                                                                                        commands[cmdPaste].flags =
                                                                                                                commands[cmdPasteAll].flags =
                                                                                                                        commands[cmdPasteToAll].flags =
                                                                                                                                commands[cmdPasteAllToAll].flags =
                                                                                                                                        commands[cmdPasteUnderCombo].flags =
                                                                                                                                                commands[cmdPasteSecretCombos].flags =
                                                                                                                                                        commands[cmdPasteFFCombos].flags =
                                                                                                                                                                commands[cmdPasteScreenData].flags =
                                                                                                                                                                        commands[cmdPasteWarps].flags =
                                                                                                                                                                                commands[cmdPasteWarpLocations].flags =
                                                                                                                                                                                        commands[cmdPasteEnemies].flags =
                                                                                                                                                                                                commands[cmdPasteRoom].flags =
                                                                                                                                                                                                        commands[cmdPasteGuy].flags =
                                                                                                                                                                                                                commands[cmdPasteDoors].flags =
                                                                                                                                                                                                                        commands[cmdPasteLayers].flags = Map.CanPaste() ? 0 : D_DISABLED;
                                                                                                                                                                                                                        
        edit_menu[2].flags =
            edit_menu[7].flags =
                commands[cmdCopy].flags =
                    commands[cmdDelete].flags = (Map.CurrScr()->valid&mVALID) ? 0 : D_DISABLED;
                    
        tool_menu[0].flags =
            //data_menu[7].flags = //Allow setting doors on template screens > 0x82. -Z ( 24th March, 2019 )
                commands[cmdTemplate].flags = (Map.getCurrScr()<TEMPLATE) ? 0 : D_DISABLED;
                    
	data_menu[7].flags = //Allow setting doors on template screens > 0x82. -Z ( 1st July, 2019 )
		commands[cmdDoors].flags = (Map.getCurrScr()<0x88) ? 0 : D_DISABLED;
	
        defs_menu[1].flags =
            commands[cmdDefault_Tiles].flags = 0;
            
        // Are some things selected?
        view_menu[3].flags=(Flags&cWALK)?D_SELECTED:0; // Show Walkability
        view_menu[4].flags=(Flags&cFLAGS)?D_SELECTED:0; // Show Flags
        view_menu[5].flags=(Flags&cCSET)?D_SELECTED:0; // Show CSet
        view_menu[6].flags=(Flags&cCTYPE)?D_SELECTED:0; // Show Type
        view_menu[11].flags=(ShowGrid)?D_SELECTED:0; // Show Grid
        view_menu[10].flags=(ShowFFScripts)?D_SELECTED:0; // Show Script Names
        view_menu[9].flags=(ShowSquares)?D_SELECTED:0; // Show Squares
        view_menu[8].flags=(!is_large)?D_DISABLED:(ShowInfo)?D_SELECTED:0; // Show Info
        
        maps_menu[1].flags=(Map.getCurrMap()<map_count && map_count>0) ? 0 : D_DISABLED;
        maps_menu[2].flags=(Map.getCurrMap()>0)? 0 : D_DISABLED;
        
        etc_menu[4].flags=(isFullScreen()==1)?D_SELECTED:0;
        
        quit = !update_dialog(player2);
        
        //clear_keybuf();
        if(close_button_quit)
        {
            close_button_quit=false;
            
            if(onExit()==D_CLOSE)
            {
                quit=true;
            }
        }

        // a quest too new to edit was refused
        extern bool zq_close_requested;

        if(zq_close_requested)
        {
            quit=true;
        }
    }

#ifndef ALLEGRO_DOS
    zqwin_set_scale(1);
#endif
    
    
    quit_game();
    
    if(ForceExit) //last resort fix to the allegro process hanging bug.
        exit(0);
        
    allegro_exit();
    
    return 0;
// memset(qtpathtitle,0,10);//UNREACHABLE
}

END_OF_MAIN()


void remove_locked_params_on_exit()
{
    al_trace("Removing timers. \n");
    remove_int(fps_callback);
    remove_int(myvsync_callback);
    remove_int(dclick_check);
}


void cleanup_datafiles_on_exit()
{
    al_trace("Cleaning datafiles. \n");
    
    if(zcdata) unload_datafile(zcdata);
    
    if(fontsdata) unload_datafile(fontsdata);
    
    if(sfxdata) unload_datafile(sfxdata);
}


void destroy_bitmaps_on_exit()
{
    al_trace("Cleaning bitmaps...");
    destroy_bitmap(screen2);
    destroy_bitmap(tmp_scr);
    destroy_bitmap(menu1);
    destroy_bitmap(menu3);
    destroy_bitmap(mapscreenbmp);
    destroy_bitmap(dmapbmp_small);
    destroy_bitmap(dmapbmp_large);
    destroy_bitmap(brushbmp);
    destroy_bitmap(brushscreen);
    destroy_bitmap(tooltipbmp);
    al_trace("...");
    show_mouse(NULL);
    
    for(int i=0; i<MOUSE_BMP_MAX*4; i++)
        destroy_bitmap(mouse_bmp[i/4][i%4]);
        
    for(int i=0; i<ICON_BMP_MAX*4; i++)
        destroy_bitmap(icon_bmp[i/4][i%4]);
        
    for(int i=0; i<2; i++)
        destroy_bitmap(select_bmp[i]);
        
    for(int i=0; i<MAXARROWS; i++)
        destroy_bitmap(arrow_bmp[i]);
        
    al_trace(" OK. \n");
}


void quit_game()
{
    deallocate_biic_list();
    
    
    last_timed_save[0]=0;
    save_config_file();
    set_palette(black_palette);
    stop_midi();
    //if(scrtmp) {destroy_bitmap(screen); screen = hw_screen;}
    
    remove_locked_params_on_exit();
    
    al_trace("Cleaning aliases. \n");
    
    for(int i=0; i<MAXCOMBOALIASES; i++)
    {
        if(combo_aliases[i].combos != NULL)
        {
            delete[] combo_aliases[i].combos;
        }
        
        if(combo_aliases[i].csets != NULL)
        {
            delete[] combo_aliases[i].csets;
        }
        
        if(temp_aliases[i].combos != NULL)
        {
            delete[] temp_aliases[i].combos;
        }
        
        if(temp_aliases[i].csets != NULL)
        {
            delete[] temp_aliases[i].csets;
        }
    }
    
    al_trace("Cleaning subscreens. \n");
    
    for(int i=0; i<4; i++)
    {
        for(int j=0; j<MAXSUBSCREENITEMS; j++)
        {
            switch(custom_subscreen[i].objects[j].type)
            {
            case ssoTEXT:
            case ssoTEXTBOX:
            case ssoCURRENTITEMTEXT:
            case ssoCURRENTITEMCLASSTEXT:
                if(custom_subscreen[i].objects[j].dp1 != NULL) delete[](char *)custom_subscreen[i].objects[j].dp1;
                
                break;
            }
        }
    }
    
    al_trace("Cleaning sfx. \n");
    
    for(int i=0; i<WAV_COUNT; i++)
    {
        if(customsfxdata[i].data!=NULL)
        {
//      delete [] customsfxdata[i].data;
            zc_free(customsfxdata[i].data);
        }
        
        delete [] sfx_string[i];
    }
    
    for(int i=0; i<WPNCNT; i++)
    {
        delete [] weapon_string[i];
    }
    
    for(int i=0; i<ITEMCNT; i++)
    {
        delete [] item_string[i];
    }
    
    for(int i=0; i<eMAXGUYS; i++)
    {
        delete [] guy_string[i];
    }
    
    al_trace("Cleaning script buffer. \n");
    
    for(int i=0; i<512; i++)
    {
        if(ffscripts[i]!=NULL) delete [] ffscripts[i];
    }
    
    for(int i=0; i<256; i++)
    {
        if(itemscripts[i]!=NULL) delete [] itemscripts[i];
    }
    
    for(int i=0; i<256; i++)
    {
        if(guyscripts[i]!=NULL) delete [] guyscripts[i];
    }
    
    for(int i=0; i<256; i++)
    {
        if(wpnscripts[i]!=NULL) delete [] wpnscripts[i];
    }
    
    for(int i=0; i<256; i++)
    {
        if(screenscripts[i]!=NULL) delete [] screenscripts[i];
    }
    
    for(int i=0; i<3; i++)
    {
        if(globalscripts[i]!=NULL) delete [] globalscripts[i];
    }
    
    for(int i=0; i<3; i++)
    {
        if(linkscripts[i]!=NULL) delete [] linkscripts[i];
    }
    
    al_trace("Cleaning qst buffers. \n");
    del_qst_buffers();
    
    
    al_trace("Cleaning midis. \n");
    
    if(customtunes)
    {
        for(int i=0; i<MAXCUSTOMMIDIS_ZQ; i++)
            customtunes[i].reset();
            
        zc_free(customtunes);
    }
    
    al_trace("Cleaning undotilebuf. \n");
    
    if(undocombobuf) zc_free(undocombobuf);
    
    if(newundotilebuf)
    {
        for(int i=0; i<NEWMAXTILES; i++)
            if(newundotilebuf[i].data) zc_free(newundotilebuf[i].data);
            
        zc_free(newundotilebuf);
    }
    
    if(filepath) zc_free(filepath);
    
    if(temppath) zc_free(temppath);
    
    if(datapath) zc_free(datapath);
    
    if(midipath) zc_free(midipath);
    
    if(imagepath) zc_free(imagepath);
    
    if(tmusicpath) zc_free(tmusicpath);
    
    if(last_timed_save) zc_free(last_timed_save);
    
    cleanup_datafiles_on_exit();
    destroy_bitmaps_on_exit();
    __zc_debug_malloc_free_print_memory_leaks(); //this won't do anything without debugging for it defined.
    
}

void center_zquest_dialogs()
{
    jwin_center_dialog(assignscript_dlg);
    jwin_center_dialog(autolayer_dlg);
    jwin_center_dialog(cheats_dlg);
    jwin_center_dialog(clist_dlg);
    jwin_center_dialog(cpage_dlg);
    center_zq_cset_dialogs();
    jwin_center_dialog(change_track_dlg);
    jwin_center_dialog(compile_dlg);
    jwin_center_dialog(csetfix_dlg);
    jwin_center_dialog(dmapmaps_dlg);
    center_zq_door_dialogs();
    jwin_center_dialog(editcomboa_dlg);
    jwin_center_dialog(editdmap_dlg);
    jwin_center_dialog(editinfo_dlg);
    jwin_center_dialog(editmidi_dlg);
    jwin_center_dialog(editmsg_dlg);
    jwin_center_dialog(editmusic_dlg);
    jwin_center_dialog(editshop_dlg);
    jwin_center_dialog(elist_dlg);
    jwin_center_dialog(enemy_dlg);
    jwin_center_dialog(ffcombo_dlg);
    jwin_center_dialog(ffcombo_sel_dlg);
    jwin_center_dialog(ffscript_sel_dlg);
    jwin_center_dialog(getnum_dlg);
    jwin_center_dialog(glist_dlg);
    jwin_center_dialog(gscript_sel_dlg);
    jwin_center_dialog(header_dlg);
    jwin_center_dialog(help_dlg);
    jwin_center_dialog(ilist_dlg);
    center_zq_init_dialog();
    jwin_center_dialog(itemscript_sel_dlg);
    jwin_center_dialog(layerdata_dlg);
    jwin_center_dialog(list_dlg);
    jwin_center_dialog(loadmap_dlg);
    jwin_center_dialog(mapstyles_dlg);
    jwin_center_dialog(misccolors_dlg);
    jwin_center_dialog(newcomboa_dlg);
    jwin_center_dialog(options_dlg);
    jwin_center_dialog(orgcomboa_dlg);
    jwin_center_dialog(path_dlg);
    jwin_center_dialog(password_dlg);
    jwin_center_dialog(pattern_dlg);
    jwin_center_dialog(rlist_dlg);
    center_zq_rules_dialog();
    jwin_center_dialog(scrdata_dlg);
    jwin_center_dialog(screen_pal_dlg);
    jwin_center_dialog(secret_dlg);
    jwin_center_dialog(selectdmap_dlg);
    jwin_center_dialog(selectmidi_dlg);
    jwin_center_dialog(selectmusic_dlg);
    jwin_center_dialog(sfxlist_dlg);
    jwin_center_dialog(sfx_edit_dlg);
    jwin_center_dialog(showpal_dlg);
    jwin_center_dialog(strlist_dlg);
    jwin_center_dialog(subscreen_type_dlg);
    jwin_center_dialog(template_dlg);
    center_zq_tiles_dialog();
    jwin_center_dialog(tp_dlg);
    jwin_center_dialog(under_dlg);
    jwin_center_dialog(warp_dlg);
    jwin_center_dialog(warpring_dlg);
    jwin_center_dialog(wlist_dlg);
}


void animate_coords()
{
    coord_frame=(coord_timer>>3)&3;
    
    if(++coord_timer>=(1<<5))
    {
        coord_timer=0;
    }
}

static int help_pos=0;

static const char *help_list[] =
{
    "PREVIEW MODE",
    "PgUp/PgDn - Scroll through hotkey list",
    "Esc/Enter - Exit Preview Mode",
    "R - Restore screen to original state",
    "C - Toggle combo cycling On/Off",
    "S - Trigger screen secrets",
    "Q/W/F - These still work",
    "P - Pause everything",
    "A - Advance frame-by-frame",
    "1-4 - Trigger tile warp A-D",
    "5-8 - Trigger side warp A-D",
    "9 - Enable timed warps",
    "",
    "",
};

void do_animations()
{
    if(AnimationOn||CycleOn)
    {
        if(AnimationOn)
        {
            animate_combos();
            update_freeform_combos();
        }
        
        if(CycleOn)
        {
            cycle_palette();
        }
    }
    
    animate_coords();
    custom_vsync();
}

void do_previewtext()
{
    //Put in help areas (the expanded screen's: under the minimap)
    const int px=square_column() ? 4 : panel[8].x+1, py=panel[8].y+3+(square_column() ? minimap.h+4 : 0);
    textprintf_ex(menu1,font,px,py,jwin_pal[jcTEXTFG],-1,"%s",help_list[help_pos]);
    textprintf_ex(menu1,font,px,py+8,jwin_pal[jcTEXTFG],-1,"%s",help_list[help_pos+1]);
    textprintf_ex(menu1,font,px,py+16,jwin_pal[jcTEXTFG],-1,"%s",help_list[help_pos+2]);
    textprintf_ex(menu1,font,px,py+24,jwin_pal[jcTEXTFG],-1,"%s",help_list[help_pos+3]);
    textprintf_ex(menu1,font,px,py+32,jwin_pal[jcTEXTFG],-1,"%s",help_list[help_pos+4]);
    
    if(!is_large) return;
    
    textprintf_ex(menu1,font,px,py+40,jwin_pal[jcTEXTFG],-1,"%s",help_list[help_pos+5]);
    textprintf_ex(menu1,font,px,py+48,jwin_pal[jcTEXTFG],-1,"%s",help_list[help_pos+6]);
    textprintf_ex(menu1,font,px,py+56,jwin_pal[jcTEXTFG],-1,"%s",help_list[help_pos+7]);
    textprintf_ex(menu1,font,px,py+64,jwin_pal[jcTEXTFG],-1,"%s",help_list[help_pos+8]);
    textprintf_ex(menu1,font,px,py+72,jwin_pal[jcTEXTFG],-1,"%s",help_list[help_pos+9]);
    textprintf_ex(menu1,font,px,py+81,jwin_pal[jcTEXTFG],-1,"%s",help_list[help_pos+10]);
    textprintf_ex(menu1,font,px,py+90,jwin_pal[jcTEXTFG],-1,"%s",help_list[help_pos+11]);
}



int d_nbmenu_proc(int msg,DIALOG *d,int c)
{
    static int ret=D_O_K;
    domouse();
    do_animations();
    refresh(rALL);
    
    //  if (msg!=MSG_IDLE)
    if(msg==MSG_GOTMOUSE||msg==MSG_XCHAR)
        //  if (0)
    {
        ComboBrushPause=1;
        refresh(rMAP);
        ComboBrushPause=0;
        restore_mouse();
        clear_tooltip();
    }
    
    //YIELD();
    rest(4);
    ret = jwin_menu_proc(msg,d,c);
    
    /*
        static int counter=0;
        // Copy allegro_screen to sdl_screen
    
        if ( SDL_LockSurface(sdl_screen) == 0 )
        {
          al_trace("Locking SDL surface! (%d)\n", counter);
    //      Uint32 black;
          Uint8 *pixels;
    
    //      black = SDL_MapRGB(sdl_screen->format, 0, 0, 0);
          pixels = (Uint8 *)sdl_screen->pixels;
          for ( int y=0; y<sdl_screen->h; ++y )
          {
    //        memset(pixels, black, sdl_screen->w*sdl_screen->format->BytesPerPixel);
            memcpy(pixels, screen->line[y], sdl_screen->w*sdl_screen->format->BytesPerPixel);
            pixels += sdl_screen->pitch;
          }
          SDL_UnlockSurface(sdl_screen);
          SDL_UpdateRect(sdl_screen, 0, 0, 0, 0);
        }
        else
        {
          al_trace("Unable to lock SDL surface! (%d)\n", counter);
        }
    
        ++counter;
        // Create a display surface with a grayscale palette
        SDL_Color colors[256];
        PALETTE tp;
        get_palette(tp);
        int i;
        // Fill colors with color information
        for(i=0;i<256;i++){
          colors[i].r=tp[i].r;
          colors[i].g=tp[i].g;
          colors[i].b=tp[i].b;
        }
    
        // Set palette
        SDL_SetColors(sdl_screen, colors, 0, 256);
    */
    //if(zqwin_scale > 1)
    {
        //stretch_blit(screen, hw_screen, 0, 0, screen->w, screen->h, 0, 0, hw_screen->w, hw_screen->h);
    }
    //else
    {
        //blit(screen, hw_screen, 0, 0, 0, 0, screen->w, screen->h);
    }
    return ret;
}

bool prv_press=false;

void dopreview()
{
    //set_mouse_sprite(mouse_bmp[MOUSE_BMP_FLAG][0]);
    refresh(rMAP);
    
    while(!(gui_mouse_b()))
    {
        //ret = jwin_menu_proc(msg,d,c);
        if(keypressed())
        {
            if(!prv_press)
            {
                prv_press=true;
                
                switch(readkey()>>8)
                {
                case KEY_ESC:
                case KEY_ENTER:
                case KEY_ENTER_PAD:
                    goto finished;
                    break;
                    
                case KEY_F:
                    Flags^=cFLAGS;
                    refresh(rMAP);
                    break;
                    
                case KEY_R:
                    onRType();
                    break;
                    
                case KEY_S:
		{
			//if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
			//{
	
			//	if(key[KEY_LSHIFT] || key[KEY_RSHIFT])
			//	{
			//		onSaveAs();
			//	}
			//	else
			//	{
			//		onSave();
			//	}
			//}
			/*else*/ onString();
			break;
                    
                    /*
                              case KEY_E:
                                Map.prv_secrets(true);
                                refresh(rALL);
                                break;
                    */
		}
                case KEY_C:
                    onCopy();
                    break;
                    
                case KEY_A:
                    onCatchall();
                    break;
                    
                case KEY_P:
                    onP();
                    break;
                    
                case KEY_1:
                    Map.prv_dowarp(0,0);
                    prv_warp=0;
                    break;
                    
                case KEY_2:
                    Map.prv_dowarp(0,1);
                    prv_warp=0;
                    break;
                    
                case KEY_3:
                    Map.prv_dowarp(0,2);
                    prv_warp=0;
                    break;
                    
                case KEY_4:
                    Map.prv_dowarp(0,3);
                    prv_warp=0;
                    break;
                    
                case KEY_5:
                    Map.prv_dowarp(1,0);
                    prv_warp=0;
                    break;
                    
                case KEY_6:
                    Map.prv_dowarp(1,1);
                    prv_warp=0;
                    break;
                    
                case KEY_7:
                    Map.prv_dowarp(1,2);
                    prv_warp=0;
                    break;
                    
                case KEY_8:
                    Map.prv_dowarp(1,3);
                    prv_warp=0;
                    break;
                    
                case KEY_9:
                    if(prv_twon)
                    {
                        prv_twon=0;
                        Map.set_prvtime(0);
                        prv_warp=0;
                    }
                    else
                    {
                        Map.set_prvtime(Map.get_prvscr()->timedwarptics);
                        prv_twon=1;
                    }
                    
                    break;
                    
                case KEY_W:
                    onShowWalkability();
                    break;
                    
                case KEY_Q:
                    onShowComboInfoCSet();
                    break;
                    
                case KEY_PGUP:
                    help_pos--;
                    
                    if(help_pos<0)
                    {
                        help_pos=0;
                    }
                    
                    break;
                    
                case KEY_PGDN:
                    help_pos++;
                    
                    if(help_pos>(is_large ? 1 : 9))
                    {
                        help_pos--;
                    }
                    
                    break;
                }
            }
            else
            {
                readkey();
            }
        }
        else
        {
            prv_press=false;
        }
        
        if(prv_warp)
        {
            Map.prv_dowarp(1,0);
            prv_warp=0;
        }
        
        if(Map.get_prvfreeze())
        {
            if(Map.get_prvadvance())
            {
                do_animations();
                Map.set_prvadvance(0);
                //if(zqwin_scale > 1)
                {
                    //stretch_blit(screen, hw_screen, 0, 0, screen->w, screen->h, 0, 0, hw_screen->w, hw_screen->h);
                }
                // else
                {
                    //blit(screen, hw_screen, 0, 0, 0, 0, screen->w, screen->h);
                }
            }
        }
        else
        {
            do_animations();
            Map.set_prvadvance(0);
            //if(zqwin_scale > 1)
            {
                //stretch_blit(screen, hw_screen, 0, 0, screen->w, screen->h, 0, 0, hw_screen->w, hw_screen->h);
            }
            //else
            {
                //blit(screen, hw_screen, 0, 0, 0, 0, screen->w, screen->h);
            }
        }
        
        refresh(rALL);
    }
    
finished:
    //Flags=of;
    reset_combo_animations();
    reset_combo_animations2();
    set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
    prv_mode=0;
    Map.set_prvcmb(0);
    Map.set_prvadvance(0);
    Map.set_prvfreeze(0);
    Map.set_prvtime(0);
    prv_warp=0;
    loadlvlpal(Map.getcolor());
    rebuild_trans_table();
    refresh(rMAP+rMENU);
    
    while(gui_mouse_b())
    {
        /* do nothing */
    }
}


// Large <-> Small while the editor runs, from Video Settings or Options, with
// no dialog open. The window keeps its size; the presenter scales the new
// screen into it.
void zq_switch_layout(bool large)
{
    zq_switch_layout_to(large, false);
}

// The map's own pictures, for its size on the main screen; nothing of the old places stays.
void zq_panels_moved()
{
    destroy_bitmap(mapscreenbmp);
    mapscreenbmp = create_bitmap_ex(8,16*(showedges?18:16),16*(showedges?13:11));
    destroy_bitmap(brushbmp);
    brushbmp = create_bitmap_ex(8,256*mapscreensize, 176*mapscreensize);
    destroy_bitmap(brushscreen);
    brushscreen = create_bitmap_ex(8,(256+(showedges?16:0))*mapscreensize, (176+(showedges?16:0))*mapscreensize);
    clear_bitmap(menu1);
    clear_tooltip();
}

// The same, also when the mode stays (force): the shown build's interface may have its own screen size
// for the mode (port/zqeditor/zq_ui_profile.cpp: 3.0's Large screen is 912x684).
void zq_switch_layout_to(bool large, bool force)
{
    if(large==is_large && !force)
        return;

    int new_w = large ? 800 : 320;
    int new_h = large ? 600 : 240;
    zq_ui_screen_size(large, &new_w, &new_h);
    int mode = isFullScreen() ? GFX_AUTODETECT_FULLSCREEN : GFX_AUTODETECT_WINDOWED;

    zplayer_video_pin_window();
    get_palette(RAMpal);
    show_mouse(NULL);

    // set_gfx_mode() replaces the real screen, which hw_screen holds
    BITMAP *old_buffer = screen;
    screen = hw_screen;
    hw_screen = old_buffer;

    if(set_gfx_mode(mode,new_w,new_h,0,0)!=0)
    {
        al_trace("zq_switch_layout: can't set %dx%d: %s\n",new_w,new_h,allegro_error);

        if(set_gfx_mode(mode,zq_screen_w,zq_screen_h,0,0)!=0)
        {
            Z_message("Can't set video mode.\n");
            Z_message(allegro_error);
            exit(1);
        }

        scrtmp = hw_screen;
        hw_screen = screen;
        screen = scrtmp;
        set_palette(RAMpal);
        show_mouse(screen);
        return;
    }

    zq_restore_dialogs();
    is_large = large;
    UseSmall = large ? 0 : 1;
    BMM = large ? 3 : 1;
    zq_apply_layout();

    // the Small layout has one combo list
    if(!large)
    {
        current_combolist = 0;
        current_comboalist = 0;
    }

    tooltip_box.x = tooltip_box.y = -1;
    tooltip_box.w = tooltip_box.h = 0;
    tooltip_trigger.x = tooltip_trigger.y = -1;
    tooltip_trigger.w = tooltip_trigger.h = 0;

    hw_screen = screen;
    destroy_bitmap(old_buffer);
    screen = create_bitmap_ex(8,zq_screen_w,zq_screen_h);
    scrtmp = screen;
    clear_bitmap(screen);       // nothing of the old layout stays

    BITMAP **sized[] = { &screen2, &tmp_scr, &menu1, &menu3 };

    for(int i=0; i<4; ++i)
    {
        destroy_bitmap(*sized[i]);
        *sized[i] = create_bitmap_ex(8,zq_screen_w,zq_screen_h);
        clear_bitmap(*sized[i]);
    }

    clear_bitmap(menu1);
    zq_panels_moved();
    destroy_bitmap(dmapbmp_large);
    dmapbmp_large = create_bitmap_ex(8,(is_large?177:113),(is_large?81:57));

    center_zq_class_dialogs();
    center_zq_custom_dialogs();
    center_zq_files_dialogs();
    center_zq_subscreen_dialogs();
    center_zq_tiles_dialogs();
    center_zquest_dialogs();

    zcui_dialogs_enable_canvases(is_large ? 1.35f : 1.0f);
    set_palette(RAMpal);
    gui_mouse_focus=0;
    gui_bg_color=jwin_pal[jcBOX];
    gui_fg_color=jwin_pal[jcBOXFG];
    gui_mg_color=jwin_pal[jcMEDDARK];
    set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
    zq_set_mouse_range(0,0,zq_screen_w-1,zq_screen_h-1);
    position_mouse(zq_screen_w/2,zq_screen_h/2);
    show_mouse(screen);
    set_display_switch_mode(SWITCH_BACKGROUND);
    set_display_switch_callback(SWITCH_OUT, switch_out);
    set_display_switch_callback(SWITCH_IN, switch_in);
    refresh(rALL);
    custom_vsync();
}

int onZQVidMode()
{
    zplayer_video_settings();
    zplayer_video_save_config();
    set_config_int("zquest","fullscreen",fullscreen);
    set_config_int("zquest","small",UseSmall);
    flush_config_file();
    return D_O_K;
    char str_a[80], str_b[80], str_c[80];
    str_a[0]=0;
    str_b[0]=0;
    str_c[0]=0;
    int mode=gfx_driver->id;
#ifdef ALLEGRO_DOS
    
    switch(mode)
    {
    case GFX_MODEX:
        sprintf(str_a,"VGA Mode X");
        break;
        
    case GFX_VESA1:
        sprintf(str_a,"VESA 1.x");
        break;
        
    case GFX_VESA2B:
        sprintf(str_a,"VESA2 Banked");
        break;
        
    case GFX_VESA2L:
        sprintf(str_a,"VESA2 Linear");
        break;
        
    case GFX_VESA3:
        sprintf(str_a,"VESA3");
        break;
        
    case GFX_AUTODETECT_WINDOWED:
        sprintf(str_a,"Autodetect Windowed");
        break;
        
    case GFX_AUTODETECT_FULLSCREEN:
        sprintf(str_a,"Autodetect Fullscreen");
        break;
        
    default:
        sprintf(str_a,"Unknown... ?");
        break;
    }
    
#elif defined(ALLEGRO_WINDOWS)
    
    switch(mode)
    {
    case GFX_DIRECTX:
        sprintf(str_a,"DirectX Hardware Accelerated");
        break;
    
    case GFX_DIRECTX_SOFT:
        sprintf(str_a,"DirectX Software Accelerated");
        break;
    
    case GFX_DIRECTX_SAFE:
        sprintf(str_a,"DirectX Safe");
        break;
    
    case GFX_DIRECTX_WIN:
        sprintf(str_a,"DirectX Windowed");
        break;
    
    case GFX_GDI:
        sprintf(str_a,"GDI");
        break;
    
    case GFX_AUTODETECT_WINDOWED:
        sprintf(str_a,"Autodetect Windowed");
        break;
    
    case GFX_AUTODETECT_FULLSCREEN:
        sprintf(str_a,"Autodetect Fullscreen");
        break;
    
    default:
        sprintf(str_a,"Unknown... ?");
        break;
    }
    
#elif defined(ALLEGRO_MACOSX)
    
    switch(mode)
    {
    case GFX_SAFE:
        sprintf(str_a,"MacOS X Safe");
        break;
    
    case GFX_QUARTZ_FULLSCREEN:
        sprintf(str_a,"MacOS X Fullscreen Quartz");
        break;
    
    case GFX_QUARTZ_WINDOW:
        sprintf(str_a,"MacOS X Windowed Quartz");
        break;
    
    case GFX_AUTODETECT_WINDOWED:
        sprintf(str_a,"Autodetect Windowed");
        break;
    
    case GFX_AUTODETECT_FULLSCREEN:
        sprintf(str_a,"Autodetect Fullscreen");
        break;
    
    default:
        sprintf(str_a,"Unknown... ?");
        break;
    }
    
#elif defined(ALLEGRO_LINUX)
    
    switch(mode)
    {
    case GFX_AUTODETECT_WINDOWED:
        sprintf(str_a,"Autodetect Windowed");
        break;
    
    case GFX_AUTODETECT_FULLSCREEN:
        sprintf(str_a,"Autodetect Fullscreen");
        break;
    
    default:
        sprintf(str_a,"Unknown... ?");
        break;
    }
    
#elif defined(ALLEGRO_GP2X)
    
    switch(mode)
    {
    case GFX_AUTODETECT_WINDOWED:
        sprintf(str_a,"Autodetect Windowed");
        break;
    
    case GFX_AUTODETECT_FULLSCREEN:
        sprintf(str_a,"Autodetect Fullscreen");
        break;
    
    default:
        sprintf(str_a,"Unknown... ?");
        break;
    }
    
#endif
    sprintf(str_c,"%dx%d 8-bit",zq_screen_w*zq_scale,zq_screen_h*zq_scale);
    jwin_alert("Video Mode",str_a,str_b,str_c,"OK",NULL,13,27,lfont);
    return D_O_K;
}

bool is_zquest()
{
    return true;
}

bool screenIsScrolling()
{
    return false;
}

int save_config_file()
{
    //packfile_password("");

    char cmdnametitle[20];
    char qtnametitle[20];
    char qtpathtitle[20];
    char *datapath2=(char *)zc_malloc(2048);
    char *midipath2=(char *)zc_malloc(2048);
    char *imagepath2=(char *)zc_malloc(2048);
    char *tmusicpath2=(char *)zc_malloc(2048);
    strcpy(datapath2, datapath);
    strcpy(midipath2, midipath);
    strcpy(imagepath2, imagepath);
    strcpy(tmusicpath2, tmusicpath);
    chop_path(datapath2);
    chop_path(midipath2);
    chop_path(imagepath2);
    chop_path(tmusicpath2);
    
    set_config_string("zquest",data_path_name,datapath2);
    set_config_string("zquest",midi_path_name,midipath2);
    set_config_string("zquest",image_path_name,imagepath2);
    set_config_string("zquest",tmusic_path_name,tmusicpath2);
    set_config_string("zquest",last_quest_name,filepath);
    set_config_string("zquest","last_timed_save",last_timed_save);
    set_config_int("zquest","mouse_scroll",MouseScroll);
    set_config_int("zquest","invalid_static",InvalidStatic ? 1 : 0);
    set_config_int("zquest","invalid_bg",InvalidStatic);
    zq_options_save();
    set_config_int("zquest","tile_protection",TileProtection);
    set_config_int("zquest","showinfo",ShowInfo);
    set_config_int("zquest","show_grid",ShowGrid);
    set_config_int("zquest","grid_color",GridColor);
    set_config_int("zquest","snapshot_format",SnapshotFormat);
    set_config_int("zquest","save_paths",SavePaths);
    set_config_int("zquest","cycle_on",CycleOn);
    set_config_int("zquest","vsync",Vsync);
    set_config_int("zquest","showfps",ShowFPS);
    set_config_int("zquest","combo_brush",ComboBrush);
    set_config_int("zquest","brush_position",BrushPosition);
    set_config_int("zquest","float_brush",FloatBrush);
    set_config_int("zquest","open_last_quest",OpenLastQuest);
    set_config_int("zquest","show_misalignments",ShowMisalignments);
    set_config_int("zquest","scale",zq_scale_small);
    set_config_int("zquest","scale_large",zq_scale_large);
    zplayer_video_save_config();
    set_config_int("zquest","fullscreen",fullscreen);
    set_config_int("zquest","window_display",get_config_int("zquest","window_display",0));
    set_config_int("zquest","showffscripts",ShowFFScripts);
    set_config_int("zquest","showsquares",ShowSquares);
    
    set_config_int("zquest","animation_on",AnimationOn);
    set_config_int("zquest","auto_backup_retention",AutoBackupRetention);
    set_config_int("zquest","auto_save_interval",AutoSaveInterval);
    set_config_int("zquest","auto_save_retention",AutoSaveRetention);
    set_config_int("zquest","uncompressed_auto_saves",UncompressedAutoSaves);
    set_config_int("zquest","overwrite_prevention",OverwriteProtection);
    set_config_int("zquest","import_map_bias",ImportMapBias);
    
    set_config_int("zquest","keyboard_repeat_delay",KeyboardRepeatDelay);
    set_config_int("zquest","keyboard_repeat_rate",KeyboardRepeatRate);
    
    set_config_int("zquest","zqmusic_bufsz",zcmusic_bufsz);
    set_config_int("zquest","small",UseSmall);
    set_config_int("zquest","rulesetdialog",RulesetDialog);
    set_config_int("zquest","enable_tooltips",EnableTooltips);
    
    for(int x=0; x<7; x++)
    {
        set_bit(LayerMask,x, LayerMaskInt[x]);
    }
    
    int tempvalue=LayerMask[0]+(LayerMask[1]<<8);
    set_config_int("zquest","layer_mask",tempvalue);
    set_config_int("zquest","normal_duplicate_action",DuplicateAction[0]);
    set_config_int("zquest","horizontal_duplicate_action",DuplicateAction[1]);
    set_config_int("zquest","vertical_duplicate_action",DuplicateAction[2]);
    set_config_int("zquest","both_duplicate_action",DuplicateAction[3]);
    set_config_int("zquest","leech_update",LeechUpdate);
    set_config_int("zquest","leech_update_tiles",LeechUpdateTiles);
    set_config_int("zquest","only_check_new_tiles_for_duplicates",OnlyCheckNewTilesForDuplicates);
    set_config_int("zquest","gui_colorset",gui_colorset);
    
    for(int x=0; x<MAXFAVORITECOMMANDS; ++x)
    {
        sprintf(cmdnametitle, "command%02d", x+1);
        
        if(x<8 || favorite_commands[x]!=get_config_int("zquest",cmdnametitle,0))     // (2.53 has 8)
            set_config_int("zquest",cmdnametitle,favorite_commands[x]);
    }
    
    for(int x=1; x<qt_count+1; x++)
    {
        sprintf(qtnametitle, qtname_name, x);
        sprintf(qtpathtitle, qtpath_name, x);
        
        if(QuestTemplates[x].path[0]!=0)
        {
            set_config_string("zquest",qtnametitle,QuestTemplates[x].name);
            set_config_string("zquest",qtpathtitle,QuestTemplates[x].path);
        }
        else
        {
            break;
        }
    }
    
    //purge old section names here
    set_config_string("zquest","auto_backup",NULL);
    
    //save the beta warning confirmation info
    //10% chance of showing the warning again. heh -DD
    if(rand() % 10 < 9)
    {
        char *uniquestr = getBetaControlString();
        set_config_string("zquest", "beta_warning", uniquestr);
        delete[] uniquestr;
    }
    else
    {
        set_config_string("zquest", "beta_warning", "");
    }
    
    set_config_int("zquest","fps",RequestedFPS);
    set_config_int("zquest","frameskip",Frameskip);
// set_config_int("zquest","zq_color_depth",zqColorDepth);
    set_config_int("zquest","force_exit",ForceExit);
    
#ifdef _WIN32
    set_config_int("zquest","zq_win_proc_fix",zqUseWin32Proc);
    set_config_int("graphics","disable_direct_updating",disable_direct_updating);
#endif
    
    
    flush_config_file();
    zc_free(datapath2);
    zc_free(midipath2);
    zc_free(imagepath2);
    zc_free(tmusicpath2);
    return 0;
}

int d_timer_proc(int msg, DIALOG *d, int c)
{
    //these are here to bypass compiler warnings about unused arguments
    c=c;
    d=d;
    
    switch(msg)
    {
    case MSG_IDLE:
#ifdef _WIN32
        if(zqUseWin32Proc != FALSE)
            win32data.Update(Frameskip); //experimental win32 fixes
            
#endif
            
        // This has been crashing on Windows, and it saves plenty without it
        //check_autosave();
        break;
    }
    
    return D_O_K;
}

void check_autosave()
{
    if(AutoSaveInterval>0)
    {
        time(&auto_save_time_current);
        auto_save_time_diff = difftime(auto_save_time_current,auto_save_time_start);
        
        if(auto_save_time_diff>AutoSaveInterval*60)
        {
            // 2.55 and 3.0 Nightly quests: a timed save in the quest's own version, named and
            // kept as upstream's (port/zqeditor/zq_exports.h), for a quest with a file that
            // changed since it was last saved or timed-saved. 2.53's .qt0 files are for 2.53.
            if(zq255_quest_is_newer())
            {
                if(first_save && !disable_saving && !zq_in_backups(filepath) && zqx_timed_save_due())
                {
                    set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
                    go();
                    std::string path, why;

                    // the options dialog shows the number kept as the stored value plus one
                    if(zqx_timed_save(filepath, AutoSaveRetention + 1, UncompressedAutoSaves != 0, path, why))
                    {
                        std::string why2 = why.size() > 50 ? why.substr(50) : std::string("");
                        why = why.substr(0, 50);
                        jwin_alert("Error","Timed save did not complete successfully.",why.c_str(),why2.empty() ? NULL : why2.c_str(),"O&K",NULL,'k',0,lfont);
                    }

                    comeback();
                }

                time(&auto_save_time_start);
                return;
            }
            set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
            if(first_save)
                replace_extension(last_timed_save, filepath, "qt0", 2047);
            else
                strcpy(last_timed_save, "untitled.qt0");
            go();

            if((header.zelda_version != ZELDA_VERSION || header.build != VERSION_BUILD) && first_save)
            {
                jwin_alert("Auto Save","This quest was saved in an older version of ZQuest.","If you wish to use the autosave feature, you must manually","save the files in this version first.","OK",NULL,13,27,lfont);
                time(&auto_save_time_start);
                comeback();
                return;
            }

            // a timed save is a 2.53 file, which holds tiles up to 65,519 (zq_tile_refs.h)
            {
                std::string why;

                if(!zq_tiles_fit_253(why))
                {
                    why += ".";
                    jwin_alert("Auto Save","The timed save was skipped:",why.c_str(),"A 2.53 file holds tiles up to 65,519.","OK",NULL,13,27,lfont);
                    time(&auto_save_time_start);
                    comeback();
                    return;
                }
            }
            
            int ret = save_quest(last_timed_save, true);
            
            if(ret)
            {
                jwin_alert("Error","Timed save did not complete successfully.",NULL,NULL,"O&K",NULL,'k',0,lfont);
                last_timed_save[0]=0;
            }
            
//        jwin_alert("Timed Save","A timed save should happen here",NULL,NULL,"OK",NULL,13,27,lfont);
            save_config_file();
            time(&auto_save_time_start);
            comeback();
        }
    }
}

void flushItemCache() {}
void ringcolor(bool forceDefault)
{
    forceDefault=forceDefault;
}

//annoying beta message :)
char *getBetaControlString()
{
    char *result = new char[11];
    const char *compiledate = __DATE__;
    const char *compiletime = __TIME__;
    int i=0;
    byte tempbyte;
    
    for(i=0; i<zc_min(10, zc_min((int)strlen(compiledate),(int)strlen(compiletime))); i++)
    {
        tempbyte = (compiledate[i]*compiletime[i])^i;
        tempbyte = zc_max(tempbyte, 33);
        tempbyte = zc_min(126, tempbyte);
        result[i] = tempbyte;
    }
    
    for(int j=i; j<11; ++j)
    {
        result[j] = '\0';
    }
    
    return result;
}

bool item_disabled(int)
{
    return false;
}

int onCmdExit()
{
    // replaces onExit for the -large button command "Exit"
    close_button_quit = true;
    return 0;
}

//remember to adjust this number in zquest.h if it changes here!
//P.S: Must be listed in the same order as the enum in zquest.h. No exceptions! -L
command_pair commands[cmdMAX]=
{
    { "(None)",                             0,                     NULL                                                    },
    { "About",                              0, (intF) onAbout                                          },
    { "Catch All",                          0, (intF) onCatchall                                       },
    { "Change track",                       0, (intF) changeTrack                                      },
    { "Cheats",                             0, (intF) onCheats                                         },
    { "Color Set Fix",                      0, (intF) onCSetFix                                        },
    { "Combo Alias Mode",                   0, (intF) onDrawingModeAlias                               },
    { "Edit Combo Aliases",                 0, (intF) onEditComboAlias                                 },
    { "Combos",                             0, (intF) onCombos                                         },
    { "Compile ZScript",                    0, (intF) onCompileScript                                  },
    { "Copy",                               0, (intF) onCopy                                           },
    { "Default Combos",                     0, (intF) onDefault_Combos                                 },
    { "Delete Map",                         0, (intF) onDeleteMap                                      },
    { "Delete Screen",                      0, (intF) onDelete                                         },
    { "DMaps",                              0, (intF) onDmaps                                          },
    { "Door Combo Sets",                    0, (intF) onDoorCombos                                     },
    { "Edit Doors",                         0, (intF) onDoors                                          },
    { "Paste Doors",                        0, (intF) onPasteDoors                                     },
    { "Dungeon Carving Mode",               0, (intF) onDrawingModeDungeon                             },
    { "End String",                         0, (intF) onEndString                                      },
    { "Enemy Editor",                       0, (intF) onCustomEnemies                                  },
    { "Default Enemies",				  0, (intF) onDefault_Guys                                   },
    { "Set Enemies",                        0, (intF) onEnemies                                        },
    { "Paste Enemies",                      0, (intF) onPasteEnemies                                   },
    { "Enhanced Music ",                    0, (intF) onEnhancedMusic                                  },
    { "Exit",                               0, (intF) onCmdExit                                        },
    { "Export Combos",                      0, (intF) onExport_Combos                                  },
    { "Export DMaps",                       0, (intF) onExport_DMaps                                   },
    { "Export Map",                         0, (intF) onExport_Map                                     },
    { "Export Palettes",                    0, (intF) onExport_Pals                                    },
    { "Export Quest Template",              0, (intF) onExport_ZQT                                     },
    { "Export Strings",                     0, (intF) onExport_Msgs                                    },
    { "Export Subscreen",                   0, (intF) onExport_Subscreen                               },
    { "Export Tiles",                       0, (intF) onExport_Tiles                                   },
    { "Export Unencoded Quest",             0, (intF) onExport_UnencodedQuest                          },
    { "Export Graphics Pack",               0, (intF) onExport_ZGP                                     },
    { "Flags",                              0, (intF) onFlags                                          },
    { "Paste Freeform Combos",              0, (intF) onPasteFFCombos                                  },
    { "Freeform Combos",                    0, (intF) onSelectFFCombo                                  },
    { "Toggle Fullscreen",                  0, (intF) onFullScreen                                     },
    { "Game icons",                         0, (intF) onIcons                                          },
    { "Goto Map",                           0, (intF) onGotoMap                                        },
    { "Guy",                                0, (intF) onGuy                                            },
    { "Paste Guy/String",                   0, (intF) onPasteGuy                                       },
    { "Header",                             0, (intF) onHeader                                         },
    { "Help",                               0, (intF) onHelp                                           },
    { "Import ASM FFC Script",              0, (intF) onImportFFScript                                 },
    { "Import ASM Global Script",           0, (intF) onImportGScript                                  },
    { "Import ASM Item Script",             0, (intF) onImportItemScript                               },
    { "Import Combos",                      0, (intF) onImport_Combos                                  },
    { "Import DMaps",                       0, (intF) onImport_DMaps                                   },
    { "Import Graphics Pack",               0, (intF) onImport_ZGP                                     },
    { "Import Map",                         0, (intF) onImport_Map                                     },
    { "Import Palettes",                    0, (intF) onImport_Pals                                    },
    { "Import Quest Template",              0, (intF) onImport_ZQT                                     },
    { "Import Strings",                     0, (intF) onImport_Msgs                                    },
    { "Import Subscreen",                   0, (intF) onImport_Subscreen                               },
    { "Import Tiles",                       0, (intF) onImport_Tiles                                   },
    { "Import Unencoded Quest",             0, (intF) onImport_UnencodedQuest                          },
    { "Info Types",                         0, (intF) onInfoTypes                                      },
    { "Init Data",                          0, (intF) onInit                                           },
    { "Integrity Check (All) ",             0, (intF) onIntegrityCheckAll                              },
    { "Integrity Check (Screens) ",         0, (intF) onIntegrityCheckRooms                            },
    { "Integrity Check (Warps) ",           0, (intF) onIntegrityCheckWarps                            },
    { "Set Item",                           0, (intF) onItem                                           },
    { "Item Editor",                        0, (intF) onCustomItems                                    },
    { "Layers",                             0, (intF) onLayers                                         },
    { "Paste Layers",                       0, (intF) onPasteLayers                                    },
    { "Palettes - Levels",                  0, (intF) onColors_Levels                                  },
    { "Link Sprite",                        0, (intF) onCustomLink                                     },
    { "List Combos Used",                   0, (intF) onUsedCombos                                     },
    { "Palettes - Main",                    0, (intF) onColors_Main                                    },
    { "Map Count",                          0, (intF) onMapCount                                       },
    { "Default Map Styles",                 0, (intF) onDefault_MapStyles                              },
    { "Map Styles",                         0, (intF) onMapStyles                                      },
    { "Master Subscreen Type",              0, (intF) onSubscreen                                      },
    { "Message String",                     0, (intF) onString                                         },
    { "MIDIs",                              0, (intF) onMidis                                          },
    { "Misc Colors",                        0, (intF) onMiscColors                                     },
    { "New",                                0, (intF) onNew                                            },
    { "Normal Mode",                        0, (intF) onDrawingModeNormal                              },
    { "Open",                               0, (intF) onOpen                                           },
    { "Options",                            0, (intF) onOptions                                        },
    { "Palette",                            0, (intF) onScreenPalette                                  },
    { "Default Palettes",                   0, (intF) onDefault_Pals                                   },
    { "Paste",                              0, (intF) onPaste                                          },
    { "Paste All",                          0, (intF) onPasteAll                                       },
    { "Paste All To All",                   0, (intF) onPasteAllToAll                                  },
    { "Paste To All",                       0, (intF) onPasteToAll                                     },
    { "Maze Path",                          0, (intF) onPath                                           },
    { "Play Music",                         0, (intF) playMusic                                        },
    { "Preview Mode",                       0, (intF) onPreviewMode                                    },
    { "Quest Templates",                    0, (intF) onQuestTemplates                                 },
    { "Apply Template to All",              0, (intF) onReTemplate                                     },
    { "Relational Mode",                    0, (intF) onDrawingModeRelational                          },
    { "Revert",                             0, (intF) onRevert                                         },
    { "Room Type",                          0, (intF) onRType                                          },
    { "Paste Room Type Data",               0, (intF) onPasteRoom                                      },
    { "Rules - Animation",                  0, (intF) onAnimationRules                                 },
    { "Save",                               0, (intF) onSave                                           },
    { "Save as",                            0, (intF) onSaveAs                                         },
    { "Paste Screen Data",                  0, (intF) onPasteScreenData                                },
    { "Screen Data",                        0, (intF) onScrData                                        },
    { "Paste Secret Combos",                0, (intF) onPasteSecretCombos                              },
    { "Secret Combos",                      0, (intF) onSecretCombo                                    },
    { "SFX Data",                           0, (intF) onSelectSFX                                      },
    { "Shop Types",                         0, (intF) onShopTypes                                      },
    { "Side Warp",                          0, (intF) onSideWarp                                       },
    { "Palettes - Sprites",                 0, (intF) onColors_Sprites                                 },
    { "Default Weapon Sprites",             0, (intF) onDefault_Weapons                                },
    { "Stop Tunes",                         0, (intF) stopMusic                                        },
    { "Strings",                            0, (intF) onStrings                                        },
    { "Subscreens",                         0, (intF) onEditSubscreens                                 },
    { "Take Snapshot",                      0, (intF) onSnapshot                                       },
    { "The Travels of Link",                0, (intF) playTune1                                        },
    { "NES Dungeon Template",               0, (intF) onTemplate                                       },
    { "Edit Templates",                     0, (intF) onTemplates                                      },
    { "Tile Warp",                          0, (intF) onTileWarp                                       },
    { "Default Tiles",                      0, (intF) onDefault_Tiles                                  },
    { "Tiles",                              0, (intF) onTiles                                          },
    { "Toggle Grid",                        0, (intF) onToggleGrid                                     },
    { "Triforce Pieces",                    0, (intF) onTriPieces                                      },
    { "Under Combo",                        0, (intF) onUnderCombo                                     },
    { "Paste Undercombo",                   0, (intF) onPasteUnderCombo                                },
    { "Undo",                               0, (intF) onUndo                                           },
    { "Video Mode",                         0, (intF) onZQVidMode                                      },
    { "View Map",                           0, (intF) onViewMap                                        },
    { "View Palette",                       0, (intF) onShowPal                                        },
    { "View Pic",                           0, (intF) onViewPic                                        },
    { "Paste Warp Return",                  0, (intF) onPasteWarpLocations                             },
    { "Warp Rings",                         0, (intF) onWarpRings                                      },
    { "Paste Warps",                        0, (intF) onPasteWarps                                     },
    { "Weapons/Misc",                       0, (intF) onCustomWpns                                     },
    { "View Darkness",                      0, (intF) onShowDarkness                                   },
    { "Toggle Walkability",                 0, (intF) onShowWalkability                                },
    { "Toggle Flags",                       0, (intF) onShowFlags                                      },
    { "Toggle CSets",                       0, (intF) onShowCSet                                       },
    { "Toggle Types",                       0, (intF) onShowCType                                      },
    { "Rules - Combos",                     0, (intF) onComboRules                                     },
    { "Rules - Items",                      0, (intF) onItemRules                                      },
    { "Rules - Enemies",                    0, (intF) onEnemyRules                                     },
    { "Rules - NES Fixes",                  0, (intF) onFixesRules                                     },
    { "Rules - Other",                      0, (intF) onMiscRules                                      },
    { "Item Drop Set Editor",               0, (intF) onItemDropSets                                   },
    { "Default Items",                      0, (intF) onDefault_Items                                  },
    { "Paste Palette",                      0, (intF) onPastePalette                                   },
    { "Rules - Compatibility",              0, (intF) onCompatRules                                    },
    { "Report: Combo Locations",              0, (intF) onComboLocationReport                                    },
    { "Report: Combo Type Locs.",              0, (intF) onComboTypeLocationReport                                    },
    { "Report: Enemy Locations",              0, (intF) onEnemyLocationReport                                    },
    { "Report: Item Locations",              0, (intF) onItemLocationReport                             },
    { "Report: Script Locations",              0, (intF) onScriptLocationReport                                    },
    { "Report: What Links Here",              0, (intF) onWhatWarpsReport                                    },
    { "Report: Integrity Check",              0, (intF) onIntegrityCheckAll                                    },
    { "Save ZQuest Settings",              0, (intF) onSaveZQuestSettings                                    },
    { "Clear Quest Filepath",              0, (intF) onClearQuestFilepath                                    },
    { "Redo",                               0, (intF) onRedo                                           },
    

};

/********************************/
/*****      Tool Tips      ******/
/********************************/
int strchrnum(char *str, char c)
{
    for(int i=0; str[i]; ++i)
    {
        if(str[i]==c)
        {
            return i;
        }
    }
    
    return -1;
}

int get_longest_line_length(FONT *f, char *str)
{
    int maxlen=0;
    //char *kill=(char *)calloc(strlen(str),1);
    char *tmpstr=str;
    char temp=0;
    //sprintf(tmpstr, "%s", str);
    int t=0;
    int new_t=-1;
    
    while(tmpstr[t])
    {
        t=strchrnum(tmpstr, '\n');
        
        if(t==-1)
        {
            t=(int)strlen(tmpstr);
        }
        
        if((unsigned int)t!=strlen(tmpstr))
        {
            new_t=t+1;
        }
        else
        {
            new_t=-1;
        }
        
        temp = tmpstr[t];
        tmpstr[t]=0;
        maxlen=zc_max(maxlen,text_length(f, tmpstr));
        tmpstr[t]=temp;
        
        if(new_t!=-1)
        {
            tmpstr+=new_t;
        }
    }
    
    //zc_free(kill);
    return maxlen;
}

int count_lines(char *str)
{
    int count=1;
    
    for(word i=0; i<strlen(str); ++i)
    {
        if(str[i]=='\n')
        {
            ++count;
        }
    }
    
    return count;
}

void update_tooltip(int x, int y, int trigger_x, int trigger_y, int trigger_w, int trigger_h, char *tipmsg)
{
    if(!EnableTooltips)
    {
        return;
    }
    
    tooltip_trigger.x=trigger_x;
    tooltip_trigger.y=trigger_y;
    tooltip_trigger.w=trigger_w;
    tooltip_trigger.h=trigger_h;
    
    
    if(x<0||y<0) //if we want to clear the tooltip
    {
        tooltip_box.x=x;
        tooltip_box.y=y;
        tooltip_box.w=0;
        tooltip_box.h=0;
        tooltip_timer=0;
        return; //cancel
    }
    
    y+=16;
    
    if(tooltip_timer<=tooltip_maxtimer)
    {
        ++tooltip_timer;
    }
    
    if(tooltip_timer==tooltip_maxtimer)
    {
        tooltip_box.x=x;
        tooltip_box.y=y;
        int lines=count_lines(tipmsg);
        tooltip_box.w=get_longest_line_length(font, tipmsg)+8+1;
        tooltip_box.h=(lines*text_height(font))+8+1;
        
        if(zc_max(tooltip_box.w,tooltip_box.h)>zc_min(tooltipbmp->w,tooltipbmp->h))
        {
            destroy_bitmap(tooltipbmp);
            tooltipbmp=create_bitmap_ex(8,zc_max(tooltip_box.w,tooltip_box.h),zc_max(tooltip_box.w,tooltip_box.h));
            clear_bitmap(tooltipbmp);
        }
        
        if(tooltip_box.x+tooltip_box.w>=zq_screen_w)
        {
            tooltip_box.x=(zq_screen_w - tooltip_box.w);
        }
        
        if(tooltip_box.y+tooltip_box.h>=zq_screen_h)
        {
            tooltip_box.y=(zq_screen_h - tooltip_box.h);
        }
        
        if(zq_opt_on())
        {
            tooltip_box.x=zc_max(tooltip_box.x,0);
            tooltip_box.y=zc_max(tooltip_box.y,0);
        }
        
        rectfill(tooltipbmp, 1, 1, tooltip_box.w-3, tooltip_box.h-3, jwin_pal[jcTEXTBG]);
        rect(tooltipbmp, 0, 0, tooltip_box.w-2, tooltip_box.h-2, jwin_pal[jcTEXTFG]);
        vline(tooltipbmp, tooltip_box.w-1, 0,           tooltip_box.h-1, jwin_pal[jcTEXTFG]);
        hline(tooltipbmp,           1, tooltip_box.h-1, tooltip_box.w-2, jwin_pal[jcTEXTFG]);
        tooltipbmp->line[tooltip_box.w-1][0]=0;
        tooltipbmp->line[0][tooltip_box.h-1]=0;
        
        //char *kill=(char *)calloc(strlen(tipmsg)*2,1);
        char *tmpstr=tipmsg;
        char temp = 0;
        //sprintf(tmpstr, "%s", tipmsg);
        int t=0;
        int new_t=-1;
        int i=0;
        
        while(tmpstr[t])
        {
            t=strchrnum(tmpstr, '\n');
            
            if(t==-1)
            {
                t=(int)strlen(tmpstr);
            }
            
            if((unsigned int)t!=strlen(tmpstr))
            {
                new_t=t+1;
            }
            else
            {
                new_t=-1;
            }
            
            temp = tmpstr[t];
            tmpstr[t]=0;
            textprintf_ex(tooltipbmp, font, 4, (i*text_height(font))+4, jwin_pal[jcTEXTFG], -1, "%s", tmpstr);
            tmpstr[t]=temp;
            ++i;
            
            if(new_t!=-1)
            {
                tmpstr+=new_t;
                t=0;
            }
        }
        
        //zc_free(kill);
    }
    
    return;
}

void clear_tooltip()
{
    update_tooltip(-1, -1, -1, -1, 0, 0, NULL);
}

void ZQ_ClearQuestPath(){
	//last_quest_name = "";
	//SetAllegroString last_quest_name ""
	set_config_string("zquest",last_quest_name,NULL);
	strcpy(filepath,get_config_string("zquest",last_quest_name,""));
	
}



/////////////////////////////////////////////////
// zc_malloc
/////////////////////////////////////////////////

//Want Logging:
//Set this to 1 to allow zc_malloc/zc_free to track pointers and
//write logging data to allegro.log
#define ZC_DEBUG_MALLOC_WANT_LOGGING_INFO 0


#include <set>
#include "vectorset.h"

#if (defined(NDEBUG) || !defined(_DEBUG)) && (ZC_DEBUG_MALLOC_ENABLED) && (ZC_DEBUG_MALLOC_WANT_LOGGING_INFO) //this is not fun with debug
#define ZC_WANT_DETAILED_MALLOC_LOGGING 1
#endif

#if ZC_WANT_DETAILED_MALLOC_LOGGING
size_t totalBytesAllocated = 0;
//typedef vectorset<void*> debug_malloc_pool_type; //to slow for zquest (size is huge)
typedef std::set<void*> debug_malloc_pool_type;
debug_malloc_pool_type debug_zc_malloc_allocated_pool;
#endif

void* __zc_debug_malloc(size_t numBytes, const char* file, int line)
{
#ifdef ZC_WANT_DETAILED_MALLOC_LOGGING
    static bool zcDbgMallocInit = false;
    
    if(!zcDbgMallocInit)
    {
        zcDbgMallocInit = true;
        //debug_zc_malloc_allocated_pool.reserve(1 << 17);
        //yeah. completely ridiculous... there's no reason zc should ever need this many..
        //BUT it does... go figure
    }
    
    totalBytesAllocated += numBytes;
    
    al_trace("INFO: %i : %s, line %i, %u bytes, pool size %u, total %u,",
             0,
             file,
             line,
             numBytes,
             debug_zc_malloc_allocated_pool.size(),
             totalBytesAllocated / 1024
            );
#endif
            
    ZC_MALLOC_ALWAYS_ASSERT(numBytes != 0);
    void* p = malloc(numBytes);
    
#ifdef ZC_WANT_DETAILED_MALLOC_LOGGING
    al_trace("at address %x\n", (int)p);
    
    if(!p)
        al_trace("____________ ERROR: __zc_debug_malloc: returned null. out of memory.\n");
        
    //debug_malloc_pool_type::insert_iterator_type it = debug_zc_malloc_allocated_pool.insert(p);
    std::pair< std::set<void*>::iterator, bool > it = debug_zc_malloc_allocated_pool.insert(p);
    
    if(!it.second)
        al_trace("____________ ERROR: malloc returned identical address to one in use... No way Jose!\n");
        
#endif
        
    return p;
}


void __zc_debug_free(void* p, const char* file, int line)
{
    ZC_MALLOC_ALWAYS_ASSERT(p != 0);
    
#ifdef ZC_WANT_DETAILED_MALLOC_LOGGING
    al_trace("INFO: %i : %s line %i, freeing memory at address %x\n", 0, file, line, (int)p);
    
    size_t numErased = debug_zc_malloc_allocated_pool.erase(p);
    
    if(numErased == 0)
        al_trace("____________ ERROR: __zc_debug_free: no known ptr to memory exists. ..attempting to free it anyways.\n");
        
#endif
        
    free(p);
}


void __zc_debug_malloc_free_print_memory_leaks()
{
#if ZC_WANT_DETAILED_MALLOC_LOGGING
    al_trace("LOGGING INFO FROM debug_zc_malloc_allocated_pool:\n");
    
    for(debug_malloc_pool_type::iterator it = debug_zc_malloc_allocated_pool.begin();
            it != debug_zc_malloc_allocated_pool.end();
            ++it
       )
    {
        al_trace("block at address %x.\n", (int)*it);
    }
    
#endif
}


void __zc_always_assert(bool e, const char* expression, const char* file, int line)
{
    //for best results set a breakpoint in here.
    if(!e)
    {
        char buf[1024];
        sprintf("ASSERTION FAILED! : %s, %s line %i\n", expression, file, line);
        
        al_trace("%s", buf);
        set_gfx_mode(GFX_TEXT, 0, 0, 0, 0);
        allegro_message("%s", buf);
        //...
    }
}


/* end */

