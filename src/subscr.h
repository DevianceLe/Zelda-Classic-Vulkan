//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  subscr.cc
//
//  Subscreen code for zelda.cc
//
//--------------------------------------------------------

#ifndef _SUBSCR_H_
#define _SUBSCR_H_

#include "sprite.h"
#include "items.h"
#include <stdio.h>

#define ssflagSHOWGRID  1
#define ssflagSHOWINVIS 2
#define ssflagGRIDLINES 4       // (3.0: the subscreen editor's grid is lines, not dots)


extern bool show_subscreen_dmap_dots;
extern bool show_subscreen_numbers;
extern bool show_subscreen_items;
extern bool show_subscreen_life;

void frame2x2(BITMAP *dest,miscQdata *misc,int x,int y,int tile,int cset,int w,int h,int flip,bool overlay,bool trans);
void drawgrid(BITMAP *dest,int x,int y,int c1,int c2);
void draw_block(BITMAP *dest,int x,int y,int tile,int cset,int w,int h);
void drawdmap(BITMAP *dest, miscQdata *misc, int x, int y, bool showmap, int showlink, int showcompass, int linkcolor, int lccolor, int dccolor);
void lifemeter(BITMAP *dest,int x,int y,int tile,bool bs_style);
void magicmeter(BITMAP *dest,int x,int y);
void buttonitem(BITMAP *dest, int button, int x, int y);
void putxnum(BITMAP *dest,int x,int y,int num,FONT *tempfont,int color,int shadowcolor,int bgcolor,int textstyle,bool usex,int digits,bool infinite,char idigit);
void defaultcounters(BITMAP *dest, int x, int y, FONT *tempfont, int color, int shadowcolor, int bgcolor, bool usex, int textstyle, int digits, char idigit);
void counter(BITMAP *dest, int x, int y, FONT *tempfont, int color, int shadowcolor, int bgcolor, int alignment, int textstyle, int digits, char idigit, bool showzero, int itemtype1, int itemtype2, int itemtype3, int infiniteitem, bool onlyselected);
void minimaptitle(BITMAP *dest, int x, int y, FONT *tempfont, int color, int shadowcolor, int bgcolor, int alignment, int textstyle);
void animate_selectors();
void delete_selectors();

INLINE void putdot(BITMAP *dest,int x,int y,int c)
{
    rectfill(dest,x,y,x+2,y+2,c);
}

// subscreen default types
enum { ssdtOLD, ssdtNEWSUBSCR, ssdtREV2, ssdtBSZELDA, ssdtBSZELDAMODIFIED, ssdtBSZELDAENHANCED, ssdtBSZELDACOMPLETE, ssdtZ3, ssdtMAX };

enum { sstACTIVE, sstPASSIVE, sstMAX };

enum { sssFULLPUSH, sssFULLSLIDEDOWN, sssMAX };

// subscreen object types
enum { ssoNULL, ssoNONE, sso2X2FRAME, ssoTEXT,
       ssoLINE, ssoRECT, ssoBSTIME, ssoTIME, ssoSSTIME, ssoMAGICMETER, ssoLIFEMETER, ssoBUTTONITEM, ssoICON, ssoCOUNTER,
       ssoCOUNTERS, ssoMINIMAPTITLE, ssoMINIMAP, ssoLARGEMAP, ssoCLEAR, ssoCURRENTITEM, ssoITEM, ssoTRIFRAME, ssoTRIFORCE, ssoTILEBLOCK, ssoMINITILE, ssoSELECTOR1, ssoSELECTOR2,
       ssoMAGICGAUGE, ssoLIFEGAUGE, ssoTEXTBOX, ssoCURRENTITEMTILE, ssoSELECTEDITEMTILE, ssoCURRENTITEMTEXT, ssoCURRENTITEMNAME, ssoSELECTEDITEMNAME, ssoCURRENTITEMCLASSTEXT,
       ssoCURRENTITEMCLASSNAME, ssoSELECTEDITEMCLASSNAME, ssoMAX
     };
//ssoCURRENTITEM shows what item of that type you currently have.  if the itemtype is sword, it will show what sword you have
//ssoBUTTONITEM shows what item is currently assigned to the A or B button
//ssoITEMTILE shows a requested item
//ssoCURRENTITEMTILE shows a tile (or animation) if you have the item requested.  if itemtype is set to wooden boomerang and you have a wooden boomerang, it will show the tile you choose
//ssoSELECTEDITEMTILE shows a tile (or animation) if the selection cursor is on the item requested.
//ssoCURRENTITEMTEXT shows the requested text if you have the item requested.  if itemtype is set to wooden boomerang and you have a wooden boomerang, it will show the text you choose, "Curved stick", for instance.
//ssoCURRENTITEMNAME shows the name of an item if you have the item requested.  if itemtype is set to wooden boomerang and you have a wooden boomerang, it will show the name of the item "Wooden Boomerang"
//ssoSELECTEDITEMNAME shows the name of of the item that the selection cursor is on.
//ssoCURRENTITEMCLASSTEXT shows the requested text if you have the item requested.  if itemtype is set to boomerang and you have a wooden boomerang, it will show the text you choose, "Curved stick", for instance.
//ssoCURRENTITEMCLASSNAME shows the name of an item if you have the item requested.  if itemtype is set to boomerang and you have a wooden boomerang, it will show the name of the item "Wooden Boomerang"
//ssoSELECTEDITEMCLASSNAME shows the name of of the item class that the selection cursor is on.

//text styles
enum { sstsNORMAL, sstsSHADOW, sstsSHADOWU, sstsOUTLINE8, sstsOUTLINEPLUS, sstsOUTLINEX, sstsSHADOWED, sstsSHADOWEDU, sstsOUTLINED8, sstsOUTLINEDPLUS, sstsOUTLINEDX, sstsMAX };

//subscreen fonts
enum { ssfZELDA, ssfSS1, ssfSS2, ssfSS3, ssfSS4, ssfZTIME, ssfSMALL, ssfSMALLPROP, ssfZ3SMALL, ssfGBLA, ssfZ3,
       ssfGORON, ssfZORAN, ssfHYLIAN1, ssfHYLIAN2, ssfHYLIAN3, ssfHYLIAN4, ssfPROP, ssfGBORACLE, ssfGBORACLEP,
       ssfDSPHANTOM, ssfDSPHANTOMP, ssfMAX
     };

// The player's 2.55/3.0 subscreens: a font 2.53 has no ssf number for is Q30_SSF_FONTS plus
// upstream's font id (q255_init.cpp sub_font), drawn with that font (ss_font).
enum { Q30_SSF_FONTS = 1000, Q30_FONT_COUNT = 101 };

// subscreen color types
enum { ssctSYSTEM=0xFE, ssctMISC=0xFF };

// special colors
enum { ssctTEXT, ssctCAPTION, ssctOVERWBG, ssctDNGNBG, ssctDNGNFG, ssctCAVEFG, ssctBSDK, ssctBSGOAL, ssctCOMPASSLT, ssctCOMPASSDK, ssctSUBSCRBG, ssctSUBSCRSHADOW,
       ssctTRIFRAMECOLOR, ssctBMAPBG, ssctBMAPFG, ssctLINKDOT, ssctMSGTEXT, ssctMAX
     };

// special csets
enum { sscsTRIFORCECSET, sscsTRIFRAMECSET, sscsOVERWORLDMAPCSET, sscsDUNGEONMAPCSET, sscsBLUEFRAMECSET, sscsHCPIECESCSET, sscsSSVINECSET, sscsMAX };

// special tiles
enum { ssmstSSVINETILE, ssmstMAGICMETER, ssmstMAX };

// counter objects
enum { sscRUPEES, sscBOMBS, sscSBOMBS, sscARROWS,
       sscGENKEYMAGIC, sscGENKEYNOMAGIC, sscLEVKEYMAGIC, sscLEVKEYNOMAGIC,
       sscANYKEYMAGIC, sscANYKEYNOMAGIC, sscSCRIPT1, sscSCRIPT2,
       sscSCRIPT3, sscSCRIPT4, sscSCRIPT5, sscSCRIPT6,
       sscSCRIPT7, sscSCRIPT8, sscSCRIPT9, sscSCRIPT10,
       sscSCRIPT11, sscSCRIPT12, sscSCRIPT13, sscSCRIPT14,
       sscSCRIPT15, sscSCRIPT16, sscSCRIPT17, sscSCRIPT18,
       sscSCRIPT19, sscSCRIPT20, sscSCRIPT21, sscSCRIPT22,
       sscSCRIPT23, sscSCRIPT24, sscSCRIPT25, sscMAX
     };


//subscreen items
/*enum { ssiBOMB, ssiSWORD, ssiSHIELD, ssiCANDLE, ssiLETTER, ssiPOTION, ssiLETTERPOTION, ssiBOW, ssiARROW, ssiBOWANDARROW, ssiBAIT, ssiRING, ssiBRACELET, ssiMAP,
       ssiCOMPASS, ssiBOSSKEY, ssiMAGICKEY, ssiBRANG, ssiWAND, ssiRAFT, ssiLADDER, ssiWHISTLE, ssiBOOK, ssiWALLET, ssiSBOMB, ssiHCPIECE, ssiAMULET, ssiFLIPPERS,
       ssiHOOKSHOT, ssiLENS, ssiHAMMER, ssiBOOTS, ssiDINSFIRE, ssiFARORESWIND, ssiNAYRUSLOVE, ssiQUIVER, ssiBOMBBAG, ssiCBYRNA, ssiROCS, ssiHOVERBOOTS,
       ssiSPINSCROLL, ssiCROSSSCROLL, ssiQUAKESCROLL, ssiWHISPRING, ssiCHARGERING, ssiPERILSCROLL, ssiWEALTHMEDAL, ssiHEARTRING, ssiMAGICRING, ssiSPINSCROLL2,
       ssiQUAKESCROLL2, ssiAGONY, ssiSTOMPBOOTS, ssiWHIMSICALRING, ssiPERILRING, ssiMAX };*/

//subscreen text alignment
enum { sstaLEFT, sstaCENTER, sstaRIGHT };

//when to display an element
#define sspUP 1
#define sspDOWN 2
#define sspSCROLLING 4

struct sso_struct
{
    char *s;
    int i;
};

extern sso_struct bisso[ssoMAX];


struct subscreen_object
{
    byte  type;
    byte  pos;
    word  x;
    word  y;
    word  w;
    word  h;
    byte  colortype1;
    short color1;
    byte  colortype2;
    short color2;
    byte  colortype3;
    short color3;
    int   d1;
    int   d2;
    int   d3; //pos
    int   d4; //up
    int   d5; //down
    int   d6; //left
    int   d7; //right
    int   d8;
    int   d9;
    int   d10;
    byte  frames;
    byte  speed;
    byte  delay;
    word  frame;
    void  *dp1;
};

// A 2.55/3.0 gauge widget (life/magic gauge objects' d10): drawn as upstream's SW_GaugePiece,
// with its grid in frames/speed (columns-1/rows-1), delay/colortype3 (spacing), color3/frame
// (offsets), units per frame in d10's top byte and the animation value in d9's high half.
#define SSO_GAUGE_NEWER      0x10000
#define SSO_GAUGE_NEWLAYOUT  0x20000
// A 2.55/3.0 misc gauge (upstream's SW_MiscGaugePiece, a gauge of any counter, player only):
// a life gauge object with this bit, its counter in w (signed), the units per container in h,
// the infinite item + 1 in d9's low half and the INFITM_REQ (0x400) and BAN (0x800) flags in d10.
#define SSO_GAUGE_MISC       0x40000
// A 2.55/3.0 item cooldown gauge (upstream's SW_ItemCooldownGauge, player only): a life gauge
// object with this bit, its points in w, the points per container in h and its item
// (q30_cooldown_widget) + 1 in d9's low half.
#define SSO_GAUGE_COOLDOWN   0x80000
// A 2.55/3.0 item cooldown text (upstream's SW_ItemCooldownText, player only): a text object with
// this bit in d10, its item (q30_cooldown_widget) + 1 in d9 and the alternate style in d8.
#define SSO_TEXT_COOLDOWN    0x1

// A 2.55/3.0 counter widget with its "full" colours (SUBS format 12+: upstream's c_text2,
// c_shadow2, c_bg2, drawn when every counter it shows is full): this bit in d6, their colour
// types in frames/speed/delay, the text colour in frame, the shadow colour in d6's high half and
// the background colour in d5's (d5's low byte stays the infinite character).
#define SSO_COUNTER_FULLCOLORS 0x4
// A 2.55/3.0 button counter (upstream's SW_BtnCounter, player only): a counter object with this
// bit in d6 shows the counter the item on button d7 (A, B, X, Y) spends for its cost d8 (0 or 1;
// SSO_COUNTER_BTN_KEEP: "no collapse", a second cost doesn't take the place of a missing first).
#define SSO_COUNTER_BTN        0x8
#define SSO_COUNTER_BTN_KEEP   0x10

struct subscreen_group
{
    byte             ss_type;
    char             name[64];
    subscreen_object objects[MAXSUBSCREENITEMS];
};



/****  Subscr items code  ****/
extern subscreen_object default_subscreen_active[ssdtMAX][2][66];
extern subscreen_object default_subscreen_passive[ssdtMAX][2][21];
//extern subscreen_object z3_active[200];
//extern subscreen_object z3_passive[200];
extern subscreen_object z3_active_a[80];
extern subscreen_object z3_passive_a[66];
extern subscreen_object z3_active_ab[82];
extern subscreen_object z3_passive_ab[75];
extern subscreen_group custom_subscreen[MAXCUSTOMSUBSCREENS];
extern subscreen_group *current_subscreen_active;
extern subscreen_group *current_subscreen_passive;

extern item *Bitem, *Aitem;
extern int   Bid, Aid;
const byte tripiece[2][8][3] =
{
    //  112,112,0, 128,112,1, 96,128,0, 144,128,1,
    //  112,128,2, 112,128,1, 128,128,3, 128,128,0
    {
        //old style
        {32,8,0},
        {48,8,1},
        {16,24,0},
        {64,24,1},
        {32,24,2},
        {32,24,1},
        {48,24,3},
        {48,24,0}
    },
    {
        //bs style
        {32,8,0},
        {56,8,1},
        {8,56,0},
        {80,56,1},
        {32,56,2},
        {32,56,1},
        {56,56,3},
        {56,56,0}
    }
};
const byte bmap_original[2][16] =
{
    {0,0,1,0,0,1,0,0,1,0,0,0,1,0,0,0},
    {0,3,0,0,0,3,0,0,0,0,3,0,0,0,3,0}
};
const byte bmap_bs[2][12] =
{
    {0,0,1,0,0,1,0,0,1,0,1,0},
    {0,3,0,0,3,0,0,3,0,3,0,0}
};
const int fringe[8] = { 6,2,4,7,6,8,7,5 };
const byte bmaptiles_old[8*5] =
{
    0, 1, 2, 3, 2, 3, 3, 4,
    20,21,22,23,22,23,23,24,
    20,21,22,23,22,23,23,24,
    20,21,22,23,22,23,23,24,
    40,41,42,43,42,43,43,44
};

const byte bmaptiles_original[5][8] =
{
    {0, 1, 2, 3, 2, 3, 3, 4},
    {20,21,22,23,22,23,23,24},
    {20,21,22,23,22,23,23,24},
    {20,21,22,23,22,23,23,24},
    {40,41,42,43,42,43,43,44}
};

const byte bmaptiles_bs[5][6] =
{
    {0, 1, 2, 3, 3, 4},
    {20,21,22,23,23,24},
    {20,21,22,23,23,24},
    {20,21,22,23,23,24},
    {40,41,42,43,43,44}
};

void reset_subscr_items();
void update_subscr_items();
void add_subscr_item(item *newItem);
int stripspaces(char *source, char *target, int stop);
void put_passive_subscr(BITMAP *dest,miscQdata *misc,int x,int y,bool showtime,int pos2);
void puttriframe(BITMAP *dest, miscQdata *misc, int x, int y, int triframecolor, int numbercolor, int triframetile, int triframecset, int triforcetile, int triforcecset, bool showframe, bool showpieces, bool largepieces);
void puttriforce(BITMAP *dest, miscQdata *misc, int x, int y, int tile, int cset, int w, int h, int flip, bool overlay, bool trans, int trinum);
void draw_block(BITMAP *dest,int x,int y,int tile,int cset,int w,int h);
void draw_block_flip(BITMAP *dest,int x,int y,int tile,int cset,int w,int h,int flip,bool overlay,bool trans);
void putBmap(BITMAP *dest, miscQdata *misc, int x, int y,bool showmap, bool showrooms, bool showlink, int roomcolor, int linkcolor, bool large);
void load_Sitems(miscQdata *misc);
void textout_styled_aligned_ex(BITMAP *bmp, const FONT *f, const char *s, int x, int y, int textstyle, int alignment, int color, int shadow, int bg);
void textprintf_styled_aligned_ex(BITMAP *bmp, const FONT *f, int x, int y, int textstyle, int alignment, int color, int shadow, int bg, const char *format, ...);
void update_subscreens(int dmap=-1);
void show_custom_subscreen(BITMAP *dest, miscQdata *misc, subscreen_group *css, int xofs, int yofs, bool showtime, int pos2);
FONT *ss_font(int fontnum);
int ss_objects(subscreen_group *tempss);
void purge_blank_subscreen_objects(subscreen_group *tempss);
int subscreen_cset(miscQdata *misc,int c1, int c2);

int sso_x(subscreen_object *tempsso);
int sso_y(subscreen_object *tempsso);
int sso_h(subscreen_object *tempsso);
int sso_w(subscreen_object *tempsso);
int get_alignment(subscreen_object *tempsso);
void sso_bounding_box(BITMAP *bmp, subscreen_group *tempss, int index, int color);

#endif

/*** end of subscr.cc ***/

