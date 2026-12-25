//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  link.cc
//
//  Link's class: LinkClass
//  Handles a lot of game play stuff as well as Link's
//  movement, attacking, etc.
//
//--------------------------------------------------------

#ifndef _LINK_H_
#define _LINK_H_

#include "zc_alleg.h"
#include "zcmusic.h"
#include "zdefs.h"
#include "zelda.h"
#include "maps.h"
#include "tiles.h"
#include "colors.h"
#include "pal.h"
#include "aglogo.h"
#include "zsys.h"
#include "qst.h"
#include "matrix.h"
#include "jwin.h"
#include "jwinfsel.h"
#include "weapons.h"
//#include "save_gif.h"
#include "sprite.h"
#include "zc_custom.h"
#include "subscr.h"


extern movingblock mblock2;                                 //mblock[4]?
extern sprite_list  guys, items, Ewpns, Lwpns, Sitems, chainlinks, decorations;

extern byte lsteps[8];       // (2.55/3.0 scripts can change it: Hero->Steps[])

enum { did_fairy=1, did_candle=2, did_whistle=4, did_magic=8, did_glove=16, did_all=32 };

enum actiontype
{
    none, walking, attacking, freeze, landhold1, landhold2,
    rafting, gothit, inwind, scrolling, won, swimming, hopping,
    swimhit, waterhold1, waterhold2, casting, climbcovertop,
    climbcoverbottom, dying, drowning, climbing,
    // Fake actiontypes: used by ZScripts
    ischarging, isspinning, isdiving
};

typedef struct tilesequence
{
    tile_id tile;
    byte frames;                                              // animation frame count
    byte speed;                                               // animation speed
    byte exp;                                                 // not used
} tilesequence;

#define SWORDCHARGEFRAME 20
#define SWORDTAPFRAME SWORDCHARGEFRAME-8
#define HAMMERCHARGEFRAME 11
#define WANDCHARGEFRAME 12

// Values for specialcave
#define ITEMCELLAR 1
#define PASSAGEWAY 2
#define GUYCAVE 3
#define STAIRCAVE 4

class LinkClass : public sprite
{
    class WalkflagInfo
    {
    public:
        WalkflagInfo() : flags(0), newhopclk(0), newhopdir(0), newdir(0), newladderdir(0),
            newladderx(0), newladdery(0), newladderstart(0) {}
        static const int UNWALKABLE = 1;
        static const int SETILSWIM = 2;
        static const int CLEARILSWIM = 4;
        static const int SETHOPCLK = 8;
        static const int SETDIR = 16;
        static const int CLEARCHARGEATTACK = 32;
        static const int SETHOPDIR = 64;
        
        int getHopClk()
        {
            return newhopclk;
        }
        int getHopDir()
        {
            return newhopdir;
        }
        int getDir()
        {
            return newdir;
        }
        int getLadderdir()
        {
            return newladderdir;
        }
        int getLadderx()
        {
            return newladderx;
        }
        int getLaddery()
        {
            return newladdery;
        }
        int getLadderstart()
        {
            return newladderstart;
        }
        
        void setUnwalkable(bool val)
        {
            if(val) flags |= UNWALKABLE;
            else flags &= ~UNWALKABLE;
        }
        
        void setIlswim(bool val)
        {
            if(val) flags |= SETILSWIM;
            else flags |= CLEARILSWIM;
        }
        
        void setHopClk(int val)
        {
            flags |= SETHOPCLK;
            newhopclk = val;
        }
        
        void setHopDir(int val)
        {
            flags |= SETHOPDIR;
            newhopdir = val;
        }
        
        void setDir(int val)
        {
            flags |= SETDIR;
            newdir = val;
        }
        
        void setChargeAttack()
        {
            flags |= CLEARCHARGEATTACK;
        }
        
        int getFlags()
        {
            return flags;
        }
        
        bool isUnwalkable()
        {
            return (flags & UNWALKABLE) != 0;
        }
        
        WalkflagInfo operator||(WalkflagInfo other);
        WalkflagInfo operator&&(WalkflagInfo other);
        WalkflagInfo operator!();
        
    private:
        int flags;
        int newhopclk;
        int newhopdir;
        int newdir;
        int newladderdir;
        int newladderx;
        int newladdery;
        int newladderstart;
    };
    
    void execute(WalkflagInfo info);
    
    bool autostep,superman,inwallm,tapping,stomping,last_hurrah;
    int refilling,
        ladderx,
        laddery,
        stepnext,  //location of step->next just triggered (don't recursively trigger it)
        stepsecret,  //location of step->secrets just triggered (don't recursively trigger it)
        warpx,warpy, //location of warp just arrived at (don't recursively enter it)
        pushing,  //incremental time spent pushing.
        jumping,  //incremental time spent airborne.
        charging, //incremental time spent charging weapon.
        spins,    //1 + number of sword spins left to do. 0 = not spinning.
        fairyclk, //fairy circle timeout.
        refillclk,//life refill timeout.
        drunkclk, //intoxication timeout.
        NayrusLoveShieldClk, // Nayru's Love timeout.
        hoverclk, //hover boots timeout.
        hclk,     //damage blinking timeout.
        holdclk,  //"hold up item" timeout.
        holditem, //item being held.
        attackclk,//attack timeout.
        attack,   //current attack wpnid.
        attackid, //current attack itemid.
        swordclk, //sword jinx timeout.
        itemclk,  //item jinx timeout.
        didstuff, //played the whistle? used the blue candle?
        blowcnt,  //number of times whistle blown on this screen.
        drownclk, //drowning timeout.
        stepoutindex, // where to step out when in a passageway
        stepoutwr, // which warp return to use for a passageway
        stepoutdmap, // which dmap the passageway exits to
        stepoutscr, // which screen the passageway exits to
        slashxofs, slashyofs; // used by positionSword() and draw()
    byte skipstep,lstep,
         hopclk, // hopping into water timeout.
         diveclk, // diving timeout.
         whirlwind, // is Link inside an arriving whirlwind? (yes = 255)
         specialcave, // is Link inside a special cave?
         hitdir, // direction from which damage was taken.
         ladderdir, // direction of ladder
         lastdir[4], // used in Maze Path screens
         ladderstart, // starting direction of ladder...?
         inlikelike; // 1 = Like Like. 2 = Taking damage while trapped
    int shiftdir; // shift direction when walking into corners of solid combos
    int sdir; // scrolling direction
    int hopdir;  // direction to hop out of water (diagonal movement only)
    int holddir;
    int landswim; // incremental time spent swimming against land
    bool ilswim; // is land swimming?
    bool walkable;
    actiontype action; // current action
    int hshandle_id, hshead_id;
    byte conveyor_flags;
    fix climb_cover_x, climb_cover_y;
    fix entry_x, entry_y; // When drowning, re-create Link here
    fix falling_oldy; // Used by the Stomp Boots in sideview
    bool dontdraw;
    bool diagonalMovement;
    bool bigHitbox;
    int last_cane_of_byrna_item_id; 
    
	int last_lens_id;// The item ID of the last Lens of Truth type item used
	
    // Methods below here.
    void movelink();
    void move(int d);
    bool hitlink(int hit);
    int  nextcombo(int cx,int cy,int cdir);
    int  nextflag(int cx,int cy,int cdir, bool comboflag);
    bool nextcombo_wf(int d);
    bool nextcombo_solid(int d);
    // 2.55+ quest rules: free movement and layered bushes (see link.cpp)
    // canladder: upstream's: -1 not looked at yet, 0 no ladder, 1 there may be one here, 2 it is what lets him on
    bool q30_walk_solid(double wx, double wy, int d2, int *canladder = NULL);
    bool q30_can_move(double dx, double dy, int *canladder = NULL);
    bool q30_ladder_look(int ix, int iy, int d2, bool solid, int *canladder);
    void q30_ladder_out(double d, bool horiz);      // the stepladder under qr_NEW_HERO_MOVEMENT2, for a step d
    void q30_ladder_on(double d, bool horiz);
    bool q30_move_xy(double dx, double dy, bool shove);
    bool q30_drown_fall();
    bool q30_check_prescroll();
    void q30_water_passive_damage(int waterid, int px, int py, int compat);
    bool q30_do_jump(int jumpid, bool passive);     // upstream's do_jump: a Roc's Feather's jump
    bool q30_use_note_refill(int itemid);   // 2.55/3.0's Note and Refill items, used from a button
    void q30_charged_attack(bool super, int scroll, int scroll2);   // 2.55/3.0: a spin attack or quake hammer let go
    void q30_jump_frame();              // ... its air jumps, coyote time and held button, each frame
    void q30_stop_step(double d, bool horiz);
    bool q30_solid_coord(double tx, double ty, int sdir, int mdir, double earlyterm, double &out, bool doladder = false);
    void q30_free_walk(int push);
    int q30_hop_out_delay();
    void q30_swim_step_info(int d, double s, int cd, double cs);
    bool q30_water_hop(double dx, double dy);   // upstream's newer_move_water_hop
    // 2.55/3.0 sideview swimming (qr_SIDESWIM; link.cpp). No data members.
    bool q30_can_side_swim();
    bool q30_is_side_swim();
    void q30_set_swim();
    void q30_side_swim_tick();
    void q30_side_swim_float();
    void q30_side_swim_face(int d2);
    void q30_side_swim_surface(double dy);
    void q30_side_swim_step(int d2);
    WalkflagInfo q30_side_swim_probe(int d, double s, bool main);
    void q30_side_swim_blocked(int d, int push, bool shove);
    void q30_side_swim_move(int push);
    bool q30_step_blocked(int d, double s, int cd, double cs);
    bool q30_fit_step(int d, double &step, int cd, double cs);
    void q30_board_raft(int tx, int ty);
    void q30_dock(int tx, int ty);
    void q30_slash_layer(int bx, int by, int layer);
    void q30_pound_layer(int bx, int by, int layer);
    // 2.55+ slopes (link.cpp); no data members, so the class layout is unchanged
    void q30_slope_box(int yofs, int &bx, int &by, int &bw, int &bh);
    void q30_slopes_begin();
    bool q30_slope_under(int yofs, bool fallthrough);
    bool q30_fallthrough_input();
    bool q30_sideview_solid(int yofs, bool ignore_fallthrough, int misc);
    void q30_handle_termv();
    void q30_fakez_gravity(int grav, int termv);
    bool q30_fakez_falls() const;
    int  q30_push_move(int dx, int dy);
    void q30_slope_fall_through();
    void q30_slopes_snap_down();
    void q30_slopes_push();
    int  lookahead(int d);
    int  lookaheadflag(int d);
    bool  lookaheadraftflag(int d);
    void checkhit();
    bool checkdamagecombos(int dx, int dy);
    bool checkdamagecombos(int dx1, int dx2, int dy1, int dy2, int layer = -1, bool solid = false, bool do_health_check = true);
    void checkscroll();
    void q30_region_handoff(int ndx, int ndy);  // 3.0 scrolling region: on to the next screen, no scroll
    // 2.55/3.0 mazes with options (link.cpp, before checkscroll)
    void q30_maze_begin();
    bool q30_maze_check();
    bool q30_maze_path_done();
    void q30_maze_inside();
    void checkspecial(bool q30_other = false);  // (q30_other: another screen of a 3.0 region, its enemies gone)
    void checkspecial2(int *ls);
    void checkspecial3();
    void checkpushblock();
    void checkbosslockblock();
    void checklockblock();
    void checkswordtap();
    void checkchest(int type);
    void checktouchblk();
    void checklocked();
    void deselectbombs(int super); // switch Link's weapon if his current weapon (bombs) was depleted.
    bool startwpn(int itemid);
    bool doattack();
    bool can_attack();
    void do_rafting();
    void do_hopping();
    WalkflagInfo walkflag(int wx,int wy,int cnt,byte d);
    WalkflagInfo walkflagMBlock(int wx,int wy);
    bool edge_of_dmap(int side);
    bool checkmaze(mapscr *scr, bool sound);
    bool maze_enabled_sizewarp(int scrolldir);
    
    int get_scroll_step(int scrolldir);
    int get_scroll_delay(int scrolldir);
public:
    void run_scrolling_script(int scrolldir, int cx, int sx, int sy, bool end_frames);
    // 2.55/3.0: the same as upstream has it (waiting: the scroll hasn't moved yet, or is over)
    void q30_run_scrolling_script(int scrolldir, int cx, int sx, int sy, bool end_frames, bool waitdraw, bool waiting);
    void q30_scroll_stage(int timing, bool waiting);
private:
    void scrollscr(int dir,int destscr = -1, int destdmap = -1);
    void walkdown(bool opening);
    void walkup(bool opening);
    void walkdown2(bool opening);
    void walkup2(bool opening);
    
    void exitcave();
    void stepout();
    void masked_draw(BITMAP *dest);
    void getTriforce(int id);
    int weaponattackpower();
    void positionSword(weapon* w,int itemid);
    void checkstab();
    void fairycircle(int type);
    void StartRefill(int refillWhat);
    void q30_refill_cures();    // (2.55/3.0: the jinxes a refill cures)
    int  EwpnHit();
    int  LwpnHit();
    void gameover();
    void ganon_intro();
    void saved_Zelda();
    void check_slash_block(int bx, int by);
    void check_wand_block(int bx, int by);
    void check_pound_block(int bx, int by);
    void check_conveyor();
    void q30_check_conveyor();      // 2.55/3.0 conveyors (upstream HeroClass::check_conveyor)
    void q30_conv_face();           // 2.55/3.0: a flag 3 conveyor's facing (upstream conv_forcedir)
    bool q30_conv_walk();           // 2.55/3.0: a flag 6 conveyor walks Link (qr_NEW_HERO_MOVEMENT2)
    double q30_mod_step(double step, bool swim, bool slowcombo, bool slowcharging);
    bool q30_slow_combo(bool new_movement);
    bool q30_slow_charge();
    bool q30_autowalk_frame();
    void q30_tick_pit_hover();
    bool q30_try_hover();
    bool sideviewhammerpound();
    bool agonyflag(int flag);
    int ringpower(int dmg, bool no_peril = false, bool no_ring = false);
    int q30_hit_events(int dmg, bool ring, int &hdir, int &iframes, int objtype, long objuid, int peril = -1);
    void q30_handle_triforce(int id, int depth);
    bool q30_invincible(bool knockback);    // Nayru's Love, or a 2.55/3.0 Cane of Byrna that protects
    void addsparkle(int wpn);
    void addsparkle2(int type1, int type2);
    void PhantomsCleanup();
    
public:
    void q30_enemies_gone() { checkspecial(true); }    // (q30_regions.cpp: another screen of a 3.0 region)
    void q30_ganon_intro() { ganon_intro(); }           // (zelda.cpp: a 2.55/3.0 game starting in a Ganon room)

    void checkitems(int index = -1);
    int DrunkClock();
    void setDrunkClock(int newdrunkclk);
    void setEntryPoints(int x, int y);
    void q30_keep_respawn_point();      // (2.55/3.0 quests with upstream's newer respawn points)
    void q30_start_respawn_point();     // (the same at the game's start: zelda.cpp init_game)
    int getEntryX() const { return int(entry_x); }   // for 3.0 scripts' Screen->EntryX/Y
    int getEntryY() const { return int(entry_y); }
    void q30_set_respawn(fix nx, fix ny) { entry_x = nx; entry_y = ny; }  // (Hero->RespawnX/Y)
    LinkClass();
    void init();
    virtual void drawshadow(BITMAP* dest, bool translucent);
    virtual void draw(BITMAP* dest);
    virtual bool animate(int index);
    bool dowarp(int type, int index, int q30_sfx = 0, bool q30_trig = false);  // (2.55/3.0: the warp combo's sound)
    
    void linkstep();
    void stepforward(int steps, bool adjust);
    void draw_under(BITMAP* dest);
    
    // called by ALLOFF()
    void resetflags(bool all);
    void Freeze();
    void unfreeze();
    void finishedmsg();
    void Drown(int clk = 64);      // (2.55/3.0 pits: a 70-frame fall, as upstream's)
    int q30_drown_clk() const { return drownclk; }     // (2.55/3.0 scripts: Hero->Drowning, FallClk)
    void q30_set_drown_clk(int v) { drownclk = v; }
    int getEaten();
    void setEaten(int i);
    fix  getX();
    fix  getY();
    fix  getZ();
    fix  getFall();
    fix  getXOfs();
    fix  getYOfs();
    void setXOfs(int newxofs);
    void setYOfs(int newyofs);
    int  getHXOfs();
    int  getHYOfs();
    int  getHXSz();
    int  getHYSz();
    fix  getClimbCoverX();
    fix  getClimbCoverY();
    int  getLadderX();
    int  getLadderY();
    void setX(int new_x);
    void setY(int new_y);
    void setXfix(fix new_x);    // 2.55/3.0: a script's Link->X/Y under qr_SPRITEXY_IS_FLOAT
    void setYfix(fix new_y);
    void setZ(int new_Z);
    void q30_set_fakez(long v);         // 2.55/3.0: Hero->FakeZ and Hero->FakeJump (in 1/10000)
    void q30_set_fakefall(long v);
    void setZfix(fix new_z);    // 2.55/3.0: a script's Link->Z under qr_SPRITEXY_IS_FLOAT
    void setFall(fix new_fall);
    void setClimbCoverX(int new_x);
    void setClimbCoverY(int new_y);
    int  getLStep();
    int  getCharging();
    void setCharging(int new_charging);
    bool isCharged();
    int  getAttackClk();
    void  setAttackClk(int new_clk);
    int  getSwordClk();
    int  getItemClk();
    void  setSwordClk(int newclk);
    void  setItemClk(int newclk);
    fix  getModifiedX();
    fix  getModifiedY();
    int  getDir();
    void setDir(int new_dir);
    int  getHitDir();
    void setHitDir(int new_dir);
    int  getClk();
    int  getPushing();
    void setPushing(int p) { pushing = p; }
    bool getInWallm() const { return inwallm; }
    bool getBigHitbox() const { return bigHitbox; }           // (for 2.55/3.0 pits)
    bool getDiagMove() const { return diagonalMovement; }
    // upstream's setBigHitbox and setDiagMove (Hero->BigHitbox, Hero->Diagonal, Game->FFRules[])
    void q30_set_big_hitbox(bool v) { bigHitbox = v; }
    void q30_set_diag_move(bool v) { diagonalMovement = v; }
    void setInWallm(bool v) { inwallm = v; }
    // For scripts' Hero->CanMove, Move and their forms (2.55+ quests).
    bool q30_script_can_move(double dx, double dy, bool ign_sv, bool shove);
    bool q30_script_move_xy(double dx, double dy, bool ign_sv, bool shove);
void reset_swordcharge();
    void reset_hookshot();
    bool can_deploy_ladder();
    void reset_ladder();
    bool refill();
    void Catch();
    bool getClock();
    void setClock(bool state);
    int  getAction();
    void setAction(actiontype new_action);
    int  q30_script_action();           // Hero->Action for 2.55/3.0 scripts: upstream's numbers
    void q30_set_script_action(int a);
    void q30_slide_on(int push);
    bool q30_ice_step(double dx, double dy, int push);
    bool q30_no_platform();             // upstream's no_plat_action (q30_solid.cpp)
    bool q30_is_standing();             // Hero->Standing for 2.55/3.0 scripts (upstream's isStanding)
    bool q30_nomove_action();           // upstream's nomove_action
    void q30_keep_diving();             // a "dive under" combo above him (q30_triggers.cpp)
    void q30_set_dive(int d);           // 2.55/3.0: upstream's set_dive (d > 0 diving, < 0 cool-down)
    int q30_drown_water(bool drownonly = true); // the water combo he is in (upstream's onWater)
    void q30_start_autowalk(int x, int y);      // 3.0: a "Cutscene Effects" combo walks him there (region pixels, 1/10000)
    void q30_finish_autowalk();                 // ... he is there, or a warp or scroll ends it
    bool q30_autowalking();
    bool q30_hover_over_pit();                  // his hover boots start, over a pit (upstream's try_hover)
    void q30_tick_diving();             // 2.55/3.0: upstream's tick_diving (the flippers' button)
    bool q30_sv_ladder();               // 2.55/3.0: on a sideview ladder (Hero->Climbing)
    void q30_set_sv_ladder(bool on);    // upstream's setOnSideviewLadder
    bool q30_can_sv_ladder(bool down = false);                 // upstream's canSideviewLadder
    bool q30_can_sv_ladder_at(int wx, int wy, bool down = false);   // ... canSideviewLadderRemote
    void q30_try_sv_ladder();           // upstream's trySideviewLadder (after warps and scrolling)
    void q30_check_sv_ladder();         // off the ladder once he can't hold it
    int getHeldItem();
    void setHeldItem(int newitem);
    bool isDiving();
    bool q30_on_sv_ground(bool &platforms);  // 2.55/3.0: sideview, off ladders (the ground is under his feet)
    bool q30_step_blocked();     // 2.55/3.0: checkspecial2's early returns that also stop generic step triggers
    void q30_do_hit(int hdir, int iframes);     // 2.55/3.0: upstream's doHit (hdir -1: no knockback)
    bool q30_trigger_damage(int cid);           // ... trigger_damage_combo: a trigger set a damage combo off
    void q30_step_damage(int dmg);              // ... a step effect combo's direct damage
    bool isSwimming();
    void q30_side_swim_cast_tile();     // 2.55/3.0: the casting sprite while sideview swimming
    void q30_maze_screen_loaded();      // 2.55/3.0: a maze with options begins (loadscr)
    void setDontDraw(bool new_dontdraw);
    bool getDontDraw();
    void setHClk(int newhclk);
    int getHClk();
    void setNayrusLoveShieldClk(int newclk);
    int getNayrusLoveShieldClk();
    int getHoverClk();
    int getHoldClk();
    int getSpecialCave(); // used only by maps.cpp
    bool ffwarp;
    bool ffpit;
    void setscriptnohit(bool);
    bool getscriptnohit();
	
	int getLastLensID();	
	void setLastLensID(int p_item);
	void cleanupByrna();
};

bool isRaftFlag(int flag);
void do_lens();
void do_210_lens();
int touchcombo(int x,int y);
extern bool did_secret;
int selectWlevel(int d);
void computeMaxArrows();

/************************************/
/********  More Items Code  *********/
/************************************/

int enemy_dp(int index);
int ewpn_dp(int index);
int lwpn_dp(int index);
bool checkmagiccost(int itemid);
void paymagiccost(int itemid, bool ignore_timer = false);   // (ignore_timer: 2.55/3.0's cost timers)
int Bweapon(int pos);
void stopCaneOfByrna();
//void selectWpn(int xstep, int ystep, bool b);
const int SEL_UP = 0;
const int SEL_LEFT = 1;
const int SEL_DOWN = 2;
const int SEL_RIGHT = 3;
const int SEL_VERIFY_LEFT = 4;
const int SEL_VERIFY_RIGHT = 5;
// any_stop (2.55/3.0, qr_FREEFORM_SUBSCREEN_CURSOR): the subscreen cursor also stops where there is no item
int selectWpn_new(int type, int startpos, int forbiddenpos = -1, bool any_stop = false);
bool isWpnPressed(int wpn);
int getWpnPressed(int wpn);
int selectSword();
void selectNextAWpn(int type);
void selectNextBWpn(int type);
void verifyBothWeapons();

// the X and Y item buttons of newer quests
extern int Xwpn, Ywpn, directItemX, directItemY, q30_xpos, q30_ypos;
bool q30_use_x_button();
bool q30_use_y_button();
void q30_set_button_item(bool x, int wpn);
void q30_set_ab_item(bool a, int val);      // Hero->ItemA / ItemB (link.cpp)
extern bool q30_btn_item0[4];               // A, B, X, Y: a script put item 0 there (not empty)
extern int q30_forced_awpn, q30_forced_bwpn;
// slot: with the newer subscreens, the button's slot by page (below); -1 for pos on the page shown
void q30_set_button_slot(bool x, int wpn, int pos, int direct, int slot = -1);
void q30_verify_extra_buttons();
void q30_unforce_extra_buttons(int itemid);  // an item downgraded away: a script's X or Y item it was
void q30_load_extra_buttons();
void q30_select_next_button_item(bool x, int type);
// 2.55/3.0 with the newer subscreens: each item button's slot as upstream keeps it, pos << 8 |
// page (page 255: none); game->awpn, game->bwpn, q30_xpos and q30_ypos keep the pos alone
enum { Q30_BTN_A, Q30_BTN_B, Q30_BTN_X, Q30_BTN_Y };
extern int q30_btn[4];
bool q30_paged_buttons();
void q30_btn_shift(int b, int dir, bool deselect);  // upstream's selectNextBTNWpn / deselectbombsWPN
void q30_btn_copy(int b, int from);     // dosubscr: button b takes button from's slot
void q30_btn_here(int b, int pos);      // dosubscr: button b takes slot pos of the page shown
void q30_init_paged_buttons(bool firstplay);    // init_game
bool q30_set_equipment(int seta, int setb);     // a script's Hero->Equipment; false: 2.53's way
void verifyAWpn();
void verifyBWpn();
bool canget(int id);
void dospecialmoney(int index);
void getitem(int id, bool nosound=false);
void takeitem(int id);
void red_shift();
void slide_in_color(int color);
#endif
/*** end of link.cc ***/
