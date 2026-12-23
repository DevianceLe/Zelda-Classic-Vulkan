//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  sprite.cc
//
//  Sprite classes:
//   - sprite:      base class for the guys and enemies in zelda.cc
//   - movingblock: the moving block class
//   - sprite_list: main container class for different groups of sprites
//   - item:        items class
//
//--------------------------------------------------------

/**********************************/
/**********  Item Class  **********/
/**********************************/

#include "precompiled.h" //always first

#include "items.h"
#include "maps.h"
#include "zelda.h"
#include "zdefs.h"
#include "mem_debug.h"

#include <queue>

char *item_string[ITEMCNT];

extern zinitdata zinit;

// 2.55+ bottles: the player's q30_triggers.cpp installs this (ZQuest never does). It gives
// the tiles past a bottle's own that show what it holds, or -1 for an item that isn't one.
int (*q30_bottle_tile_hook)(int item, int frames) = NULL;

// 2.55+ item pickup flags: the player's q30_triggers.cpp installs this (ZQuest never does). It
// gives an item sprite's pickup flags once the item's own have been applied (upstream's
// pickupflag); for 2.53 quests it returns them unchanged.
int (*q30_item_pickup_hook)(int item, int pickup) = NULL;

int q30_item_timeout_dur();         // q255_init.cpp: how long an item that times out lasts (512 frames in a 2.53 quest)

#ifdef ZC_PLAYER_BUILD
bool q30_active();                  // q30_triggers.cpp: a 2.55/3.0 quest
bool q30_quest_rule(int id);        // (and its rules)
bool q30_new_item_hitboxes();       // q30_triggers.cpp: 2.55/3.0 items' whole-tile hit boxes
void q30_item_apply_size(sprite *s, int item, bool in_place);    // (and their own sizes)
int q30_items_end();                // q30_triggers.cpp: past 255 for a newer quest with more items
int q30_item_spawn_flicker();       // q255_init.cpp: the quest's item timing (2.53's own for its quests)
int q30_item_timeout_flicker();
int q30_item_flicker_speed();
bool q30_sprite_sinks(sprite *s);   // q30_weapon_fx.h: a 2.55/3.0 sprite falling into a pit or drowning
// How far loops over every item go: a 2.55/3.0 quest's items 256 and up too (the player's
// itemsbuf has room for them; MAXITEMS for 2.53 quests and in ZQuest).
#define ITEMS_END q30_items_end()
// Whether an item is disabled: items_off holds 2.53's 256, the DMap's own list the rest.
bool q30_high_item_disabled(int item);
#define ITEM_OFF(g, i) ((i) < MAXITEMS ? (g)->items_off[i] != 0 : q30_high_item_disabled(i))
#else
#define ITEMS_END MAXITEMS
#define ITEM_OFF(g, i) ((g)->items_off[i] != 0)
#endif

int fairy_cnt=0;

item::~item()
{
    if(itemsbuf[id].family==itype_fairy && itemsbuf[id].misc3>0 && misc>0)
        killfairy(misc);
}

extern int q30_item_field[4];   // sprite.cpp: the playing field items live in (left, top, right, bottom)

#ifdef ZC_PLAYER_BUILD
bool q30_switch_hooked(sprite *s, int ffc);    // q30_triggers.cpp
bool q30_ambush_item(int id, bool collected, int x, int y);
extern sprite_list items;                      // (the room's; the subscreen has its own)
bool q30_item_sideview_fall(item *it);         // q30_weapon_fx.h: 2.55/3.0 quests' items in sideview
bool q30_item_topdown_fall(item *it);          // ... and seen from above
int q30_item_falling(item *it);                // ... into a pit or drowning: 1 it goes on, 2 it is gone
void q30_item_pits(item *it, int index);
int q30_item_shown(int item);                  // q30_triggers.cpp: what a 2.55/3.0 progressive item looks like
#endif

bool item::animate(int index)
{
#ifdef ZC_PLAYER_BUILD
    // 2.55/3.0: a progressive item looks like the one it would give, as soon as that changes
    const int shown = q30_item_shown(id);

    if(shown != q30_shown)
    {
        q30_shown = shown;

        if(shown > -1)
        {
            o_tile = itemsbuf[shown].tile;
            cs = itemsbuf[shown].csets&15;
            o_cset = itemsbuf[shown].csets;
            o_speed = itemsbuf[shown].speed;
            o_delay = itemsbuf[shown].delay;
            frames = itemsbuf[shown].frames;
            flip = itemsbuf[shown].misc>>2;
            anim = itemsbuf[shown].frames>0;
            tile = o_tile;
            aframe = aclk = 0;
        }
    }
#endif

#ifdef ZC_PLAYER_BUILD
    // 2.55/3.0: the subscreen's items, and one drawn by itself, aren't in the room: they don't
    // move there, nor fall into a pit that happens to be where they are drawn (upstream's dummy)
    const bool q30_apart = q30_active() && items.spr(index) != this;
#else
    const bool q30_apart = false;
#endif

    if(!screenIsScrolling() && !q30_apart) // Because subscreen items are items, too. :p
    {
#ifdef ZC_PLAYER_BUILD
        // 2.55/3.0: a switch-hooked item holds still until the swap (upstream's item::animate:
        // no fall, no animation, its clocks stay)
        if(q30_switch_hooked(this, -1))
            return false;

        if(q30_ambush_item(id, false, (int)x, (int)y))
            return true;        // (it is gone, whatever its pickup flags say)

        if(const int f = q30_item_falling(this))
            return f == 2;

        if(q30_item_sideview_fall(this) || q30_item_topdown_fall(this))
            q30_item_pits(this, index);     // (upstream's fall, landing and ladder tops, then pits and water)
        else
#endif
        if(is_side_view())
        {
            if
	    (
		(can_drop(x,y) && !(pickup & ipDUMMY) && !(pickup & ipCHECK))
		||
		(can_drop(x,y) && ipDUMMY && miscellaneous[15] == eeGANON ) //big triforce dropped by Ganon fight, in sideview. 
	    )
            {
                y+=fall/100;
                
                if((fall/100)==0 && fall>0)
                    fall*=(fall>0 ? 2 : 0.5); // That oughta do something about the floatiness.
                    
                if(fall <= (int)zinit.terminalv)
                {
                    fall += zinit.gravity;
                }
            }
            else if(!can_drop(x,y) && !(pickup & ipDUMMY) && !(pickup & ipCHECK))
            {
                fall = -fall/2; // LA key bounce.
            }
        }
        else
        {
            z-=fall/100;
            
            if(z<0)
            {
                z = 0;
                fall = -fall/2;
            }
            else if(z <= 1 && abs(fall) < (int)zinit.gravity)
            {
                z=0;
                fall=0;
            }
            else if(fall <= (int)zinit.terminalv)
            {
                fall += zinit.gravity;
            }
        }
    }
    
    // Maybe it fell off the bottom in sideview, or was moved by a script.
    // (a 3.0 scrolling region: outside the region, as upstream's is_beyond_region_despawn_range)
    if(y>q30_item_field[3]+176 || y<q30_item_field[1]-176 || x<q30_item_field[0]-256 || x > q30_item_field[2]+256)
    {
        return true;
    }
    
    if((++clk)>=0x8000)
    {
        clk=0x7000;
    }
    
    if(flash)
    {
        cs = o_cset;
        
        if(frame&8)
        {
            cs >>= 4;
        }
        else
        {
            cs &= 15;
        }
    }
    
    // 2.55+ bottles show what their slot holds, so they always take this path (as upstream's)
    const int q30_bottle_ofs = q30_bottle_tile_hook ? q30_bottle_tile_hook(id, frames) : -1;
    const bool q30_bottle = q30_bottle_ofs >= 0;

    bool q30_anim = anim;
    bool q30_rows = false;

#ifdef ZC_PLAYER_BUILD
    // 2.55/3.0: the sprite's AFrames say whether it animates, so a script can start or stop it
    // (with qr_0AFRAME_ITEMS_IGNORE_AFRAME_CHANGES, the item's own as it appeared)
    if(q30_active())
    {
        q30_anim = q30_quest_rule(185) ? anim : frames > 0;
        q30_rows = true;
    }
#endif

    if(q30_anim || q30_bottle)
    {
        int spd = o_speed;
        
        if(aframe==0)
        {
            spd *= o_delay+1;
        }
        
        if(++aclk >= spd)
        {
            aclk=0;
            
            if(++aframe >= frames)
            {
                aframe=0;
            }
        }
        
        //tile = o_tile + aframe;
        if(extend > 2)
        {
            if(o_tile/TILES_PER_ROW==(o_tile+txsz*aframe)/TILES_PER_ROW)
                tile=o_tile+txsz*aframe;
            else if(q30_rows)   // (2.55/3.0: the rows of tiles passed, each tysz high)
                tile=o_tile+(txsz*aframe)+((tysz-1)*TILES_PER_ROW)*(((o_tile+txsz*aframe)/TILES_PER_ROW)-(o_tile/TILES_PER_ROW));
            else
                tile=o_tile+(txsz*aframe)+((tysz-1)*TILES_PER_ROW)*((o_tile+txsz*aframe)/TILES_PER_ROW)-(o_tile/TILES_PER_ROW);
        }
        else
            tile = o_tile + aframe;

        if(q30_bottle)
        {
            // upstream: frames (or 1) tiles on for each bottle type
            int offset = q30_bottle_ofs;

            if(extend > 2)
            {
                if(tile/TILES_PER_ROW==(tile+offset*txsz)/TILES_PER_ROW)
                    offset *= txsz;
                else
                    offset = (offset*txsz) + ((tysz-1)*TILES_PER_ROW)*(((tile+offset*txsz)/TILES_PER_ROW)-(tile/TILES_PER_ROW));
            }

            tile += offset;
        }
    }

    if(itemsbuf[id].family ==itype_fairy && itemsbuf[id].misc3)
    {
        movefairy(x,y,misc);
    }
    
    if(fadeclk==0 && !subscreenItem)
    {
        return true;
    }
    
    if(pickup&ipTIMER)
    {
        if(++clk2 == q30_item_timeout_dur())
        {
            return true;
        }
    }
    
    return false;
}

void item::draw(BITMAP *dest)
{
#ifdef ZC_PLAYER_BUILD
    // 2.55/3.0: drawing an item gives it a uid if it has none (upstream's item::draw ->
    // getUID), even when nothing shows; a temporary one (putitem, a lens hint) takes one each time
    if(uid_lazy)
        getUID();
#endif

    if(pickup&ipNODRAW || tile==0)
        return;

#ifdef ZC_PLAYER_BUILD
    bool q30_item_force_grab(long uid);     // q30_scripts_sys.h: a 2.55/3.0 script's item->ForceGrab

    if(q30_item_force_grab(getUID()))       // (Link takes it wherever it is; it isn't drawn)
        return;
#endif
        
#ifdef ZC_PLAYER_BUILD
    if(q30_active())
    {
        const int speed = q30_item_flicker_speed();
        const bool sinks = q30_sprite_sinks(this);      // (into a pit or water: no flicker)

        if(!sinks && (pickup&ipFADE) && fadeclk>=0 && !(fadeclk&1))
            return;

        if(!sinks && clk2%(speed*2) >= speed)
        {
            if(clk2<=q30_item_spawn_flicker() && itemsbuf[id].family!=itype_fairy)
                return;

            if((pickup&ipTIMER) && clk2>=q30_item_timeout_dur()-q30_item_timeout_flicker())
                return;     // (about to go)
        }

        sprite::draw(dest);
        return;
    }
#endif

    if(!(pickup&ipFADE) || fadeclk<0 || fadeclk&1)
    {
        if(clk2>32 || (clk2&2)==0 || itemsbuf[id].family == itype_fairy)
        {
            sprite::draw(dest);
        }
    }
}

item::item(fix X,fix Y,fix Z,int i,int p,int c, bool isDummy) : sprite()
{
    x=X;
    y=Y;
    z=Z;
    id=i;
    pickup=p;
    clk=c;
    misc=clk2=0;
    aframe=aclk=0;
    o_tile=0;   // (a dummy item past the last returns below before its tile is set: upstream 1f5bcee8b)
    frames=0;
    anim=flash=twohand=subscreenItem=false;
    dummy_int[0]=PriceIndex=-1;
    q30_shown=-1;
    
    if(id<0 || (id>iMax && id>=ITEMS_END)) //>, not >= for dummy items such as the HC Piece display in the subscreen
        return;                            // (a 2.55/3.0 quest's items 256 and up are real items)

    if(q30_item_pickup_hook && id < ITEMS_END)
        pickup = q30_item_pickup_hook(id, pickup);

    o_tile = itemsbuf[id].tile;
    tile = itemsbuf[id].tile;
    cs = itemsbuf[id].csets&15;
    o_cset = itemsbuf[id].csets;
    o_speed = itemsbuf[id].speed;
    o_delay = itemsbuf[id].delay;
    frames = itemsbuf[id].frames;
    flip = itemsbuf[id].misc>>2;
    
    if(itemsbuf[id].misc&1)
        flash=true;
        
    if(itemsbuf[id].misc&2)
        twohand=true;
        
    anim = itemsbuf[id].frames>0;
    
    if(pickup&ipBIGRANGE)
    {
        hxofs=-8;
        hxsz=17;
        hyofs=-4;
        hysz=20;
    }
    else if(pickup&ipBIGTRI)
    {
        hxofs=-8;
        hxsz=28;
        hyofs=-4;
        hysz=20;
    }
    else
    {
        hxsz=1;
        hyofs=4;
        hysz=12;
    }
    
#ifdef ZC_PLAYER_BUILD
    // 2.55/3.0 quests without qr_OLD_ITEM_HITBOXES: an item's hit box is its whole 16x16 tile,
    // whatever its pickup flags (upstream's item::item). Link's side is q30_item_box.
    if(q30_new_item_hitboxes())
    {
        hxofs=hyofs=0;
        hxsz=hysz=16;
    }

    q30_item_apply_size(this, id, false);  // an item's own tile size, hit box and draw offsets
#endif

    if(!isDummy && itemsbuf[id].family == itype_fairy && itemsbuf[id].misc3)
    {
        misc = ++fairy_cnt;
        
        if(addfairy(x, y, itemsbuf[id].misc3, misc))
            sfx(itemsbuf[id].usesound);
    }
    
    /*for(int j=0;j<8;j++)
    {
      if(j<2) a[j]=itemsbuf[id].initiala[j]*10000;
      d[j]=itemsbuf[id].initiald[j];
    }*/
}

// easy way to draw an item

void putitem(BITMAP *dest,int x,int y,int item_id)
{
    item temp((fix)x,(fix)y,(fix)0,item_id,0,0);
    temp.yofs=0;
#ifdef ZC_PLAYER_BUILD
    q30_item_apply_size(&temp, item_id, true);  // (upstream's putitem: its own sizes, in place)
#endif
    temp.animate(0);
    temp.draw(dest);
}

void putitem2(BITMAP *dest,int x,int y,int item_id, int &aclk, int &aframe, int flash)
{
    item temp((fix)x,(fix)y,(fix)0,item_id,0,0,true);
    temp.yofs=0;
#ifdef ZC_PLAYER_BUILD
    q30_item_apply_size(&temp, item_id, true);  // (upstream's putitem: its own sizes, in place)
#endif
    temp.aclk=aclk;
    temp.aframe=aframe;
    
    if(flash)
    {
        temp.flash=(flash != 0);
    }
    
    temp.animate(0);
    temp.draw(dest);
    aclk=temp.aclk;
    aframe=temp.aframe;
}

//some methods for dealing with items
int getItemFamily(itemdata* items, int item)
{
    return items[item].family;
}

void removeItemsOfFamily(gamedata *g, itemdata *items, int family)
{
    for(int i=0; i<ITEMS_END; i++)
    {
        if(items[i].family == family)
            g->set_item(i,false);
    }
}

void removeLowerLevelItemsOfFamily(gamedata *g, itemdata *items, int family, int level)
{
    for(int i=0; i<ITEMS_END; i++)
    {
        if(items[i].family == family && items[i].fam_type < level)
            g->set_item(i, false);
    }
}

void removeItemsOfFamily(zinitdata *z, itemdata *items, int family)
{
    for(int i=0; i<MAXITEMS; i++)
    {
        if(items[i].family == family)
            z->items[i]=false;
    }
}

int getHighestLevelOfFamily(zinitdata *source, itemdata *items, int family)
{
    int result = -1;
    int highestlevel = -1;
    
    for(int i=0; i<MAXITEMS; i++)
    {
        if(items[i].family == family && source->items[i])
        {
            if(items[i].fam_type >= highestlevel)
            {
                highestlevel = items[i].fam_type;
                result=i;
            }
        }
    }
    
    return result;
}

int getHighestLevelOfFamily(gamedata *source, itemdata *items, int family, bool checkenabled)
{
    int result = -1;
    int highestlevel = -1;
    
    for(int i=0; i<ITEMS_END; i++)
    {
        if(items[i].family == family && source->get_item(i) && (checkenabled?(!ITEM_OFF(source, i)):1))
        {
            if(items[i].fam_type >= highestlevel)
            {
                highestlevel = items[i].fam_type;
                result=i;
            }
        }
    }
    
    return result;
}

int getItemID(itemdata *items, int family, int level)
{
    if(level<0) return getCanonicalItemID(items, family);
    
    for(int i=0; i<ITEMS_END; i++)
    {
        if(items[i].family == family && items[i].fam_type == level)
            return i;
    }
    
    return -1;
}

int getItemIDPower(itemdata *items, int family, int power)
{
    for(int i=0; i<ITEMS_END; i++)
    {
        if(items[i].family == family && items[i].power == power)
            return i;
    }
    
    return -1;
}

/* Retrieves the canonical item of a given item family, the item with least non-0 level */
int getCanonicalItemID(itemdata *items, int family)
{
    int lowestid = -1;
    int lowestlevel = -1;
    
    for(int i=0; i<ITEMS_END; i++)
    {
        if(items[i].family == family && (items[i].fam_type < lowestlevel || lowestlevel == -1))
        {
            lowestlevel = items[i].fam_type;
            lowestid = i;
        }
    }
    
    return lowestid;
}

void addOldStyleFamily(zinitdata *dest, itemdata *items, int family, char levels)
{
    for(int i=0; i<8; i++)
    {
        if(levels & (1<<i))
        {
            int id = getItemID(items, family, i+1);
            
            if(id != -1)
                dest->items[id]=true;
        }
    }
}

int computeOldStyleBitfield(zinitdata *source, itemdata *items, int family)
{
    int rval=0;
    
    for(int i=0; i<MAXITEMS; i++)
    {
        if(items[i].family == family && source->items[i])
        {
            if(items[i].fam_type > 0)
                rval |= 1<<(items[i].fam_type-1);
        }
    }
    
    return rval;
}

const char *old_item_string[iLast] =
{
    "Rupee (1)", "Rupee (5)", "Heart", "Bomb (Normal)", "Clock",
    "Sword 1 (Wooden)", "Sword 2 (White)", "Sword 3 (Magic)", "Shield 2 (Magic)", "Key (Normal)",
    "Candle 1 (Blue)", "Candle 2 (Red)", "Letter", "Arrow 1 (Wooden)", "Arrow 2 (Silver)",
    "Bow 1 (Short)", "Bait", "Ring 1 (Blue)", "Ring 2 (Red)", "Bracelet 2",
    "Triforce (Fragment)", "Map", "Compass", "Boomerang 1 (Wooden)", "Boomerang 2 (Magic)",
    "Wand", "Raft", "Ladder 1", "Heart Container", "Potion 1 (Blue)",
    "Potion 2 (Red)", "Whistle", "Magic Book", "Key (Magic)", "Fairy (Moving)",
    "Boomerang 3 (Fire)", "Sword 4 (Master)", "Shield 3 (Mirror)", "Rupee (20)", "Rupee (50)",
    "Rupee (200)", "Wallet 1 (500)", "Wallet 2 (999)", "Dust Pile",
    "Triforce (Whole)", "Selection (1)", "Misc 1", "Misc 2", "Bomb (Super)","Heart Container Piece",
    "Amulet 1", "Flippers", "Hookshot 1 (Short)", "Lens of Truth", "Hammer", "Boots",
    "Bracelet 3", "Arrow 3 (Golden)", "Magic Container", "Magic Jar 1 (Small)",
    "Magic Jar 2 (Large)", "Ring 3 (Golden)", "Kill All Enemies", "Amulet 2",
    "Din's Fire", "Farore's Wind", "Nayru's Love", "Key (Boss)", "Bow 2 (Long)", "Fairy (Stationary)",
    "Arrow Ammunition (1)", "Arrow Ammunition (5)", "Arrow Ammunition (10)", "Arrow Ammunition (30)",
    "Quiver 1 (Small)", "Quiver 2 (Medium)", "Quiver 3 (Large)", "Bomb Ammunition (1)", "Bomb Ammunition (4)", "Bomb Ammunition (8)", "Bomb Ammunition (30)",
    "Bomb Bag 1 (Small)", "Bomb Bag 2 (Medium)", "Bomb Bag 3 (Large)", "Key (Level Specific)", "Selection (2)", "Rupee (10)", "Rupee (100)", "Cane of Byrna",
    "Hookshot 2 (Long)", "Letter (used)", "Roc's Feather", "Hover Boots","Shield 1 (Small)","Scroll: Spin Attack", "Scroll: Cross Beams", "Scroll: Quake Hammer",
    "Scroll: Super Quake", "Scroll: Hurricane Spin", "Whisp Ring 1", "Whisp Ring 2", "Charge Ring 1", "Charge Ring 2", "Scroll: Peril Beam", "Wallet 3 (Magic)",
    "Quiver 4 (Magic)", "Bomb Bag 4 (Magic)", "Bracelet 1 (Worn-out Glove)", "Ladder 2 (Four-Way)", "Wealth Medal 1 (75%)", "Wealth Medal 2 (50%)",
    "Wealth Medal 3 (25%)", "Heart Ring 1 (Slow)", "Heart Ring 2", "Heart Ring 3 (Fast)", "Magic Ring 1 (Slow)", "Magic Ring 2", "Magic Ring 3 (Fast)",
    "Magic Ring 4 (Light Force)", "Stone of Agony", "Stomp Boots", "Peril Ring", "Whimsical Ring",
    "Custom Item 01", "Custom Item 02", "Custom Item 03", "Custom Item 04", "Custom Item 05",
    "Custom Item 06", "Custom Item 07", "Custom Item 08", "Custom Item 09", "Custom Item 10",
    "Custom Item 11", "Custom Item 12", "Custom Item 13", "Custom Item 14", "Custom Item 15",
    "Custom Item 16", "Custom Item 17", "Custom Item 18", "Custom Item 19", "Custom Item 20"
};

const char *old_weapon_string[wLast] =
{
    "Sword 1 (Wooden)", "Sword 2 (White)", "Sword 3 (Magic)", "Sword 4 (Master)",
    "Boomerang 1 (Wooden)", "Boomerang 2 (Magic)", "Boomerang 3 (Fire)", "Bomb (Normal)",
    "Bomb (Super)", "Explosion (Normal)", "Arrow 1 (Wooden)", "Arrow 2 (Silver)", "Flame", "Whirlwind",
    "Bait", "Wand", "Magic (Normal)", "Fireball", "Rock", "Arrow (Enemy)", "Sword (Enemy)",
    "Magic (Enemy)", "MISC: Spawn", "MISC: Death", "MISC: <unused>", "Hammer",
    "Hookshot 1 (Short) Head", "Hookshot 1 (Short) Chain (Horizontal)", "Hookshot 1 (Short) Handle", "MISC: Arrow 2 (Silver) Sparkle",
    "MISC: Arrow 3 (Golden) Sparkle", "MISC: Boomerang 2 (Magic) Sparkle", "MISC: Boomerang 3 (Fire) Sparkle",
    "MISC: Hammer Impact", "Arrow 3 (Golden)", "Fire (Enemy)", "Whirlwind (Enemy)", "MISC: Magic Meter",
    "Din's Fire (Rising)", "Din's Fire (Falling)","Din's Fire Trail (Rising)", "Din's Fire Trail (Falling)", "Hookshot 1 (Short) Chain (Vertical)", "MISC: More...",
    "MISC: <unused>", "MISC: <unused>", "Sword 1 (Wooden) Slash",
    "Sword 2 (White) Slash", "Sword 3 (Magic) Slash", "Sword 4 (Master) Slash", "MISC: Shadow (Small)",
    "MISC: Shadow (Large)", "MISC: Bush Leaves", "MISC: Flower Clippings",
    "MISC: Grass Clippings", "MISC: Tall Grass", "MISC: Ripples", "MISC: <unused>",
    "Nayru's Love (Left)", "Nayru's Love (Left, Returning)","Nayru's Love Trail (Left)", "Nayru's Love Trail (Left, Returning)",
    "Nayru's Love (Right)", "Nayru's Love (Right, Returning)","Nayru's Love Trail (Right)", "Nayru's Love Trail (Right, Returning)",
    "Nayru's Love Shield (Front)", "Nayru's Love Shield (Back)", "MISC: Subscreen Vine", "Cane of Byrna", "Cane of Byrna (Slash)",
    "Hookshot 2 (Long) Head", "Hookshot 2 (Long) Chain (Horizontal)", "Hookshot 2 (Long) Handle", "Hookshot 2 (Long) Chain (Vertical)",
    "Explosion (Super)", "Bomb (Enemy, Normal)", "Bomb (Enemy, Super)", "Explosion (Enemy, Normal)",  "Explosion (Enemy, Super)",
    "Fire Trail (Enemy)", "Fire 2 (Enemy)", "Fire 2 Trail (Enemy) <Unused>", "Ice Magic (Enemy) <Unused>", "MISC: Hover Boots Glow", "Magic (Fire)", "MISC: Quarter Hearts", "Cane of Byrna (Beam)" /*, "MISC: Sideview Ladder", "MISC: Sideview Raft"*/
};

char *weapon_string[WPNCNT];

