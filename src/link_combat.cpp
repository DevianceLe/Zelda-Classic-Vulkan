//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  link_combat.cpp
//
//  Link's attacks and what hits him: sword strokes, item use, shields, damage and rings.
//  (part of link.cpp until X.18)
//
//--------------------------------------------------------

#include "link_local.h"

// The Stone of Agony reacts to these flags.
bool LinkClass::agonyflag(int flag)
{
    switch(flag)
    {
    case mfWHISTLE:
    case mfBCANDLE:
    case mfARROW:
    case mfBOMB:
    case mfSBOMB:
    case mfBRANG:
    case mfMBRANG:
    case mfFBRANG:
    case mfSARROW:
    case mfGARROW:
    case mfRCANDLE:
    case mfWANDFIRE:
    case mfDINSFIRE:
    case mfWANDMAGIC:
    case mfREFMAGIC:
    case mfREFFIREBALL:
    case mfSWORD:
    case mfWSWORD:
    case mfMSWORD:
    case mfXSWORD:
    case mfSWORDBEAM:
    case mfWSWORDBEAM:
    case mfMSWORDBEAM:
    case mfXSWORDBEAM:
    case mfHOOKSHOT:
    case mfWAND:
    case mfHAMMER:
    case mfSTRIKE:
        return true;
    }
    
    return false;
}


// Find the attack power of the current melee weapon.
// The Whimsical Ring is applied on a target-by-target basis.
int LinkClass::weaponattackpower()
{
    // 2.55/3.0 (upstream): a Cane of Byrna's stab has its attribute 4 as its power, and a spin attack
    // or quake hammer multiplies by the scroll it was made with
    if(q30_active())
    {
        const int type = attack==wCByrna ? itype_cbyrna : attack==wWand ? itype_wand : attack==wHammer ? itype_hammer : itype_sword;
        const int item = (directWpn>-1 && itemsbuf[directWpn].family==type) ? directWpn : current_item_id(type);

        if(item < 0)
            return 0;

        int p = attack==wCByrna ? (int)itemsbuf[item].misc4 : itemsbuf[item].power;

        if(spins > 0)
        {
            const int scroll = q30_spin_scroll > -1 ? q30_spin_scroll : current_item_id(attack==wHammer ? itype_quakescroll
                               : (spins>5 || current_item_id(itype_spinscroll) < 0) ? itype_spinscroll2 : itype_spinscroll);

            if(scroll > -1)
                p *= itemsbuf[scroll].power;
        }
        else
            q30_spin_scroll = -1;

        return p;
    }

    int power = directWpn>-1 ? itemsbuf[directWpn].power : (current_item_power(attack==wWand ? itype_wand : attack==wHammer ? itype_hammer : itype_sword));
    
    // Multiply it by the power of the spin attack/quake hammer, if applicable.
    power *= (spins>0 ? itemsbuf[current_item_id(attack==wHammer ? itype_quakescroll : (spins>5 || current_item_id(itype_spinscroll) < 0) ? itype_spinscroll2 : itype_spinscroll)].power : 1);
    return power;
}

// separate case for sword/wand/hammer/slashed weapons only
// the main weapon checking is in the global function check_collisions()
void LinkClass::checkstab()
{
    if(action!=attacking || (attack!=wSword && attack!=wWand && attack!=wHammer && attack!=wCByrna && attack!=wFire)
            || (attackclk<=4))
        return;
        
    weapon *w=NULL;
    
    int wx=0,wy=0,wz=0,wxsz=0,wysz=0;
    bool found = false;
    
    for(int i=0; i<Lwpns.Count(); i++)
    {
        w = (weapon*)Lwpns.spr(i);
        
        if(w->id == (attack==wCByrna || attack==wFire ? wWand : attack))  // Kludge: Byrna and Candle sticks are wWand-type.
        {
            found = true;
            
            // Position the sword as Link slashes with it.
            if(w->id!=wHammer)
                positionSword(w,w->parentitem);
                
            wx=w->x;
            wy=w->y;
            wz=w->z;
            wxsz = w->hxsz;
            wysz = w->hysz;
            break;
        }
    }
    
    if(attack==wSword && attackclk>=14 && charging==0)
        return;
        
    if(!found)
        return;
        
    if(attack==wCByrna||attack==wFire)
        return;
        
    if(attack==wHammer)
    {
        if(attackclk<15)
        {
            switch(w->dir)
            {
            case up:
                wx=x-1;
                wy=y-4;
                break;
                
            case down:
                wx=x+8;
                wy=y+28;
                break; // This is consistent with 2.10
                
            case left:
                wx=x-13;
                wy=y+14;
                break;
                
            case right:
                wx=x+21;
                wy=y+14;
                break;
            }
            
            if(attackclk==12 && q30_hz()==0 && sideviewhammerpound())
            {
		//decorations.add(new dHammerSmack((fix)wx, (fix)wy, dHAMMERSMACK, 0));
                   
		/* The hammer smack sprites weren't being positioned properly if Link changed directions on the same frame that they are created.
		
                switch(dir)
                {
                case up:
                    decorations.add(new dHammerSmack(x-1, y-4, dHAMMERSMACK, 0));
                    break;
                    
                case down:
                    decorations.add(new dHammerSmack(x+8, y+28, dHAMMERSMACK, 0));
                    break;
                    
                case left:
                    decorations.add(new dHammerSmack(x-13, y+14, dHAMMERSMACK, 0));
                    break;
                    
                case right:
                    decorations.add(new dHammerSmack(x+21, y+14, dHAMMERSMACK, 0));
                    break;
                }
		*/
            }
            
            return;
        }
        else if(attackclk==15)
        {
            // Hammer's reach needs adjusted slightly for backward compatibility
            if(w->dir==up)
                w->hyofs-=1;
            else if(w->dir==left)
                w->hxofs-=2;
        }
    }
    
    // The return of Spaghetti Code Constants!
    int itype = (attack==wWand ? itype_wand : itype_sword);
    int itemid = (directWpn>-1 && itemsbuf[directWpn].family==itype) ? directWpn : current_item_id(itype);
    itemid = vbound(itemid, 0, q30_items_end()-1);
    
    // The sword offsets aren't based on anything other than what felt about right
    // compared to the NES game and what mostly kept it from hitting things that
    // should clearly be out of range. They could probably still use more tweaking.
    // Don't use 2.10 for reference; it's pretty far off.
    // - Saf
    
    if(game->get_canslash() && (attack==wSword || attack==wWand) && itemsbuf[itemid].flags & ITEM_FLAG4)
    {
        switch(w->dir)
        {
        case up:
            if(attackclk<8)
            {
                wy-=4;
            }
            
            break;
            
        case down:
            //if(attackclk<8)
        {
            wy-=2;
        }
        break;
        
        case left:
        
            //if(attackclk<8)
        {
            wx+=2;
        }
        
        break;
        
        case right:
        
            //if(attackclk<8)
        {
            wx-=3;
            //wy+=((spins>0 || get_bit(quest_rules, qr_SLASHFLIPFIX)) ? -4 : 4);
        }
        
        break;
        }
    }
    
    switch(w->dir)
    {
    case up:
        wx+=2;
        break;
        
    case down:
        break;
        
    case left:
        wy-=3;
        break;
        
    case right:
        wy-=3;
        break;
    }
    
    wx+=w->hxofs;
    wy+=w->hyofs;
    wy-=w->q30_fz_px();

    // 2.55/3.0 (upstream checkstab): the melee item's own flags replace qr_NOWANDMELEE and
    // qr_NOITEMMELEE: flag 3 of a wand, hammer or Cane of Byrna means no contact damage, flag 7
    // of the item means it doesn't collect items
    int q30_mid = -1;

    if(q30_active())
    {
        const int t = attack==wWand ? itype_wand : attack==wSword ? itype_sword : attack==wCByrna ? itype_cbyrna : itype_hammer;
        q30_mid = (directWpn>-1 && itemsbuf[directWpn].family==t) ? directWpn : current_item_id(t);
    }

    const bool q30_nomelee = q30_mid > -1 && q30_item_flag(q30_mid, ITEM_FLAG3);
    const bool wand_nomelee = q30_active() ? q30_nomelee : get_bit(quest_rules,qr_NOWANDMELEE) != 0;
    const bool q30_byrna = q30_active() && attack==wCByrna;
    const bool q30_notrig = q30_active() && q30_weapon_no_triggers(w);     // (weapon->NoTriggers: no combos below)

    for(int i=0; i<guys.Count(); i++)
    {
        // So that Link can actually hit peahats while jumping, his weapons' hzsz becomes 16 in midair.
        if((guys.spr(i)->hit(wx,wy,wz,wxsz,wysz,wz>0?16:8) && ((attack!=wWand && !q30_byrna && !(q30_active() && attack==wHammer)) || !wand_nomelee))
                || ((attack==wWand || q30_byrna) && guys.spr(i)->hit(wx,wy-8,z,16,24,z>8) && !wand_nomelee)
                || (attack==wHammer && guys.spr(i)->hit(wx,wy-8,z,16,24,z>0?16:8) && !(q30_active() && q30_nomelee)))
        {
            // Checking the whimsical ring for every collision check causes
            // an odd bug. It's much more likely to activate on a 0-damage
            // weapon, since a 0-damage hit won't make the enemy invulnerable
            // to damaging hits in the following frames.
            
            int whimsyid = current_item_id(itype_whimsicalring);
            int whimsypower = 0;
            
            if(whimsyid>-1)
            {
                whimsypower = zc_game_rand()%zc_max(itemsbuf[current_item_id(itype_whimsicalring)].misc1,1) ?
                              0 : current_item_power(itype_whimsicalring);
            }
            
            int q30_dmg = weaponattackpower() + whimsypower;
            const int q30_atkring = q30_current_item_paid(267);     // 2.55/3.0: the Attack Ring (-1 for 2.53)

            if(q30_atkring > -1)
                q30_dmg = q30_dmg * itemsbuf[q30_atkring].misc2 + itemsbuf[q30_atkring].misc1;

            int h = hit_enemy(i,attack,q30_dmg*zc_hero_dmgmult(),wx,wy,dir,directWpn);

            if(h < 0)
                q30_npc_hit(guys.spr(i), w);    // (npc->HitBy[]; nothing in 2.53 quests)
            
            if(h<0 && whimsypower)
            {
                sfx(itemsbuf[whimsyid].usesound);
            }
            
            if(h && charging>0)
            {
                attackclk = SWORDTAPFRAME;
                spins=0;
            }
            
            if(h && hclk==0 && inlikelike != 1 && !q30_quest_rule(300))     // (qr_DYING_ENEMIES_IGNORE_STUN)
            {
                if(GuyHit(i,x+7,y+7-q30_fz(),z,2,2,hzsz)!=-1)
                {
                    hitlink(i);
                }
            }
            
            if(h==2 || (h==-2 && q30_active()))
                break;
        }
    }
    
    if(q30_active() ? (q30_mid > -1 ? !q30_item_flag(q30_mid, Q30_ITEM_FLAG7) : !get_bit(quest_rules,qr_NOITEMMELEE))
                    : !get_bit(quest_rules,qr_NOITEMMELEE))
    {
        for(int j=0; j<items.Count(); j++)
        {
            // 2.55/3.0: what can be grabbed (pickup 8192) goes at once, and nothing that sinks
            const bool q30_grab = q30_active() && (((item*)items.spr(j))->pickup & 8192);

            if((((item*)items.spr(j))->pickup & ipTIMER) || q30_grab)
            {
                if((((item*)items.spr(j))->clk2 >= q30_item_spawn_flicker() || q30_grab) && !q30_sprite_sinks(items.spr(j)))
                {
                    // 2.55+ bottle fillers can't be taken without an empty bottle to fill
                    if(q30_item_family(items.spr(j)->id) == 271 && q30_active() && !q30_has_bottle(0))
                        continue;

                    if(items.spr(j)->hit(wx,wy,z,wxsz,wysz,1) || (attack==wWand && items.spr(j)->hit(x,y-8-q30_fz(),z,wxsz,wysz,1))
                            || (attack==wHammer && items.spr(j)->hit(x,y-8-q30_fz(),z,wxsz,wysz,1)))
                    {
                        int pickup = ((item*)items.spr(j))->pickup;
                        Q30PickupString q30_pstr = q30_item_string(items.spr(j)->id, items.spr(j)->getUID());
                        
                        // 2.55/3.0 quests: COLLECT_ITEM for an item the sword, wand or hammer
                        // touches (upstream HeroClass::checkstab: how 1, melee; the weapon). A
                        // script may change the item taken and its pickup flags, or cancel it.
                        if(q30_generic_listening(Z30EV_COLLECT_ITEM))
                        {
                            const long it_uid = items.spr(j)->getUID();
                            long ev[8] = { items.spr(j)->id * 10000L, pickup * 10000L, q30_pstr.str * 10000L, q30_pstr.flags * 10000L, 0, it_uid, 1 * 10000L, w->getUID() };
                            q30_throw_generic_event(Z30EV_COLLECT_ITEM, ev, 8);

                            if(ev[4])
                                continue;

                            if((j = q30_sprite_index(items, j, it_uid)) < 0)
                                break;      // a script removed the item

                            if(ev[0] / 10000 >= 0 && ev[0] / 10000 < q30_items_end())
                                items.spr(j)->id = ev[0] / 10000;   // the item taken (the sprite goes below)

                            pickup = (pickup & (ipCHECK|ipDUMMY)) | (ev[1] / 10000);
                            q30_pstr.str = ev[2] / 10000;
                            q30_pstr.flags = ev[3] / 10000;
                        }

                        // (a 3.0 scrolling region: the state is its own screen's, as upstream's screen_spawned)
                        const int q30_home = homescr;

                        if(q30_region_sprite_screen(items.spr(j)->getUID()) >= 0)
                            homescr = q30_region_sprite_screen(items.spr(j)->getUID());

                        if(pickup&ipONETIME) // set mITEM for one-time-only items
                            setmapflag(mITEM);
                        else if(pickup&ipONETIME2) // set mBELOW flag for other one-time-only items
                            setmapflag();

                        homescr = q30_home;
                        q30_item_pickup_secrets(pickup);    // (2.55/3.0)
                        const int q30_taken = items.spr(j)->id;
                            
                        if(itemsbuf[items.spr(j)->id].collect_script)
                        {
                            q30_run_collect_script(items.spr(j)->id);
                        }
                        
                        q30_item_collected(items.spr(j)->getUID());     // (2.55/3.0: itemsprite->PickupExState, NoSound)
                        getitem(items.spr(j)->id, q30_item_quiet(items.spr(j)->getUID(), false));
                        items.del(j);
                        
                        for(int i=0; i<Lwpns.Count(); i++)
                        {
                            weapon *w2 = (weapon*)Lwpns.spr(i);
                            
                            if(w2->dragging==j)
                            {
                                w2->dragging=-1;
                            }
                            else if(w2->dragging>j)
                            {
                                w2->dragging-=1;
                            }
                        }
                        
                        if(q30_item_pickup_string(q30_pstr, q30_taken, false))  // (2.55/3.0)
                            break;

                        --j;
                    }
                }
            }
        }
    }
    
    if(q30_notrig)
        return;
        
    if(attack==wSword)
    {
        // 2.10 quests: forget the cut tiles on every frame of the swing, so sword
        // triggers and slashable secret combos are checked again each frame.
        if(attackclk == 6 || quest_header_zelda_version == 0x210)
        {
            for(int q=0; q<176; q++)
            {
                set_bit(screengrid,q,0); memset(q30_layer_grid,0,sizeof(q30_layer_grid));
            }
            
            for(int q=0; q<Q30_MAXFFCS; q++)
                set_bit(ffcgrid, q, 0);
        }
        
        if(dir==up && ((int(x)&15)==0))
        {
            check_slash_block(wx,wy);
            check_slash_block(wx,wy+8);
        }
        else if(dir==up && ((int(x)&15)==8||diagonalMovement||q30_no_gridlock()))
        {
            check_slash_block(wx,wy);
            check_slash_block(wx,wy+8);
            check_slash_block(wx+8,wy);
            check_slash_block(wx+8,wy+8);
        }
        
        if(dir==down && ((int(x)&15)==0))
        {
            check_slash_block(wx,wy+wysz-8);
            check_slash_block(wx,wy+wysz);
        }
        else if(dir==down && ((int(x)&15)==8||diagonalMovement||q30_no_gridlock()))
        {
            check_slash_block(wx,wy+wysz-8);
            check_slash_block(wx,wy+wysz);
            check_slash_block(wx+8,wy+wysz-8);
            check_slash_block(wx+8,wy+wysz);
        }
        
        if(dir==left)
        {
            check_slash_block(wx,wy+8);
            check_slash_block(wx+8,wy+8);
        }
        
        if(dir==right)
        {
            check_slash_block(wx+wxsz,wy+8);
            check_slash_block(wx+wxsz-8,wy+8);
        }
    }
    else if(attack==wWand)
    {
        if(attackclk == 5)
        {
            for(int q=0; q<176; q++)
            {
                set_bit(screengrid,q,0); memset(q30_layer_grid,0,sizeof(q30_layer_grid));
            }
            
            for(int q=0; q<Q30_MAXFFCS; q++)
                set_bit(ffcgrid,q, 0);
        }
        
        // cutable blocks
        if(dir==up && (int(x)&15)==0)
        {
            check_wand_block(wx,wy);
            check_wand_block(wx,wy+8);
        }
        else if(dir==up && ((int(x)&15)==8||diagonalMovement||q30_no_gridlock()))
        {
            check_wand_block(wx,wy);
            check_wand_block(wx,wy+8);
            check_wand_block(wx+8,wy);
            check_wand_block(wx+8,wy+8);
        }
        
        if(dir==down && (int(x)&15)==0)
        {
            check_wand_block(wx,wy+wysz-8);
            check_wand_block(wx,wy+wysz);
        }
        else if(dir==down && ((int(x)&15)==8||diagonalMovement||q30_no_gridlock()))
        {
            check_wand_block(wx,wy+wysz-8);
            check_wand_block(wx,wy+wysz);
            check_wand_block(wx+8,wy+wysz-8);
            check_wand_block(wx+8,wy+wysz);
        }
        
        if(dir==left)
        {
            check_wand_block(wx,y+8);
            check_wand_block(wx+8,y+8);
        }
        
        if(dir==right)
        {
            check_wand_block(wx+wxsz,y+8);
            check_wand_block(wx+wxsz-8,y+8);
        }
    }
    
    /*
    int quakescr = current_item_id(itype_quakescroll);
if ( quakescr >= 0 )
{
	
	
}
    */
    else if((attack==wHammer) && ((attackclk==15) || ( spins==1 && attackclk >=15 ))) //quake hammer should be spins == 1
    //else if((attack==wHammer) && (attackclk==15))
    //reverting this, because it breaks multiple-hit pegs
    //else if((attack==wHammer) && (attackclk>=15)) //>= instead of == for time it takes to charge up hammer with quake scrolls.
    {
        // poundable blocks
        for(int q=0; q<176; q++)
        {
            set_bit(screengrid,q,0); memset(q30_layer_grid,0,sizeof(q30_layer_grid));
        }
        
        for(int q=0; q<Q30_MAXFFCS; q++)
            set_bit(ffcgrid, q, 0);

        if(dir==up && q30_quest_rule(605))      // qr_OLD_210_HAMMER_POUND_REACH: from Link, not from the hammer
        {
            wx=int(x);
            wy=int(y)-13;
        }
            
        if(dir==up && (int(x)&15)==0)
        {
            check_pound_block(wx,wy);
            check_pound_block(wx,wy+8);
        }
        else if(dir==up && ((int(x)&15)==8||diagonalMovement||q30_no_gridlock()))
        {
            check_pound_block(wx,wy);
            check_pound_block(wx,wy+8);
            check_pound_block(wx+8,wy);
            check_pound_block(wx+8,wy+8);
        }
        
        if(dir==down && (int(x)&15)==0)
        {
            check_pound_block(wx,wy+wysz-8);
            check_pound_block(wx,wy+wysz);
        }
        else if(dir==down && ((int(x)&15)==8||diagonalMovement||q30_no_gridlock()))
        {
            check_pound_block(wx,wy+wysz-8);
            check_pound_block(wx,wy+wysz);
            check_pound_block(wx+8,wy+wysz-8);
            check_pound_block(wx+8,wy+wysz);
        }
        
        if(dir==left)
        {
            check_pound_block(wx,y+8);
            check_pound_block(wx+8,y+8);
        }
        
        if(dir==right)
        {
            check_pound_block(wx+wxsz,y+8);
            check_pound_block(wx+wxsz-8,y+8);
        }
    }
    
    return;
}

void LinkClass::check_slash_block(int bx, int by)
{
    // (a 3.0 scrolling region: a point past the screen's edge slashes the other screen's combo)
    if(q30_region_point(bx, by, [](int px, int py, void *) -> int { Link.check_slash_block(px, py); return 0; }))
        return;

    q30_slash_layer(bx,by,1);
    q30_slash_layer(bx,by,2);

    //keep things inside the screen boundaries
    bx=vbound(bx, 0, 255);
    by=vbound(by, 0, 176);
    int fx=vbound(bx, 0, 255);
    int fy=vbound(by, 0, 176);
    
    //first things first
    if(attack!=wSword)
        return;
        
    if(q30_hz()>8 || attackclk==SWORDCHARGEFRAME  // is not charging>0, as tapping a wall reduces attackclk but retains charging
            || (attackclk>SWORDTAPFRAME && tapping))
        return;
        
    //find out which combo row/column the coordinates are in
    bx &= 0xF0;
    by &= 0xF0;
    
    int type = COMBOTYPE(bx,by);
    int type2 = FFCOMBOTYPE(fx,fy);
    int flag = MAPFLAG(bx,by);
    int flag2 = MAPCOMBOFLAG(bx,by);
    int flag3 = MAPFFCOMBOFLAG(fx,fy);
    int i = (bx>>4) + by;
    
    if(i > 175)
        return;
        
    bool ignorescreen=false;
    bool ignoreffc=false;
    
    if(get_bit(screengrid, i) != 0)
    {
        ignorescreen = true;
    }
    
    int current_ffcombo = getFFCAt(fx,fy);
    
    if(current_ffcombo == -1 || get_bit(ffcgrid, current_ffcombo) != 0)
    {
        ignoreffc = true;
    }
    
    if(!isCuttableType(type) &&
            (flag<mfSWORD || flag>mfXSWORD) &&  flag!=mfSTRIKE && (flag2<mfSWORD || flag2>mfXSWORD) && flag2!=mfSTRIKE)
    {
        ignorescreen = true;
    }
    
    if(!isCuttableType(type2) &&
            (flag3<mfSWORD || flag3>mfXSWORD) && flag3!=mfSTRIKE)
    {
        ignoreffc = true;
    }
    
    // 2.55/3.0: a combo only general triggers use isn't cut, nor one under a bridge (upstream)
    const int q30_cid = MAPCOMBO(bx,by), q30_cid_ff = current_ffcombo >= 0 ? tmpscr->ffdata[current_ffcombo] : 0;

    if(q30_active())
    {
        if(q30_cut_only_gentrig(q30_cid) || (!q30_cut_old_bridges() && q30_has_bridge_above(fx, fy, 0)))
            ignorescreen = true;

        if(current_ffcombo >= 0 && q30_cut_only_gentrig(q30_cid_ff))
            ignoreffc = true;
    }

    mapscr *s = tmpscr + ((currscr>=128) ? 1 : 0);

    int sworditem = (directWpn>-1 && itemsbuf[directWpn].family==itype_sword) ? itemsbuf[directWpn].fam_type : current_item(itype_sword);
    bool plain_cut = false; // cut to its undercombo (not a secret or trigger flag)
    int q30_nextskip = q30_slash_next_skip(type);  // 2.55+ ->Next combos: 1 skip the 16-31 secret, 2 skip every flag

    if(!ignorescreen && q30_nextskip == 2)
    {
        plain_cut = true;

        if(isCuttableNextType(type))
            s->data[i]++;
        else
        {
            s->data[i] = s->undercombo;
            s->cset[i] = s->undercset;
            s->sflag[i] = 0;
        }
    }
    else if(!ignorescreen)
    {
        if((flag >= 16)&&(flag <= 31)&&q30_nextskip == 0)
        {
            s->data[i] = s->secretcombo[(s->sflag[i])-16+4];
            s->cset[i] = s->secretcset[(s->sflag[i])-16+4];
            s->sflag[i] = s->secretflag[(s->sflag[i])-16+4];
        }
        else if(flag == mfARMOS_SECRET)
        {
            s->data[i] = s->secretcombo[sSTAIRS];
            s->cset[i] = s->secretcset[sSTAIRS];
            s->sflag[i] = s->secretflag[sSTAIRS];
            sfx(tmpscr->secretsfx);
        }
        else if(((flag>=mfSWORD&&flag<=mfXSWORD)||(flag==mfSTRIKE)))
        {
            for(int i2=0; i2<=zc_min(sworditem-1,3); i2++)
            {
                findentrance(bx,by,mfSWORD+i2,true);
            }
            
            findentrance(bx,by,mfSTRIKE,true);
        }
        else if(((flag2 >= 16)&&(flag2 <= 31)))
        {
            s->data[i] = s->secretcombo[(s->sflag[i])-16+4];
            s->cset[i] = s->secretcset[(s->sflag[i])-16+4];
            s->sflag[i] = s->secretflag[(s->sflag[i])-16+4];
        }
        else if(flag2 == mfARMOS_SECRET)
        {
            s->data[i] = s->secretcombo[sSTAIRS];
            s->cset[i] = s->secretcset[sSTAIRS];
            s->sflag[i] = s->secretflag[sSTAIRS];
            sfx(tmpscr->secretsfx);
        }
        else if(((flag2>=mfSWORD&&flag2<=mfXSWORD)||(flag2==mfSTRIKE)))
        {
            for(int i2=0; i2<=zc_min(sworditem-1,3); i2++)
            {
                findentrance(bx,by,mfSWORD+i2,true);
            }
            
            findentrance(bx,by,mfSTRIKE,true);
        }
        else
        {
            plain_cut = true;

            if(isCuttableNextType(type))
            {
                s->data[i]++;
            }
            else
            {
                s->data[i] = s->undercombo;
                s->cset[i] = s->undercset;
                s->sflag[i] = 0;
            }

            //pausenow=true;
        }
    }
    
    if(((flag3>=mfSWORD&&flag3<=mfXSWORD)||(flag3==mfSTRIKE)) && !ignoreffc)
    {
        for(int i2=0; i2<=zc_min(sworditem-1,3); i2++)
        {
            findentrance(bx,by,mfSWORD+i2,true);
        }
        
        findentrance(fx,fy,mfSTRIKE,true);
    }
    else if(!ignoreffc)
    {
        if(isCuttableNextType(type2))
        {
            s->ffdata[current_ffcombo]++;
        }
        else
        {
            s->ffdata[current_ffcombo] = s->undercombo;
            s->ffcset[current_ffcombo] = s->undercset;
        }
    }
    
    if(!ignorescreen)
    {
        // 2.10 only remembered plain cuts, and only for the rest of that frame.
        if(quest_header_zelda_version == 0x210 ? plain_cut
           : (!isTouchyType(type) && !emulation_patches[emuSWORDTRIGARECONTINUOUS])) set_bit(screengrid,i,1);
        
        if((flag==mfARMOS_ITEM||flag2==mfARMOS_ITEM) && (!getmapflag() || q30_below_returns()))
        {
            items.add(new item((fix)bx, (fix)by,(fix)0, tmpscr->catchall, (ipONETIME2 + ipBIGRANGE + ipHOLDUP) | q30_item_secret_flag(), 0));
            sfx(tmpscr->secretsfx);
        }
        else if(isCuttableItemType(type) && q30_active())
            q30_hero_cut_drop(q30_cid, bx, by, false);     // 2.55/3.0: the combo's own drop (upstream)
        else if(isCuttableItemType(type))
        {
            int it = select_dropitem(12, bx, by);
            
            if(it!=-1)
            {
                items.add(new item((fix)bx, (fix)by,(fix)0, it, ipBIGRANGE + ipTIMER, 0));
            }
        }
        
        putcombo(scrollbuf,(i&15)<<4,i&0xF0,s->data[i],s->cset[i]);
        
        if(q30_active())    // 2.55/3.0: the combo's own sound and decoration (upstream)
            q30_hero_cut_fx(q30_cid, type, fx, fy, bx, bx, by);
        else if(isBushType(type) || isFlowersType(type) || isGrassType(type))
        {
            if(get_bit(quest_rules,qr_MORESOUNDS))
            {
                sfx(WAV_ZN1GRASSCUT,int(bx));
            }
            
            if(isBushType(type))
            {
                decorations.add(new dBushLeaves((fix)fx, (fix)fy, dBUSHLEAVES, 0));
            }
            else if(isFlowersType(type))
            {
                decorations.add(new dFlowerClippings((fix)fx, (fix)fy, dFLOWERCLIPPINGS, 0));
            }
            else if(isGrassType(type))
            {
                decorations.add(new dGrassClippings((fix)fx, (fix)fy, dGRASSCLIPPINGS, 0));
            }
        }
    }
    
    if(!ignoreffc)
    {
        if(!isTouchyType(type) && !emulation_patches[emuSWORDTRIGARECONTINUOUS]) set_bit(ffcgrid, current_ffcombo, 1);
        
        if(isCuttableItemType(type2) && q30_active())
            q30_hero_cut_drop(q30_cid_ff, fx, fy, true);
        else if(isCuttableItemType(type2))
        {
            int it=-1;
            int r=zc_game_rand()%100;
            
            if(r<15)
            {
                it=iHeart;                                // 15%
            }
            else if(r<35)
            {
                it=iRupy;                                 // 20%
            }
            
            if(it!=-1 && itemsbuf[it].family != itype_misc) // Don't drop non-gameplay items
            {
                items.add(new item((fix)fx, (fix)fy,(fix)0, it, ipBIGRANGE + ipTIMER, 0));
            }
        }
        
        if(q30_active())    // (its own sprite goes on the FFC's middle, as upstream's)
            q30_hero_cut_fx(q30_cid_ff, type2, fx, fy, bx, int(tmpscr->ffx[current_ffcombo] / 10000) + ((tmpscr->ffwidth[current_ffcombo] & 63) + 1) / 2 - 8,
                            int(tmpscr->ffy[current_ffcombo] / 10000) + ((tmpscr->ffheight[current_ffcombo] & 63) + 1) / 2 - 8);
        else if(isBushType(type2) || isFlowersType(type2) || isGrassType(type2))
        {
            if(get_bit(quest_rules,qr_MORESOUNDS))
            {
                sfx(WAV_ZN1GRASSCUT,int(bx));
            }
            
            if(isBushType(type2))
            {
                decorations.add(new dBushLeaves((fix)fx, (fix)fy, dBUSHLEAVES, 0));
            }
            else if(isFlowersType(type2))
            {
                decorations.add(new dFlowerClippings((fix)fx, (fix)fy, dFLOWERCLIPPINGS, 0));
            }
            else if(isGrassType(type2))
            {
                decorations.add(new dGrassClippings((fix)fx, (fix)fy, dGRASSCLIPPINGS, 0));
            }
        }
    }
}

//TODO: Boomerang that cuts bushes. -L
/*void LinkClass::slash_bush()
{

}*/

void LinkClass::check_wand_block(int bx, int by)
{
    // (a 3.0 scrolling region: a point past the screen's edge is the other screen's combo)
    if(q30_region_point(bx, by, [](int px, int py, void *) -> int { Link.check_wand_block(px, py); return 0; }))
        return;

    //keep things inside the screen boundaries
    bx=vbound(bx, 0, 255);
    by=vbound(by, 0, 176);
    int fx=vbound(bx, 0, 255);
    int fy=vbound(by, 0, 176);
    
    //first things first
    if(q30_hz()>8) return;
    
    //find out which combo row/column the coordinates are in
    bx &= 0xF0;
    by &= 0xF0;
    
    int flag = MAPFLAG(bx,by);
    int flag2 = MAPCOMBOFLAG(bx,by);
    int flag3=0;
    int flag31 = MAPFFCOMBOFLAG(fx,fy);
    int flag32 = MAPFFCOMBOFLAG(fx,fy);
    int flag33 = MAPFFCOMBOFLAG(fx,fy);
    int flag34 = MAPFFCOMBOFLAG(fx,fy);
    
    if(flag31==mfWAND||flag32==mfWAND||flag33==mfWAND||flag34==mfWAND)
        flag3=mfWAND;
        
    if(flag31==mfSTRIKE||flag32==mfSTRIKE||flag33==mfSTRIKE||flag34==mfSTRIKE)
        flag3=mfSTRIKE;
        
    int i = (bx>>4) + by;
    
    if(flag!=mfWAND&&flag2!=mfWAND&&flag3!=mfWAND&&flag!=mfSTRIKE&&flag2!=mfSTRIKE&&flag3!=mfSTRIKE)
        return;
        
    if(i > 175)
        return;
        
    //mapscr *s = tmpscr + ((currscr>=128) ? 1 : 0);
    
    //findentrance(bx,by,mfWAND,true);
    //findentrance(bx,by,mfSTRIKE,true);
    if((findentrance(bx,by,mfWAND,true)==false)&&(findentrance(bx,by,mfSTRIKE,true)==false))
    {
        if(flag3==mfWAND||flag3==mfSTRIKE)
        {
            findentrance(fx,fy,mfWAND,true);
            findentrance(fx,fy,mfSTRIKE,true);
        }
    }
    
    //putcombo(scrollbuf,(i&15)<<4,i&0xF0,s->data[i],s->cset[i]);
}

void LinkClass::check_pound_block(int bx, int by)
{
    // (a 3.0 scrolling region: a point past the screen's edge pounds the other screen's combo)
    if(q30_region_point(bx, by, [](int px, int py, void *) -> int { Link.check_pound_block(px, py); return 0; }))
        return;

    q30_pound_layer(bx,by,1);
    q30_pound_layer(bx,by,2);

    //keep things inside the screen boundaries
    bx=vbound(bx, 0, 255);
    by=vbound(by, 0, 176);
    int fx=vbound(bx, 0, 255);
    int fy=vbound(by, 0, 176);
    
    //first things first
    if(q30_hz()>8) return;
    
    //find out which combo row/column the coordinates are in
    bx &= 0xF0;
    by &= 0xF0;
    
    int type = COMBOTYPE(bx,by);
    int type2 = FFCOMBOTYPE(fx,fy);
    int flag = MAPFLAG(bx,by);
    int flag2 = MAPCOMBOFLAG(bx,by);
    int flag3 = MAPFFCOMBOFLAG(fx,fy);
    int i = (bx>>4) + by;
    
    if(i > 175)
        return;
        
    bool ignorescreen=false;
    bool ignoreffc=false;
    bool pound=false;
    
    if(type!=cPOUND && flag!=mfHAMMER && flag!=mfSTRIKE && flag2!=mfHAMMER && flag2!=mfSTRIKE)
        ignorescreen = true; // Affect only FFCs
        
    if(get_bit(screengrid, i) != 0)
        ignorescreen = true;
        
    int current_ffcombo = getFFCAt(fx,fy);
    
    if(current_ffcombo == -1 || get_bit(ffcgrid, current_ffcombo) != 0)
        ignoreffc = true;
        
    if(type2!=cPOUND && flag3!=mfSTRIKE && flag3!=mfHAMMER)
        ignoreffc = true;
        
    if(ignorescreen && ignoreffc)  // Nothing to do.
        return;
        
    mapscr *s = tmpscr + ((currscr>=128) ? 1 : 0);
    
    if(!ignorescreen)
    {
        if(flag==mfHAMMER||flag==mfSTRIKE)  // Takes precedence over Secret Tile and Armos->Secret
        {
            findentrance(bx,by,mfHAMMER,true);
            findentrance(bx,by,mfSTRIKE,true);
        }
        else if(flag2==mfHAMMER||flag2==mfSTRIKE)
        {
            findentrance(bx,by,mfHAMMER,true);
            findentrance(bx,by,mfSTRIKE,true);
        }
        else if((flag >= 16)&&(flag <= 31))
        {
            s->data[i] = s->secretcombo[(s->sflag[i])-16+4];
            s->cset[i] = s->secretcset[(s->sflag[i])-16+4];
            s->sflag[i] = s->secretflag[(s->sflag[i])-16+4];
        }
        else if(flag == mfARMOS_SECRET)
        {
            s->data[i] = s->secretcombo[sSTAIRS];
            s->cset[i] = s->secretcset[sSTAIRS];
            s->sflag[i] = s->secretflag[sSTAIRS];
            sfx(tmpscr->secretsfx);
        }
        else if((flag2 >= 16)&&(flag2 <= 31))
        {
            s->data[i] = s->secretcombo[(s->sflag[i])-16+4];
            s->cset[i] = s->secretcset[(s->sflag[i])-16+4];
            s->sflag[i] = s->secretflag[(s->sflag[i])-16+4];
        }
        else if(flag2 == mfARMOS_SECRET)
        {
            s->data[i] = s->secretcombo[sSTAIRS];
            s->cset[i] = s->secretcset[sSTAIRS];
            s->sflag[i] = s->secretflag[sSTAIRS];
            sfx(tmpscr->secretsfx);
        }
        else pound = true;
    }
    
    if(!ignoreffc)
    {
        if(flag3==mfHAMMER||flag3==mfSTRIKE)
        {
            findentrance(fx,fy,mfHAMMER,true);
            findentrance(fx,fy,mfSTRIKE,true);
        }
        else
        {
            s->ffdata[current_ffcombo]+=1;
        }
    }
    
    if(!ignorescreen)
    {
        if(pound)
            s->data[i]+=1;
            
        set_bit(screengrid,i,1);
        
        if((flag==mfARMOS_ITEM||flag2==mfARMOS_ITEM) && (!getmapflag() || q30_below_returns()))
        {
            items.add(new item((fix)bx, (fix)by, (fix)0, tmpscr->catchall, (ipONETIME2 + ipBIGRANGE + ipHOLDUP) | q30_item_secret_flag(), 0));
            sfx(tmpscr->secretsfx);
        }
        
        if(type==cPOUND && get_bit(quest_rules,qr_MORESOUNDS))
            sfx(WAV_ZN1HAMMERPOST,int(bx));
            
        putcombo(scrollbuf,(i&15)<<4,i&0xF0,s->data[i],s->cset[i]);
    }
    
    if(!ignoreffc)
    {
        set_bit(ffcgrid,current_ffcombo,1);
        
        if(type2==cPOUND && get_bit(quest_rules,qr_MORESOUNDS))
            sfx(WAV_ZN1HAMMERPOST,int(bx));
    }
    
    return;
}

void q30_weapon_left_ewpn_script(long uid);     // q30_scripts_engine.h

// 2.55/3.0: an enemy weapon that becomes Link's (moved from Ewpns to Lwpns after weapon::onhit
// reflected it) no longer runs its eweapon script: its script number named an eweapon script,
// and the lweapon pass would run the lweapon script of that number (upstream's
// weapon::setIsLWeapon, 635e4b842 / 3d0b658cd). moved: the caller moves it next.
static void q30_reflected_ewpn(weapon *ew, bool moved)
{
    if(q30_active() && moved)
        q30_weapon_left_ewpn_script(ew->getUID());
}

// The same off Link's shield (EwpnHit). Upstream's weapon::onhit moves every weapon it reflects
// to Lwpns, those that keep their id too (script weapons, wRefBeam, wRefMagic); 2.53 moves only
// those whose id changed, which EwpnHit does next. oldid: the id before weapon::onhit, which
// reflects only with collision on.
static void q30_shield_reflected(weapon *ew, bool reflect, int oldid)
{
    if(!q30_active())
        return;

    if(ew->id != oldid)
    {
        q30_reflected_ewpn(ew, true);
        return;
    }

    if(!reflect || !(ew->scriptcoldet & 1) || !(oldid == wRefBeam || oldid == wRefMagic || oldid == wRefRock || oldid == Q30W_REFARROW
       || oldid == Q30W_REFFIRE || oldid == Q30W_REFFIRE2 || (oldid >= wScript1 && oldid <= wScript10)))
        return;

    // (with Lwpns full it can't move, and stays an eweapon with its script: upstream's shield
    // just blocks it then, dbc0b978e)
    if(Lwpns.Count() >= Lwpns.getMax() || !Ewpns.remove(ew))
        return;

    q30_reflected_ewpn(ew, true);
    Lwpns.add(ew);
}

int q30_weapon_unblockable(weapon *w);          // q30_weapon_fx.h: its weapon data's "unblockable" flags

// upstream's sh_check: whether a shield, boomerang or hookshot that blocks and reflects these kinds
// (upstream's shield flags) stops the weapon, and whether it sends it back. Script weapons 1-10
// each have a flag of their own beside 2.53's one for all. other: the answer for any other weapon.
static bool q30_sh_check(long blocks, long reflects, const weapon *w, bool *reflect, bool other)
{
    long kind = 0;
    *reflect = false;

    if(w->id >= wScript1 && w->id <= wScript10)
        kind = shSCRIPT | (Q30SH_SCRIPT1 << (w->id - wScript1));
    else switch(w->id)
    {
    case ewBrang: kind = shBRANG; break;
    case ewArrow: case Q30W_REFARROW: kind = shARROW; break;
    case ewRock: case wRefRock: kind = shROCK; break;
    case ewFlame: case Q30W_REFFIRE: kind = shFLAME; break;
    case ewFireball2: case ewFireball: case wRefFireball: kind = (w->type & 1) ? shFIREBALL2 : shFIREBALL; break;
    case ewSword: case wRefBeam: kind = shSWORD; break;
    case ewMagic: case wRefMagic: kind = shMAGIC; break;
    case wWind: case ewWind: kind = Q30SH_WIND; break;

    case ewFlame2: case Q30W_REFFIRE2:
        if(q30_version_rule(438))       // qr_BROKEN_FLAME_ARROW_REFLECTING: always blocked
            return true;

        kind = Q30SH_FLAME2;
        break;

    case ewLitBomb: case ewLitSBomb:
        return true;

    default:
        return other;
    }

    if(!(blocks & kind))
        return false;

    *reflect = (reflects & kind) != 0;
    return true;
}

int LinkClass::EwpnHit()
{
    for(int i=0; i<Ewpns.Count(); i++)
    {
        if(Ewpns.spr(i)->hit(x+7,y+7-q30_fz(),z,2,2,1))
        {
            weapon *ew = (weapon*)(Ewpns.spr(i));
            bool hitshield=false;
            
            if((ew->ignoreLink)==true)
                break;
                
            if(q30_active())
            {
                const int stomp = current_item_id(itype_stompboots);

                if(stomp > -1 && (stomping || z + q30_fz() > ew->z + ew->q30_fz() || (isSideview() && (y+16)-(ew->y)<=14 && falling_oldy<y))
                   && q30_stomp_breaks(itemsbuf[stomp].misc2, ew))
                {
                    ew->onhit(false);
                    sfx(WAV_CHINK,pan(int(x)));
                    continue;
                }
            }

            if(ew->id==ewWind)
            {
                xofs=1000;
                action=freeze;
                ew->misc=999;                                         // in enemy wind
                attackclk=0;
                return -1;
            }
            
            switch(dir)
            {
            case up:
                if(ew->dir==down || ew->dir==l_down || ew->dir==r_down)
                    hitshield=true;
                    
                break;
                
            case down:
                if(ew->dir==up || ew->dir==l_up || ew->dir==r_up)
                    hitshield=true;
                    
                break;
                
            case left:
                if(ew->dir==right || ew->dir==r_up || ew->dir==r_down)
                    hitshield=true;
                    
                break;
                
            case right:
                if(ew->dir==left || ew->dir==l_up || ew->dir==l_down)
                    hitshield=true;
                    
                break;
            }
            
            switch(ew->id)
            {
            case ewLitBomb:
            case ewBomb:
            case ewLitSBomb:
            case ewSBomb:
                return i;
            }
            
            int itemid = -1;

            if(q30_active())
            {
                // upstream: the raised active shield, else the best one, and the sides it
                // covers (compareShield); an active shield isn't let down by attacking,
                // swimming, charging, spinning or hopping
                itemid = q30_current_shield(false);

                if(itemid<0 || !checkmagiccost(itemid) || !q30_shield_covers(ew->dir, itemid))
                    return i;

                if(!q30_item_flag(itemid, Q30_ITEM_FLAG9) && ((q30_lifting() && (q30_live_state(12, false, 0) & 1))
                   || action==attacking || action==swimming || charging > 0 || spins > 0 || hopclk==0xFF))
                    return i;
            }
            else
            {
                if(!hitshield || action==attacking || action==swimming || charging > 0 || spins > 0 || hopclk==0xFF)
                {
                    return i;
                }

                itemid = q30_shield_jinxed() ? -1 : current_item_id(itype_shield);

                if(itemid<0 || !checkmagiccost(itemid)) return i;
            }

            paymagiccost(itemid);

            bool reflect = false;
            
            if(q30_active())
            {
                if(!q30_sh_check(itemsbuf[itemid].misc1, itemsbuf[itemid].misc2, ew, &reflect, true))
                    return i;

                // (upstream's WPNUNB_REFL, WPNUNB_SHLD: it can't be sent back; shields don't stop it)
                const int unblockable = q30_weapon_unblockable(ew);

                if(unblockable & 8)
                    reflect = false;

                if(!reflect && (unblockable & 4))
                    return i;
            }
            else switch(ew->id)
            {
            case ewFireball2:
            case ewFireball:
                if(ew->type & 1) //Boss fireball
                {
                    if(!(itemsbuf[itemid].misc1 & (shFIREBALL2)))
                        return i;
                        
                    reflect = ((itemsbuf[itemid].misc2 & shFIREBALL2) != 0);
                }
                else
                {
                    if(!(itemsbuf[itemid].misc1 & (shFIREBALL)))
                        return i;
                        
                    reflect = ((itemsbuf[itemid].misc2 & shFIREBALL) != 0);
                }
                
                break;
                
            case ewMagic:
                if(!(itemsbuf[itemid].misc1 & shMAGIC))
                    return i;
                    
                reflect = ((itemsbuf[itemid].misc2 & shMAGIC) != 0);
                break;
                
            case ewSword:
                if(!(itemsbuf[itemid].misc1 & shSWORD))
                    return i;
                    
                reflect = ((itemsbuf[itemid].misc2 & shSWORD) != 0);
                break;
                
            case ewFlame:
                if(!(itemsbuf[itemid].misc1 & shFLAME))
                    return i;
                    
                reflect = ((itemsbuf[itemid].misc2 & shFLAME) != 0); // Actually isn't reflected.
                break;
                
            case ewRock:
                if(!(itemsbuf[itemid].misc1 & shROCK))
                    return i;
                    
                reflect = (itemsbuf[itemid].misc2 & shROCK);
                break;
                
            case ewArrow:
                if(!(itemsbuf[itemid].misc1 & shARROW))
                    return i;
                    
                reflect = ((itemsbuf[itemid].misc2 & shARROW) != 0); // Actually isn't reflected.
                break;
                
            case ewBrang:
                if(!(itemsbuf[itemid].misc1 & shBRANG))
                    return i;
                    
                break;
                
            default: // Just throw the script weapons in here...
                if(ew->id>=wScript1 && ew->id<=wScript10)
                {
                    // (2.55/3.0: each kind has a bit of its own too)
                    const long bits = shSCRIPT | (q30_active() ? 0x400 << (ew->id - wScript1) : 0);

                    if(!(itemsbuf[itemid].misc1 & bits))
                        return i;
                        
                    reflect = ((itemsbuf[itemid].misc2 & bits) != 0);
                }
                // (2.55/3.0: so has the second flame, without qr_BROKEN_FLAME_ARROW_REFLECTING)
                else if(ew->id==ewFlame2 && !q30_version_rule(438) && !(itemsbuf[itemid].misc1 & 0x100000))
                    return i;
                
                break;
            }
            
            // 2.55/3.0: the weapon's own flags: a shield can't reflect it (8), or can't block it (4)
            const int unblockable = q30_weapon_unblockable(ew);

            if(reflect && (unblockable & Q30_UNB_REFL))
                reflect = false;

            if(!reflect && (unblockable & Q30_UNB_SHLD))
                return i;

            int oldid = ew->id;
            ew->onhit(false, reflect ? 2 : 1, dir);
            q30_shield_reflected(ew, reflect, oldid);
            
            if(ew->id != oldid)                                     // changed type from ewX to wX
            {
                //        ew->power*=zc_hero_dmgmult();
                // Out of Ewpns first: a full Lwpns deletes what it can't add, and 2.53 went on
                // using the weapon after that. It is gone either way, as it was in 2.53.
                Ewpns.remove(ew);
                
                if(!Lwpns.add(ew))
                    ew = NULL;
            }
            
            if(ew && ew->id==wRefMagic)
            {
                ew->ignoreLink=true;
                ew->ignorecombo=-1;
            }
            
            sfx(itemsbuf[itemid].usesound,pan(int(x)));
        }
    }
    
    return -1;
}

int LinkClass::LwpnHit()                                    //only here to check magic hits
{
    for(int i=0; i<Lwpns.Count(); i++)
        if(Lwpns.spr(i)->hit(x+7,y+7-q30_fz(),z,2,2,1))
        {
            weapon *lw = (weapon*)(Lwpns.spr(i));
            bool hitshield=false;
            
            if((lw->ignoreLink)==true)
                break;
                
            if(q30_active())    // upstream's LwpnHit
            {
                const bool scripted = lw->id>=wScript1 && lw->id<=wScript10 && lw->q30_mirrored;

                if(!scripted && lw->id!=wRefFireball && lw->id!=wRefMagic && lw->id!=wRefBeam && lw->id!=wRefRock
                   && lw->id!=Q30W_REFARROW && lw->id!=Q30W_REFFIRE && lw->id!=Q30W_REFFIRE2)
                    return -1;

                const int shield = q30_current_shield(false);
                bool back = false;

                if(shield<0 || !checkmagiccost(shield) || !q30_shield_covers(lw->dir, shield))
                    return i;

                if(!q30_item_flag(shield, Q30_ITEM_FLAG9) && ((q30_lifting() && (q30_live_state(12, false, 0) & 1))
                   || action==attacking || action==swimming || charging > 0 || spins > 0 || hopclk==0xFF))
                    return i;

                if(!q30_sh_check(itemsbuf[shield].misc1, itemsbuf[shield].misc2, lw, &back, true))
                    return i;

                paymagiccost(shield);
                lw->onhit(false, back ? 2 : 1, dir);
                lw->ignoreLink=true;
                lw->ignorecombo=-1;
                sfx(itemsbuf[shield].usesound,pan(int(x)));
                continue;
            }

            switch(dir)
            {
            case up:
                if(lw->dir==down || lw->dir==l_down || lw->dir==r_down)
                    hitshield=true;
                    
                break;
                
            case down:
                if(lw->dir==up || lw->dir==l_up || lw->dir==r_up)
                    hitshield=true;
                    
                break;
                
            case left:
                if(lw->dir==right || lw->dir==r_up || lw->dir==r_down)
                    hitshield=true;
                    
                break;
                
            case right:
                if(lw->dir==left || lw->dir==l_up || lw->dir==l_down)
                    hitshield=true;
                    
                break;
            }
            
            int itemid = q30_shield_jinxed() ? -1 : current_item_id(itype_shield);
            bool reflect = false;
            
            switch(lw->id)
            {
            case wRefFireball:
                if(itemid<0)
                    return i;
                    
                if(lw->type & 1)  //Boss fireball
                    return i;
                    
                if(!(itemsbuf[itemid].misc1 & (shFIREBALL)))
                    return i;
                    
                reflect = ((itemsbuf[itemid].misc2 & shFIREBALL) != 0);
                break;
                
            case wRefMagic:
                if(itemid<0)
                    return i;
                    
                if(!(itemsbuf[itemid].misc1 & shMAGIC))
                    return i;
                    
                reflect = ((itemsbuf[itemid].misc2 & shMAGIC) != 0);
                break;
                
            case wRefBeam:
                if(itemid<0)
                    return i;
                    
                if(!(itemsbuf[itemid].misc1 & shSWORD))
                    return i;
                    
                reflect = ((itemsbuf[itemid].misc2 & shSWORD) != 0);
                break;
                
            case wRefRock:
                if(itemid<0)
                    return i;
                    
                if(!(itemsbuf[itemid].misc1 & shROCK))
                    return i;
                    
                reflect = (itemsbuf[itemid].misc2 & shROCK);
                break;
                
            default:
                return -1;
            }
            
            if(!hitshield || action==attacking || action==swimming || hopclk==0xFF)
                return i;

            if(itemid<0 || !checkmagiccost(itemid)) return i;
            
            paymagiccost(itemid);
            
            lw->onhit(false, 1+reflect, dir);
            lw->ignoreLink=true;
            lw->ignorecombo=-1;
            sfx(itemsbuf[itemid].usesound,pan(int(x)));
        }
        
    return -1;
}

void LinkClass::checkhit()
{
    if(checklink==true)
    {
        if(hclk>0)
        {
            --hclk;
        }
        
        if(NayrusLoveShieldClk>0)
        {
            --NayrusLoveShieldClk;
            
            if(NayrusLoveShieldClk == 0 && nayruitem != -1)
            {
                stop_sfx(itemsbuf[nayruitem].usesound);
                stop_sfx(itemsbuf[nayruitem].usesound+1);
                nayruitem = -1;
            }
            else if(get_bit(quest_rules,qr_MORESOUNDS) && !(NayrusLoveShieldClk&0xF00) && nayruitem != -1)
            {
                stop_sfx(itemsbuf[nayruitem].usesound);
                cont_sfx(itemsbuf[nayruitem].usesound+1);
            }
        }
    }
    
    if(hclk<39 && action==gothit)
        action=none;
        
    if(hclk<39 && action==swimhit)
        q30_set_swim();
        
    if(hclk>=40 && action==gothit)
    {
        if(((ladderx+laddery) && ((hitdir&2)==ladderdir))||(!(ladderx+laddery)))
        {
            for(int i=0; i<4; i++)
            {
                switch(hitdir)
                {
                case up:
                    if(hit_walkflag(x,y+(bigHitbox?-1:7),2)||(int(x)&7?hit_walkflag(x+16,y+(bigHitbox?-1:7),1):0))    action=none;
                    else --y;
                    
                    break;
                    
                case down:
                    if(hit_walkflag(x,y+16,2)||(int(x)&7?hit_walkflag(x+16,y+16,1):0))   action=none;
                    // (2.55/3.0: nor down through a platform, qr_KNOCKBACK_THROUGH_PLATFORMS off)
                    else if(q30_active() && !q30_version_rule(596) && isSideview() && q30_sideview_solid(0, false, 0))   action=none;
                    else ++y;
                    
                    break;
                    
                case left:
                    if(hit_walkflag(x-1,y+(bigHitbox?0:8),1)||hit_walkflag(x-1,y+8,1)||(int(y)&7?hit_walkflag(x-1,y+16,1):0))  action=none;
                    else --x;
                    
                    break;
                    
                case right:
                    if(hit_walkflag(x+16,y+(bigHitbox?0:8),1)||hit_walkflag(x+16,y+8,1)||(int(y)&7?hit_walkflag(x+16,y+16,1):0)) action=none;
                    else ++x;
                    
                    break;
                }
            }
        }
    }
    
    if(hclk>0 || inlikelike == 1 || q30_aw_on || action==inwind || action==drowning || inwallm || diveclk>30 || (action==hopping && hopclk<255))
    {
        return;
    }
    
    for(int i=0; i<Lwpns.Count(); i++)
    {
        sprite *s = Lwpns.spr(i);
        
        // 2.55/3.0 (upstream try_lwpn_hit): the rule only covers fire with no item behind it;
        // a candle's or book's own fire spares Link by the item's flag 3
        const int q30_fire_item = ((weapon*)(Lwpns.spr(i)))->parentitem;
        const bool fireproof = q30_active()
            ? ((q30_fire_item < 0 && get_bit(quest_rules,qr_FIREPROOFLINK)) ||
               (q30_fire_item >= 0 && q30_fire_item < q30_items_end() &&
                (itemsbuf[q30_fire_item].family==itype_candle || itemsbuf[q30_fire_item].family==itype_book) &&
                q30_item_flag(q30_fire_item, ITEM_FLAG3)))
            : get_bit(quest_rules,qr_FIREPROOFLINK) != 0;

        if(!fireproof && (scriptcoldet&1) && (!superman || !get_bit(quest_rules,qr_FIREPROOFLINK2)))
        {
            int itemid = ((weapon*)(Lwpns.spr(i)))->parentitem;
            
            if(s->id==wFire && (superman ? ((diagonalMovement||q30_no_gridlock())?s->hit(x+4,y+4-q30_fz(),z,7,7,1):s->hit(x+7,y+7-q30_fz(),z,2,2,1)) : s->hit(this))&&
                        (itemid < 0 || itemsbuf[itemid].family!=itype_dinsfire))
            {
                int q30_hdir = s->hitdir(x,y,16,16,dir), q30_iframes = 48;
                const int q30_hit = q30_hit_events(lwpn_dp(i), true, q30_hdir, q30_iframes, 1, s->getUID());

                if(q30_hit < 0 && !q30_invincible(false))
                {
                    int ringpow = ringpower(lwpn_dp(i));
                    game->set_life(zc_max(game->get_life()-ringpow,0));
                }
                
                if(q30_hit != 0)    // 0: a script nullified the hit
                {
                if(!q30_version_rule(356))      // (qr_BROKENHITBY: Hero->HitBy[] misses his own weapons)
                    q30_hero_hit(2, i, s);

                if(q30_hit_nokb)    // (2.55/3.0)
                    return;

                hitdir = q30_hdir;

                if (action != rafting && action != freeze)
                {
                    if (action == swimming || hopclk == 0xFF || q30_is_side_swim())
                        action = swimhit;
                    else
                        action = gothit;
                }

                if(charging > 0 || spins > 0 || attack == wSword || attack == wHammer)
                {
                    spins = charging = attackclk = 0;
                    attack=none;
                    tapping = false;
                }

                hclk=q30_iframes;
                sfx(q30_hero_hurt_sfx(),pan(int(x)));
                return;
                }
            }
        }

        //   check enemy weapons true, 1, -1
        //
        // (2.55/3.0: the boomerang's or hookshot's flag 6 says whether it blocks enemy weapons)
        if((q30_active() && q30_fire_item >= 0) ? q30_item_flag(q30_fire_item, Q30_ITEM_FLAG6) : get_bit(quest_rules,qr_Z3BRANG_HSHOT))
        {
            if(s->id==wBrang || s->id==wHookshot)
            {
                int itemid = ((weapon*)s)->parentitem>-1 ? ((weapon*)s)->parentitem :
                             directWpn>-1 ? directWpn : current_item_id(s->id==wHookshot ? itype_hookshot : itype_brang);
                itemid = vbound(itemid, 0, q30_items_end()-1);
                
                for(int j=0; j<Ewpns.Count(); j++)
                {
                    sprite *t = Ewpns.spr(j);
                    
                    if(s->hit(t->x+7,t->y+7,t->z,2,2,1))
                    {
                        bool reflect = false;
                        
                        if(q30_active())
                        {
                            if(!q30_sh_check(itemsbuf[itemid].misc3, itemsbuf[itemid].misc4, (weapon*)t, &reflect, false))
                                break;

                            goto killweapon;
                        }

                        switch(t->id)
                        {
                        case ewBrang:
                            if(!(itemsbuf[itemid].misc3 & shBRANG)) break;
                            
                            reflect = ((itemsbuf[itemid].misc4 & shBRANG) != 0);
                            goto killweapon;
                            
                        case ewArrow:
                            if(!(itemsbuf[itemid].misc3 & shARROW)) break;
                            
                            reflect = ((itemsbuf[itemid].misc4 & shARROW) != 0);
                            goto killweapon;
                            
                        case ewRock:
                            if(!(itemsbuf[itemid].misc3 & shROCK)) break;
                            
                            reflect = ((itemsbuf[itemid].misc4 & shROCK) != 0);
                            goto killweapon;
                            
                        case ewFireball2:
                        case ewFireball:
                        {
                            int mask = (((weapon*)t)->type&1 ? shFIREBALL2 : shFIREBALL);
                            
                            if(!(itemsbuf[itemid].misc3 & mask)) break;
                            
                            reflect = ((itemsbuf[itemid].misc4 & mask) != 0);
                            goto killweapon;
                        }
                        
                        case ewSword:
                            if(!(itemsbuf[itemid].misc3 & shSWORD)) break;
                            
                            reflect = ((itemsbuf[itemid].misc4 & shSWORD) != 0);
                            goto killweapon;
                            
                        case wRefMagic:
                        case ewMagic:
                            if(!(itemsbuf[itemid].misc3 & shMAGIC)) break;
                            
                            reflect = ((itemsbuf[itemid].misc4 & shMAGIC) != 0);
                            goto killweapon;
                            
                        case wScript1:
                        case wScript2:
                        case wScript3:
                        case wScript4:
                        case wScript5:
                        case wScript6:
                        case wScript7:
                        case wScript8:
                        case wScript9:
                        case wScript10:
                            if(!(itemsbuf[itemid].misc3 & shSCRIPT)) break;
                            
                            reflect = ((itemsbuf[itemid].misc4 & shSCRIPT) != 0);
                            goto killweapon;
                            
                        case ewLitBomb:
                        case ewLitSBomb:
killweapon:
                            ((weapon*)s)->dead=1;
                            weapon *ew = ((weapon*)t);
                            int oldid = ew->id;
                            ew->onhit(true, reflect ? 2 : 1, s->dir);

                            if(q30_active())        // (what goes back is Link's; upstream's weapon::onhit)
                            {
                                q30_shield_reflected(ew, reflect, oldid);

                                if(ew->id == oldid)
                                    break;
                            }
                            
                            /*if (s->dummy_bool[0])
                            {
                              add_grenade(s->x,s->y,s->z,0,-1);
                              s->dummy_bool[0]=false;
                            }*/
                            if(ew->id != oldid || (ew->id>=wScript1 && ew->id<=wScript10)) // changed type from ewX to wX... Except for script weapons
                            {
                                // (out of Ewpns first: a full Lwpns deletes it, see EwpnHit)
                                Ewpns.remove(ew);
                                
                                if(!Lwpns.add(ew))
                                    ew = NULL;
                            }
                            
                            if(ew && ew->id==wRefMagic)
                            {
                                ew->ignoreLink=true;
                                ew->ignorecombo=-1;
                            }
                            
                            break;
                        }
                        
                        break;
                    }
                }
            }
        }
        
        // (2.55/3.0: by the bomb item's flag 2; the rule for a bomb with no item behind it)
        if((q30_active() && q30_fire_item >= 0 && q30_fire_item < q30_items_end()) ? q30_item_flag(q30_fire_item, ITEM_FLAG2)
                                                                                 : get_bit(quest_rules,qr_OUCHBOMBS) != 0)
        {
            //     if(((s->id==wBomb)||(s->id==wSBomb)) && (superman ? s->hit(x+7,y+7,z,2,2,1) : s->hit(this)))
            if(((s->id==wBomb)||(s->id==wSBomb)) && s->hit(this) && !superman && (scriptcoldet&1))
            {
                int q30_hdir = s->hitdir(x,y,16,16,dir), q30_iframes = 48;
                const int q30_hit = q30_hit_events((((weapon*)s)->parentitem>-1 ? itemsbuf[((weapon*)s)->parentitem].misc3 : ((weapon*)s)->power) *zc_hp_per_heart(),
                                                   true, q30_hdir, q30_iframes, 1, s->getUID());

                if(q30_hit < 0 && !q30_invincible(false))
                {
                    int ringpow = ringpower(((((weapon*)s)->parentitem>-1 ? itemsbuf[((weapon*)s)->parentitem].misc3 : ((weapon*)s)->power) *zc_hp_per_heart()));
                    game->set_life(zc_min(game->get_maxlife(), zc_max(game->get_life()-ringpow,0)));
                }
                
                if(q30_hit != 0)    // 0: a script nullified the hit
                {
                if(!q30_version_rule(356))      // (qr_BROKENHITBY: Hero->HitBy[] misses his own weapons)
                    q30_hero_hit(2, i, s);

                if(q30_hit_nokb)    // (2.55/3.0)
                    return;

                hitdir = q30_hdir;

                if (action != rafting && action != freeze)
                {
                    if (action == swimming || hopclk == 0xFF || q30_is_side_swim())
                        action = swimhit;
                    else
                        action = gothit;
                }

                if(charging > 0 || spins > 0 || attack == wSword || attack == wHammer)
                {
                    spins = charging = attackclk = 0;
                    attack=none;
                    tapping = false;
                }

                hclk=q30_iframes;
                sfx(q30_hero_hurt_sfx(),pan(int(x)));
                return;
                }
            }
        }

        if(hclk==0 && s->id==wWind && s->hit(x+7,y+7-q30_fz(),z,2,2,1) && !fairyclk)
        {
            if(q30_active())    // (upstream: scripts see it as a hit without damage)
            {
                const long wind = s->getUID();
                int q30_hdir = s->dir, q30_iframes = 0;
                const int seen = q30_hit_events(0, false, q30_hdir, q30_iframes, 1, wind);

                if(seen == 0)
                    return;

                if(seen > 0)
                {
                    i = q30_sprite_index(Lwpns, i, wind);   // (a script may have moved or removed it)
                    s = i >= 0 ? Lwpns.spr(i) : NULL;
                }

                q30_active_wind = wind;
                dir = q30_hdir;

                if(s)
                    s->dir = q30_hdir;
            }
            else
                dir = s->dir;

            reset_hookshot();
            xofs=1000;
            action=inwind;
            spins = charging = attackclk = 0;
            
            // In case Link used two whistles in a row, summoning two whirlwinds,
            // check which whistle's whirlwind picked him up so the correct
            // warp ring will be used
            int whistle=s ? ((weapon*)s)->parentitem : -1;
            
            if(whistle>-1 && itemsbuf[whistle].family==itype_whistle)
                whistleitem=whistle;
                
            return;
        }
    }
    
    if(action==rafting || action==freeze ||
            action==casting || action==drowning || superman || !(scriptcoldet&1))
        return;
        
    // 2.55/3.0 (upstream's checkhit): every enemy Link touches, the harmless and stunned ones too: he may
    // stomp on several, and the first that hurts him is the last looked at
    if(q30_active())
    {
        const int o = (diagonalMovement||q30_no_gridlock()) ? 4 : 7, sz = o == 4 ? 8 : 2;

        for(int i = 0; i < guys.Count(); ++i)
            if(guys.spr(i)->hit(x+o,y+o-q30_fz(),z,sz,sz,hzsz) && hitlink(i))
                return;

        if(superman || !(scriptcoldet&1) || q30_pit_falling())
            return;
    }

    int hit2 = q30_active() ? -1 : (diagonalMovement||q30_no_gridlock())?GuyHit(x+4,y+4-q30_fz(),z,8,8,hzsz):GuyHit(x+7,y+7-q30_fz(),z,2,2,hzsz);
    
    if(hit2!=-1)
    {
        hitlink(hit2);
        return;
    }

    hit2 = LwpnHit();

    if(hit2!=-1)
    {
        int q30_hdir = Lwpns.spr(hit2)->hitdir(x,y,16,16,dir), q30_iframes = 48;
        const long q30_hit_uid = Lwpns.spr(hit2)->getUID();
        const int q30_hit = q30_hit_events(lwpn_dp(hit2), true, q30_hdir, q30_iframes, 1, Lwpns.spr(hit2)->getUID());

        if(q30_hit == 0)    // a script nullified the hit
            return;

        if(q30_hit > 0)
            hit2 = q30_sprite_index(Lwpns, hit2, q30_hit_uid);  // a script that saw the hit may have moved it

        if(hit2 < 0)
        {
            if(q30_hit_nokb)
                return;

            // the weapon was removed by the script that saw the hit: the hit itself stands
            hitdir = q30_hdir;
            action = (action==swimming || hopclk==0xFF || q30_is_side_swim()) ? swimhit : gothit;
            hclk = q30_iframes;
            q30_lift_on_hit();
            sfx(q30_hero_hurt_sfx(),pan(int(x)));
            return;
        }

        if(!q30_hit_safe)
            q30_hero_hit(2, hit2, Lwpns.spr(hit2));

        if(q30_hit < 0 && !q30_invincible(false))
        {
            int ringpow = ringpower(lwpn_dp(hit2));
            game->set_life(zc_max(game->get_life()-ringpow,0));
        }
        
        if(!q30_hit_nokb)
            hitdir = q30_hdir;

        ((weapon*)Lwpns.spr(hit2))->q30_hit_pierce(true);  // (2.53: onhit)

        if(q30_hit_nokb)    // (2.55/3.0)
            return;
        
        if(action==swimming || hopclk==0xFF || q30_is_side_swim())
            action=swimhit;
        else
            action=gothit;
            
        hclk=q30_iframes;
        q30_lift_on_hit();
        
        if(charging > 0 || spins > 0 || attack == wSword || attack == wHammer)
        {
            spins = charging = attackclk = 0;
            attack=none;
            tapping = false;
        }
        
        sfx(q30_hero_hurt_sfx(),pan(int(x)));
        return;
    }
    
    hit2 = EwpnHit();

    if(hit2!=-1)
    {
        int q30_hdir = Ewpns.spr(hit2)->hitdir(x,y,16,16,dir), q30_iframes = 48;
        const long q30_hit_uid = Ewpns.spr(hit2)->getUID();
        const int q30_hit = q30_hit_events(ewpn_dp(hit2), true, q30_hdir, q30_iframes, 2, Ewpns.spr(hit2)->getUID());

        if(q30_hit == 0)    // a script nullified the hit
            return;

        if(q30_hit > 0)
            hit2 = q30_sprite_index(Ewpns, hit2, q30_hit_uid);  // a script that saw the hit may have moved it

        if(hit2 < 0)
        {
            if(q30_hit_nokb)
                return;

            // the weapon was removed by the script that saw the hit: the hit itself stands
            hitdir = q30_hdir;
            action = (action==swimming || hopclk==0xFF || q30_is_side_swim()) ? swimhit : gothit;
            hclk = q30_iframes;
            q30_lift_on_hit();
            sfx(q30_hero_hurt_sfx(),pan(int(x)));
            return;
        }

        if(!q30_hit_safe)
            q30_hero_hit(1, hit2, Ewpns.spr(hit2));

        if(q30_hit < 0 && !q30_invincible(false))
        {
            int ringpow = ringpower(ewpn_dp(hit2));
            game->set_life(zc_max(game->get_life()-ringpow,0));
        }
        
        if(!q30_hit_nokb)
            hitdir = q30_hdir;

        ((weapon*)Ewpns.spr(hit2))->q30_hit_pierce(true);  // (2.53: onhit)

        if(q30_hit_nokb)    // (2.55/3.0)
            return;
        
        if(action==swimming || hopclk==0xFF || q30_is_side_swim())
            action=swimhit;
        else
            action=gothit;
            
        hclk=q30_iframes;
        q30_lift_on_hit();
        
        if(charging > 0 || spins > 0 || attack == wSword || attack == wHammer)
        {
            spins = charging = attackclk = 0;
            attack=none;
            tapping = false;
        }
        
        sfx(q30_hero_hurt_sfx(),pan(int(x)));
        return;
    }
    
    // The rest of this method deals with damage combos, which can be jumped over.
    if(q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) return;
    
    int dx1 = (int)x+8-(tmpscr->csensitive);
    int dx2 = (int)x+8+(tmpscr->csensitive-1);
    int dy1 = (int)y+(bigHitbox?8:12)-(bigHitbox?tmpscr->csensitive:(tmpscr->csensitive+1)/2);
    int dy2 = (int)y+(bigHitbox?8:12)+(bigHitbox?tmpscr->csensitive-1:((tmpscr->csensitive+1)/2)-1);
    
    for(int i=get_bit(quest_rules, qr_DMGCOMBOLAYERFIX) ? 1 : -1; i>=-1; i--)  // Layers 0, 1 and 2!!
        (void)checkdamagecombos(dx1,dx2,dy1,dy2,i);
}

bool LinkClass::checkdamagecombos(int dx, int dy)
{
    return checkdamagecombos(dx,dx,dy,dy);
}

// 2.55/3.0: the combo at a point of a layer (-1: the screen) if it can hurt Link there, else -1. Upstream
// only counts it under its effect squares and where no bridge covers it.
static int q30_damage_at(int cx, int cy, void *l)
{
    const int lyr = *(int *)l;
    const int cid = lyr > -1 ? MAPCOMBO2(lyr, cx, cy) : MAPCOMBO(cx, cy);
    const Q30Combo *c = q30_combo(cid);
    const int b = ((cx & 8) ? 4 : 1) << ((cy & 8) ? 1 : 0);

    if((c && !((c->walk >> 4) & b)) || q30_has_bridge_above(cx, cy, 0))
        return -1;

    return cid;
}

// 2.55/3.0: a warp, step or secret trigger combo's own sound (attribute 8), 0 for none
int q30_warp_sfx(int cid)
{
    const Q30Combo *c = q30_combo(cid);
    return c ? (int)(c->attributes[8] / 10000) : 0;
}

// 2.55/3.0: whether a step combo gives way under Link: it may need an item (attribute 9) or the heavy
// boots (flag 1). Plays its sound if so.
bool q30_step_on(int cid, int px)
{
    const Q30Combo *c = q30_combo(cid);

    if(!c)
        return true;

    const int req = (int)(c->attributes[9] / 10000);

    if((req > 0 && req < q30_items_end() && !game->get_item(req)) || ((c->usrflags & 0x1) && !q30_heavy_boots()))
        return false;

    if(q30_warp_sfx(cid) > 0)
        sfx(q30_warp_sfx(cid), pan(px));

    return true;
}

// 2.55/3.0 (upstream's checkspecial2): Link doesn't touch the screen's combo at a point a bridge covers
// (unless qr_OLD_BRIDGE_COMBO_COVER)
bool q30_bridge_covered(int px, int py)
{
    return q30_active() && !q30_cut_old_bridges() && q30_has_bridge_above(px, py, 0);
}

// ... nor what a combo only triggers use would do. The combos at checkspecial2's corners (an FFC
// before the screen's), with the types of those he doesn't touch cleared.
void q30_special_corners(int *types, int *cids, int x1, int x2, int y1, int y2)
{
    if(!q30_active())
        return;

    for(int i=0; i<4; i++)
    {
        const int px = i<2 ? x1 : x2, py = (i&1) ? y2 : y1, ff = MAPFFCOMBO(px,py);
        cids[i] = ff ? ff : MAPCOMBO(px,py);

        if(q30_only_gentrig(cids[i]) || (!ff && q30_bridge_covered(px,py)))
        {
            types[i] = cNONE;
            cids[i] = -1;
        }
    }
}

// 2.55/3.0: how much a damage combo changes Link's life: its class's amount, or with flag 1 attribute 0's.
// kb: set for one that knocks him back (flag 2: it doesn't).
static int q30_damage_amount(int cid, bool &kb)
{
    const Q30Combo *c = cid < 0 ? NULL : q30_combo(cid);
    const int amount = cid < 0 ? 0 : combo_class_buf[combobuf[cid].type].modify_hp_amount;

    if(!amount || (c && c->only_gentrig))
        return 0;

    if(!c || !(c->usrflags & 0x2))
        kb = true;

    return c && (c->usrflags & 0x1) ? -(int)(c->attributes[0] / 10000) : amount;
}

bool LinkClass::checkdamagecombos(int dx1, int dx2, int dy1, int dy2, int layer, bool solid, bool do_health_check) //layer = -1, solid = false (without do_health_check: only whether it would hurt)
{
    if(hclk || superman)
        return false;
        
    int hp_mod[4];
    const int q30_px[4] = { dx1, dx1, dx2, dx2 }, q30_py[4] = { dy1, dy2, dy1, dy2 };
    int q30_cids[4] = { 0, 0, 0, 0 }, q30_best = 0;     // 2.55/3.0: the combos there, and the one that hurts most
    bool q30_kb = !q30_active();
    // the combo on the layer at a point (a 3.0 scrolling region: past the screen's edge, the region's screen there)
    auto q30_cmb = [](int cx, int cy, void *l) -> int { const int lyr = *(int *)l; return lyr>-1?MAPCOMBO2(lyr,cx,cy):MAPCOMBO(cx,cy); };
    
    hp_mod[0]=combo_class_buf[combobuf[q30_region_at(dx1,dy1,q30_cmb,&layer)].type].modify_hp_amount;
    hp_mod[1]=combo_class_buf[combobuf[q30_region_at(dx1,dy2,q30_cmb,&layer)].type].modify_hp_amount;
    hp_mod[2]=combo_class_buf[combobuf[q30_region_at(dx2,dy1,q30_cmb,&layer)].type].modify_hp_amount;
    hp_mod[3]=combo_class_buf[combobuf[q30_region_at(dx2,dy2,q30_cmb,&layer)].type].modify_hp_amount;
    
    if(q30_active())
    {
        // (upstream's _effectflag leaves out the last 7 pixels of the screen with 2.53's walk)
        const int edge = (q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) || get_bit(quest_rules, qr_LTTPWALK)) ? 0 : 7;
        const int maxx = q30_region_width() - q30_region_offset_x() - edge, maxy = q30_region_height() - q30_region_offset_y() - edge;

        for(int i=0; i<4; i++)
        {
            q30_cids[i] = (q30_px[i] < maxx && q30_py[i] < maxy) ? q30_region_at(q30_px[i],q30_py[i],q30_damage_at,&layer) : -1;
            hp_mod[i] = q30_damage_amount(q30_cids[i], q30_kb);
        }
    }

    int hp_modtotal=0;
    
    for(int i=0; i<4; i++)
    {
        if(get_bit(quest_rules,qr_DMGCOMBOPRI))
        {
            if(hp_modtotal >= 0)
                hp_modtotal = zc_min(hp_modtotal, hp_mod[i]);
            else if(hp_mod[i] < 0)
                hp_modtotal = zc_max(hp_modtotal, hp_mod[i]);
        }
        else
            hp_modtotal = zc_min(hp_modtotal, hp_mod[i]);
    }
    
    for(int i=3; i>=0; i--)
        if(hp_mod[i] == hp_modtotal)
            q30_best = q30_cids[i];
    
    hp_mod[0]=combo_class_buf[combobuf[MAPFFCOMBO(dx1,dy1)].type].modify_hp_amount;
    hp_mod[1]=combo_class_buf[combobuf[MAPFFCOMBO(dx1,dy2)].type].modify_hp_amount;
    hp_mod[2]=combo_class_buf[combobuf[MAPFFCOMBO(dx2,dy1)].type].modify_hp_amount;
    hp_mod[3]=combo_class_buf[combobuf[MAPFFCOMBO(dx2,dy2)].type].modify_hp_amount;

    if(q30_active())
        for(int i=0; i<4; i++)
        {
            q30_cids[i] = MAPFFCOMBO(q30_px[i],q30_py[i]);
            hp_mod[i] = q30_damage_amount(q30_cids[i], q30_kb);
        }

    int hp_modtotalffc = 0;
    
    for(int i=0; i<4; i++)
    {
        if(get_bit(quest_rules,qr_DMGCOMBOPRI))
        {
            if(hp_modtotalffc >= 0)
                hp_modtotalffc = zc_min(hp_modtotalffc, hp_mod[i]);
            else if(hp_mod[i] < 0)
                hp_modtotalffc = zc_max(hp_modtotalffc, hp_mod[i]);
        }
        else
            hp_modtotalffc = zc_min(hp_modtotalffc, hp_mod[i]);
    }
    
    int hp_modmin = zc_min(hp_modtotal, hp_modtotalffc);
    
    if(hp_modtotalffc < hp_modtotal)
        for(int i=3; i>=0; i--)
            if(hp_mod[i] == hp_modtotalffc)
                q30_best = q30_cids[i];
    
    bool global_ring = (get_bit(quest_rules,qr_RINGAFFECTDAMAGE) != 0);
    bool current_ring = ((tmpscr->flags6&fTOGGLERINGDAMAGE) != 0);
    
    int itemid = current_item_id(itype_boots);
    
    bool bootsnosolid = itemid >= 0 && 0 != (itemsbuf[itemid].flags & ITEM_FLAG1);

    // 2.55/3.0: whether the ring and the Peril Ring help here are their own flag 1 (the screen's
    // flag turns both around)
    bool q30_ring = global_ring != current_ring, q30_peril = q30_ring;

    if(q30_active())
    {
        q30_ring = ((q30_item_data(current_item_id(itype_ring)).flags & ITEM_FLAG1) != 0) != current_ring;
        q30_peril = ((q30_item_data(current_item_id(itype_perilring)).flags & ITEM_FLAG1) != 0) != current_ring;
    }
    
    if(hp_modmin<0)
    {
        // (2.55/3.0: boots with flag 3 don't protect him, nor does any item a bunny can't use)
        if((itemid<0) || (tmpscr->flags5&fDAMAGEWITHBOOTS) || (4<<current_item_power(itype_boots)<(abs(hp_modmin))) || (solid && bootsnosolid)
           || (q30_active() && (q30_item_flag(itemid, ITEM_FLAG3) || !q30_bunny_allows(itemid))) || !checkmagiccost(itemid))
        {
            if(!do_health_check)
                return true;

            int q30_hdir = q30_kb ? dir^1 : -1, q30_iframes = 48;   // (-1: no knockback)
            const int q30_hit = q30_hit_events(-hp_modmin, q30_ring, q30_hdir, q30_iframes, 4, q30_best, q30_peril ? 1 : 0);

            if(q30_hit == 0)    // a script nullified the hit
                return false;

            if(q30_hit < 0 && !q30_invincible(false))
            {
                int ringpow = ringpower(-hp_modmin, !q30_peril, !q30_ring);
                game->set_life(zc_max(game->get_life()-((q30_active() || global_ring!=current_ring) ? ringpow:-hp_modmin),0));
            }

            if(q30_hit_nokb)    // (2.55/3.0)
                return true;
            
            hitdir = q30_hdir;
            
            if (action != rafting && action != freeze)
            {
                if (action == swimming || hopclk == 0xFF || q30_is_side_swim())
                    action = swimhit;
                else
                    action = gothit;
            }
                
                
            hclk=q30_iframes;
            
            if(charging > 0 || spins > 0 || attack == wSword || attack == wHammer)
            {
                spins = charging = attackclk = 0;
                attack=none;
                tapping = false;
            }
            
            sfx(q30_hero_hurt_sfx(),pan(int(x)));
            return true;
        }
        else if(do_health_check) paymagiccost(itemid); // Boots are successful
    }
    
    return false;
}

// 2.55/3.0: upstream's doHit: Link's hit action, invincibility and sound (hdir -1: no knockback)
void LinkClass::q30_do_hit(int hdir, int iframes)
{
    hitdir = hdir;

    if(action != rafting && action != freeze)
        action = (action == swimming || hopclk == 0xFF || q30_is_side_swim()) ? swimhit : gothit;

    hclk = iframes;
    q30_lift_on_hit();

    if(charging > 0 || spins > 0 || attack == wSword || attack == wHammer)
    {
        spins = charging = attackclk = 0;
        attack = none;
        tapping = false;
    }

    sfx(q30_hero_hurt_sfx(), pan(int(x)));
}

// 2.55/3.0: upstream's trigger_damage_combo: a damage combo that a trigger set off hurts Link wherever he
// is, with his boots, rings and the hit events as when he stands on it, but never knocks him back
bool LinkClass::q30_trigger_damage(int cid)
{
    const Q30Combo *c = q30_combo(cid);

    if(!c || hclk || superman || q30_pit_falling())
        return false;

    const int hurt = (c->usrflags & 0x1) ? (int)(c->attributes[0] / 10000) : -combo_class_buf[combobuf[cid].type].modify_hp_amount;

    if(hurt <= 0)
        return false;

    const int itemid = current_item_id(itype_boots);

    if(itemid >= 0 && !q30_item_flag(itemid, ITEM_FLAG3) && !(tmpscr->flags5&fDAMAGEWITHBOOTS) && (4<<itemsbuf[itemid].power) >= hurt
       && !((c->walk & 0xF) && (itemsbuf[itemid].flags & ITEM_FLAG1)) && q30_bunny_allows(itemid) && checkmagiccost(itemid))
    {
        paymagiccost(itemid);   // (the boots protected him)
        return false;
    }

    const bool turned = (tmpscr->flags6&fTOGGLERINGDAMAGE) != 0;
    const bool ring = q30_item_flag(current_item_id(itype_ring), ITEM_FLAG1) != turned;
    const bool peril = q30_item_flag(current_item_id(itype_perilring), ITEM_FLAG1) != turned;
    int hdir = -1, iframes = 48;
    const int hit = q30_hit_events(hurt, ring, hdir, iframes, 4, cid, peril ? 1 : 0);

    if(hit == 0)    // a script nullified the hit
        return false;

    if(hit < 0 && !q30_invincible(false))
        game->set_life(zc_max(game->get_life()-ringpower(hurt, !peril, !ring),0));

    if(!q30_hit_nokb)
        q30_do_hit(hdir, iframes);

    return true;
}

// 2.55/3.0: a step effect combo that hurts Link itself, with no weapon (upstream's trigger_stepfx)
void LinkClass::q30_step_damage(int dmg)
{
    if(action == rafting || action == freeze || hclk)
        return;

    game->set_life(zc_max(game->get_life()-ringpower(dmg),0));
    q30_do_hit(-1, 48);
}

// (2.55/3.0, upstream's hithero: whether the enemy hurt him, and no other needs a look this frame)
bool LinkClass::hitlink(int hit2)
{
    enemy *const e30 = (enemy*)guys.spr(hit2);
    const bool harmless = q30_active() && ((e30->flags & Q30_GUY_NO_CONTACT) || e30->stunclk || e30->q30_frozenclock
                                           || (get_bit(quest_rules, qr_SAFEENEMYFADE) && e30->fading == fade_flicker)
                                           || (e30->d->family == eeGUY && !e30->dmisc1));

//printf("Stomp check: %d <= 12, %d < %d\n", int((y+16)-(((enemy*)guys.spr(hit2))->y)), (int)falling_oldy, (int)y);
    // (2.55/3.0: the boots' own cost)
    const int q30_stomp = q30_active() ? current_item_id(itype_stompboots) : -1;

    if((q30_active() ? q30_stomp > -1 : current_item(itype_stompboots) && checkmagiccost(current_item(itype_stompboots))) && (stomping ||
            (z + q30_fz() > e30->z + e30->q30_fz()) ||
            ((isSideview() && (y+16)-(((enemy*)guys.spr(hit2))->y)<=14) && falling_oldy<y)))
    {
        int itemid = q30_active() ? q30_stomp : current_item_id(itype_stompboots);
        paymagiccost(itemid);
        hit_enemy(hit2,wStomp,itemsbuf[itemid].power*zc_hero_dmgmult(),x,y,0,itemid);

        if(q30_active() && (itemsbuf[itemid].flags & ITEM_FLAG1))   // 2.55/3.0: boots with flag 1 bounce him up
            fall = -itemsbuf[itemid].misc1;
        
        if(itemsbuf[itemid].flags & ITEM_DOWNGRADE)
            game->set_item(itemid,false);
            
        // Stomp Boots script
        if(itemsbuf[itemid].script != 0 && !q30_item_script_busy(itemid))
        {
            q30_use_item_script(itemid);
        }
        
        return false;
    }
    else if(superman || !(scriptcoldet&1))
        return true;
    else if(harmless)
        return false;

    int q30_hdir = guys.spr(hit2)->hitdir(x,y,16,16,dir), q30_iframes = 48;
    const long q30_hit_uid = guys.spr(hit2)->getUID();
    const int q30_hit = q30_hit_events(enemy_dp(hit2), true, q30_hdir, q30_iframes, 0, q30_hit_uid);

    if(q30_hit == 0)    // a script nullified the hit
        return false;

    if(!q30_hit_safe)
        q30_hero_hit(0, hit2, e30);

    if(q30_hit < 0 && !q30_invincible(false))
    {
        int ringpow = ringpower(enemy_dp(hit2));
        game->set_life(zc_max(game->get_life()-ringpow,0));
    }
    
    if(!q30_hit_nokb)
    {
    hitdir = q30_hdir;
    
    if(action==swimming || hopclk==0xFF || q30_is_side_swim())
        action=swimhit;
    else
        action=gothit;
        
    hclk=q30_iframes;
    q30_lift_on_hit();
    sfx(q30_hero_hurt_sfx(),pan(int(x)));
    }

    if(q30_hit > 0 && (hit2 = q30_sprite_index(guys, hit2, q30_hit_uid)) < 0)
        return true;    // a script that saw the hit removed the enemy
    
    if(!q30_hit_nokb && (charging > 0 || spins > 0 || attack == wSword || attack == wHammer))
    {
        spins = charging = attackclk = 0;
        attack=none;
        tapping = false;
    }
    
    enemy_scored(hit2);
    int dm7 = ((enemy*)guys.spr(hit2))->dmisc7;
    int dm8 = ((enemy*)guys.spr(hit2))->dmisc8;
    
    switch(((enemy*)guys.spr(hit2))->family)
    {
    case eeWALLM:
        if(((enemy*)guys.spr(hit2))->hp>0)
        {
            GrabLink(hit2);
            inwallm=true;
            action=none;
        }
        
        break;
        
        //case eBUBBLEST:
        //case eeBUBBLE:
    case eeWALK:
    {
        int itemid = current_item_id(itype_whispring);
        //I can only assume these are supposed to be int, not bool ~pkmnfrk
        int sworddivisor = ((itemid>-1 && itemsbuf[itemid].misc1 & 1) ? itemsbuf[itemid].power : 1);
        int itemdivisor = ((itemid>-1 && itemsbuf[itemid].misc1 & 2) ? itemsbuf[itemid].power : 1);

        if(q30_active())    // (2.55/3.0: the shield too, upstream's e8tSHIELD)
            q30_bubble_shield_jinx(((enemy*)guys.spr(hit2))->id & 0xFFF, dm7, (itemid>-1 && (itemsbuf[itemid].misc1 & 4)) ? itemsbuf[itemid].power : 1,
                                   itemid>-1 && (itemsbuf[itemid].flags & ITEM_FLAG1));
        
        switch(dm7)
        {
        case e7tTEMPJINX:
            if(dm8==0 || dm8==2)
                if(swordclk>=0 && !(sworddivisor==0))
                    swordclk=150;
                    
            if(dm8==1 || dm8==2)
                if(itemclk>=0 && !(itemdivisor==0))
                    itemclk=150;
                    
            break;
            
        case e7tPERMJINX:
            if(dm8==0 || dm8==2)
                if(sworddivisor) swordclk=(itemid >-1 && itemsbuf[itemid].flags & ITEM_FLAG1)? int(150/sworddivisor) : -1;
                
            if(dm8==1 || dm8==2)
                if(itemdivisor) itemclk=(itemid >-1 && itemsbuf[itemid].flags & ITEM_FLAG1)? int(150/itemdivisor) : -1;
                
            break;
            
        case e7tUNJINX:
            if(dm8==0 || dm8==2)
                swordclk=0;
                
            if(dm8==1 || dm8==2)
                itemclk=0;
                
            break;
            
        case e7tTAKEMAGIC:
            game->change_dmagic(-dm8*game->get_magicdrainrate());
            break;
            
        case e7tTAKERUPEES:
            game->change_drupy(-dm8);
            break;
            
        case e7tDRUNK:
            drunkclk += dm8;
            break;
        }
        
        if(dm7 >= e7tEATITEMS)
        {
            EatLink(hit2);
            inlikelike=(dm7 == e7tEATHURT ? 2:1);
            action=none;
        }
    }
    }

    return true;
}

// A routine used exclusively by startwpn,
// to switch Link's weapon if his current weapon (bombs) was depleted.
void LinkClass::deselectbombs(int super)
{
    // 2.55/3.0 (upstream's deselectbombs): nothing moves under qr_NEVERDISABLEAMMOONSUBSCREEN or
    // while a script holds a bomb of the kind on A or B. Otherwise the button with the bomb
    // that was used moves left to an item it can hold: B, else X or Y, else A, and only one that
    // holds that kind of bomb (2.53 moves A whenever B doesn't have it; with counters checking the
    // buttons as they change, B may already have moved on).
    if(q30_active())
    {
        const int type = super ? itype_sbomb : itype_bomb;

        if(q30_quest_rule(161))     // qr_NEVERDISABLEAMMOONSUBSCREEN
            return;

        if((q30_forced_awpn >= 0 && getItemFamily(itemsbuf, q30_forced_awpn) == type) ||
           (q30_forced_bwpn >= 0 && getItemFamily(itemsbuf, q30_forced_bwpn) == type))
            return;

        // (with the newer subscreens each button moves on its own page: q30_btn_shift)
        const bool paged = q30_paged_buttons();

        if(getItemFamily(itemsbuf,Bwpn&0x0FFF)==type && (directWpn<0 || Bwpn==directWpn))
        {
            if(paged)
                q30_btn_shift(Q30_BTN_B, SEL_VERIFY_LEFT, true);
            else
            {
                int temp = selectWpn_new(SEL_VERIFY_LEFT, game->bwpn, game->awpn);
                Bwpn = Bweapon(temp);
                directItemB = directItem;
                game->bwpn = temp;
            }
        }
        else if(q30_use_x_button() && getItemFamily(itemsbuf,Xwpn&0x0FFF)==type && (directWpn<0 || Xwpn==directWpn))
        {
            if(paged)
                q30_btn_shift(Q30_BTN_X, SEL_VERIFY_LEFT, true);
            else
                q30_select_next_button_item(true, SEL_VERIFY_LEFT);
        }
        else if(q30_use_y_button() && getItemFamily(itemsbuf,Ywpn&0x0FFF)==type && (directWpn<0 || Ywpn==directWpn))
        {
            if(paged)
                q30_btn_shift(Q30_BTN_Y, SEL_VERIFY_LEFT, true);
            else
                q30_select_next_button_item(false, SEL_VERIFY_LEFT);
        }
        else if(getItemFamily(itemsbuf,Awpn&0x0FFF)==type && (directWpn<0 || Awpn==directWpn))
        {
            if(paged)
                q30_btn_shift(Q30_BTN_A, SEL_VERIFY_LEFT, true);
            else
            {
                int temp = selectWpn_new(SEL_VERIFY_LEFT, game->awpn, game->bwpn);
                Awpn = Bweapon(temp);
                directItemA = directItem;
                game->awpn = temp;
            }
        }

        return;
    }

    if(getItemFamily(itemsbuf,Bwpn&0x0FFF)==(super? itype_sbomb : itype_bomb) && (directWpn<0 || Bwpn==directWpn))
    {
        int temp = selectWpn_new(SEL_VERIFY_LEFT, game->bwpn, game->awpn);
        Bwpn = Bweapon(temp);
        directItemB = directItem;
        game->bwpn = temp;
    }
    else
    {
        int temp = selectWpn_new(SEL_VERIFY_LEFT, game->awpn, game->bwpn);
        Awpn = Bweapon(temp);
        directItemA = directItem;
        game->awpn = temp;
    }
}

int potion_life=0;
int potion_magic=0;

// 2.55/3.0's Note (277) and Refill (278) items (upstream's startwpn cases). False: it couldn't be
// used, with the error sound.
bool LinkClass::q30_use_note_refill(int itemid)
{
    const itemdata &it = itemsbuf[itemid];

    if(!checkmagiccost(itemid))
    {
        q30_item_error();
        return false;
    }

    if(q30_item_family(itemid) == 277)
    {
        if(!msg_active && q30_play_combo_string((int)it.misc1))
        {
            sfx(it.usesound);
            paymagiccost(itemid);
            q30_start_cooldown(itemid);
        }

        dowpn = -1;     // (its script doesn't run)
        return true;
    }

    // attributes 1 to 5: counters, 6 to 10: how much each gets (or loses)
    const long ctrs[5] = { it.misc1, it.misc2, it.misc3, it.misc4, it.misc5 };
    const long amounts[5] = { it.misc6, it.misc7, it.misc8, it.misc9, it.misc10 };
    bool did_something = false;

    if(it.flags & ITEM_FLAG1)   // cures the sword jinx
    {
        did_something = swordclk != 0;
        swordclk = 0;
        verifyAWpn();
    }

    for(int q = 0; q < 5; ++q)
    {
        if(ctrs[q] < 0 || ctrs[q] >= Q30_MAX_COUNTERS)
            continue;

        const byte ctr = (byte)ctrs[q];
        const int amount = zc_max(-32768, zc_min(32767, (int)amounts[q]));
        const int have = game->get_counter(ctr), draining = game->get_dcounter(ctr), full = game->get_maxcounter(ctr);

        // (nothing to do for a counter that is full, or empty when it takes away, or gets there by itself)
        if(!amount || (amount > 0 ? have + draining >= full : have + draining <= 0))
            continue;

        did_something = true;

        // flag 2: bit by bit; so too if only what is still draining leaves room
        if((it.flags & ITEM_FLAG2) || (amount > 0 ? have >= full : have <= 0))
            game->change_dcounter(amount, ctr);
        else
            game->change_counter(amount, ctr);
    }

    if(!did_something)
    {
        q30_item_error();
        return false;
    }

    paymagiccost(itemid);
    q30_start_cooldown(itemid);
    sfx(it.usesound);
    return true;
}

bool LinkClass::startwpn(int itemid)
{
    if(itemid < 0) return false;

    // 2.55/3.0: an item on cooldown does nothing (upstream startwpn; a sword's, wand's or cane's
    // cooldown is for its swing, which checks it)
    if(q30_active() && q30_on_cooldown(itemid) && (itemid >= MAXITEMS || (itemsbuf[itemid].family != itype_sword
       && itemsbuf[itemid].family != itype_wand && itemsbuf[itemid].family != itype_cbyrna)))
        return false;

    {
        int q30_used = q30_startwpn(itemid);

        if(q30_used == 2)   // 2.55/3.0: the bug net, swung like a sword (upstream's wBugNet)
        {
            if(action==attacking && attack==Q30W_BUGNET)
                return false;

            if(!checkmagiccost(itemid))     // (bunny included)
            {
                q30_item_error();
                return false;
            }

            paymagiccost(itemid);
            q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
            action=attacking;
            attack=Q30W_BUGNET;
            attackclk=0;
            q30_bugnet_start(itemid);
            return false;
        }

        if(q30_used >= 0)
            return q30_used != 0;
    }

    if(((dir==up && y<24) || (dir==down && y>128) ||
            (dir==left && x<32) || (dir==right && x>208)) && !(get_bit(quest_rules,qr_ITEMSONEDGES) || inlikelike))
        return false;
        
    int wx=x;
    int wy=y-q30_fz();
    int wz=z;
    bool ret = true;
    
    switch(dir)
    {
    case up:
        wy-=16;
        break;
        
    case down:
        wy+=16;
        break;
        
    case left:
        wx-=16;
        break;
        
    case right:
        wx+=16;
        break;
    }
    
    bool use_hookshot=true;
    
    switch(q30_item_switch_family(itemid))
    {
    case itype_potion:
        if(!checkmagiccost(itemid))
        {
            q30_item_error();   // (2.55/3.0: an item Link can't pay for or use sounds the error sound)
            return false;
        }
            
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        
        if(itemsbuf[itemid].misc1 || itemsbuf[itemid].misc2)
        {
            refill_what=REFILL_ALL;
            refill_why=itemid;
            StartRefill(REFILL_ALL);
            potion_life = game->get_life();
            potion_magic = game->get_magic();
            
            //add a quest rule or an item option that lets you specify whether or not to pause music during refilling
            //music_pause();
            while(refill())
            {
                put_passive_subscr(framebuf,&QMisc,0,passive_subscreen_offset,false,sspUP);
                advanceframe(true);
            }
            
            //add a quest rule or an item option that lets you specify whether or not to pause music during refilling
            //music_resume();
            ret = false;
        }
        
        break;
        
    case itype_rocs:
    {
        if(q30_active())    // 2.55/3.0: upstream's do_jump (no jump: the feather isn't used up)
        {
            if(!q30_do_jump(itemid, false))
                return false;
        }
        else if(!inlikelike && q30_hz()==0 && charging==0 && !(isSideview() && !ON_SIDEPLATFORM && !ladderx && !laddery) && hoverclk==0)
        {
            if(!checkmagiccost(itemid))
                return false;
                
            paymagiccost(itemid);
            fall -= FEATHERJUMP*(itemsbuf[itemid].power+2);
            
            // Reset the ladder, unless on an unwalkable combo
            if((ladderx || laddery) && !(_walkflag(ladderx,laddery,0)))
                reset_ladder();
                
            sfx(itemsbuf[itemid].usesound,pan(int(x)));
        }
        
        ret = false;
    }
    break;
    
    case itype_letter:
    {
        if(current_item(itype_letter)==i_letter &&
                tmpscr[currscr<128?0:1].room==rP_SHOP &&
                tmpscr[currscr<128?0:1].guy &&
                ((currscr<128&&!(DMaps[currdmap].flags&dmfGUYCAVES))||(currscr>=128&&DMaps[currdmap].flags&dmfGUYCAVES))
          )
        {
            int usedid = getItemID(itemsbuf, itype_letter,i_letter+1);
            
            if(usedid != -1)
                getitem(usedid, true);
                
            sfx(tmpscr[currscr<128?0:1].secretsfx);
            setupscreen();
            action=none;
            q30_start_cooldown(itemid);     // (2.55/3.0, upstream)
        }
        
        ret = false;
    }
    break;
    
    case itype_whistle:
    {
        bool whistleflag;
        
        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
            
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        sfx(itemsbuf[itemid].usesound);
        
        if(dir==up || dir==right)
            ++blowcnt;
        else
            --blowcnt;
            
        // 2.55/3.0 in a replay: no sound plays, so the wait is the sound's length in frames, as in
        // upstream's replays (hero.cpp: frames_to_wait = sound.get_len_frames())
        const int q30_whistle_frames = (q30_active() && replay_active()) ? q30_sfx_len_frames(itemsbuf[itemid].usesound) : -1;
        
        for(int q30_n = 0; q30_whistle_frames >= 0 ? q30_n < q30_whistle_frames : zc_session_value(SV_SOUND, sfx_allocated(itemsbuf[itemid].usesound))!=0; ++q30_n)
        {
            advanceframe(true);
            
            if(Quit)
                return false;
        }
        
        Lwpns.add(new weapon(x,y-q30_fz(),z,wWhistle,0,0,dir,itemid,getUID()));
        
        if(whistleflag=findentrance(x,y,mfWHISTLE,q30_quest_rule(Q30_QR_PERMANENT_WHISTLE_SECRETS)))
            didstuff |= did_whistle;
            
        if((didstuff&did_whistle && itemsbuf[itemid].flags&ITEM_FLAG1) || currscr>=128)
            return false;
            
        if(itemsbuf[itemid].flags&ITEM_FLAG1) didstuff |= did_whistle;
        
        if((tmpscr->flags&fWHISTLE) || (tmpscr->flags7 & fWHISTLEWATER)
                || (tmpscr->flags7&fWHISTLEPAL))
        {
            whistleclk=0;                                       // signal to start drying lake or doing other stuff
        }
        else
        {
            int where = itemsbuf[itemid].misc1;
            
            if(where>right) where=dir^1;

            int vl, vt, vr, vb;     // (a 3.0 scrolling region: from the camera's edge; the screen's elsewhere)
            q30_region_view_bounds(&vl, &vt, &vr, &vb);

            if(((DMaps[currdmap].flags&dmfWHIRLWIND && TriforceCount()) || DMaps[currdmap].flags&dmfWHIRLWINDRET) &&
                    itemsbuf[itemid].misc2 >= 0 && itemsbuf[itemid].misc2 <= 8 && !whistleflag)
                Lwpns.add(new weapon((fix)(where==left?vr-16:where==right?vl:x),(fix)(where==down?vt:where==up?vb-16:y),
                                     (fix)0,wWind,0,0,where,itemid,getUID()));
                                     
            whistleitem=itemid;
        }
        
        ret = false;
    }
    break;
    
    case itype_bomb:
    {
        //Remote detonation
        if(Lwpns.idCount(wLitBomb) >= zc_max(itemsbuf[itemid].misc2,1))
        {
            weapon *ew = (weapon*)(Lwpns.spr(Lwpns.idFirst(wLitBomb)));
            
            while(Lwpns.idCount(wLitBomb) && ew->misc == 0)
            {
		//If this ever needs a version check, in the future. -z
		if ( quest_header_zelda_version > 0x250 || ( quest_header_zelda_version == 0x250 && quest_header_zelda_build > 31 ) )
		{
			if ( ew->power > 1 ) //Don't reduce 1 to 0. -Z
				ew->power *= 0.5; //Remote bombs were dealing double damage. -Z
		}
                ew->misc=50;
                ew->clk=ew->misc-3;
                ew->id=wBomb;
                ew = (weapon*)(Lwpns.spr(Lwpns.idFirst(wLitBomb)));
            }
            
            if(itemsbuf[itemid].misc1 <= 0)     // 2.55/3.0: remote bombs' cooldown (upstream)
                q30_start_cooldown(itemid);

            deselectbombs(false);
            return false;
        }
        
        //Remote bombs:
        //Even if you have no bombs, the icon remains so that you can detonate laid bombs.
        //But the remaining code requires at least one bomb.
        // (2.55/3.0: upstream's checkmagiccost asks for the bomb's costs, one bomb and any magic,
        // and a bomb Link can't pay for sounds the quest's error sound: q30_item_error)
        // 2.55/3.0: the item's two costs alone, whichever counters they use (the reader gives an
        // old bomb item its one bomb as the second cost), paid as upstream's paymagiccost
        if(q30_active())
        {
            if(!q30_item_costs_payable(itemid))
            {
                q30_item_error();
                return false;
            }

            q30_pay_item_costs(itemid);
        }
        else
        {
        if(!game->get_bombs() && !current_item_power(itype_bombbag))
        {
            q30_item_error();
            return false;
        }

        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }

        paymagiccost(itemid);

        if(!get_debug() && !current_item_power(itype_bombbag))
            game->change_bombs(-1);
        }
            
        if(itemsbuf[itemid].misc1>0) // If not remote bombs
            q30_start_cooldown(itemid);     // (2.55/3.0, upstream)

        if(itemsbuf[itemid].misc1>0) // If not remote bombs
            deselectbombs(false);
            
        if(isdungeon())
        {
            wy=zc_max(wy,16);
        }
        
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wLitBomb,itemsbuf[itemid].fam_type,
                             itemsbuf[itemid].power*zc_hero_dmgmult(),dir,itemid,getUID()));
        sfx(WAV_PLACE,pan(wx));
    }
    break;
    
    case itype_sbomb:
    {
        //Remote detonation
        if(Lwpns.idCount(wLitSBomb) >= zc_max(itemsbuf[itemid].misc2,1))
        {
            weapon *ew = (weapon*)(Lwpns.spr(Lwpns.idFirst(wLitSBomb)));
            
            while(Lwpns.idCount(wLitSBomb) && ew->misc == 0)
            {
                ew->misc=50;
                ew->clk=ew->misc-3;
                ew->id=wSBomb;
                ew = (weapon*)(Lwpns.spr(Lwpns.idFirst(wLitSBomb)));
            }
            
            if(itemsbuf[itemid].misc1 <= 0)     // 2.55/3.0: remote bombs' cooldown (upstream)
                q30_start_cooldown(itemid);

            deselectbombs(true);
            return false;
        }
        
        //Remote bombs:
        //Even if you have no bombs, the icon remains so that you can detonate laid bombs.
        //But the remaining code requires at least one bomb.
        bool magicbag = (current_item_power(itype_bombbag)
                         && itemsbuf[current_item_id(itype_bombbag)].flags & ITEM_FLAG1);
                         
        if(q30_active())    // 2.55/3.0: the item's two costs, as for bombs
        {
            if(!q30_item_costs_payable(itemid))
            {
                q30_item_error();
                return false;
            }

            q30_pay_item_costs(itemid);
        }
        else
        {
        if(!game->get_sbombs() && !magicbag)
        {
            q30_item_error();   // (2.55/3.0, as for bombs)
            return false;
        }

        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }

        paymagiccost(itemid);

        if(!get_debug() && !magicbag)
            game->change_sbombs(-1);
        }
            
        if(itemsbuf[itemid].misc1>0) // If not remote bombs
            q30_start_cooldown(itemid);     // (2.55/3.0, upstream)

        if(itemsbuf[itemid].misc1>0) // If not remote bombs
            deselectbombs(true);
            
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wLitSBomb,itemsbuf[itemid].fam_type,itemsbuf[itemid].power*zc_hero_dmgmult(),dir, itemid,getUID()));
        sfx(WAV_PLACE,pan(wx));
    }
    break;
    
    case itype_wand:
    {
        // 2.55/3.0: the wand paid for this magic as it was swung (its flag 6), shot or not
        const bool q30_paid = (q30_paid_swing & Q30_PAID_WAND) != 0;

        if(Lwpns.idCount(wMagic))
        {
            q30_paid_swing &= ~Q30_PAID_WAND;
            return false;
        }
            
        int bookid = current_item_id(itype_book);

        if(q30_active() && bookid > -1 && q30_on_cooldown(bookid))     // (2.55/3.0: a book on cooldown adds nothing)
            bookid = -1;

        bool paybook = (bookid>-1 && checkmagiccost(bookid));
        
        if(!(itemsbuf[itemid].flags&ITEM_FLAG1) && !paybook)  //Can the wand shoot without the book?
        {
            q30_paid_swing &= ~Q30_PAID_WAND;
            return false;
        }
            
        if(q30_paid ? !q30_bunny_allows(itemid) : !checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
            
        if(Lwpns.idCount(wBeam))
            Lwpns.del(Lwpns.idFirst(wBeam));
            
        int type = -1; int pow = -1;
		if ( get_bit(quest_rules,qr_BROKENBOOKCOST) )
		{
			type = bookid != -1 ? current_item(itype_book) : itemsbuf[itemid].fam_type;
			pow = (bookid != -1 ? current_item_power(itype_book) : itemsbuf[itemid].power)*zc_hero_dmgmult();
		}
		else
		{
			type = (bookid != -1 && paybook) ? current_item(itype_book) : itemsbuf[itemid].fam_type;
			pow = ((bookid != -1 && paybook) ? current_item_power(itype_book) : itemsbuf[itemid].power)*zc_hero_dmgmult();
		}
        
        for(int i=(spins==1?up:dir); i<=(spins==1 ? right:dir); i++)
            if(dir!=(i^1))
                {
					weapon *magic = new weapon((fix)wx,(fix)wy,(fix)wz,wMagic,type,pow,i, itemid,getUID());
					if(paybook)magic->linkedItem = bookid;
						Lwpns.add(magic);
				}
                
        if(!q30_paid)
            paymagiccost(itemid);

        q30_paid_swing &= ~Q30_PAID_WAND;
        
        if(paybook)
            paymagiccost(q30_active() ? bookid : current_item_id(itype_book));

        if(paybook)
            q30_start_cooldown(bookid);     // 2.55/3.0: the book's cooldown (upstream; the wand's starts as it swings)
	//if ( quest_header_zelda_version < 0x250 || ( quest_header_zelda_version == 0x250 && quest_header_zelda_build < 32 ) )
	//{
	//	sfx(WAV_FIRE,pan(wx));
	//}
	//else
	//{
		if(q30_active())    // 2.55/3.0: the wand's own sound, or the book's attribute 2 with its flag 4
		{
		    if(bookid != -1 && (itemsbuf[bookid].flags & ITEM_FLAG4))
		        sfx((int)itemsbuf[bookid].misc2,pan(wx));
		    else
		        sfx(itemsbuf[itemid].usesound,pan(wx));
		}
		else if(bookid != -1)
		{
		    sfx(itemsbuf[bookid].usesound,pan(wx));
		}
		else
		{
		    sfx(itemsbuf[itemid].usesound,pan(wx));
		}
	//}
    }
    /*
    //    Fireball Wand
    Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wRefFireball,0,2*zc_hero_dmgmult(),dir));
    switch (dir)
    {
    case up:
      Lwpns.spr(Lwpns.Count()-1)->angle=-PI/2;
      Lwpns.spr(Lwpns.Count()-1)->dir=up;
      break;
    case down:
      Lwpns.spr(Lwpns.Count()-1)->angle=PI/2;
      Lwpns.spr(Lwpns.Count()-1)->dir=down;
      break;
    case left:
      Lwpns.spr(Lwpns.Count()-1)->angle=PI;
      Lwpns.spr(Lwpns.Count()-1)->dir=left;
      break;
    case right:
      Lwpns.spr(Lwpns.Count()-1)->angle=0;
      Lwpns.spr(Lwpns.Count()-1)->dir=right;
      break;
    }
    Lwpns.spr(Lwpns.Count()-1)->clk=16;
    ((weapon*)Lwpns.spr(Lwpns.Count()-1))->step=3.5;
    Lwpns.spr(Lwpns.Count()-1)->dummy_bool[0]=true; //homing
    */
    break;
    
    case itype_sword:
    {
        // 2.55/3.0: paid for as the sword was swung (its flag 6). Upstream asks only a bunny here, so
        // a beam Link can't pay for still flies and takes what he has left.
        const bool q30_paid = (q30_paid_swing & Q30_PAID_SWORD) != 0;

        if(q30_active() ? (!q30_bunny_allows(itemid) && (q30_paid || q30_item_costs_payable(itemid))) : !checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
            
        if((Lwpns.idCount(wBeam) && spins==0)||Lwpns.idCount(wMagic))
        {
            q30_paid_swing &= ~Q30_PAID_SWORD;
            return false;
        }
            
        if(!q30_paid)
            paymagiccost(itemid);

        q30_paid_swing &= ~Q30_PAID_SWORD;
        float temppower;
        
        if(itemsbuf[itemid].flags & ITEM_FLAG2)
        {
            temppower=zc_hero_dmgmult()*itemsbuf[itemid].power;
            temppower=temppower*itemsbuf[itemid].misc2;
            temppower=temppower/100;
        }
        else
        {
            temppower = zc_hero_dmgmult()*itemsbuf[itemid].misc2;
        }
        
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wBeam,itemsbuf[itemid].fam_type,int(temppower),dir,itemid,getUID()));
        sfx(q30_active() ? q30_item_usesound2(itemid) : WAV_BEAM,pan(wx));     // (2.55/3.0: its second use sound)
    }
    break;
    
    case itype_candle:
    {
        // 2.55/3.0: its uses a screen (attribute 3) are each candle's own, unless qr_CANDLES_SHARED_LIMIT,
        // and attribute 2 is how many fires there may be at once
        static std::map<int, int> q30_uses;
        const int q30_key = q30_version_rule(253) ? -1 : itemid;

        if(!(didstuff&did_candle))
            q30_uses.clear();

        if(itemsbuf[itemid].flags&ITEM_FLAG1 && (q30_active() ? q30_uses[q30_key] >= zc_max(1, itemsbuf[itemid].misc3) : (didstuff&did_candle) != 0))
        {
            return false;
        }
        
        if(Lwpns.idCount(wFire) >= (q30_active() && itemsbuf[itemid].misc2 >= 1 ? itemsbuf[itemid].misc2 : 2))
        {
            return false;
        }
        
        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
        
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        
        if(itemsbuf[itemid].flags&ITEM_FLAG1)
        {
            didstuff|=did_candle;
            ++q30_uses[q30_key];
        }
        
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wFire,
                             (itemsbuf[itemid].fam_type > 1), //To do with combo flags
                             itemsbuf[itemid].power*zc_hero_dmgmult(),dir,itemid,getUID()));
        sfx(itemsbuf[itemid].usesound,pan(wx));
        attack=wFire;
    }
    break;
    
    case itype_arrow:
    {
        // (2.55/3.0: attribute 2 is how many there may be, at least one; 2.53 allows one more)
        if(q30_active() ? Lwpns.idCount(wArrow) >= zc_max(1, (int)itemsbuf[itemid].misc2) : Lwpns.idCount(wArrow) > itemsbuf[itemid].misc2)
            return false;
            
        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
        
        // 2.55/3.0: the arrow or rupee is one of the item's own two costs, paid below (the reader
        // gives an old arrow its second one)
        if(q30_active())
            ;
        else if(get_bit(quest_rules,qr_TRUEARROWS) && !current_item_power(itype_quiver))
        {
            if(game->get_arrows()<=0)
                return false;
                
            game->change_arrows(-1);
        }
        else if(!current_item_power(itype_quiver) && !current_item_power(itype_wallet))
        {
            if(game->get_drupy()+game->get_rupies()<=0)
                return false;
                
            game->change_drupy(-1);
        }
        
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wArrow,itemsbuf[itemid].fam_type,zc_hero_dmgmult()*itemsbuf[itemid].power,dir,itemid,getUID()));
        ((weapon*)Lwpns.spr(Lwpns.Count()-1))->step*=(current_item_power(itype_bow)+1)/2;
        sfx(itemsbuf[itemid].usesound,pan(wx));
    }
    break;
    
    case itype_bait:
    {
        if(Lwpns.idCount(wBait)) //TODO: More than one Bait per screen?
            return false;
            
        const bool grumble = tmpscr->room==rGRUMBLE && (!getmapflag() || q30_below_returns());

        // 2.55/3.0's bait flags: 2 only for a hungry enemy, 3 kept when it is fed, 4 free anywhere else,
        // 5 anywhere else only asked for its cost
        const word q30_bait = (q30_active() && !grumble) ? itemsbuf[itemid].flags : 0;

        if((q30_active() && !q30_bunny_allows(itemid)) || (q30_bait & ITEM_FLAG2) || (!(q30_bait & ITEM_FLAG4) && !checkmagiccost(itemid)))
        {
            q30_item_error();
            return false;
        }
            
        if(!(q30_bait & (ITEM_FLAG4|ITEM_FLAG5)))
            paymagiccost(itemid);

        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        sfx(itemsbuf[itemid].usesound,pan(wx));
        
        if(grumble)
        {
            items.add(new item((fix)wx,(fix)wy,(fix)0,q30_active() ? itemid : iBait,ipDUMMY+ipFADE,0));
            fadeclk=66;
            dismissmsg();
            clear_bitmap(pricesdisplaybuf);
            set_clip_state(pricesdisplaybuf, 1);
            //    putscr(scrollbuf,0,0,tmpscr);
            setmapflag();

            if(!q30_active() || !(itemsbuf[itemid].flags & ITEM_FLAG3))
            {
                removeItemsOfFamily(game,itemsbuf,itype_bait);
                verifyBothWeapons();
            }

            sfx(tmpscr->secretsfx);
            return false;
        }
        
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wBait,0,0,dir,itemid,getUID()));
    }
    break;
        
    case itype_brang:
    {
        if(Lwpns.idCount(wBrang) > itemsbuf[itemid].misc2)
            return false;
            
        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
            
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        current_item_power(itype_brang);
        Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wBrang,itemsbuf[itemid].fam_type,(itemsbuf[itemid].power*zc_hero_dmgmult()),dir,itemid,getUID()));
    }
    break;
    
    case itype_hookshot:
        if(inlikelike || Lwpns.idCount(wHookshot))
            return false;

        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }

        if(!q30_switchhook_defer_cost(itemid))  // 2.55+ switch hook "Cost on Swap"
            paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0 (upstream: after the cost, paid or not)
        
        for(int i=-1; i<(q30_quest_rule(Q30_QR_HOOKSHOTALLLAYER)?6:2); i++)
        {
            if(dir==up)
            {
                if((combobuf[MAPCOMBO2(i,x,y-7)].type==cHSGRAB)||
                        (_walkflag(x+2,y+4,1) && !ishookshottable(int(x),int(y+4))))
                {
                    use_hookshot=false;
                }
            }
            else if(dir==down)
            {
                if((combobuf[MAPCOMBO2(i,x+12,y+23)].type==cHSGRAB))
                {
                    use_hookshot=false;
                }
            }
            else if(dir==left)
            {
                if((combobuf[MAPCOMBO2(i,x-7,y+12)].type==cHSGRAB))
                {
                    use_hookshot=false;
                }
            }
            else if(dir==right)
            {
                if((combobuf[MAPCOMBO2(i,x+23,y+12)].type==cHSGRAB))
                {
                    use_hookshot=false;
                }
            }
        }

        // 2.55/3.0: nor beside the other things it holds on to; the switch hook doesn't mind them
        if(q30_item_is_switchhook(itemid))
            use_hookshot = !(dir==up && _walkflag(x+2,y+4,1) && !ishookshottable(int(x),int(y+4)));
        else if(dir>right ? q30_hookshot_grabs((int)x + ((dir==r_down || dir==r_up) ? 9 : 6), (int)y + 13)
                : q30_hookshot_grabs((int)x + (dir==up ? 2 : dir==down ? 12 : dir==left ? -7 : 23),
                                     (int)y + (dir==up ? -7 : dir==down ? 23 : 12)))
            use_hookshot=false;

        q30_hookshot_let_go();
        
        if(use_hookshot)
        {
            int hookitem = itemsbuf[itemid].fam_type;
            int hookpower = itemsbuf[itemid].power;
            
            if(Lwpns.Count()>=Lwpns.getMax())   // 255, unless a 2.55/3.0 script set another
            {
                Lwpns.del(0);
            }

            if(Lwpns.Count()>=Lwpns.getMax()-1)
            {
                Lwpns.del(0);
            }
            
            if(dir==up)
            {
                hookshot_used=true;
                Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wHSHandle,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                Lwpns.add(new weapon((fix)wx,(fix)wy-4,(fix)wz,wHookshot,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                hs_startx=wx;
                hs_starty=wy-4;
            }
            
            if(dir==down)
            {
                int offset=get_bit(quest_rules,qr_HOOKSHOTDOWNBUG)?4:0;
                hookshot_used=true;
                Lwpns.add(new weapon((fix)wx,(fix)wy+offset,(fix)wz,wHSHandle,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                Lwpns.add(new weapon((fix)wx,(fix)wy+offset,(fix)wz,wHookshot,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                hs_startx=wx;
                hs_starty=wy;
            }
            
            if(dir==left)
            {
                hookshot_used=true;
                Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wHSHandle,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                Lwpns.add(new weapon((fix)(wx-4),(fix)wy,(fix)wz,wHookshot,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                hs_startx=wx-4;
                hs_starty=wy;
            }
            
            if(dir==right)
            {
                hookshot_used=true;
                Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wHSHandle,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                Lwpns.add(new weapon((fix)(wx+4),(fix)wy,(fix)wz,wHookshot,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                hs_startx=wx+4;
                hs_starty=wy;
            }

            if(q30_active() && dir>right && dir<=r_down)        // (a script turned him this way)
            {
                const int offset=(dir==r_down || dir==l_down) && get_bit(quest_rules,qr_HOOKSHOTDOWNBUG) ? 4 : 0;
                hookshot_used=true;
                Lwpns.add(new weapon((fix)wx,(fix)wy+offset,(fix)wz,wHSHandle,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                Lwpns.add(new weapon((fix)(wx+((dir==r_down || dir==r_up) ? 4 : -4)),(fix)wy+offset,(fix)wz,wHookshot,hookitem,
                                     hookpower*zc_hero_dmgmult(),dir,itemid,getUID()));
                hs_startx=wx+4;
                hs_starty=wy;
            }
            
            hookshot_frozen=true;
        }
        
        break;
        
    case itype_dinsfire:
        if(q30_hz()!=0 || (isSideview() && !ON_SIDEPLATFORM && !q30_is_side_swim() && !q30_on_svladder))
            return false;
            
        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
            
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        action=casting;
        magicitem=itemid;
        break;
        
    case itype_faroreswind:
        if(q30_hz()!=0 || (isSideview() && !ON_SIDEPLATFORM && !q30_is_side_swim() && !q30_on_svladder))
            return false;
            
        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
            
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        action=casting;
        magicitem=itemid;
        break;
        
    case itype_nayruslove:
        if(q30_hz()!=0 || (isSideview() && !ON_SIDEPLATFORM && !q30_is_side_swim() && !q30_on_svladder))
            return false;
            
        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }
            
        paymagiccost(itemid);
        q30_start_cooldown(itemid);     // 2.55/3.0: its cooldown (upstream)
        action=casting;
        magicitem=itemid;
        break;
        
    case itype_cbyrna:
    {
        //Beams already deployed
        if(Lwpns.idCount(wCByrna))
        {
            stopCaneOfByrna();
            return false;
        }
        
        if(!checkmagiccost(itemid))
	{
		stop_sfx(itemsbuf[itemid].usesound); //if we can't pay the cost, kill the sound. 
		//last_cane_of_byrna_item_id = -1; //no, we'd do this in a byrna cleanup function. 
		return false;
	}
            
        paymagiccost(itemid);
	last_cane_of_byrna_item_id = itemid; 
        
        for(int i=0; i<itemsbuf[itemid].misc3; i++)
            Lwpns.add(new weapon((fix)wx,(fix)wy,(fix)wz,wCByrna,i,itemsbuf[itemid].power*zc_hero_dmgmult(),dir,itemid,getUID()));
	if(!(Lwpns.idCount(wCByrna))) stop_sfx(itemsbuf[itemid].usesound); //If we can't create the beams, kill the sound. 
	
    }
    break;
    
    case itype_clock:
        ret = false;

        // 2.55/3.0: a clock with flag 1 is used from its button, with flag 2 not while time is stopped
        if(!q30_active() || !(itemsbuf[itemid].flags & ITEM_FLAG1) || ((itemsbuf[itemid].flags & ITEM_FLAG2) && watch))
            break;

        if(!checkmagiccost(itemid))
        {
            q30_item_error();
            return false;
        }

        paymagiccost(itemid);
        q30_start_cooldown(itemid);
        setClock(watch=true);

        for(int i=0; i<eMAXGUYS; i++)
            clock_zoras[i]=0;

        clockclk=itemsbuf[itemid].misc1;
        sfx(itemsbuf[itemid].usesound);
        break;

    case itype_killem:
        ret = false;

        // 2.55/3.0: so is a Kill All Enemies item with flag 1, if there is an enemy to kill
        if(!q30_active() || !(itemsbuf[itemid].flags & ITEM_FLAG1))
            break;

        if(!checkmagiccost(itemid) || !q30_can_kill_em_all())
        {
            q30_item_error();
            return false;
        }

        paymagiccost(itemid);
        q30_start_cooldown(itemid);
        kill_em_all();
        sfx(itemsbuf[itemid].usesound);
        break;

    default:
        if(q30_active() && q30_item_family(itemid) >= 256 && q30_item_family(itemid) <= 266)
        {
            if(!q30_fire_custom_weapon(itemid, wx, wy, wz))
                return false;

            break;
        }

        ret = false;

        // 2.55/3.0: a refill item (278) fills counters, a note (277) shows a string
        if(q30_active() && (q30_item_family(itemid) == 277 || q30_item_family(itemid) == 278))
        {
            if(!q30_use_note_refill(itemid))
                return false;

            break;
        }

        // 2.55/3.0: other items start their cooldowns as they are used (upstream's default)
        if(q30_active() && q30_used_cooldown(itemid))
            q30_start_cooldown(itemid);
    }
    
    if(itemsbuf[itemid].flags & ITEM_DOWNGRADE)
    {
        game->set_item(itemid,false);
        
        // Maybe Item Override has allowed the same item in both slots?
        if(Bwpn == itemid)
        {
            Bwpn = 0;
            q30_forced_bwpn = -1;
            verifyBWpn();
        }

        if(Awpn == itemid)
        {
            Awpn = 0;
            q30_forced_awpn = -1;
            verifyAWpn();
        }

        q30_unforce_extra_buttons(itemid);   // (upstream: a forced X or Y holding it is checked again)
        q30_verify_extra_buttons();
    }
    
    return ret;
}

// 2.55/3.0: a charged spin attack or quake hammer is let go (upstream's doattack). A scroll with flag 1
// is paid for now instead of as it was charged, and gives nothing if Link can't (a spin attack takes it
// twice, as there). Without a scroll Link can still pay for, it is a plain swing.
void LinkClass::q30_charged_attack(bool super, int scroll, int scroll2)
{
    const int id = super ? scroll2 : scroll;
    const bool late = id > -1 && (itemsbuf[id].flags & ITEM_FLAG1) != 0;

    if(late)
    {
        if(!checkmagiccost(id))
            return;

        paymagiccost(id);
    }

    q30_spin_scroll = id;

    if(attack == wSword)
    {
        spins = (id > -1 ? (int)itemsbuf[id].misc1 * 4 : 0) + (super ? -3 : 1);
        attackclk = 1;
    }
    else
    {
        spins = 1;      //signifies the quake hammer
        quakeclk = id > -1 ? (int)itemsbuf[id].misc1 : 0;
    }

    if(id < 0)
        return;

    sfx(itemsbuf[id].usesound,pan(int(x)));

    if(attack == wSword)
    {
        if(late)
            paymagiccost(id);

        return;
    }

    // general area stun
    for(int i=0; i<GuyCount(); i++)
    {
        if(!isflier(GuyID(i)))
            StunGuy(i,(itemsbuf[id].misc2)-distance(x,y,GuyX(i),GuyY(i)));
    }

    // the combos it triggers ask for the hammer's level
    const int hammer = (directWpn>-1 && itemsbuf[directWpn].family==itype_hammer) ? directWpn : current_item_id(itype_hammer);
    q30_trig_quake(int(x), int(y), itemsbuf[id].misc2, hammer > -1 ? itemsbuf[hammer].fam_type : 1, super);
}

bool LinkClass::doattack()
{
    // 2.55/3.0: the bug net's swing lasts 24 frames (upstream's NET_CLK_TOTAL)
    if(attack==Q30W_BUGNET)
    {
        if(++attackclk >= 24)
            return false;

        q30_bugnet_frame(attackclk);
        return true;
    }

    //int s = BSZ ? 0 : 11;
    int s = (zinit.linkanimationstyle==las_bszelda) ? 0 : 11;
    
    // Abort attack if attackclk has run out and:
    // * the attack is not Hammer, Sword with Spin Scroll, Candle, or Wand, OR
    // * you aren't holding down the A button, you're not charging, and/or you're still spinning
    
    if(attackclk>=(spins>0?8:14) && attack!=wHammer &&
            (((attack!=wSword || !current_item(itype_spinscroll) || inlikelike) && attack!=wWand && attack!=wFire && attack!=wCByrna) || !((attack==wSword && isWpnPressed(itype_sword) && spins==0) || charging>0)))
    {
        tapping=false;
        return false;
    }
    
    if(attackclk>29)
    {
        tapping=false;
        return false;
    }
    
    int candleid = (directWpn>-1 && itemsbuf[directWpn].family==itype_candle) ? directWpn : current_item_id(itype_candle);
    int byrnaid = (directWpn>-1 && itemsbuf[directWpn].family==itype_cbyrna) ? directWpn : current_item_id(itype_cbyrna);
    
    // An attack can be "walked out-of" after 8 frames, unless it's:
    // * a sword stab
    // * a hammer pound
    // * a wand thrust
    // * a candle thrust
    // * a cane thrust
    // In which case it should continue.
    if((attack==wCatching && attackclk>4)||(attack!=wWand && attack!=wSword && attack!=wHammer
                                            && (attack!=wFire || (candleid!=-1 && !(itemsbuf[candleid].wpn)))
                                            && (attack!=wCByrna || (byrnaid!=-1 && !(itemsbuf[byrnaid].wpn))) && attackclk>7))
    {
        if(DrunkUp()||DrunkDown()||DrunkLeft()||DrunkRight())
        {
            lstep = s;
            return false;
        }
    }
    
    if(charging==0)
    {
        lstep=0;
    }
    
    // Work out the sword charge-up delay
    int magiccharge = 192, normalcharge = 64;
    int itemid = current_item_id(itype_chargering);
    
    if(itemid>=0)
    {
        // (2.55/3.0: only times that make sense)
        if(!q30_active() || itemsbuf[itemid].misc1 > 0)
            normalcharge = itemsbuf[itemid].misc1;

        if(!q30_active() || itemsbuf[itemid].misc2 > normalcharge)
            magiccharge = itemsbuf[itemid].misc2;
    }
    
    itemid = current_item_id(attack==wHammer ? itype_quakescroll : itype_spinscroll);

    // 2.55/3.0: the scrolls Link can use as this frame starts, before he pays for any (upstream)
    const int q30_scroll = q30_active() ? itemid : -1;
    const int q30_scroll2 = q30_active() ? current_item_id(attack==wHammer ? itype_quakescroll2 : itype_spinscroll2) : -1;
    
    bool doCharge=true;
    if(z!=0 && !q30_active())   // (2.55/3.0: he goes on charging in the air)
        doCharge=false;
    if(attack==wSword)
    {
        if(!(attackclk==SWORDCHARGEFRAME && isWpnPressed(itype_sword)))
            doCharge=false;
        else if(charging<=normalcharge)
        {
            if(itemid<0 || !checkmagiccost(itemid))
                doCharge=false;
        }
    }
    else if(attack==wHammer)
    {
        if(q30_active() && attackclk==HAMMERCHARGEFRAME && charging>=normalcharge && q30_hz()>0 && !q30_version_rule(591))
            ;   // 2.55/3.0: let go in the air, the hammer waits for the ground (qr_QUAKE_HAMMER_IN_AIR off)
        else if(!(attackclk==HAMMERCHARGEFRAME && isWpnPressed(itype_hammer)))
            doCharge=false;
        else if(charging<=normalcharge)
        {
            if(itemid<0 || !checkmagiccost(itemid))
                doCharge=false;
        }
    }
    else
        doCharge=false;
    
    // Now work out the magic cost
    itemid = current_item_id(attack==wHammer ? itype_quakescroll : itype_spinscroll);
    
    // charging up weapon...
    //
    if(doCharge)
    {
        // Increase charging while holding down button.
        if(spins==0 && charging<magiccharge)
            charging++;
            
        // Once a charging threshold is reached, play the sound.
        // (2.55/3.0: the scroll's second use sound, and one with flag 1 is paid for on release)
        if(charging==normalcharge)
        {
            if(!q30_active() || (itemid > -1 && !(itemsbuf[itemid].flags & ITEM_FLAG1)))
                paymagiccost(itemid);

            if(!q30_active())
                sfx(WAV_ZN1CHARGE,pan(int(x)));
            else if(itemid > -1)
                sfx(q30_item_usesound2(itemid),pan(int(x)));
        }
        else if(charging==magiccharge)
        {
            itemid = q30_active() ? q30_scroll2 : current_item_id(attack==wHammer ? itype_quakescroll2 : itype_spinscroll2);
            
            if(itemid>-1 && checkmagiccost(itemid))
            {
                if(!q30_active() || !(itemsbuf[itemid].flags & ITEM_FLAG1))
                    paymagiccost(itemid);

                charging++; // charging>magiccharge signifies a successful supercharge.
                sfx(q30_active() ? q30_item_usesound2(itemid) : WAV_ZN1CHARGE2,pan(int(x)));
            }
        }
    }
    else if(attack==wCByrna && byrnaid!=-1)
    {
        if(!(itemsbuf[byrnaid].wpn))
        {
            attack = wNone;
            return startwpn(attackid); // Beam if the Byrna stab animation WASN'T used.
        }
        
        bool beamcount = false;
        
        for(int i=0; i<Lwpns.Count(); i++)
        {
            weapon *w = ((weapon*)Lwpns.spr(i));
            
            if(w->id==wCByrna)
            {
                beamcount = true;
                break;
            }
        }
        
        // If beams already deployed, remove them
        if(!attackclk && beamcount)
        {
            return startwpn(attackid); // Remove beams instantly
        }
        
        // Otherwise, continue
        ++attackclk;
    }
    else
    {
        ++attackclk;
        
        if(attackclk==SWORDCHARGEFRAME && charging>0 && !tapping)  //Signifies a tapped enemy
        {
            ++attackclk; // Won't continue charging
            charging=0;
        }
        
        // Faster if spinning.
        if(spins>0)
            ++attackclk;
            
        // Even faster if hurricane spinning.
        if(spins>5)
            attackclk+=2;
            
        // If at a charging threshold, do a charged attack.
        if(charging>=normalcharge && (attack!=wSword || attackclk>=SWORDCHARGEFRAME) && !tapping)
        {
            if(q30_active())
            {
                if(attack==wSword || (attack==wHammer && sideviewhammerpound()))
                    q30_charged_attack(charging>magiccharge && q30_scroll2>-1, q30_scroll, q30_scroll2);
            }
            else if(attack==wSword)
            {
                spins=(charging>magiccharge ? (itemsbuf[current_item_id(itype_spinscroll2)].misc1*4)-3
                       : (itemsbuf[current_item_id(itype_spinscroll)].misc1*4)+1);
                attackclk=1;
                sfx(itemsbuf[current_item_id(spins>5 ? itype_spinscroll2 : itype_spinscroll)].usesound,pan(int(x)));
            }
            /*
            else if(attack==wWand)
            {
                //Not reachable.. yet
                spins=1;
            }
            */
            else if(attack==wHammer && sideviewhammerpound())
            {
                spins=1; //signifies the quake hammer
                bool super = (charging>magiccharge && current_item(itype_quakescroll2));
                sfx(itemsbuf[current_item_id(super ? itype_quakescroll2 : itype_quakescroll)].usesound,pan(int(x)));
                quakeclk=(itemsbuf[current_item_id(super ? itype_quakescroll2 : itype_quakescroll)].misc1);

                // general area stun
                for(int i=0; i<GuyCount(); i++)
                {
                    if(!isflier(GuyID(i)))
                    {
                        StunGuy(i,(itemsbuf[current_item_id(super ? itype_quakescroll2 : itype_quakescroll)].misc2)-
                                distance(x,y,GuyX(i),GuyY(i)));
                    }
                }
            }
        }
        else if(tapping && attackclk<SWORDCHARGEFRAME && charging<magiccharge)
            charging++;
            
        if(!isWpnPressed(attack==wFire ? itype_candle : attack==wCByrna ? itype_cbyrna : attack==wWand ? itype_wand : attack==wHammer ? itype_hammer : itype_sword))
            charging=0;
            
        if(attackclk>=SWORDCHARGEFRAME)
            tapping = false;
    }
    
    if(attackclk==1 && attack==wFire && candleid!=-1 && !(itemsbuf[candleid].wpn))
    {
        return startwpn(attackid); // Flame if the Candle stab animation WASN'T used.
    }
    
    int crossid = current_item_id(itype_crossscroll);  //has Cross Beams scroll
    
    if(attackclk==13 || (attackclk==7 && spins>1 && crossid >=0 && checkmagiccost(crossid)))
    {
    
        int wpnid = (directWpn>-1 && itemsbuf[directWpn].family==itype_sword) ? directWpn : current_item_id(itype_sword);
        int64_t templife = wpnid>=0? itemsbuf[wpnid].misc1 : 0;
        
        if(wpnid>=0 && itemsbuf[wpnid].flags & ITEM_FLAG1)
        {
            templife=templife*game->get_maxlife();
            templife=templife/100;
        }
        else
        {
            templife*=zc_hp_per_heart();
        }
        
        bool normalbeam = (game->get_life()+(get_bit(quest_rules,qr_QUARTERHEART)?((zc_hp_per_heart()/4)-1):((zc_hp_per_heart()/2)-1))>=templife);
        int perilid = current_item_id(itype_perilscroll);
        bool perilbeam = (perilid>=0 && wpnid>=0 && game->get_life()<=itemsbuf[perilid].misc1*zc_hp_per_heart()
                          && checkmagiccost(perilid)
                          // Must actually be able to shoot sword beams
                          && ((itemsbuf[wpnid].flags & ITEM_FLAG1)
                              || itemsbuf[wpnid].misc1 <= game->get_maxlife()/zc_hp_per_heart()));
                              
        if(attack==wSword && !tapping && (perilbeam || normalbeam))
        {
            if(attackclk==7)
                paymagiccost(crossid); // Pay the Cross Beams magic cost.
                
            if(perilbeam && !normalbeam)
                paymagiccost(perilid); // Pay the Peril Beam magic cost.
                
            // TODO: Something that would be cheap but disgraceful to hack in at this point is
            // a way to make the peril/cross beam item's power stat influence the strength
            // of the peril/cross beam...
            startwpn(attackid);
        }
        else if(attack==wSword && !tapping)
            q30_paid_swing &= ~Q30_PAID_SWORD;  // (2.55/3.0: no beam came of this swing)
        
        if(attack==wWand)
            startwpn(attackid); // Flame if the Wand stab animation WAS used (it always is).
            
        if(attack==wFire && candleid!=-1 && itemsbuf[candleid].wpn) // Flame if the Candle stab animation WAS used.
            startwpn(attackid);
            
        if(attack==wCByrna && byrnaid!=-1 && itemsbuf[byrnaid].wpn) // Beam if the Byrna stab animation WAS used.
            startwpn(attackid);
    }
    
    if(attackclk==14)
        lstep = s;
        
    return true;
}

bool LinkClass::can_attack()
{
    if(q30_link_stunned() || q30_using_active_shield(-1))    // (2.55/3.0: not with a shield raised)
        return false;

if(action==hopping || (action==swimming && !q30_is_side_swim()) || action==freeze ||
            (action==attacking && (attack!=wSword || attack!=wWand || !get_bit(quest_rules,qr_QUICKSWORD)) && charging!=0) || spins>0)
    {
        return false;
    }
    
    int r = (isdungeon()) ? 16 : 0;
    int r2 = get_bit(quest_rules, qr_NOBORDER) ? 0 : 8;
    
    if(!get_bit(quest_rules, qr_ITEMSONEDGES)) switch(dir)
        {
        case up:
        case down:
            return !(y<(r2+r) || y>(160-r-r2));
            
        case left:
        case right:
            return !(x<(r2+r) || x>(240-r-r2));
        }
        
    return true;
}

bool isRaftFlag(int flag)
{
    return (flag==mfRAFT || flag==mfRAFT_BRANCH || flag==mfRAFT_BOUNCE);
}

void do_lens()
{
	if ( QHeader.zelda_version <= 0x210 ){
		do_210_lens();
		return;
	}
	
    int wpnPressed = getWpnPressed(itype_lens);
	int itemid = lensid >= 0 ? lensid : wpnPressed>0 ? wpnPressed : Link.getLastLensID()>0 ? Link.getLastLensID() : current_item_id(itype_lens);
	
	if(q30_active() && lensid < 0 && itemid >= 0 && q30_on_cooldown(itemid))  // (2.55/3.0, upstream)
	    itemid = -1;

	if(itemid<0)
	return;
	
	// (2.55/3.0: a lens immune to jinxes works through them)
	const bool q30_jinxed = q30_active() ? !q30_item_jinx_ok(itemid, false) : LinkItemClk() != 0;

	if(isWpnPressed(itype_lens) && !q30_jinxed && !lensclk && checkmagiccost(itemid))
	{
		if(lensid<0)
		{
		    lensid=itemid;
		    if(itemsbuf[itemid].family == itype_lens)
			Link.setLastLensID(itemid);
		    if(get_bit(quest_rules,qr_MORESOUNDS)) sfx(itemsbuf[itemid].usesound);
		}
		
		paymagiccost(itemid, true);     // (2.55/3.0: its cost's timer is how often it's paid, below)
		
		if(itemid>=0 && itemsbuf[itemid].script != 0 && !did_scriptl && !q30_item_script_busy(itemid))
		{
		    q30_use_item_script(itemid);
		    did_scriptl=true;
		}
		
		const Q30ItemRec *q30_rec = q30_active() ? q30_item_rec(itemid) : NULL;
		lensclk = (q30_rec && q30_rec->magiccosttimer[0]) ? q30_rec->magiccosttimer[0] : 12;
	}
	else
	{
		did_scriptl=false;
		
		// (2.55/3.0: what was paid for is used up first: it goes off as its clock runs out)
		if(lensid>-1 && (q30_active() ? !lensclk : !(isWpnPressed(itype_lens) && !LinkItemClk() && checkmagiccost(itemid))))
		{
		    q30_start_cooldown(lensid);    // (2.55/3.0: as it goes off, upstream)
		    lensid=-1;
		    lensclk = 0;
		    
		    if(get_bit(quest_rules,qr_MORESOUNDS)) sfx(WAV_ZN1LENSOFF);
		}
	}
}

void do_210_lens()
{
    int itemid = lensid >= 0 ? lensid : directWpn>-1 ? directWpn : current_item_id(itype_lens);
    
    if(itemid<0)
        return;
        
    if(isWpnPressed(itype_lens) && !LinkItemClk() && !lensclk && checkmagiccost(itemid))
    {
        if(lensid<0)
        {
            lensid=itemid;
            
            if(get_bit(quest_rules,qr_MORESOUNDS)) sfx(itemsbuf[itemid].usesound);
        }
        
        paymagiccost(itemid);
        
        if(itemid>=0 && itemsbuf[itemid].script != 0 && !did_scriptl && !q30_item_script_busy(itemid))
        {
            q30_use_item_script(itemid);
            did_scriptl=true;
        }
        
        lensclk = 12;
    }
    else
    {
        did_scriptl=false;
        
        if(lensid>-1 && !(isWpnPressed(itype_lens) && !LinkItemClk() && checkmagiccost(itemid)))
        {
            lensid=-1;
            lensclk = 0;
            
            if(get_bit(quest_rules,qr_MORESOUNDS)) sfx(WAV_ZN1LENSOFF);
        }
    }
}

// Where the sprite with this uid is in the list now: at `index` still, elsewhere, or gone (-1).
int q30_sprite_index(sprite_list &list, int index, long uid)
{
    if(index >= 0 && index < list.Count() && list.spr(index)->getUID() == uid)
        return index;

    for(int i = 0; i < list.Count(); ++i)
        if(list.spr(i)->getUID() == uid)
            return i;

    return -1;
}

// 2.55+ quests: the HERO_HIT_1 and HERO_HIT_2 generic script events around a hit on Link, with
// the Game->EventData upstream gives them (hero.cpp try_ewpn_hit and friends). `dmg` is the damage
// before rings, and `ring` says whether rings reduce it. Returns -1 when no script listens (the
// caller then runs 2.53's damage code, unchanged), 0 when a script nullified the hit, or 1 when
// the damage the scripts left was applied (unless Nayru's Love); hdir and iframes come back as
// the scripts left them. `peril`: whether the Peril Ring helps (-1: as the ring). q30_hit_nokb
// comes back set if he isn't knocked back.
int LinkClass::q30_hit_events(int dmg, bool ring, int &hdir, int &iframes, int objtype, long objuid, int peril)
{
    q30_hit_nokb = q30_invincible(true);
    q30_hit_safe = q30_invincible(false);

    if(!q30_generic_listening(Z30EV_HERO_HIT_1) && !q30_generic_listening(Z30EV_HERO_HIT_2))
        return -1;

    const long nayru = q30_invincible(false) ? 10000 : 0;
    const bool peril_ring = peril < 0 ? ring : peril != 0;
    // damage, hit dir, nullify, invincible, iframes, object type, object, type 2 (none), object 2, invincible (knockback)
    long ev[10] = { dmg * 10000L, hdir * 10000L, 0, nayru, iframes * 10000L, objtype * 10000L, objuid, -10000L, 0, q30_hit_nokb ? 10000 : 0 };

    q30_throw_generic_event(Z30EV_HERO_HIT_1, ev, 10);

    if(ev[2])
        return 0;

    ev[0] = ((ring || peril_ring) ? ringpower(ev[0] / 10000, !peril_ring, !ring) : ev[0] / 10000) * 10000L;
    q30_throw_generic_event(Z30EV_HERO_HIT_2, ev, 10);

    if(ev[2])
        return 0;

    if(!ev[3])
        game->set_life(zc_max(game->get_life() - ev[0] / 10000, 0));

    static const bool trace = getenv("ZC_Q30_TRACE") != NULL;

    if(trace)
        al_trace("q30: Link hit by %d %ld for %d (%d before rings and scripts), life now %d\n", objtype, objuid, (int)(ev[0] / 10000), dmg, game->get_life());

    hdir = ev[1] / 10000;
    iframes = ev[4] / 10000;
    q30_hit_nokb = ev[9] != 0;
    q30_hit_safe = ev[3] != 0;
    return 1;
}

// Whether a hit doesn't hurt Link, or (knockback) doesn't knock him back either (upstream's
// active_invincibility_spell). Nayru's Love keeps him from harm, and in 2.55/3.0 its item's flag 5
// from being knocked back; so does a Cane of Byrna with flag 2, and flag 5, while its beams are out.
bool LinkClass::q30_invincible(bool knockback)
{
    if(NayrusLoveShieldClk > 0 && (!knockback || (q30_active() && nayruitem > -1 && itemsbuf[nayruitem].family == itype_nayruslove
                                                  && (itemsbuf[nayruitem].flags & ITEM_FLAG5))))
        return true;

    if(!q30_active() || last_cane_of_byrna_item_id < 0)
        return false;

    const itemdata &cane = itemsbuf[last_cane_of_byrna_item_id];
    return cane.family == itype_cbyrna && (cane.flags & ITEM_FLAG2) && (!knockback || (cane.flags & ITEM_FLAG5));
}

// 2.55+ quests: upstream's rings (HeroClass::ringpower). A ring with item flag 2 multiplies by
// its power as a percentage instead of dividing by it (a "Dummy" ring of 100% leaves the damage
// as it is, where 2.53's sum divides by 100), and a negative power adds damage. Quest rule 211
// (qr_BROKEN_RING_POWER) keeps the older sums.
static int q30_ringpower(int dmg, bool no_peril, bool no_ring)
{
    if(dmg < 0)
        return dmg;     // healing isn't reduced

    const bool broken = q30_quest_rule(211);
    double divisor = 1, percentage = 1;
    bool usering = false;

    for(int r = 0; r < 2; ++r)     // the ring, then the peril ring
    {
        const int itemid = current_item_id(r ? itype_perilring : itype_ring);

        if(itemid < 0 || (r ? no_peril : no_ring))
            continue;

        if(r == 1 && !(game->get_life() <= itemsbuf[itemid].misc1*zc_hp_per_heart() && checkmagiccost(itemid)))
            continue;

        usering = true;
        paymagiccost(itemid);
        const int power = itemsbuf[itemid].power;

        if(q30_item_flag(itemid, ITEM_FLAG2))    // "Divisor is Percentage Multiplier"
        {
            double perc = power / 100.0;
            if(!broken && perc < 0)
                perc = -perc + 1;   // a negative percentage: that much more damage
            percentage *= perc;
        }
        else if(!broken && power < 0)
            divisor /= -power;
        else
            divisor *= broken ? (double)power : power;
    }

    if(usering && (divisor == 0 || percentage == 0))
        return 0;

    if(broken)
    {
        float perc = (float)percentage;
        if(perc < 0)
            perc = -perc + 1;
        if(divisor < 0)
            return int(dmg * perc * (int(divisor) * -1));
        return int(dmg * perc / int(divisor));
    }

    return int(dmg * percentage / divisor);
}

// How much to reduce Link's damage, taking into account various rings.
// (no_peril, no_ring: 2.55/3.0's damage combos, which one of them may not help against)
int LinkClass::ringpower(int dmg, bool no_peril, bool no_ring)
{
    if(q30_active())
        return q30_ringpower(dmg, no_peril, no_ring);

    int result = 1;
    int itemid = current_item_id(itype_ring);
    bool usering = false;
    
    if(itemid>-1)  // current_item_id checks magic cost for rings
    {
        usering = true;
        paymagiccost(itemid);
        result *= itemsbuf[itemid].power;
    }
    
    /* Now for the Peril Ring */
    itemid = current_item_id(itype_perilring);
    
    if(itemid>-1 && game->get_life()<=itemsbuf[itemid].misc1*zc_hp_per_heart() && checkmagiccost(itemid))
    {
        usering = true;
        paymagiccost(itemid);
        result *= itemsbuf[itemid].power;
    }
    
    // Ring divisor of 0 = no damage. -L
    if(usering && result<=0)
        return 0;
        
    return dmg/zc_max(result, 1); // well, better safe...
}

// Should swinging the hammer make the 'pound' sound?
// Or is Link just hitting air?
bool LinkClass::sideviewhammerpound()
{
    int wx=0,wy=0;
    
    switch(dir)
    {
    case up:
        wx=-1;
        wy=-15;
        
        if(isSideview())  wy+=8;
        
        break;
        
    case down:
        wx=8;
        wy=28;
        
        if(isSideview())  wy-=8;
        
        break;
        
    case left:
        wx=-8;
        wy=14;
        
        if(isSideview()) wy+=8;
        
        break;
        
    case right:
        wx=21;
        wy=14;
        
        if(isSideview()) wy+=8;
        
        break;
    }
    
    if(!isSideview())
    {
        return (COMBOTYPE(x+wx,y+wy)!=cSHALLOWWATER && !iswater(MAPCOMBO(x+wx,y+wy)));
    }
    
    if(_walkflag(x+wx,y+wy,0)) return true;
    
    if(dir==left || dir==right)
    {
        wx+=16;
        
        if(_walkflag(x+wx,y+wy,0)) return true;
    }
    
    return false;
}
