//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  zelda.cc
//
//  Main code for Zelda Classic. Originally written in
//  SPHINX C--, now rewritten in DJGPP with Allegro.
//
//--------------------------------------------------------

#include "precompiled.h" //always first
#include "port/game/zc_rng.h"       // the game's random numbers (2.55/3.0: upstream's generators)
#include "port/game/q30_math.h"     // zc_sin & co.: upstream's deterministic trig for 2.55/3.0 quests

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
//#include <sdl/sdl.h>
#include <string>
#include <map>
#include <vector>

#include "zc_alleg.h"

#ifndef ZC_PORT
// Not used directly; zplayer (ZC_PORT) has no libpng.
#include <png.h>
#include <pngconf.h>
#endif
#include <stdlib.h>

#include <loadpng.h>
#include <jpgalleg.h>

#include "zc_malloc.h"
#include "mem_debug.h"
#include "zscriptversion.h"
#include "zcmusic.h"
#include "zdefs.h"
#include "zelda.h"
#include "tiles.h"
#include "colors.h"
#include "pal.h"
#include "aglogo.h"
#include "zsys.h"
#include "qst.h"
#include "matrix.h"
#include "jwin.h"
#include "jwinfsel.h"
#include "save_gif.h"
#include "load_gif.h" // not really needed; we're just saving GIF files in ZC.
#include "fontsdat.h"
#include "particles.h"
#include "gamedata.h"
#include "ffscript.h"
#include "ConsoleLogger.h"
extern FFScript FFCore;
extern CConsoleLoggerEx zscript_coloured_console;
#include "init.h"
#include <assert.h>
#include "zc_array.h"
#include "rendertarget.h"
#include "zconsole.h"
#include "win32.h"
#include "vectorset.h"
#include "single_instance.h"
#include "replay.h"
#ifdef ZC_PORT
#include "zcport/entry.h" // ZPLAYER_WINDOW_TITLE
#include "zcport/video_settings.h" // the window's fullscreen toggle
#include "port/game/quest_version.h"
#endif

#ifdef _MSC_VER
#include <crtdbg.h>
#define stricmp _stricmp
#endif

// MSVC fix
#if _MSC_VER >= 1900
FILE _iob[] = { *stdin, *stdout, *stderr };
extern "C" FILE * __cdecl __iob_func(void) { return _iob; }
#endif

ZCMUSIC *zcmusic = NULL;
zinitdata zinit;
int colordepth;
int db=0;
//zinitdata  zinit;
int detail_int[10];                                         //temporary holder for things you want to detail
int lens_hint_item[Q30_MAXITEMS][2];                        //aclk, aframe (any item of a 2.55/3.0 quest too)
int lens_hint_weapon[MAXWPNS][5];                           //aclk, aframe, dir, x, y
int cheat_modifier_keys[4]; //two options each, default either control and either shift
int strike_hint_counter=0;
int strike_hint_timer=0;
int strike_hint;
int slot_arg, slot_arg2;
char save_file_name[1024] = "zc.sav";
//char *SAVE_FILE = (char *)"zc.sav";
char *SAVE_FILE = NULL;

CScriptDrawingCommands script_drawing_commands;

using std::string;
using std::pair;
extern std::map<int, pair<string,string> > ffcmap;

int zq_screen_w, zq_screen_h;
int passive_subscreen_height=56;
int original_playing_field_offset=56;
int playing_field_offset=original_playing_field_offset;
int passive_subscreen_offset=0;
extern word quest_header_zelda_version; //2.53 ONLY. In 2.55, we have an array for this in FFCore! -Z
extern word quest_header_zelda_build; //2.53 ONLY. In 2.55, we have an array for this in FFCore! -Z
extern int directItem;
extern int directItemA;
extern int directItemB;
void q30_load_extra_buttons();
bool q30_old_movepos_buttons();
void q30_old_init_buttons(bool firstplay, bool usesaved);
extern byte emulation_patches[emuLAST];
bool is_large=false;

#if defined(ZC_PORT) && defined(_WIN32)
extern "C" void zcport_place_window_on_display(int display);
#endif
bool standalone_mode=false;
char *standalone_quest=NULL;

// -test quest dmap screen [return square] [-test-init-data file] [-test-auto-restart]: ZQuest's Quest >
// Test, as upstream's switches of the same names (its data is a file here: the init data section of the
// quest's own version). A new game that starts at that DMap and screen of its map, with cheats, and
// never touches the save file.
bool zc_test_mode=false;
std::string zc_test_init_file;
static bool zc_test_auto_restart=false;
static int zc_test_dmap=0, zc_test_screen=0, zc_test_square=0;

// What a packaged quest starts with (entry/zplayer_main.cpp), upstream's switches of the same names.
// -only quest.qst: every new file on the select screen is of that quest, there is none to choose.
// -window-title name: the window is called that, whatever is played (UTF-8).
std::string zc_only_quest, zc_window_title;

// Restarts the test when ZQuest has saved the quest again (once the file has stopped changing).
void zc_test_restart_tick()
{
    if(!zc_test_mode || !zc_test_auto_restart || Quit)
        return;

    static int64_t known = -1, seen = -1;
    static int clock = 0;

    if(++clock < 15)
        return;

    clock = 0;
    const int64_t now = exists(standalone_quest) ? (int64_t)file_time(standalone_quest) : -1;

    if(known < 0)
        known = seen = now;
    else if(now > 0 && now != known)
    {
        if(now == seen)
        {
            known = now;
            al_trace("test: the quest was saved: starting again\n");
            Quit = qRESET;
        }
        
        seen = now;
    }
}
bool skip_title=false;

int favorite_combos[MAXFAVORITECOMBOS];
int favorite_comboaliases[MAXFAVORITECOMBOALIASES];

void playLevelMusic();

//Prevent restarting during ending sequence from creating a rect clip
int draw_screen_clip_rect_x1=0;
int draw_screen_clip_rect_x2=255;
int draw_screen_clip_rect_y1=0;
int draw_screen_clip_rect_y2=223;

// See zelda.h. 2.53 quests, the title screen and everything outside a game keep 224.
int zc_view_h=224;

void zc_set_view_height(int h)
{
    if(h!=232)
        h=224;

    // the screen's rows below a shorter picture would keep the last game frame
    if(h!=zc_view_h && screen)
        clear_to_color(screen,BLACK);

    zc_view_h=h;

    // framebuf and temp_buf are remade at the new height, keeping what they show
    BITMAP **bufs[2] = { &framebuf, &temp_buf };

    for(int i=0; i<2; ++i)
    {
        BITMAP *old = *bufs[i];

        if(!old || old->h==h)
            continue;

        BITMAP *b = create_bitmap_ex(8,256,h);
        clear_bitmap(b);
        blit(old,b,0,0,0,0,256,h);
        destroy_bitmap(old);
        *bufs[i] = b;
    }
}

volatile int logic_counter=0;
bool trip=false;
void update_logic_counter()
{
    ++logic_counter;
}
END_OF_FUNCTION(update_logic_counter)

#ifdef _SCRIPT_COUNTER
volatile int script_counter=0;
void update_script_counter()
{
    ++script_counter;
}
END_OF_FUNCTION(update_script_counter)
#endif

bool q30_quest_rule(int id);         // q30_triggers.cpp

#include "port/game/player_options.h"
#include "port/game/session_replay.h"
#include "port/game/control_schemes.h"

void throttleFPS()
{
#ifdef _WIN32           // TEMPORARY!! -Trying to narrow down a win10 bug that affects performance.
    timeBeginPeriod(1); // Basically, jist is that other programs can affect the FPS of ZC in weird ways. (making it better for example... go figure)
#endif

    static const bool q30_test_run = getenv("ZC_TEST_START") != NULL;

    // (2.55/3.0, qr_NOFASTMODE: always at normal speed, except in replays and test runs)
    if((Throttlefps ^ (key[KEY_TILDE]!=0)) || (q30_quest_rule(174) && !replay_active() && !q30_test_run))
    {
        if(zc_vsync == FALSE)
        {
			int t = 0;
            while(logic_counter < 1)
			{
				// bugfix: win xp/7/8 have incompatible timers.
				// preserve 60 fps and CPU based on user settings. -Gleeok
				int ms = t >= 16 ? 0 : frame_rest_suggest;
                rest(ms);
				t += frame_rest_suggest;
			}
        }
        else
        {
            vsync();
        }
    }
    else
        zc_limit_fast_forward();
        
#ifdef _WIN32
    timeEndPeriod(1);
#endif

    logic_counter = 0;
}

int onHelp()
{
    //  restore_mouse();
    //  doHelp(vc(15),vc(0));
    return D_O_K;
}
int d_dropdmaplist_proc(int ,DIALOG *,int)
{
    return D_O_K;
}

static char dmap_str_buf[37];
int dmap_list_size=MAXDMAPS;
bool dmap_list_zero=true;

const char *dmaplist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,dmap_list_size-1);
        sprintf(dmap_str_buf,"%3d-%s",index+(dmap_list_zero?0:1), DMaps[index].name);
        return dmap_str_buf;
    }
    
    *list_size=dmap_list_size;
    return NULL;
}

int startdmapxy[6] = {0,0,0,0,0,0};

/**********************************/
/******** Global Variables ********/
/**********************************/

int curr_tb_page=0;
bool triplebuffer_not_available=false;

RGB_MAP rgb_table;
COLOR_MAP trans_table, trans_table2;

BITMAP     *framebuf, *scrollbuf, *tmp_bmp, *tmp_scr, *screen2, *fps_undo, *msgdisplaybuf, *pricesdisplaybuf, *tb_page[3], *real_screen, *temp_buf, *prim_bmp;
DATAFILE   *data, *sfxdata, *fontsdata, *mididata;
FONT       *nfont, *zfont, *z3font, *z3smallfont, *deffont, *lfont, *lfont_l, *pfont, *mfont, *ztfont, *sfont, *sfont2, *sfont3, *spfont, *ssfont1, *ssfont2, *ssfont3, *ssfont4, *gblafont,
           *goronfont, *zoranfont, *hylian1font, *hylian2font, *hylian3font, *hylian4font, *gboraclefont, *gboraclepfont, *dsphantomfont, *dsphantompfont;
PALETTE    RAMpal;
byte       *colordata, *trashbuf;
//byte       *tilebuf;
itemdata   *itemsbuf;
wpndata    *wpnsbuf;
comboclass *combo_class_buf;
guydata    *guysbuf;
item_drop_object    item_drop_sets[MAXITEMDROPSETS];
ZCHEATS    zcheats;
byte       use_cheats;
byte       use_tiles;
char       palnames[MAXLEVELS][PALNAMESIZE];
/*
tiledata   *newtilebuf, *grabtilebuf;
newcombo   *combobuf;
int animated_combo_table[MAXCOMBOS][2];                     //[0]=position in act2, [1]=original tile
word animated_combo_table4[MAXCOMBOS][2];                   //[0]=combo, [1]=clock
word animated_combos;
int animated_combo_table2[MAXCOMBOS][2];                     //[0]=position in act2, [1]=original tile
word animated_combo_table24[MAXCOMBOS][2];                   //[0]=combo, [1]=clock
word animated_combos2;
bool blank_tile_table[NEWMAXTILES];                         //keeps track of blank tiles
bool blank_tile_quarters_table[NEWMAXTILES*4];              //keeps track of blank tiles
*/
bool ewind_restart=false;


word     msgclk, msgstr,
         msgpos,	// screen position of the next character.
         msgptr,	// position within the string of the next character. <MSGSIZE.
         msgcolour,	// colour to use for the displayed text.
         msgspeed,	// delay between each character (5 = default).
         msg_w,
         msg_h,
         msg_count,
         cursor_x,
         cursor_y,
         msg_xpos=0,
         msg_ypos=0,
         msgorig=0;
bool msg_onscreen = false, msg_active = false, msgspace = false;
BITMAP   *msgbmpbuf = NULL;
FONT	 *msgfont;
word     door_combo_set_count;
word     introclk, intropos, dmapmsgclk, linkedmsgclk;
short    lensclk;
int     lensid; // Lens's item id. -1 if lens is off.
int    Bpos;
byte screengrid[22];
byte ffcgrid[Q30_MAXFFCS / 8];  // a bit per FFC slot (2.53 uses the first 32)
bool halt=false;
bool screenscrolling=false;
bool close_button_quit=false;
PALETTE tempbombpal;
bool usebombpal;

int readsize, writesize;
bool fake_pack_writing=false;
combo_alias combo_aliases[MAXCOMBOALIASES];  //Temporarily here so ZC can compile. All memory from this is freed after loading the quest file.

SAMPLE customsfxdata[WAV_COUNT];
unsigned char customsfxflag[WAV_COUNT>>3];
int sfxdat=1;
BITMAP *hw_screen;
int zqwin_scale;

int jwin_pal[jcMAX];
int gui_colorset=0;
int fullscreen;
byte frame_rest_suggest=0,forceExit=0,zc_vsync=0;
byte disable_triplebuffer=0,can_triplebuffer_in_windowed_mode=0;
byte zc_color_depth=8;
byte use_debug_console=0, use_win32_proc=1, zscript_debugger = 0; //windows-build configs
int homescr,currscr,frame=0,currmap=0,dlevel,warpscr,worldscr;
int newscr_clk=0,opendoors=0,currdmap=0,fadeclk=-1,currgame=0,listpos=0;
int lastentrance=0,lastentrance_dmap=0,prices[3],loadside, Bwpn, Awpn;
int digi_volume,midi_volume,sfx_volume,emusic_volume,currmidi,hasitem,whistleclk,pan_style;
bool analog_movement=true;
int joystick_index=0,Akey,Bkey,Skey,Lkey,Rkey,Pkey,Exkey1,Exkey2,Exkey3,Exkey4,Abtn,Bbtn,Sbtn,Mbtn,Lbtn,Rbtn,Pbtn,Exbtn1,Exbtn2,Exbtn3,Exbtn4,Quit=0;
int js_stick_1_x_stick, js_stick_1_x_axis, js_stick_1_x_offset;
int js_stick_1_y_stick, js_stick_1_y_axis, js_stick_1_y_offset;
int js_stick_2_x_stick, js_stick_2_x_axis, js_stick_2_x_offset;
int js_stick_2_y_stick, js_stick_2_y_axis, js_stick_2_y_offset;
int DUkey, DDkey, DLkey, DRkey, DUbtn, DDbtn, DLbtn, DRbtn, ss_after, ss_speed, ss_density, ss_enable;
int hs_startx, hs_starty, hs_xdist, hs_ydist, clockclk, clock_zoras[eMAXGUYS];
int cheat_goto_dmap=0, cheat_goto_screen=0, currcset;
int gfc, gfc2, pitx, pity, refill_what, refill_why, heart_beep_timer=0, new_enemy_tile_start=1580;
unsigned q30_light_wave_clk=0;  // 2.55/3.0: upstream's light_wave_clk (frames played; the dark rooms' light wave)
int q30_game_frame_base=0;    // 2.55/3.0: the frame counter as the game started (upstream's global_frame = frame - this)
int nets=1580, magicitem=-1,nayruitem=-1, title_version, magiccastclk, quakeclk=0, wavy=0, castx, casty, df_x, df_y, nl1_x, nl1_y, nl2_x, nl2_y;
int magicdrainclk=0, conveyclk=3, memrequested=0;
float avgfps=0;
dword fps_secs=0;
bool do_cheat_goto=false, do_cheat_light=false;
int checkx, checky;
int loadlast=0;
int skipcont=0;
int skipicon=0;

bool show_layer_0=true, show_layer_1=true, show_layer_2=true, show_layer_3=true, show_layer_4=true, show_layer_5=true, show_layer_6=true,
//oveheard combos     //pushblocks
     show_layer_over=true, show_layer_push=true, show_sprites=true, show_ffcs=true, show_hitboxes=false, show_walkflags=false, show_ff_scripts=false;


bool Throttlefps, ClickToFreeze=false, Paused=false, Advance=false, ShowFPS, Showpal=false, disableClickToFreeze=false;
bool Playing, FrameSkip=false, TransLayers;
bool __debug=false,debug_enabled;
bool refreshpal,blockpath,loaded_guys,freeze_guys,
     loaded_enemies,drawguys,details=false,watch;
bool darkroom=false,naturaldark=false,BSZ;                         //,NEWSUBSCR;
bool Udown,Ddown,Ldown,Rdown,Adown,Bdown,Sdown,Mdown,LBdown,RBdown,Pdown,Ex1down,Ex2down,Ex3down,Ex4down,AUdown,ADdown,ALdown,ARdown,F12,F11, F5,keyI, keyQ,
     SystemKeys=true,NESquit,volkeys,useCD=false,boughtsomething=false,
     fixed_door=false, hookshot_used=false, hookshot_frozen=false,
     pull_link=false, add_chainlink=false, del_chainlink=false, hs_fix=false,
     cheat_superman=false, gofast=false, checklink=true, didpit=false, heart_beep=true,
     pausenow=false, castnext=false, add_df1asparkle, add_df1bsparkle, add_nl1asparkle, add_nl1bsparkle, add_nl2asparkle, add_nl2bsparkle,
     is_on_conveyor, activated_timed_warp=false;

byte COOLSCROLL;

int  add_asparkle=0, add_bsparkle=0;
int SnapshotFormat, NameEntryMode=0;

char   zeldadat_sig[52];
char   sfxdat_sig[52];
char   fontsdat_sig[52];
char   cheat_goto_dmap_str[4];
char   cheat_goto_screen_str[3];
short  visited[6];
byte   guygrid[176];
mapscr tmpscr[2];
mapscr tmpscr2[6];
mapscr tmpscr3[6];
gamedata *game=NULL;
ffscript *ffscripts[NUMSCRIPTFFC];
ffscript *itemscripts[NUMSCRIPTITEM];
ffscript *globalscripts[NUMSCRIPTGLOBAL];

//If only...
ffscript *guyscripts[NUMSCRIPTGUYS];
ffscript *wpnscripts[NUMSCRIPTWEAPONS];
ffscript *linkscripts[NUMSCRIPTLINK];
ffscript *screenscripts[NUMSCRIPTSCREEN];

extern refInfo globalScriptData;
extern word g_doscript;
extern bool global_wait;

//ZScript array storage
std::vector<ZScriptArray> globalRAM;
ZScriptArray localRAM[Z30_LOCALRAM_SIZE];
byte arrayOwner[Z30_LOCALRAM_SIZE];

//script bitmap drawing
ZScriptDrawingRenderTarget* zscriptDrawingRenderTarget;

DebugConsole DebugConsole::singleton = DebugConsole();


void setZScriptVersion(int s_version)
{
    ZScriptVersion::setVersion(s_version);
}

void initZScriptArrayRAM(bool firstplay)
{
    extern bool zasm30_empty_array[Z30_LOCALRAM_SIZE];  // ffscript.cpp: newer quests' empty arrays
    extern void zasm30_clear_heap();                    // ffscript.cpp: a 3.0 quest's arrays and objects

    for(word i = 0; i < MAX_ZCARRAY_SIZE; i++)
    {
        localRAM[i].Clear();
        zasm30_empty_array[i] = false;
        arrayOwner[i]=255;
    }

    zasm30_clear_heap();
    
    extern void q30_hi_counter_forget();    // q30_triggers.cpp: newer quests' counter array is looked for again
    q30_hi_counter_forget();

    if(game->globalRAM.size() != 0)
        game->globalRAM.clear();
        
    if(firstplay)
    {
        //leave to global script ~Init to allocate global memory first time round
        game->globalRAM.resize(getNumGlobalArrays());
    }
    else
    {
        //allocate from save file
        game->globalRAM.resize(saves[currgame].globalRAM.size());
        
        for(dword i = 0; i < game->globalRAM.size(); i++)
        {
#ifdef _DEBUGARRAYALLOC
            al_trace("Global Array: %i\n",i);
#endif
            ZScriptArray &from = saves[currgame].globalRAM[i];
            ZScriptArray &to = game->globalRAM[i];
            to.Resize(from.Size());
            
            for(dword j = 0; j < from.Size(); j++)
            {
#ifdef _DEBUGARRAYALLOC
                al_trace("Element: %i\nInit: %i, From save file: %i\n", j, to[j], from[j]);
#endif
                to[j] = from[j];
            }
        }

        // 3.0 quests from ZScript version 28: the global arrays take back their object ids
        extern void zasm30_arrays_load_globals(long count);
        zasm30_arrays_load_globals((long)(getNumGlobalArrays() < game->globalRAM.size() ? getNumGlobalArrays() : game->globalRAM.size()));
    }
}

void initZScriptGlobalRAM()
{
    g_doscript = 1;
    globalScriptData.Clear();
    clear_global_stack();
}

dword getNumGlobalArrays()
{
    word scommand, ret = 0;
    dword pc = 0;

    // A 3.0 quest's Init script is a stub into the one stream all its scripts share
    // (see ZASM30_ENTER in ffscript.cpp), and only Init allocates global arrays.
    extern ffscript *zasm30_stream;
    const ffscript *code = globalscripts[GLOBAL_SCRIPT_INIT];

    if(code[0].command == 0xFFFE && zasm30_stream)
        code = zasm30_stream;

    do
    {
        scommand = code[pc].command;

        if(scommand == ALLOCATEGMEMV || scommand == ALLOCATEGMEMR)
            ret++;
            
        pc++;
    }
    while(scommand != 0xFFFF);
    
    return ret;
}

//movingblock mblock2; //mblock[4]?
//LinkClass   Link;

int resx,resy,scrx,scry;
bool sbig;                                                  // big screen
bool sbig2;													// bigger screen
int screen_scale = 2; //default = 2 (640x480)
bool scanlines;                                             //do scanlines if sbig==1
bool toogam=false;
bool ignoreSideview=false;

int cheat=0;                                                // 0 = none; 1,2,3,4 = cheat level

int mouse_down;                                             // used to hold the last reading of 'gui_mouse_b()' status
int idle_count, active_count;


// quest file data
zquestheader QHeader;
byte                quest_rules[QUESTRULES_SIZE];
byte                extra_rules[EXTRARULES_SIZE];
byte                midi_flags[MIDIFLAGS_SIZE];
byte                music_flags[MUSICFLAGS_SIZE];
word                map_count;
MsgStr              *MsgStrings;
int					msg_strings_size;
DoorComboSet        *DoorComboSets;
dmap                *DMaps;
miscQdata           QMisc;
std::vector<mapscr> TheMaps;
zcmap               *ZCMaps;
byte                *quest_file;
dword               quest_map_pos[MAPSCRS*MAXMAPS2];

char     *qstpath=NULL;
char     *qstdir=NULL;
gamedata *saves=NULL;

volatile int lastfps=0;
volatile int framecnt=0;
volatile int myvsync=0;

/**********************************/
/*********** Misc Data ************/
/**********************************/

const char startguy[8] = {-13,-13,-13,-14,-15,-18,-21,-40};
const char gambledat[12*6] =
{
    20,-10,-10, 20,-10,-10, 20,-40,-10, 20,-10,-40,
    50,-10,-10, 50,-10,-10, 50,-40,-10, 50,-10,-40,
    -10,20,-10, -10,20,-10, -40,20,-10, -10,20,-40,
    -10,50,-10, -10,50,-10, -40,50,-10, -10,50,-40,
    -10,-10,20, -10,-10,20, -10,-40,20, -40,-10,20,
    -10,-10,50, -10,-10,50, -10,-40,50, -40,-10,50
};
const byte stx[4][9] =
{
    { 48, 80, 80, 96,112,144,160,160,192},
    { 48, 80, 80, 96,128,144,160,160,192},
    { 80, 80,128,128,160,160,192,192,208},
    { 32, 48, 48, 80, 80,112,112,160,160}
};
const byte sty[4][9] =
{
    {112, 64,128, 96, 80, 96, 64,128,112},
    { 48, 32, 96, 64, 80, 64, 32, 96, 48},
    { 32,128, 64, 96, 64, 96, 48,112, 80},
    { 80, 48,112, 64, 96, 64, 96, 32,128}
};

const byte ten_rupies_x[10] = {120,112,128,96,112,128,144,112,128,120};
const byte ten_rupies_y[10] = {49,65,65,81,81,81,81,97,97,113};

zctune tunes[MAXMIDIS] =
{
    // (title)                              (s) (ls) (le) (l) (vol) (midi)(fmt)
    zctune((char *)"Zelda - Dungeon",     0,  -1,  -1,  1,  176,  NULL, 0),
    zctune((char *)"Zelda - Ending",      0, 129, 225,  1,  160,  NULL, 0),
    zctune((char *)"Zelda - Game Over",   0,  -1,  -1,  1,  224,  NULL, 0),
    zctune((char *)"Zelda - Level 9",     0,  -1,  -1,  1,  255,  NULL, 0),
    zctune((char *)"Zelda - Overworld",   0,  17,  -1,  1,  208,  NULL, 0),
    zctune((char *)"Zelda - Title",       0,  -1,  -1,  0,  168,  NULL, 0),
    zctune((char *)"Zelda - Triforce",    0,  -1,  -1,  0,  168,  NULL, 0)
};

// emusic enhancedMusic[MAXMUSIC];

bool q30_active();
void q30_move_mirrored_ewpns();     // weapons.cpp: enemy weapons a mirror turned are Link's now

// q30_msg.cpp (q30.h): the message engine of 2.55/3.0 quests, upstream's message_string.cpp
bool q30_msg_engine();
void q30_msg_clear_display();
void q30_msg_do_new(int str);
void q30_msg_dismiss();
void q30_msg_run();
void q30_portals_clear();       // q30_scripts_sys.h
void q30_portals_reset();
void q30_savemenu_game_over();
void q30_clear_tint();          // q30_scripts_cmds.h: a script's tint (upstream's doClearTint)
bool q30_savemenu_take_pending_save();   // q30_scripts_sys.h
void q30_run_onsave();          // q30_scripts_engine.h
void q30_msg_draw_icons();
void q30_msg_init();
bool q30_msg_nofreeze();
int q30_old_save_life_shortfall(gamedata *g);   // q30_triggers.cpp: a save before 2.53.444.10's max life
void zasm30_extra_gd_load(gamedata *g);         // ffscript.cpp: global variables past 255 (2.55/3.0)
void zasm30_objects_load(bool first);           // port/game/q30_scripts_objsave.h: class objects, arrays... in a save

FONT *q30_font_newer(int id);       // q30_fonts.cpp (ZQuest's subscreen layout editor uses it too)

// The fonts 3.0 numbers past 2.53's (upstream's core/fonts.h): font_nfont 71, font_sfont3 72
// and font_nfont2 75 are in this engine's fonts.dat; the others (27-70, 73, 74, 76-100) are
// built in from upstream's font data (q30_fonts.cpp). NULL for older quests, which draw the
// default font as before, and for numbers no font has.
FONT *q30_font(int index)
{
    if(!q30_active())
        return NULL;

    return q30_font_newer(index);
}

FONT *setmsgfont()
{
    if(FONT *f = q30_font(MsgStrings[msgstr].font))
        return f;

    switch(MsgStrings[msgstr].font)
    {
    default:
        return zfont;
        
    case font_z3font:
        return z3font;
        
    case font_z3smallfont:
        return z3smallfont;
        
    case font_deffont:
        return deffont;
        
    case font_lfont:
        return lfont;
        
    case font_lfont_l:
        return lfont_l;
        
    case font_pfont:
        return pfont;
        
    case font_mfont:
        return mfont;
        
    case font_ztfont:
        return ztfont;
        
    case font_sfont:
        return sfont;
        
    case font_sfont2:
        return sfont2;
        
    case font_spfont:
        return spfont;
        
    case font_ssfont1:
        return ssfont1;
        
    case font_ssfont2:
        return ssfont2;
        
    case font_ssfont3:
        return ssfont3;
        
    case font_ssfont4:
        return ssfont4;
        
    case font_gblafont:
        return gblafont;
        
    case font_goronfont:
        return goronfont;
        
    case font_zoranfont:
        return zoranfont;
        
    case font_hylian1font:
        return hylian1font;
        
    case font_hylian2font:
        return hylian2font;
        
    case font_hylian3font:
        return hylian3font;
        
    case font_hylian4font:
        return hylian4font;
        
    case font_gboraclefont:
        return gboraclefont;
        
    case font_gboraclepfont:
        return gboraclepfont;
        
    case font_dsphantomfont:
        return dsphantomfont;
        
    case font_dsphantompfont:
        return dsphantompfont;
    }
}

void donewmsg(int str)
{
    // 2.55/3.0 quests: upstream's message engine (q30_msg.cpp)
    if(q30_msg_engine())
    {
        q30_msg_do_new(str);
        msgorig = msgstr;
        msgpos = 0;
        return;
    }

    //al_trace("donewmsg %d\n",str);
    if(msg_onscreen || msg_active)
        dismissmsg();
        
    linkedmsgclk=0;
    msg_active = true;
    // Don't set msg_onscreen - not onscreen just yet
    msgstr = str;
    msgorig = msgstr;
    msgfont = setmsgfont();
    msgcolour=QMisc.colors.msgtext;
    msgspeed=zinit.msg_speed;
    
    if(introclk==0 || (introclk>=72 && dmapmsgclk==0))
        clear_bitmap(msgdisplaybuf);
        
    clear_bitmap(msgdisplaybuf);
    set_clip_state(msgdisplaybuf, 1);
    clear_bitmap(msgbmpbuf);
    
    if(MsgStrings[msgstr].tile!=0)
    {
        frame2x2(msgbmpbuf,&QMisc,0,0,MsgStrings[msgstr].tile,MsgStrings[msgstr].cset,
                 (MsgStrings[msgstr].w>>3)+2,(MsgStrings[msgstr].h>>3)+2,0,true,0);
    }
    
    msgclk=msgpos=msgptr=0;
    msgspace=true;
    msg_w=MsgStrings[msgstr].w;
    msg_h=MsgStrings[msgstr].h;
    msg_xpos=MsgStrings[msgstr].x;
    msg_ypos=MsgStrings[msgstr].y;
    cursor_x=0;
    cursor_y=0;
}

// Called to make a message disappear
void dismissmsg()
{
    if(q30_msg_engine())    // 2.55/3.0 quests (q30_msg.cpp)
    {
        q30_msg_dismiss();
        msgpos = msgptr = 0;
        return;
    }

    linkedmsgclk=0;
    msgstr = msgclk=msgpos=msgptr=0;
    cursor_x=0;
    cursor_y=0;
    msg_onscreen = msg_active = false;
    //Link.finishedmsg(); //Not possible?
    clear_bitmap(msgdisplaybuf);
    set_clip_state(msgdisplaybuf, 1);
}

bool q30_compat_rule(int id);
bool q30_quest_rule(int id);
bool q30_active();
bool q30_new_respawn_points();  // q30_triggers.cpp

// 2.55/3.0 quests: a game started, continued or restarted in a Ganon room runs the Ganon intro
// there, as upstream (zelda.cpp init_game/cont_game/restart_level), unless the quest keeps
// qr_GANON_CANT_SPAWN_ON_CONTINUE (325; on for quests before compat rule version 21, as in 2.53).
static bool q30_ganon_on_start()
{
    return q30_active() && tmpscr->room == rGANON && !q30_compat_rule(325);
}

bool q30_show_bottom_8px();     // q30_triggers.cpp
void q30_reset_subscr_speed();  // zc_subscr.cpp
bool q30_msg_more_icon(int str, int *x, int *y, int *sprite);  // q30_core.cpp (q30.h)
void q30_reset_step_statics();                             // link.cpp
void q30_clear_game_suspend();
std::vector<long> q30_take_hi_counters(bool firstplay);    // q30_triggers.cpp
void q30_put_hi_counters(const std::vector<long> &v);
std::vector<long> q30_take_hi_items(bool firstplay);        // q30_triggers.cpp
void q30_put_hi_items(const std::vector<long> &v);
int q30_items_end();                                        // (past 255 for a newer quest with more items)
long q30_dmap_intro_string(int dmap);
void q30_bunny_reset();

void dointro()
{
    if(getenv("ZC_Q30_SUBLOG"))     // diagnostics only
        al_trace("q30 dointro: dmap %d visited %d old intros %d intro string %ld\n", (int)currdmap, (int)game->visited[currdmap],
                 q30_compat_rule(561) ? 1 : 0, q30_dmap_intro_string(currdmap));

    if(game->visited[currdmap]!=1 || (DMaps[currdmap].flags&dmfALWAYSMSG)!=0 || emulation_patches[emu250DMAPINTOREPEAT])
    {
        if(!q30_compat_rule(561))
        {
            // 2.55/3.0 without qr_OLD_DMAP_INTRO_STRINGS: the dmap's intro is a string, shown
            // as any message (upstream's dointro); the old 72-character intro isn't used
            introclk=intropos=72;
            const long str = q30_dmap_intro_string(currdmap);
            if(str > 0 && str < msg_count)
                donewmsg((int)str);
            game->visited[currdmap]=1;
            return;
        }

        dmapmsgclk=0;
        game->visited[currdmap]=1;
        introclk=intropos=0;
    }
    else
    {
        introclk=intropos=72;
    }
}

bool bad_version(int version)
{
    // minimum zquest version allowed for any quest file
    if(version < 0x183)
        return true;
        
    return false;
}

extern char *weapon_string[];
extern char *item_string[];
extern char *sfx_string[];
extern char *guy_string[];


/**********************************/
/******* Other Source Files *******/
/**********************************/

bool get_debug()
{
    //return false; //remove later
    return __debug;
}

void set_debug(bool d)
{
    __debug=d;
    return;
}

void hit_close_button()
{
    close_button_quit=true;
    return;
}

void Z_eventlog(const char *format,...)
{
    static const bool forced_log = getenv("ZC_EVENTLOG") != NULL; // diagnostics, whatever the quest's rule says
    if(get_bit(quest_rules,qr_LOG) || DEVLEVEL > 0 || forced_log)
    {
        char buf[2048];
        
        va_list ap;
        va_start(ap, format);
        vsprintf(buf, format, ap);
        va_end(ap);
        al_trace("%s",buf);
        
        if(zconsole)
            printf("%s",buf);
	//Add event console here. -Z 
	#ifdef _WIN32
		if ( zscript_debugger ) {zscript_coloured_console.cprintf((CConsoleLoggerEx::COLOR_GREEN | CConsoleLoggerEx::COLOR_RED | CConsoleLoggerEx::COLOR_INTENSITY | 
			CConsoleLoggerEx::COLOR_BACKGROUND_BLACK),"%s",buf); }
		#endif
    }
}

// Yay, more extern globals.
extern byte curScriptType;
extern word curScriptNum;
extern std::map<int, std::pair<std::string, std::string> > ffcmap;
extern std::map<int, std::pair<std::string, std::string> > globalmap;
extern std::map<int, std::pair<std::string, std::string> > itemmap;

// 2.55/3.0 quests (upstream's track_repeated_script_error): an identical script error line is
// shown at most once every 300 frames; the repeats in between are only counted, and the count
// comes with the next one shown. A script that errs every frame otherwise writes (and flushes) a
// line a frame, which made such quests run several times slower. True: this one isn't shown;
// `note` is what to print with it (or instead of it), if anything.
static bool q30_repeated_scripterr(const std::string &line, std::string &note)
{
    struct Seen { int last_shown, last_seen, hidden; };
    static std::map<std::string, Seen> seen;
    static bool explained = false;
    const int window = 300;

    if(line.empty() || line[line.size() - 1] != '\n')
        return false;       // only whole lines: a partial one is finished by another call

    // Once a frame (upstream's flush_repeated_script_errors): errors not seen for a window are
    // forgotten, and one that still had uncounted repeats says how many before it goes.
    static int pruned_frame = -1;

    if(frame != pruned_frame)
    {
        pruned_frame = frame;

        for(std::map<std::string, Seen>::iterator it = seen.begin(); it != seen.end(); )
        {
            if(frame - it->second.last_seen >= window || frame < it->second.last_seen)
            {
                if(it->second.hidden)
                    al_trace("previous error repeated %d more times: %s", it->second.hidden, it->first.c_str());

                seen.erase(it++);
            }
            else
                ++it;
        }
    }

    std::map<std::string, Seen>::iterator it = seen.find(line);

    if(it == seen.end())
    {
        Seen s = { frame, frame, 0 };
        seen[line] = s;
        return false;
    }

    Seen &s = it->second;
    s.last_seen = frame;

    if(frame >= s.last_shown && frame - s.last_shown < window)
    {
        ++s.hidden;

        if(!explained)
        {
            explained = true;
            note = "Note: an identical script error is shown at most once every 300 frames - repeats in between are only counted.\n";
        }

        return true;
    }

    if(s.hidden)
    {
        char buf[128];
        sprintf(buf, "  (repeated %d more times in the %d frames since last shown)\n", s.hidden, frame - s.last_shown);
        note = buf;
        s.hidden = 0;
    }

    s.last_shown = frame;
    return false;
}

extern bool zasm30_size_probe;     // ffscript.cpp: an internal array's size is being read
extern bool q30_debugger_quiet;    // the script debugger (port/game/q30_scripts_debug.h)
std::string q30_script_trace();
void q30_script_printed(const std::string &text, bool error);
void q30_debugger_exit();

void Z_scripterrlog(const char * const format,...)
{
    if(zasm30_size_probe || q30_debugger_quiet)
        return;

    if((get_bit(quest_rules,qr_SCRIPTERRLOG) || DEVLEVEL > 0) && quest_header_zelda_version >= 0x255)
    {
        // 2.55/3.0 quests: the whole line at once, unless it repeats one shown in the last 300
        // frames (q30_repeated_scripterr). 2.53 quests: below, unchanged.
        char prefix[512] = "";

        switch(curScriptType)
        {
        case SCRIPT_GLOBAL:
            snprintf(prefix, sizeof(prefix), "Global script %u (%s): ", curScriptNum+1, globalmap[curScriptNum].second.c_str());
            break;

        case SCRIPT_FFC:
            snprintf(prefix, sizeof(prefix), "FFC script %u (%s): ", curScriptNum, ffcmap[curScriptNum-1].second.c_str());
            break;

        case SCRIPT_ITEM:
            snprintf(prefix, sizeof(prefix), "Item script %u (%s): ", curScriptNum, itemmap[curScriptNum-1].second.c_str());
            break;

        default:
            break;
        }

        prefix[sizeof(prefix) - 1] = 0;
        char buf[2048];
        va_list ap;
        va_start(ap, format);
        vsnprintf(buf, sizeof(buf), format, ap);
        va_end(ap);
        buf[sizeof(buf) - 1] = 0;

        std::string note, text = std::string(prefix) + buf;
        const std::string trace = q30_script_trace();

        q30_script_printed(text, true);

        if(!trace.empty())      // where it was, as 3.0's log says it
        {
            if(text[text.size() - 1] == '\n')
                text.erase(text.size() - 1);

            text += trace + "\n";
        }

        if(q30_repeated_scripterr(std::string(prefix) + buf, note))
        {
            if(!note.empty())
                al_trace("%s", note.c_str());

            return;
        }

        al_trace("%s%s", text.c_str(), note.c_str());

        if(zconsole)
            printf("%s", buf);

        if(zscript_debugger)
        {
#ifdef _WIN32
            zscript_coloured_console.cprintf((CConsoleLoggerEx::COLOR_RED | CConsoleLoggerEx::COLOR_INTENSITY |
                CConsoleLoggerEx::COLOR_BACKGROUND_BLACK),"%s%s",prefix,buf);
#endif
        }

        return;
    }

    if(get_bit(quest_rules,qr_SCRIPTERRLOG) || DEVLEVEL > 0)
    {
       
        switch(curScriptType)
        {
		case SCRIPT_GLOBAL:
		    al_trace("Global script %u (%s): ", curScriptNum+1, globalmap[curScriptNum].second.c_str());
			#ifdef _WIN32
			if ( zscript_debugger ) {zscript_coloured_console.cprintf((CConsoleLoggerEx::COLOR_GREEN | CConsoleLoggerEx::COLOR_INTENSITY | 
				CConsoleLoggerEx::COLOR_BACKGROUND_BLACK),"Global script %u (%s): \n", 
				curScriptNum+1, globalmap[curScriptNum].second.c_str()); }
			#endif
		    break;
		    
		case SCRIPT_FFC:
		    al_trace("FFC script %u (%s): ", curScriptNum, ffcmap[curScriptNum-1].second.c_str());
		    
			#ifdef _WIN32
			if ( zscript_debugger ) {zscript_coloured_console.cprintf((CConsoleLoggerEx::COLOR_GREEN | CConsoleLoggerEx::COLOR_INTENSITY | 
				CConsoleLoggerEx::COLOR_BACKGROUND_BLACK),"FFC script %u (%s): ", curScriptNum, ffcmap[curScriptNum-1].second.c_str());}
			#endif
		break;
		    
		case SCRIPT_ITEM:
		    al_trace("Item script %u (%s): ", curScriptNum, itemmap[curScriptNum-1].second.c_str());
			#ifdef _WIN32
			if ( zscript_debugger ) {zscript_coloured_console.cprintf((CConsoleLoggerEx::COLOR_GREEN | CConsoleLoggerEx::COLOR_INTENSITY | 
				CConsoleLoggerEx::COLOR_BACKGROUND_BLACK),"Item script %u (%s): ", curScriptNum, itemmap[curScriptNum-1].second.c_str());}
			#endif
		break;
		default: break;
	
        }
        
        char buf[2048];
        
        va_list ap;
        va_start(ap, format);
        vsprintf(buf, format, ap);
        va_end(ap);
        al_trace("%s",buf);
        
	if(zconsole)
	{
            printf("%s",buf);
	}
	if ( zscript_debugger ) 
	{
		#ifdef _WIN32
		zscript_coloured_console.cprintf((CConsoleLoggerEx::COLOR_RED | CConsoleLoggerEx::COLOR_INTENSITY | 
			CConsoleLoggerEx::COLOR_BACKGROUND_BLACK),"%s",buf);
		#endif
	}
    }
}


bool blockmoving;
#include "sprite.h"
movingblock mblock2;                                        //mblock[4]?

sprite_list  guys, items, Ewpns, Lwpns, Sitems, chainlinks, decorations, particles;

#include "zc_custom.h"
#include "link.h"
LinkClass   Link;

#include "maps.h"
#include "subscr.h"
#include "zc_subscr.h"
#include "guys.h"

#include "title.h"
#include "ending.h"
#include "port/game/q30_scripts.h"
#include "port/game/q30_regions.h"
#include "port/game/q30_show.h"
#include "port/game/q30_triggers.h"   // q30_trig_defer_screen_load (init_game)

#include "zc_sys.h"

// Wait... this is only used by ffscript.cpp!?
void addLwpn(int x,int y,int z,int id,int type,int power,int dir, int parentid)
{
    Lwpns.add(new weapon((fix)x,(fix)y,(fix)z,id,type,power,dir,-1,parentid));
}

void ALLOFF(bool messagesToo, bool decorationsToo)
{
    if(messagesToo)
    {
        clear_bitmap(msgdisplaybuf);
        set_clip_state(msgdisplaybuf, 1);

        if(q30_msg_engine())
            q30_msg_clear_display();    // 2.55/3.0: the string's own display buffers (upstream clear_display_bmps)
    }
    
    clear_bitmap(pricesdisplaybuf);
    set_clip_state(pricesdisplaybuf, 1);
    
    if(items.idCount(iPile))
    {
        loadlvlpal(DMaps[currdmap].color);
    }
    
    items.clear();
    guys.clear();
    Lwpns.clear();
    Ewpns.clear();
    chainlinks.clear();
    q30_portals_clear();    // 2.55/3.0 scripts' portals (q30_scripts_sys.h)
    q30_maze_stop();        // 2.55/3.0: a maze with options (link.cpp)
    clearScriptHelperData();
    
    if(decorationsToo)
        decorations.clear();
        
    particles.clear();
    
    if(Link.getNayrusLoveShieldClk())
    {
        Link.setNayrusLoveShieldClk(Link.getNayrusLoveShieldClk());
    }
    
    Link.resetflags(false);
    Link.reset_hookshot();
    linkedmsgclk=0;
    add_asparkle=0;
    add_bsparkle=0;
    add_df1asparkle=false;
    add_df1bsparkle=false;
    add_nl1asparkle=false;
    add_nl1bsparkle=false;
    add_nl2asparkle=false;
    add_nl2bsparkle=false;
    //  for(int i=0; i<1; i++)
    mblock2.clk=0;
    dismissmsg();
    fadeclk=-1;
    introclk=intropos=72;
    
    lensclk = 0;
    lensid=-1;
    drawguys=Udown=Ddown=Ldown=Rdown=Adown=Bdown=Sdown=true;
    
    if(watch && !cheat_superman)
    {
        Link.setClock(false);
    }
    
    //  if(watch)
    //    Link.setClock(false);
    watch=freeze_guys=loaded_guys=loaded_enemies=blockpath=false;
    stop_sfx(WAV_BRANG);
    
    for(int i=0; i<176; i++)
        guygrid[i]=0;

    q30_armos_reset();
        
    sle_clk=0;
    blockmoving=false;
    q30_mblock_clear();
    fairy_cnt=0;
    
    if(usebombpal)
    {
        memcpy(RAMpal, tempbombpal, PAL_SIZE*sizeof(RGB));
        refreshpal=true;
        usebombpal=false;
    }
}
void centerLink()
{
    Link.setX(120);
    Link.setY(80);
}
fix  LinkX()
{
    return Link.getX();
}
fix  LinkY()
{
    return Link.getY();
}
fix  LinkZ()
{
    return Link.getZ();
}
fix  LinkFakeZ()
{
    return Link.q30_fz();
}
fix  LinkTopZ()
{
    return Link.q30_hz();
}
int  LinkHClk()
{
    return Link.getHClk();
}
int  LinkAction()
{
    return Link.getAction();
}
int  LinkCharged()
{
    return Link.isCharged();
}
int  LinkNayrusLoveShieldClk()
{
    return Link.getNayrusLoveShieldClk();
}
int  LinkHoverClk()
{
    return Link.getHoverClk();
}
int  LinkSwordClk()
{
    return Link.getSwordClk();
}
int  LinkItemClk()
{
    return Link.getItemClk();
}
void setSwordClk(int newclk)
{
    Link.setSwordClk(newclk);
}
void setItemClk(int newclk)
{
    Link.setItemClk(newclk);
}
int  LinkLStep()
{
    return Link.getLStep();
}
void LinkCheckItems()
{
    Link.checkitems();
}
bool LinkGetDontDraw()
{
    return Link.getDontDraw();
}
fix  GuyX(int j)
{
    return guys.getX(j);
}
fix  GuyY(int j)
{
    return guys.getY(j);
}
int  GuyID(int j)
{
    return guys.getID(j);
}
int  GuyMisc(int j)
{
    return guys.getMisc(j);
}
bool  GuySuperman(int j)
{
    if((j>=guys.Count())||(j<0))
    {
        return true;
    }
    
    return ((enemy*)guys.spr(j))->superman !=0;
}

int  GuyCount()
{
    return guys.Count();
}
void StunGuy(int j,int stun)
{
    if(stun<=0) return;
    
    if(((enemy*)guys.spr(j))->q30_hz()==0 && canfall(((enemy*)guys.spr(j))->id))
    {
        ((enemy*)guys.spr(j))->stunclk=zc_min(360,stun*4);
        ((enemy*)guys.spr(j))->fall=-zc_min(FEATHERJUMP,(stun*8)+zc_game_rand()%5);
    }
    else if(((enemy*)guys.spr(j))->q30_hz()==0 && ((enemy*)guys.spr(j))->family == eeLEV && q30_quest_rule(324))    // qr_QUAKE_STUNS_LEEVERS
        ((enemy*)guys.spr(j))->stunclk=zc_min(360,stun*4);
}

fix LinkModifiedX()
{
    return Link.getModifiedX();
}
fix LinkModifiedY()
{
    return Link.getModifiedY();
}
int LinkDir()
{
    return Link.getDir();
}
void add_grenade(int wx, int wy, int wz, int size, int parentid)
{
    if(size)
    {
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wSBomb,0,16*zc_hero_dmgmult(),LinkDir(),
                             -1, parentid));
        Lwpns.spr(Lwpns.Count()-1)->id=wSBomb;
    }
    else
    {
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wBomb,0,4*zc_hero_dmgmult(),LinkDir(),
                             -1, parentid));
        Lwpns.spr(Lwpns.Count()-1)->id=wBomb;
    }
    
    Lwpns.spr(Lwpns.Count()-1)->clk=48;
    Lwpns.spr(Lwpns.Count()-1)->misc=50;
}

fix distance(int x1, int y1, int x2, int y2)

{
    return (fix)sqrt(zc_pow((double)abs(x1-x2),2)+zc_pow((double)abs(y1-y2),2));
}

bool getClock()
{
    return Link.getClock();
}
void setClock(bool state)
{
    Link.setClock(state);
}
void CatchBrang()
{
    Link.Catch();
}

/**************************/
/***** Main Game Code *****/
/**************************/

#ifdef ZC_PORT
// The ZC version the loaded quest was built with, "" if its header doesn't say.
static std::string quest_built_with()
{
    return zc_quest_built_with(QHeader.zelda_version, QHeader.build);
}

// The window title: the program's name, followed by the quest's name and the
// ZC version it was built with while one is being played.
void set_quest_window_title(bool in_quest)
{
    if(!zc_window_title.empty())
    {
        set_window_title(zc_window_title.c_str());
        return;
    }

    std::string name;

    if(in_quest)
    {
        // Quest titles are 8-bit text from the quest file, the window wants UTF-8.
        for(size_t i=0; i<sizeof(QHeader.title) && QHeader.title[i]; ++i)
        {
            unsigned char c = QHeader.title[i];

            if(c<0x20 || c==0x7F)
                c = ' ';

            // Some titles are padded with spaces to lay out on the title screen
            if(c==' ' && !name.empty() && name[name.size()-1]==' ')
                continue;

            if(c<0x80)
                name += (char)c;
            else
            {
                name += (char)(0xC0|(c>>6));
                name += (char)(0x80|(c&0x3F));
            }
        }

        size_t first = name.find_first_not_of(' ');
        name = (first==std::string::npos) ? "" : name.substr(first, name.find_last_not_of(' ')-first+1);

        if(name.empty()) // Untitled quest: its file name
        {
            name = get_filename(qstpath);
            size_t dot = name.find_last_of('.');

            if(dot!=std::string::npos && dot>0)
                name.erase(dot);
        }
    }

    std::string title = ZPLAYER_WINDOW_TITLE;

    if(!name.empty())
    {
        title += " - " + name;
        std::string built_with = quest_built_with();

        if(!built_with.empty())
            title += " (built with ZC " + built_with + ")";
    }

    set_window_title(title.c_str());
}
#endif

int load_quest(gamedata *g, bool report)
{
    chop_path(qstpath);
    char *tempdir=(char *)"";
#ifndef ALLEGRO_MACOSX
    tempdir=qstdir;
#endif
    
    if(g->get_quest()<255)
    {
        // Check the ZC directory first for 1st-4th quests; check qstdir if they're not there
        sprintf(qstpath, "%s.qst", ordinal(g->get_quest()));
        
        if(!exists(qstpath))
        {
            sprintf(qstpath,"%s%s.qst",tempdir,ordinal(g->get_quest()));
        }
    }
    else
    {
        if(is_relative_filename(g->qstpath))
        {
            sprintf(qstpath,"%s%s",qstdir,g->qstpath);
        }
        else
        {
            sprintf(qstpath,"%s", g->qstpath);
        }

		// ZC paths are retarded.
		// This is just an awful hack, and generally some of the worst code ever written, but it only ever gets run
		// when there would be a "file not found error"... (it's easier than dealing with everything else. Sue me.)
		//
		// *side note*
		// It does have a few perks though: You can now move around entire folders and sub-folders from one ZC directory to the next,
		// and we can find them! You can even put all the ZC quests into different sub-directories and share save files, etc..
		// ~Gleeok
		if(!exists(qstpath))
		{
			al_trace("File not found \"%s\". Searching...\n", qstpath);

			if(exists(g->qstpath)) //not found? -try this place first:
			{
				sprintf(qstpath,"%s", g->qstpath);
				al_trace("Set quest path to \"%s\".\n", qstpath);
			}
			else // Howsabout in here?
			{
				std::string gQstPath = g->qstpath;
				size_t bs1 = 0;
				size_t bs2 = std::string::npos;

				// Keep searching through every parent directory as if it was the current one.
				while(bs1 != std::string::npos || bs2 != std::string::npos)
				{
					bs1 = gQstPath.find_first_of('/');
					if(bs1 != std::string::npos)
					{
						gQstPath = gQstPath.substr(bs1 + 1, std::string::npos);
					}
					else
					{
						bs2 = gQstPath.find_first_of('\\');
						if(bs2 != std::string::npos)
							gQstPath = gQstPath.substr(bs2 + 1, std::string::npos);
					}

					if(exists(gQstPath.c_str())) //Quick! Try it now!
					{
						sprintf(qstpath,"%s", gQstPath.c_str());
						al_trace("Set quest path to \"%s\".\n", qstpath);
						break;
					}
					else //Still no dice eh?
					{
						char cwdbuf[260];
						memset(cwdbuf,0,260*sizeof(char));
#ifdef _ALLEGRO_WINDOWS
						_getcwd(cwdbuf, 260);
#else
                        getcwd(cwdbuf, 260);
#endif

						std::string path = cwdbuf;
						std::string fn;

						if(path.size() != 0 && 
							!(*(path.end()-1)=='/' || *(path.end()-1)=='\\')
							)
						{
							path += '/';
						}

						fn = path + gQstPath;

						if(exists(fn.c_str())) //Last chance for hookers and blackjack truck stop
						{
							sprintf(qstpath,"%s", fn.c_str());
							al_trace("Set quest path to \"%s\".\n", qstpath);
							break;
						}
					}
				} //while

			}
		}//end hack

    }
    
    //setPackfilePassword(datapwd);
    byte skip_flags[4];
    
    for(int i=0; i<4; ++i)
    {
        skip_flags[i]=0;
    }
    
    int ret = loadquest(qstpath,&QHeader,&QMisc,tunes+ZC_MIDI_COUNT,false,true,true,true,skip_flags);
    //setPackfilePassword(NULL);
    
    if(!g->title[0] || g->get_hasplayed() == 0)
    {
        strcpy(g->version,QHeader.version);
        strcpy(g->title,QHeader.title);
    }
    else
    {
        if(!ret && strcmp(g->title,QHeader.title))
        {
            ret = qe_match;
        }
    }
    
    if(QHeader.minver[0])
    {
        if(strcmp(g->version,QHeader.minver) < 0)
            ret = qe_minver;
    }

    if(ret && report)
    {
        system_pal();
        char buf1[80],buf2[80];
        sprintf(buf1,"Error loading %s:",get_filename(qstpath));
        sprintf(buf2,"%s",qst_error[ret]);
        jwin_alert("File error",buf1,buf2,qstpath,"OK",NULL,13,27,lfont);
        
        if(standalone_mode)
        {
            exit(1);
        }
        
        game_pal();
    }
    
    return ret;
}

void init_dmap()
{
    // readjust disabled items; could also do dmap-specific scripts here
    for(int i=0; i<MAXITEMS; i++)
    {
        game->items_off[i] &= (~1); // disable last bit - this one is set by dmap
        game->items_off[i] |= DMaps[currdmap].disableditems[i]; // and reset if required
    }
    
    flushItemCache();
    // also update subscreens
    update_subscreens();
    verifyBothWeapons();
    
    return;
}

// Newer quests: the active global script's first frame isn't held back by a message (game_loop).
static bool q30_global_first_frame = false;
extern bool q30_skip_script_draws;   // ffscript.cpp: no new script drawing under a freezing message

// 2.55/3.0: a scroll just ended (LinkClass::scrollscr): the game loop starts the next frame at once,
// with no frame for the rest of this one (upstream's GAMEFLAG_RESET_GAME_LOOP)
bool q30_reset_game_frame = false;

// 2.55/3.0 quests: upstream's get_continue_life, with the quest's HP per heart; never 0. (The
// continue hearts are kept in hearts here: the init data's HP over its HP per heart.)
static int q30_continue_life()
{
    const int maxlife = game->get_maxlife(), hp = zc_hp_per_heart();
    int life;

    if(game->get_cont_percent())
    {
        life = maxlife * game->get_cont_hearts() / 100;

        if(maxlife % hp == 0)   // whole hearts, at least one
            life = zc_max(life - life % hp, hp);
    }
    else
        life = game->get_cont_hearts() * hp;

    return zc_max(life, 1);
}

// A 2.55/3.0 Game->Reload() is loading the last save again (title.cpp's titlescreen).
bool game_reloading = false;

// ZC_TEST_SAVE_RELOAD=frame[,frame...] (test runs only): at the end of each listed frame of the run (in a
// replay its frame number, which counts the frames before the game too)
// the game is saved and loaded again in place, as a script's Game->Save() then Game->Reload() do,
// reading the save back from the save file (title.cpp), so a test run saves and continues in one run.
static void test_save_reload_tick()
{
    static const char *frames = getenv("ZC_TEST_SAVE_RELOAD");
    static int counted = 0;

    if(!frames || Quit || !Playing)
        return;

    ++counted;
    const int at = replay_active() ? replay_frame_number() : counted;   // (a replay's own frame count)

    for(const char *p = frames; *p; )
    {
        if(atoi(p) > 0 && atoi(p) == at)     // (any other value: reloads only read the file)
        {
            al_trace("test: save and reload at frame %d\n", at);
            save_game(false);
            Quit = qRELOAD;
            skipcont = 1;
            return;
        }

        p = strchr(p, ',');
        if(!p)
            break;
        ++p;
    }
}

int init_game()
{
    q30_clear_engine();
    q30_clear_game_suspend();   // (upstream's FFCore.init)
    {
        void q30_install_enemy_fall_hook();     // guys.cpp: 2.55/3.0 enemies falling into pits
        q30_install_enemy_fall_hook();
    }
    q30_region_forget();        // 3.0 scrolling regions: none until a screen is loaded

    zc_game_srand(replay_seed((unsigned int)zc_session_value(SV_SEED, (int)time(0))));      // also upstream's generators (port/game/zc_rng.h)
    //introclk=intropos=msgclk=msgpos=dmapmsgclk=0;
	draw_screen_clip_rect_x1=0; //Prevent the ending sequence from carrying over through 'Reset System' -Z
	draw_screen_clip_rect_x2=255;
	draw_screen_clip_rect_y1=0;
	draw_screen_clip_rect_y2=223;	
	
//Some initialising globals
    didpit=false;
    Link.unfreeze();
    Link.reset_hookshot();
    Link.reset_ladder();
    linkedmsgclk=0;
    if(q30_msg_engine())
        q30_msg_init();     // 2.55/3.0: upstream's init_string_vars
    q30_portals_reset();    // 2.55/3.0 scripts' portals and saved portals
    blockmoving=false;
    q30_mblock_clear();
    add_asparkle=0;
    add_bsparkle=0;
    add_df1asparkle=false;
    add_df1bsparkle=false;
    add_nl1asparkle=false;
    add_nl1bsparkle=false;
    add_nl2asparkle=false;
    add_nl2bsparkle=false;
    gofast=false;
    //al_trace("Clearing old RenderTarget\n");
    // Clear the last set render target between games, back to the screen (-1).
    // The 2.53 build this port started from cleared it to 0, an off-screen
    // bitmap, so every script drawing in a 2.53-or-older quest was invisible
    // until the script picked a target itself; upstream fixed that two days
    // later (89e1373d, "old ghosted enemies were invisible") and 2.53.1 ships -1.
    zscriptDrawingRenderTarget->SetCurrentRenderTarget(-1);
    
    cheat=0;
    q30_game_frame_base=frame;  // (upstream resets its global frame counter here)
    q30_light_wave_clk=0;
    wavy=quakeclk=0;
    show_layer_0=show_layer_1=show_layer_2=show_layer_3=show_layer_4=show_layer_5=show_layer_6=true;
    show_layer_over=show_layer_push=show_sprites=show_ffcs=true;
    cheat_superman=do_cheat_light=do_cheat_goto=show_walkflags=show_ff_scripts=show_hitboxes=false;
    q30_show_forget();
    
    for(int x = 0; x < Q30_MAXITEMS; x++)
    {
        lens_hint_item[x][0]=0;
        lens_hint_item[x][1]=0;
    }
    
    for(int x = 0; x < MAXWPNS; x++)
    {
        lens_hint_weapon[x][0]=0;
        lens_hint_weapon[x][1]=0;
    }
    
    
//Confuse the cheaters by moving the game data to a random location
    if(game != NULL)
        delete game;
        
    char *dummy = (char *) zc_malloc((rand()%(RAND_MAX/2))+32);
    game = new gamedata;
    game->Clear();
    
    zc_free(dummy);
    
//Copy saved data to RAM data (but not global arrays)
    game->Copy(saves[currgame]);
    flushItemCache();
    
//Load the quest
    //setPackfilePassword(datapwd);
    int ret = load_quest(game);
    zc_schemes_quest(qstpath);
    
    if(ret != qe_OK)
    {
        Quit = qERROR;
        //setPackfilePassword(NULL);
        return 1;
    }
    
    //setPackfilePassword(NULL);

    sprite::q30_uids_start(q30_active(), &Link);    // 2.55/3.0: upstream's sprite uid numbering
#ifdef ZC_PORT
    zc_rng_upstream = q30_active();                 // 2.55/3.0: upstream's random numbers from here on
    zc_rng_frame = replay_current_frame;            // (the draw trace's frame numbers, ZC_RNG_TRACE)
#endif

    // 2.55/3.0: upstream's init_game_vars sets Playing before the first screen loads, so the play
    // time also counts the frames before the opening (the fade into a dark start room)
    if(q30_active())
        Playing=true;

    // 2.55/3.0 quests: "editor only" combos aren't drawn, "transparent" ones are see-through
    // on layers (tiles.cpp). 2.53 quests draw every combo as they always have.
    tiles_newer_combo_flags = quest_header_zelda_version >= 0x255;

    // 2.55/3.0: a quest that doesn't hide the playing field's bottom 8 rows gets the 232-row
    // picture (upstream's updateShowBottomPixels); 2.53 quests keep 224.
    zc_set_view_height(q30_show_bottom_8px() ? 232 : 224);
    draw_screen_clip_rect_y2=zc_view_h-1;
    q30_reset_subscr_speed();   // the active subscreen's slide speed (zc_subscr.cpp)

    // 2.55/3.0: a standalone (or test) start counts the play time as a new game does; its save
    // never went through the file select that sets it (upstream's test mode shows the time)
    if(quest_header_zelda_version >= 0x255 && standalone_mode && !game->get_hasplayed())
        game->set_timevalid(1);

    // A DMap can name a map the quest doesn't have, and the game would then read
    // past the end of the list. Those maps get blank screens; map_count stays as is.
    size_t maps_needed = map_count;

    for(int d = 0; d < MAXDMAPS; ++d)
    {
        if((size_t)DMaps[d].map + 1 > maps_needed)
            maps_needed = (size_t)DMaps[d].map + 1;
    }

    if(maps_needed * MAPSCRS > TheMaps.size())
        TheMaps.resize(maps_needed * MAPSCRS);

#ifdef ZC_PORT
    set_quest_window_title(true);
#endif

    char keyfilename[2048]; //master key .key
    char keyfilename2[2048]; //zquest key .zpwd
    char keyfilename3[2048]; //zc cheats only key, .zcheat
    replace_extension(keyfilename, qstpath, "key", 2047);
    replace_extension(keyfilename2, qstpath, "zpwd", 2047);
    replace_extension(keyfilename3, qstpath, "zcheat", 2047);
    bool gotfromkey=false;
    bool gotfrompwdfile=false;
    bool gotfromcheatfile=false;
    
    if(exists(keyfilename))
    {
	    al_trace("Found a Quest Master Key, filename: %s\n", keyfilename);
        char password[32], pwd[32];
        PACKFILE *fp = pack_fopen_password(keyfilename, F_READ,"");
        char msg[80];
        memset(msg,0,80);
        pfread(msg, 80, fp,true);
        
        if(strcmp(msg,"ZQuest Auto-Generated Quest Password Key File.  DO NOT EDIT!")==0)
        {
		//al_trace("Found Quest Master Key\n");
            short ver;
            byte  bld;
            p_igetw(&ver,fp,true);
            p_getc(&bld,fp,true);
            memset(password,0,32);
            pfread(password, 30, fp,true);
            /*
            get-questpwd(&QHeader, pwd);
            if (strcmp(pwd,password)==0)
            {
            	gotfromkey=true;
            }
            */
            gotfromkey=check_questpwd(&QHeader, password);
            memset(password,0,32);
            memset(pwd,0,32);
        }
        
        pack_fclose(fp);
	goto skip_keychecks;
    }
    
    if(exists(keyfilename2)) //zquest key...superfluous?
    {
	    al_trace("Found a ZQuest Password Key, filename: %s\n", keyfilename2);
        char password[32], pwd[32];
        PACKFILE *fp = pack_fopen_password(keyfilename2, F_READ,"");
        char msg[80];
        memset(msg,0,80);
        pfread(msg, 80, fp,true);
        
        if(strcmp(msg,"ZQuest Auto-Generated Quest Password Key File.  DO NOT EDIT!")==0)
        {
            short ver;
            byte  bld;
            p_igetw(&ver,fp,true);
            p_getc(&bld,fp,true);
            memset(password,0,32);
            pfread(password, 30, fp,true);
            /*
            get-questpwd(&QHeader, pwd);
            if (strcmp(pwd,password)==0)
            {
            	gotfromkey=true;
            }
            */
            gotfrompwdfile=check_questpwd(&QHeader, password);
            memset(password,0,32);
            memset(pwd,0,32);
        }
        
        pack_fclose(fp);
    }
    
    if(exists(keyfilename3)) //zc cheat key
    {
	    al_trace("Found a ZC Cheat Key, filename: %s\n", keyfilename3);
	    
        char password[32], pwd[32];
        PACKFILE *fp = pack_fopen_password(keyfilename3, F_READ,"");
        char msg[80];
        memset(msg,0,80);
        pfread(msg, 80, fp,true);
        
        if(strcmp(msg,"ZQuest Auto-Generated Quest Password Key File.  DO NOT EDIT!")==0)
        {
		//al_trace("checking .zcheat file header %s","\n");
            short ver;
            byte  bld;
            p_igetw(&ver,fp,true);
            p_getc(&bld,fp,true);
		//al_trace("about to read password\n");
            memset(password,0,32);
		pfread(password, 30, fp,true);
            //pfread(password, 30, fp,true);
		
		//al_trace("making space for hash\n");
		char unhashed_pw[32];
		memset(unhashed_pw,0,32);
		
            
		
		char hashmap = 'Z';
		hashmap += 'Q';
		hashmap += 'U';
		hashmap += 'E';
		hashmap += 'S';
		hashmap += 'T';
		
		//al_trace("applying reverse hash\n");
		for ( int q = 0; q < 32; q++ ) 
		{
			unhashed_pw[q] = password[q] - hashmap;
		}
		//al_trace("hashed password is: %s\n", password);
		//al_trace("un-hashed password is: %s\n", unhashed_pw);
		
		
		
            
            //get-questpwd(&QHeader, pwd);
            //if (strcmp(pwd,password)==0)
            //{
            //	gotfromkey=true;
            //}
            
           // gotfromcheatfile=check_questpwd(&QHeader, unhashed_pw);
            memset(password,0,32);
            memset(unhashed_pw,0,32);
            memset(pwd,0,32);
	    cheat=4;
        }
        
        pack_fclose(fp);
    }
    else goto skip_keycheats;
    
    skip_keychecks:
    
    if(gotfromkey)
    {
        cheat=4;
    }
    
    skip_keycheats:

    // ZC_TEST_START (test runs only) is upstream's test mode, which gives a 2.55/3.0 quest's
    // game cheat level 4 (init_game: "Cheats enabled: Test Mode active"; Game->MaxCheat reads 4)
    if((q30_active() && getenv("ZC_TEST_START") && *getenv("ZC_TEST_START")) || zc_test_mode)
        cheat=4;

    bool firstplay = (game->get_hasplayed() == 0);
    
    
    
    BSZ = get_bit(quest_rules,qr_BSZELDA)!=0;
    //setuplinktiles(zinit.linkanimationstyle);
    
    COOLSCROLL = (get_bit(quest_rules,qr_COOLSCROLL)!=0 ? 1 : 0) |
                 (get_bit(quest_rules,qr_OVALWIPE)!=0 ? 2 : 0) |
                 (get_bit(quest_rules,qr_TRIANGLEWIPE)!=0 ? 4 : 0) |
                 (get_bit(quest_rules,qr_SMASWIPE)!=0 ? 8 : 0) |
                 (q30_quest_rule(187) ? 16 : 0);    // 2.55/3.0's qr_FADEBLACKWIPE (bosFADEBLACK)
    identifyCFEnemies();
                 
    //  NEWSUBSCR = get_bit(quest_rules,qr_NEWSUBSCR);
    
    //  homescr = currscr = DMaps[0].cont;
    //  currdmap = warpscr = worldscr=0;
    if(firstplay)
    {
        game->set_continue_dmap(zinit.start_dmap);

        // ZC_TEST_INIT_ITEMS=id,...: test runs only, the new game starts with those items (below
        // 256) as if the quest's init data had them, so resetItems gives them
        if(const char *test_init = getenv("ZC_TEST_INIT_ITEMS"))
        {
            for(const char *p = test_init; *p; )
            {
                const int id = atoi(p);
                if(id >= 0 && id < MAXITEMS)
                {
                    zinit.items[id] = true;
                    al_trace("test: starting item %d\n", id);
                }
                p = strchr(p, ',');
                if(!p)
                    break;
                ++p;
            }
        }

        resetItems(game,&zinit,true);   // (2.55/3.0: the starting items past 255 too)
	if ( quest_header_zelda_version < 0x190 ) { game->set_maxbombs(8); al_trace("Starting bombs set to %d for a quest made in ZC %x\n", game->get_maxbombs(), quest_header_zelda_version); }
    }
    
    currdmap = warpscr = worldscr=game->get_continue_dmap();
    init_dmap();
    
    if(game->get_continue_scrn() >= 0x80)
    {
        //if ((DMaps[currdmap].type&dmfTYPE)==dmOVERW || QHeader.zelda_version <= 0x190)
        if((DMaps[currdmap].type&dmfTYPE)==dmOVERW)
        {
            homescr = currscr = DMaps[currdmap].cont;
        }
        else
        {
            homescr = currscr = DMaps[currdmap].cont + DMaps[currdmap].xoff;
        }
    }
    else
    {
        homescr = currscr = game->get_continue_scrn();
    }

    // ZC_LIGHTSCAN (test runs only): lists dark screens as ZC_TEST_START takes them
    if(getenv("ZC_LIGHTSCAN"))
    {
        int shown = 0;
        for(int dm = 0; dm < MAXDMAPS && shown < 16; ++dm)
        {
            if(DMaps[dm].level <= 0 || DMaps[dm].map >= map_count)
                continue;
            for(int s = 0; s < 0x80 && shown < 16; ++s)
            {
                const int col = (s & 15) - DMaps[dm].xoff;
                if(col < 0 || col > 7 || !(TheMaps[DMaps[dm].map * MAPSCRS + s].flags & fDARK))
                    continue;
                al_trace("test: dark screen: ZC_TEST_START=%d,%d (level %d)\n", dm, s - DMaps[dm].xoff, DMaps[dm].level);
                ++shown;
                break;  // one per DMap
            }
        }

        void q30_test_list_features();
        q30_test_list_features();

        // screens whose item triggers secrets (flags8 0x80) or waits for them (0x40)
        shown = 0;
        for(int dm = 0; dm < MAXDMAPS && shown < 24; ++dm)
        {
            if(DMaps[dm].map >= map_count || (dm > 0 && DMaps[dm].map == DMaps[dm - 1].map && DMaps[dm].xoff == DMaps[dm - 1].xoff))
                continue;
            for(int s = 0; s < 0x80 && shown < 24; ++s)
            {
                const mapscr &m = TheMaps[DMaps[dm].map * MAPSCRS + s];
                const int col = (s & 15) - DMaps[dm].xoff;
                if(col < 0 || ((DMaps[dm].type & dmfTYPE) != dmOVERW && col > 7) || !(m.valid & mVALID) || !(m.flags8 & 0xC0) || !m.hasitem)
                    continue;
                long ipk;
                int imode, ips, ipsf;
                void q30_item_pickup_info(int item, long *pickup, int *mode, int *pstring, int *psflags);
                q30_item_pickup_info(m.item, &ipk, &imode, &ips, &ipsf);
                al_trace("test: item screen%s%s: ZC_TEST_START=%d,%d,%d,%d item %d (family %d, hearts %d, pickup 0x%lx mode %d) room %d flags %x\n", (m.flags8 & 0x80) ? " itemsecret" : "",
                         (m.flags8 & 0x40) ? " secretitem" : "", dm, s - DMaps[dm].xoff, m.itemx, m.itemy + 16, m.item,
                         itemsbuf[m.item].family, itemsbuf[m.item].pickup_hearts, (unsigned long)ipk, imode, m.room, m.flags);
                ++shown;
            }
        }
    }

    // ZC_DMAPSCAN (test runs only): each DMap whose continue screen is a valid screen, for
    // picking test starts (cont = the map screen; Link starts at warp return A, wr)
    if(getenv("ZC_DMAPSCAN"))
    {
        for(int dm = 0; dm < MAXDMAPS; ++dm)
        {
            const dmap &d = DMaps[dm];
            const int ow = (d.type & dmfTYPE) == dmOVERW;
            const int cont = ow ? d.cont : d.cont + d.xoff;
            if(d.map >= map_count || cont < 0 || cont >= 0x80 || !(TheMaps[d.map * MAPSCRS + cont].valid & mVALID))
                continue;
            int screens = 0;
            for(int s = 0; s < 0x80; ++s)
            {
                const int col = (s & 15) - d.xoff;
                screens += (ow || (col >= 0 && col <= 7)) && (TheMaps[d.map * MAPSCRS + s].valid & mVALID);
            }
            const mapscr &m = TheMaps[d.map * MAPSCRS + cont];
            al_trace("test: dmapscan %d map %d type %d level %d xoff %d cont %d screens %d wr %d %d name %s\n", dm, d.map, d.type & dmfTYPE,
                     (int)d.level, (int)d.xoff, cont, screens, m.warpreturnx[0], m.warpreturny[0], d.name);
        }
    }

    // ZC_TEST_START=dmap[,screen[,x,y]]: test runs only, starts there (the screen within the
    // DMap; without one, the DMap's continue screen; x,y place Link, below)
    if(const char *test_start = game_reloading ? NULL : getenv("ZC_TEST_START"))
    {
        int dm = -1, sc = -1;
        const int got = sscanf(test_start, "%d,%d", &dm, &sc);
        if((got == 1 || (got >= 2 && sc == -1)) && dm >= 0 && dm < MAXDMAPS)     // screen -1: the continue screen
            sc = DMaps[dm].cont;
        if(got >= 1 && dm >= 0 && dm < MAXDMAPS && sc >= 0 && sc < 0x80)
        {
            currdmap = warpscr = worldscr = dm;
            init_dmap();
            homescr = currscr = sc + DMaps[currdmap].xoff;
            game->set_continue_dmap(currdmap);
            al_trace("test: start on dmap %d screen %d\n", dm, (int)currscr);

            // a 2.55/3.0 quest: the hero's name upstream's test mode and replays give the new
            // game ("Hero", zelda.cpp), not the quest file's name the standalone save took
            if(q30_active())
            {
                char hero[] = "Hero";
                game->set_name(hero);
            }
        }
    }

    if(zc_test_mode && !game_reloading)
    {
        currdmap = warpscr = worldscr = zc_test_dmap;
        init_dmap();
        homescr = currscr = zc_test_screen;
        game->set_continue_dmap(currdmap);
        al_trace("Test mode: \"%s\", %d, %d\n", standalone_quest, zc_test_dmap, zc_test_screen);

        char hero[] = "Hero";
        game->set_name(hero);
    }

    lastentrance = currscr;
    game->set_continue_scrn(lastentrance);
    lastentrance_dmap = currdmap;
    currmap = DMaps[currdmap].map;
    dlevel = DMaps[currdmap].level;
    sle_x=sle_y=newscr_clk=opendoors=Bwpn=Bpos=0;
    fadeclk=-1;
    
    // (2.55/3.0: upstream's mark_visited marks every screen unless qr_ONLY_MARK_SCREENS_VISITED_IF_MAP_VIEWABLE)
    if((DMaps[currdmap].flags&dmfVIEWMAP) || (q30_active() && !q30_compat_rule(475)))
    {
        game->maps[(currmap*MAPSCRSNORMAL)+currscr] |= mVISITED;              // mark as visited
    }
    
    for(int i=0; i<6; i++)
    {
        visited[i]=-1;
    }
    
    game->lvlitems[9] &= ~liBOSS;
    
    ALLOFF();
    whistleclk=-1;
    clockclk=0;
#ifdef ZC_PLAYER_BUILD
    extern int q30_subscr_item_clk;     // (upstream's subscr_item_clk starts again with each game)
    q30_subscr_item_clk=0;
#endif
    currcset=DMaps[currdmap].color;
    darkroom=naturaldark=false;
    
    tmpscr[0].zero_memory();
    tmpscr[1].zero_memory();
    
    //Script-related nonsense
    script_drawing_commands.Clear();
    q30_skip_script_draws = false;
    
    {
        // 2.55/3.0: counters past 32 live in an array at the end of globalRAM (q30_triggers.cpp);
        // a new game's, set by resetItems above, must outlast the arrays being remade
        std::vector<long> q30_counters = q30_take_hi_counters(firstplay);
        std::vector<long> q30_items = q30_take_hi_items(firstplay);     // (items 256 and up, the same)
        initZScriptArrayRAM(firstplay);
        q30_put_hi_counters(q30_counters);
        q30_put_hi_items(q30_items);

        if(firstplay)
            q30_new_game_level_states();    // (2.55/3.0: the init data's, now that the arrays are there)

        zasm30_extra_gd_load(firstplay ? NULL : game);  // (2.55/3.0: global variables past 255, from the save)
        zasm30_objects_load(firstplay);                 // (and what its scripts made)
    }
    initZScriptGlobalRAM();
    global_wait=false;
    
    //loadscr(0,currscr,up);
    q30_trig_defer_screen_load = q30_active();     // (2.55/3.0: they run after Link.init, as upstream)
    loadscr(0,currdmap,currscr,-1,false);
    q30_trig_defer_screen_load = false;

    // 2.55/3.0: upstream 3.0's init_game charts the start screen on the map as well
    // (mark_visited: markBmap), so a new game or a continue shows its room at once
    if(q30_active())
        markBmap(-1);

    putscr(scrollbuf,0,0,&tmpscr[0]);
    putscrdoors(scrollbuf,0,0,&tmpscr[0]);

    //preloaded freeform combos
    //ffscript_engine(true); Can't do this here! Global arrays haven't been allocated yet... ~Joe
    
    Link.init();
    q30_reset_step_statics();    // link.cpp: upstream's HeroClass::reset_step_statics (2.55+ walking only)
    Link.resetflags(true);

    // (upstream's test mode: on the return square picked, or in the middle if it isn't set)
    if(zc_test_mode && currdmap == zc_test_dmap && currscr == zc_test_screen)
    {
        const int x = tmpscr->warpreturnx[zc_test_square], y = tmpscr->warpreturny[zc_test_square];
        Link.setX(x || y ? x : 16*8);
        Link.setY(x || y ? y : 16*5);
    }

    // ZC_TEST_START=dmap,screen,x,y: test runs only, Link starts at x,y there
    if(const char *test_start = getenv("ZC_TEST_START"))
    {
        int dm, sc, tx, ty;
        // (on a reload only where the test starts, as upstream's test mode puts Link on its screen)
        if(sscanf(test_start, "%d,%d,%d,%d", &dm, &sc, &tx, &ty) == 4
           && (!game_reloading || (dm == currdmap && dm >= 0 && dm < MAXDMAPS && sc + DMaps[dm].xoff == currscr)))
        {
            Link.setX(tx);
            Link.setY(ty);
        }

        // (where upstream's test mode would put Link: the screen's return squares)
        al_trace("test: Link at %d,%d dir %d (no arrival rule %d); the screen's arrival square %d,%d, return squares %d,%d %d,%d %d,%d %d,%d\n",
                 int(LinkX()), int(LinkY()), Link.getDir(), get_bit(quest_rules,qr_NOARRIVALPOINT) ? 1 : 0, tmpscr->warparrivalx, tmpscr->warparrivaly, tmpscr->warpreturnx[0], tmpscr->warpreturny[0],
                 tmpscr->warpreturnx[1], tmpscr->warpreturny[1], tmpscr->warpreturnx[2], tmpscr->warpreturny[2],
                 tmpscr->warpreturnx[3], tmpscr->warpreturny[3]);
    }

    // 2.55/3.0 quests without qr_OLD_INIT_SCRIPT_TIMING, a new game: upstream's init_game runs the
    // Init script and the hero's init script here, after Hero.init and before the life is set and
    // the buttons get their items, so the init data's HP wins over an HP the Init script set and
    // the buttons see the items it gave (Shadowblazer's Tiny Quest under Debug->Testing).
    const bool q30_early_init = quest_header_zelda_version >= 0x255 && !q30_quest_rule(676);

    if(q30_early_init && firstplay)
    {
        memset(game->screen_d, 0, MAXDMAPS * 64 * 8 * sizeof(long));
        q30_init_arrays(true);
        ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_INIT);
        q30_init_arrays(false);
        q30_run_hero_script(1); // the hero's init script
    }

    if(q30_new_respawn_points())
        Link.q30_start_respawn_point();     // (2.55/3.0: only on safe ground, as upstream)
    else
        Link.setEntryPoints(LinkX(),LinkY());

    copy_pal((RGB*)data[PAL_GUI].dat,RAMpal);
    loadfullpal();
    ringcolor(false);
    loadlvlpal(DMaps[currdmap].color);
    lighting(false,true);

    // 2.55/3.0: upstream's init_game clears these before the screen loads (above), not after,
    // so a quake or wave a combo trigger starts as the first screen loads stays on
    // (Mystical Harps' Dungeons Deathrooms, 365/2)
    if(!q30_active())
        wavy=quakeclk=0;

    if(firstplay)
    {
        game->set_life(zc_init_life());     // (2.55/3.0: the init data's HP, upstream's counter[crLIFE])
    }
    else if(q30_active())
    {
        // (a save made before 2.53.444.10: the max life its new game lacked in the quest's HP)
        game->set_maxlife(game->get_maxlife() + q30_old_save_life_shortfall(game));
        game->set_life(q30_continue_life());
    }
    else
    {
        if(game->get_cont_percent())
        {
            if(game->get_maxlife()%HP_PER_HEART==0)
                game->set_life(((game->get_maxlife()*game->get_cont_hearts()/100)/HP_PER_HEART)*HP_PER_HEART);
            else
                game->set_life(game->get_maxlife()*game->get_cont_hearts()/100);
        }
        else
        {
            game->set_life(game->get_cont_hearts()*HP_PER_HEART);
        }
    }

    if(firstplay)
        game->set_hasplayed(1);
        
    update_subscreens();
    
    load_Sitems(&QMisc);
    
    // 2.55/3.0 under qr_OLD_SUBSCR, a new game: no button has a slot yet (upstream's init_game),
    // so a button nothing fits stays empty, and the subscreen's cursor starts on the other one's
    // item, where 2.53 keeps the new save's slot 0.
    bool q30_old_subscreens();      // q255_basic.cpp
    if(firstplay && q30_old_subscreens())
        game->awpn = game->bwpn = 255;

    // 2.55/3.0 with the newer subscreens (upstream's init_game): a new game's buttons start on the
    // subscreen's default slots, a loaded one's on its own, each slot on its page, with no search
    // for an item (link.cpp q30_init_paged_buttons). The rest keep 2.53's start.
    const bool q30_paged = q30_paged_buttons();
    bool usesaved = (game->get_quest() == 0xFF); //What was wrong with firstplay?

    if(q30_paged)
        q30_init_paged_buttons(firstplay);
    else if(q30_old_movepos_buttons())  // 2.55/3.0 under qr_OLD_SUBSCR with the newer subscreens (link.cpp)
        q30_old_init_buttons(firstplay, usesaved);
    else
    {
//load the previous weapons -DD
        int apos = 0;
        int bpos = 0;

        if(!get_bit(quest_rules,qr_SELECTAWPN))
        {
            // Nothing else sets these without qr_SELECTAWPN, so don't keep an item from
            // a quest played earlier in this session on the A button.
            directItem = -1;
            directItemA = -1;
            Awpn = selectSword();
            apos = -1;
            bpos = selectWpn_new(SEL_VERIFY_RIGHT, usesaved ? game->bwpn : 0xFF, -1);
        }
        else
        {
            apos = selectWpn_new(SEL_VERIFY_RIGHT, usesaved ? game->awpn : 0xFF);
            bpos = selectWpn_new(SEL_VERIFY_RIGHT, usesaved ? game->bwpn : 0xFF, apos);

            if(bpos==0xFF)
            {
                bpos=apos;
                apos=-1;
            }

            Awpn = Bweapon(apos);
            directItemA = directItem;
        }

        game->awpn = apos;
        game->bwpn = bpos;
        Bwpn = Bweapon(bpos);
        q30_load_extra_buttons();
        directItemB = directItem;
    }

    void q30_btnsel_trace(const char *where);   // link.cpp (ZC_Q30_BTNSEL)
    q30_btnsel_trace("init_game");

    if(usesaved && !q30_paged)  // (q30_init_paged_buttons restores what an older save kept)
    {
        void q30_restore_buttons();     // 2.55/3.0: items set on a later subscreen page
        q30_restore_buttons();
    }
    update_subscr_items();
    
    reset_subscr_items();
    
    Link.setDontDraw(false);
    show_subscreen_dmap_dots=true;
    show_subscreen_items=true;
    show_subscreen_numbers=true;
    show_subscreen_life=true;
    
    Playing=true;
    
    map_bkgsfx(true);

    // 2.55/3.0 quests without qr_OLD_INIT_SCRIPT_TIMING (upstream init_game): the Init or
    // onSaveLoad script and the hero's init script run before the screen opens, then onLaunch,
    // the generic scripts' INIT, and (unless qr_FFCPRELOAD_BUGGED_LOAD) the preload FFC scripts,
    // so a preload FFC is already where its script put it as the screen opens (Mystical Harps'
    // first dungeon showed the key its KeyFFC hides through the opening). 2.53 quests, and newer
    // ones with that rule, keep 2.53's order below.
    // (a new game's Init and hero init scripts ran above, before the life and the buttons)
    const bool q30_early_preload = q30_early_init && !q30_compat_rule(348);

    if(q30_early_init)
    {
        if(!firstplay)
        {
            q30_init_arrays(true);
            ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_CONTINUE);
            q30_init_arrays(false);
        }

        initZScriptGlobalRAM();
    }

    // 2.55/3.0 quests under qr_OLD_INIT_SCRIPT_TIMING (upstream turns it on for quests older
    // than 2.55): upstream's init_game runs the hero's init script (new game) before onLaunch,
    // then starts the generic scripts (their INIT run) and the preload FFC scripts (unless
    // qr_FFCPRELOAD_BUGGED_LOAD) before the screen opens, as with the newer timing. Only the
    // Init script and the clearing of Screen->D wait until after the opening, so what a generic
    // script writes to Screen->D as the game starts is gone by the first frame (Tranquil
    // Expression's act cards depend on it). 2.53 quests and newer ones with the newer timing
    // keep the order of their own branches.
    const bool q30_generic_first = q30_active() && q30_quest_rule(676);

    if(q30_generic_first && firstplay)
        q30_run_hero_script(1); // the hero's init script

    // 2.55/3.0: the onLaunch global script runs here, after Init or onSaveLoad, for a new
    // game or a loaded one (upstream's runOnLaunchEngine). Nothing for 2.53 quests.
    q30_run_onlaunch();

    if(q30_generic_first)
    {
        q30_bunny_reset();      // 2.55/3.0: Link starts as himself (upstream HeroClass::init)
        q30_game_init(firstplay);

        if(!q30_compat_rule(348))
            ffscript_engine(true);
    }

    if(q30_early_init)
    {
        q30_bunny_reset();      // 2.55/3.0: Link starts as himself (upstream HeroClass::init)
        q30_game_init(firstplay);

        if(q30_early_preload)
            ffscript_engine(true);

        // (a message a preload script started here is already up as the game's first frame
        // begins, and upstream's freeze_message holds the global script back then too:
        // Mystical Harps' dungeons, StringDungeon)
        q30_global_first_frame = q30_scripts_active() && !msg_active;
    }

    // Newer quests' scripts get a frame before the opening (q30_warp_script_check), but not those
    // with the old Init timing: their global script is set up only after it, below. When that
    // frame ran the global script, the game's first frame is no longer its first (upstream's
    // global script waits out an opening string from then on).
    // 2.55/3.0 quests with the old Init timing: upstream sets the active global script up here,
    // before the opening, so its warp check runs it as with the newer timing; Init then runs after
    // the opening with the active script's place kept (q30_run_global_aside, below).
    const int q30_warp_runs = q30_warp_global_runs;
    if(q30_generic_first)
        initZScriptGlobalRAM();
    q30_warp_scripts_held = !q30_early_init && !q30_generic_first;
    if(q30_active() && getenv("ZC_Q30_TRACE"))     // diagnostics only
        al_trace("q30: game start: early init %d, generic first %d, draws in warps (rule 165) %d\n", q30_early_init ? 1 : 0,
                 q30_generic_first ? 1 : 0, q30_quest_rule(165) ? 1 : 0);
    openscreen();
    q30_warp_scripts_held = false;

    if(q30_warp_global_runs != q30_warp_runs)
        q30_global_first_frame = false;

    show_subscreen_numbers=true;
    show_subscreen_life=true;
    dointro();
    const bool q30_ganon = q30_ganon_on_start();

    if(!q30_ganon)
        loadguys();
    
    activated_timed_warp=false;
    newscr_clk = frame;
    
    if(isdungeon() && currdmap>0) // currdmap>0 is weird, but at least one quest (Mario's Insane Rampage) depends on it
    {
        Link.stepforward(get_bit(quest_rules,qr_LTTPWALK) ? 11: 12, false);
    }
    
    if(!Quit)
    {
        if(q30_ganon)
            Link.q30_ganon_intro();
        else
            playLevelMusic();
    }
        
    if(!q30_early_init)
    {
        q30_init_arrays(true);

        if(firstplay)
        {
            memset(game->screen_d, 0, MAXDMAPS * 64 * 8 * sizeof(long));

            if(q30_generic_first)
                q30_run_global_aside(GLOBAL_SCRIPT_INIT);
            else
                ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_INIT);

            if(!q30_quest_rule(677))
                q30_init_arrays(false);

            if(!q30_generic_first)
                q30_run_hero_script(1); // the hero's init script (2.53 quests: none)
        }
        else if(q30_generic_first)
            q30_run_global_aside(GLOBAL_SCRIPT_CONTINUE);
        else
        {
            ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_CONTINUE); //Do this after global arrays have been loaded
        }

        if(!firstplay && !q30_quest_rule(677))
            q30_init_arrays(false);

        if(!q30_generic_first)  // (newer quests: the active script was set up before the opening)
            initZScriptGlobalRAM(); //Call again so we're set up for GLOBAL_SCRIPT_GAME

        if(!q30_generic_first || q30_compat_rule(348))
            ffscript_engine(true);  //Here is a much safer place...

        if(!q30_generic_first)
        {
            q30_bunny_reset();      // 2.55/3.0: Link starts as himself (upstream HeroClass::init)
            q30_game_init(firstplay);
        }

        // (as above: a global script the opening already ran is past its first frame)
        q30_global_first_frame = q30_scripts_active() && !(q30_generic_first && q30_warp_global_runs != q30_warp_runs);
    }
    else if(!q30_early_preload)
        ffscript_engine(true);  // newer quests with qr_FFCPRELOAD_BUGGED_LOAD: 2.53's place

    // ZC_TEST_ITEMS=id,id,...: test runs only, gives Link those items at the start
    if(const char *test_items = getenv("ZC_TEST_ITEMS"))
    {
        for(const char *p = test_items; *p; )
        {
            const int id = atoi(p);
            if(id > 0 && id < q30_items_end())
            {
                game->set_item(id, true);
                al_trace("test: gave item %d\n", id);
            }
            p = strchr(p, ',');
            if(!p)
                break;
            ++p;
        }
    }

    // ZC_TEST_BOMBS=bombs[,super bombs]: test runs only, upstream's Bombs cheat (a replay's
    // "X n Bombs a b"): Link gets every bomb and super bomb item, then those counts
    if(const char *test_bombs = getenv("ZC_TEST_BOMBS"))
    {
        int nb = 0, ns = -1;

        if(sscanf(test_bombs, "%d,%d", &nb, &ns) >= 1)
        {
            for(int i = 0; i < q30_items_end(); ++i)
                if(itemsbuf[i].family == itype_bomb || itemsbuf[i].family == itype_sbomb)
                    getitem(i, true);

            game->set_bombs((word)nb);

            if(ns != -1)
                game->set_sbombs((word)ns);

            al_trace("test: bombs %d (max %d), super bombs %d (max %d)\n", game->get_bombs(), game->get_maxbombs(),
                     game->get_sbombs(), game->get_maxcounter(6));
        }
    }

    // ZC_TEST_ITEMREG=index,...: test runs only, writes Hero->Item[index] = true and then
    // Game->Item[index] = false through the script registers, and logs what they read at that
    // index and at the quest's last item before and after
    if(const char *test_reg = getenv("ZC_TEST_ITEMREG"))
    {
        extern refInfo *ri;
        void set_register(const long arg, const long value);
        refInfo tmp, *keep = ri;
        const long last = q30_items_end() - 1;
        ri = &tmp;

        for(const char *p = test_reg; *p; )
        {
            const long id = atol(p);
            long r[6];

            ri->d[0] = id * 10000;
            r[0] = get_register(LINKITEMD) / 10000;
            ri->d[0] = last * 10000;
            r[1] = get_register(LINKITEMD) / 10000;
            ri->d[0] = id * 10000;
            set_register(LINKITEMD, 10000);
            r[2] = get_register(LINKITEMD) / 10000;
            r[3] = get_register(GAMEITEMSD) / 10000;
            ri->d[0] = last * 10000;
            r[4] = get_register(LINKITEMD) / 10000;
            ri->d[0] = id * 10000;
            set_register(GAMEITEMSD, 0);
            r[5] = get_register(LINKITEMD) / 10000;
            al_trace("test: item register %ld (last item %ld): read %ld (last %ld); Hero->Item[%ld] = true: reads %ld, Game->Item[] %ld (last %ld); "
                     "Game->Item[%ld] = false: reads %ld\n", id, last, r[0], r[1], id, r[2], r[3], r[4], id, r[5]);

            p = strchr(p, ',');
            if(!p)
                break;
            ++p;
        }

        ri = keep;
    }

    // ZC_TEST_DROP=id: test runs only, puts that item 24 pixels in front of Link as an enemy's
    // timed drop would be (a thing the 2.55/3.0 bug net can catch)
    if(const char *test_drop = getenv("ZC_TEST_DROP"))
    {
        const int id = atoi(test_drop), d = Link.getDir();
        const int dx = d == left ? -24 : d == right ? 24 : 0, dy = d == up ? -24 : d == down ? 24 : 0;
        if(id >= 0 && id < q30_items_end())
        {
            items.add(new item(Link.getX() + dx, Link.getY() + dy, (fix)0, id, ipBIGRANGE + ipTIMER, 0));
            al_trace("test: dropped item %d at %d,%d (Link at %d,%d facing %d)\n", id, int(Link.getX()) + dx, int(Link.getY()) + dy,
                     int(Link.getX()), int(Link.getY()), d);
        }
    }

    // ZC_TEST_DROPSET=set: test runs only, the same with what that drop set gives (select_dropitem,
    // as an enemy's death), and 20 more draws of it logged
    if(const char *test_dropset = getenv("ZC_TEST_DROPSET"))
    {
        const int set = atoi(test_dropset), d = Link.getDir();
        const int dx = d == left ? -24 : d == right ? 24 : 0, dy = d == up ? -24 : d == down ? 24 : 0;
        const int id = select_dropitem(set, int(Link.getX()) + dx, int(Link.getY()) + dy);
        std::string draws;
        char num[16];

        for(int i = 0; i < 20; ++i)
        {
            sprintf(num, " %d", select_dropitem(set, 0, 0));
            draws += num;
        }

        if(id >= 0)
            items.add(new item(Link.getX() + dx, Link.getY() + dy, (fix)0, id, ipBIGRANGE + ipTIMER, 0));
        al_trace("test: drop set %d gave item %d at %d,%d; more draws:%s\n", set, id, int(Link.getX()) + dx, int(Link.getY()) + dy, draws.c_str());
    }

    // ZC_TEST_ENEMY=id: test runs only, puts that enemy (0: the screen's first) 24 pixels in
    // front of Link, already appeared
    if(const char *test_enemy = getenv("ZC_TEST_ENEMY"))
    {
        int id = atoi(test_enemy);
        const int d = Link.getDir();
        const int dx = d == left ? -24 : d == right ? 24 : 0, dy = d == up ? -24 : d == down ? 24 : 0;
        if(id <= 0)
            id = tmpscr->enemy[0];
        if(id > 0 && id < MAXGUYS)
        {
            addenemy(int(Link.getX()) + dx, int(Link.getY()) + dy, id, 0);
            al_trace("test: enemy %d at %d,%d\n", id, int(Link.getX()) + dx, int(Link.getY()) + dy);
        }
    }

    return 0;
}

int cont_game()
{
    q30_game_frame_base=frame;  // (upstream's init_game_vars(true) resets its global frame counter)
    if(q30_active())
        Playing=true;           // (and sets Playing: the continue's fade counts in the play time)
    q30_light_wave_clk=0;
    q30_clear_game_suspend();   // (upstream's FFCore.init(true))
    q30_hero_sprite_reset(true);
    q30_run_continue();
    q30_bunny_reset();      // 2.55/3.0: as upstream's HeroClass::init on a continue

    //  introclk=intropos=msgclk=msgpos=dmapmsgclk=0;
    didpit=false;
    Link.unfreeze();
    Link.reset_hookshot();
    Link.reset_ladder();
    linkedmsgclk=0;
    if(q30_msg_engine())
        q30_msg_init();     // 2.55/3.0: upstream's init_string_vars
    blockmoving=0;
    q30_mblock_clear();
    add_asparkle=0;
    add_bsparkle=0;
    add_df1asparkle=false;
    add_df1bsparkle=false;
    add_nl1asparkle=false;
    add_nl1bsparkle=false;
    add_nl2asparkle=false;
    add_nl2bsparkle=false;
    /*
      if(DMaps[currdmap].cont >= 0x80)
      {
      homescr = currscr = DMaps[0].cont;
      currdmap = warpscr = worldscr=0;
      currmap = DMaps[0].map;
      dlevel = DMaps[0].level;
      }
      */
    currdmap = lastentrance_dmap;
    homescr = currscr = lastentrance;
    currmap = DMaps[currdmap].map;
    dlevel = DMaps[currdmap].level;
    init_dmap();
    
    for(int i=0; i<6; i++)
    {
        visited[i]=-1;
    }
    
    if(dlevel==0)
    {
        game->lvlitems[9]&=~liBOSS;
    }
    
    ALLOFF();
    whistleclk=-1;
    currcset=DMaps[currdmap].color;
    darkroom=naturaldark=false;
    tmpscr[0].zero_memory();
    tmpscr[1].zero_memory();
    
//loadscr(0,currscr,up);
    loadscr(0,currdmap,currscr,-1,false);
    putscr(scrollbuf,0,0,&tmpscr[0]);
    putscrdoors(scrollbuf,0,0,&tmpscr[0]);
    script_drawing_commands.Clear();
    q30_skip_script_draws = false;
    
    //preloaded freeform combos
    ffscript_engine(true);
    
    loadfullpal();
    ringcolor(false);
    loadlvlpal(DMaps[currdmap].color);
    lighting(false,true);
    Link.init();
    q30_hero_sprite_reset(false);
    {
        void q30_continue_buttons();    // link.cpp: 2.55/3.0, a script's forced button item is off after a continue
        q30_continue_buttons();
    }
    
    // ZC_TEST_START (test runs only): a continue on the test's screen puts Link on its return
    // square A, as upstream's test mode does (cont_game, starting_retsqr 0)
    if(const char *test_start = q30_active() ? getenv("ZC_TEST_START") : NULL)
    {
        int dm, sc;
        
        if(sscanf(test_start, "%d,%d", &dm, &sc) == 2 && dm == currdmap && dm >= 0 && dm < MAXDMAPS && sc + DMaps[dm].xoff == currscr)
        {
            Link.setX(tmpscr->warpreturnx[0]);
            Link.setY(tmpscr->warpreturny[0]);
        }
    }
    
    if(zc_test_mode && currdmap == zc_test_dmap && currscr == zc_test_screen)
    {
        Link.setX(tmpscr->warpreturnx[zc_test_square]);
        Link.setY(tmpscr->warpreturny[zc_test_square]);
    }
    
    wavy=quakeclk=0;
    
    //if(get_bit(zinit.misc,idM_CONTPERCENT))
    if(q30_active())
        game->set_life(q30_continue_life());
    else if(game->get_cont_percent())
    {
        if(game->get_maxlife()%HP_PER_HEART==0)
            game->set_life(((game->get_maxlife()*game->get_cont_hearts()/100)/HP_PER_HEART)*HP_PER_HEART);
        else
            game->set_life(game->get_maxlife()*game->get_cont_hearts()/100);
    }
    else
    {
        game->set_life(game->get_cont_hearts()*HP_PER_HEART);
    }
        
    /*
      else
      game->life=3*HP_PER_HEART;
      */
    
    //  for(int i=0; i<128; i++)
    //    key[i]=0;
    
    update_subscreens();
    Playing=true;
    map_bkgsfx(true);
    q30_warp_scripts_held = true;   // the global script restarts only below: no newer-quest scripts in the opening
    openscreen();
    q30_warp_scripts_held = false;
    show_subscreen_numbers=true;
    show_subscreen_life=true;
    dointro();
    const bool q30_ganon = q30_ganon_on_start();

    if(!q30_ganon)
        loadguys();
    
    if(!Quit)
    {
        //play_DmapMusic();
        if(!q30_ganon)
            playLevelMusic();
        
        if(isdungeon())
            Link.stepforward(get_bit(quest_rules,qr_LTTPWALK)?11:12, false);
            
        newscr_clk=frame;
        activated_timed_warp=false;

        if(q30_ganon)
            Link.q30_ganon_intro();
    }
    
    initZScriptGlobalRAM();
    return 0;
}

void restart_level()
{
    Link.q30_finish_autowalk();     // (3.0: it ends the walk of a "Cutscene Effects" combo)
    blackscr(16,true);
    map_bkgsfx(false);
    
    if(dlevel && !q30_quest_rule(270))  // (2.55/3.0, qr_LEVEL_RESTART_CONT_POINT: at the DMap's continue screen)
    {
        currdmap = lastentrance_dmap;
        homescr = currscr = lastentrance;
        init_dmap();
    }
    else
    {
        if((DMaps[currdmap].type&dmfTYPE)==dmOVERW)
        {
            homescr = currscr = DMaps[currdmap].cont;
        }
        else
        {
            homescr = currscr = DMaps[currdmap].cont + DMaps[currdmap].xoff;
        }
    }
    
    currmap = DMaps[currdmap].map;
    dlevel = DMaps[currdmap].level;
    
    for(int i=0; i<6; i++)
        visited[i]=-1;
        
    ALLOFF();
    whistleclk=-1;
    darkroom=naturaldark=false;
    tmpscr[0].zero_memory();
    tmpscr[1].zero_memory();
    
    loadscr(0,currdmap,currscr,-1,false);
    putscr(scrollbuf,0,0,&tmpscr[0]);
    putscrdoors(scrollbuf,0,0,&tmpscr[0]);
    //preloaded freeform combos
    ffscript_engine(true);
    
    loadfullpal();
    ringcolor(false);
    loadlvlpal(DMaps[currdmap].color);
    lighting(false,true);
    Link.init();
    q30_hero_sprite_reset(false);
    currcset=DMaps[currdmap].color;
    openscreen();
    map_bkgsfx(true);
    Link.setEntryPoints(LinkX(),LinkY());
    show_subscreen_numbers=true;
    show_subscreen_life=true;
    const bool q30_ganon = q30_ganon_on_start();

    if(!q30_ganon)
        loadguys();
    
    if(!Quit)
    {
        //play_DmapMusic();
        if(!q30_ganon)
            playLevelMusic();
        
        if(isdungeon())
            Link.stepforward(get_bit(quest_rules,qr_LTTPWALK)?11:12, false);
            
        newscr_clk=frame;
        activated_timed_warp=false;

        if(q30_ganon)
            Link.q30_ganon_intro();
    }
}


void putintro()
{
    if(!q30_compat_rule(561))   // the newer intros are strings (dointro)
    {
        introclk=intropos=72;
        return;
    }

    if(!stricmp("                                                                        ", DMaps[currdmap].intro))
    {
        introclk=intropos=72;
        return;
    }
    
    if((cBbtn())&&(get_bit(quest_rules,qr_ALLOWMSGBYPASS)))
    {
        //finish writing out the string
        for(; intropos<72; ++intropos)
        {
            textprintf_ex(msgdisplaybuf,zfont,((intropos%24)<<3)+32,((intropos/24)<<3)+40,QMisc.colors.msgtext,-1,
                          "%c",DMaps[currdmap].intro[intropos]);
        }
    }
    
    if(intropos>=72)
    {
        if(dmapmsgclk >= 51)
            dmapmsgclk=50;
            
        return;
    }
    
    if(((introclk++)%6<5)&&((!cAbtn())||(!get_bit(quest_rules,qr_ALLOWFASTMSG))))
        return;
        
    dmapmsgclk=51;
    
    if(intropos == 0)
    {
        while(DMaps[currdmap].intro[intropos]==' ')
            ++intropos;
    }
    
    sfx(WAV_MSG);
    
    
    //using the clip value to indicate the bitmap is "dirty"
    //rather than add yet another global variable
    set_clip_state(msgdisplaybuf, 0);
    textprintf_ex(msgdisplaybuf,zfont,((intropos%24)<<3)+32,((intropos/24)<<3)+40,QMisc.colors.msgtext,-1,
                  "%c",DMaps[currdmap].intro[intropos]);
                  
    ++intropos;
    
    if(DMaps[currdmap].intro[intropos]==' ' && DMaps[currdmap].intro[intropos+1]==' ')
        while(DMaps[currdmap].intro[intropos]==' ')
            ++intropos;
}

//static char *dirstr[4] = {"Up","Down","Left","Right"};
//static char *dirstr[32] = {"U","D","L","R"," "," "," "," "," "," "," "," "," "," "," "," "," "," "," "," "," "," "," "," "," "," "," "," "," "," "," "," "};

//use detail_int[x] for global detail info
void show_details()
{
    //textprintf_ex(framebuf,font,-3,-5,WHITE,BLACK,"%-4d",whistleclk);
    textprintf_ex(framebuf,font,0,8,WHITE,BLACK,"dlvl:%-2d dngn:%d", dlevel, isdungeon());
    textprintf_ex(framebuf,font,0,176,WHITE,BLACK,"%ld %s",game->get_time(),time_str_long(game->get_time()));
    
//    textprintf_ex(framebuf,font,200,16,WHITE,BLACK,"%3d",Link.getPushing());
//    for(int i=0; i<Lwpns.Count(); i++)
//      textprintf_ex(framebuf,font,200,(i<<3)+16,WHITE,BLACK,"%3d",items.spr(i)->id);

//    for(int i=0; i<Ewpns.Count(); i++)
//      textprintf_ex(framebuf,font,90,(i<<3)+16,WHITE,BLACK,"%3d %3d %3d %3d %3d",((weapon*)Ewpns.spr(i))->id, ((weapon*)Ewpns.spr(i))->tile, ((weapon*)Ewpns.spr(i))->clk, ((weapon*)Ewpns.spr(i))->aframe, wpnsbuf[((weapon*)Ewpns.spr(i))->id].frames);

//    for(int i=0; i<items.Count(); i++)
//      textprintf_ex(framebuf,font,90,(i<<3)+16,WHITE,BLACK,"%3d %3d %3d",((weapon*)Lwpns.spr(i))->tile, ((weapon*)Lwpns.spr(i))->dir, ((weapon*)Lwpns.spr(i))->flip);

    for(int i=0; i<guys.Count(); i++)
        textprintf_ex(framebuf,font,90,(i<<3)+16,WHITE,BLACK,"%d",(int)((enemy*)guys.spr(i))->id);
        
//      textprintf_ex(framebuf,font,90,16,WHITE,BLACK,"%3d, %3d",int(LinkModifiedX()),int(LinkModifiedY()));
    //textprintf_ex(framebuf,font,90,24,WHITE,BLACK,"%3d, %3d",detail_int[0],detail_int[1]);
//      textprintf_ex(framebuf,font,200,16,WHITE,BLACK,"%3d",Link.getAction());

    /*
      for(int i=0; i<Ewpns.Count(); i++)
      {
      sprite *s=Ewpns.spr(i);
      textprintf_ex(framebuf,font,100,(i<<3)+16,WHITE,BLACK,"%3d>%3d %3d>%3d %3d<%3d %3d<%3d ",
      int(Link.getX()+0+16), int(s->x+s->hxofs),  int(Link.getY()+0+16), int(s->y+s->hyofs),
      int(Link.getX()+0), int(s->x+s->hxofs+s->hxsz), int(Link.getY()+0), int(s->y+s->hyofs+s->hysz));
      }
      */
//        textprintf_ex(framebuf,font,200,16,WHITE,BLACK,"gi=%3d",guycarryingitem);
}

void show_ffscript_names()
{
    int ypos = 8;
    
    for(int i=0; i< tmpscr->ffc_count(); i++)
    {
        if(tmpscr->ffscript[i])
        {
            textout_shadowed_ex(framebuf,font, ffcmap[tmpscr->ffscript[i]-1].second.c_str(),2,ypos,WHITE,BLACK,-1);
            ypos+=12;
        }
    }
}

void do_magic_casting()
{
    static int tempx, tempy;
    static byte linktilebuf[256];
    int ltile=0;
    int lflip=0;
    bool shieldModify=true;
    
    if(magicitem==-1)
    {
        return;
    }
    
    const int q30_start[3] = { Link.tile, Link.flip, Link.extend };     // (for q30_hero_script_look)

    switch(itemsbuf[magicitem].family)
    {
    case itype_dinsfire:
    {
        if(magiccastclk==0)
        {
            Lwpns.add(new weapon(LinkX(),LinkY(),LinkZ(),wPhantom,pDINSFIREROCKET,0,up, magicitem, Link.getUID()));
            Lwpns.spr(Lwpns.Count()-1)->fakez=Link.fakez;
            weapon *w1 = (weapon*)(Lwpns.spr(Lwpns.Count()-1));
            w1->step=4;
            //          Link.tile=(BSZ)?32:29;
            linktile(&Link.tile, &Link.flip, &Link.extend, ls_landhold2, Link.getDir(), zinit.linkanimationstyle);
            
            if(get_bit(quest_rules,qr_EXPANDEDLTM))
            {
                Link.tile+=item_tile_mod(shieldModify);
            }
            
            casty=Link.getY();
        }
        
        if(magiccastclk==64)
        {
            Lwpns.add(new weapon((fix)LinkX(),(fix)(-32),(fix)LinkZ(),wPhantom,pDINSFIREROCKETRETURN,0,down, magicitem, Link.getUID()));
            Lwpns.spr(Lwpns.Count()-1)->fakez=Link.fakez;
            weapon *w1 = (weapon*)(Lwpns.spr(Lwpns.Count()-1));
            w1->step=4;
            //          Link.tile=29;
            linktile(&Link.tile, &Link.flip, &Link.extend, ls_landhold2, Link.getDir(), zinit.linkanimationstyle);
            
            if(get_bit(quest_rules,qr_EXPANDEDLTM))
            {
                Link.tile+=item_tile_mod(shieldModify);
            }
            
            castnext=false;
        }
        
        if(castnext)
        {
            linktile(&Link.tile, &Link.flip, &Link.extend, ls_cast, Link.getDir(), zinit.linkanimationstyle);
            Link.q30_side_swim_cast_tile();
            
            if(get_bit(quest_rules,qr_EXPANDEDLTM))
            {
                Link.tile+=item_tile_mod(shieldModify);
            }
            
            if(get_bit(quest_rules,qr_MORESOUNDS))
                sfx(itemsbuf[magicitem].usesound,pan(int(Link.getX())));
                
            int flamemax=itemsbuf[magicitem].misc1;
            
            for(int flamecounter=((-1)*(flamemax/2))+1; flamecounter<=((flamemax/2)+1); flamecounter++)
            {
                Lwpns.add(new weapon((fix)LinkX(),(fix)LinkY(),(fix)LinkZ(),wFire,3,itemsbuf[magicitem].power*zc_hero_dmgmult(),
                                     (q30_sideview_gravity(tmpscr)) ? (flamecounter<flamemax ? left : right) : 0, magicitem, Link.getUID()));
                Lwpns.spr(Lwpns.Count()-1)->fakez=Link.fakez;
                weapon *w = (weapon*)(Lwpns.spr(Lwpns.Count()-1));
                w->step=(itemsbuf[magicitem].misc2/100.0);
                w->angular=true;
                w->angle=(flamecounter*PI/(flamemax/2.0));
            }
            
            castnext=false;
            magiccastclk=128;
        }
        
        if((magiccastclk++)>=226)
        {
            magicitem=-1;
            magiccastclk=0;
        }
    }
    break;
    
    case itype_faroreswind:
    {
        if(magiccastclk==0)
        {
            linktile(&ltile, &lflip, ls_stab, down, zinit.linkanimationstyle);
            q30_old_hero_script_graphics(&ltile, &lflip);     // 2.55/3.0
            
            if(get_bit(quest_rules,qr_EXPANDEDLTM))
            {
                ltile+=item_tile_mod(shieldModify);
            }
            
            unpack_tile(newtilebuf, ltile, lflip, true);
            memcpy(linktilebuf, unpackbuf, 256);
            tempx=Link.getX();
            tempy=Link.getY();
            linktile(&Link.tile, &Link.flip, &Link.extend, ls_pound, down, zinit.linkanimationstyle);
            
            if(get_bit(quest_rules,qr_EXPANDEDLTM))
            {
                Link.tile+=item_tile_mod(shieldModify);
            }
        }
        
        if(magiccastclk>=0&&magiccastclk<64)
        {
            Link.setX(tempx+((zc_game_rand()%3)-1));
            Link.setY(tempy+((zc_game_rand()%3)-1));
        }
        
        if(magiccastclk==64)
        {
            Link.setX(tempx);
            Link.setY(tempy);
            linktile(&Link.tile, &Link.flip, &Link.extend, ls_stab, down, zinit.linkanimationstyle);
            
            if(get_bit(quest_rules,qr_EXPANDEDLTM))
            {
                Link.tile+=item_tile_mod(shieldModify);
            }
        }
        
        if(magiccastclk==96)
        {
            if(get_bit(quest_rules,qr_MORESOUNDS))
                sfx(itemsbuf[magicitem].usesound,pan(int(Link.getX())));
                
            Link.setDontDraw(true);
            
            for(int i=0; i<16; ++i)
            {
                for(int j=0; j<16; ++j)
                {
                    if(linktilebuf[i*16+j])
                    {
                        if(itemsbuf[magicitem].misc1==1)  // Twilight
                        {
                            particles.add(new pTwilight(Link.getX()+j, Link.getY()-Link.getZ()+i, 5, 0, 0, (zc_game_rand()%8)+i*4));
                            int k=particles.Count()-1;
                            particle *p = (particle*)(particles.spr(k));
                            p->step=3;
                        }
                        else if(itemsbuf[magicitem].misc1==2)  // Sands of Hours
                        {
                            particles.add(new pTwilight(Link.getX()+j, Link.getY()-Link.getZ()+i, 5, 1, 2, (zc_game_rand()%16)+i*2));
                            int k=particles.Count()-1;
                            particle *p = (particle*)(particles.spr(k));
                            p->step=4;
                            
                            if(zc_game_rand()%10 < 2)
                            {
                                p->color=1;
                                p->cset=0;
                            }
                        }
                        else
                        {
                            particles.add(new pFaroresWindDust(Link.getX()+j, Link.getY()-Link.getZ()+i, 5, 6, linktilebuf[i*16+j], zc_game_rand()%96));
                            
                            int k=particles.Count()-1;
                            particle *p = (particle*)(particles.spr(k));
                            p->angular=true;
                            p->angle=zc_game_rand();
                            p->step=(((double)j)/8);
                            p->yofs=Link.getYOfs();
                        }
                    }
                }
            }
        }
        
        if((magiccastclk++)>=226)
        {
            //attackclk=0;
            int nayrutemp=nayruitem;
            restart_level();
            nayruitem=nayrutemp;
            //xofs=0;
            //action=none;
            magicitem=-1;
            magiccastclk=0;
            Link.setDontDraw(false);
        }
    }
    break;
    
    case itype_nayruslove:
    {
        // See also Link.cpp, LinkClass::checkhit().
        if(magiccastclk==0)
        {
            Lwpns.add(new weapon(LinkX(),LinkY(),(fix)0,wPhantom,pNAYRUSLOVEROCKET1,0,left, magicitem, Link.getUID()));
            weapon *w1 = (weapon*)(Lwpns.spr(Lwpns.Count()-1));
            w1->step=4;
            Lwpns.add(new weapon(LinkX(),LinkY(),(fix)0,wPhantom,pNAYRUSLOVEROCKET2,0,right, magicitem, Link.getUID()));
            w1 = (weapon*)(Lwpns.spr(Lwpns.Count()-1));
            w1->step=4;
            //          Link.tile=(BSZ)?32:29;
            linktile(&Link.tile, &Link.flip, &Link.extend, ls_cast, Link.getDir(), zinit.linkanimationstyle);
            Link.q30_side_swim_cast_tile();
            
            if(get_bit(quest_rules,qr_EXPANDEDLTM))
            {
                Link.tile+=item_tile_mod(shieldModify);
            }
            
            castx=Link.getX();
        }
        
        if(magiccastclk==64)
        {
            for(int i=0; i<Lwpns.Count(); i++)
            {
                weapon* w=static_cast<weapon*>(Lwpns.spr(i));
                if(w->id==wPhantom &&
                  w->type>=pNAYRUSLOVEROCKET1 && w->type<=pNAYRUSLOVEROCKETTRAILRETURN2)
                    Lwpns.del(i);
            }
            
            int d=zc_max(LinkX(),256-LinkX())+32;
            Lwpns.add(new weapon((fix)(LinkX()-d),(fix)LinkY(),(fix)LinkZ(),wPhantom,pNAYRUSLOVEROCKETRETURN1,0,right, magicitem,Link.getUID()));
            Lwpns.spr(Lwpns.Count()-1)->fakez=Link.fakez;
            weapon *w1 = (weapon*)(Lwpns.spr(Lwpns.Count()-1));
            w1->step=4;
            Lwpns.add(new weapon((fix)(LinkX()+d),(fix)LinkY(),(fix)LinkZ(),wPhantom,pNAYRUSLOVEROCKETRETURN2,0,left, magicitem,Link.getUID()));
            Lwpns.spr(Lwpns.Count()-1)->fakez=Link.fakez;
            w1 = (weapon*)(Lwpns.spr(Lwpns.Count()-1));
            w1->step=4;
            //          Link.tile=29;
            linktile(&Link.tile, &Link.flip, &Link.extend, ls_cast, Link.getDir(), zinit.linkanimationstyle);
            Link.q30_side_swim_cast_tile();
            
            if(get_bit(quest_rules,qr_EXPANDEDLTM))
            {
                Link.tile+=item_tile_mod(shieldModify);
            }
            
            castnext=false;
        }
        
        if(castnext)
        {
            //          Link.tile=4;
            linktile(&Link.tile, &Link.flip, &Link.extend, ls_landhold2, Link.getDir(), zinit.linkanimationstyle);
            
            if(get_bit(quest_rules,qr_EXPANDEDLTM))
            {
                Link.tile+=item_tile_mod(shieldModify);
            }
            
            Link.setNayrusLoveShieldClk(itemsbuf[magicitem].misc1);
            
            if(get_bit(quest_rules,qr_MORESOUNDS))
            {
                if(nayruitem != -1)
                {
                    stop_sfx(itemsbuf[nayruitem].usesound+1);
                    stop_sfx(itemsbuf[nayruitem].usesound);
                }
                
                cont_sfx(itemsbuf[magicitem].usesound);
            }
            
            castnext=false;
            magiccastclk=128;
            nayruitem = magicitem;
        }
        
        // Finish the final spell pose
        if((magiccastclk++)>=160)
        {
            for(int i=0; i<Lwpns.Count(); i++)
            {
                weapon* w=static_cast<weapon*>(Lwpns.spr(i));
                if(w->id==wPhantom &&
                  w->type>=pNAYRUSLOVEROCKET1 && w->type<=pNAYRUSLOVEROCKETTRAILRETURN2)
                    Lwpns.del(i);
            }
            
            magicitem=-1;
            magiccastclk=0;
        }
    }
    break;
    
    default:
        magiccastclk=0;
        break;
    }

    q30_hero_script_look(&Link.tile, &Link.flip, &Link.extend, q30_start, Link.tile, 0);      // 2.55/3.0
}

void update_hookshot()
{
    int hs_x, hs_y, hs_z,hs_dx, hs_dy;
    bool check_hs=false;
    int dist_bx, dist_by, hs_w;
    chainlinks.animate();
    //  char tempbuf[80];
    //  char tempbuf2[80];
    
    //find out where the head is and make it
    //easy to reference
    if(Lwpns.idFirst(wHookshot)>-1)
    {
        check_hs=true;
    }
    
    if(check_hs)
    {
        int parentitem = ((weapon*)Lwpns.spr(Lwpns.idFirst(wHookshot)))->parentitem;
        hs_x=Lwpns.spr(Lwpns.idFirst(wHookshot))->x;
        hs_y=Lwpns.spr(Lwpns.idFirst(wHookshot))->y;
        hs_z=Lwpns.spr(Lwpns.idFirst(wHookshot))->z;
        hs_dx=hs_x-hs_startx;
        hs_dy=hs_y-hs_starty;
        
        //extending
        if(((weapon*)Lwpns.spr(Lwpns.idFirst(wHookshot)))->misc==0)
        {
            int maxchainlinks=itemsbuf[parentitem].misc2;
            
            if(chainlinks.Count()<maxchainlinks)           //extending chain
            {
                if(abs(hs_dx)>=hs_xdist+8)
                {
                    hs_xdist=abs(hs_x-hs_startx);
                    chainlinks.add(new weapon((fix)hs_x, (fix)hs_y, (fix)hs_z,wHSChain, 0,0,Link.getDir(), parentitem,Link.getUID()));
                }
                else if(abs(hs_dy)>=hs_ydist+8)
                {
                    hs_ydist=abs(hs_y-hs_starty);
                    chainlinks.add(new weapon((fix)hs_x, (fix)hs_y, (fix)hs_z,wHSChain, 0,0,Link.getDir(), parentitem,Link.getUID()));
                }
            }                                                     //stretching chain
            else
            {
                dist_bx=(abs(hs_dx)-(8*chainlinks.Count()))/(chainlinks.Count()+1);
                dist_by=(abs(hs_dy)-(8*chainlinks.Count()))/(chainlinks.Count()+1);
                hs_w=8;
                
                if(hs_dx<0)
                {
                    dist_bx=0-dist_bx;
                    hs_w=-8;
                }
                
                if(hs_dy<0)
                {
                    dist_by=0-dist_by;
                    hs_w=-8;
                }
                
                for(int counter=0; counter<chainlinks.Count(); counter++)
                {
                    if(Link.getDir()>down)                            //chain is moving horizontally
                    {
                        chainlinks.spr(counter)->x=hs_startx+hs_w+dist_bx+(counter*(hs_w+dist_bx));
                    }
                    else
                    {
                        chainlinks.spr(counter)->y=hs_starty+hs_w+dist_by+(counter*(hs_w+dist_by));
                    }
                }
            }
        }                                                       //retracting
        else if(((weapon*)Lwpns.spr(Lwpns.idFirst(wHookshot)))->misc==1)
        {
            dist_bx=(abs(hs_dx)-(8*chainlinks.Count()))/(chainlinks.Count()+1);
            dist_by=(abs(hs_dy)-(8*chainlinks.Count()))/(chainlinks.Count()+1);
            hs_w=8;
            
            if(hs_dx<0)
            {
                dist_bx=0-dist_bx;
                hs_w=-8;
            }
            
            if(hs_dy<0)
            {
                dist_by=0-dist_by;
                hs_w=-8;
            }
            
            /* With ZScript modification, chains can conceivably move diagonally.*/
            //if (Link.getDir()>down)                               //chain is moving horizontally
            {
                if(abs(hs_dx)-(8*chainlinks.Count())>0)             //chain is stretched
                {
                    for(int counter=0; counter<chainlinks.Count(); counter++)
                    {
                        chainlinks.spr(counter)->x=hs_startx+hs_w+dist_bx+(counter*(hs_w+dist_bx));
                    }
                }
                else
                {
                    if(abs(hs_x-hs_startx)<=hs_xdist-8)
                    {
                        hs_xdist=abs(hs_x-hs_startx);
                        
                        if(pull_link==false)
                        {
                            chainlinks.del(chainlinks.idLast(wHSChain));
                        }
                        else
                        {
                            chainlinks.del(chainlinks.idFirst(wHSChain));
                        }
                    }
                }
            }                                                     //chain is moving vertically
            //else
            {
                if(abs(hs_dy)-(8*chainlinks.Count())>0)             //chain is stretched
                {
                    for(int counter=0; counter<chainlinks.Count(); counter++)
                    {
                        chainlinks.spr(counter)->y=hs_starty+hs_w+dist_by+(counter*(hs_w+dist_by));
                    }
                }
                else
                {
                    if(abs(hs_y-hs_starty)<=hs_ydist-8)
                    {
                        hs_ydist=abs(hs_y-hs_starty);
                        
                        if(pull_link==false)
                        {
                            chainlinks.del(chainlinks.idLast(wHSChain));
                        }
                        else
                        {
                            chainlinks.del(chainlinks.idFirst(wHSChain));
                        }
                    }
                }
            }
        }
    }
}

void do_dcounters()
{
    static bool sfxon = false;
    // 2.55/3.0 quests have 107 counters (gamedata keeps the ones past 32 for them)
    const int counters = quest_header_zelda_version >= 0x255 ? 107 : 32;

    static const char *q30_ctr_trace = getenv("ZC_Q30_CTRTRACE");     // a counter's value, drain, max
    if(q30_ctr_trace)
    {
        // every 30 frames, and on any frame its value, drain or maximum changed
        const int c = atoi(q30_ctr_trace);
        static int last[3] = { -1, -1, -1 };
        const int now[3] = { (int)game->get_counter(c), (int)game->get_dcounter(c), (int)game->get_maxcounter(c) };

        if(frame % 30 == 0 || memcmp(now, last, sizeof(now)))
            al_trace("q30: frame %d counter %d = %d, drain %d, max %d\n", frame, c, now[0], now[1], now[2]);

        memcpy(last, now, sizeof(now));
    }

    for(int i=0; i<counters; i++)
    {
        if(game->get_dcounter(i)==0)
        {
            sfxon = false;
            continue;
        }
        
        if(frame&1)
        {
            sfxon = true;
            
            if(game->get_dcounter(i)>0)
            {
                int drain = (i==4 ? zc_mp_per_block()/4 : 1);

                if(q30_quest_rule(342))     // qr_FASTCOUNTERDRAIN
                    drain *= 4;

                drain = zc_min(game->get_dcounter(i),drain);
                
                if(game->get_counter(i) < game->get_maxcounter(i))
                {
                    game->change_counter(drain, i);
                    game->change_dcounter(-drain, i);
                    
                    if(game->get_dcounter(i) < 0)  // Better safe
                        game->set_dcounter(0, i);
                }
                else
                {
                    game->set_dcounter(0, i);
                    game->set_counter(game->get_maxcounter(i), i);
                }
            }
            else
            {
                if(i!=1)   // Only rupee drain is sounded
                    sfxon = false;
                    
                int drain = (i==4 ? 2*game->get_magicdrainrate() : 1);

                if(q30_quest_rule(342))
                    drain *= 4;
                
                if(game->get_counter(i)>0)
                {
                    game->change_counter(-drain, i);
                    game->change_dcounter(drain, i);
                    
                    if(game->get_dcounter(i) > 0)  // Better safe
                        game->set_dcounter(0, i);
                }
                else
                {
                    game->set_dcounter(0, i);
                    game->set_counter(0, i);
                }
            }
        }
        
        if((sfxon || i==1) && !lensclk && (i<2 || i==4)) // Life, Rupees and Magic
            sfx(WAV_MSG);
    }
}

// Whether Link has an item of the class (current_item), and in a 2.55/3.0 quest one he can pay for:
// without one upstream's ring, wallet, bag or quiver has nothing to give (get_item_data's blank item)
static bool q30_has_current(int family)
{
    return current_item(family) && (!q30_active() || current_item_id(family) > -1);
}

void game_loop()
{
#ifdef ZC_PORT
    if(zc_rng_upstream)
        zc_run_drunk_rng();     // 2.55/3.0: upstream's drunk inputs, rolled first thing each frame
#endif

    //  walkflagx=0; walkflagy=0;
    q30_triglog_frame();        // 2.55/3.0: the trigger log cheat
    
    if(fadeclk>=0)
    {
        if(fadeclk==0 && currscr<128)
            blockpath=false;
            
        --fadeclk;
    }
    
    // Three kinds of freezes: freeze, freezemsg, freezeff
    
    // freezemsg if message is being printed && qr_MSGFREEZE is on,
    // or if a message is being prepared && qr_MSGDISAPPEAR is on.
    bool freezemsg = ((msg_active || (intropos && intropos<72) || (linkedmsgclk && get_bit(quest_rules,qr_MSGDISAPPEAR)))
                      && get_bit(quest_rules,qr_MSGFREEZE));

    // 2.55/3.0: a string with the "doesn't freeze" flag leaves the game running (the intro still freezes it)
    if(freezemsg && q30_msg_nofreeze() && !(intropos && intropos<72))
        freezemsg = false;
                      
    // Messages also freeze FF combos.
    bool freezeff = freezemsg;
    
    bool freeze = false;
    
    for(int i=0; i<tmpscr->ffc_count(); i++)
    {
        if(combobuf[tmpscr->ffdata[i]].type==cSCREENFREEZE) freeze=true;
        
        if(combobuf[tmpscr->ffdata[i]].type==cSCREENFREEZEFF) freezeff=true;
    }
    
    for(int i=0; i<176; i++)
    {
        if(combobuf[tmpscr->data[i]].type == cSCREENFREEZE) freeze=true;
        
        if(combobuf[tmpscr->data[i]].type == cSCREENFREEZEFF) freezeff=true;
        
        if(guygrid[i]>0)
        {
            --guygrid[i];
        }
    }
    
    if(q30_camera_effect_freezes())     // (3.0: a "Cutscene Effects" combo's camera the game waits for)
    {
        freeze = freezeff = true;

        if(q30_camera_effect_tick())
            q30_camera_causes();
    }
    
    if(q30_active())
        q30_armos_tick();

    // Newer quests clear the last frame's script drawing before the START_FRAME generic scripts
    // run, as upstream does, so what those scripts draw this frame is kept. (2.53: unchanged.)
    const bool q30_early_clear = q30_scripts_active();

    q30_gen_frame_end();    // (the end of the last frame: before the clear, as upstream)

    // Under a freezing message (upstream game_loop): with qr_SCRIPTDRAWSFROZENMSG the last
    // frame's drawing is cleared all the same, so the scripts that still run draw anew each
    // frame; without it the drawing stays and nothing new is queued.
    const bool q30_draws_frozen_msg = q30_early_clear && q30_quest_rule(562);

    q30_skip_script_draws = q30_early_clear && !q30_draws_frozen_msg && freezemsg;

    if(q30_early_clear && (!freezemsg || q30_draws_frozen_msg) && !q30_game_suspended(Z30SUS_SCRIPTDRAWCLEAR))
    {
        script_drawing_commands.Clear();
    }

    q30_gen_timing(Z30T_START_FRAME);

    // (each q30_game_suspended here: a 2.55/3.0 script's Game->Suspend[])
    if(!q30_game_suspended(Z30SUS_COMBOANIM))
        animate_combos();

    q30_gen_timing(Z30T_POST_COMBO_ANIM);

    if(!q30_game_suspended(Z30SUS_CONTROLSTATE))
        load_control_state();

    q30_gen_timing(Z30T_POST_POLL_INPUT);

    if(!q30_early_clear && !freezemsg)
    {
        script_drawing_commands.Clear();
    }

    if(!freezeff)
    {
        q30_check_platform();       // (2.55/3.0: the FFC that carries Link)
        update_freeform_combos();
    }
    q30_gen_timing(Z30T_POST_FFCS);

    // Arbitrary Rule 637: neither 'freeze' nor 'freezeff' freeze the global script.
    // Newer quests: the game's first frame runs it even under the screen's opening string, which
    // upstream only starts after the opening wipe (so its scripts set up their counters first).
    if((!freezemsg || q30_global_first_frame) && g_doscript && !q30_game_suspended(Z30SUS_GLOBALGAME))
    {
        ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_GAME);
    }
    q30_global_first_frame = false;
    q30_gen_timing(Z30T_POST_GLOBAL_ACTIVE);

    if(!freezemsg)
    {
        q30_run_hero_active();
        q30_gen_timing(Z30T_POST_PLAYER_ACTIVE);
        q30_run_dmap_active();
        q30_gen_timing(Z30T_POST_DMAPDATA_ACTIVE);
        q30_run_passive_subscreen();
        q30_gen_timing(Z30T_POST_DMAPDATA_PASSIVESUBSCREEN);
        q30_run_combo_scripts(false);
        q30_gen_timing(Z30T_POST_COMBOSCRIPT);
    }

    if(!freeze && !freezemsg)
    {
        if(!q30_game_suspended(Z30SUS_MOVINGBLOCKS))
            mblock2.animate(0);

        q30_gen_timing(Z30T_POST_PUSHBLOCK);
        q30_run_itemsprite_scripts(false);
        q30_gen_timing(Z30T_POST_ITEMSPRITE_SCRIPT);

        if(!q30_game_suspended(Z30SUS_ITEMS))
            items.animate();

        if(!q30_game_suspended(Z30SUS_CONVEYORSITEMS))
            items.check_conveyor();

        q30_gen_timing(Z30T_POST_ITEMSPRITE_ANIMATE);
        {
            void q31_enemy_trace_pre();     // guys.cpp: diagnostics (ZC_ENEMY_TRACE)
            q31_enemy_trace_pre();
        }

        if(!q30_game_suspended(Z30SUS_GUYS))
            guys.animate();

        {
            void q31_enemy_trace_frame();   // guys.cpp: diagnostics (ZC_ENEMY_TRACE)
            q31_enemy_trace_frame();
        }
        q30_gen_timing(Z30T_POST_NPC_ANIMATE);

        if(!q30_game_suspended(Z30SUS_ROAMINGITEM))
            roaming_item();

        if(!q30_game_suspended(Z30SUS_DRAGGINGITEM))
            dragging_item();

        if(!q30_game_suspended(Z30SUS_EWEAPONS))
            Ewpns.animate();

        if(q30_active() && !q30_game_suspended(Z30SUS_EWEAPONS))
            q30_move_mirrored_ewpns();

        q30_gen_timing(Z30T_POST_EWPN_ANIMATE);
        q30_run_eweapon_scripts(false);
        q30_gen_timing(Z30T_POST_EWPN_SCRIPT);

        if(!q30_game_suspended(Z30SUS_ONEFRAMECONDS))
            q30_npc_hit_clear();

        checklink = true;
        
        // 2.55/3.0: Game->Suspend[susptHERO] holds Link and the camera that follows him back
        const bool q30_hero_held = q30_game_suspended(Z30SUS_HERO);
        for(int i = 0; i < (q30_hero_held ? 0 : gofast ? 8 : 1); i++)
        {
            if(Link.animate(0))
            {
                if(!Quit)
                {
                    Quit = qGAMEOVER;
                    q30_savemenu_game_over();   // 2.55/3.0: the quest's game over save menu, if it has one
                }
                
                return;
            }

            q30_solid_hero_moved();
            checklink=false;

            if(q30_reset_game_frame)
                break;
        }

        if(!q30_hero_held && Link.getAction() != inwind)    // (upstream: the camera waits while the wind has him)
        {
            if(!q30_camera_effect_on())
                q30_region_tick_camera();   // 2.55/3.0: a scrolling region's camera follows Link (nothing for 2.53)
            else if(!q30_camera_effect_freezes() && q30_camera_effect_tick())   // (3.0: or goes where a combo sends it)
                q30_camera_causes();
        }

        if(q30_reset_game_frame)    // (2.55/3.0: a scroll ended; the caller starts the next frame at once)
            return;

        q30_gen_timing(Z30T_POST_PLAYER_ANIMATE);
	Link.cleanupByrna();

        if(!q30_game_suspended(Z30SUS_MAGICCAST))
            do_magic_casting();

        q30_gen_timing(Z30T_POST_CASTING);

        if(!q30_game_suspended(Z30SUS_LWEAPONS))
            Lwpns.animate();

        q30_run_lweapon_scripts(false);
        q30_gen_timing(Z30T_POST_LWPN_ANIMATE);

        if(!q30_game_suspended(Z30SUS_DECORATIONS))
            decorations.animate();

        if(!q30_game_suspended(Z30SUS_PARTICLES))
            particles.animate();

        if(!q30_game_suspended(Z30SUS_HOOKSHOT))
            update_hookshot();
        
        if(conveyclk<=0)
        {
            conveyclk=3;
        }
        
        --conveyclk;

        if(!q30_game_suspended(Z30SUS_COLLISIONS))
            check_collisions();

        if(!q30_game_suspended(Z30SUS_LAKES))
            dryuplake();

        if(!q30_game_suspended(Z30SUS_PALCYCLE))
            cycle_palette();

        q30_gen_timing(Z30T_POST_COLLISIONS_PALETTECYCLE);
    }
    else if(freezemsg)
    {
        for(int i=0; i<guys.Count(); i++)
            if(((enemy*)guys.spr(i))->ignore_msg_freeze() && !q30_game_suspended(Z30SUS_GUYS))
                guys.spr(i)->animate(i);
    }

    q30_gen_timing(Z30T_WAITDRAW);
    if(global_wait && !q30_game_suspended(Z30SUS_GLOBALGAME))
    {
        ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_GAME);
        global_wait=false;
    }
    q30_gen_timing(Z30T_POST_GLOBAL_WAITDRAW);
    q30_run_waitdraw_scripts();

    q30_gen_timing(Z30T_PRE_DRAW);  // newer quests: upstream runs it as draw_screen starts

    if(!q30_game_suspended(Z30SUS_SCREENDRAW))
        draw_screen(tmpscr);

    q30_gen_timing(Z30T_POST_DRAW);
    
    if(q30_msg_engine())
        q30_msg_draw_icons();   // 2.55/3.0: the string's "more" and scroll icons (msgstr::draw_icons)
    else if(linkedmsgclk==1)
    {
        int more_x, more_y, more_sprite;

        // A 3.0 string places its own "more" icon (upstream's draw_icon); none when its sprite
        // is -1 or has no tile. It's drawn as the more weapon with that sprite's graphics.
        if(q30_msg_more_icon(msgstr, &more_x, &more_y, &more_sprite))
        {
            if(more_sprite >= 0 && more_sprite < Q30_SPRITES && wpnsbuf[more_sprite].tile!=0)
            {
                const wpndata keep = wpnsbuf[iwMore];
                wpnsbuf[iwMore] = wpnsbuf[more_sprite];
                putweapon(framebuf, more_x, more_y + playing_field_offset, wPhantom, 4, up, lens_hint_weapon[wPhantom][0], lens_hint_weapon[wPhantom][1],-1);
                wpnsbuf[iwMore] = keep;
            }
        }
        else if(wpnsbuf[iwMore].tile!=0)
        {
            putweapon(framebuf,zinit.msg_more_x, message_more_y(), wPhantom, 4, up, lens_hint_weapon[wPhantom][0], lens_hint_weapon[wPhantom][1],-1);
        }
    }

    if(!freeze)
    {
        putintro();
    }
    
    if(dmapmsgclk>0)
    {
        Link.Freeze();
        
        if(dmapmsgclk<=50)
        {
            --dmapmsgclk;
        }
    }
    
    if(dmapmsgclk==1)
    {
        Link.finishedmsg();
        dmapmsgclk=0;
        introclk=72;
        clear_bitmap(msgdisplaybuf);
        set_clip_state(msgdisplaybuf, 1);

        if(q30_msg_engine())
            q30_msg_clear_display();    // 2.55/3.0: the string's own display buffers (upstream clear_display_bmps)
        //    clear_bitmap(pricesdisplaybuf);
    }
    
    if(!freeze)
    {
        if(introclk==0 || (introclk>=72 && dmapmsgclk==0))
        {
            if(q30_msg_engine())
            {
                // 2.55/3.0: upstream's msgstr::run, which also puts the string on msgdisplaybuf;
                // updatescr draws it again on top while it's active, as upstream
                q30_msg_run();
                msgpos = msg_active ? 1 : 0;
                
                if(q30_reset_game_frame)    // (a string's warp: upstream continues its game loop)
                    return;
            }
            else
            {
                putmsg();

                if(msgstr)
                {
                    set_clip_state(msgdisplaybuf, 0);
                    blit(msgbmpbuf, msgdisplaybuf, 0, 0, msg_xpos, msg_ypos, msg_w+16, msg_h+16);
                }
            }
        }
        
        do_dcounters();
        
        if(!freezemsg && q30_has_current(itype_heartring))
        {
            int itemid = current_item_id(itype_heartring);
            int fskip = itemsbuf[itemid].misc2;
            
            if(fskip == 0 || frame % fskip == 0)
                game->set_life(zc_min(game->get_life() + itemsbuf[itemid].misc1, game->get_maxlife()));
        }
        
        if(!freezemsg && q30_has_current(itype_magicring))
        {
            int itemid = current_item_id(itype_magicring);
            int fskip = itemsbuf[itemid].misc2;
            
            if(fskip == 0 || frame % fskip == 0)
            {
                game->set_magic(zc_min(game->get_magic() + itemsbuf[itemid].misc1, game->get_maxmagic()));
            }
        }
        
        if(!freezemsg && q30_has_current(itype_wallet))
        {
            int itemid = current_item_id(itype_wallet);
            int fskip = itemsbuf[itemid].misc2;
            
            if(fskip == 0 || frame % fskip == 0)
            {
                game->set_rupies(zc_min(game->get_rupies() + itemsbuf[itemid].misc1, game->get_maxcounter(1)));
            }
        }
        
        if(!freezemsg && q30_has_current(itype_bombbag))
        {
            int itemid = current_item_id(itype_bombbag);
            
            if(itemsbuf[itemid].misc1)
            {
                int fskip = itemsbuf[itemid].misc2;
                
                if(fskip == 0 || frame % fskip == 0)
                {
                    game->set_bombs(zc_min(game->get_bombs() + itemsbuf[itemid].misc1, game->get_maxbombs()));
                }
                
                if(itemsbuf[itemid].flags & ITEM_FLAG1)
                {
                    int ratio = zinit.bomb_ratio;
                    
                    fskip = itemsbuf[itemid].misc2 * ratio;
                    
                    if(fskip == 0 || frame % fskip == 0)
                    {
                        game->set_sbombs(zc_min(game->get_sbombs() + zc_max(itemsbuf[itemid].misc1 / ratio, 1), game->get_maxbombs() / ratio));
                    }
                }
            }
        }
        
        if(!freezemsg && q30_has_current(itype_quiver) && game->get_arrows() != game->get_maxarrows())
        {
            int itemid = current_item_id(itype_quiver);
            int fskip = itemsbuf[itemid].misc2;
            
            if(fskip == 0 || frame % fskip == 0)
            {
                game->set_arrows(zc_min(game->get_arrows() + itemsbuf[itemid].misc1, game->get_maxarrows()));
            }
        }
        
        if(lensclk && !q30_game_suspended(Z30SUS_LENS))
        {
            draw_lens_over();
            --lensclk;
        }
        
        // 2.55/3.0: 0 in extended height mode (upstream: playing_field_offset = 232 - viewport.h)
        q30_apply_field_offset();

        // Earthquake!
        if(quakeclk>0 && !q30_game_suspended(Z30SUS_QUAKE))
        {
            if(q30_active())    // 2.55/3.0: upstream's trig and global frame counter (frame - q30_game_frame_base)
                playing_field_offset=original_playing_field_offset+((int)(q30_sin((double)(--quakeclk*2-(frame-q30_game_frame_base)))*4));
            else
                playing_field_offset=original_playing_field_offset+((int)(sin((double)(--quakeclk*2-frame))*4));
        }
        else
        {
            playing_field_offset=original_playing_field_offset;
        }
        
        // Other effects in zc_sys.cpp
    }

    //  putpixel(framebuf, walkflagx, walkflagy+playing_field_offset, vc(int(rand()%16)));

    // (a scroll begun after Link's turn, by a later script, gets no new frame: upstream clears the
    // flag when its next frame starts)
    q30_reset_game_frame = false;
}

int get_currdmap()
{
    return currdmap;
}

int get_dlevel()
{
    return dlevel;
}

int get_currscr()
{
    return currscr;
}

int get_homescr()
{
    return homescr;
}

int get_bmaps(int si)
{
    return game->bmaps[si];
}

bool no_subscreen()
{
    return (tmpscr->flags3&fNOSUBSCR)!=0;
}

/**************************/
/********** Main **********/
/**************************/

void PopulateInitDialog();

bool is_zquest()
{
    return false;
}

bool screenIsScrolling()
{
    return screenscrolling;
}

int isFullScreen()
{
#ifdef ZC_PORT
    // zplayer: the window's own state; Video Settings, Alt+Enter and
    // onFullscreen() switch it without a new graphics mode.
    return zplayer_window_is_fullscreen();
#else
    return !is_windowed_mode();
#endif
}

class TB_Handler //Dear Santa: please kill Easter bunny. I've been a good boy.
{
public:

    TB_Handler() {}
    ~TB_Handler() {}
    
    bool CanEnable() const
    {
        if(is_windowed_mode() && can_triplebuffer_in_windowed_mode == FALSE)
        {
            triplebuffer_not_available = true;
            return false;
        }
        
        return (disable_triplebuffer == FALSE);
    }
    bool GFX_can_triple_buffer() const
    {
        if(!CanEnable())
        {
            triplebuffer_not_available = true;
            return false;
        }
        
        triplebuffer_not_available = false;
        
        if(!(gfx_capabilities & GFX_CAN_TRIPLE_BUFFER)) enable_triple_buffer();
        
        if(!(gfx_capabilities & GFX_CAN_TRIPLE_BUFFER)) triplebuffer_not_available = true;
        
        return !triplebuffer_not_available;
    }
    void Destroy() const
    {
        if(disable_triplebuffer != FALSE || triplebuffer_not_available) return;
        
        for(int i=0; i<3; i++)
            if(tb_page[i])
                destroy_bitmap(tb_page[i]);
    }
    void Create() const
    {
        if(!CanEnable())
        {
            triplebuffer_not_available = true;
            return;
        }
        
        for(int i=0; i<3; ++i)
        {
            tb_page[i]=create_video_bitmap(SCREEN_W, SCREEN_H);
            
            if(!tb_page[i])
            {
                triplebuffer_not_available = true;
                break;
            }
        }
        
        Clear();
    }
    void Clear() const
    {
        for(int i=0; i<3; i++)
            clear_bitmap(tb_page[i]);
    }
}
static Triplebuffer;

bool setGraphicsMode(bool windowed)
{
    int type=windowed ? GFX_AUTODETECT_WINDOWED : GFX_AUTODETECT_FULLSCREEN;

    if(set_gfx_mode(type, resx, resy, 0, 0)!=0)
        return false;

    zc_place_window_on_display(get_config_int("zeldadx","window_display",0));
    return true;
}

int onFullscreen()
{
#ifdef ZC_PORT
    // zplayer: the window switches between windowed and the fullscreen kind
    // chosen in Video Settings (borderless or exclusive), as Alt+Enter does.
    // The game's screen bitmap, palette and graphics mode stay as they are
    // (the presenter scales the same 640x480 picture), so no set_gfx_mode().
    zplayer_toggle_fullscreen();
    fullscreen = isFullScreen();
    set_display_switch_mode(fullscreen?SWITCH_BACKAMNESIA:SWITCH_BACKGROUND);
    return D_O_K;
#else
    PALETTE oldpal;
    get_palette(oldpal);
    
    show_mouse(NULL);
    bool windowed=is_windowed_mode()!=0;
    
    // these will become ultra corrupted no matter what.
    Triplebuffer.Destroy();
    
    bool success=setGraphicsMode(!windowed);
    if(success)
        fullscreen=!fullscreen;
    else
    {
        // Try to restore the previous mode, then...
        success=setGraphicsMode(windowed);
        if(!success)
        {
            Z_message("Failed to set video mode.\n");
            Z_message(allegro_error);
            exit(1);
        }
    }
    
    /* ZC will crash going from fullscreen to windowed mode if triple buffer is left unchecked. -Gleeok  */
    if(Triplebuffer.GFX_can_triple_buffer())
    {
        Triplebuffer.Create();
        Z_message("Triplebuffer enabled \n");
    }
    else
        Z_message("Triplebuffer disabled \n");
    
    //Everything set?
    Z_message("gfx mode set at -%d %dbpp %d x %d \n", is_windowed_mode(), get_color_depth(), resx, resy);
    
    set_palette(oldpal);
    gui_mouse_focus=0;
    show_mouse(screen);
    set_display_switch_mode(fullscreen?SWITCH_BACKAMNESIA:SWITCH_BACKGROUND);
//	set_display_switch_callback(SWITCH_OUT, switch_out_callback);/
//	set_display_switch_callback(SWITCH_IN,switch_in_callback);

    return D_REDRAW;
#endif
}

// -quest-tour (replay.cpp): warps to a screen by the path the Goto cheat uses, in
// LinkClass::animate(), so it works on a frozen screen too. Does nothing unless the switch is passed.
void replay_tour_tick();

void tour_warp(int dmap, int scr)
{
    cheat_goto_dmap = dmap;
    cheat_goto_screen = scr;
    do_cheat_goto = true;
    Link.animate(0);
}

// So the buttons have something to fire on every screen: the lowest level of each
// weapon family the quest defines, unless Link already has one. Scripted item
// pick-ups (collect scripts) are not run.
void tour_give_items()
{
    static const int families[] = { itype_sword, itype_brang, itype_bow, itype_arrow, itype_candle,
                                    itype_wand, itype_bomb, itype_sbomb, itype_hookshot, itype_hammer };
    for(size_t f = 0; f < sizeof(families) / sizeof(families[0]); ++f)
    {
        if(getHighestLevelOfFamily(game, itemsbuf, families[f]) >= 0)
            continue;

        int best = -1;
        for(int i = 0; i < MAXITEMS; ++i)
            if(itemsbuf[i].family == families[f] && (best < 0 || itemsbuf[i].fam_type < itemsbuf[best].fam_type))
                best = i;

        if(best >= 0)
            getitem(best, true);
    }

    if(game->get_maxarrows() < 30) game->set_maxarrows(30);
    if(game->get_maxbombs() < 8) game->set_maxbombs(8);
    if(game->get_maxmagic() < 32) game->set_maxmagic(32);
    flushItemCache();
    verifyBothWeapons();
}

void q30_capture_last_shown();     // zc_sys.cpp: the picture last shown, for a replay frame

#if defined(ZC_PORT) && defined(_WIN32)
// The lock keeps two copies of the game off one save file. Windows' is a named mutex, one for the
// whole session (Linux's is a socket file in the current folder), so a copy given a save file of
// its own (-savefile) locks that file's name instead: copies with save files of their own, such as
// test runs side by side, no longer stop each other at once with no word. Without -savefile it is
// zc.lck, as the Allegro zelda.exe's, which shares zc.sav with zplayer in the same folder.
static const char *zc_instance_lock_name(int argc, char *argv[])
{
    static char name[32];
    int arg = used_switch(argc, argv, "-savefile");

    if(!arg)
        arg = used_switch(argc, argv, "-only");     // (a packaged quest and the player itself run side by side)

    char full[4096];

    if(!arg || argc <= arg + 1 || !_fullpath(full, argv[arg + 1], sizeof(full)))
        return "zc.lck";

    dword h = 2166136261u;      // FNV-1a of the full path, case and slashes as Windows takes them

    for(const char *c = full; *c; ++c)
        h = (h ^ (byte)(*c == '/' ? '\\' : tolower((byte)*c))) * 16777619u;

    sprintf(name, "zc.lck.%08x", (unsigned)h);
    return name;
}
#else
static const char *zc_instance_lock_name(int, char *[]) { return "zc.lck"; }
#endif

int main(int argc, char* argv[])
{
    bool onlyInstance=true;
    
#ifndef ALLEGRO_MACOSX // Should be done on Mac, too, but I haven't gotten that working
    // A sweep (-quest-load-check, -quest-smoke) runs many copies and must never block the real game.
    if(!used_switch(argc, argv, "-quest-load-check") && !used_switch(argc, argv, "-quest-smoke") && !used_switch(argc, argv, "-quest-tour") && !is_only_instance(zc_instance_lock_name(argc, argv)))
    {
        if(used_switch(argc, argv, "-multiple"))
            onlyInstance=false;
        else
            exit(1);
    }
#endif
    
    switch(IS_BETA)
    {
    
    case -1:
        Z_title("Zelda Classic %s Alpha (Build %d)",VerStr(ZELDA_VERSION), VERSION_BUILD);
        break;
        
    case 1:
        Z_title("Zelda Classic %s Beta (Build %d)",VerStr(ZELDA_VERSION), VERSION_BUILD);
        break;
        
    case 0:
        Z_title("Zelda Classic %s (Build %d)",VerStr(ZELDA_VERSION), VERSION_BUILD);
    }
    
    const int test_arg = used_switch(argc, argv, "-test");

    if(test_arg)
    {
        if(test_arg+3 >= argc)
        {
            Z_error("-test missing parameters:\n-test \"quest_file_path\" test_dmap test_screen\n");
            exit(1);
        }

        zc_test_dmap = atoi(argv[test_arg+2]);
        zc_test_screen = atoi(argv[test_arg+3]);
        zc_test_square = test_arg+4 < argc ? atoi(argv[test_arg+4]) : 0;

        if(!exists(argv[test_arg+1]) || zc_test_dmap < 0 || zc_test_dmap >= MAXDMAPS || zc_test_screen < 0 || zc_test_screen >= 0x80)
        {
            Z_error("-test: \"%s\" can't be tested at DMap %d, screen %d.\n", argv[test_arg+1], zc_test_dmap, zc_test_screen);
            exit(1);
        }

        if(zc_test_square < 0 || zc_test_square > 3)
            zc_test_square = 0;

        const int init_arg = used_switch(argc, argv, "-test-init-data");

        if(init_arg && init_arg+1 < argc)
            zc_test_init_file = argv[init_arg+1];

        zc_test_auto_restart = used_switch(argc, argv, "-test-auto-restart") > 0;
        zc_test_mode = true;
    }

    if(const int only_arg = used_switch(argc, argv, "-only"))
    {
        const char *quest = only_arg+1 < argc ? argv[only_arg+1] : "";

        if(stricmp(get_extension(quest), "qst") != 0 || !exists(quest))
        {
            Z_error("-only: \"%s\" isn't a quest file.\n", quest);
            exit(1);
        }

        zc_only_quest = quest;
    }

    if(const int name_arg = used_switch(argc, argv, "-window-title"))
        if(name_arg+1 < argc)
        {
            zc_window_title = argv[name_arg+1];
#ifdef ZC_PORT
            set_window_title(zc_window_title.c_str());
#endif
        }

    if(used_switch(argc, argv, "-standalone") || zc_test_mode)
    {
        standalone_mode=true;
        
        int arg=zc_test_mode ? test_arg : used_switch(argc, argv, "-standalone");
        
        if(arg==argc-1)
        {
            Z_error("-standalone requires a quest file, e.g.\n" \
                    "  -standalone MyQuest.qst\n" \
                    "  -standalone \"Name with spaces.qst\"");
            exit(1);
        }
        
        standalone_quest=argv[arg+1];
        
        if(stricmp(standalone_quest, "1st.qst")==0 ||
          stricmp(standalone_quest, "2nd.qst")==0 ||
          stricmp(standalone_quest, "3rd.qst")==0 ||
          stricmp(standalone_quest, "4th.qst")==0 ||
          stricmp(standalone_quest, "5th.qst")==0 ||
          stricmp(standalone_quest, "6th.qst")==0)
        {
            Z_error("Standalone mode can only be used with custom quests.");
            exit(1);
        }
        
        int len=(int)strlen(standalone_quest);
        
        for(int i=0; i<len; i++)
        {
#ifdef _ALLEGRO_WINDOWS
        
            if(standalone_quest[i]=='/')
            {
                standalone_quest[i]='\\';
            }
            
#else
            
            if(standalone_quest[i]=='\\')
            {
                standalone_quest[i]='/';
            }
            
#endif
        }
    }
    
    //turn on MSVC memory checks
    //this should be interesting...
    
//  InitCrtDebug();

    // Before anything else, let's register our custom trace handler:
    register_trace_handler(zc_trace_handler);
    
    //  Z_title("Zelda Classic %s",VerStr(ZELDA_VERSION));
    
    // allocate quest data buffers
    
#ifdef _WIN32
    
    if(used_switch(argc, argv, "-console") || used_switch(argc, argv, "-con"))
    {
        DebugConsole::Open();
        zconsole = true;
    }
    
#endif
    
    PopulateInitDialog();
    
    memrequested += 4096;
    Z_message("Allocating quest path buffers (%s)...", byte_conversion2(4096,memrequested,-1,-1));
    qstdir = (char*)zc_malloc(2048);
    qstpath = (char*)zc_malloc(2048);
    
    if(!qstdir || !qstpath)
    {
        Z_error("Allocation error");
        quit_game();
    }
    
    qstdir[0] = 0;
    qstpath[0] = 0;
    
#ifdef ALLEGRO_MACOSX
    sprintf(qstdir, "../../../");
    sprintf(qstpath, "../../../");
#endif
    
    Z_message("OK\n");
    
    if(!get_qst_buffers())
    {
        Z_error("Error");
        quit_game();
    }
    
    // initialize Allegro
    
    Z_message("Initializing Allegro... ");
    
    if(allegro_init() != 0)
    {
        Z_error("Failed Init!");
        quit_game();
    }
    
    three_finger_flag=false;
    //atexit(&dumb_exit);
    //dumb_register_stdfiles();
    
    register_bitmap_file_type("GIF",  load_gif, save_gif);
    jpgalleg_init();
    loadpng_init();
    
    // set and load game configurations
    set_config_file("zc.cfg");
    
    if(exists("zc.cfg") != 0)
    {
        load_game_configs();
    }
    else
    {
        load_game_configs();
        save_game_configs();
    }

    if(!zc_only_quest.empty() && getcwd(qstdir, 2040))      // (its settings may be from where the package was before)
    {
        put_backslash(qstdir);
        strcpy(qstpath, qstdir);
    }
    
    
#ifdef _WIN32
    
    //launch debug console if requested.
    if(use_debug_console != FALSE)
    {
        DebugConsole::Open();
        zconsole = true;
    }
    if ( zscript_debugger )
    {
	FFCore.ZScriptConsole(true);
    }
    
#endif
    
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
    
    if(install_joystick(JOY_TYPE_AUTODETECT) < 0)
    {
        Z_error(allegro_error);
        quit_game();
    }
    
    // -record / -replay / -framehash (docs/zplayer-replay.md)
    replay_init(argc, argv);
    
    //set_keyboard_rate(1000,160);
    
    LOCK_VARIABLE(logic_counter);
    LOCK_FUNCTION(update_logic_counter);
    install_int_ex(update_logic_counter, BPS_TO_TIMER(60));
    
#ifdef _SCRIPT_COUNTER
    LOCK_VARIABLE(script_counter);
    LOCK_FUNCTION(update_script_counter);
    install_int_ex(update_script_counter, 1);
#endif
    
    if(!Z_init_timers())
    {
        Z_error("Couldn't Allocate Timers");
        quit_game();
    }
    
    Z_message("OK\n");
    
    // check for the included quest files (a packaged quest comes without them)
    if(!standalone_mode && zc_only_quest.empty())
    {
        Z_message("Checking Files... ");
        
        char path[2048];
        
        append_filename(path, qstdir, "1st.qst", 2048);
        
        if(!exists("1st.qst") && !exists(path))
        {
            Z_error("\"1st.qst\" not found.");
            quit_game();
        }
        
        append_filename(path, qstdir, "2nd.qst", 2048);
        
        if(!exists("2nd.qst") && !exists(path))
        {
            Z_error("\"2nd.qst\" not found.");
            quit_game();
        }
        
        append_filename(path, qstdir, "3rd.qst", 2048);
        
        if(!exists("3rd.qst") && !exists(path))
        {
            Z_error("\"3rd.qst\" not found.");
            quit_game();
        }
        
        append_filename(path, qstdir, "4th.qst", 2048);
        
        if(!exists("4th.qst") && !exists(path))
        {
            Z_error("\"4th.qst\" not found.");
            quit_game();
        }
        
        append_filename(path, qstdir, "5th.qst", 2048);
        
        if(!exists("5th.qst") && !exists(path))
        {
            Z_error("\"5th.qst\" not found.");
            quit_game();
        }
	
	append_filename(path, qstdir, "6th.qst", 2048);
        
        if(!exists("6th.qst") && !exists(path))
        {
            al_trace("\"6th.qst\" not found.");
            //quit_game();
        }
        
        Z_message("OK\n");
    }
    
    // allocate bitmap buffers
    Z_message("Allocating bitmap buffers... ");
    
    //Turns out color depth can be critical. -Gleeok
    if(used_switch(argc,argv,"-0bit")) set_color_depth(desktop_color_depth());
    else if(used_switch(argc,argv,"-15bit")) set_color_depth(15);
    else if(used_switch(argc,argv,"-16bit")) set_color_depth(16);
    else if(used_switch(argc,argv,"-24bit")) set_color_depth(24);
    else if(used_switch(argc,argv,"-32bit")) set_color_depth(32);
    else
    {
        //command-line switches takes priority
        switch(zc_color_depth)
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
            zc_color_depth = 8; //invalid configuration, set to default in config file.
            set_color_depth(8);
            break;
        }
    }
    
    
    framebuf  = create_bitmap_ex(8,256,224);
    temp_buf  = create_bitmap_ex(8,256,224);
    scrollbuf = create_bitmap_ex(8,512,406);
    screen2   = create_bitmap_ex(8,320,240);
    tmp_scr   = create_bitmap_ex(8,320,240);
    tmp_bmp   = create_bitmap_ex(8,32,32);
    fps_undo  = create_bitmap_ex(8,64,16);
    prim_bmp  = create_bitmap_ex(8,512,512);
    msgdisplaybuf = create_bitmap_ex(8,256, 176);
    msgbmpbuf = create_bitmap_ex(8, 512+16, 512+16);
    pricesdisplaybuf = create_bitmap_ex(8,256, 176);
    
    if(!framebuf || !scrollbuf || !tmp_bmp || !fps_undo || !tmp_scr
            || !screen2 || !msgdisplaybuf || !pricesdisplaybuf)
    {
        Z_error("Error");
        quit_game();
    }
    
    clear_bitmap(scrollbuf);
    clear_bitmap(framebuf);
    clear_bitmap(msgdisplaybuf);
    set_clip_state(msgdisplaybuf, 1);
    clear_bitmap(pricesdisplaybuf);
    set_clip_state(pricesdisplaybuf, 1);
    Z_message("OK\n");
    
    
    zcmusic_init(replay_active() ? 0 : -1); // replay: no enhanced music, its timing is wall-clock
    
    //  int mode = VidMode;                                       // from config file
    int tempmode=GFX_AUTODETECT;
    int res_arg = used_switch(argc,argv,"-res");
    
    if(used_switch(argc,argv,"-v0")) Throttlefps=false;
    
    if(used_switch(argc,argv,"-v1")) Throttlefps=true;
    
    if(used_switch(argc,argv,"-show-fps")) ShowFPS=true;
    
    if(used_switch(argc,argv,"-show-time") && !zc_player_opt.showtime) zc_player_opt.showtime=1;
    
    
    resolve_password(zeldapwd);
    debug_enabled = used_switch(argc,argv,"-d") && !strcmp(get_config_string("zeldadx","debug",""),zeldapwd);
    set_debug(debug_enabled);
    
    // (a quest that brings its own logo goes straight to the title that shows it)
    skipicon = standalone_mode || used_switch(argc,argv,"-quickload") || exists("assets/logo.png");

    int load_save=0;
    
    load_save = used_switch(argc,argv,"-load");
    load_save = load_save?(argc>load_save+1)?atoi(argv[load_save+1]):0:0;
    
    if(!(used_switch(argc,argv,"-load")))
        if(used_switch(argc,argv,"-loadlast"))
            load_save = loadlast;
            
    if(!load_save)
        load_save = zc_quickload(argc, argv, loadlast);     // (Settings > More Options)
            
    slot_arg = used_switch(argc,argv,"-slot");
    
    if(argc <= (slot_arg+1))
    {
        slot_arg = 0;
    }
    else
    {
        slot_arg2 = vbound(atoi(argv[slot_arg+1]), 1, MAXSAVES);
    }
    
    if(standalone_mode)
    {
        load_save=1;
        slot_arg=1;
        slot_arg2=1;
    }
    
    int fast_start = debug_enabled || used_switch(argc,argv,"-fast") || (!standalone_mode && (load_save || (slot_arg && (argc>(slot_arg+1)))));
    skip_title = used_switch(argc, argv, "-notitle") > 0 || zc_test_mode || (zc_player_opt.skip_title && !standalone_mode);
    int save_arg = used_switch(argc,argv,"-savefile");
    
    //if ( !strcmp(get_config_string("zeldadx","debug",""),"") )
    //{
	//for ( int q = 0; q < 1024; ++q ) { save_file_name[q] = 0; }
        //strcpy(save_file_name,"zc.sav");
	//SAVE_FILE = (char *)save_file_name;  
	    
    //}
    /*else*/ //if ( strcmp(get_config_string("zeldadx","debug","")) )
    {	    
	for ( int q = 0; q < 1024; ++q ) { save_file_name[q] = 0; }
        strcpy(save_file_name,get_config_string("SAVEFILE","save_filename","zc.sav"));
	SAVE_FILE = (char *)save_file_name;
    }
    // The folder chosen for the saves; a quest that runs on its own, a test or a replay keeps to where it runs.
    const std::string saves_folder = (standalone_mode || replay_active()) ? std::string() : zc_save_folder_ready();
    if(!saves_folder.empty() && saves_folder.size() + strlen(save_file_name) + 2 < sizeof(save_file_name))
    {
        const std::string whole = saves_folder + "/" + get_filename(save_file_name);
        strcpy(save_file_name, whole.c_str());
    }
    //al_trace("Current save file is: %s\n", save_file_name);
    if(save_arg && (argc>(save_arg+1)))
    {
        SAVE_FILE = (char *)zc_malloc(2048);
        sprintf(SAVE_FILE, "%s", argv[save_arg+1]);
        
        int len=(int)strlen(SAVE_FILE);
        
        for(int i=0; i<len; i++)
        {
#ifdef _ALLEGRO_WINDOWS
        
            if(SAVE_FILE[i]=='/')
            {
                SAVE_FILE[i]='\\';
            }
            
#else
            
            if(SAVE_FILE[i]=='\\')
            {
                SAVE_FILE[i]='/';
            }
            
#endif
        }
    }
    
    
    
    // load the data files
    resolve_password(datapwd);
//  setPackfilePassword(datapwd);
    packfile_password(datapwd);
    
    
    Z_message("Loading data files:\n");
    set_color_conversion(COLORCONV_NONE);
    
    sprintf(zeldadat_sig,"Zelda.Dat %s Build %d",VerStr(ZELDADAT_VERSION), ZELDADAT_BUILD);
    sprintf(sfxdat_sig,"SFX.Dat %s Build %d",VerStr(SFXDAT_VERSION), SFXDAT_BUILD);
    sprintf(fontsdat_sig,"Fonts.Dat %s Build %d",VerStr(FONTSDAT_VERSION), FONTSDAT_BUILD);
    
    packfile_password(NULL); // Temporary measure. -L
    Z_message("Zelda.Dat...");
    
    if((data=load_datafile("zelda.dat"))==NULL)
    {
        Z_error("failed");
        quit_game();
    }
    
    if(strncmp((char*)data[0].dat,zeldadat_sig,24))
    {
        Z_error("\nIncompatible version of zelda.dat.\nPlease upgrade to %s Build %d",VerStr(ZELDADAT_VERSION), ZELDADAT_BUILD);
        quit_game();
    }
    
    Z_message("OK\n");
    packfile_password(datapwd); // Temporary measure. -L
    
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
    
//  setPackfilePassword(NULL);
    packfile_password(NULL);
    
    Z_message("SFX.Dat...");
    
    if((sfxdata=load_datafile("sfx.dat"))==NULL)
    {
        Z_error("failed");
        quit_game();
    }
    
    if(strncmp((char*)sfxdata[0].dat,sfxdat_sig,22) || sfxdata[Z35].type != DAT_ID('S', 'A', 'M', 'P'))
    {
        Z_error("\nIncompatible version of sfx.dat.\nPlease upgrade to %s Build %d",VerStr(SFXDAT_VERSION), SFXDAT_BUILD);
        quit_game();
    }
    
    Z_message("OK\n");
    
    mididata = (DATAFILE*)data[ZC_MIDI].dat;
    
    set_uformat(U_ASCII);
    deffont = font;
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
    
    for(int i=0; i<4; i++)
    {
        for(int j=0; j<MAXSUBSCREENITEMS; j++)
        {
            memset(&custom_subscreen[i].objects[j],0,sizeof(subscreen_object));
        }
    }
    
    for(int i=0; i<WAV_COUNT; i++)
    {
        customsfxdata[i].data=NULL;
        sfx_string[i] = new char[37];   // 36 characters and the terminator (readsfx in qst.cpp)
    }
    
    for(int i=0; i<WAV_COUNT>>3; i++)
    {
        customsfxflag[i] = 0;
    }
    
    for(int i=0; i<WPNCNT; i++)
    {
        weapon_string[i] = new char[64];
    }
    
    for(int i=0; i<ITEMCNT; i++)
    {
        item_string[i] = new char[64];
    }
    
    for(int i=0; i<eMAXGUYS; i++)
    {
        guy_string[i] = new char[64];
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
    
    for(int i=0; i<NUMSCRIPTGLOBAL; i++)
    {
        globalscripts[i] = new ffscript[1];
        globalscripts[i][0].command = 0xFFFF;
    }
    
    for(int i=0; i<3; i++)
    {
        linkscripts[i] = new ffscript[1];
        linkscripts[i][0].command = 0xFFFF;
    }
    
    //script drawing bitmap allocation
    zscriptDrawingRenderTarget = new ZScriptDrawingRenderTarget();
    
    
    // initialize sound driver
    
    Z_message("Initializing sound driver... ");
    
    if(used_switch(argc,argv,"-s") || used_switch(argc,argv,"-nosound") || zc_player_opt.nosound ||
       (replay_active() && !used_switch(argc,argv,"-replay-sound")))  // sound stays off in a replay unless asked for
    {
        Z_message("skipped\n");
    }
    else
    {
        if(install_sound(DIGI_AUTODETECT,MIDI_AUTODETECT,NULL))
        {
            //      Z_error(allegro_error);
            Z_message("Sound driver not available.  Sound disabled.\n");
        }
        else
        {
            Z_message("OK\n");
        }
    }
    
    Z_init_sound();
    
    
    // CD player
    
    /*
      if(used_switch(argc,argv,"-cd"))
      {
      printf("Initializing CD player... ");
      if(cd_init())
      Z_error("Error");
      printf("OK\n");
      useCD = true;
      }
      */
    
    //use only page flipping
    if(used_switch(argc,argv,"-doublebuffer"))
    {
        disable_triplebuffer = 1;
        Z_message("used switch: -doublebuffer\n");
    }
    
    //allow video bitmaps in windowed mode
    if(used_switch(argc,argv,"-triplebuffer"))
    {
        can_triplebuffer_in_windowed_mode = 1;
        Z_message("used switch: -triplebuffer\n");
    }
    
    const int wait_ms_on_set_graphics = 20; //formerly 250. -Gleeok
    
    // quick quit
    if(used_switch(argc,argv,"-q"))
    {
        printf("-q switch used, quitting program.\n");
        goto quick_quit;
    }
    
    // set video mode
    
    if(res_arg && (argc>(res_arg+2)))
    {
        resx = atoi(argv[res_arg+1]);
        resy = atoi(argv[res_arg+2]);
        bool old_sbig = (argc>(res_arg+3))? stricmp(argv[res_arg+3],"big")==0 : 0;
        bool old_sbig2 = (argc>(res_arg+3))? stricmp(argv[res_arg+3],"big2")==0 : 0;
        
//    mode = GFX_AUTODETECT;
    }
    
    if(resx>=640 && resy>=480)
    {
        is_large=true;
    }
    
    //request_refresh_rate(60);
    
    if(used_switch(argc,argv,"-fullscreen") ||
            (!used_switch(argc, argv, "-windowed") && get_config_int("zeldadx","fullscreen",1)==1))
    {
        al_trace("Used switch: -fullscreen\n");
        tempmode = GFX_AUTODETECT_FULLSCREEN;
    }
    else if(used_switch(argc,argv,"-windowed") || get_config_int("zeldadx","fullscreen",1)==0)
    {
        al_trace("Used switch: -windowed\n");
        tempmode=GFX_AUTODETECT_WINDOWED;
    }
    
    //set scale
    if(resx < 320) resx = 320;
    
    if(resy < 240) resy = 240;
    
    screen_scale = zc_max(zc_min(resx / 320, resy / 240), 1);
    
    if(!game_vid_mode(tempmode, wait_ms_on_set_graphics))
    {
        //what we need here is not rightousness but madness!!!
        
#define TRY_SET_VID_MODE(scale) \
	Z_message("Unable to set gfx mode at -%d %dbpp %d x %d \n", tempmode, get_color_depth(), resx, resy); \
	screen_scale=scale; \
	resx=320*scale; \
	resy=240*scale
        
        TRY_SET_VID_MODE(2);
        
        if(!game_vid_mode(tempmode, wait_ms_on_set_graphics))
        {
            TRY_SET_VID_MODE(1);
            
            if(!game_vid_mode(tempmode, wait_ms_on_set_graphics))
            {
                if(tempmode != GFX_AUTODETECT_WINDOWED)
                {
                    tempmode=GFX_AUTODETECT_WINDOWED;
                    al_trace("-fullscreen not supported by your video driver! setting -windowed switch\n");
                    TRY_SET_VID_MODE(2);
                    
                    if(!game_vid_mode(tempmode, wait_ms_on_set_graphics))
                    {
                        TRY_SET_VID_MODE(1);
                        
                        if(!game_vid_mode(tempmode, wait_ms_on_set_graphics))
                        {
                            Z_message("Unable to set gfx mode at -%d %dbpp %d x %d \n", tempmode, get_color_depth(), resx, resy);
                            al_trace("Fatal Error...Zelda Classic could not be initialized. Have a nice day :) \n");
                            Z_error(allegro_error);
                            quit_game();
                        }
                        else Z_message("set gfx mode succsessful at -%d %dbpp %d x %d \n", tempmode, get_color_depth(), resx, resy);
                    }
                    else Z_message("set gfx mode succsessful at -%d %dbpp %d x %d \n", tempmode, get_color_depth(), resx, resy);
                }
                else
                {
                    al_trace("Fatal Error: could not create a window for Zelda Classic.\n");
                    Z_error(allegro_error);
                    quit_game();
                }
            }
            else Z_message("set gfx mode succsessful at -%d %dbpp %d x %d \n", tempmode, get_color_depth(), resx, resy);
        }
        else Z_message("set gfx mode succsessful at -%d %dbpp %d x %d \n", tempmode, get_color_depth(), resx, resy);
    }
    else
    {
        Z_message("set gfx mode succsessful at -%d %dbpp %d x %d \n", tempmode, get_color_depth(), resx, resy);
    }
    
    sbig = (screen_scale > 1);
    set_display_switch_mode(is_windowed_mode()?SWITCH_BACKGROUND:SWITCH_BACKAMNESIA);
    zq_screen_w = resx;
    zq_screen_h = resy;
    
    real_screen = screen;
    
    if(Triplebuffer.GFX_can_triple_buffer())
    {
        Triplebuffer.Create();
    }
    
    Z_message("Triplebuffer %savailable\n", triplebuffer_not_available?"not ":"");
    
    set_close_button_callback((void (*)()) hit_close_button);
#ifdef ZC_PORT
    set_window_title(ZPLAYER_WINDOW_TITLE);
#else
    set_window_title("Zelda Classic");
#endif
#if defined(ZC_PORT) && defined(_WIN32)
    {
        // window_display = N in zc.cfg opens the window on that display (0: the system's choice)
        zcport_place_window_on_display(get_config_int("zeldadx","window_display",0));
    }
#endif
    
    fix_dialogs();
    gui_mouse_focus = FALSE;
    position_mouse(resx-16,resy-16);
    
    if(!onlyInstance)
    {
        clear_to_color(screen,BLACK);
        system_pal();
        int ret=jwin_alert3("Multiple Instances",
                            "Another instance of ZC is already running.",
                            "Running multiple instances may cause your",
                            "save file to be deleted. Continue anyway?",
                            "&No","&Yes", 0, 'n', 'y', 0, lfont);
        if(ret!=2)
        {
            if(forceExit)
                exit(0);
                
            allegro_exit();
            return 0;
        }
    }
    
#ifdef ZC_PORT
    // -quest-load-check in.qst report.txt: loads a quest the way the game does, of any
    // version, writes the result and exits. Used to sweep whole quest collections.
    if(int load_check_arg = used_switch(argc,argv,"-quest-load-check"))
    {
        if(argc>load_check_arg+2)
        {
            byte load_check_skip[4] = { 0, 0, 0, 0 };
            int load_check = loadquest(argv[load_check_arg+1],&QHeader,&QMisc,tunes+ZC_MIDI_COUNT,false,true,true,true,load_check_skip);
            if(FILE *load_check_out = fopen(argv[load_check_arg+2],"w"))
            {
                fprintf(load_check_out,"load: %d  version 0x%x build %d\n",load_check,QHeader.zelda_version,QHeader.build);
                fclose(load_check_out);
            }
            exit(load_check == 0 ? 0 : 3);
        }
    }

    // -q255-check in.qst report.txt: tries the 2.55 section readers on a quest and exits
    if(int q255_check_arg = used_switch(argc,argv,"-q255-check"))
    {
        if(argc>q255_check_arg+2)
        {
            extern int q255_check_quest(const char *filename, const char *report);
            exit(q255_check_quest(argv[q255_check_arg+1],argv[q255_check_arg+2]) == 0 ? 0 : 3);
        }
    }

#endif
// load saved games
    Z_message("Loading saved games... ");
    zc_save_folder_tell();
    
    if(load_savedgames() != 0)
    {
        Z_error("Insufficient memory");
        quit_game();
    }
    
    Z_message("OK\n");
    
#ifdef _WIN32
    // Nothing for them to do on other platforms
    set_display_switch_callback(SWITCH_IN,switch_in_callback);
    set_display_switch_callback(SWITCH_OUT,switch_out_callback);
#endif
    
    // AG logo (not before one of ZQuest's tests)
    if(!fast_start && !zc_test_mode && !replay_active() && !zc_session_from_switch())
    {
        set_volume(240,-1);
        aglogo(tmp_scr, scrollbuf, resx, resy);
        master_volume(digi_volume,midi_volume);
    }
    
    // play the game
    fix_menu();
    reset_items(true, &QHeader);
    
    clear_to_color(screen,BLACK);
    Quit = (fast_start||skip_title) ? qQUIT : qRESET;
    
    rgb_map = &rgb_table;
    
    // set up an initial game save slot (for the list_saves function)
    game = new gamedata;
    game->Clear();

    // zplayer (ZC_PORT): no "zc_win_proc_fix" window procedure. The window
    // is SDL's (a Unicode window: calling the procedure that
    // GetWindowLongPtrA returns for it directly, as win32.cpp does, is not
    // valid), SDL already keeps the screen saver off, and focus is handled
    // by the display switch mode. win32data stays invalid, so the
    // win32data.Update() call in the loop below returns at once. The
    // setting itself is kept, so zc.cfg is saved unchanged.
#if defined(_WIN32) && !defined(ZC_PORT)

    if(use_win32_proc != FALSE)
    {
        al_trace("Config file warning: \"zc_win_proc_fix\" enabled switch found. This can cause crashes on some computers.\n");
        
        if(win32data.zcSetCustomCallbackProc(win_get_window()) != 0)
        {
            use_win32_proc = FALSE;
        }
    }
    
#endif
    
    while(Quit!=qEXIT)
    {
        // this is here to continually fix the keyboard repeat
        set_keyboard_rate(250,33);
        toogam = false;
        ignoreSideview=false;
        // outside a game the picture is 224 rows (init_game sets the quest's); a continue
        // (cont_game, no init_game) keeps the game's
        if(Quit!=qCONT)
        {
            zc_set_view_height(224);
            zc_schemes_quest(NULL);
        }
        
        titlescreen(load_save);
        
        load_save=0;

        // 2.55/3.0: every game start, a continue included, restarts each animated combo from its
        // first tile (upstream's setup_combo_animations calls reset_animation); 2.53 keeps the
        // tile it was on
        if(tiles_newer_combo_flags)
        {
            reset_combo_animations();
            reset_combo_animations2();
        }

        setup_combo_animations();
        setup_combo_animations2();
        q30_cutscene_clear();       // (2.55/3.0: a game starts and ends without a cutscene, as upstream)
        
        while(!Quit)
        {
#ifdef _WIN32
        
            if(use_win32_proc != FALSE)
            {
                win32data.Update(0);
            }
            
#endif
            replay_tour_tick();
            game_loop();

            if(q30_reset_game_frame)    // 2.55/3.0: a scroll ended: the next frame now (upstream's continue)
            {
                q30_reset_game_frame = false;
                continue;
            }

            advanceframe(true);
            test_save_reload_tick();
            zc_test_restart_tick();
        }
        
        q30_cutscene_clear();
        tmpscr->flags3=0;
        Playing=Paused=false;
        
        switch(Quit)
        {
        case qCONT:         // 2.55/3.0 (upstream): a continue without the game over screen (an instant
                            // continue on death, Game->Continue(), a save menu) ends the game as these do
            if(!q30_active())
                break;
            
        case qQUIT:
        case qGAMEOVER:
        case qRELOAD:       // (2.55/3.0 Game->Reload(): skipcont is set, so no game over screen)
        {
            playing_field_offset=original_playing_field_offset; // Fixes an issue with Link being drawn wrong when quakeclk>0
            Link.setDontDraw(false);
            show_subscreen_dmap_dots=true;
            show_subscreen_numbers=true;
            show_subscreen_items=true;
            show_subscreen_life=true;
            show_ff_scripts=false;
            introclk=intropos=0;
            
            initZScriptGlobalRAM();
            ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_END);
            
            if(!skipcont&&!get_bit(quest_rules,qr_NOCONTINUE)) game_over(get_bit(quest_rules,qr_NOSAVE));
            
            if(q30_savemenu_take_pending_save())    // 2.55/3.0: a save menu's save as the game ended
                save_game(false);                   // (with the onSave script, as every save)
            
            skipcont = 0;
        }
        break;
        
        case qWON:
        {
            Link.setDontDraw(false);
		//Link.setCharging(0);//don't have the sword out during the ending. 
		//Link.setSwordClk(0);
            show_subscreen_dmap_dots=true;
            show_subscreen_numbers=true;
            show_subscreen_items=true;
            show_subscreen_life=true;
            
            initZScriptGlobalRAM();
            ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_END);
            if(!q30_active())           // the 2.53 ending is drawn for 224 rows; 2.55/3.0 (upstream)
                zc_set_view_height(224);    // keep the game's picture, 232 rows when the bottom 8 show
            ending();
        }
        break;
        
        case qINCQST:   // a 2.55/3.0 script's Game->IncrementQuest() (upstream's)
        {
            Link.setDontDraw(true);     // (upstream: invis_timer -1)
            show_subscreen_dmap_dots=true;
            show_subscreen_numbers=true;
            show_subscreen_items=true;
            show_subscreen_life=true;
            
            initZScriptGlobalRAM();
            ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_END);
            q30_ending_scripted();
            Link.setDontDraw(false);
        }
        break;
        
        }
        
        if(q30_active())    // upstream: after any end of a game, and a script's tint cleared
        {
            skipcont = 0;
            q30_clear_tint();
        }
        
        kill_sfx();
        music_stop();
        clear_to_color(screen,BLACK);

        // 2.55/3.0 (upstream's main loop polls the replay once more after a qQUIT, its snapshot
        // the picture last shown): a game ended by Game->End takes one more replay frame
        if(Quit == qQUIT && replay_active() && q30_active())
        {
            q30_capture_last_shown();
            replay_frame_boundary();
        }
    }
    
    // clean up
    
    music_stop();
    kill_sfx();
    zc_session_leave();     // (the program is left out of a game)
    
quick_quit:
    show_saving(screen);
    save_savedgames();
    save_game_configs();
    Triplebuffer.Destroy();
    set_gfx_mode(GFX_TEXT,80,25,0,0);
    //rest(250); // ???
    //  if(useCD)
    //    cd_exit();
    quit_game();
    Z_message("Armageddon Games web site: http://www.armageddongames.com\n");
    Z_message("Zelda Classic web site: http://www.zeldaclassic.com\n");
    Z_message("Zelda Classic wiki: http://www.shardstorm.com/ZCwiki/\n");
    
    __zc_debug_malloc_free_print_memory_leaks(); //this won't do anything without debug_malloc_logging defined.
    
    if(forceExit) //fix for the allegro at_exit() hang.
        exit(0);
        
    allegro_exit();
    return 0;
}
END_OF_MAIN()


void remove_installed_timers()
{
    al_trace("Removing timers. \n");
    remove_int(update_logic_counter);
    Z_remove_timers();
#ifdef _SCRIPT_COUNTER
    remove_int(update_script_counter);
#endif
    
}


void delete_everything_else() //blarg.
{
    delete_combo_aliases();
    reset_subscr_items();
    delete_selectors();
    Sitems.clear();
    
}

#if defined(__SWITCH__)
// src/port/platform/platform_switch.cpp, when HOME closes the software and the
// game doesn't get back to its loop in time.
extern "C" void zplayer_switch_final_save(void)
{
    save_savedgames();
    save_game_configs();
}
#endif

void quit_game()
{
    q30_debugger_exit();
    script_drawing_commands.Dispose(); //for allegro bitmaps
    
    remove_installed_timers();
    delete_everything_else();
    
    al_trace("Freeing Data: \n");
    
    if(game) delete game;
    
    if(data) unload_datafile(data);
    
    if(fontsdata) unload_datafile(fontsdata);
    
    if(sfxdata) unload_datafile(sfxdata);
    
    //if(mididata) unload_datafile(mididata);
    //  if(mappic)
    //    destroy_bitmap(mappic);
    
    al_trace("Bitmaps... \n");
    destroy_bitmap(framebuf);
    destroy_bitmap(scrollbuf);
    destroy_bitmap(tmp_scr);
    destroy_bitmap(screen2);
    destroy_bitmap(tmp_bmp);
    destroy_bitmap(fps_undo);
    destroy_bitmap(prim_bmp);
    set_clip_state(msgdisplaybuf, 1);
    destroy_bitmap(msgdisplaybuf);
    set_clip_state(pricesdisplaybuf, 1);
    destroy_bitmap(pricesdisplaybuf);
    
    al_trace("Subscreens... \n");
    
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
            }
        }
    }
    
    al_trace("SFX... \n");
    zcmusic_exit();
    
    for(int i=0; i<WAV_COUNT; i++)
    {
        delete [] sfx_string[i];
        
        if(customsfxdata[i].data!=NULL)
        {
//      delete [] customsfxdata[i].data;
            zc_free(customsfxdata[i].data);
        }
    }
    
    al_trace("Misc... \n");
    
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
    
    al_trace("Script buffers... \n");
    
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
    
    for(int i=0; i<NUMSCRIPTGLOBAL; i++)
    {
        if(globalscripts[i]!=NULL) delete [] globalscripts[i];
    }
    
    for(int i=0; i<3; i++)
    {
        if(linkscripts[i]!=NULL) delete [] linkscripts[i];
    }
    
    delete zscriptDrawingRenderTarget;
    
    //for(int i=0; i<map_count*MAPSCRS; i++)
    //{
    //if(TheMaps[i].data != NULL) delete [] TheMaps[i].data;
    //if(TheMaps[i].sflag != NULL) delete [] TheMaps[i].sflag;
    //if(TheMaps[i].cset != NULL) delete [] TheMaps[i].cset;
    //}
    al_trace("Screen Data... \n");
    
    al_trace("Deleting quest buffers... \n");
    del_qst_buffers();
    
    if(qstdir) zc_free(qstdir);
    
    if(qstpath) zc_free(qstpath);
    
    //if(TheMaps != NULL) zc_free(TheMaps);
    //if(ZCMaps != NULL) zc_free(ZCMaps);
    //  dumb_exit();
}


int d_timer_proc(int, DIALOG *, int)
{
    return D_O_K;
}






/////////////////////////////////////////////////
// zc_malloc
/////////////////////////////////////////////////

//Want Logging:
//Set this to 1 to allow zc_malloc/zc_free to track pointers and
//write logging data to allegro.log
#define ZC_DEBUG_MALLOC_WANT_LOGGING_INFO 0


#include "vectorset.h"

#if (defined(NDEBUG) || !defined(_DEBUG)) && (ZC_DEBUG_MALLOC_ENABLED) && (ZC_DEBUG_MALLOC_WANT_LOGGING_INFO) //this is not fun with debug
#define ZC_WANT_DETAILED_MALLOC_LOGGING 1
#endif


#if ZC_WANT_DETAILED_MALLOC_LOGGING
size_t totalBytesAllocated = 0;
typedef vectorset<void*> debug_malloc_pool_type;
debug_malloc_pool_type debug_zc_malloc_allocated_pool;
#endif

void* __zc_debug_malloc(size_t numBytes, const char* file, int line)
{
#if ZC_WANT_DETAILED_MALLOC_LOGGING
    static bool zcDbgMallocInit = false;
    
    if(!zcDbgMallocInit)
    {
        zcDbgMallocInit = true;
        debug_zc_malloc_allocated_pool.reserve(1 << 17);
        //yeah. completely ridiculous... there's no reason zc should ever need this many..
        //BUT it does... go figure
    }
    
    totalBytesAllocated += numBytes;
    
    //char buf[1024];
    //sprintf(buf, "%i : %s, line %i, %u bytes allocated.\n", 0, file, line, numBytes);
    //al_trace("%s", buf);
    
    al_trace("info: %i : %s, line %i, %u bytes, pool size %u, total %u,",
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
    
#if ZC_WANT_DETAILED_MALLOC_LOGGING
    al_trace("at address %x\n", (int)(intptr_t)p);
    
    if(!p)
        al_trace("____________ ERROR: __zc_debug_malloc: returned null. out of memory.\n");
        
    debug_malloc_pool_type::insert_iterator_type it = debug_zc_malloc_allocated_pool.insert(p);
    
    if(!it.second)
        al_trace("____________ ERROR: malloc returned identical address to one in use... No way Jose!\n");
        
#endif
        
    return p;
}


void __zc_debug_free(void* p, const char* file, int line)
{
    ZC_MALLOC_ALWAYS_ASSERT(p != 0);
    
#if ZC_WANT_DETAILED_MALLOC_LOGGING
    al_trace("alloc info: %i : %s line %i, freeing memory at address %x\n", 0, file, line, (int)(intptr_t)p);
    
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
    if(!e)
    {
        //for best results set a breakpoint in here.
        char buf[1024];
        sprintf("ASSERTION FAILED! : %s, %s line %i\n", expression, file, line);
        
        al_trace("%s", buf);
        set_gfx_mode(GFX_TEXT, 0, 0, 0, 0);
        allegro_message("%s", buf);
        //exit(-1); //flashing lights are probably enough.
    }
}


/*** end of zelda.cc ***/

