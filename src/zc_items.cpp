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
//-------------------------------------------------------+

/**********************************/
/**********  Item Class  **********/
/**********************************/

#ifndef __GTHREAD_HIDE_WIN32API
#define __GTHREAD_HIDE_WIN32API 1
#endif                            //prevent indirectly including windows.h

#include "precompiled.h" //always first
#include "port/game/zc_rng.h"       // the game's random numbers (2.55/3.0: upstream's generators)

#include "zelda.h"
#include "guys.h"
#include "zdefs.h"
#include "maps.h"
#include <stdio.h>

extern sprite_list  guys;
extern sprite_list  items;

/*
  void movefairy(fix &x,fix &y,int misc) {
  return;
  }

  void killfairy(int misc) {
  return;
  }
  */
bool q30_quest_rule(int id);     // q30_triggers.cpp

bool addfairy(fix x, fix y, int misc3, int id)
{
    addenemy(x,y,eITEMFAIRY,id);
    ((enemy*)guys.spr(guys.Count()-1))->dstep=misc3;
    ((enemy*)guys.spr(guys.Count()-1))->step=(misc3/100.0);

    if(q30_quest_rule(273))     // 2.55/3.0, qr_FAIRYDIR: it sets off any way, not always up
        ((enemy*)guys.spr(guys.Count()-1))->dir = (unsigned)zc_game_rand() % 8;

    movefairy(x,y,id);
    return true;
}

bool can_drop(fix x, fix y)
{
    return !_walkflag(x,y+16,0);
}

int q30_items_end();     // q30_triggers.cpp: past 255 for a 2.55/3.0 quest with more items
bool q30_active();
bool q30_quest_rule(int id);     // q30_triggers.cpp

// 2.55/3.0: upstream 3.0's select_dropitem. Items the drop can't give (magic without magic, arrows without
// true arrows, and with qr_SMARTDROPS / qr_SMARTER_DROPS ones for a counter with no room) lose their chance,
// to the nothing chance under qr_SMARTDROPS_NOTHING; a set that can only give nothing draws no number. A
// fairy near another fairy drops nothing (unless qr_OLD_FAIRY_LIMIT). The quest's item ids past its last
// item add no chance, as below.
static int q30_select_dropitem(int item_set, int x, int y)
{
    const item_drop_object &ds = item_drop_sets[item_set];
    int chances[11] = {0};
    int total_chance = 0;

    for(int k = 0; k < 11; ++k)
    {
        int current_chance = ds.chance[k];

        if(!current_chance)
            continue;

        if(k > 0)
        {
            const int current_item = ds.item[k-1];

            if(current_item < 0 || current_item >= q30_items_end())
                continue;

            const itemdata &itm = itemsbuf[current_item];
            bool remove = false;

            if((!get_bit(quest_rules,qr_ENABLEMAGIC) || game->get_maxmagic() <= 0) && itm.family == itype_magic)
                remove = true;
            else if(!get_bit(quest_rules,qr_TRUEARROWS) && itm.family == itype_arrowammo)
                remove = true;
            else if(q30_quest_rule(171) && itm.amount > 0 && game->get_maxcounter(itm.count) == 0)                  // qr_SMARTDROPS
                remove = true;
            else if(q30_quest_rule(297) && itm.amount > 0 && game->get_counter(itm.count) >= game->get_maxcounter(itm.count))   // qr_SMARTER_DROPS
                remove = true;

            if(remove)
            {
                if(q30_quest_rule(587))     // qr_SMARTDROPS_NOTHING
                {
                    chances[0] += current_chance;
                    total_chance += current_chance;
                }

                current_chance = 0;
            }
        }

        chances[k] = current_chance;
        total_chance += current_chance;
    }

    if(total_chance <= chances[0])
        return -1;

    int rolled = zc_game_rand() % total_chance;
    int drop_item = -1;

    for(int k = 10; k > 0; --k)
    {
        if(chances[k])
        {
            if(rolled < chances[k])
            {
                drop_item = ds.item[k-1];
                break;
            }

            rolled -= chances[k];
        }
    }

    if(drop_item >= 0 && drop_item < q30_items_end() && itemsbuf[drop_item].family == itype_fairy && !q30_quest_rule(272))   // qr_OLD_FAIRY_LIMIT
    {
        for(int j = 0; j < items.Count(); ++j)
        {
            const int id = items.spr(j)->id;

            if(id >= 0 && id < q30_items_end() && itemsbuf[id].family == itype_fairy && ((abs(items.spr(j)->x - x) < 32) || (abs(items.spr(j)->y - y) < 32)))
            {
                drop_item = -1;
                break;
            }
        }
    }

    return drop_item;
}

int select_dropitem(int item_set, int x, int y)
{
    // A newer quest's combo or script can name any dropset, and its sets can hold item ids past
    // the quest's items: those draw nothing. Its items 256 and up drop as any other (itemsbuf has
    // room for them). (2.53 data is always in range: unchanged.)
    if(item_set < 0 || item_set >= MAXITEMDROPSETS)
        return -1;

    if(q30_active())
        return q30_select_dropitem(item_set, x, y);

    int total_chance=0;

    for(int k=0; k<11; ++k)
    {
        int current_chance=item_drop_sets[item_set].chance[k];

        if(k>0)
        {
            int current_item=item_drop_sets[item_set].item[k-1];

            if(current_item < 0 || current_item >= q30_items_end())
            {
                continue;   // (adds no chance)
            }

            if((!get_bit(quest_rules,qr_ENABLEMAGIC)||(game->get_maxmagic()<=0))&&(itemsbuf[current_item].family == itype_magic))
            {
                current_chance=0;
            }
            
            if((!get_bit(quest_rules,qr_TRUEARROWS))&&(itemsbuf[current_item].family == itype_arrowammo))
            {
                current_chance=0;
            }
        }
        
        total_chance+=current_chance;
    }
    
    if(total_chance==0)
        return -1;
        
    int item_chance=(zc_game_rand()%total_chance)+1;
    
    int drop_item=-1;
    
    for(int k=10; k>=0; --k)
    {
    
        int current_chance=item_drop_sets[item_set].chance[k];
        int current_item=(k==0 ? -1 : item_drop_sets[item_set].item[k-1]);

        if(current_item >= q30_items_end())
        {
            current_chance=0;   // (as the first loop: never drawn)
        }

        if((!get_bit(quest_rules,qr_ENABLEMAGIC)||(game->get_maxmagic()<=0))&&(current_item>=0&&itemsbuf[current_item].family == itype_magic))
        {
            current_chance=0;
        }
        
        if((!get_bit(quest_rules,qr_TRUEARROWS))&&(current_item>=0&&itemsbuf[current_item].family == itype_arrowammo))
        {
            current_chance=0;
        }
        
        if(current_chance>0&&item_chance<=current_chance)
        {
            drop_item=current_item;
            break;
        }
        else
        {
            item_chance-=current_chance;
        }
    }
    
    if(drop_item>=0 && itemsbuf[drop_item].family==itype_fairy)
    {
        for(int j=0; j<items.Count(); ++j)
        {
            if(items.spr(j)->id >= 0 && items.spr(j)->id < q30_items_end() && (itemsbuf[items.spr(j)->id].family==itype_fairy)&&((abs(items.spr(j)->x-x)<32)||(abs(items.spr(j)->y-y)<32)))
            {
                drop_item=-1;
                break;
            }
        }
    }
    
    return drop_item;
}

bool is_side_view()
{
    return (q30_sideview_gravity(tmpscr))!=0;
}
/*** end of sprite.cc ***/

