// qst_local.h: what the files that load a quest share among themselves (qst.cpp and qst_*.cpp). Nothing else
// includes it: qst.h is what the player and ZQuest see.

#ifndef _QST_LOCAL_H_
#define _QST_LOCAL_H_


#ifndef __GTHREAD_HIDE_WIN32API
#define __GTHREAD_HIDE_WIN32API 1
#endif                            //prevent indirectly including windows.h

#include "precompiled.h" //always first

#include <stdio.h>
#include <string.h>
#include <string>
#include <map>
#include <vector>
#include <new>
#include <assert.h>

#include "mem_debug.h"
#include "zc_alleg.h"
#include "zdefs.h"
#include "colors.h"
#include "tiles.h"
#include "zsys.h"
#include "qst.h"
#include "zquest.h"
#include "defdata.h"
#include "subscr.h"
#include "font.h"
#include "zc_custom.h"
#include "sfx.h"
#include "md5.h"
#include "zc_sys.h"

#ifdef _MSC_VER
	#define strncasecmp _strnicmp
#endif

#ifndef _AL_MALLOC
#define _AL_MALLOC(a) _al_malloc(a)
#define _AL_FREE(a) _al_free(a)
#endif

using std::string;
using std::pair;

// Sanity limits for sizes read from the FFSC (scripts) section. They are far
// beyond anything ZQuest can produce, and only stop corrupt or malicious files
// from triggering huge or negative allocations.
#define ZSCRIPT_MAX_COMMANDS     0x1000000L  // commands in one compiled script
#define ZSCRIPT_MAX_SOURCE_SIZE  0x10000000L // bytes of stored ZScript source

// ---- types

//for legacy quests -DD
enum { ssiBOMB, ssiSWORD, ssiSHIELD, ssiCANDLE, ssiLETTER, ssiPOTION, ssiLETTERPOTION, ssiBOW, ssiARROW, ssiBOWANDARROW, ssiBAIT, ssiRING, ssiBRACELET, ssiMAP,
       ssiCOMPASS, ssiBOSSKEY, ssiMAGICKEY, ssiBRANG, ssiWAND, ssiRAFT, ssiLADDER, ssiWHISTLE, ssiBOOK, ssiWALLET, ssiSBOMB, ssiHCPIECE, ssiAMULET, ssiFLIPPERS,
       ssiHOOKSHOT, ssiLENS, ssiHAMMER, ssiBOOTS, ssiDINSFIRE, ssiFARORESWIND, ssiNAYRUSLOVE, ssiQUIVER, ssiBOMBBAG, ssiCBYRNA, ssiROCS, ssiHOVERBOOTS,
       ssiSPINSCROLL, ssiCROSSSCROLL, ssiQUAKESCROLL, ssiWHISPRING, ssiCHARGERING, ssiPERILSCROLL, ssiWEALTHMEDAL, ssiHEARTRING, ssiMAGICRING, ssiSPINSCROLL2,
       ssiQUAKESCROLL2, ssiAGONY, ssiSTOMPBOOTS, ssiWHIMSICALRING, ssiPERILRING, ssiMAX
     };

// ---- variables (in qst.cpp where nothing else is said)
extern int                 link_animation_speed; //lower is faster animation
extern std::vector<mapscr> TheMaps;
extern zcmap               *ZCMaps;
extern MsgStr              *MsgStrings;
extern DoorComboSet        *DoorComboSets;
extern dmap                *DMaps;
extern newcombo            *combobuf;
extern byte                *colordata;
extern itemdata            *itemsbuf;
extern wpndata             *wpnsbuf;
extern comboclass          *combo_class_buf;
extern guydata             *guysbuf;
extern ZCHEATS             zcheats;
extern zinitdata           zinit;
extern char                palnames[MAXLEVELS][17];
extern string zScript;
extern std::map<int, pair<string,string> > ffcmap;
extern std::map<int, pair<string,string> > globalmap;
extern std::map<int, pair<string,string> > itemmap;
extern bool fixffcs;
extern bool fixpolsvoice;
extern combo_alias combo_aliases[MAXCOMBOALIASES];
extern byte deprecated_rules[QUESTRULES_SIZE];
extern char *item_string[ITEMCNT];
extern const char *old_item_string[iLast];
extern char *weapon_string[WPNCNT];
extern const char *old_weapon_string[wLast];
extern ffscript *ffscripts[512];
extern ffscript *itemscripts[256];
extern ffscript *guyscripts[256];
extern ffscript *wpnscripts[256];
extern ffscript *globalscripts[NUMSCRIPTGLOBAL];
extern ffscript *linkscripts[3];
extern ffscript *screenscripts[256];
extern SAMPLE customsfxdata[WAV_COUNT];
extern unsigned char customsfxflag[WAV_COUNT>>3];
extern int sfxdat;
extern DATAFILE *sfxdata;
extern char *guy_string[eMAXGUYS];
extern const char *old_guy_string[OLDMAXGUYS];

// ---- functions (likewise)
bool p_igetw_tile(tile_id *p, PACKFILE *f, bool keepdata);
bool init_tiles(bool validate, zquestheader *Header);
bool init_palnames();
void clear_combos();    // qst_maps.cpp
int readstrings(PACKFILE *f, zquestheader *Header, bool keepdata);    // qst_misc.cpp
int readdoorcombosets(PACKFILE *f, zquestheader *Header, bool keepdata);    // qst_maps.cpp
int readdmaps(PACKFILE *f, zquestheader *Header, word, word, word start_dmap, word max_dmaps, bool keepdata);    // qst_maps.cpp
int readmisccolors(PACKFILE *f, zquestheader *Header, miscQdata *Misc, bool keepdata);    // qst_misc.cpp
int readgameicons(PACKFILE *f, zquestheader *, miscQdata *Misc, bool keepdata);    // qst_misc.cpp
int readmisc(PACKFILE *f, zquestheader *Header, miscQdata *Misc, bool keepdata);    // qst_misc.cpp
int readitems(PACKFILE *f, word version, word build, bool keepdata, bool zgpmode);    // qst_items.cpp
void reset_itemname(int id);    // qst_items.cpp
int readweapons(PACKFILE *f, zquestheader *Header, bool keepdata);    // qst_items.cpp
void init_guys(int guyversion);    // qst_guys.cpp
void reset_weaponname(int i);    // qst_guys.cpp
void init_item_drop_sets();    // qst_items.cpp
void init_favorites();    // qst_maps.cpp
int readlinksprites2(PACKFILE *f, int v_linksprites, int cv_linksprites, bool keepdata);    // qst_misc.cpp
int readlinksprites(PACKFILE *f, zquestheader *Header, bool keepdata);    // qst_misc.cpp
int readsubscreens(PACKFILE *f, zquestheader *Header, bool keepdata);    // qst_subscreens.cpp
int setupsubscreens();    // qst_subscreens.cpp
int readffscript(PACKFILE *f, zquestheader *Header, bool keepdata);    // qst_scripts.cpp
void reset_scripts();    // qst_scripts.cpp
int readsfx(PACKFILE *f, zquestheader *Header, bool keepdata);    // qst_sound.cpp
void setupsfx();    // qst_sound.cpp
int readguys(PACKFILE *f, zquestheader *Header, bool keepdata);    // qst_guys.cpp
int readmaps(PACKFILE *f, zquestheader *Header, bool keepdata);    // qst_maps.cpp
int readcombos(PACKFILE *f, zquestheader *Header, word version, word build, word start_combo, word max_combos, bool keepdata);    // qst_maps.cpp
int readcomboaliases(PACKFILE *f, zquestheader *Header, word version, word build, bool keepdata);    // qst_maps.cpp
int readcolordata(PACKFILE *f, miscQdata *Misc, word version, word build, word start_cset, word max_csets, bool keepdata);    // qst_maps.cpp
int readtiles(PACKFILE *f, tiledata *buf, zquestheader *Header, word version, word build, int start_tile, int max_tiles, bool from_init, bool keepdata);    // qst_maps.cpp
int readtunes(PACKFILE *f, zquestheader *Header, zctune *tunes , bool keepdata);    // qst_sound.cpp
int readcheatcodes(PACKFILE *f, zquestheader *Header, bool keepdata);    // qst_init.cpp
int readinitdata(PACKFILE *f, zquestheader *Header, bool keepdata);    // qst_init.cpp
int readitemdropsets(PACKFILE *f, int version, word build, bool keepdata);    // qst_items.cpp
int readfavorites(PACKFILE *f, int, word, bool keepdata);    // qst_maps.cpp

// ---- small ones

#endif
