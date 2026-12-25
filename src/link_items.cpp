//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  link_items.cpp
//
//  Link's items: the A and B buttons, picking up, money and magic, the Triforce, and the game's end.
//  (part of link.cpp until X.18)
//
//--------------------------------------------------------

#include "link_local.h"

/************************************/
/********  More Items Code  *********/
/************************************/

// The following are only used for Link damage. Damage is in quarter hearts.
int enemy_dp(int index)
{
    return (((enemy*)guys.spr(index))->dp)*zc_ene_dmgmult();     // (upstream's game->get_ene_dmgmult())
}

int ewpn_dp(int index)
{
    return (((weapon*)Ewpns.spr(index))->power)*zc_ene_dmgmult();     // (upstream's game->get_ene_dmgmult())
}

int lwpn_dp(int index)
{
    return (((weapon*)Lwpns.spr(index))->power)*zc_ene_dmgmult();     // (upstream's game->get_ene_dmgmult())
}

bool checkmagiccost(int itemid)
{
    if(itemid < 0)
    {
        return false;
    }
    else if(!q30_bunny_allows(itemid))  // 2.55/3.0: a bunny can't use it (upstream pairs checkbunny with this)
    {
        return false;
    }
    else if(q30_active())   // 2.55/3.0: both of its costs, from any counters (upstream's checkmagiccost)
    {
        return q30_item_costs_payable(itemid);
    }
    else if(itemsbuf[itemid].flags & ITEM_RUPEE_MAGIC)
    {
	if (current_item_power(itype_wallet)) return true; //Infinite wallet.
        return (game->get_rupies()+game->get_drupy()>=itemsbuf[itemid].magic);
    }
    else if(get_bit(quest_rules,qr_ENABLEMAGIC))
    {
        return (((current_item_power(itype_magicring) > 0)
                 ? game->get_maxmagic()
                 : game->get_magic()+game->get_dmagic())>=itemsbuf[itemid].magic*game->get_magicdrainrate());
    }
    
    return 1;
}

void paymagiccost(int itemid, bool ignore_timer)
{
    if(itemid < 0)
        return;
        
    if(q30_active())    // 2.55/3.0: upstream's paymagiccost
    {
        q30_pay_item_costs(itemid, ignore_timer);
        return;
    }

    if(itemsbuf[itemid].magic <= 0)
        return;
        
    if(itemsbuf[itemid].flags & ITEM_RUPEE_MAGIC)
    {
	if (current_item_power(itype_wallet)) return; //Infinite wallet.
        game->change_drupy(-itemsbuf[itemid].magic);
        return;
    }
    
    if(current_item_power(itype_magicring) > 0)
        return;
        
    game->change_magic(-(itemsbuf[itemid].magic*game->get_magicdrainrate()));
}

int Bweapon(int pos)
{
    if(pos < 0 || current_subscreen_active == NULL)
    {
        return 0;
    }
    
    int p=-1;
    
    for(int i=0; current_subscreen_active->objects[i].type!=ssoNULL; ++i)
    {
        if(current_subscreen_active->objects[i].type==ssoCURRENTITEM && current_subscreen_active->objects[i].d3==pos)
        {
            p=i;
            break;
        }
    }
    
    if(p==-1)
    {
        return 0;
    }
    
    int actualItem = current_subscreen_active->objects[p].d8;
    //int familyCheck = actualItem ? itemsbuf[actualItem].family : current_subscreen_active->objects[p].d1
    int family = -1;
    bool bow = false;

    // 2.55/3.0: a slot for an item class 2.53 has no family for (the bug net, the Moon Pearl...
    // all kept as itype_misc) holds the item upstream's slot shows, used directly; 2.53's lookup
    // would hand over its best misc item instead, whichever class it is
    {
        extern bool q30_subscreen_item(const subscreen_object &o, int *id);
        int q30_id;

        if(!actualItem && current_subscreen_active->objects[p].d10 > 0 &&
           q30_subscreen_item(current_subscreen_active->objects[p], &q30_id))
        {
            directItem = q30_id;
            return q30_id < 0 ? 0 : q30_id;
        }
    }

    if(actualItem)
    {
        bool select = false;
        
        switch(itemsbuf[actualItem-1].family)
        {
        case itype_bomb:
            // 2.55/3.0: as the slot shows it (upstream's check_bomb: qr_NEVERDISABLEAMMOONSUBSCREEN,
            // the bag, then the bombs or the item's costs, then a remote bomb out)
            if(q30_active())
                select = q30_bomb_slot_usable(actualItem-1, false);
            else if((game->get_bombs() ||
                    // Remote Bombs: the bomb icon can still be used when an undetonated bomb is onscreen.
                    (actualItem-1>-1 && itemsbuf[actualItem-1].misc1==0 && Lwpns.idCount(wLitBomb)>0)) ||
                    current_item_power(itype_bombbag))
            {
                select=true;
            }
            
            break;
            
        case itype_bowandarrow:
        case itype_arrow:
            if(actualItem-1>-1 && current_item_id(itype_bow)>-1)
            {
                //bow=(current_subscreen_active->objects[p].d1==itype_bowandarrow);
                select=true;
            }
            
            break;
            
        case itype_letterpotion:
            /*if(current_item_id(itype_potion)>-1)
            {
              select=true;
            }
            else if(current_item_id(itype_letter)>-1)
            {
              select=true;
            }*/
            break;
            
        case itype_sbomb:
        {
            int bombbagid = current_item_id(itype_bombbag);

            if(q30_active())    // 2.55/3.0: upstream's check_sbomb, as for bombs above
                select = q30_bomb_slot_usable(actualItem-1, true);
            else if((game->get_sbombs() ||
                    // Remote Bombs: the bomb icon can still be used when an undetonated bomb is onscreen.
                    (actualItem-1>-1 && itemsbuf[actualItem-1].misc1==0 && Lwpns.idCount(wLitSBomb)>0)) ||
                    (current_item_power(itype_bombbag) && bombbagid>-1 && (itemsbuf[bombbagid].flags & ITEM_FLAG1)))
            {
                select=true;
            }
            
            break;
        }
        
        case itype_sword:
        {
            if(!get_bit(quest_rules,qr_SELECTAWPN))
                break;
                
            select=true;
        }
        break;
        
        default:
            select=true;
        }
        
        if(!item_disabled(actualItem-1) && game->get_item(actualItem-1) && select)
        {
            directItem = actualItem-1;
            
            if(directItem>-1 && itemsbuf[directItem].family == itype_arrow) bow=true;
            
            return actualItem-1+(bow?0xF000:0);
        }
        else return 0;
    }
    
    directItem = -1;
    
    switch(current_subscreen_active->objects[p].d1)
    {
    case itype_bomb:
    {
        int bombid = current_item_id(itype_bomb);

        if(q30_active())    // 2.55/3.0: upstream's check_bomb for the class (see above)
        {
            if(q30_bomb_slot_usable(-1, false))
                family=itype_bomb;
        }
        else if((game->get_bombs() ||
                // Remote Bombs: the bomb icon can still be used when an undetonated bomb is onscreen.
                (bombid>-1 && itemsbuf[bombid].misc1==0 && Lwpns.idCount(wLitBomb)>0)) ||
                current_item_power(itype_bombbag))
        {
            family=itype_bomb;
        }

        break;
    }
    
    case itype_bowandarrow:
    case itype_arrow:
        if(current_item_id(itype_bow)>-1 && current_item_id(itype_arrow)>-1)
        {
            bow=(current_subscreen_active->objects[p].d1==itype_bowandarrow);
            family=itype_arrow;
        }
        
        break;
        
    case itype_letterpotion:
        if(current_item_id(itype_potion)>-1)
        {
            family=itype_potion;
        }
        else if(current_item_id(itype_letter)>-1)
        {
            family=itype_letter;
        }
        
        break;
        
    case itype_sbomb:
    {
        int bombbagid = current_item_id(itype_bombbag);
        int sbombid = current_item_id(itype_sbomb);

        if(q30_active())    // 2.55/3.0: upstream's check_sbomb for the class
        {
            if(q30_bomb_slot_usable(-1, true))
                family=itype_sbomb;
        }
        else if((game->get_sbombs() ||
                // Remote Bombs: the bomb icon can still be used when an undetonated bomb is onscreen.
                (sbombid>-1 && itemsbuf[sbombid].misc1==0 && Lwpns.idCount(wLitSBomb)>0)) ||
                (current_item_power(itype_bombbag) && bombbagid>-1 && (itemsbuf[bombbagid].flags & ITEM_FLAG1)))
        {
            family=itype_sbomb;
        }
        
        break;
    }
    
    case itype_sword:
    {
        if(!get_bit(quest_rules,qr_SELECTAWPN))
            break;
            
        family=itype_sword;
    }
    break;
    
    default:
        family=current_subscreen_active->objects[p].d1;
    }
    
    if(family==-1)
        return 0;
        
    for(int j=0; j<q30_items_end(); j++)
    {
        // Find the item that matches this subscreen object.
        if(itemsbuf[j].family==family && j == current_item_id(family,false) && !item_disabled(j))
        {
            return j+(bow?0xF000:0);
        }
    }
    
    return 0;
}

void stopCaneOfByrna()
{
	for(int i=0; i<Lwpns.Count(); i++)
	{
		weapon *w = ((weapon*)Lwpns.spr(i));
		if(w->id==wCByrna)
			w->dead=1;
	}
}

//Check if there are no beams, kill sfx, and reset last_cane_of_byrna_item_id
void LinkClass::cleanupByrna()
{
	if ( last_cane_of_byrna_item_id > -1 )
	{
		//al_trace("Last cane id is: %d\n", last_cane_of_byrna_item_id);
		if ( !(Lwpns.idCount(wCByrna)) )
		{
			stop_sfx(itemsbuf[last_cane_of_byrna_item_id].usesound);
			q30_start_cooldown(last_cane_of_byrna_item_id);     // (2.55/3.0: as its beams end, upstream)
			last_cane_of_byrna_item_id = -1; 
		}
	}
}

// Used to find out if an item family is attached to one of the buttons currently pressed.
bool isWpnPressed(int wpn)
{
    if((wpn==getItemFamily(itemsbuf,Bwpn&0xFFF)) && DrunkcBbtn()) return true;
    
    if((wpn==getItemFamily(itemsbuf,Awpn&0xFFF)) && DrunkcAbtn()) return true;

    if(q30_use_x_button() && Xwpn > 0 && (wpn==getItemFamily(itemsbuf,Xwpn&0xFFF)) && cEx1btn()) return true;

    if(q30_use_y_button() && Ywpn > 0 && (wpn==getItemFamily(itemsbuf,Ywpn&0xFFF)) && cEx2btn()) return true;

    return false;
}

int getWpnPressed(int itype)
{
    if((itype==getItemFamily(itemsbuf,Bwpn&0xFFF)) && DrunkcBbtn()) return Bwpn;

    if((itype==getItemFamily(itemsbuf,Awpn&0xFFF)) && DrunkcAbtn()) return Awpn;

    if(q30_use_x_button() && Xwpn > 0 && (itype==getItemFamily(itemsbuf,Xwpn&0xFFF)) && cEx1btn()) return Xwpn;

    if(q30_use_y_button() && Ywpn > 0 && (itype==getItemFamily(itemsbuf,Ywpn&0xFFF)) && cEx2btn()) return Ywpn;

    return -1;
}

bool q30_old_subscreens();      // q255_basic.cpp
bool q30_sub_new_format();      // q30_scripts_subscr.h
bool q30_dmap_has_active_subscreen();
bool q30_old_btn_page();
int q30_old_btn_movepos(int dir, int start, int f1, int f2, int f3);
int q30_classic_movepos(int dir, int startp, int fp, int fp2, int fp3);   // (older subscreens)
int q30_old_btn_item(int pos);

// A 2.55/3.0 quest under qr_OLD_SUBSCR with the newer subscreens and an active subscreen on the
// dmap: its item buttons start, are checked and move as upstream's do, by movepos_legacy on the
// shown page (init_game, verifyWpn, selectNextBTNWpn), each keeping clear of the others' slots.
// Upstream sets and checks no button without an active subscreen.
bool q30_old_movepos_buttons()
{
    return q30_old_subscreens() && q30_sub_new_format() && q30_dmap_has_active_subscreen() && q30_old_btn_page();
}

// The other buttons' slots as upstream's checks keep clear of them (COND_AWPN, COND_XWPN,
// COND_YWPN): none for a button not in use. X's and Y's are read from the save, where they are
// kept (so the checks before init_game sets them see the save's, as upstream's).
static int q30_saved_extra_pos(bool x);

static int q30_old_cond_a()
{
    return get_bit(quest_rules,qr_SELECTAWPN) ? game->awpn : 0xFF;
}

static int q30_old_cond_x()
{
    return q30_use_x_button() ? q30_saved_extra_pos(true) : 0xFF;
}

static int q30_old_cond_y()
{
    return q30_use_y_button() ? q30_saved_extra_pos(false) : 0xFF;
}

// upstream's verifyWpn (dir SEL_VERIFY_RIGHT) and selectNextBTNWpn for one button under
// q30_old_movepos_buttons: its slot pos moves to the next slot f1-f3 don't hold (an empty one stays
// empty under qr_NO_BUTTON_VERIFY), and wpn and direct take that slot's item.
static void q30_old_btn_check(int dir, int &pos, int &wpn, int &direct, int f1, int f2, int f3)
{
    if(pos == 0xFF && q30_quest_rule(424))  // qr_NO_BUTTON_VERIFY: "intentional nothingness"
        return;

    pos = q30_old_btn_movepos(dir, pos, f1, f2, f3);
    wpn = pos == 0xFF ? 0 : q30_old_btn_item(pos);
    direct = pos == 0xFF ? -1 : directItem;
}

void selectNextAWpn(int type)
{
    if(!get_bit(quest_rules,qr_SELECTAWPN))
        return;

    if(q30_paged_buttons())     // 2.55/3.0, the newer subscreens: on A's own page
    {
        q30_btn_shift(Q30_BTN_A, type, false);
        return;
    }

    if(q30_old_movepos_buttons())
    {
        int pos = game->awpn;
        q30_old_btn_check(type, pos, Awpn, directItemA, game->bwpn, q30_old_cond_x(), q30_old_cond_y());
        game->awpn = pos;
        return;
    }

    int ret = selectWpn_new(type, game->awpn, game->bwpn);
    Awpn = Bweapon(ret);
    directItemA = directItem;
    game->awpn = ret;
}

void selectNextBWpn(int type)
{
    if(q30_paged_buttons())     // 2.55/3.0, the newer subscreens: on B's own page
    {
        q30_btn_shift(Q30_BTN_B, type, false);
        return;
    }

    if(q30_old_movepos_buttons())
    {
        int pos = game->bwpn;
        q30_old_btn_check(type, pos, Bwpn, directItemB, q30_old_cond_a(), q30_old_cond_x(), q30_old_cond_y());
        game->bwpn = pos;
        return;
    }

    int ret = selectWpn_new(type, game->bwpn, game->awpn);
    Bwpn = Bweapon(ret);
    directItemB = directItem;
    game->bwpn = ret;
}

static void q30_btn_verify(int b);

void verifyAWpn()
{
    if(q30_forced_awpn != -1)   // a script's Hero->ItemA (newer quests)
        return;

    if(!get_bit(quest_rules,qr_SELECTAWPN))
    {
        Awpn = selectSword();
        game->awpn = 0xFF;

        if(q30_paged_buttons())
            q30_btn[Q30_BTN_A] = 255;
    }
    else if(q30_paged_buttons())    // 2.55/3.0, the newer subscreens: on A's own page
        q30_btn_verify(Q30_BTN_A);
    else if(q30_old_movepos_buttons())
    {
        int pos = game->awpn;
        q30_old_btn_check(SEL_VERIFY_RIGHT, pos, Awpn, directItemA, game->bwpn, q30_old_cond_x(), q30_old_cond_y());
        game->awpn = pos;
    }
    else
    {
        // some newer quests let a button stay empty on purpose
        if(game->awpn == 255 && q30_quest_rule(424))
            return;

        game->awpn = selectWpn_new(SEL_VERIFY_RIGHT, game->awpn, game->bwpn);
        Awpn = Bweapon(game->awpn);
        directItemA = directItem;
    }
}

void verifyBWpn()
{
    if(q30_forced_bwpn != -1)   // a script's Hero->ItemB (newer quests)
        return;

    if(q30_paged_buttons())     // 2.55/3.0, the newer subscreens: on B's own page
    {
        q30_btn_verify(Q30_BTN_B);
        return;
    }

    if(q30_old_movepos_buttons())
    {
        int pos = game->bwpn;
        q30_old_btn_check(SEL_VERIFY_RIGHT, pos, Bwpn, directItemB, q30_old_cond_a(), q30_old_cond_x(), q30_old_cond_y());
        game->bwpn = pos;
        return;
    }

    if(game->bwpn == 255 && q30_quest_rule(424))
        return;

    game->bwpn = selectWpn_new(SEL_VERIFY_RIGHT, game->bwpn, game->awpn);
    Bwpn = Bweapon(game->bwpn);
    directItemB = directItem;
}

// ZC_Q30_BTNSEL=1 (2.55/3.0 quests): logs the active subscreen's item slots and each change of
// the A and B buttons' slots and items
void q30_btnsel_trace(const char *where)
{
    static const bool on = getenv("ZC_Q30_BTNSEL") != NULL;
    static const subscreen_group *dumped = NULL;
    static int last[4] = { -2, -2, -2, -2 };

    if(!on || !q30_active() || !game)
        return;

    if(!strcmp(where, "init_game"))     // each new game logs its slots and buttons again
    {
        dumped = NULL;
        last[0] = -2;
    }

    if(current_subscreen_active && dumped != current_subscreen_active)
    {
        dumped = current_subscreen_active;

        for(int i = 0; current_subscreen_active->objects[i].type != ssoNULL; ++i)
        {
            const subscreen_object &o = current_subscreen_active->objects[i];

            if(o.type == ssoCURRENTITEM)
                al_trace("q30 btnsel: slot object %d at %d,%d class %d item %d (owned %d) pos %d (up %d down %d left %d right %d) invisible %d\n",
                         i, o.x, o.y, o.d1, o.d8 - 1, o.d8 > 0 ? (int)game->get_item(o.d8 - 1) : -1, o.d3, o.d4, o.d5, o.d6, o.d7, o.d2);
        }

        for(int i = 0; current_subscreen_passive && current_subscreen_passive->objects[i].type != ssoNULL; ++i)
        {
            const subscreen_object &o = current_subscreen_passive->objects[i];

            if(o.type == ssoBUTTONITEM)
                al_trace("q30 btnsel: passive button item object %d at %d,%d button %d\n", i, o.x, o.y, o.d1);
        }

        for(int i = 0; i < q30_items_end(); ++i)
        {
            if(itemsbuf[i].family == itype_bomb || itemsbuf[i].family == itype_sbomb)
                al_trace("q30 btnsel: %s item %d owned %d level %d remote %d magic %d, cost counters %d %d (payable %d)\n",
                         itemsbuf[i].family == itype_bomb ? "bomb" : "super bomb", i, (int)game->get_item(i), itemsbuf[i].fam_type,
                         itemsbuf[i].misc1 == 0 ? 1 : 0, itemsbuf[i].magic, q30_item_cost_counter(i, 0), q30_item_cost_counter(i, 1),
                         q30_item_costs_payable(i) ? 1 : 0);
        }
    }

    const int now[4] = { game->awpn, game->bwpn, Awpn, Bwpn };
    static int last_slots[4] = { -2, -2, -2, -2 };     // (newer subscreens: the slots by page)
    static int last_xy[4] = { -2, -2, -2, -2 };        // (X and Y: pos and item)
    const int xy[4] = { q30_xpos, q30_ypos, Xwpn, Ywpn };
    const bool paged = q30_paged_buttons();

    if(memcmp(now, last, sizeof(now)) || (paged && memcmp(q30_btn, last_slots, sizeof(last_slots))) || memcmp(xy, last_xy, sizeof(xy)))
    {
        memcpy(last, now, sizeof(now));
        memcpy(last_slots, q30_btn, sizeof(last_slots));
        memcpy(last_xy, xy, sizeof(xy));
        al_trace("q30 btnsel: %s frame %d: A pos %d item %d, B pos %d item %d (forced %d %d; bombs %d, super bombs %d)\n", where, frame,
                 game->awpn, Awpn, game->bwpn, Bwpn, q30_forced_awpn, q30_forced_bwpn, game->get_bombs(), game->get_sbombs());

        if(paged)
            al_trace("q30 btnsel: slots by page A 0x%04x B 0x%04x X 0x%04x Y 0x%04x (X item %d, Y item %d)\n", q30_btn[0], q30_btn[1],
                     q30_btn[2], q30_btn[3], Xwpn, Ywpn);
        else if(q30_use_x_button() || q30_use_y_button())
            al_trace("q30 btnsel: X pos %d item %d, Y pos %d item %d\n", q30_xpos, Xwpn, q30_ypos, Ywpn);
    }
}

void verifyBothWeapons()
{
    verifyAWpn();
    verifyBWpn();
    q30_verify_extra_buttons();
    q30_btnsel_trace("verify");
}

// gamedata's set_counter and change_counter, in a 2.55/3.0 quest: upstream's flush the item cache
// (flushItemCache(true)), which checks the buttons' items again, so a bomb slot that needs bombs
// is chosen as they come (a cheat, a script, a pickup) and left as the last one goes. Only while
// a game is being played, with its subscreen loaded (upstream's verify needs an active subscreen),
// under qr_OLD_SUBSCR or with the newer subscreens, whose buttons are checked each on its own page
// (q30_btn).
void q30_counter_changed()
{
    void q30_flush_item_cost_cache();   // zc_sys.cpp

    if(q30_active())
        q30_flush_item_cost_cache();

    if(!(q30_old_subscreens() || q30_paged_buttons()) || !game || !Playing || !current_subscreen_active)
        return;

    verifyBothWeapons();
}

// put_passive_subscr, as it draws subscreen g, with the newer subscreens (also under qr_OLD_SUBSCR):
// upstream checks the buttons' items again whenever it draws a button item (SW_ButtonItem::draw,
// in play and from replay version 19), so in effect every frame the passive subscreen shows one.
// An empty button is filled that way, the moment an item it can hold turns up (rule 424 aside).
// A 2.55 quest whose subscreens are in 2.53's format is no exception: upstream reads them into its
// newer subscreens, button items and all (a new game's B, put on the first slot, moves on to an
// item the first frame).
bool q30_sub_object_shown(const subscreen_group *g, int i);    // q30_scripts_subscr.h

void q30_button_items_drawn(const subscreen_group *g)
{
    const bool newer = q30_paged_buttons() || q30_old_movepos_buttons();

    if(!(newer || (q30_active() && current_subscreen_active)) || !g || !show_subscreen_items || !game || !Playing)
        return;

    for(int i = 0; i < MAXSUBSCREENITEMS && g->objects[i].type != ssoNULL; ++i)
    {
        const subscreen_object &o = g->objects[i];

        if(o.type == ssoBUTTONITEM && o.d1 >= 0 && o.d1 < 4 && q30_sub_object_shown(g, i))
        {
            verifyBothWeapons();
            return;
        }
    }
}

// ---- the X and Y item buttons of newer quests ----------------------------------------------------
// Their subscreen positions live in two spare generic slots of the save, which 2.53 never uses.
enum { Q30_QR_SET_X_ITEMS = 216, Q30_QR_SET_Y_ITEMS = 226, Q30_GEN_XPOS = 254, Q30_GEN_YPOS = 255, Q30_NO_POS = 255 };

int Xwpn = 0, Ywpn = 0, directItemX = -1, directItemY = -1, q30_xpos = Q30_NO_POS, q30_ypos = Q30_NO_POS;

bool q30_use_x_button()
{
    return q30_quest_rule(Q30_QR_SET_X_ITEMS);
}

bool q30_use_y_button()
{
    return q30_quest_rule(Q30_QR_SET_Y_ITEMS);
}

static int q30_saved_extra_pos(bool x)
{
    return (game->get_generic(x ? Q30_GEN_XPOS : Q30_GEN_YPOS) + 255) & 0xFF;
}

static void q30_store_extra_buttons()
{
    // stored one higher, so a save that has never held them reads as empty
    game->set_generic((byte)(q30_xpos + 1), Q30_GEN_XPOS);
    game->set_generic((byte)(q30_ypos + 1), Q30_GEN_YPOS);
}

// ---- 2.55/3.0 with the newer subscreens: the item buttons' slots by page -------------------------
// Upstream (without qr_OLD_SUBSCR) keeps each item button as a slot of the active subscreen,
// pos << 8 | page with page 255 for none (game->awpn..ywpn), and checks and moves each one on its
// own page (hero.cpp verifyWpn, selectNextBTNWpn, deselectbombsWPN). q30_btn holds them for A, B,
// X and Y; game->awpn, game->bwpn, q30_xpos and q30_ypos keep the pos alone (255 for none), as
// 2.53's save and the code that knows one page read them. They are kept with the game's states
// (q30_triggers.cpp), 2.53's save having no room for the page. 2.53 quests, and newer ones under
// qr_OLD_SUBSCR, never use them.
int q30_btn[4] = { 255, 255, 255, 255 };
static int q30_forced_xwpn = -1, q30_forced_ywpn = -1;  // a script's X or Y item (q30_set_button_item)

bool q30_passive_on_top();      // q255_basic.cpp: a 2.55/3.0 quest with the newer subscreens
bool q30_sub_new_format();      // q30_scripts_subscr.h
int q30_btn_pages();
int q30_btn_curpage();
int q30_btn_default(int b);
int q30_btn_item(int w);
bool q30_btn_move(int dir, int &w, int f1, int f2, int f3, int &item, bool deselect);
bool q30_saved_button_slots(int w[4]);  // q30_triggers.cpp
void q30_restore_buttons();

bool q30_paged_buttons()
{
    return q30_active() && q30_passive_on_top() && q30_sub_new_format();
}

// Button b takes slot w (and the pos alone where 2.53 keeps it).
static void q30_btn_put(int b, int w)
{
    w &= 0xFFFF;
    q30_btn[b] = w;
    const int pos = (w & 0xFF) == 0xFF ? 255 : (w >> 8) & 0xFF;

    switch(b)
    {
    case Q30_BTN_A: game->awpn = pos; break;
    case Q30_BTN_B: game->bwpn = pos; break;
    case Q30_BTN_X: q30_xpos = pos; q30_store_extra_buttons(); break;
    case Q30_BTN_Y: q30_ypos = pos; q30_store_extra_buttons(); break;
    }
}

// Button b shows item (Bweapon's form), directItem the one it uses directly.
static void q30_btn_take_item(int b, int item)
{
    switch(b)
    {
    case Q30_BTN_A: Awpn = item; directItemA = directItem; break;
    case Q30_BTN_B: Bwpn = item; directItemB = directItem; break;
    case Q30_BTN_X: Xwpn = item; directItemX = directItem; break;
    case Q30_BTN_Y: Ywpn = item; directItemY = directItem; break;
    }
}

// Upstream's COND_AWPN..COND_YWPN: a button's slot, as the others see it (A only with
// qr_SELECTAWPN, X and Y only when the quest uses them).
static int q30_btn_cond(int b)
{
    switch(b)
    {
    case Q30_BTN_A: return get_bit(quest_rules,qr_SELECTAWPN) ? q30_btn[Q30_BTN_A] : 255;
    case Q30_BTN_B: return q30_btn[Q30_BTN_B];
    case Q30_BTN_X: return q30_use_x_button() ? q30_btn[Q30_BTN_X] : 255;
    default:        return q30_use_y_button() ? q30_btn[Q30_BTN_Y] : 255;
    }
}

// The buttons each one may not take (upstream passes them in this order).
static const int q30_btn_others[4][3] =
{
    { Q30_BTN_B, Q30_BTN_X, Q30_BTN_Y },    // A
    { Q30_BTN_A, Q30_BTN_X, Q30_BTN_Y },    // B
    { Q30_BTN_B, Q30_BTN_A, Q30_BTN_Y },    // X
    { Q30_BTN_B, Q30_BTN_X, Q30_BTN_A }     // Y
};

// Button b moves dir on its own page (verify: SEL_VERIFY_RIGHT; deselect: upstream's
// deselectbombsWPN). Only while a game is being played, its buttons set up (init_game).
static void q30_btn_move_one(int b, int dir, bool deselect)
{
    if(!Playing || !game)
        return;

    int w = q30_btn[b], item = 0;
    const int *o = q30_btn_others[b];
    const bool moved = q30_btn_move(dir, w, q30_btn_cond(o[0]), q30_btn_cond(o[1]), q30_btn_cond(o[2]), item, deselect);

    static const bool trace = getenv("ZC_Q30_BTNSEL") != NULL;     // diagnostics only
    if(trace && w != q30_btn[b])
        al_trace("q30 btnsel: button %d dir %d moves from slot 0x%04x to 0x%04x (item %d; others 0x%04x 0x%04x 0x%04x; page %d of %d)\n", b, dir,
                 q30_btn[b], w, item, q30_btn_cond(o[0]), q30_btn_cond(o[1]), q30_btn_cond(o[2]), q30_btn_curpage(), q30_btn_pages());

    if(w != q30_btn[b])
        q30_btn_put(b, w);

    if(moved)
        q30_btn_take_item(b, item);
}

static void q30_btn_verify(int b)
{
    q30_btn_move_one(b, SEL_VERIFY_RIGHT, false);
}

void q30_btn_shift(int b, int dir, bool deselect)
{
    q30_btn_move_one(b, dir, deselect);
}

// The subscreen loop (dosubscr): button b takes button from's slot, or slot pos of the page shown
// (255: none). Set from the subscreen, A or B no longer holds a script's item (upstream clears
// forced_awpn / forced_bwpn there).
void q30_btn_copy(int b, int from)
{
    if(q30_paged_buttons())
        q30_btn_put(b, q30_btn[from]);
}

void q30_btn_here(int b, int pos)
{
    // (upstream clears forced_awpn..forced_ywpn for whatever subscreen sets the button; the
    // buttons' checks run each frame for every 2.55/3.0 quest. 2.53 quests force none.)
    if(b == Q30_BTN_A)
        q30_forced_awpn = -1;
    else if(b == Q30_BTN_B)
        q30_forced_bwpn = -1;
    else if(b == Q30_BTN_X)
        q30_forced_xwpn = -1;
    else
        q30_forced_ywpn = -1;

    if(!q30_paged_buttons())
        return;

    q30_btn_put(b, (pos < 0 || pos >= 255) ? 255 : (pos << 8) | q30_btn_curpage());
}

// init_game (upstream's): a new game's buttons start on the active subscreen's default slots; a
// loaded one's where its save had them (a save from before the pages were kept: its slots on
// the first page, as upstream reads a save from before pages, and the items kept with the
// states). Each button shows what its slot holds now, with no search for another: A is the
// sword without qr_SELECTAWPN, and an empty default stays empty. The checks that follow
// (verifyBothWeapons) move them as upstream's do.
void q30_init_paged_buttons(bool firstplay)
{
    int w[4];
    bool old_save = false;

    q30_forced_awpn = q30_forced_bwpn = q30_forced_xwpn = q30_forced_ywpn = -1;

    if(firstplay)
    {
        for(int b = 0; b < 4; ++b)
            w[b] = q30_btn_default(b);
    }
    else if(!q30_saved_button_slots(w))
    {
        const int pos[4] =
        {
            game->awpn, game->bwpn, (game->get_generic(Q30_GEN_XPOS) + 255) & 0xFF, (game->get_generic(Q30_GEN_YPOS) + 255) & 0xFF
        };

        for(int b = 0; b < 4; ++b)
            w[b] = pos[b] == 255 ? 255 : pos[b] << 8;

        old_save = true;
    }

    if(getenv("ZC_Q30_BTNSEL"))     // diagnostics only
        al_trace("q30 btnsel: init, %s: slots 0x%04x 0x%04x 0x%04x 0x%04x\n", firstplay ? "new game (defaults)" :
                 old_save ? "loaded, no slots kept (older save)" : "loaded, slots kept", w[0], w[1], w[2], w[3]);

    for(int b = 0; b < 4; ++b)
        q30_btn_put(b, w[b]);

    if(get_bit(quest_rules,qr_SELECTAWPN))
        q30_btn_take_item(Q30_BTN_A, q30_btn_item(w[Q30_BTN_A]));
    else
    {
        directItem = -1;
        directItemA = -1;
        Awpn = selectSword();
    }

    for(int b = Q30_BTN_B; b <= Q30_BTN_Y; ++b)
        q30_btn_take_item(b, q30_btn_item(w[b]));

    if(old_save)
        q30_restore_buttons();
}

// With the newer subscreens a script's X or Y item holds until the subscreen sets the button
// (upstream's forced_xwpn / forced_ywpn: the checks leave it alone), and the button takes the
// slot holding it, on any page, none if no slot does (get_page_pos).
// A script put item 0 on button A, B, X, Y (the buttons hold 0 when empty too; upstream's empty is -1).
bool q30_btn_item0[4] = { false, false, false, false };

void q30_set_button_item(bool x, int wpn)
{
    // (as upstream's Hero->ItemX / ItemY, 10fb133b6: neither -1 nor an item is refused; -1
    // empties the button, which holds 0 then, as A and B do; an item newly put there is enabled)
    if(wpn < -1 || wpn >= q30_items_end())
    {
        al_trace("Tried to write an invalid item ID to Hero->Item%c: %d\n", x ? 'X' : 'Y', wpn);
        return;
    }

    const bool changed = (x ? Xwpn : Ywpn) != wpn || (wpn == 0 && !q30_btn_item0[x ? 2 : 3]);

    if(wpn >= 0 && wpn < MAXITEMS && changed)  // (items_off holds 2.53's 256)
        game->items_off[wpn] = 0;

    (x ? Xwpn : Ywpn) = wpn < 0 ? 0 : wpn;
    q30_btn_item0[x ? 2 : 3] = wpn == 0;
    (x ? directItemX : directItemY) = wpn < 0 ? -1 : wpn;

    if(q30_paged_buttons())
    {
        int q30_btn_find_item(int id);  // q30_scripts_subscr.h
        const int keep = directItem;

        if(wpn >= 0)
            q30_btn_put(x ? Q30_BTN_X : Q30_BTN_Y, q30_btn_find_item(wpn));

        directItem = keep;
        (x ? q30_forced_xwpn : q30_forced_ywpn) = wpn >= 0 ? wpn : -1;
    }
    else if(changed)    // (any subscreen: the buttons' checks leave a script's item alone, as upstream's)
    {
        (x ? q30_forced_xwpn : q30_forced_ywpn) = wpn >= 0 ? wpn : -1;

        // the slot holding it, else none (upstream's get_page_pos, as q30_set_ab_item does), so
        // the other buttons' checks aren't kept off the slot it had
        if(wpn >= 0 && current_subscreen_active && q30_active())
        {
            const int keep = directItem;
            int found = Q30_NO_POS;

            for(int pos = 0; wpn > 0 && pos < 0xFF; ++pos)
            {
                if(Bweapon(pos) == wpn)
                {
                    found = pos;
                    break;
                }
            }

            (x ? q30_xpos : q30_ypos) = found;
            q30_store_extra_buttons();
            directItem = keep;
        }
    }
}

// upstream's item downgrade: a button holding the item is checked again, forced or not
void q30_unforce_extra_buttons(int itemid)
{
    if(q30_forced_xwpn != -1 && Xwpn == itemid)
        q30_forced_xwpn = -1;

    if(q30_forced_ywpn != -1 && Ywpn == itemid)
        q30_forced_ywpn = -1;
}

// 2.55/3.0 scripts: Hero->ItemA / ItemB put an item on the button whether Link owns it or not
// (upstream's forced_awpn / forced_bwpn). The button keeps it until the item is lost: verifyAWpn
// and verifyBWpn leave a forced button alone. -1 when nothing is forced (always, for 2.53 quests).
int q30_forced_awpn = -1, q30_forced_bwpn = -1;

void q30_set_ab_item(bool a, int val)
{
    if(val < -1 || val >= q30_items_end())
    {
        al_trace("Tried to write an invalid item ID to Hero->Item%c: %d\n", a ? 'A' : 'B', val);
        return;
    }

    // (upstream: the item already on the button changes nothing but the direct item; the button
    // isn't forced then, and its subscreen checks go on moving it)
    const int held = a ? Awpn : Bwpn;

    if((held == 0 && !q30_btn_item0[a ? 0 : 1] ? -1 : held) == val)
    {
        (a ? directItemA : directItemB) = val;
        return;
    }

    (a ? Awpn : Bwpn) = val < 0 ? 0 : val;
    q30_btn_item0[a ? 0 : 1] = val == 0;

    // the subscreen slot that holds it, if one does (upstream's get_page_pos); with the newer
    // subscreens on any page, and none if no slot does
    if(val >= 0 && q30_paged_buttons())
    {
        int q30_btn_find_item(int id);  // q30_scripts_subscr.h
        const int keep = directItem;
        q30_btn_put(a ? Q30_BTN_A : Q30_BTN_B, q30_btn_find_item(val));
        directItem = keep;
    }
    else if(val >= 0 && current_subscreen_active)
    {
        // (upstream's get_page_pos: a slot holding that item, else none; an empty slot, whose
        // Bweapon is 0 here, never holds item 0)
        const int keep = directItem;
        int found = 255;

        for(int pos = 0; val > 0 && pos < 0xFF; ++pos)
        {
            if(Bweapon(pos) == val)
            {
                found = pos;
                break;
            }
        }

        (a ? game->awpn : game->bwpn) = found;
        directItem = keep;
    }

    if(val >= 0 && val < MAXITEMS)  // (items_off holds 2.53's 256; items past it aren't in it)
        game->items_off[val] = 0;

    (a ? q30_forced_awpn : q30_forced_bwpn) = val;
    (a ? directItemA : directItemB) = val;
}

// Hero->SetItemSlot(item, slot, force) in 2.55/3.0 scripts (upstream's SETITEMSLOT): the item goes
// on button slot (0 B, 1 A, 2 X, 3 Y) forced, the button keeping no subscreen slot. force is
// upstream's flags: 1 only an item Link has, 2 A only under qr_SELECTAWPN; others do nothing.
// (As upstream, Y's unconditional form sets the X button's direct item.)
// cont_game (2.55/3.0): upstream's continue empties the buttons (init_game_vars) and only those the
// subscreen fills come back (verifyBWpn and the rest); one a script forced stays empty, as its
// forced item makes those checks leave it alone.
void q30_continue_buttons()
{
    if(!q30_active())
        return;

    if(q30_forced_bwpn != -1)
    {
        Bwpn = 0;
        directItemB = -1;
        q30_btn_item0[1] = false;
    }

    if(q30_forced_awpn != -1)
    {
        Awpn = 0;
        directItemA = -1;
        q30_btn_item0[0] = false;
    }
}

void q30_set_item_slot(int itm, int slot, int force)
{
    if(force < 0 || force > 3)
        return;

    if((force & 1) && !(itm >= 0 && game->get_item(itm)))
        return;

    if(slot == 1 && (force & 2) && !get_bit(quest_rules, qr_SELECTAWPN))
        return;

    if(itm > -1 && itm < MAXITEMS)  // (items_off holds 2.53's 256)
        game->items_off[itm] = 0;

    static const int btn[4] = { Q30_BTN_B, Q30_BTN_A, Q30_BTN_X, Q30_BTN_Y };

    if(slot < 0 || slot > 3)
        return;

    if(q30_paged_buttons())
        q30_btn_put(btn[slot], 255);

    switch(slot)
    {
    case 0: Bwpn = itm < 0 ? 0 : itm; game->bwpn = 255; q30_forced_bwpn = itm; directItemB = itm; break;
    case 1: Awpn = itm < 0 ? 0 : itm; game->awpn = 255; q30_forced_awpn = itm; directItemA = itm; break;
    case 2: Xwpn = itm; q30_xpos = 255; q30_store_extra_buttons(); q30_forced_xwpn = itm; directItemX = itm; break;
    case 3: Ywpn = itm; q30_ypos = 255; q30_store_extra_buttons(); q30_forced_ywpn = itm; directItemY = itm; break;
    }
}

// A script's Hero->Equipment (upstream's LINKEQUIP), with the newer subscreens: the two items go
// on A and B forced, as Hero->ItemA and ItemB put them, and neither button keeps a slot. False
// for other quests, which keep 2.53's (each item id taken as a slot too).
bool q30_set_equipment(int seta, int setb)
{
    if(!q30_paged_buttons())
        return false;

    Awpn = seta;
    q30_btn_put(Q30_BTN_A, 255);
    q30_forced_awpn = seta;
    game->items_off[seta] = 0;
    directItemA = seta;

    Bwpn = setb;
    q30_btn_put(Q30_BTN_B, 255);
    q30_forced_bwpn = setb;
    game->items_off[setb] = 0;
    directItemB = setb;
    return true;
}

void q30_set_button_slot(bool x, int wpn, int pos, int direct, int slot)
{
    (x ? Xwpn : Ywpn) = wpn;
    (x ? q30_xpos : q30_ypos) = pos;
    (x ? directItemX : directItemY) = direct;
    q30_store_extra_buttons();

    // (newer subscreens: the slot by page, as given, or pos on the page shown)
    if(slot < 0)
        q30_btn_here(x ? Q30_BTN_X : Q30_BTN_Y, pos);
    else if(q30_paged_buttons())
        q30_btn_put(x ? Q30_BTN_X : Q30_BTN_Y, slot);
}

// An item that is gone or upgraded takes the button's slot with it, as the other two buttons do.
// (With the newer subscreens each moves on its own page as upstream's verifyXWpn/verifyYWpn.)
void q30_verify_extra_buttons()
{
    if(!q30_use_x_button() && !q30_use_y_button())
        return;

    if(q30_paged_buttons())
    {
        if(q30_use_x_button() && q30_forced_xwpn == -1)
            q30_btn_verify(Q30_BTN_X);

        if(q30_use_y_button() && q30_forced_ywpn == -1)
            q30_btn_verify(Q30_BTN_Y);

        return;
    }

    if(q30_old_movepos_buttons())   // (upstream's verifyXWpn, verifyYWpn)
    {
        // the save's slots (before init_game sets them, as upstream's game->xwpn and ywpn); each
        // is kept there at once, for the next check to keep clear of
        q30_xpos = q30_saved_extra_pos(true);
        q30_ypos = q30_saved_extra_pos(false);

        if(q30_use_x_button() && q30_forced_xwpn == -1)
        {
            q30_old_btn_check(SEL_VERIFY_RIGHT, q30_xpos, Xwpn, directItemX, game->bwpn, q30_old_cond_a(), q30_old_cond_y());
            q30_store_extra_buttons();
        }

        if(q30_use_y_button() && q30_forced_ywpn == -1)
        {
            q30_old_btn_check(SEL_VERIFY_RIGHT, q30_ypos, Ywpn, directItemY, game->bwpn, q30_old_cond_x(), q30_old_cond_a());
            q30_store_extra_buttons();
        }

        return;
    }

    // 2.55/3.0 older subscreens (read before SUBS version 8), which upstream makes a page: X and Y
    // are checked as A and B are (verifyXWpn, verifyYWpn): a button with no slot takes the next
    // item to the right, unless qr_NO_BUTTON_VERIFY keeps it empty, and one whose item is gone
    // moves on, never onto another button's slot.
    if(q30_active() && !q30_sub_new_format() && current_subscreen_active)
    {
        const int cond_a = get_bit(quest_rules,qr_SELECTAWPN) ? game->awpn : 0xFF;

        if(q30_use_x_button() && q30_forced_xwpn == -1)
        {
            if(!(q30_xpos == Q30_NO_POS && q30_quest_rule(424)))
                q30_xpos = q30_classic_movepos(SEL_VERIFY_RIGHT, q30_xpos, game->bwpn, cond_a, q30_use_y_button() ? q30_ypos : 0xFF);

            Xwpn = q30_xpos == Q30_NO_POS ? 0 : Bweapon(q30_xpos);
            directItemX = q30_xpos == Q30_NO_POS ? -1 : directItem;
        }

        if(q30_use_y_button() && q30_forced_ywpn == -1)
        {
            if(!(q30_ypos == Q30_NO_POS && q30_quest_rule(424)))
                q30_ypos = q30_classic_movepos(SEL_VERIFY_RIGHT, q30_ypos, game->bwpn, q30_use_x_button() ? q30_xpos : 0xFF, cond_a);

            Ywpn = q30_ypos == Q30_NO_POS ? 0 : Bweapon(q30_ypos);
            directItemY = q30_ypos == Q30_NO_POS ? -1 : directItem;
        }

        q30_store_extra_buttons();
        return;
    }

    if(q30_xpos != Q30_NO_POS)
    {
        Xwpn = Bweapon(q30_xpos);
        directItemX = directItem;
    }

    if(q30_ypos != Q30_NO_POS)
    {
        Ywpn = Bweapon(q30_ypos);
        directItemY = directItem;
    }
}

// init_game: the X and Y buttons (2.55/3.0, the quest rules that use them) take the save's slots.
// (Under q30_old_movepos_buttons, q30_old_init_buttons sets all four instead.)
void q30_load_extra_buttons()
{
    q30_forced_awpn = q30_forced_bwpn = q30_forced_xwpn = q30_forced_ywpn = -1;
    Xwpn = Ywpn = 0;
    directItemX = directItemY = -1;
    q30_xpos = q30_ypos = Q30_NO_POS;

    if(!q30_use_x_button() && !q30_use_y_button())
        return;

    q30_xpos = (game->get_generic(Q30_GEN_XPOS) + 255) & 0xFF;
    q30_ypos = (game->get_generic(Q30_GEN_YPOS) + 255) & 0xFF;

    const int keep = directItem;    // (init_game reads B's directItem after this)
    q30_verify_extra_buttons();
    directItem = keep;
}

// init_game under q30_old_movepos_buttons (upstream's, with qr_OLD_SUBSCR): each button starts on
// its saved slot (a new game's on none) or the next slot movepos_legacy finds that the buttons set
// before it don't hold; without the X and Y buttons, B takes A's slot when it finds none. Nothing is
// checked yet, so a button left on none shows slot 0's item until it is (upstream's
// get_item_pos(0xFF >> 8)).
void q30_old_init_buttons(bool firstplay, bool usesaved)
{
    const bool use_x = q30_use_x_button(), use_y = q30_use_y_button(), sel_a = get_bit(quest_rules, qr_SELECTAWPN) != 0;
    const int sa = usesaved ? game->awpn : 0xFF, sb = usesaved ? game->bwpn : 0xFF;
    // (a new game's X and Y are on none first, whatever the checks before this did; init_game
    // sets its A and B so)
    const int sx = usesaved && !firstplay ? q30_saved_extra_pos(true) : 0xFF;
    const int sy = usesaved && !firstplay ? q30_saved_extra_pos(false) : 0xFF;
    int apos = 0xFF, bpos;

    q30_forced_awpn = q30_forced_bwpn = q30_forced_xwpn = q30_forced_ywpn = -1;
    Xwpn = Ywpn = 0;
    directItemX = directItemY = -1;
    q30_xpos = q30_ypos = Q30_NO_POS;

    if(sel_a)
        apos = q30_old_btn_movepos(SEL_VERIFY_RIGHT, sa, 0xFF, 0xFF, 0xFF);

    bpos = q30_old_btn_movepos(SEL_VERIFY_RIGHT, sb, apos, 0xFF, 0xFF);

    if(use_x || use_y)
    {
        if(use_x)
            q30_xpos = q30_old_btn_movepos(SEL_VERIFY_RIGHT, sx, apos, bpos, 0xFF);

        if(use_y)
            q30_ypos = q30_old_btn_movepos(SEL_VERIFY_RIGHT, sy, apos, bpos, q30_xpos);
    }
    else if(sel_a && bpos == 0xFF)
    {
        bpos = apos;
        apos = 0xFF;
    }

    if(sel_a)
    {
        Awpn = q30_old_btn_item(apos == 0xFF ? 0 : apos);
        directItemA = directItem;
    }
    else
    {
        directItem = -1;
        directItemA = -1;
        Awpn = selectSword();
    }

    game->awpn = apos;
    game->bwpn = bpos;

    if(use_x)
    {
        Xwpn = q30_old_btn_item(q30_xpos == 0xFF ? 0 : q30_xpos);
        directItemX = directItem;
    }

    if(use_y)
    {
        Ywpn = q30_old_btn_item(q30_ypos == 0xFF ? 0 : q30_ypos);
        directItemY = directItem;
    }

    if(use_x || use_y)
        q30_store_extra_buttons();

    Bwpn = q30_old_btn_item(bpos == 0xFF ? 0 : bpos);
    directItemB = directItem;

    if(getenv("ZC_Q30_BTNSEL"))     // diagnostics only
        al_trace("q30 btnsel: old init (dmap %d active subscreen %d): A pos %d, B pos %d, X pos %d, Y pos %d\n",
                 get_currdmap(), (int)DMaps[get_currdmap()].active_subscreen, game->awpn, game->bwpn, q30_xpos, q30_ypos);
}

void q30_select_next_button_item(bool x, int type)
{
    if(!(x ? q30_use_x_button() : q30_use_y_button()))
        return;

    if(q30_paged_buttons())     // (newer subscreens: on its own page, upstream's selectNextXWpn)
    {
        q30_btn_shift(x ? Q30_BTN_X : Q30_BTN_Y, type, false);
        return;
    }

    if(q30_old_movepos_buttons())   // (upstream's selectNextXWpn, selectNextYWpn)
    {
        q30_xpos = q30_saved_extra_pos(true);
        q30_ypos = q30_saved_extra_pos(false);

        if(x)
            q30_old_btn_check(type, q30_xpos, Xwpn, directItemX, game->bwpn, q30_old_cond_a(), q30_old_cond_y());
        else
            q30_old_btn_check(type, q30_ypos, Ywpn, directItemY, game->bwpn, q30_old_cond_x(), q30_old_cond_a());

        q30_store_extra_buttons();
        return;
    }

    const int ret = selectWpn_new(type, x ? q30_xpos : q30_ypos, game->bwpn);
    q30_set_button_slot(x, Bweapon(ret), ret, directItem);
}

bool q30_sub_object_shown(const subscreen_group *g, int i);    // q30_scripts_subscr.h

int selectWpn_new(int type, int startpos, int forbiddenpos, bool any_stop)
{
    //what will be returned when all else fails.
    //don't return the forbiddenpos... no matter what -DD
    
    int failpos(0);
    
    if(startpos == forbiddenpos)
        failpos = 0xFF;
    else failpos = startpos;
    
    // verify startpos
    if(startpos < 0 || startpos >= 0xFF)
        startpos = 0;
        
    if(current_subscreen_active == NULL)
        return failpos;
        
    if(type==SEL_VERIFY_RIGHT || type==SEL_VERIFY_LEFT)
    {
        int wpn = Bweapon(startpos);
        
        if(wpn != 0 && startpos != forbiddenpos)
        {
            return startpos;
        }
    }
    
    int p=-1;
    int curpos = startpos;
    int firstValidPos=-1;
    
    for(int i=0; current_subscreen_active->objects[i].type!=ssoNULL; ++i)
    {
        if(current_subscreen_active->objects[i].type==ssoCURRENTITEM)
        {
            if(firstValidPos==-1 && current_subscreen_active->objects[i].d3>=0)
            {
                firstValidPos=i;
            }
            
            if(current_subscreen_active->objects[i].d3==curpos)
            {
                p=i;
                break;
            }
        }
    }
    
    if(p == -1)
    {
        //can't find the current position
        // Switch to a valid weapon if there is one; otherwise,
        // the selector can simply disappear
        if(firstValidPos>=0)
        {
            return current_subscreen_active->objects[firstValidPos].d3;
        }
        //FAILURE
        else
        {
            return failpos;
        }
    }
    
    //remember we've been here
    set<int> oldPositions;
    oldPositions.insert(curpos);
    
    //1. Perform any shifts required by the above
    //2. If that's not possible, go to position 1 and reset the b weapon.
    //2a.  -if we arrive at a position we've already visited, give up and stay there
    //3. Get the weapon at the new slot
    //4. If it's not possible, go to step 1.
    
    for(;;)
    {
        //shift
        switch(type)
        {
        case SEL_LEFT:
        case SEL_VERIFY_LEFT:
            curpos = current_subscreen_active->objects[p].d6;
            break;
            
        case SEL_RIGHT:
        case SEL_VERIFY_RIGHT:
            curpos = current_subscreen_active->objects[p].d7;
            break;
            
        case SEL_DOWN:
            curpos = current_subscreen_active->objects[p].d5;
            break;
            
        case SEL_UP:
            curpos = current_subscreen_active->objects[p].d4;
            break;
        }
        
        //find our new position
        p = -1;
        
        for(int i=0; current_subscreen_active->objects[i].type!=ssoNULL; ++i)
        {
            if(current_subscreen_active->objects[i].type==ssoCURRENTITEM)
            {
                if(current_subscreen_active->objects[i].d3==curpos)
                {
                    p=i;
                    break;
                }
            }
        }
        
        if(p == -1)
        {
            //can't find the current position
            //FAILURE
            return failpos;
        }
        
        //if we've already been here, give up
        if(oldPositions.find(curpos) != oldPositions.end())
        {
            return failpos;
        }
        
        //else, remember we've been here
        oldPositions.insert(curpos);
        
        //see if this weapon is acceptable
        //(a 3.0 widget whose display conditions don't hold isn't a stop: q30_sub_object_shown)
        if((Bweapon(curpos) != 0 || any_stop) && curpos != forbiddenpos && q30_sub_object_shown(current_subscreen_active, p))
            return curpos;
            
        //keep going otherwise
    }
}

// Select the sword for the A button if the 'select A button weapon' quest rule isn't set.
int selectSword()
{
    int ret = current_item_id(itype_sword);
    
    if(ret == -1)
        ret = 0;
        
    return ret;
}

// Used for the 'Pickup Hearts' item pickup condition.
bool canget(int id)
{
    return id>=0 && (game->get_maxlife()>=(itemsbuf[id].pickup_hearts*zc_hp_per_heart()));
}

void dospecialmoney(int index)
{
    int tmp=currscr>=128?1:0;
    int priceindex = ((item*)items.spr(index))->PriceIndex;
    
    switch(tmpscr[tmp].room)
    {
    case rINFO:                                             // pay for info
        if(prices[priceindex]!=100000 ) // 100000 is a placeholder price for free items
        {
            if (game->get_spendable_rupies() < abs(prices[priceindex]) && !current_item_power(itype_wallet))
                return;
                
            if(!current_item_power(itype_wallet))
	    {
                game->change_drupy(-abs(prices[priceindex]));
	    }
	    if ( current_item_power(itype_wallet)>0 )
	    {
		 game->change_drupy(0);   
	    }
        }
        rectfill(msgdisplaybuf, 0, 0, msgdisplaybuf->w, 80, 0);
        donewmsg(q30_room_info(tmpscr[tmp].catchall).str[priceindex]);
        q30_msg_from_return_screen();
        clear_bitmap(pricesdisplaybuf);
        set_clip_state(pricesdisplaybuf, 1);
        items.del(0);
        
        for(int i=0; i<items.Count(); i++)
            ((item*)items.spr(i))->pickup=ipDUMMY;
            
        // Prevent the prices from being displayed anymore
        for(int i=0; i<3; i++)
        {
            prices[i] = 0;
        }
        
        break;
        
    case rMONEY:                                            // secret money
    {
        ((item*)items.spr(0))->pickup = ipDUMMY;

        prices[0] = tmpscr[tmp].catchall;
        if (!current_item_power(itype_wallet))
            game->change_drupy(prices[0]);

        putprices(false);
        setmapflag();
        break;
    }
        
    case rGAMBLE:                                           // gamble
    {
        if(game->get_spendable_rupies()<10 && !current_item_power(itype_wallet)) return;
        
        unsigned si=(zc_game_rand()%24)*3;
        
        for(int i=0; i<3; i++)
            prices[i]=gambledat[si++];
            
        game->change_drupy(prices[priceindex]);
        putprices(true);
        
        for(int i=1; i<4; i++)
            ((item*)items.spr(i))->pickup=ipDUMMY;
    }
    break;
    
    case rBOMBS:
	{
        if(game->get_spendable_rupies()<abs(tmpscr[tmp].catchall) && !current_item_power(itype_wallet))
            return;
        
		int price = -abs(tmpscr[tmp].catchall);
		int wmedal = current_item_id(itype_wealthmedal);
		if(wmedal >= 0)
		{
			if(itemsbuf[wmedal].flags & ITEM_FLAG1)
				price*=(itemsbuf[wmedal].misc1/100.0);
			else
				price+=itemsbuf[wmedal].misc1;
		}
		
        game->change_drupy(price);
        setmapflag();
        game->change_maxbombs(4);
        game->set_bombs(game->get_maxbombs());
        {
            int div = zinit.bomb_ratio;
            
            if(div > 0)
                game->change_maxcounter(4/div, 6);
        }
        
        //also give Link an actual Bomb item
        for(int i=0; i<q30_items_end(); i++)
        {
            if(itemsbuf[i].family == itype_bomb && itemsbuf[i].fam_type == 1)
                getitem(i, true);
        }
        
        ((item*)items.spr(index))->pickup=ipDUMMY+ipFADE;
        fadeclk=66;
        dismissmsg();
        clear_bitmap(pricesdisplaybuf);
        set_clip_state(pricesdisplaybuf, 1);
        //    putscr(scrollbuf,0,0,tmpscr);
        verifyBothWeapons();
        break;
	}
        
    case rARROWS:
	{
        if(game->get_spendable_rupies()<abs(tmpscr[tmp].catchall) && !current_item_power(itype_wallet))
            return;
            
        int price = -abs(tmpscr[tmp].catchall);
		int wmedal = current_item_id(itype_wealthmedal);
		if(wmedal >= 0)
		{
			if(itemsbuf[wmedal].flags & ITEM_FLAG1)
				price*=(itemsbuf[wmedal].misc1/100.0);
			else
				price+=itemsbuf[wmedal].misc1;
		}
		
        game->change_drupy(price);
        setmapflag();
        game->change_maxarrows(10);
        game->set_arrows(game->get_maxarrows());
        ((item*)items.spr(index))->pickup=ipDUMMY+ipFADE;
        fadeclk=66;
        dismissmsg();
        clear_bitmap(pricesdisplaybuf);
        set_clip_state(pricesdisplaybuf, 1);
        //    putscr(scrollbuf,0,0,tmpscr);
        verifyBothWeapons();
        break;
	}
        
    case rSWINDLE:
        if(items.spr(index)->id==iRupy)
        {
            if(game->get_spendable_rupies()<abs(tmpscr[tmp].catchall) && !current_item_power(itype_wallet))
                return;
                
            game->change_drupy(-abs(tmpscr[tmp].catchall));
        }
        else
        {
            if(game->get_maxlife()<=zc_hp_per_heart())
                return;
                
            game->set_life(zc_max(game->get_life()-zc_hp_per_heart(),0));
            game->set_maxlife(zc_max(game->get_maxlife()-zc_hp_per_heart(),(zc_hp_per_heart())));
        }
        
        setmapflag();
        ((item*)items.spr(0))->pickup=ipDUMMY+ipFADE;
        ((item*)items.spr(1))->pickup=ipDUMMY+ipFADE;
        fadeclk=66;
        dismissmsg();
        clear_bitmap(pricesdisplaybuf);
        set_clip_state(pricesdisplaybuf, 1);
        //    putscr(scrollbuf,0,0,tmpscr);
        break;
    }
}

// ZC_Q30_ITEMDUMP=1: where a newer quest uses its items 256 and up (screens, special item rooms,
// shops, drop sets, subscreen slots), those items, and screens placing items that have their own
// sprite sizes, logged as the quest loads (q255_core.cpp)
void q30_high_items_survey()
{
    if(!getenv("ZC_Q30_ITEMDUMP") || quest_header_zelda_version < 0x255)
        return;

    al_trace("q30 itemdump: items end %d\n", q30_items_end());

    // items with a passive script; a starting one's resetItems leaves to start with the game
    // (q30_getitem_starting)
    for(int id = 0; id < q30_items_end(); ++id)
    {
        const std::vector<int> &high = q30_init_high_items();
        const bool starting = id < MAXITEMS ? zinit.items[id] != 0 : std::find(high.begin(), high.end(), id) != high.end();

        if(q30_item_has_passive_script(id))
            al_trace("q30 itemdump: passive script item %d '%s' script %d%s\n", id, q30_item_name(id), (int)itemsbuf[id].script,
                     (starting && (itemsbuf[id].flags & ITEM_GAMEDATA)) ? " (a starting item)" : "");
    }

    for(int id = MAXITEMS; id < q30_items_end(); ++id)
    {
        const itemdata &it = itemsbuf[id];
        long pickup = 0;
        int mode = 0, pstr = 0, psf = 0;
        q30_item_pickup_info(id, &pickup, &mode, &pstr, &psf);

        if(q30_item_name(id)[0] || it.tile)
            al_trace("q30 itemdump: item %d '%s' family %ld level %d flags %x counter %d amount %x setmax %d max %d script %d collect %d pstring %d tile %ld\n",
                     id, q30_item_name(id), q30_item_family(id), it.fam_type, it.flags, (int)it.count, it.amount, it.setmax, it.max,
                     it.script, it.collect_script, pstr, (long)it.tile);
    }

    for(size_t n = 0; n < TheMaps.size(); ++n)
    {
        const mapscr &m = TheMaps[n];

        if(!(m.valid & mVALID))
            continue;

        if(m.hasitem && mapscr_item(&m) >= MAXITEMS)
            al_trace("q30 itemdump: map %d screen 0x%02X item %d hasitem %d\n", (int)(n / MAPSCRS) + 1, (int)(n % MAPSCRS), mapscr_item(&m), m.hasitem);

        bool q30_item_has_size(int item);   // q30_triggers.cpp

        if(m.hasitem && q30_item_has_size(mapscr_item(&m)))
        {
            int dm = 0;     // a DMap showing that map, to start a test there

            while(dm < MAXDMAPS - 1 && DMaps[dm].map != (int)(n / MAPSCRS))
                ++dm;

            al_trace("q30 itemdump: map %d screen 0x%02X sized item %d at %d,%d (dmap %d xoff %d)\n", (int)(n / MAPSCRS) + 1, (int)(n % MAPSCRS),
                     mapscr_item(&m), m.itemx, m.itemy, dm, DMaps[dm].xoff);
        }

        if((m.room == rSP_ITEM || m.room == rGRUMBLE) && m.catchall >= MAXITEMS)
            al_trace("q30 itemdump: map %d screen 0x%02X room %d item %d\n", (int)(n / MAPSCRS) + 1, (int)(n % MAPSCRS), m.room, m.catchall);
    }

    for(int s = 0; s < 256; ++s)
        for(int j = 0; j < 3; ++j)
            if(q30_shop_item(s, j) >= MAXITEMS)
                al_trace("q30 itemdump: shop %d slot %d item %d price %d\n", s, j, q30_shop_item(s, j), QMisc.shop[s].price[j]);

    for(int d = 0; d < MAXITEMDROPSETS; ++d)
        for(int j = 0; j < 10; ++j)
            if(item_drop_sets[d].item[j] >= MAXITEMS && item_drop_sets[d].chance[j + 1])
                al_trace("q30 itemdump: dropset %d slot %d item %d chance %d\n", d, j, item_drop_sets[d].item[j], item_drop_sets[d].chance[j + 1]);

    for(int n = 0; n < MAXCUSTOMSUBSCREENS; ++n)
        for(int m = 0; m < MAXSUBSCREENITEMS && custom_subscreen[n].objects[m].type; ++m)
        {
            const subscreen_object &o = custom_subscreen[n].objects[m];

            if(o.type == ssoCURRENTITEM && o.d8 > MAXITEMS)
                al_trace("q30 itemdump: subscreen %d object %d slot item %d\n", n, m, o.d8 - 1);

            // a slot naming a bomb or super bomb item (q30_subscreen_item's check_bomb), with the
            // rules that decide when it shows
            if(o.type == ssoCURRENTITEM && o.d8 > 0 && o.d8 <= q30_items_end() &&
               (q30_item_family(o.d8 - 1) == itype_bomb || q30_item_family(o.d8 - 1) == itype_sbomb))
                al_trace("q30 itemdump: subscreen %d object %d bomb slot item %d at %d,%d (broken ammo costs %d, never disable ammo %d)\n",
                         n, m, o.d8 - 1, o.x, o.y, q30_compat_rule(433) ? 1 : 0, q30_quest_rule(161) ? 1 : 0);
            else if((o.type == ssoCOUNTER || o.type == ssoCOUNTERS) && o.d10 >= MAXITEMS)
                al_trace("q30 itemdump: subscreen %d object %d counter infinite item %d\n", n, m, o.d10);
        }
}

// resetItems (init.cpp) gives the starting items through here: getitem(id, true), but a 2.55/3.0
// item's passive script doesn't run yet, as upstream's resetItems asks getitem(id, true, false).
// A new game's zasm30_items_init starts it with the game (in play, the item engine's next turn),
// once the script RAM is set up. Only that item waits: the items a starting bundle hands over
// run theirs, as upstream's bundle asks getitem(id, true, true). 2.53 quests run no passive
// scripts, so for them this is getitem(id, true).
static bool q30_starting_item = false;     // read and cleared as getitem starts

void q30_getitem_starting(int id)
{
    q30_starting_item = true;
    getitem(id, true);
    q30_starting_item = false;
}

// A 2.55/3.0 quest's items numbered 256 and up at a new game (resetItems, init.cpp), as
// upstream's resetItems treats every item: a starting one that sets the game's data is got
// (getitem: its counters, its class's lower levels), every other one isn't owned.
void q30_reset_high_items(gamedata *g)
{
    const std::vector<int> &ids = q30_init_high_items();

    for(int id = MAXITEMS; id < q30_items_end(); ++id)
    {
        const bool starting = std::find(ids.begin(), ids.end(), id) != ids.end();

        if(starting && (itemsbuf[id].flags & ITEM_GAMEDATA))
        {
            if(!g->get_item(id))
                q30_getitem_starting(id);

            static const bool trace = getenv("ZC_Q30_TRACE") != NULL;
            const itemdata &it = itemsbuf[id];
            if(trace)
                al_trace("q30 items: starting item %d '%s': counter %d (now %d, drain %d, max %d), amount %x\n", id, q30_item_name(id),
                     (int)it.count, it.count >= 0 ? (int)g->get_counter(it.count) : 0, it.count >= 0 ? (int)g->get_dcounter(it.count) : 0,
                     it.count >= 0 ? (int)g->get_maxcounter(it.count) : 0, (unsigned)it.amount);
        }
        else
            g->set_item_no_flush(id, false);
    }
}

// What an item he already has becomes when it's one that combines: the next of its class (with
// qr_ITEMCOMBINE_CONTINUOUS, up to the first he hasn't got).
static int q30_combined_item(int id)
{
    while((itemsbuf[id].flags & ITEM_COMBINE) && game->get_item(id))
    {
        const long family = q30_item_family(id);
        int next = -1;

        for(int i = 0; i < q30_items_end(); ++i)
            if(q30_item_family(i) == family && itemsbuf[i].fam_type > itemsbuf[id].fam_type
                    && (next < 0 || itemsbuf[i].fam_type <= itemsbuf[next].fam_type))
                next = i;

        if(next < 0)
            break;

        id = next;

        if(!q30_quest_rule(260))
            break;
    }

    return id;
}

// The level a level key is for (upstream: with flag 1 the one in attribute 1).
static int q30_key_level(int id)
{
    return (q30_active() && (itemsbuf[id].flags & ITEM_FLAG1)) ? vbound((int)itemsbuf[id].misc1, 0, MAXLEVELS-1) : dlevel;
}

void getitem(int id, bool nosound)
{
    const bool run_passive = !q30_starting_item;   // false: a starting item (q30_getitem_starting)
    q30_starting_item = false;                      // (a bundle's items below are got as usual)

    if(id<0)
    {
        return;
    }

    if(q30_quest_rule(261))     // qr_SCC_ITEM_COMBINES_ITEMS: whatever gives it, not only a pickup
        id = q30_combined_item(id);

    // A newer quest's bottle filler pours its bottle type (misc1) into an empty bottle.
    if(q30_active() && q30_item_family(id) == 271 && itemsbuf[id].misc1)
        q30_fill_bottle((int)itemsbuf[id].misc1);

    // A progressive item in a newer quest gives the first of its items that he hasn't got.
    if(q30_active() && q30_item_family(id) == 276)
    {
        const int next = q30_progressive_item(id);

        if(next > -1)
            getitem(next, nosound);
    }

    q30_ambush_item(id, true, int(Link.getX()), int(Link.getY()));

    // A bundle in a newer quest hands over each item it lists.
    if(q30_item_family(id) == 275)
    {
        static int depth = 0;       // bundles can list bundles, and a quest could make a loop

        if(depth < 8)
        {
            const itemdata &bundle = itemsbuf[id];
            const long ids[10] = { bundle.misc1, bundle.misc2, bundle.misc3, bundle.misc4, bundle.misc5,
                                   bundle.misc6, bundle.misc7, bundle.misc8, bundle.misc9, bundle.misc10 };
            ++depth;

            for(int q = 0; q < 10; ++q)
            {
                if(ids[q] < 0 || ids[q] >= q30_items_end())
                    continue;

                if((bundle.flags & ITEM_FLAG1) && itemsbuf[ids[q]].collect_script)
                    q30_run_collect_script(ids[q]);

                getitem(ids[q], true);
            }

            --depth;
        }
    }

    if(itemsbuf[id].family!=0xFF)
    {
        // (2.55/3.0: a Triforce piece with flag 8 is kept as equipment)
        if((q30_active() && itemsbuf[id].family == itype_triforcepiece) ? (itemsbuf[id].flags & Q30_ITEM_FLAG8) != 0
           : (itemsbuf[id].flags & ITEM_GAMEDATA && itemsbuf[id].family != itype_triforcepiece))
        {
            // Fix boomerang sounds.
            int itemid = current_item_id(itemsbuf[id].family);
            
            if(itemid>=0 && (itemsbuf[id].family == itype_brang || itemsbuf[id].family == itype_nayruslove
                             || itemsbuf[id].family == itype_hookshot || itemsbuf[id].family == itype_cbyrna)
                    && sfx_allocated(itemsbuf[itemid].usesound)
                    && itemsbuf[id].usesound != itemsbuf[itemid].usesound)
            {
                stop_sfx(itemsbuf[itemid].usesound);
                cont_sfx(itemsbuf[id].usesound);
            }
            
            // (2.55/3.0's qr_KEEPOLD_APPLIES_RETROACTIVELY: not under a better one that doesn't keep the old ones)
            if(!q30_quest_rule(267) || itemid<0 || itemsbuf[itemid].fam_type<=itemsbuf[id].fam_type || (itemsbuf[itemid].flags & ITEM_KEEPOLD))
            {
                game->set_item(id,true);
                q30_passive_item_script(id, run_passive);
            }

            if(!(itemsbuf[id].flags & ITEM_KEEPOLD))
            {
                // (2.55/3.0: lower ones always go, unless qr_BROKEN_KEEPOLD_FLAG)
                if(!q30_version_rule(266) || current_item(itemsbuf[id].family)<itemsbuf[id].fam_type)
                {
                    removeLowerLevelItemsOfFamily(game,itemsbuf,itemsbuf[id].family, itemsbuf[id].fam_type);
                }
            }
            
            // NES consistency: replace all flying boomerangs with the current boomerang.
            if(itemsbuf[id].family==itype_brang)
                for(int i=0; i<Lwpns.Count(); i++)
                {
                    weapon *w = ((weapon*)Lwpns.spr(i));
                    
                    if(w->id==wBrang)
                    {
                        w->LOADGFX(itemsbuf[id].wpn);
                    }
                }
        }
        
        if(itemsbuf[id].count!=-1)
        {
            if(itemsbuf[id].setmax)
            {
                // Bomb bags are a special case; they may be set not to increase super bombs
                if(itemsbuf[id].family==itype_bombbag && itemsbuf[id].count==2 && (itemsbuf[id].flags&16)==0)
                {
                    int max = game->get_maxbombs();
                    
                    if(max<itemsbuf[id].max) max=itemsbuf[id].max;
                    
                    game->set_maxbombs(zc_min(game->get_maxbombs()+itemsbuf[id].setmax,max), false);
                }
                else
                {
                    int max = game->get_maxcounter(itemsbuf[id].count);
                    
                    if(max<itemsbuf[id].max) max=itemsbuf[id].max;
                    
                    game->set_maxcounter(zc_min(game->get_maxcounter(itemsbuf[id].count)+itemsbuf[id].setmax,max), itemsbuf[id].count);
                }
            }
            
            // Amount is an unsigned short, but the range is -9999 to 16383
            // -1 is actually 16385 ... -9999 is 26383, and 0x8000 means use the drain counter
            if(itemsbuf[id].amount&0x3FFF)
            {
                if(itemsbuf[id].amount&0x8000)
                    game->set_dcounter(
                        game->get_dcounter(itemsbuf[id].count)+((itemsbuf[id].amount&0x4000)?-(itemsbuf[id].amount&0x3FFF):itemsbuf[id].amount&0x3FFF), itemsbuf[id].count);
                else
                {
                    if(itemsbuf[id].amount>=16385 && game->get_counter(0)<=itemsbuf[id].amount-16384)
                        game->set_counter(0, itemsbuf[id].count);
                    else
                        // This is too confusing to try and change...
                        game->set_counter(zc_min(game->get_counter(itemsbuf[id].count)+((itemsbuf[id].amount&0x4000)?-(itemsbuf[id].amount&0x3FFF):itemsbuf[id].amount&0x3FFF),game->get_maxcounter(itemsbuf[id].count)), itemsbuf[id].count);
                }
            }
        }
    }
    
    // 2.55/3.0: the level items (map, compass, boss key, ...) an item of any class gives, on a level of its own
    if(q30_active() && q30_item_rec(id) && q30_item_rec(id)->pickup_litems)
    {
        const Q30ItemRec *rec = q30_item_rec(id);
        const int lvl = rec->pickup_litem_level < 0 ? dlevel : zc_min((int)rec->pickup_litem_level, MAXLEVELS-1);
        q30_set_level_items(lvl, q30_level_items(lvl) | rec->pickup_litems);
    }

    if(itemsbuf[id].playsound&&!nosound)
    {
        sfx(itemsbuf[id].playsound);
    }
    
    //add lower-level items
    if(itemsbuf[id].flags&ITEM_GAINOLD)
    {
        for(int i=itemsbuf[id].fam_type-1; i>0; i--)
        {
            int potid = getItemID(itemsbuf, itemsbuf[id].family, i);
            
            if(potid != -1)
            {
                game->set_item(potid, true);
            }
        }
    }
    
    switch(itemsbuf[id].family)
    {
    case itype_clock:
    {
        // (2.55/3.0: flag 1, only used from a button; flag 2, not while one runs)
        if(q30_active() && ((itemsbuf[id].flags & ITEM_FLAG1) || ((itemsbuf[id].flags & ITEM_FLAG2) && clockclk)))
            break;

        setClock(watch=true);
        
        for(int i=0; i<eMAXGUYS; i++)
            clock_zoras[i]=0;
            
        clockclk=itemsbuf[id].misc1;

        if(q30_active())
            sfx(itemsbuf[id].usesound);
    }
    break;
    
    case itype_lkey:
    {
        const int lvl = q30_key_level(id);

        if(game->lvlkeys[lvl]<255) game->lvlkeys[lvl]++;
        
        break;
    }
        
    case itype_ring:
    case itype_magicring:
        if((get_bit(quest_rules,qr_OVERWORLDTUNIC) != 0) || (currscr<128 || dlevel))
        {
            ringcolor(false);
        }
        
        break;
        
    case itype_whispring:
    {
        if(itemsbuf[id].flags & ITEM_FLAG1)
        {
            if(LinkSwordClk()==-1) setSwordClk(150);  // Let's not bother applying the divisor.
            
            if(LinkItemClk()==-1) setItemClk(150);  // Let's not bother applying the divisor.
        }
        
        if(itemsbuf[id].power==0)
        {
            setSwordClk(0);
            setItemClk(0);

            if(q30_active())
                q30_shield_jinx_reset(true);
        }
        
        break;
    }
    
    
    case itype_map:
        game->lvlitems[dlevel]|=liMAP;
        break;
        
    case itype_compass:
        game->lvlitems[dlevel]|=liCOMPASS;
        break;
        
    case itype_bosskey:
        game->lvlitems[dlevel]|=liBOSSKEY;
        break;
        
    case itype_fairy:
    
        game->set_life(zc_min(game->get_life()+(itemsbuf[id].flags&ITEM_FLAG1 ?(int)(game->get_maxlife()*(itemsbuf[id].misc1/100.0)):((itemsbuf[id].misc1*zc_hp_per_heart()))),game->get_maxlife()));
        game->set_magic(zc_min(game->get_magic()+(itemsbuf[id].flags&ITEM_FLAG2 ?(int)(game->get_maxmagic()*(itemsbuf[id].misc2/100.0)):((itemsbuf[id].misc2*zc_mp_per_block()))),game->get_maxmagic()));
        break;
        
    case itype_heartpiece:
        game->change_HCpieces(1);
        
        if(game->get_HCpieces()<game->get_hcp_per_hc())
            break;
            
        game->set_HCpieces(0);
        
        for(int i=0; i<q30_items_end(); i++)
        {
            if(itemsbuf[i].family == itype_heartcontainer)
            {
                getitem(i);
                break;
            }
        }
        
        break;
        
    case itype_killem:
        if(q30_active() && (itemsbuf[id].flags & ITEM_FLAG1))   // 2.55/3.0: only used from a button
            break;

        kill_em_all();

        if(q30_active())
            sfx(itemsbuf[id].usesound);

        break;
    }
    
    update_subscreens();
    load_Sitems(&QMisc);
    verifyBothWeapons();
}

void takeitem(int id)
{
    if(q30_active())
    {
        if(id < 0)
            return;

        // 2.55/3.0: with a bundle go the items it lists, with a progressive item the last one he got of it
        static int depth = 0;       // (as in getitem)

        if(depth < 8 && (q30_item_family(id) == 275 || q30_item_family(id) == 276))
        {
            const itemdata &it = itemsbuf[id];
            long ids[10] = { it.misc1, it.misc2, it.misc3, it.misc4, it.misc5, it.misc6, it.misc7, it.misc8, it.misc9, it.misc10 };
            const bool bundle = q30_item_family(id) == 275;

            if(!bundle)
                ids[0] = q30_progressive_item(id, true);

            ++depth;

            for(int q = 0; q < (bundle ? 10 : 1); ++q)
                if(ids[q] >= 0 && ids[q] < q30_items_end())
                    takeitem((int)ids[q]);

            --depth;
        }
    }

    game->set_item(id, false);
    
    /* Lower the counters! */
    if(itemsbuf[id].count!=-1)
    {
        if(itemsbuf[id].setmax)
        {
            game->set_maxcounter(game->get_maxcounter(itemsbuf[id].count)-itemsbuf[id].setmax, itemsbuf[id].count);
        }
        
        if(itemsbuf[id].amount&0x3FFF)
        {
            if(itemsbuf[id].amount&0x8000)
                game->set_dcounter(game->get_dcounter(itemsbuf[id].count)-((itemsbuf[id].amount&0x4000)?-(itemsbuf[id].amount&0x3FFF):itemsbuf[id].amount&0x3FFF), itemsbuf[id].count);
            else game->set_counter(game->get_counter(itemsbuf[id].count)-((itemsbuf[id].amount&0x4000)?-(itemsbuf[id].amount&0x3FFF):itemsbuf[id].amount&0x3FFF), itemsbuf[id].count);
        }
    }
    
    switch(itemsbuf[id].family)
    {
        // NES consistency: replace all flying boomerangs with the current boomerang.
    case itype_brang:
        if(current_item(itype_brang) && (!q30_active() || current_item_id(itype_brang) > -1)) for(int i=0; i<Lwpns.Count(); i++)
            {
                weapon *w = ((weapon*)Lwpns.spr(i));
                
                if(w->id==wBrang)
                {
                    w->LOADGFX(q30_item_data(current_item_id(itype_brang)).wpn);
                }
            }
            
        break;
        
    case itype_heartpiece:
        if(game->get_maxlife()>zc_hp_per_heart())
        {
            if(game->get_HCpieces()==0)
            {
                game->set_HCpieces(game->get_hcp_per_hc());

                if(q30_active())    // (upstream's heart_container_id: the quest's first one)
                {
                    int hc = 0;

                    while(hc < q30_items_end() && itemsbuf[hc].family != itype_heartcontainer)
                        ++hc;

                    if(hc < q30_items_end())
                        takeitem(hc);
                }
                else
                    takeitem(iHeartC);
            }
            
            game->change_HCpieces(-1);
        }
        
        break;
        
    case itype_map:
        game->lvlitems[dlevel]&=~liMAP;
        break;
        
    case itype_compass:
        game->lvlitems[dlevel]&=~liCOMPASS;
        break;
        
    case itype_bosskey:
        game->lvlitems[dlevel]&=~liBOSSKEY;
        break;
        
    case itype_lkey:
        if(game->lvlkeys[q30_key_level(id)]) game->lvlkeys[q30_key_level(id)]--;
        
        break;

    case itype_ring:
        if(q30_active() && ((get_bit(quest_rules,qr_OVERWORLDTUNIC) != 0) || (currscr<128 || dlevel)))
            ringcolor(false);

        break;
    }
}

void q30_autograb_take();      // q30_triggers.cpp: the triggers' auto-grabbed items

// Attempt to pick up an item. (-1 = check items touching Link.)
void LinkClass::checkitems(int index)
{
    int tmp=currscr>=128?1:0;

    if(index==-1)
    {
        q30_autograb_take();    // (2.55/3.0: those first, as upstream's force-grabbed items)

        int ibx, iby, ibw, ibh;

        if(q30_item_box(bigHitbox, &ibx, &iby, &ibw, &ibh))     // newer quests: Link's item box
        {
            index=items.hit(x+ibx,y-q30_fz()+iby,z,ibw,ibh,1);
        }
        else if(diagonalMovement)
        {
            index=items.hit(x,y+(bigHitbox?0:8)-q30_fz(),z,6,6,1);
        }
        else index=items.hit(x,y+(bigHitbox?0:8)-q30_fz(),z,1,1,1);
    }
    
    if(index==-1 || q30_item_in_pit(items.spr(index)))
        return;
        
    // if (tmpscr[tmp].room==rSHOP && boughtsomething==true)
    //   return;
    
    int pickup = ((item*)items.spr(index))->pickup;
    int PriceIndex = ((item*)items.spr(index))->PriceIndex;
    int id2 = ((item*)items.spr(index))->id;
    // The room the item is in. In a 3.0 scrolling region that is the item's own screen (upstream's
    // item_scr): a shop's wares belong to the region's top-left screen, wherever Link stands.
    mapscr *q30_item_scr = &tmpscr[tmp];
    
    if(tmp==0)
    {
        int ox, oy;
        q30_item_scr = q30_region_sprite_home(items.spr(index)->getUID(), &ox, &oy);
    }

    if(getenv("ZC_EVENTLOG"))   // which item Link touched, where, and its hit box
    {
        const sprite *s = items.spr(index);
        al_trace("q30 pickup: item %d at %d,%d (box %d,%d %dx%d) pickup 0x%x, Link at %d,%d (frame %d)\n", id2, int(s->x), int(s->y),
                 int(s->hxofs), int(s->hyofs), int(s->hxsz), int(s->hysz), pickup, int(x), int(y), frame);
    }

    int q30_held = -1;          // 2.55/3.0: a progressive item is taken as the item it gives now

    if(q30_active() && q30_item_family(id2) == 276)
    {
        q30_held = q30_progressive_item(id2);

        if(q30_held > -1)
            id2 = q30_held;
    }

    // 2.55/3.0: the string it shows (a script may have given this one another)
    Q30PickupString q30_pstr = q30_item_string(id2, q30_held > -1 ? 0 : items.spr(index)->getUID());
    int q30_shop = -1;
    const bool q30_bottle_buy = (pickup&ipCHECK) && PriceIndex > -1 && q30_bottle_shop_here(&q30_shop);

    // 2.55+ bottle fillers, and what a bottle shop sells, need an empty bottle to go in
    if((q30_bottle_buy || (q30_active() && q30_item_family(id2) == 271)) && !q30_has_bottle(0))
        return;

    if((pickup&ipTIMER) && (((item*)items.spr(index))->clk2 < q30_item_spawn_flicker()) && !(q30_active() && (pickup&8192)))
        if((items.spr(index)->id!=iFairyMoving)&&(items.spr(index)->id!=iFairyMoving))
            // wait for it to stop flashing, doesn't check for other items yet
            return;
            
    if(pickup&ipENEMY)                                        // item was being carried by enemy
        if(more_carried_items()<=1)  // 1 includes this own item.
            hasitem &= ~2;
            
    if(pickup&ipDUMMY)                                        // dummy item (usually a rupee)
    {
        if(pickup&ipMONEY)
            dospecialmoney(index);
            
        return;
    }
    
    if(get_bit(quest_rules,qr_HEARTSREQUIREDFIX) && !canget(id2))
        return;
        
    // (2.55/3.0: with qr_ITEMCOMBINE_CONTINUOUS up to the first one he hasn't got)
    for(bool again = true; again && (itemsbuf[id2].flags & ITEM_COMBINE) && (q30_active() ? game->get_item(id2) : current_item(itemsbuf[id2].family)==itemsbuf[id2].fam_type); )
        // Item upgrade routine.
    {
        int nextitem = -1;
        
        for(int i=0; i<q30_items_end(); i++)
        {
            // Find the item which is as close to this item's fam_type as possible.
            if(itemsbuf[i].family==itemsbuf[id2].family && itemsbuf[i].fam_type>itemsbuf[id2].fam_type
                    && (nextitem>-1 ? itemsbuf[i].fam_type<=itemsbuf[nextitem].fam_type : true))
            {
                nextitem = i;
            }
        }
        
        again = nextitem>-1 && q30_quest_rule(260);

        if(nextitem>-1)
        {
            id2 = nextitem;

            if(q30_quest_rule(259))     // qr_ITEMCOMBINE_NEW_PSTR
                q30_pstr = q30_item_string(id2, 0);
        }
    }
    
    if(pickup&ipCHECK)                                        // check restrictions
        switch(q30_item_scr->room)
        {
        case rSP_ITEM:                                        // special item
            if(!canget(id2)) // These ones always need the Hearts Required check
                return;
                
            break;
            
        case rP_SHOP:                                         // potion shop
            if(msg_active)
                return;
                
        case rSHOP:                                           // shop
            if(prices[PriceIndex]!=100000) // 100000 is a placeholder price for free items
            {
                if(game->get_spendable_rupies()<abs(prices[PriceIndex]) && !current_item_power(itype_wallet))
                    return;
                
                if(!current_item_power(itype_wallet))
		{
                    game->change_drupy(-abs(prices[PriceIndex]));
		}
		 if(current_item_power(itype_wallet))
		{
                    game->change_drupy(0);
		}
            }
            boughtsomething=true;
            //make the other shop items untouchable after
            //you buy something
            int count = 0;
            
            for(int i=0; i<3; i++)
            {
                if(q30_room_shop(q30_item_scr->catchall).hasitem[i] != 0)
                {
                    ++count;
                }
            }
            
            for(int i=0; i<items.Count(); i++)
            {
                if(((item*)items.spr(i))->PriceIndex >-1 && i!=index)
                    ((item*)items.spr(i))->pickup=ipDUMMY+ipFADE;
            }

            break;
        }

    // 2.55+ bottle shop: pay, fill an empty bottle, and hold that bottle up (upstream's bottledummy)
    if(q30_bottle_buy)
    {
        if(prices[PriceIndex]!=100000) // 100000 is a placeholder price for free items
        {
            if(game->get_spendable_rupies()<abs(prices[PriceIndex]) && !current_item_power(itype_wallet))
                return;

            if(!current_item_power(itype_wallet))
                game->change_drupy(-abs(prices[PriceIndex]));
        }

        boughtsomething=true;

        for(int i=0; i<items.Count(); i++)
        {
            if(((item*)items.spr(i))->PriceIndex >-1 && i!=index)
                ((item*)items.spr(i))->pickup=ipDUMMY+ipFADE;
        }

        const Q30BottleShop *bs = q30_bottle_shop(q30_shop);
        int bottle = q30_bottle_item_for_slot(q30_fill_bottle(bs ? bs->fill[PriceIndex] : 0));

        if(bottle >= 0)
        {
            id2 = bottle;
            items.spr(index)->id = bottle;
        }

        pickup |= ipHOLDUP;
        q30_pstr.str = 0;       // upstream: no pickup string for a bottle bought
    }

    // 2.55+ quests: the COLLECT_ITEM generic script event (upstream HeroClass::checkitems). The
    // scripts it wakes may change the item and its pickup flags, or cancel the pickup.
    if(q30_generic_listening(Z30EV_COLLECT_ITEM))
    {
        const long uid = items.spr(index)->getUID();
        // item id, pickup flags, pickup string, string flags, nullify, the itemsprite, how (collected), the lweapon
        long ev[8] = { id2 * 10000L, pickup * 10000L, q30_pstr.str * 10000L, q30_pstr.flags * 10000L, 0, uid, 0, 0 };

        q30_throw_generic_event(Z30EV_COLLECT_ITEM, ev, 8);

        if(ev[4] || (index = q30_sprite_index(items, index, uid)) < 0)
            return;     // nullified, or the item is gone

        if(ev[0] / 10000 >= 0 && ev[0] / 10000 < q30_items_end())
            id2 = ev[0] / 10000;

        pickup = (pickup & (ipCHECK|ipDUMMY)) | (ev[1] / 10000);
        q30_pstr.str = ev[2] / 10000;
        q30_pstr.flags = ev[3] / 10000;
    }

    // (a 3.0 scrolling region: the state is its own screen's, as upstream's screen_spawned)
    const int q30_home = homescr;

    if(index >= 0 && index < items.Count() && q30_region_sprite_screen(items.spr(index)->getUID()) >= 0)
        homescr = q30_region_sprite_screen(items.spr(index)->getUID());

    if(pickup&ipONETIME)    // set mITEM for one-time-only items
    {
		setmapflag(mITEM);

		// WARNING - Item pickups are very volatile due to crazy compatability hacks, eg., supporting
		// broken behavior from early ZC versions. If you change things here please comment on it's purpose.

		// some old quests need picking up a screen item to also disable the BELOW flag (for hunger rooms, etc)
		// What is etc?! We need to check for every valid state here. ~Gleeok
		if(get_bit(quest_rules, qr_ITEMPICKUPSETSBELOW))
		{
			// Most older quests need one-time-pickups to not remove special items, etc.
			if(tmpscr->room==rGRUMBLE)
			{
				setmapflag(mBELOW);
			}
		}
    }
    else if(pickup&ipONETIME2)                                // set mBELOW flag for other one-time-only items
        setmapflag();

    homescr = q30_home;
    q30_item_pickup_secrets(pickup);    // 2.55/3.0: an item that triggers secrets when picked up

    if(itemsbuf[id2].collect_script)
    {
        q30_run_collect_script(id2);
    }

    q30_item_collected(items.spr(index)->getUID());
    getitem(id2, q30_item_quiet(items.spr(index)->getUID(), false));    // (2.55/3.0: itemsprite->NoSound)

    if(pickup&ipHOLDUP)
    {
        attackclk=0;
        reset_swordcharge();
        
        if(action!=swimming && !q30_is_side_swim())
            reset_hookshot();

        if(msg_onscreen)
        {
            dismissmsg();
        }
        
        clear_bitmap(pricesdisplaybuf);
        
        if(get_bit(quest_rules, qr_OLDPICKUP) || ((q30_item_scr->room==rSP_ITEM || q30_item_scr->room==rRP_HC || q30_item_scr->room==rTAKEONE) && (pickup&ipONETIME2))
           || (q30_quest_rule(301) && (q30_item_scr->room==rSHOP || (pickup&ipCHECK && q30_bottle_buy)) && (pickup&ipCHECK)))    // (qr_SHOP_ITEMS_VANISH)
        {
            fadeclk=66;
        }
        
        if(id2!=iBombs || (action==swimming && !q30_is_side_swim()) || get_bit(quest_rules,qr_BOMBHOLDFIX))
        {
            // don't hold up bombs unless swimming or the bomb hold fix quest rule is on
            if(action==swimming || q30_is_side_swim())     // (2.55/3.0: upstream's sidewaterhold)
            {
                action=waterhold1;
            }
            else
            {
                action=landhold1;
            }
            
            if(((item*)items.spr(index))->twohand)
            {
                if(action==waterhold1)
                {
                    action=waterhold2;
                }
                else
                {
                    action=landhold2;
                }
            }
            
            holdclk=130;
            
            //restart music
            if(get_bit(quest_rules, qr_HOLDNOSTOPMUSIC) == 0)
                music_stop();
                
            holditem=q30_held > -1 ? q30_held : ((item*)items.spr(index))->id; // NES consistency: when combining blue potions, hold up the blue potion.
            freeze_guys=true;

            // 2.55/3.0: the shop's string for what was bought, then the item's pickup string
            int q30_shop_str = 0;

            if(PriceIndex > -1 && PriceIndex < 3)
            {
                if(q30_item_scr->room == rSHOP)
                    q30_shop_str = q30_shop_string(q30_item_scr->catchall, PriceIndex);
                else if(q30_bottle_buy && q30_bottle_shop(q30_shop))
                    q30_shop_str = q30_bottle_shop(q30_shop)->str[PriceIndex];
            }

            q30_item_pickup_string(q30_pstr, id2, true, q30_shop_str);
        }
        
        if(itemsbuf[id2].family!=itype_triforcepiece || !(itemsbuf[id2].flags & ITEM_GAMEDATA))
        {
            if(!q30_item_quiet(items.spr(index)->getUID(), true))   // (2.55/3.0: itemsprite->NoHoldSound)
                sfx(tmpscr[0].holdupsfx);
        }
        
        items.del(index);
        
        for(int i=0; i<Lwpns.Count(); i++)
        {
            weapon *w = (weapon*)Lwpns.spr(i);
            
            if(w->dragging==index)
            {
                w->dragging=-1;
            }
            else if(w->dragging>index)
            {
                w->dragging-=1;
            }
        }
        
        // clear up shop stuff
        if((isdungeon()==0)&&(index!=0))
        {
            if(boughtsomething)
            {
                fadeclk=66;
                
                if(((item*)items.spr(0))->id == iRupy && ((item*)items.spr(0))->pickup & ipDUMMY)
                    items.del(0);
                    
                for(int i=0; i<Lwpns.Count(); i++)
                {
                    weapon *w = (weapon*)Lwpns.spr(i);
                    
                    if(w->dragging==0)
                    {
                        w->dragging=-1;
                    }
                    else if(w->dragging>0)
                    {
                        w->dragging-=1;
                    }
                }
            }
            
            if(msg_onscreen)
            {
                dismissmsg();
            }
            
            clear_bitmap(pricesdisplaybuf);
            set_clip_state(pricesdisplaybuf, 1);
        }
        
        //   items.del(index);
    }
    else
    {
        items.del(index);
        
        for(int i=0; i<Lwpns.Count(); i++)
        {
            weapon *w = (weapon*)Lwpns.spr(i);
            
            if(w->dragging==index)
            {
                w->dragging=-1;
            }
            else if(w->dragging>index)
            {
                w->dragging-=1;
            }
        }
        
        if(msg_onscreen)
        {
            dismissmsg();
        }

        // 2.55/3.0: a shop's string for what was bought, then the item's pickup string
        q30_item_pickup_string(q30_pstr, id2, false,
                               (tmpscr[tmp].room == rSHOP && PriceIndex >= 0 && PriceIndex < 3) ? q30_shop_string(tmpscr[tmp].catchall, PriceIndex) : 0);

        clear_bitmap(pricesdisplaybuf);
        set_clip_state(pricesdisplaybuf, 1);
    }

    if(q30_active())
        q30_handle_triforce(id2, 0);
    else if(itemsbuf[id2].family==itype_triforcepiece)
    {
        if(itemsbuf[id2].misc2==1)
            getTriforce(id2);
        else
            getBigTri(id2);
    }

    if(!holdclk)
        q30_throw_generic_event(Z30EV_POST_COLLECT_ITEM);  // 2.55+ quests (upstream checkitems)
}

// 2.55/3.0 (upstream's StartRefill): a potion or Triforce piece cures the jinxes its item flags 3
// (sword), 4 (items) and 5 (shield) name; a fairy those the quest's rules do, each by its own.
void LinkClass::q30_refill_cures()
{
    bool cure_sword = false, cure_items = false, cure_shield = false;

    if(refill_why >= 0)
    {
        const int family = itemsbuf[refill_why].family;

        if(family == itype_potion || family == itype_triforcepiece)
        {
            cure_sword = q30_item_flag(refill_why, ITEM_FLAG3);
            cure_items = q30_item_flag(refill_why, ITEM_FLAG4);
            cure_shield = q30_item_flag(refill_why, ITEM_FLAG5);
        }
    }
    else if(refill_why == REFILL_FAIRY)
    {
        cure_sword = !get_bit(quest_rules, qr_NONBUBBLEFAIRIES);
        cure_items = get_bit(quest_rules, qr_ITEMBUBBLE) != 0;
        cure_shield = q30_quest_rule(690);   // qr_SHIELDBUBBLE
    }

    if(cure_sword)
    {
        swordclk = 0;
        verifyAWpn();
    }

    if(cure_items)
        itemclk = 0;

    if(cure_shield)
        q30_shield_jinx_reset(true);
}

void LinkClass::StartRefill(int refillWhat)
{
    if(!refilling)
    {
        refillclk=21;
        stop_sfx(WAV_ER);
        sfx(WAV_REFILL,128,true);
        refilling=refillWhat;
        
        // (upstream asks the version it was last saved in, not a rule: older quests keep 2.53's cures)
        if(q30_active() && quest_header_zelda_version >= 0x255)
        {
            q30_refill_cures();
            return;
        }

        if(refill_why>=0) // Item index
        {
            if((itemsbuf[refill_why].family==itype_potion)&&(!get_bit(quest_rules,qr_NONBUBBLEMEDICINE)))
            {
                swordclk=0;
                
                if(get_bit(quest_rules,qr_ITEMBUBBLE)) itemclk=0;
            }
            
            if((itemsbuf[refill_why].family==itype_triforcepiece)&&(!get_bit(quest_rules,qr_NONBUBBLETRIFORCE)))
            {
                swordclk=0;
                
                if(get_bit(quest_rules,qr_ITEMBUBBLE)) itemclk=0;
            }
        }
        else if((refill_why==REFILL_FAIRY)&&(!get_bit(quest_rules,qr_NONBUBBLEFAIRIES)))
        {
            swordclk=0;
            
            if(get_bit(quest_rules,qr_ITEMBUBBLE)) itemclk=0;
        }
    }
}

bool LinkClass::refill()
{
    if(refilling==REFILL_NONE || refilling==REFILL_FAIRYDONE)
        return false;
        
    ++refillclk;
    int speed = get_bit(quest_rules,qr_FASTFILL) ? 6 : 22;
    int refill_heart_stop=game->get_maxlife();
    int refill_magic_stop=game->get_maxmagic();
    
    if(refill_why>=0 && itemsbuf[refill_why].family==itype_potion)
    {
        refill_heart_stop=zc_min(potion_life+(itemsbuf[refill_why].flags & ITEM_FLAG1 ?int(game->get_maxlife()*(itemsbuf[refill_why].misc1 /100.0)):((itemsbuf[refill_why].misc1 *zc_hp_per_heart()))),game->get_maxlife());
        refill_magic_stop=zc_min(potion_magic+(itemsbuf[refill_why].flags & ITEM_FLAG2 ?int(game->get_maxmagic()*(itemsbuf[refill_why].misc2 /100.0)):((itemsbuf[refill_why].misc2 *zc_mp_per_block()))),game->get_maxmagic());
    }
    
    if(refillclk%speed == 0)
    {
        //   game->life&=0xFFC;
        switch(refill_what)
        {
        case REFILL_LIFE:
            game->set_life(zc_min(refill_heart_stop, (game->get_life()+zc_max(1, zc_hp_per_heart()/2))));
            
            if(game->get_life()>=refill_heart_stop)
            {
                game->set_life(refill_heart_stop);
                kill_sfx();
                sfx(WAV_MSG);
                refilling=REFILL_NONE;
                return false;
            }
            
            break;
            
        case REFILL_MAGIC:
            game->set_magic(zc_min(refill_magic_stop, (game->get_magic()+zc_max(1, zc_mp_per_block()/4))));
            
            if(game->get_magic()>=refill_magic_stop)
            {
                game->set_magic(refill_magic_stop);
                kill_sfx();
                sfx(WAV_MSG);
                refilling=REFILL_NONE;
                return false;
            }
            
            break;
            
        case REFILL_ALL:
            game->set_life(zc_min(refill_heart_stop, (game->get_life()+zc_max(1, zc_hp_per_heart()/2))));
            game->set_magic(zc_min(refill_magic_stop, (game->get_magic()+zc_max(1, zc_mp_per_block()/4))));
            
            if((game->get_life()>=refill_heart_stop)&&(game->get_magic()>=refill_magic_stop))
            {
                game->set_life(refill_heart_stop);
                game->set_magic(refill_magic_stop);
                kill_sfx();
                sfx(WAV_MSG);
                refilling=REFILL_NONE;
                return false;
            }
            
            break;
        }
    }
    
    return true;
}

// upstream's handle_triforce: a Triforce piece's cutscene, also for one that came in a bundle
void LinkClass::q30_handle_triforce(int id, int depth)
{
    if(id < 0 || id >= q30_items_end())
        return;

    if(q30_item_family(id) == 275 && depth < 8)
    {
        const itemdata &it = itemsbuf[id];
        const long ids[10] = { it.misc1, it.misc2, it.misc3, it.misc4, it.misc5, it.misc6, it.misc7, it.misc8, it.misc9, it.misc10 };

        for(int q = 0; q < 10; ++q)
            q30_handle_triforce((int)ids[q], depth + 1);
    }
    else if(q30_item_family(id) == itype_triforcepiece)
    {
        if(itemsbuf[id].misc2 > 0)
            getTriforce(id);
        else
            getBigTri(id);
    }
}

void q30_continue_item_script(int id);      // q30_scripts_engine.h

// 2.55/3.0, a Triforce piece's flag 13: its action script runs when it is taken, and through the whole scene unless
// flag 10 has it wait (it goes on after the scene as any item's)
static void q30_triforce_script(int id, dword flags)
{
    if(!(flags & 0x100000) || !itemsbuf[id].script)
        return;

    if(!q30_item_script_busy(id))
        q30_use_item_script(id);
    else if(!(flags & Q30_ITEM_FLAG10))
        q30_continue_item_script(id);
}

void LinkClass::getTriforce(int id2)
{
    // 2.55/3.0: the piece's flags 9 (messages stay), 11 (the music plays on), 12 (no cutscene), 14 (plays
    // the sound in attribute 3) and 15 (no MIDI), and in attributes 4 and 5 the frames the cutscene
    // lasts and the one that fills hearts and magic
    const dword q30_tf = q30_active() ? q30_item_flags(id2) : 0;
    const bool q30_tf_msgs = (q30_tf & Q30_ITEM_FLAG9) != 0, q30_tf_music = (q30_tf & Q30_ITEM_FLAG11) != 0,
               q30_tf_none = (q30_tf & 0x80000) != 0, q30_tf_nomidi = (q30_tf & 0x400000) != 0;
    const int q30_tf_len = (q30_active() && itemsbuf[id2].misc4 > 0) ? (int)itemsbuf[id2].misc4 : 408;
    const int q30_tf_refill = (q30_active() && itemsbuf[id2].misc5 > 0) ? (int)itemsbuf[id2].misc5 : 88;

    PALETTE flash_pal;
    
    for(int i=0; i<256; i++)
    {
        flash_pal[i] = get_bit(quest_rules,qr_FADE) ? _RGB(63,63,0) : _RGB(63,63,63);
    }
    
    //get rid off all sprites but Link
    guys.clear();
    items.clear();
    Ewpns.clear();
    Lwpns.clear();
    Sitems.clear();
    chainlinks.clear();
    
    //decorations.clear();
    if(!COOLSCROLL && !q30_tf_none)
    {
        show_subscreen_items=false;
    }
    
    sfx(itemsbuf[id2].playsound);

    if(!q30_tf_music)
        music_stop();

    if(q30_tf & 0x200000)       // (flag 14)
        sfx((byte)itemsbuf[id2].misc3);
    
    if(q30_tf_nomidi)
    {
    }
    else if(itemsbuf[id2].misc1)
        jukebox(itemsbuf[id2].misc1+ZC_MIDI_COUNT-1);
    else
        try_zcmusic((char*)"zelda.nsf",5, ZC_MIDI_TRIFORCE);
        
    if(itemsbuf[id2].flags & ITEM_GAMEDATA)
    {
        game->lvlitems[dlevel]|=liTRIFORCE;
    }

    if(q30_tf_none)
    {
        q30_triforce_script(id2, q30_tf);
        return;
    }
    
    int f=0;
    int x2=0;
    int curtain_x=0;
    int c=0;
    
    do
    {
        q30_triforce_script(id2, q30_tf);

        if(f==40)
        {
            actiontype oldaction = action;
            ALLOFF(!q30_tf_msgs, false);
            action=oldaction;                                      // have to reset this flag
        }
        
        if(f>=40 && f<88)
        {
            // (2.55/3.0: every 8th frame, and never with flash reduction or qr_EPILEPSY on, as upstream 3.0)
            const bool q30_flash = q30_active() ? !(epilepsyFlashReduction || q30_quest_rule(169)) && (f&7)==0
                                   : (f&((epilepsyFlashReduction) ? 6 : 3))==0;

            if(get_bit(quest_rules,qr_FADE))
            {
                if(q30_flash)
                {
                    fade_interpolate(RAMpal,flash_pal,RAMpal,42,0,CSET(6)-1);
                    refreshpal=true;
                }
                
                if((f&3)==2)
                {
                    loadpalset(0,0);
                    loadpalset(1,1);
                    loadpalset(5,5);
                    
                    if(currscr<128) loadlvlpal(DMaps[currdmap].color);
                    else loadlvlpal(0xB); // TODO: Cave/Item Cellar distinction?
                }
            }
            else
            {
                if(q30_active() ? q30_flash : (f&((epilepsyFlashReduction) ? 10 : 7))==0)
                {
                    for(int cs2=2; cs2<5; cs2++)
                    {
                        for(int i=1; i<16; i++)
                        {
                            RAMpal[CSET(cs2)+i]=flash_pal[CSET(cs2)+i];
                        }
                    }
                    
                    refreshpal=true;
                }
                
                if((f&7)==4)
                {
                    if(currscr<128) loadlvlpal(DMaps[currdmap].color);
                    else loadlvlpal(0xB);
                    
                    loadpalset(5,5);
                }
            }
        }
        
        if(itemsbuf[id2].flags & ITEM_GAMEDATA)
        {
            if(f==q30_tf_refill)
            {
                refill_what=REFILL_ALL;
                refill_why=id2;
                StartRefill(REFILL_ALL);
                refill();
            }
            
            if(f==q30_tf_refill+1)
            {
                if(refill())
                {
                    --f;
                }
            }
        }
        
        if(itemsbuf[id2].flags & ITEM_FLAG1) // Warp out flag
        {
            if(f>=208 && f<288)
            {
                ++x2;
                
                switch(++c)
                {
                case 5:
                    c=0;
                    
                case 0:
                case 2:
                case 3:
                    ++x2;
                    break;
                }
            }
            
            do_dcounters();
            
            if(f<288)
            {
                curtain_x=x2&0xF8;
                draw_screen_clip_rect_x1=curtain_x;
                draw_screen_clip_rect_x2=255-curtain_x;
                draw_screen_clip_rect_y1=0;
                draw_screen_clip_rect_y2=zc_view_h-1;
                //draw_screen_clip_rect_show_link=true;
                //draw_screen(tmpscr);
            }
        }
        
        draw_screen(tmpscr);
        //this causes bugs
        //the subscreen appearing over the curtain effect should now be fixed in draw_screen
        //so this is not necessary -DD
        //put_passive_subscr(framebuf,&QMisc,0,passive_subscreen_offset,false,false);
        
        advanceframe(true);
        ++f;
    }
    while(f<q30_tf_len || zc_session_value(SV_TUNE, (!q30_tf_nomidi && midi_pos > 0) || (!q30_tf_music && zcmusic!=NULL && zcmusic->position<800))!=0);   // 800 may not be just right, but it works
    
    action=none;
    holdclk=0;
    draw_screen_clip_rect_x1=0;
    draw_screen_clip_rect_x2=255;
    draw_screen_clip_rect_y1=0;
    draw_screen_clip_rect_y2=zc_view_h-1;
    //draw_screen_clip_rect_show_link=true;
    show_subscreen_items=true;
    
    //Warp Link out of item cellars, in 2.10 and earlier quests. -Z ( 16th January, 2019 )
    // (2.55/3.0: with qr_SIDEVIEWTRIFORCECELLAR)
    if(itemsbuf[id2].flags & ITEM_FLAG1 && ( (q30_active() ? q30_quest_rule(167) : quest_header_zelda_version < 0x250) ? ( currscr < MAPSCRS192b136 ) : (currscr < MAPSCRSNORMAL) ) )
    {
        sdir=dir;
        dowarp(1,0); //side warp
    }
    else if(!q30_tf_music)
        playLevelMusic();
}

// The death tint's grey level the way the x64 build has always computed it: /fp:fast factors
// r*0.4 + g*0.6 + b*0.4 into (r+b)*0.4 + g*0.6, each product rounded on its own. The volatile
// temps hold every compiler and CPU to that (GCC/Clang would add the three products as written,
// and ARM64 would fuse a product into the add), so the tint is the same everywhere.
static int red_shift_level(const RGB &c)
{
    volatile double rb = (c.r + c.b) * 0.4;
    volatile double g = c.g * 0.6;
    const int level = int(rb + g)>>1;
    return zc_min(level,31);
}

void red_shift()
{
    int tnum=176;
    
    // set up the new palette
    for(int i=CSET(2); i < CSET(4); i++)
    {
        int r = (i-CSET(2)) << 1;
        RAMpal[i+tnum].r = r;
        RAMpal[i+tnum].g = r >> 3;
        RAMpal[i+tnum].b = r >> 4;
    }
    
    // color scale the game screen (the rows shown: 168, or 176 with the 232-row picture)
    for(int y=0; y<zc_field_h(); y++)
    {
        for(int x=0; x<256; x++)
        {
            int c = framebuf->line[y+playing_field_offset][x];
            int r = red_shift_level(RAMpal[c]);
            framebuf->line[y+playing_field_offset][x] = (c ? (r+tnum+CSET(2)) : 0);
        }
    }
    
    refreshpal = true;
}



void setup_red_screen_old()
{
    clear_bitmap(framebuf);
    rectfill(scrollbuf, 0, 0, 255, 167, 0);
    
    if(tmpscr->flags7&fLAYER2BG) do_layer(scrollbuf,1, tmpscr, 0, playing_field_offset, 2);
    
    if(tmpscr->flags7&fLAYER3BG) do_layer(scrollbuf,2, tmpscr, 0, playing_field_offset, 2);
    
    putscr(scrollbuf, 0, 0, tmpscr);
    putscrdoors(scrollbuf,0,0,tmpscr);
    blit(scrollbuf, framebuf, 0, 0, 0, playing_field_offset, 256, 168);
    do_layer(framebuf,0, tmpscr, 0, 0, 2);
    
    if(!(tmpscr->flags7&fLAYER2BG)) do_layer(framebuf,1, tmpscr, 0, 0, 2);
    
    do_layer(framebuf,-2, tmpscr, 0, 0, 2);
    
    if(!(msgdisplaybuf->clip))
    {
        masked_blit(msgdisplaybuf, framebuf,0,0,0,playing_field_offset, 256,168);
    }
    
    if(!(pricesdisplaybuf->clip))
    {
        masked_blit(pricesdisplaybuf, framebuf,0,0,0,playing_field_offset, 256,168);
    }
    
    //red shift
    // color scale the game screen
    for(int y=0; y<168; y++)
    {
        for(int x=0; x<256; x++)
        {
            int c = framebuf->line[y+playing_field_offset][x];
            int r = red_shift_level(RAMpal[c]);
            framebuf->line[y+playing_field_offset][x] = (c ? (r+CSET(2)) : 0);
        }
    }
    
    //  Link->draw(framebuf);
    blit(framebuf,scrollbuf, 0, playing_field_offset, 256, playing_field_offset, 256, 168);
    
    clear_bitmap(framebuf);
    
    if(!((tmpscr->layermap[2]==0||(tmpscr->flags7&fLAYER3BG))
            && tmpscr->layermap[3]==0
            && tmpscr->layermap[4]==0
            && tmpscr->layermap[5]==0
            && !overheadcombos(tmpscr)))
    {
        if(!(tmpscr->flags7&fLAYER3BG)) do_layer(framebuf,2, tmpscr, 0, 0, 2);
        
        do_layer(framebuf,3, tmpscr, 0, 0, 2);
        do_layer(framebuf,-1, tmpscr, 0, 0, 2);
        do_layer(framebuf,4, tmpscr, 0, 0, 2);
        do_layer(framebuf,5, tmpscr, 0, 0, 2);
        
        //do an AND masked blit for messages on top of layers
        if(!(msgdisplaybuf->clip) || !(pricesdisplaybuf->clip))
        {
            for(int y=0; y<168; y++)
            {
                for(int x=0; x<256; x++)
                {
                    int c1 = framebuf->line[y+playing_field_offset][x];
                    int c2 = msgdisplaybuf->line[y][x];
                    int c3 = pricesdisplaybuf->line[y][x];
                    
                    if(c1 && c3)
                    {
                        framebuf->line[y+playing_field_offset][x] = c3;
                    }
                    else if(c1 && c2)
                    {
                        framebuf->line[y+playing_field_offset][x] = c2;
                    }
                }
            }
        }
        
        //red shift
        // color scale the game screen
        for(int y=0; y<168; y++)
        {
            for(int x=0; x<256; x++)
            {
                int c = framebuf->line[y+playing_field_offset][x];
                int r = red_shift_level(RAMpal[c]);
                framebuf->line[y+playing_field_offset][x] = r+CSET(2);
            }
        }
    }
    
    blit(framebuf,scrollbuf, 0, playing_field_offset, 0, playing_field_offset, 256, 168);
    
    // set up the new palette
    for(int i=CSET(2); i < CSET(4); i++)
    {
        int r = (i-CSET(2)) << 1;
        RAMpal[i].r = r;
        RAMpal[i].g = r >> 3;
        RAMpal[i].b = r >> 4;
    }
    
    refreshpal = true;
}



void slide_in_color(int color)
{
    for(int i=1; i<16; i+=3)
    {
        RAMpal[CSET(2)+i+2] = RAMpal[CSET(2)+i+1];
        RAMpal[CSET(2)+i+1] = RAMpal[CSET(2)+i];
        RAMpal[CSET(2)+i]   = NESpal(color);
    }
    
    refreshpal=true;
}

void LinkClass::gameover()
{
    int f=0;
    // 2.55/3.0 without qr_HARDCODED_ENEMY_ANIMS (upstream heroDeathAnimation): Link's dying sprite
    // plays its own animation, however long it is
    const bool sprite_death = q30_active() && !q30_compat_rule(242);
    int deathclk = 0, deathfrm = 0;

    // (2.55/3.0: q30_dead_fall, set as Link dies, keeps a pit fall's sprite through it)
    action=none;
    Playing=false;
    
    if(!debug_enabled)
    {
        Paused=false;
    }
    
    game->set_deaths(zc_min(game->get_deaths()+1,999));
    dir=down;
    music_stop();
    kill_sfx();
    attackclk=hclk=superman=0;
    scriptcoldet = 1;
    
    for(int i=0; i<16; i++) miscellaneous[i] = 0;
    
    //get rid off all sprites but Link
    guys.clear();
    items.clear();
    Ewpns.clear();
    Lwpns.clear();
    Sitems.clear();
    chainlinks.clear();
    decorations.clear();
    
    playing_field_offset=original_playing_field_offset; // otherwise, red_shift() may go past the bottom of the screen
    quakeclk=wavy=0;
    
    //in original Z1, Link marker vanishes at death.
    //code in subscr.cpp, put_passive_subscr checks the following value.
    //color 255 is a GUI color, so quest makers shouldn't be using this value.
    //Also, subscreen is static after death in Z1.
    int tmp_link_dot = QMisc.colors.link_dot;
    QMisc.colors.link_dot = 255;
    //doesn't work
    //scrollbuf is tampered with by draw_screen()
    //put_passive_subscr(scrollbuf, &QMisc, 256, passive_subscreen_offset, false, false);//save this and reuse it.
    BITMAP *subscrbmp = create_bitmap_ex(8, framebuf->w, framebuf->h);
    clear_bitmap(subscrbmp);
    put_passive_subscr(subscrbmp, &QMisc, 0, passive_subscreen_offset, false, sspUP);
    QMisc.colors.link_dot = tmp_link_dot;
    
    do
    {
        if(f<254)
        {
            if(f<=32)
            {
                hclk=(32-f);
            }
            
            if(f>=62 && f<138)
            {
                switch((f-62)%20)
                {
                case 0:
                    dir=right;
                    break;
                    
                case 5:
                    dir=up;
                    break;
                    
                case 10:
                    dir=left;
                    break;
                    
                case 15:
                    dir=down;
                    break;
                }
                
                linkstep();
            }
            
            if(f>=194 && f<208)
            {
                if(f==194)
                    action = dying;
                    
                extend = 0;
                cs = wpnsbuf[iwDeath].csets&15;
                tile = wpnsbuf[iwDeath].tile;
                
                if(sprite_death)    // 2.55/3.0 (upstream): the death sprite's own frames and speed
                {
                    tile += deathfrm;
                    f = 206;
                    
                    if(++deathclk >= wpnsbuf[iwDeath].speed)
                    {
                        deathclk = 0;
                        
                        if(++deathfrm >= wpnsbuf[iwDeath].frames)
                        {
                            f = 208;
                            deathfrm = 0;
                        }
                    }
                }
                else if(BSZ)
                {
                    tile += (f-194)/3;
                }
                else if(f>=204)
                {
                    ++tile;
                }
            }
            
            if(f==208)
                dontdraw = true;
                
            if(get_bit(quest_rules,qr_FADE))
            {
                if(f < 170)
                {
                    if(f<60)
                    {
                        draw_screen(tmpscr);
                        //reuse our static subscreen
                        set_clip_rect(framebuf, 0, 0, framebuf->w, framebuf->h);
                        blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
                    }
                    
                    if(f==60)
                    {
                        red_shift();
                        create_rgb_table_range(&rgb_table, RAMpal, 208, 239, NULL);
                        create_zc_trans_table(&trans_table, RAMpal, 128, 128, 128);
                        memcpy(&trans_table2, &trans_table, sizeof(COLOR_MAP));
                        
                        for(int q=0; q<PAL_SIZE; q++)
                        {
                            trans_table2.data[0][q] = q;
                            trans_table2.data[q][q] = q;
                        }
                    }
                    
                    if(f>=60 && f<=169)
                    {
                        draw_screen(tmpscr);
                        //reuse our static subscreen
                        blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
                        red_shift();
                        
                    }
                    
                    if(f>=139 && f<=169)//fade from red to black
                    {
                        fade_interpolate(RAMpal,black_palette,RAMpal, (f-138)<<1, 224, 255);
                        create_rgb_table_range(&rgb_table, RAMpal, 208, 239, NULL);
                        create_zc_trans_table(&trans_table, RAMpal, 128, 128, 128);
                        memcpy(&trans_table2, &trans_table, sizeof(COLOR_MAP));
                        
                        for(int q=0; q<PAL_SIZE; q++)
                        {
                            trans_table2.data[0][q] = q;
                            trans_table2.data[q][q] = q;
                        }
                        
                        refreshpal=true;
                    }
                }
                else //f>=170
                {
                    if(f==170)//make Link grayish
                    {
                        fade_interpolate(RAMpal,black_palette,RAMpal,64, 224, 255);
                        
                        for(int i=CSET(6); i < CSET(7); i++)
                        {
                            int g = (RAMpal[i].r + RAMpal[i].g + RAMpal[i].b)/3;
                            RAMpal[i] = _RGB(g,g,g);
                        }
                        
                        refreshpal = true;
                    }
                    
                    //draw only link. otherwise black layers might cover him.
                    rectfill(framebuf,0,playing_field_offset,255,zc_field_h()-1+playing_field_offset,0);
                    draw(framebuf);
                    blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
                }
            }
            else //!qr_FADE
            {
                if(f==58)
                {
                    for(int i = 0; i < 96; i++)
                        tmpscr->cset[i] = 3;
                        
                    for(int j=0; j<6; j++)
                        if(tmpscr->layermap[j]>0)
                            for(int i=0; i<96; i++)
                                tmpscr2[j].cset[i] = 3;
                }
                
                if(f==59)
                {
                    for(int i = 96; i < 176; i++)
                        tmpscr->cset[i] = 3;
                        
                    for(int j=0; j<6; j++)
                        if(tmpscr->layermap[j]>0)
                            for(int i=96; i<176; i++)
                                tmpscr2[j].cset[i] = 3;
                }
                
                if(f==60)
                {
                    for(int i=0; i<176; i++)
                    {
                        tmpscr->cset[i] = 2;
                    }
                    
                    for(int j=0; j<6; j++)
                        if(tmpscr->layermap[j]>0)
                            for(int i=0; i<176; i++)
                                tmpscr2[j].cset[i] = 2;
                                
                    for(int i=1; i<16; i+=3)
                    {
                        RAMpal[CSET(2)+i]   = NESpal(0x17);
                        RAMpal[CSET(2)+i+1] = NESpal(0x16);
                        RAMpal[CSET(2)+i+2] = NESpal(0x26);
                    }
                    
                    refreshpal=true;
                }
                
                if(f==139)
                    slide_in_color(0x06);
                    
                if(f==149)
                    slide_in_color(0x07);
                    
                if(f==159)
                    slide_in_color(0x0F);
                    
                if(f==169)
                {
                    slide_in_color(0x0F);
                    slide_in_color(0x0F);
                }
                
                if(f==170)
                {
                    for(int i=1; i<16; i+=3)
                    {
                        RAMpal[CSET(6)+i]   = NESpal(0x10);
                        RAMpal[CSET(6)+i+1] = NESpal(0x30);
                        RAMpal[CSET(6)+i+2] = NESpal(0x00);
                        refreshpal = true;
                    }
                }
                
                if(f < 169)
                {
                    draw_screen(tmpscr);
                    //reuse our static subscreen
                    blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
                }
                else
                {
                    //draw only link. otherwise black layers might cover him.
                    rectfill(framebuf,0,playing_field_offset,255,zc_field_h()-1+playing_field_offset,0);
                    draw(framebuf);
                    blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
                }
            }
        }
        else if(f<350)//draw 'GAME OVER' text
        {
            // 2.55/3.0 (upstream 3.0): instant reload or continue on death, else GAME OVER in the
            // game over screen's text colour on its background
            const bool newer = q30_active();
            const bool respawn = newer && q30_quest_rule(207), cont = newer && q30_quest_rule(224);   // qr_INSTANT_RESPAWN, qr_INSTANT_CONTINUE
            
            if(respawn != cont)
            {
                Quit = respawn ? qRELOAD : qCONT;
                skipcont = 1;
                clear_bitmap(framebuf);
                blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
            }
            else if(newer)
            {
                clear_to_color(framebuf,q30_gameover_screen_setting(0));
                blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
                textout_ex(framebuf,zfont,"GAME OVER",96,playing_field_offset+80,q30_gameover_screen_setting(1),-1);
            }
            else
            {
                clear_bitmap(framebuf);
                blit(subscrbmp,framebuf,0,0,0,0,256,passive_subscreen_height);
                textout_ex(framebuf,zfont,"GAME OVER",96,playing_field_offset+80,1,-1);
            }
        }
        else
        {
            clear_bitmap(framebuf);
        }
        
        //SFX... put them all here
        switch(f)
        {
        case   0:
            sfx(q30_hero_hurt_sfx(),pan(int(x)));
            break;
            
        case  60:
            sfx(WAV_SPIRAL);
            break;
            
        case 194:
            sfx(WAV_MSG);
            break;
        }
        
        advanceframe(true);
        ++f;
    }
    while(f<353 && !Quit);
    
    destroy_bitmap(subscrbmp);
    action=none;
    dontdraw=false;
    q30_dead_fall = 0;
}


void LinkClass::ganon_intro()
{
    /*
    ************************
    * GANON INTRO SEQUENCE *
    ************************
    -25 DOT updates
    -24 LINK in
    0 TRIFORCE overhead - code begins at this point (f == 0)
    47 GANON in
    58 LIGHT step
    68 LIGHT step
    78 LIGHT step
    255 TRIFORCE out
    256 TRIFORCE in
    270 TRIFORCE out
    271 GANON out, LINK face up
    */
    loaded_guys=true;
    loaditem();
    
    if(game->lvlitems[dlevel]&liBOSS)
    {
        return;
    }
    
    dir=down;
    if ( !isSideview() )
    {
	fall = 0; //Fix midair glitch on holding triforce. -Z
	z = 0;
	fakez = fakefall = 0;
    }
    action=landhold2;
    holditem=getItemID(itemsbuf,itype_triforcepiece, 1);
    //not good, as this only returns the highest level that Link possesses. -DD
    //getHighestLevelOfFamily(game, itemsbuf, itype_triforcepiece, false));
    
    for(int f=0; f<271 && !Quit; f++)
    {
        if(f==47)
        {
            music_stop();
            stop_sfx(WAV_ROAR);
            sfx(WAV_GASP);
            sfx(WAV_GANON);
            int Id=0;
            
            for(int i=0; i<eMAXGUYS; i++)
            {
                if(guysbuf[i].flags2&eneflag_ganon)
                {
                    Id=i;
                    break;
                }
            }
            
            if(current_item(itype_ring))
            {
                addenemy(160,96,Id,0);
            }
            else
            {
                addenemy(80,32,Id,0);
            }
        }
        
        if(f==48)
        {
            lighting(true,true); // Hmm. -L
            f += 30;
        }
        
        //NES Z1, the triforce vanishes for one frame in two cases
        //while still showing Link's two-handed overhead sprite.
        if(f==255 || f==270)
        {
            holditem=-1;
        }
        
        if(f==256)
        {
            holditem=getItemID(itemsbuf,itype_triforcepiece,1);
        }
        
        draw_screen(tmpscr);
        advanceframe(true);
        
        if(rSbtn())
        {
            conveyclk=3;
            int tmp_subscr_clk = frame;
            if(!q30_no_active_subscreen())
                dosubscr(&QMisc);
            newscr_clk += frame - tmp_subscr_clk;
        }
        
    }
    
    action=none;
    dir=up;
    
    if((!getmapflag() || q30_below_returns()) && (tunes[MAXMIDIS-1].data))
        jukebox(MAXMIDIS-1);
    else
        playLevelMusic();
        
    currcset=DMaps[currdmap].color;
    if ( !get_bit(quest_rules, qr_NOGANONINTRO) ) 
    {
	    dointro();
    }
    cont_sfx(WAV_ROAR);
}

void LinkClass::saved_Zelda()
{
	
    Playing=Paused=false;
    action=won;
    Quit=qWON;
    hclk=0;
    x = 136;
    y = (isdungeon() && currscr<128) ? 75 : 73;
    z = fall = spins = 0;
    dir=left;
}

void LinkClass::reset_swordcharge()
{
    charging=spins=tapping=0;
}

void LinkClass::reset_hookshot()
{
    // (2.55/3.0: upstream leaves a walking Link walking, so a script turning him each frame
    // doesn't stop his walk animation)
    if(action!=rafting && action!=landhold1 && action!=landhold2 && !(action==walking && q30_active()))
    {
        action=none;
    }
    
    hookshot_frozen=false;
    hookshot_used=false;
    pull_link=false;
    add_chainlink=false;
    del_chainlink=false;
    hs_fix=false;
    Lwpns.del(Lwpns.idFirst(wHSHandle));
    Lwpns.del(Lwpns.idFirst(wHookshot));
    chainlinks.clear();
    int index=directItem>-1 ? directItem : current_item_id(itype_hookshot);
    
    if(index>=0)
    {
        stop_sfx(itemsbuf[index].usesound);
    }
    
    hs_xdist=0;
    hs_ydist=0;
}


bool LinkClass::can_deploy_ladder()
{
    bool ladderallowed = ((!get_bit(quest_rules,qr_LADDERANYWHERE) && tmpscr->flags&fLADDER) || isdungeon()
                          || (get_bit(quest_rules,qr_LADDERANYWHERE) && !(tmpscr->flags&fLADDER)));
    return (current_item_id(itype_ladder)>-1 && ladderallowed && !ilswim && q30_hz()==0 && !(hoverclk && q30_active()) &&
            (!isSideview() || ON_SIDEPLATFORM));
}

void LinkClass::reset_ladder()
{
    const bool was = ladderx || laddery;
    ladderx=laddery=0;

    if(was && q30_aw_on && q30_pit_check_slide() != -1)     // (3.0: a cutscene's walk goes on over the pit)
        q30_try_hover();
}
