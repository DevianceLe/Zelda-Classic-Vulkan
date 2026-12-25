//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  link_warp.cpp
//
//  Link leaves the screen: secrets and stairs underfoot, warps, mazes and scrolling.
//  (part of link.cpp until X.18)
//
//--------------------------------------------------------

#include "link_local.h"

bool did_secret;
bool q30_no_enemies_noreset();       // q30_scripts_data.h

void LinkClass::checkspecial(bool q30_other)
{
    if(!q30_other)
        checktouchblk();

    q30_region_tag_sprites();   // a 3.0 scrolling region: new sprites belong to this screen
    
    bool hasmainguy = hasMainGuy();                           // calculate it once

    if(!(loaded_enemies && !hasmainguy))
        did_secret=false;
    else
    {
        // after beating enemies
        q30_trig_enemies_killed();

        // 2.55/3.0's "Chain 'Enemies->' Triggers" (fENEMY_WAVES): what they set off may have brought new enemies
        if(q30_active() && (tmpscr->flags9 & 0x40))
            hasmainguy = hasMainGuy();
    }

    if(loaded_enemies && !hasmainguy)
    {
        // if room has traps, guys don't come back
        for(int i=0; i<eMAXGUYS; i++)
        {
            if(guysbuf[i].family==eeTRAP&&guysbuf[i].misc2)
                if(guys.idCount(i))
                    setmapflag(mTMPNORET);
        }
        
        // item (not one that waits for the secrets: 2.55/3.0's hasitem 8)
        if(hasitem&(4|2|1))
        {
            int Item=mapscr_item(tmpscr);   // (256 and up in a 2.55/3.0 quest)

            //if(getmapflag())
            //  Item=0;
            if((!getmapflag(mITEM) || q30_item_returns()) && (tmpscr->hasitem != 0))
            {
                if(hasitem==1)
                    sfx(WAV_CLEARED);
                    
                items.add(new item((fix)tmpscr->itemx,
                                   (tmpscr->flags7&fITEMFALLS && isSideview()) ? (fix)-170 : (fix)tmpscr->itemy+1,
                                   (tmpscr->flags7&fITEMFALLS && !isSideview()) ? (fix)170 : (fix)0,
                                   Item,ipONETIME+ipBIGRANGE+((itemsbuf[Item].family==itype_triforcepiece ||
                                           (tmpscr->flags3&fHOLDITEM)) ? ipHOLDUP : 0) | q30_item_secret_flag(),0));
            }

            hasitem &= ~(4|2|1);
        }
        
        // clear enemies and open secret
        if(!did_secret && (tmpscr->flags2&fCLEARSECRET))
        {
            hidden_entrance(0,true,q30_compat_rule(Q30_QR_ENEMIES_SECRET_ONLY_16_31),-2);
            
            if(tmpscr->flags4&fENEMYSCRTPERM && !isdungeon())
            {
                if(!(tmpscr->flags5&fTEMPSECRETS)) setmapflag(mSECRET);
            }
            
            sfx(tmpscr->secretsfx);
            did_secret=true;
        }

        // 2.55/3.0's "Enemies->Stay Dead" (fENEMIES_STAY_DEAD)
        if(q30_active() && (tmpscr->flags9 & 0x80) && !getmapflag(0x10000))
            setmapflag(0x10000);
    }

    if(q30_other)
        return;
    
    // doors
    for(int i=0; i<4; i++)
        if(tmpscr->door[i]==dSHUTTER)
        {
            if(opendoors==0 && loaded_enemies)
            {
                if(!(tmpscr->flags&fSHUTTERS) && !hasmainguy)
                    opendoors=12;
            }
            else if(opendoors<0)
                ++opendoors;
            else if((--opendoors)==0)
                openshutters();
                
            break;
        }
        
    // set boss flag when boss is gone
    if(loaded_enemies && tmpscr->enemyflags&efBOSS && !hasmainguy)
    {
        game->lvlitems[dlevel]|=liBOSS;
        stop_sfx(tmpscr->bosssfx);
    }
    
    if(getmapflag(mCHEST))              // if special stuff done before
    {
        remove_chests((currscr>=128)?1:0);
    }
    
    if(getmapflag(mLOCKEDCHEST))              // if special stuff done before
    {
        remove_lockedchests((currscr>=128)?1:0);
    }
    
    if(getmapflag(mBOSSCHEST))              // if special stuff done before
    {
        remove_bosschests((currscr>=128)?1:0);
    }

    // 2.55/3.0 (fSECRETITEM): the screen's item appears once its secrets have been triggered
    if((hasitem&8) && q30_secrets_triggered())
    {
        int Item=mapscr_item(tmpscr);   // (256 and up in a 2.55/3.0 quest)

        if((!getmapflag(mITEM) || q30_item_returns()) && (tmpscr->hasitem != 0))
        {
            if(getenv("ZC_EVENTLOG"))
                al_trace("q30 pickup: the screen's item %d appears with the secrets\n", Item);

            items.add(new item((fix)tmpscr->itemx,
                               (tmpscr->flags7&fITEMFALLS && isSideview()) ? (fix)-170 : (fix)tmpscr->itemy+1,
                               (tmpscr->flags7&fITEMFALLS && !isSideview()) ? (fix)170 : (fix)0,
                               Item,ipONETIME+ipBIGRANGE+((itemsbuf[Item].family==itype_triforcepiece ||
                                       (tmpscr->flags3&fHOLDITEM)) ? ipHOLDUP : 0) | q30_item_secret_flag(),0));
        }

        hasitem &= ~8;
    }
}

// Upstream runs the generic Step-> triggers inside checkspecial2, after its early returns: not while
// walking through walls, not off the 8-pixel grid with old-style warps, and not while Link stands on
// the warp he just came out of (2.55/3.0; q30_trig_link_frame asks).
bool LinkClass::q30_on_sv_ground(bool &platforms)
{
    platforms = int(fall) >= 0 && !q30_fallthrough_input();
    return isSideview() && !q30_on_svladder;
}

bool LinkClass::q30_step_blocked()
{
    if(get_bit(quest_rules,qr_OLDSTYLEWARP) && !diagonalMovement && ((int(y)&7) || (int(x)&7)))
        return true;

    if(toogam)
        return true;

    return int(y)>=warpy-8 && int(y)<=warpy+7 && warpy!=-1 && int(x)>=warpx-8 && int(x)<=warpx+7 && warpx!=-1;
}

void LinkClass::checkspecial2(int *ls)
{
    // 2.10 quests: the arrival spot only stays safe while Link stands exactly on it.
    // Any step off it, aligned or not, ends the protection (2.10 checked this before
    // its alignment test).
    const bool warp210 = quest_header_zelda_version <= 0x210 || q30_quest_rule(281);    // (qr_210_WARPRETURN)
    const bool on_warp210 = warp210 && warpy!=-1 && warpx!=-1
                            && (int(y)&0xF8)==warpy && x==warpx;
    if(warp210 && !on_warp210 && !toogam)
        warpy=255;

    if(q30_active())
    {
        // (upstream: not with qr_DISABLE_4WAY_GRIDLOCK either, nor while a fairy circle heals;
        // whole pixels as zfix's getInt, the nearest)
        if(get_bit(quest_rules,qr_OLDSTYLEWARP) && !(diagonalMovement || q30_no_gridlock()) && !fairyclk)
        {
            if(q30_ss_int(double(y))&7)
                return;

            if(q30_ss_int(double(x))&7)
                return;
        }
    }
    else if(get_bit(quest_rules,qr_OLDSTYLEWARP) && !diagonalMovement)
    {
        if(int(y)&7)
            return;

        if(int(x)&7)
            return;
    }

    if(toogam) return;
    
    bool didstrig = false;
    
    for(int i=bigHitbox?0:8; i<16; i+=bigHitbox?15:7)
    {
        for(int j=0; j<16; j+=15) for(int k=0; k<2; k++)
        {
            const int q30_scid = k>0 ? MAPFFCOMBO(x+j,y+i) : MAPCOMBO(x+j,y+i);
            int stype = combobuf[q30_scid].type;
            const int q30_ssfx = q30_warp_sfx(q30_scid);

            if(q30_only_gentrig(q30_scid) || (k==0 && q30_bridge_covered(x+j,y+i)))
                continue;
            
            if(stype==cSWARPA)
            {
                if(tmpscr->flags5&fDIRECTSWARP)
                {
                    didpit=true;
                    pitx=x;
                    pity=y;
                }
                
                sdir=dir;
                dowarp(0,0,q30_ssfx);
                return;
            }
            
            if(stype==cSWARPB)
            {
                if(tmpscr->flags5&fDIRECTSWARP)
                {
                    didpit=true;
                    pitx=x;
                    pity=y;
                }
                
                sdir=dir;
                dowarp(0,1,q30_ssfx);
                return;
            }
            
            if(stype==cSWARPC)
            {
                if(tmpscr->flags5&fDIRECTSWARP)
                {
                    didpit=true;
                    pitx=x;
                    pity=y;
                }
                
                sdir=dir;
                dowarp(0,2,q30_ssfx);
                return;
            }
            
            if(stype==cSWARPD)
            {
                if(tmpscr->flags5&fDIRECTSWARP)
                {
                    didpit=true;
                    pitx=x;
                    pity=y;
                }
                
                sdir=dir;
                dowarp(0,3,q30_ssfx);
                return;
            }
            
            if(stype==cSWARPR)
            {
                if(tmpscr->flags5&fDIRECTSWARP)
                {
                    didpit=true;
                    pitx=x;
                    pity=y;
                }
                
                sdir=dir;
                dowarp(0,zc_game_rand()%4,q30_ssfx);
                return;
            }
            
            if((stype==cSTRIGNOFLAG || stype==cSTRIGFLAG) && stepsecret!=MAPCOMBO(x+j,y+i))
            {
                // (2.55/3.0, upstream's canPermSecret: in dungeons too with qr_DUNGEON_DMAPS_PERM_SECRETS)
                if(stype==cSTRIGFLAG && (!isdungeon() || q30_quest_rule(Q30_QR_DUNGEON_DMAPS_PERM_SECRETS)))
                {
                    if(!didstrig)
                    {
                        stepsecret = ((int)(y+i)&0xF0)+((int)(x+j)>>4);
                        
                        if(!(tmpscr->flags5&fTEMPSECRETS))
                        {
                            setmapflag(mSECRET);
                        }

                        if(q30_ssfx > 0)
                            sfx(q30_ssfx,pan(int(x)));
                        
                        hidden_entrance(0,true,false);
                        didstrig = true;
                    }
                }
                else
                {
                    if(!didstrig)
                    {
                        stepsecret = ((int)(y+i)&0xF0)+((int)(x+j)>>4);
                        hidden_entrance(0,true,q30_compat_rule(Q30_QR_STEPTEMP_SECRET_ONLY_16_31));
                        didstrig = true;

                        if(q30_ssfx > 0)
                            sfx(q30_ssfx,pan(int(x)));
                    }
                }
            }
        }
    }
    
    if(!q30_just_landed(int(x), int(y)))
        g_raft_x = g_raft_y = -1;

    const bool low_dock = q30_quest_rule(331);  // (qr_BETTER_RAFT_2: a dock counts on a spot he just warped to too, unless he faces up)

    // check if he's standing on a warp he just came out of
    if(warp210)
    {
        if(on_warp210)
        {
            if(low_dock && dir!=up)
                q30_dock(int(x), int(y));

            return;
        }
    }
    else if(((int)y>=warpy-8&&(int)y<=warpy+7)&&warpy!=-1)
    {
        if(((int)x>=warpx-8&&(int)x<=warpx+7)&&warpx!=-1)
        {
            if(low_dock && dir!=up)
                q30_dock(int(x), int(y));

            return;
        }
    }
    
    warpy=255;
    int tx=x;
    int ty=y;
    
    int flag=0;
    int flag2=0;
    int flag3=0;
    int type=0;
    bool water=false;
    int q30_water_cid = 0;  // (2.55/3.0: the water combo, upstream's onWater)
    int index = 0;
    
    //bool gotpit=false;
    
    int x1,x2,y1,y2;
    x1 = tx;
    x2 = tx+15;
    y1 = ty;
    y2 = ty+15;
    
    // (2.55/3.0: upstream looks at the inset corners with no gridlock too)
    if(diagonalMovement || (q30_active() && q30_no_gridlock()))
    {
        x1 = tx+4;
        x2 = tx+11;
        y1 = ty+4;
        y2 = ty+11;
    }
    
    int types[4];
    types[0]=types[1]=types[2]=types[3]=-1;
    int q30_cids[4] = { 0, 0, 0, 0 }, q30_warpsfx = 0;      // 2.55/3.0: the combos there, and the warp's sound
    const bool q30_covered[4] = { q30_bridge_covered(x1,y1), q30_bridge_covered(x1,y2), q30_bridge_covered(x2,y1), q30_bridge_covered(x2,y2) };
    
    //
    // First, let's find flag1 (combo flag), flag2 (inherent flag) and flag3 (FFC flag)...
    //
    types[0] = q30_covered[0] ? 0 : MAPFLAG(x1,y1);
    types[1] = q30_covered[1] ? 0 : MAPFLAG(x1,y2);
    types[2] = q30_covered[2] ? 0 : MAPFLAG(x2,y1);
    types[3] = q30_covered[3] ? 0 : MAPFLAG(x2,y2);
    
    if(types[0]==types[1]&&types[2]==types[3]&&types[1]==types[2])
        flag = types[0];
        
    // 2.10 compatibility...
    else if(int(y)%16==8 && types[0]==types[2] && (types[0]==mfFAIRY || types[0]==mfMAGICFAIRY || types[0]==mfALLFAIRY))
        flag = types[0];
        
        
    types[0] = q30_covered[0] ? 0 : MAPCOMBOFLAG(x1,y1);
    types[1] = q30_covered[1] ? 0 : MAPCOMBOFLAG(x1,y2);
    types[2] = q30_covered[2] ? 0 : MAPCOMBOFLAG(x2,y1);
    types[3] = q30_covered[3] ? 0 : MAPCOMBOFLAG(x2,y2);
    
    if(types[0]==types[1]&&types[2]==types[3]&&types[1]==types[2])
        flag2 = types[0];
    else if(!q30_version_rule(418) && int(y)%16==8 && types[0]==types[2] && (types[0]==mfFAIRY || types[0]==mfMAGICFAIRY || types[0]==mfALLFAIRY))
        flag2 = types[0];     // (2.55/3.0: these flags half a tile off too)
        
    types[0] = MAPFFCOMBOFLAG(x1,y1);
    types[1] = MAPFFCOMBOFLAG(x1,y2);
    types[2] = MAPFFCOMBOFLAG(x2,y1);
    types[3] = MAPFFCOMBOFLAG(x2,y2);
    
    if(types[0]==types[1]&&types[2]==types[3]&&types[1]==types[2])
        flag3 = types[0];
    else if(!q30_version_rule(418) && int(y)%16==8 && types[0]==types[2] && (types[0]==mfFAIRY || types[0]==mfMAGICFAIRY || types[0]==mfALLFAIRY))
        flag3 = types[0];     // (2.55/3.0: these flags half a tile off too)
        
    //
    // Now, let's check for warp combos...
    //
    types[0] = COMBOTYPE(x1,y1);
    
    if(MAPFFCOMBO(x1,y1))
        types[0] = FFCOMBOTYPE(x1,y1);
        
    types[1] = COMBOTYPE(x1,y2);
    
    if(MAPFFCOMBO(x1,y2))
        types[1] = FFCOMBOTYPE(x1,y2);
        
    types[2] = COMBOTYPE(x2,y1);
    
    if(MAPFFCOMBO(x2,y1))
        types[2] = FFCOMBOTYPE(x2,y1);
        
    types[3] = COMBOTYPE(x2,y2);
    
    if(MAPFFCOMBO(x2,y2))
        types[3] = FFCOMBOTYPE(x2,y2);
        
    q30_special_corners(types,q30_cids,x1,x2,y1,y2);

    // (2.55/3.0: all of him walks on step effect combos)
    bool q30_stepfx = q30_active() && action==walking && (!msg_active || !get_bit(quest_rules,qr_MSGFREEZE));

    for(int i=0; i<4; i++)
        if(q30_cids[i]<0 || q30_combo_type(q30_cids[i])!=Q30C_STEPSFX)
            q30_stepfx = false;

    // Change B, C and D warps into A, for the comparison below...
    for(int i=0; i<4; i++)
    {
        if(types[i]==cCAVE)
        {
            index=0;
        }
        else if(types[i]==cCAVEB)
        {
            types[i]=cCAVE;
            index=1;
        }
        else if(types[i]==cCAVEC)
        {
            types[i]=cCAVE;
            index=2;
        }
        else if(types[i]==cCAVED)
        {
            types[i]=cCAVE;
            index=3;
        }
        
        if(types[i]==cPIT) index=0;
        else if(types[i]==cPITB)
        {
            types[i]=cPIT;
            index=1;
        }
        else if(types[i]==cPITC)
        {
            types[i]=cPIT;
            index=2;
        }
        else if(types[i]==cPITD)
        {
            types[i]=cPIT;
            index=3;
        }
        else if(types[i]==cPITR)
        {
            types[i]=cPIT;
            index=zc_game_rand()%4;
        }
        
        if(types[i]==cSTAIR)
        {
            index=0;
        }
        else if(types[i]==cSTAIRB)
        {
            types[i]=cSTAIR;
            index=1;
        }
        else if(types[i]==cSTAIRC)
        {
            types[i]=cSTAIR;
            index=2;
        }
        else if(types[i]==cSTAIRD)
        {
            types[i]=cSTAIR;
            index=3;
        }
        else if(types[i]==cSTAIRR)
        {
            types[i]=cSTAIR;
            index=zc_game_rand()%4;
        }
        
        if(types[i]==cCAVE2)
        {
            index=0;
        }
        else if(types[i]==cCAVE2B)
        {
            types[i]=cCAVE2;
            index=1;
        }
        else if(types[i]==cCAVE2C)
        {
            types[i]=cCAVE2;
            index=2;
        }
        else if(types[i]==cCAVE2D)
        {
            types[i]=cCAVE2;
            index=3;
        }
        
        if(types[i]==cSWIMWARP) index=0;
        else if(types[i]==cSWIMWARPB)
        {
            types[i]=cSWIMWARP;
            index=1;
        }
        else if(types[i]==cSWIMWARPC)
        {
            types[i]=cSWIMWARP;
            index=2;
        }
        else if(types[i]==cSWIMWARPD)
        {
            types[i]=cSWIMWARP;
            index=3;
        }
        
        if(types[i]==cDIVEWARP) index=0;
        else if(types[i]==cDIVEWARPB)
        {
            types[i]=cDIVEWARP;
            index=1;
        }
        else if(types[i]==cDIVEWARPC)
        {
            types[i]=cDIVEWARP;
            index=2;
        }
        else if(types[i]==cDIVEWARPD)
        {
            types[i]=cDIVEWARP;
            index=3;
        }
        
        if(types[i]==cSTEP) ;
        else if(types[i]==cSTEPSAME) types[i]=cSTEP;
        else if(types[i]==cSTEPALL) types[i]=cSTEP;

        // (2.55/3.0: the sound of the last of them)
        if(types[i]==cCAVE || types[i]==cCAVE2 || types[i]==cPIT || types[i]==cSTAIR || types[i]==cSWIMWARP || types[i]==cDIVEWARP
           || types[i]==cSTEP)
            q30_warpsfx = q30_warp_sfx(q30_cids[i]);
    }
    
    // Special case for step combos; otherwise, they act oddly in some cases
    if((types[0]==types[1]&&types[2]==types[3]&&types[1]==types[2])||(types[1]==cSTEP&&types[3]==cSTEP))
    {
        if(action!=freeze&&(!msg_active || !get_bit(quest_rules,qr_MSGFREEZE)))
            type = types[1];
    }
    
    //
    // Now, let's check for Save combos...
    //
    x1 = tx+4;
    x2 = tx+11;
    y1 = ty+4;
    y2 = ty+11;
    
    types[0] = COMBOTYPE(x1,y1);
    
    if(MAPFFCOMBO(x1,y1))
        types[0] = FFCOMBOTYPE(x1,y1);
        
    types[1] = COMBOTYPE(x1,y2);
    
    if(MAPFFCOMBO(x1,y2))
        types[1] = FFCOMBOTYPE(x1,y2);
        
    types[2] = COMBOTYPE(x2,y1);
    
    if(MAPFFCOMBO(x2,y1))
        types[2] = FFCOMBOTYPE(x2,y1);
        
    types[3] = COMBOTYPE(x2,y2);
    
    if(MAPFFCOMBO(x2,y2))
        types[3] = FFCOMBOTYPE(x2,y2);
        
    q30_special_corners(types,q30_cids,x1,x2,y1,y2);

    bool setsave=false;
    
    for(int i=0; i<4; i++)
    {
        if(types[i]==cSAVE) setsave=true;
        
        if(types[i]==cSAVE2) setsave=true;
    }
    
    if(types[0]==types[1]&&types[2]==types[3]&&types[1]==types[2])
        if(setsave)
        {
            type = types[0];
        }
        
        
    //
    // Now, let's check for Drowning combos...
    //
    if(get_bit(quest_rules,qr_DROWN) || q30_can_side_swim())
    {
        y1 = ty+9;
        y2 = ty+15;

        if(q30_active())    // (2.55/3.0, upstream's onWater: the bottom edge a pixel in, like the top)
            y2 = ty+14;
        types[0] = COMBOTYPE(x1,y1);
        
        if(MAPFFCOMBO(x1,y1))
            types[0] = FFCOMBOTYPE(x1,y1);
            
        types[1] = COMBOTYPE(x1,y2);
        
        if(MAPFFCOMBO(x1,y2))
            types[1] = FFCOMBOTYPE(x1,y2);
            
        types[2] = COMBOTYPE(x2,y1);
        
        if(MAPFFCOMBO(x2,y1))
            types[2] = FFCOMBOTYPE(x2,y1);
            
        types[3] = COMBOTYPE(x2,y2);
        
        if(MAPFFCOMBO(x2,y2))
            types[3] = FFCOMBOTYPE(x2,y2);
            
        if(combo_class_buf[types[0]].water && combo_class_buf[types[1]].water &&
                combo_class_buf[types[2]].water && combo_class_buf[types[3]].water)
            water = true;

        // 2.55/3.0: upstream's onWater, the middle point too; with qr_SMARTER_WATER the water on
        // layers, and solid water Link can't swim (or shallow, flag 4) is no water (q30_ss_water)
        if(q30_active())
        {
            const int mx = (x1+x2)/2, my = (y1+y2)/2;

            if(q30_quest_rule(217))
                q30_water_cid = (q30_ss_water(x1,y1) && q30_ss_water(x1,y2) && q30_ss_water(x2,y1) && q30_ss_water(x2,y2))
                                ? q30_ss_water(mx,my) : 0;
            else
            {
                q30_water_cid = MAPFFCOMBO(mx,my) ? MAPFFCOMBO(mx,my) : MAPCOMBO(mx,my);
                if(!water || !combo_class_buf[MAPFFCOMBO(mx,my) ? FFCOMBOTYPE(mx,my) : COMBOTYPE(mx,my)].water)
                    q30_water_cid = 0;
            }

            water = q30_water_cid > 0;
        }

        // 2.55/3.0 (upstream's checkspecial2): on the dive's last frame, a Link that would come up
        // under something solid he dives under (water there only while he is down) stays under
        if(water && diveclk == 31 && q30_quest_rule(217))
        {
            q30_ignore_dive_under = true;
            const bool open = q30_ss_water(x1,y1) && q30_ss_water(x1,y2) && q30_ss_water(x2,y1) && q30_ss_water(x2,y2)
                              && q30_ss_water((x1+x2)/2,(y1+y2)/2);
            q30_ignore_dive_under = false;

            if(!open)
                diveclk = 32;
        }
    }
    
    // Pits have a bigger 'hitbox' than stairs...
    x1 = tx+7;
    x2 = tx+8;
    y1 = ty+7+(bigHitbox?0:4);
    y2 = ty+8+(bigHitbox?0:4);
    
    types[0] = COMBOTYPE(x1,y1);
    
    if(MAPFFCOMBO(x1,y1))
        types[0] = FFCOMBOTYPE(x1,y1);
        
    types[1] = COMBOTYPE(x1,y2);
    
    if(MAPFFCOMBO(x1,y2))
        types[1] = FFCOMBOTYPE(x1,y2);
        
    types[2] = COMBOTYPE(x2,y1);
    
    if(MAPFFCOMBO(x2,y1))
        types[2] = FFCOMBOTYPE(x2,y1);
        
    types[3] = COMBOTYPE(x2,y2);
    
    if(MAPFFCOMBO(x2,y2))
        types[3] = FFCOMBOTYPE(x2,y2);
        
    q30_special_corners(types,q30_cids,x1,x2,y1,y2);

    for(int i=0; i<4; i++)
    {
        if(types[i]==cPIT) index=0;
        else if(types[i]==cPITB)
        {
            types[i]=cPIT;
            index=1;
        }
        else if(types[i]==cPITC)
        {
            types[i]=cPIT;
            index=2;
        }
        else if(types[i]==cPITD)
        {
            types[i]=cPIT;
            index=3;
        }

        if(types[i]==cPIT)
            q30_warpsfx = q30_warp_sfx(q30_cids[i]);
    }
    
    if(types[0]==cPIT||types[1]==cPIT||types[2]==cPIT||types[3]==cPIT)
        if(action!=freeze&& (!msg_active || !get_bit(quest_rules,qr_MSGFREEZE)))
            type=cPIT;
            
    //
    // Time to act on our results for type, flag, flag2 and flag3...
    //
    if(type==cSAVE&&currscr<128)
        *ls=1;
        
    if(type==cSAVE2&&currscr<128)
        *ls=2;
        
    if(refilling==REFILL_LIFE || flag==mfFAIRY||flag2==mfFAIRY||flag3==mfFAIRY)
    {
        fairycircle(REFILL_LIFE);
        
        if(fairyclk!=0) return;
    }
    
    if(refilling==REFILL_MAGIC || flag==mfMAGICFAIRY||flag2==mfMAGICFAIRY||flag3==mfMAGICFAIRY)
    {
        fairycircle(REFILL_MAGIC);
        
        if(fairyclk!=0) return;
    }
    
    if(refilling==REFILL_ALL || flag==mfALLFAIRY||flag2==mfALLFAIRY||flag3==mfALLFAIRY)
    {
        fairycircle(REFILL_ALL);
        
        if(fairyclk!=0) return;
    }
    
    // Just in case Link was moved off of the fairy flag
    if(refilling==REFILL_FAIRYDONE)
    {
        fairycircle(REFILL_NONE);
        
        if(fairyclk!=0) return;
    }
    
    if(flag==mfZELDA||flag2==mfZELDA||flag3==mfZELDA || combo_class_buf[type].win_game)
    {
	
	    attackclk = 0; //get rid of Link's sword if it was stuck out, charged. 
	 
        saved_Zelda();
        return;
    }
    
    if(q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS))
        return;
        
    if((type==cTRIGNOFLAG || type==cTRIGFLAG))
    {
        if((((ty+8)&0xF0)+((tx+8)>>4))!=stepsecret || get_bit(quest_rules,qr_TRIGGERSREPEAT))
        {
            stepsecret = (((ty+8)&0xF0)+((tx+8)>>4));

            if(q30_warp_sfx(MAPCOMBO(tx+8,ty+8)) > 0)
                sfx(q30_warp_sfx(MAPCOMBO(tx+8,ty+8)),pan(int(x)));
            
            if(type==cTRIGFLAG && (!isdungeon() || q30_quest_rule(Q30_QR_DUNGEON_DMAPS_PERM_SECRETS)))
            {
                if(!(tmpscr->flags5&fTEMPSECRETS)) setmapflag(mSECRET);
                
                hidden_entrance(0,true,false);
            }
            else
                hidden_entrance(0,true,q30_compat_rule(Q30_QR_STEPTEMP_SECRET_ONLY_16_31));
        }
    }
    else if(!didstrig)
    {
        stepsecret = -1;
    }
    
    // Drown if:
    // * Water (obviously walkable),
    // * Quest Rule allows it,
    // * Not on stepladder,
    // * Not jumping,
    // * Not hovering,
    // * Not rafting,
    // * Not swimming,
    // * Not swallowed,
    // * Not a dried lake.
    // (2.55/3.0, upstream: a swimming Link drowns too, in water his flippers aren't good for or
    // without them, e.g. one put to swimming by a warp into water)
    if(water && (get_bit(quest_rules,qr_DROWN) || q30_can_side_swim()) && q30_hz()==0  && fall>=0 && !ladderx && !hoverclk && action!=rafting
       && (q30_active() || !isSwimming()) && !inlikelike && !DRIEDLAKE)
    {
        // (2.55/3.0 sideview swimming: upstream's drown_check, by the water Link is in)
        if(q30_active() ? q30_ss_drowns(q30_water_cid) : !current_item(itype_flippers))
        {
            // (2.55/3.0: the water's own drowning sound, its attribute 12)
            const Q30Combo *q30_wc = action==drowning || ladderx || laddery ? NULL : q30_combo(q30_water_cid);
            Drown();

            if(q30_wc && q30_wc->attributes[12] >= 10000)
                sfx((int)(q30_wc->attributes[12]/10000),pan(int(x)));

            return;
        }

        if(!isSwimming())   // (2.55/3.0: one swimming already, in water he can swim, goes on)
        {
            q30_set_swim();

            if(!q30_is_side_swim())     // (a sideview swim keeps Link's attack)
                attackclk = charging = spins = 0;

            landswim=0;
            return;
        }
    }
    
    if(type==cSTEP)
    {
        if((((ty+8)&0xF0)+((tx+8)>>4))!=stepnext)
        {
            stepnext=((ty+8)&0xF0)+((tx+8)>>4);
            
            if(COMBOTYPE(tx+8,ty+8)==cSTEP && q30_step_on(MAPCOMBO(tx+8,ty+8),int(x)))
            {
                tmpscr->data[stepnext]++;
            }
            
            if(COMBOTYPE(tx+8,ty+8)==cSTEPSAME && q30_step_on(MAPCOMBO(tx+8,ty+8),int(x)))
            {
                int stepc = tmpscr->data[stepnext];
                
                for(int k=0; k<176; k++)
                {
                    if(tmpscr->data[k]==stepc)
                    {
                        tmpscr->data[k]++;
                    }
                }
            }
            
            if(COMBOTYPE(tx+8,ty+8)==cSTEPALL && q30_step_on(MAPCOMBO(tx+8,ty+8),int(x)))
            {
                for(int k=0; k<176; k++)
                {
                    if(
                        (combobuf[tmpscr->data[k]].type==cSTEP)||
                        (combobuf[tmpscr->data[k]].type==cSTEPSAME)||
                        (combobuf[tmpscr->data[k]].type==cSTEPALL)||
                        (combobuf[tmpscr->data[k]].type==cSTEPCOPY)
                    )
                    {
                        tmpscr->data[k]++;
                    }
                }
            }
        }
    }
    else if(q30_stepfx)
        q30_step_effect_here(((ty+8)&0xF0)+((tx+8)>>4));
    else stepnext = -1;
    
    detail_int[0]=tx;
    detail_int[1]=ty;
    
    if(!((type==cCAVE || type==cCAVE2) && q30_hz()==0) && type!=cSTAIR &&
            type!=cPIT && type!=cSWIMWARP && type!=cRESET &&
            !(type==cDIVEWARP && diveclk>30))
    {
        if(low_dock)
            q30_dock(tx,ty);

        switch(flag)
        {
        case mfDIVE_ITEM:
            if(diveclk>30 && (!getmapflag() || q30_below_returns()))
            {
                additem(x, y, tmpscr->catchall,
                        (ipONETIME2 + ipBIGRANGE + ipHOLDUP + ipNODRAW) | q30_item_secret_flag());
                sfx(tmpscr->secretsfx);
            }
            
            return;
            
        case mfRAFT:
        case mfRAFT_BRANCH:
        
            //        if(current_item(itype_raft) && action!=rafting && action!=swimhit && action!=gothit && type==cOLD_DOCK)
            if(!low_dock && current_item(itype_raft) && action!=rafting && action!=swimhit && action!=gothit && q30_hz()==0 && combo_class_buf[type].dock)
            {
                if(isRaftFlag(nextflag(tx,ty,dir,false))||isRaftFlag(nextflag(tx,ty,dir,true)))
                {
                    reset_swordcharge();
                    action=rafting;
                    q30_raft_clk=0;
                    q30_raft_sfx(int(x));
                }
                else if(q30_quest_rule(Q30_QR_BETTER_RAFT))
                    q30_board_raft(tx,ty);
            }
            
            return;
            
        default:
            break;
            //return;
        }
        
        switch(flag2)
        {
        case mfDIVE_ITEM:
            if(diveclk>30 && (!getmapflag() || q30_below_returns()))
            {
                additem(x, y, tmpscr->catchall,
                        (ipONETIME2 + ipBIGRANGE + ipHOLDUP + ipNODRAW) | q30_item_secret_flag());
                sfx(tmpscr->secretsfx);
            }
            
            return;
            
        case mfRAFT:
        case mfRAFT_BRANCH:
        
            //        if(current_item(itype_raft) && action!=rafting && action!=swimhit && action!=gothit && type==cOLD_DOCK)
            if(!low_dock && current_item(itype_raft) && action!=rafting && action!=swimhit && action!=gothit && q30_hz()==0 && combo_class_buf[type].dock)
            {
                if((isRaftFlag(nextflag(tx,ty,dir,false))||isRaftFlag(nextflag(tx,ty,dir,true))))
                {
                    reset_swordcharge();
                    action=rafting;
                    q30_raft_clk=0;
                    q30_raft_sfx(int(x));
                }
                else if(q30_quest_rule(Q30_QR_BETTER_RAFT))
                    q30_board_raft(tx,ty);
            }
            
            return;
            
        default:
            break;
            //return;
        }
        
        switch(flag3)
        {
        case mfDIVE_ITEM:
            if(diveclk>30 && (!getmapflag() || q30_below_returns()))
            {
                additem(x, y, tmpscr->catchall,
                        (ipONETIME2 + ipBIGRANGE + ipHOLDUP + ipNODRAW) | q30_item_secret_flag());
                sfx(tmpscr->secretsfx);
            }
            
            return;
            
        case mfRAFT:
        case mfRAFT_BRANCH:
        
            //      if(current_item(itype_raft) && action!=rafting && action!=swimhit && action!=gothit && type==cOLD_DOCK)
            if(!low_dock && current_item(itype_raft) && action!=rafting && action!=swimhit && action!=gothit && q30_hz()==0 && combo_class_buf[type].dock)
            {
                if((isRaftFlag(nextflag(tx,ty,dir,false))||isRaftFlag(nextflag(tx,ty,dir,true))))
                {
                    reset_swordcharge();
                    action=rafting;
                    q30_raft_clk=0;
                    q30_raft_sfx(int(x));
                }
                else if(q30_quest_rule(Q30_QR_BETTER_RAFT))
                    q30_board_raft(tx,ty);
            }
            
            return;
            
        default:
            return;
        }
    }
    
    int t=(currscr<128)?0:1;
    
    if((type==cCAVE || type==cCAVE2) && (tmpscr[t].tilewarptype[index]==wtNOWARP)) return;
    
    //don't do this for canceled warps -DD
    //I have no idea why we do this skip, but I'll dutifully propagate it to all cases below...
    /*if(tmpscr[t].tilewarptype[index] != wtNOWARP)
    {
    	draw_screen(tmpscr);
    	advanceframe(true);
    }*/
    
    bool skippedaframe=false;
    
    if(type==cCAVE || type==cCAVE2 || type==cSTAIR)
    {
        // Stop music only if:
        // * entering a Guy Cave
        // * warping to a DMap whose music is different.
        
        int tdm = tmpscr[t].tilewarpdmap[index];
        
        if(tmpscr[t].tilewarptype[index]<=wtPASS)
        {
            if((DMaps[currdmap].flags&dmfCAVES) && tmpscr[t].tilewarptype[index] == wtCAVE)
                music_stop();
        }
        else
        {
            if(zcmusic!=NULL)
            {
                if(strcmp(zcmusic->filename, DMaps[tdm].tmusic) != 0 ||
                        zcmusic->track!=DMaps[tdm].tmusictrack)
                    music_stop();
            }
            else if(DMaps[tmpscr->tilewarpdmap[index]].midi != (currmidi-ZC_MIDI_COUNT+4) &&
                    TheMaps[(DMaps[tdm].map*MAPSCRS + (tmpscr[t].tilewarpscr[index] + DMaps[tdm].xoff))].screen_midi != (currmidi-ZC_MIDI_COUNT+4))
                music_stop();
        }
        
        stop_sfx(WAV_ER);
        bool opening = (tmpscr[t].tilewarptype[index]<=wtPASS && !(DMaps[currdmap].flags&dmfCAVES && tmpscr[t].tilewarptype[index]==wtCAVE)
                        ? false : COOLSCROLL);
                        
        q30_warp_script_check();    // 2.55/3.0 quests' scripts get this frame too (upstream)
        draw_screen(tmpscr);
        advanceframe(true);
        
        skippedaframe=true;
        
        if(type==cCAVE2) walkup2(opening);
        else if(type==cCAVE) walkdown(opening);
    }
    
    if(type==cPIT)
    {
        didpit=true;
        pitx=x;
        pity=y;
    }
    
    if(DMaps[currdmap].flags&dmf3STAIR && (currscr==129 || !(DMaps[currdmap].flags&dmfGUYCAVES))
            && tmpscr[specialcave > 0 && DMaps[currdmap].flags&dmfGUYCAVES ? 1:0].room==rWARP && type==cSTAIR)
    {
        if(!skippedaframe)
        {
            q30_warp_script_check();    // 2.55/3.0 quests' scripts get this frame too (upstream)
            draw_screen(tmpscr);
            advanceframe(true);
        }
        
        // "take any road you want"
        int dw = x<112 ? 1 : (x>136 ? 3 : 2);
        int code = WARPCODE(currdmap,homescr,dw);
        
        if(code>-1)
        {
            currdmap = code>>8;
            dlevel  = DMaps[currdmap].level;
            currmap = DMaps[currdmap].map;
            homescr = (code&0xFF) + DMaps[currdmap].xoff;
            init_dmap();
            
            if(!isdungeon())
                setmapflag(mSECRET);
        }
        
        if(specialcave==STAIRCAVE) exitcave();
        
        return;
    }
    
    if(type==cRESET)
    {
        if(!skippedaframe)
        {
            q30_warp_script_check();    // 2.55/3.0 quests' scripts get this frame too (upstream)
            draw_screen(tmpscr);
            advanceframe(true);
        }
        
        if(!(tmpscr->noreset&mSECRET)) unsetmapflag(mSECRET);
        
        if(!(tmpscr->noreset&mITEM)) unsetmapflag(mITEM);
        
        if(!(tmpscr->noreset&mBELOW)) unsetmapflag(mBELOW);
        
        if(!(tmpscr->noreset&mNEVERRET)) unsetmapflag(mNEVERRET);
        
        if(!(tmpscr->noreset&mCHEST)) unsetmapflag(mCHEST);
        
        if(!(tmpscr->noreset&mLOCKEDCHEST)) unsetmapflag(mLOCKEDCHEST);
        
        if(!(tmpscr->noreset&mBOSSCHEST)) unsetmapflag(mBOSSCHEST);
        
        if(!(tmpscr->noreset&mLOCKBLOCK)) unsetmapflag(mLOCKBLOCK);
        
        if(!(tmpscr->noreset&mBOSSLOCKBLOCK)) unsetmapflag(mBOSSLOCKBLOCK);
        
        if(isdungeon())
        {
            if(!(tmpscr->noreset&mDOOR_LEFT)) unsetmapflag(mDOOR_LEFT);
            
            if(!(tmpscr->noreset&mDOOR_RIGHT)) unsetmapflag(mDOOR_RIGHT);
            
            if(!(tmpscr->noreset&mDOOR_DOWN)) unsetmapflag(mDOOR_DOWN);
            
            if(!(tmpscr->noreset&mDOOR_UP)) unsetmapflag(mDOOR_UP);
        }

        if(q30_active())    // (upstream's list has these too)
        {
            if(!(tmpscr->noreset&mTMPNORET)) unsetmapflag(mTMPNORET);

            if(!(tmpscr->noreset&mVISITED)) unsetmapflag(mVISITED);

            if(!(tmpscr->noreset&0x8000)) unsetmapflag(0x8000);     // mLIGHTBEAM

            if(!q30_no_enemies_noreset()) unsetmapflag(0x10000);    // mNO_ENEMIES_RETURN
        }
        
        didpit=true;
        pitx=x;
        pity=y;
        sdir=dir;
        dowarp(4,0,q30_warpsfx);
    }
    else
    {
        if(!skippedaframe && (tmpscr[t].tilewarptype[index]!=wtNOWARP))
        {
            q30_warp_script_check();    // 2.55/3.0 quests' scripts get this frame too (upstream)
            draw_screen(tmpscr);
            advanceframe(true);
        }
        
        sdir = dir;
        dowarp(0,index,q30_warpsfx);
    }
}

int selectWlevel(int d)
{
    if(TriforceCount()==0)
        return 0;
        
    word l = game->get_wlevel();
    
    do
    {
        if(d==0 && (game->lvlitems[l+1] & liTRIFORCE))
            break;
        else if(d<0)
            l = (l==0) ? 7 : l-1;
        else
            l = (l==7) ? 0 : l+1;
    }
    while(!(game->lvlitems[l+1] & liTRIFORCE));
    
    game->set_wlevel(l);
    return l;
}

// Would someone tell the Dodongos to shut their yaps?!
void kill_enemy_sfx()
{
    for(int i=0; i<guys.Count(); i++)
    {
        if(((enemy*)guys.spr(i))->bgsfx)
            stop_sfx(((enemy*)guys.spr(i))->bgsfx);
    }
    
    if(tmpscr->room==rGANON)
        stop_sfx(WAV_ROAR);
}

// 2.55/3.0 quests with upstream's newer respawn points (its HeroClass::set_respawn_point, run
// each frame): a fall or a drowning puts Link back on the last safe ground he stood on, not
// where he came on the screen. As upstream, the point is kept only where he stands or walks on
// the ground, clear of pits, water, the ladder, ice, conveyors, damage combos and "unsafe
// ground" flags. (Upstream's return to another screen's point isn't done: a screen's entry
// is always a point here.)
void LinkClass::q30_keep_respawn_point()
{
    if(!q30_new_respawn_points() || currscr >= 0x80 || (action != none && action != walking))
        return;

    const fix oldx = x, oldy = y;

    if(x < (fix)0) x = 0;
    if(x > (fix)240) x = 240;
    if(y < (fix)0) y = 0;
    if(y > (fix)160) y = 160;

    if(q30_quest_rule(585))     // qr_RESPAWN_POINTS_HALF_GRID
    {
        x = (fix)(((int)floor(double(x)) + 4) & ~7);
        y = (fix)(((int)floor(double(y)) + 4) & ~7);
    }

    bool safe = !(q30_hz() > 0 || hoverclk || (ladderx + laddery) || inlikelike || pull_link || is_on_conveyor || q30_aw_on);

    if(safe && isSideview() && !q30_sideview_solid(0, true, 0))    // in the air
        safe = false;

    if(safe && q30_drown_water(false))    // upstream's onWater(false): water on any layer as Link's drowning finds it (not under a bridge)
        safe = false;

    if(safe)
    {
        const int cs = tmpscr->csensitive, cy = int(y) + (bigHitbox ? 8 : 12);
        const int dx[2] = { int(x) + 8 - cs, int(x) + 8 + (cs - 1) };
        const int dy[2] = { cy - (bigHitbox ? cs : (cs + 1) / 2), cy + (bigHitbox ? cs - 1 : ((cs + 1) / 2) - 1) };

        for(int lyr = get_bit(quest_rules, qr_DMGCOMBOLAYERFIX) ? 1 : -1; lyr >= -1 && safe; --lyr)
            for(int i = 0; i < 4 && safe; ++i)
                switch(combobuf[lyr > -1 ? MAPCOMBO2(lyr, dx[i >> 1], dy[i & 1]) : MAPCOMBO(dx[i >> 1], dy[i & 1])].type)
                {
                case cDAMAGE1: case cDAMAGE2: case cDAMAGE3: case cDAMAGE4: case cDAMAGE5: case cDAMAGE6: case cDAMAGE7:
                    safe = false;
                }
    }

    if(safe && !q30_respawn_unsafe(int(x), int(y)))
    {
        entry_x = x;
        entry_y = y;
        q30_respawn_here();
    }

    x = oldx;
    y = oldy;
}

// The game's start (upstream's init_game: Hero.init, then the start position, then
// set_respawn_point): the respawn point stays where Hero.init put it (the screen's arrival
// square) unless Link starts on safe ground, so a fall into a pit he starts on brings him back
// there, not to where he started.
void LinkClass::q30_start_respawn_point()
{
    warpx = x;
    warpy = y;

    if(!q30_respawn_forced())
        q30_keep_respawn_point();
}

void LinkClass::setEntryPoints(int x2, int y2)
{
    // 2.55/3.0 with the newer respawn points: upstream's set_respawn_point sets the warp point,
    // then the respawn point only where every frame's check (q30_keep_respawn_point) finds it safe
    if(q30_new_respawn_points() && !q30_respawn_forced())
    {
        warpx = x2;
        warpy = y2;
        const fix ox = x, oy = y;
        x = x2;
        y = y2;
        q30_keep_respawn_point();
        x = ox;
        y = oy;
        return;
    }

    if(q30_respawn_forced() || q30_unsafe_ground(x2, y2))
        return;

entry_x=warpx=x2;
    entry_y=warpy=y2;
    q30_respawn_here();
}

const char *roomtype_string[rMAX] =
{
    "(None)","Special Item","Pay for Info","Secret Money","Gamble",
    "Door Repair","Red Potion or Heart Container","Feed the Goriya","Level 9 Entrance",
    "Potion Shop","Shop","More Bombs","Leave Money or Life","10 Rupees",
    "3-Stair Warp","Ganon","Zelda", "-<item pond>", "1/2 Magic Upgrade", "Learn Slash", "More Arrows","Take One Item"
};

extern int q30_warpex_flags, q30_warpex_sound;     // q30_scripts_cmds.h
void q30_warp_dmap_scripts(int flags);             // q30_scripts_engine.h
static bool q30_no_stepforward = false;

// A WarpEx that keeps the sprites (its flag 0x100): the rest of ALLOFF, and what its other flags clear (upstream's AlloffLimited)
static void q30_alloff_limited(int flags)
{
    clear_bitmap(msgdisplaybuf);
    set_clip_state(msgdisplaybuf, 1);

    if(q30_msg_engine())
        q30_msg_clear_display();

    clear_bitmap(pricesdisplaybuf);
    set_clip_state(pricesdisplaybuf, 1);

    if(items.idCount(iPile))
        loadlvlpal(DMaps[currdmap].color);

    if(flags & 0x200) items.clear();
    if(flags & 0x400) guys.clear();
    if(flags & 0x800) Lwpns.clear();
    if(flags & 0x1000) Ewpns.clear();
    if(flags & 0x2000)
    {
        chainlinks.clear();
        Link.reset_hookshot();
    }
    if(flags & 0x4000) decorations.clear();
    if(flags & 0x8000) particles.clear();
    clearScriptHelperData();
}

// (2.55/3.0: q30_sfx is the warp combo's own sound, played once the warp has stopped the others;
// q30_trig: a trigger set the combo off, whose sound upstream also plays for an entrance or exit)
bool LinkClass::dowarp(int type, int index, int q30_sfx, bool q30_trig)
{
    if(index<0)
        return false;

    q30_finish_autowalk();      // (3.0: a warp ends his walk)

    // 2.55/3.0: a script's WarpEx (upstream's warp_player), with its flags; -1: any other warp
    const int wflags = type==1 && index==0 ? q30_warpex_flags : -1;
    const bool script_warp = wflags >= 0, keep_music = script_warp && (wflags & 0x200);
    q30_warpex_flags = -1;

    if(script_warp && (wflags & 0x10000))
        q30_no_stepforward = true;
        
    word wdmap=0;
    byte wscr=0,wtype=0,t=0;
    bool overlay=false;
    t=(currscr<128)?0:1;
    int wrindex = 0;
    //int lastent_org = lastentrance;
    //int lastdmap_org = lastentrance_dmap;
    bool wasSideview = q30_sideview_gravity(&tmpscr[t]) && !ignoreSideview;     // (with its DMap's sideview, as upstream)
    
    // Drawing commands probably shouldn't carry over...
    if(!script_warp || !(wflags & 0x1))
        q30_clear_script_draws();
    else
        q30_run_offscreen_draws();
    
    
    switch(type)
    {
    case 0:                                                 // tile warp
        wtype = tmpscr[t].tilewarptype[index];
        wdmap = tmpscr[t].tilewarpdmap[index];
        wscr = tmpscr[t].tilewarpscr[index];
        overlay = get_bit(&tmpscr[t].tilewarpoverlayflags,index)?1:0;
        wrindex=(tmpscr->warpreturnc>>(index*2))&3;
        break;
        
    case 1:                                                 // side warp
        wtype = tmpscr[t].sidewarptype[index];
        wdmap = tmpscr[t].sidewarpdmap[index];
        wscr = tmpscr[t].sidewarpscr[index];
        overlay = get_bit(&tmpscr[t].sidewarpoverlayflags,index)?1:0;
        wrindex=(tmpscr->warpreturnc>>(8+(index*2)))&3;
        break;
        
    case 2:                                                 // whistle warp
    {
        wtype = wtWHISTLE;
        int wind = whistleitem>-1 ? itemsbuf[whistleitem].misc2 : 8;
        
        // 2.55/3.0, as upstream (aa30a0f29): the whistle's warp ring is an item attribute, which
        // a quest or script can set to anything.
        if(q30_active() && unsigned(wind) >= 9)
            wind = 8;
            
        int level=0;
        
        if(blowcnt==0)
            level = selectWlevel(0);
        else
        {
            for(int i=0; i<abs(blowcnt); i++)
                level = selectWlevel(blowcnt);
        }
        
        if(level > QMisc.warp[wind].size && QMisc.warp[wind].size>0)
        {
            level %= QMisc.warp[wind].size;
            game->set_wlevel(level);
        }
        
        wdmap = QMisc.warp[wind].dmap[level];
        wscr = QMisc.warp[wind].scr[level];
    }
    break;
    
    case 3:
        wtype = wtIWARP;
        wdmap = cheat_goto_dmap;
        wscr = cheat_goto_screen;
        break;
        
    case 4:
        wtype = wtIWARP;
        wdmap = currdmap;
        wscr = homescr-DMaps[currdmap].xoff;
        break;
    }

    // A small DMap's negative map offset can put a warp's screen before its map. On any map
    // but the first that reads the previous map's screen, as every version did; on the first
    // it would read outside the maps, so the warp is cancelled (upstream 001bfee cancels all
    // of them). Caves never use the screen.
    if(wtype != wtCAVE && wdmap < MAXDMAPS && DMaps[wdmap].map * MAPSCRS + wscr + DMaps[wdmap].xoff < 0)
    {
        al_trace("Warp to screen 0x%02X of DMap %d is outside its map (DMap offset %d). Cancelling the warp.\n",
                 (int)wscr, (int)wdmap, (int)DMaps[wdmap].xoff);
        didpit=false;
        update_subscreens();
        return false;
    }

    // A 3.0 quest's warp to a screen off either edge of its map is cancelled, on any map (upstream
    // 001bfee44); a 2.55 quest's only when it would read past the last map. Cancel Warps never
    // use the screen (unless they are 1.92-style insta-warps).
    if(q30_active() && wtype != wtCAVE && (wtype != wtNOWARP || q30_192b163_warps()) && wdmap < MAXDMAPS)
    {
        const int dest_screen = wscr + DMaps[wdmap].xoff;

        if((q255_header_version[0] >= 3 && (unsigned)dest_screen >= MAPSCRS)
           || DMaps[wdmap].map * MAPSCRS + dest_screen >= (int)TheMaps.size())
        {
            // (an auto warp combo tries again every frame, so only a new destination is logged)
            static int last_logged_dest = -1;
            const int dest = wdmap * 0x100 + wscr;

            if(dest != last_logged_dest)
            {
                last_logged_dest = dest;
                al_trace("Warp to screen 0x%02X of DMap %d is outside its map (DMap offset %d). Cancelling the warp.\n",
                         (int)wscr, (int)wdmap, (int)DMaps[wdmap].xoff);
            }

            didpit=false;
            update_subscreens();
            return false;
        }
    }

    bool intradmap = (wdmap == currdmap);
    rehydratelake(type!=wtSCROLL);
    
    switch(wtype)
    {
    case wtCAVE:
    {
        // cave/item room
        ALLOFF();
        homescr=currscr;
        currscr=0x80;
        
        if(DMaps[currdmap].flags&dmfCAVES)                                         // cave
        {
            if(tmpscr->room==rWARP)
            {
                currscr=0x81;
                specialcave = STAIRCAVE;
            }
            else specialcave = GUYCAVE;
            
            // (qr_SCREEN80_OWN_MUSIC: the cave plays its own screen's music, which goes on if it plays already)
            if(!q30_quest_rule(240) || !q30_screen_music_is_playing(wdmap, currscr))
                music_stop();

            kill_sfx();
            
            //lighting(2,dir);
            lighting(false, true);
            loadlvlpal(10);
            bool b2 = COOLSCROLL&&
                      ((combobuf[MAPCOMBO(x,y-16)].type==cCAVE)||(combobuf[MAPCOMBO(x,y-16)].type==cCAVE2)||
                       (combobuf[MAPCOMBO(x,y-16)].type==cCAVEB)||(combobuf[MAPCOMBO(x,y-16)].type==cCAVE2B)||
                       (combobuf[MAPCOMBO(x,y-16)].type==cCAVEC)||(combobuf[MAPCOMBO(x,y-16)].type==cCAVE2C)||
                       (combobuf[MAPCOMBO(x,y-16)].type==cCAVED)||(combobuf[MAPCOMBO(x,y-16)].type==cCAVE2D));
            blackscr(30,b2?false:true);
            loadscr(0,wdmap,currscr,up,false);
            loadscr(1,wdmap,homescr,up,false);
            //preloaded freeform combos
            ffscript_engine(true);
            putscr(scrollbuf,0,0,tmpscr);
            putscrdoors(scrollbuf,0,0,tmpscr);
            dir=up;
            x=112;
            y=160;
            
            if(didpit)
            {
                didpit=false;
                x=pitx;
                y=pity;
            }
            
            reset_hookshot();
            stepforward(diagonalMovement?5:6, false);
        }
        else                                                  // item room
        {
            specialcave = ITEMCELLAR;
            map_bkgsfx(false);
            kill_enemy_sfx();
            draw_screen(tmpscr,false);
            
            //unless the room is already dark, fade to black
            if(!darkroom)
            {
                darkroom = true;
                fade(DMaps[currdmap].color,true,false);
            }
            
            blackscr(30,true);
            loadscr(0,wdmap,currscr,down,false);
            loadscr(1,wdmap,homescr,-1,false);
            dontdraw=true;
            draw_screen(tmpscr);
            fade(11,true,true);
            darkroom = false;
            dir=down;
            x=48;
            y=0;
            
            // is this didpit check necessary?
            if(didpit)
            {
                didpit=false;
                x=pitx;
                y=pity;
            }
            
            reset_hookshot();
            lighting(false, true);
            dontdraw=false;
            stepforward(diagonalMovement?16:18, false);
        }
        
        if(q30_quest_rule(240))
            playLevelMusic();

        break;
    }
    
    case wtPASS:                                            // passageway
    {
        map_bkgsfx(false);
        kill_enemy_sfx();
        ALLOFF();

        if(q30_sfx > 0)
            sfx(q30_sfx,pan(int(x)));

        homescr=currscr;
        currscr=0x81;
        specialcave = PASSAGEWAY;
        byte warpscr2 = wscr + DMaps[wdmap].xoff;
        draw_screen(tmpscr,false);
        
        if(!darkroom)
            fade(DMaps[currdmap].color,true,false);
            
        darkroom=true;
        blackscr(30,true);
        loadscr(0,wdmap,currscr,down,false);
        loadscr(1,wdmap,homescr,-1,false);
        //preloaded freeform combos
        ffscript_engine(true);
        dontdraw=true;
        draw_screen(tmpscr);
        lighting(false, true);
        dir=down;
        x=48;
        
        if((homescr&15) > (warpscr2&15))
        {
            x=192;
        }
        
        if((homescr&15) == (warpscr2&15))
        {
            if((currscr>>4) > (warpscr2>>4))
            {
                x=192;
            }
        }
        
        // is this didpit check necessary?
        if(didpit)
        {
            didpit=false;
            x=pitx;
            y=pity;
        }
        
        setEntryPoints(x,y=0);
        reset_hookshot();
        dontdraw=false;
        stepforward(diagonalMovement?16:18, false);
        newscr_clk=frame;
        activated_timed_warp=false;
        stepoutindex=index;
        stepoutscr = warpscr2;
        stepoutdmap = wdmap;
        stepoutwr=wrindex;

        if(q30_quest_rule(240))
            playLevelMusic();
    }
    break;
    
    case wtEXIT: // entrance/exit
    {
        ALLOFF();

        if(!script_warp || (wflags & 0x4))
            music_stop();

        if(!script_warp || !(wflags & 0x2))
            kill_sfx();

        if(script_warp && q30_warpex_sound > 0)
            sfx(q30_warpex_sound);
        else if(q30_trig && q30_sfx > 0)
            sfx(q30_sfx);

        blackscr(30,false);
        currdmap = wdmap;
        dlevel=DMaps[currdmap].level;
        currmap=DMaps[currdmap].map;
        init_dmap();
        update_subscreens(wdmap);
        loadfullpal();
        ringcolor(false);
        loadlvlpal(DMaps[currdmap].color);
        //lastentrance_dmap = currdmap;
        homescr = currscr = wscr + DMaps[currdmap].xoff;
        loadscr(0,currdmap,currscr,-1,overlay);
        
        if((tmpscr->flags&fDARK) && !q30_new_darkroom())   // (2.55/3.0: not with qr_NEW_DARKROOM)
        {
            if(get_bit(quest_rules,qr_FADE))
            {
                interpolatedfade();
            }
            else
            {
                loadfadepal((DMaps[currdmap].color)*pdLEVEL+poFADE3);
            }
            
            darkroom=naturaldark=true;
        }
        else
        {
            darkroom=naturaldark=false;
        }
        
        int wrx,wry;
        
        if(get_bit(quest_rules,qr_NOARRIVALPOINT))
        {
            wrx=tmpscr->warpreturnx[0];
            wry=tmpscr->warpreturny[0];
        }
        else
        {
            wrx=tmpscr->warparrivalx;
            wry=tmpscr->warparrivaly;
        }
        
        if(((wrx>0||wry>0)||(get_bit(quest_rules,qr_WARPSIGNOREARRIVALPOINT)))&&(!(tmpscr->flags6&fNOCONTINUEHERE)))
        {
            if(dlevel)
            {
                lastentrance = currscr;
            }
            else
            {
                lastentrance = DMaps[currdmap].cont + DMaps[currdmap].xoff;
            }
            
            lastentrance_dmap = wdmap;
        }
        
        if(dlevel)
        {
            if(get_bit(quest_rules,qr_NOARRIVALPOINT))
            {
                x=tmpscr->warpreturnx[wrindex];
                y=tmpscr->warpreturny[wrindex];
            }
            else
            {
                x=tmpscr->warparrivalx;
                y=tmpscr->warparrivaly;
            }
        }
        else
        {
            x=tmpscr->warpreturnx[wrindex];
            y=tmpscr->warpreturny[wrindex];
        }
        
        if(didpit)
        {
            didpit=false;
            x=pitx;
            y=pity;
        }
        
        dir=down;
        
        if(x==0)   dir=right;
        
        if(x==240) dir=left;
        
        if(y==0)   dir=down;
        
        if(y==160) dir=up;
        
        if(dlevel)
        {
            // reset enemy kill counts
            for(int i=0; i<128; i++)
            {
                game->guys[(currmap*MAPSCRSNORMAL)+i] = 0;
                game->maps[(currmap*MAPSCRSNORMAL)+i] &= ~mTMPNORET;
            }
        }
        
        markBmap(dir^1);
        //preloaded freeform combos
        ffscript_engine(true);
        reset_hookshot();
        
        if(isdungeon())
        {
            openscreen();
            if(get_bit(extra_rules, er_SHORTDGNWALK)==0)
                stepforward(diagonalMovement?11:12, false);
            else
                // Didn't walk as far pre-1.93, and some quests depend on that
                stepforward(8, false);
        }
        else
        {
            if(!COOLSCROLL)
                openscreen();
                
            int type1 = combobuf[MAPCOMBO(x,y-16)].type; // Old-style blue square placement
            int type2 = combobuf[MAPCOMBO(x,y)].type;
            int type3 = combobuf[MAPCOMBO(x,y+16)].type; // More old-style blue square placement
            
            if((type1==cCAVE)||(type1>=cCAVEB && type1<=cCAVED) || (type2==cCAVE)||(type2>=cCAVEB && type2<=cCAVED))
            {
                reset_pal_cycling();
                putscr(scrollbuf,0,0,tmpscr);
                putscrdoors(scrollbuf,0,0,tmpscr);
                walkup(COOLSCROLL);
            }
            else if((type3==cCAVE2)||(type3>=cCAVE2B && type3<=cCAVE2D) || (type2==cCAVE2)||(type2>=cCAVE2B && type2<=cCAVE2D))
            {
                reset_pal_cycling();
                putscr(scrollbuf,0,0,tmpscr);
                putscrdoors(scrollbuf,0,0,tmpscr);
                walkdown2(COOLSCROLL);
            }
            else if(COOLSCROLL)
            {
                openscreen();
            }
        }
        
        show_subscreen_life=true;
        show_subscreen_numbers=true;
        if(!keep_music) playLevelMusic();
        currcset=DMaps[currdmap].color;
        dointro();
        setEntryPoints(x,y);
        
        for(int i=0; i<6; i++)
            visited[i]=-1;
            
        break;
    }
    
    case wtSCROLL:                                          // scrolling warp
    {
        int c = DMaps[currdmap].color;
        currmap = DMaps[wdmap].map;
	update_subscreens(wdmap);
	
	dlevel = DMaps[wdmap].level;
	    //check if Link has the map for the new location before updating the subscreen. ? -Z
	    //This works only in one direction, if Link had a map, to not having one.
	    //If Link does not have a map, and warps somewhere where he does, then the map still briefly shows. 
	update_subscreens(wdmap);
	    
	if ( has_item(itype_map, dlevel) && !q30_active() )   // (2.55/3.0: upstream dropped this hack)
	{
		//Blank the map during an intra-dmap scrolling warp. 
		dlevel = -1; //a hack for the minimap. This works!! -Z
	}
	    
        // fix the scrolling direction, if it was a tile or instant warp
        if(type==0 || type>=3)
        {
            sdir = dir;
        }
        
        scrollscr(sdir, wscr+DMaps[wdmap].xoff, wdmap);
	dlevel = DMaps[wdmap].level; //Fix dlevel and draw the map (end hack). -Z
	
        reset_hookshot();
        
        if(!intradmap)
        {
            currdmap = wdmap;
            dlevel = DMaps[currdmap].level;
            homescr = currscr = wscr + DMaps[wdmap].xoff;
            init_dmap();
            
            int wrx,wry;
            
            if(get_bit(quest_rules,qr_NOARRIVALPOINT))
            {
                wrx=tmpscr->warpreturnx[0];
                wry=tmpscr->warpreturny[0];
            }
            else
            {
                wrx=tmpscr->warparrivalx;
                wry=tmpscr->warparrivaly;
            }
            
            if(((wrx>0||wry>0)||(get_bit(quest_rules,qr_WARPSIGNOREARRIVALPOINT)))&&(!get_bit(quest_rules,qr_NOSCROLLCONTINUE))&&(!(tmpscr->flags6&fNOCONTINUEHERE)))
            {
                if(dlevel)
                {
                    lastentrance = currscr;
                }
                else
                {
                    lastentrance = DMaps[currdmap].cont + DMaps[currdmap].xoff;
                }
                
                lastentrance_dmap = wdmap;
            }
        }
        
        if(DMaps[currdmap].color != c)
        {
            lighting(false, true);
        }
        
        if(!keep_music) playLevelMusic();
        currcset=DMaps[currdmap].color;
        dointro();
    }
    break;
    
    case wtWHISTLE:                                         // whistle warp
    {
        currmap = DMaps[wdmap].map;
        scrollscr(index, wscr+DMaps[wdmap].xoff, wdmap);
        reset_hookshot();
        currdmap=wdmap;
        dlevel=DMaps[currdmap].level;
        lighting(false, true);
        init_dmap();
        
        if(!keep_music) playLevelMusic();
        currcset=DMaps[currdmap].color;
        dointro();
        action=inwind;
        int wry;
        
        if(get_bit(quest_rules,qr_NOARRIVALPOINT))
            wry=tmpscr->warpreturny[0];
        else wry=tmpscr->warparrivaly;
        
        int wrx;
        
        if(get_bit(quest_rules,qr_NOARRIVALPOINT))
            wrx=tmpscr->warpreturnx[0];
        else wrx=tmpscr->warparrivalx;

        // (a 3.0 scrolling region: from the edge of the view around the arrival point, as upstream)
        int vl = 0, vt = 0, vr = 256, vb = 176;

        if(q30_region_on() && q30_viewport_mode() == 2)
            q30_region_view_bounds(&vl, &vt, &vr, &vb);
        else if(q30_region_on())
        {
            int rl, rt, rr, rb;
            q30_region_bounds(&rl, &rt, &rr, &rb);
            vl = wrx + 8 - 128;
            vt = wry + 8 - q30_view_h() / 2;

            if(q30_viewport_mode() == 0)
            {
                vl = vbound(vl, rl, rr - 256);
                vt = vbound(vt, rt, rb - q30_view_h());
            }

            vr = vl + 256;
            vb = vt + q30_view_h();
            q30_region_look_at(vl, vt);     // (the camera stays there while the wind brings him, as upstream)
        }

        Lwpns.add(new weapon((fix)(index==left?vr-16:index==right?vl:wrx),(fix)(index==down?vt:index==up?vb-16:wry),
                             (fix)0,wWind,1,0,index,whistleitem,getUID()));
        q30_active_wind = Lwpns.spr(Lwpns.Count()-1)->getUID();
        whirlwind=255;
        whistleitem=-1;
    }
    break;
    
    case wtIWARP:
    case wtIWARPBLK:
    case wtIWARPOPEN:
    case wtIWARPZAP:
    case wtIWARPWAVE:                                       // insta-warps
    {
	bool old_192 = false;
	if ( q30_192b163_warps() )
	{
		if ( wtype == wtIWARPWAVE )
		{
			wtype = wtIWARPWAVE;
			old_192 = true;
		}
		if ( old_192 )
		{
			al_trace("Encountered a warp in a 1.92b163 style quest, that was set as a Wave Warp.\n %s\n", "Trying to redirect it into a Cancel Effect");
			didpit=false;
			update_subscreens();
			return false;
		}
	}
        //for determining whether to exit cave
        int type1 = combobuf[MAPCOMBO(x,y-16)].type;
        int type2 = combobuf[MAPCOMBO(x,y)].type;
        int type3 = combobuf[MAPCOMBO(x,y+16)].type;
        
        bool cavewarp = ((type1==cCAVE)||(type1>=cCAVEB && type1<=cCAVED) || (type2==cCAVE)||(type2>=cCAVEB && type2<=cCAVED)
                         ||(type3==cCAVE2)||(type3>=cCAVE2B && type3<=cCAVE2D) || (type2==cCAVE2)||(type2>=cCAVE2B && type2<=cCAVE2D));
                         
        if(script_warp || !(tmpscr->flags3&fIWARPFULLSCREEN))
        {
            //ALLOFF kills the action, but we want to preserve Link's action if he's swimming or diving -DD
            bool wasswimming = (action == swimming);
            int olddiveclk = diveclk;     // (2.55/3.0 dives can be longer than a byte holds)

            if(script_warp && (wflags & 0x100))
                q30_alloff_limited(wflags);
            else
                ALLOFF();
            
            if(wasswimming)
            {
                q30_set_swim();
                diveclk = olddiveclk;
            }
            
            if(script_warp && (wflags & 0x4))
                music_stop();

            if(!script_warp || !(wflags & 0x2))
                kill_sfx();

            if(script_warp && q30_warpex_sound > 0)
                sfx(q30_warpex_sound);
        }

        if(q30_sfx > 0)
            sfx(q30_sfx,pan(int(x)));
        
        if(wtype==wtIWARPZAP)
        {
            zapout();
        }
        else if(wtype==wtIWARPWAVE)
        {
            //only draw Link if he's not in a cave -DD
            wavyout(!cavewarp);
        }
        else if(wtype!=wtIWARP)
        {
            bool b2 = COOLSCROLL&&cavewarp;
            blackscr(30,b2?false:true);
        }
        
        int c = DMaps[currdmap].color;
        currdmap = wdmap;
        dlevel = DMaps[currdmap].level;
        currmap = DMaps[currdmap].map;
        init_dmap();
        update_subscreens(wdmap);
        
        ringcolor(false);
        
        if(DMaps[currdmap].color != c)
            loadlvlpal(DMaps[currdmap].color);
            
        homescr = currscr = wscr + DMaps[currdmap].xoff;
        
        lightingInstant(); // Also sets naturaldark
        
        loadscr(0,currdmap,currscr,-1,overlay);
        
        x = tmpscr->warpreturnx[wrindex];
        y = tmpscr->warpreturny[wrindex];
        
        if(didpit)
        {
            didpit=false;
            x=pitx;
            y=pity;
        }
        
        type1 = combobuf[MAPCOMBO(x,y-16)].type;
        type2 = combobuf[MAPCOMBO(x,y)].type;
        type3 = combobuf[MAPCOMBO(x,y+16)].type;
        
        if(x==0)   dir=right;
        
        if(x==240) dir=left;
        
        if(y==0)   dir=down;
        
        if(y==160) dir=up;
        
        markBmap(dir^1);
        
        if(iswater(MAPCOMBO(x,y+8)) && _walkflag(x,y+8,0) && current_item(itype_flippers))
        {
            hopclk=0xFF;
            attackclk = charging = spins = 0;
            q30_set_swim();
        }
        else
            action = none;
            
        //preloaded freeform combos
        ffscript_engine(true);
        
        putscr(scrollbuf,0,0,tmpscr);
        putscrdoors(scrollbuf,0,0,tmpscr);
        
        if((type1==cCAVE)||(type1>=cCAVEB && type1<=cCAVED) || (type2==cCAVE)||(type2>=cCAVEB && type2<=cCAVED))
        {
            reset_pal_cycling();
            putscr(scrollbuf,0,0,tmpscr);
            putscrdoors(scrollbuf,0,0,tmpscr);
            walkup(COOLSCROLL);
        }
        else if((type3==cCAVE2)||(type3>=cCAVE2B && type3<=cCAVE2D) || (type2==cCAVE2)||(type2>=cCAVE2B && type2<=cCAVE2D))
        {
            reset_pal_cycling();
            putscr(scrollbuf,0,0,tmpscr);
            putscrdoors(scrollbuf,0,0,tmpscr);
            walkdown2(COOLSCROLL);
        }
        else if(wtype==wtIWARPZAP)
        {
            zapin();
        }
        else if(wtype==wtIWARPWAVE)
        {
            wavyin();
        }
        else if(wtype==wtIWARPOPEN)
        {
            openscreen();
        }
        
        show_subscreen_life=true;
        show_subscreen_numbers=true;
        if(!keep_music) playLevelMusic();
        currcset=DMaps[currdmap].color;
        dointro();
        setEntryPoints(x,y);
    }
    break;
    
    
    case wtNOWARP:
    {
	bool old_192 = false;
	if ( q30_192b163_warps() )
	{
		wtype = wtIWARPWAVE;
		old_192 = true;
	}
	if ( old_192 )
	{
		al_trace("Encountered a warp in a 1.92b163 style quest, that was set as a Cancel Warp.\n %s\n", "Trying to redirect it into a Wave Effect");
		//for determining whether to exit cave
		int type1 = combobuf[MAPCOMBO(x,y-16)].type;
		int type2 = combobuf[MAPCOMBO(x,y)].type;
		int type3 = combobuf[MAPCOMBO(x,y+16)].type;
		
		bool cavewarp = ((type1==cCAVE)||(type1>=cCAVEB && type1<=cCAVED) || (type2==cCAVE)||(type2>=cCAVEB && type2<=cCAVED)
				 ||(type3==cCAVE2)||(type3>=cCAVE2B && type3<=cCAVE2D) || (type2==cCAVE2)||(type2>=cCAVE2B && type2<=cCAVE2D));
				 
		if(!(tmpscr->flags3&fIWARPFULLSCREEN))
		{
		    //ALLOFF kills the action, but we want to preserve Link's action if he's swimming or diving -DD
		    bool wasswimming = (action == swimming);
		    byte olddiveclk = diveclk;
		    ALLOFF();
		    
		    if(wasswimming)
		    {
			q30_set_swim();
			diveclk = olddiveclk;
		    }
		    
		    kill_sfx();
		}

		if(q30_sfx > 0)
		    sfx(q30_sfx,pan(int(x)));
			
		if(wtype==wtIWARPZAP)
		{
		    zapout();
		}
		else if(wtype==wtIWARPWAVE)
		{
		    //only draw Link if he's not in a cave -DD
		    wavyout(!cavewarp);
		}
		else if(wtype!=wtIWARP)
		{
		    bool b2 = COOLSCROLL&&cavewarp;
		    blackscr(30,b2?false:true);
		}
		
		int c = DMaps[currdmap].color;
		currdmap = wdmap;
		dlevel = DMaps[currdmap].level;
		currmap = DMaps[currdmap].map;
		init_dmap();
		update_subscreens(wdmap);
		
		ringcolor(false);
		
		if(DMaps[currdmap].color != c)
		    loadlvlpal(DMaps[currdmap].color);
		    
		homescr = currscr = wscr + DMaps[currdmap].xoff;
		
		lightingInstant(); // Also sets naturaldark
		
		loadscr(0,currdmap,currscr,-1,overlay);
		
		x = tmpscr->warpreturnx[wrindex];
		y = tmpscr->warpreturny[wrindex];
		
		if(didpit)
		{
		    didpit=false;
		    x=pitx;
		    y=pity;
		}
			
		type1 = combobuf[MAPCOMBO(x,y-16)].type;
		type2 = combobuf[MAPCOMBO(x,y)].type;
		type3 = combobuf[MAPCOMBO(x,y+16)].type;
		
		if(x==0)   dir=right;
		
		if(x==240) dir=left;
		
		if(y==0)   dir=down;
		
		if(y==160) dir=up;
		
		markBmap(dir^1);
		
		if(iswater(MAPCOMBO(x,y+8)) && _walkflag(x,y+8,0) && current_item(itype_flippers))
		{
		    hopclk=0xFF;
		    attackclk = charging = spins = 0;
		    q30_set_swim();
		}
		else
		    action = none;
		    
		//preloaded freeform combos
		ffscript_engine(true);
		
		putscr(scrollbuf,0,0,tmpscr);
		putscrdoors(scrollbuf,0,0,tmpscr);
		
		if((type1==cCAVE)||(type1>=cCAVEB && type1<=cCAVED) || (type2==cCAVE)||(type2>=cCAVEB && type2<=cCAVED))
		{
		    reset_pal_cycling();
		    putscr(scrollbuf,0,0,tmpscr);
		    putscrdoors(scrollbuf,0,0,tmpscr);
		    walkup(COOLSCROLL);
		}
		else if((type3==cCAVE2)||(type3>=cCAVE2B && type3<=cCAVE2D) || (type2==cCAVE2)||(type2>=cCAVE2B && type2<=cCAVE2D))
		{
		    reset_pal_cycling();
		    putscr(scrollbuf,0,0,tmpscr);
		    putscrdoors(scrollbuf,0,0,tmpscr);
		    walkdown2(COOLSCROLL);
		}
		else if(wtype==wtIWARPZAP)
		{
		    zapin();
		}
		else if(wtype==wtIWARPWAVE)
		{
		    wavyin();
		}
		else if(wtype==wtIWARPOPEN)
		{
		    openscreen();
		}
			
		show_subscreen_life=true;
		show_subscreen_numbers=true;
		if(!keep_music) playLevelMusic();
		currcset=DMaps[currdmap].color;
		dointro();
		setEntryPoints(x,y);
		break;
	}
	else
	{
		didpit=false;
		update_subscreens();
		return false;
	}
	
    }
    default:
        didpit=false;
        update_subscreens();
        return false;
    }
    
    // Stop Link from drowning!
    if(action==drowning)
    {
        drownclk=0;
        action=none;
    }
    
    // But keep him swimming if he ought to be!
    // (2.55/3.0, upstream: the water under his feet, flippers or not; without them he drowns
    // once off the arrival square)
    const int q30_wy = int(y) + (bigHitbox ? 8 : 12);

    if(q30_active() ? (action!=rafting && action!=inwind && q30_ss_water(int(x), q30_wy) && (_walkflag(int(x),q30_wy,0) || get_bit(quest_rules,qr_DROWN)))
                    : (action!=rafting && iswater(MAPCOMBO(x,y+8)) && (_walkflag(x,y+8,0) || get_bit(quest_rules,qr_DROWN))
                       && (current_item(itype_flippers)) && (action!=inwind)))
    {
        hopclk=0xFF;
        q30_set_swim();
    }
    
    newscr_clk=frame;
    activated_timed_warp=false;
    eat_buttons();
    
    if(wtype!=wtIWARP)
        attackclk=0;
        
    didstuff=0;
    map_bkgsfx(true);
    loadside=dir^1;
    whistleclk=-1;
    
    if((z>0 || fakez>0) && isSideview())
    {
        y-=z;
        y-=q30_fz();
        z=0;
        fakez=0;
    }
    else if(!isSideview())
    {
        fall=0;
        fakefall=0;
    }
    
    // If warping between top-down and sideview screens,
    // fix enemies that are carried over by Full Screen Warp
    const bool tmpscr_is_sideview = isSideview();
    
    if(!wasSideview && tmpscr_is_sideview)
    {
        for(int i=0; i<guys.Count(); i++)
        {
            if(guys.spr(i)->z > 0 || guys.spr(i)->fakez > 0)
            {
                guys.spr(i)->y -= guys.spr(i)->z;
                guys.spr(i)->y -= guys.spr(i)->q30_fz();
                guys.spr(i)->z = 0;
                guys.spr(i)->fakez = 0;
            }
            
            if(((enemy*)guys.spr(i))->family!=eeTRAP && ((enemy*)guys.spr(i))->family!=eeSPINTILE)
                guys.spr(i)->yofs += 2;
        }
    }
    else if(wasSideview && !tmpscr_is_sideview)
    {
        for(int i=0; i<guys.Count(); i++)
        {
            if(((enemy*)guys.spr(i))->family!=eeTRAP && ((enemy*)guys.spr(i))->family!=eeSPINTILE)
                guys.spr(i)->yofs -= 2;
        }
    }
    
    // (a WarpEx moves the continue point and the last entrance only as its flags say, or as an entrance)
    if(script_warp)
    {
        if(wtype==wtEXIT || (wflags & 0x8)) lastentrance = currscr;
        if(wtype==wtEXIT || (wflags & 0x10)) lastentrance_dmap = currdmap;
        if(wtype==wtEXIT || (wflags & 0x20)) game->set_continue_scrn(currscr);
        if(wtype==wtEXIT || (wflags & 0x40)) game->set_continue_dmap(currdmap);
    }
    else if((DMaps[currdmap].type&dmfCONTINUE) || (currdmap==0 && q30_compat_rule(Q30_QR_DMAP_0_CONTINUE_BUG)))
    {
        if(dlevel)
        {
            int wrx,wry;
            
            if(get_bit(quest_rules,qr_NOARRIVALPOINT))
            {
                wrx=tmpscr->warpreturnx[0];
                wry=tmpscr->warpreturny[0];
            }
            else
            {
                wrx=tmpscr->warparrivalx;
                wry=tmpscr->warparrivaly;
            }
            
            if((wtype == wtEXIT)
                    || (((wtype == wtSCROLL) && !intradmap) && ((wrx>0 || wry>0)||(get_bit(quest_rules,qr_WARPSIGNOREARRIVALPOINT)))))
            {
                if(!(wtype==wtSCROLL)||!(get_bit(quest_rules,qr_NOSCROLLCONTINUE)))
                {
                    game->set_continue_scrn(homescr);
                    //Z_message("continue_scrn = %02X e/e\n",game->get_continue_scrn());
                }
                else if(currdmap != game->get_continue_dmap())
                {
                    game->set_continue_scrn(DMaps[currdmap].cont + DMaps[currdmap].xoff);
                }
            }
            else
            {
                if(currdmap != game->get_continue_dmap())
                {
                    game->set_continue_scrn(DMaps[currdmap].cont + DMaps[currdmap].xoff);
                    //Z_message("continue_scrn = %02X dlevel\n",game->get_continue_scrn());
                }
            }
        }
        else
        {
            game->set_continue_scrn(DMaps[currdmap].cont + DMaps[currdmap].xoff);
            //Z_message("continue_scrn = %02X\n !dlevel\n",game->get_continue_scrn());
        }
        
        game->set_continue_dmap(currdmap);
        lastentrance_dmap = currdmap;
        lastentrance = game->get_continue_scrn();
        //Z_message("continue_map = %d\n",game->get_continue_dmap());
    }
    
    if(tmpscr->flags4&fAUTOSAVE)
    {
        save_game(true,0);
    }
    
    if(tmpscr->flags6&fCONTINUEHERE)
    {
        lastentrance_dmap = currdmap;
        lastentrance = homescr;
    }
    
    update_subscreens();
    verifyBothWeapons();
    
    if(wtype==wtCAVE)
    {
        if(DMaps[currdmap].flags&dmfGUYCAVES)
            Z_eventlog("Entered %s containing %s.\n",DMaps[currdmap].flags&dmfCAVES ? "Cave" : "Item Cellar",
                       roomtype_string[tmpscr[1].room]);
        else
            Z_eventlog("Entered %s.",DMaps[currdmap].flags&dmfCAVES ? "Cave" : "Item Cellar");
    }
    else Z_eventlog("Warped to DMap %d: %s, screen %d, via %s.\n", currdmap, DMaps[currdmap].name,currscr,
                        wtype==wtPASS ? "Passageway" :
                        wtype==wtEXIT ? "Entrance/Exit" :
                        wtype==wtSCROLL ? "Scrolling Warp" :
                        wtype==wtWHISTLE ? "Whistle Warp" :
                        "Insta-Warp");
                        
    eventlog_mapflags();
    q30_try_sv_ladder();        // (2.55/3.0: onto a sideview ladder he came in at)
    q30_warp_dmap_scripts(wflags);
    q30_no_stepforward = false;
    
    // 2.55/3.0: upstream's dowarp ends with GAMEFLAG_RESET_GAME_LOOP unless qr_SCROLLWARP_NO_RESET_FRAME
    // (on before compat rules 44), as the scroll's end does: the game loop starts the next frame at once
    if(q30_active() && !q30_compat_rule(412))
        q30_reset_game_frame = true;
        
    return true;
}

void LinkClass::exitcave()
{
    stop_sfx(WAV_ER);
    currscr=homescr;
    loadscr(0,currdmap,currscr,255,false);                                   // bogus direction
    x = tmpscr->warpreturnx[0];
    y = tmpscr->warpreturny[0];
    
    if(didpit)
    {
        didpit=false;
        x=pitx;
        y=pity;
    }
    
    if(x+y == 0)
        x = y = 80;
        
    int type1 = combobuf[MAPCOMBO(x,y-16)].type;
    int type2 = combobuf[MAPCOMBO(x,y)].type;
    int type3 = combobuf[MAPCOMBO(x,y+16)].type;
    bool b = COOLSCROLL &&
             ((type1==cCAVE) || (type1>=cCAVEB && type1<=cCAVED) ||
              (type2==cCAVE) || (type2>=cCAVEB && type2<=cCAVED) ||
              (type3==cCAVE2) || (type3>=cCAVE2B && type3<=cCAVE2D) ||
              (type2==cCAVE2) || (type2>=cCAVE2B && type2<=cCAVE2D));
    ALLOFF();
    blackscr(30,b?false:true);
    ringcolor(false);
    loadlvlpal(DMaps[currdmap].color);
    lighting(false, true);
    music_stop();
    kill_sfx();
    putscr(scrollbuf,0,0,tmpscr);
    putscrdoors(scrollbuf,0,0,tmpscr);
    
    if((type1==cCAVE)||(type1>=cCAVEB && type1<=cCAVED) || (type2==cCAVE)||(type2>=cCAVEB && type2<=cCAVED))
    {
        walkup(COOLSCROLL);
    }
    else if((type3==cCAVE2)||(type3>=cCAVE2B && type3<=cCAVE2D) || (type2==cCAVE2)||(type2>=cCAVE2B && type2<=cCAVE2D))
    {
        walkdown2(COOLSCROLL);
    }
    
    show_subscreen_life=true;
    show_subscreen_numbers=true;
    playLevelMusic();
    currcset=DMaps[currdmap].color;
    dointro();
    newscr_clk=frame;
    activated_timed_warp=false;
    dir=down;
    setEntryPoints(x,y);
    eat_buttons();
    didstuff=0;
    map_bkgsfx(true);
    loadside=dir^1;
}


void LinkClass::stepforward(int steps, bool adjust)
{
    if(q30_active() && q30_hero_nostep)      // (Hero->NoStepForward)
        return;

    if(q30_no_stepforward)      // (a WarpEx with "no step forward")
    {
        q30_no_stepforward = false;
        return;
    }

    // 2.55/3.0: upstream's stepforward. Under qr_NEW_HERO_MOVEMENT or qr_NEW_HERO_MOVEMENT2
    // (upstream's NEW_MOVEMENT) each step counts 1.5 pixels, and under qr_NEW_HERO_MOVEMENT
    // Link walks exactly 1.5 a frame (moveOld2's forced rate); otherwise he takes 2.53's steps
    // (moveOld). Neither reads the combos' speed modifiers. He starts and ends on a whole pixel.
    if(q30_active())
    {
        const bool newmove = q30_new_hero_movement();
        const bool forced = q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT);
        int tx=x, ty=y;
        double s=0;
        z3step=2;
        int sh=shiftdir;
        shiftdir=-1;
        
        for(int i=steps; i>0; --i)
        {
            int tstep=0;
            
            if(newmove)
            {
                s+=1.5;
                continue;
            }
            else if(diagonalMovement)
            {
                tstep=z3step;
                z3step=(z3step%2)+1;
            }
            else
            {
                tstep=lsteps[((dir<left)?ty:tx)&7];
                
                if(dir==up) ty-=tstep;
                else if(dir==down) ty+=tstep;
                else if(dir==left) tx-=tstep;
                else if(dir==right) tx+=tstep;
            }
            
            s+=tstep;
        }
        
        z3step=2;
        x=int(x);
        y=int(y);
        
        while(s>=0)
        {
            bool nudge=false;   // a pixel onto the grid instead of a step
            
            if((dir<left?int(x)&7:int(y)&7)&&adjust)
            {
                const int tdir=dir<left?(int(x)&8?left:right):(int(y)&8?down:up);
                walkable=false;
                
                if(diagonalMovement && !newmove)
                    shiftdir=tdir;
                else
                {
                    nudge=true;
                    x+=(tdir==left)?-1:(tdir==right)?1:0;
                    y+=(tdir==up)?-1:(tdir==down)?1:0;
                }
            }
            else
            {
                s-=newmove?1.5:diagonalMovement?z3step:lsteps[int(dir<left?y:x)&7];
                
                if(diagonalMovement)
                    walkable=true;
            }
            
            if(!nudge && !forced)
                move(dir);
            else if(!nudge && !inlikelike)
            {
                // moveOld2's forced rate: 1.5 pixels the way Link faces
                if(action != swimming)
                {
                    linkstep();
                    
                    if(charging==0 && spins==0 && q30_hz()==0 && !(isSideview() && !ON_SIDEPLATFORM))
                        action = walking;
                        
                    if(++link_count > (16*link_animation_speed))
                        link_count=0;
                }
                else if(!(frame & 1))
                    linkstep();
                    
                if(charging==0 || attack!=wHammer)
                    sprite::move(fix(dir==left?-1.5:dir==right?1.5:0.0), fix(dir==up?-1.5:dir==down?1.5:0.0));

                // moveOld2 ends every step with hero_newstep (_diag) = the full step, so after
                // a step-in Link's first free step is a full one, not a new game's first 1.5
                q30_hero_newstep = q30_hero_newstep_diag = (q30_steprate + q30_step_boost) / 100.0;
            }
            
            if(diagonalMovement)
                shiftdir=-1;
                
            if(s<0)
            {
                // as 2.53's below: entering the screen, or leaving it. Upstream tests Link's
                // position in region pixels, so in a scrolling region "leaving" means the region's
                // edges (q30_region_origin_x/y: 0 outside one)
                const int rx = q30_region_origin_x(), ry = q30_region_origin_y();

                switch(dir)
                {
                case up: if(y+ry<8) y+=s; else y-=s; break;
                case down: if(y+ry>152) y-=s; else y+=s; break;
                case left: if(x+rx<8) x+=s; else x-=s; break;
                case right: if(x+rx>=232) x-=s; else x+=s; break;
                }
            }
            
            draw_screen(tmpscr);
            advanceframe(true);
            
            if(Quit)
                return;
        }
        
        x=int(x);
        y=int(y);
        setEntryPoints(x,y);
        draw_screen(tmpscr);
        eat_buttons();
        shiftdir=sh;
        return;
    }
    
    int tx=x;           //temp x
    int ty=y;           //temp y
    int tstep=0;        //temp single step distance
    int s=0;            //calculated step distance for all steps
    z3step=2;
    int sh=shiftdir;
    shiftdir=-1;
    
    for(int i=steps; i>0; --i)
    {
        if(diagonalMovement)
        {
            tstep=z3step;
            z3step=(z3step%2)+1;
        }
        else
        {
            tstep=lsteps[int((dir<left)?ty:tx)&7];
            
            switch(dir)
            {
            case up:
                ty-=tstep;
                break;
                
            case down:
                ty+=tstep;
                break;
                
            case left:
                tx-=tstep;
                break;
                
            case right:
                tx+=tstep;
                break;
            }
        }
        
        s+=tstep;
    }
    
    z3step=2;
    
    while(s>=0)
    {
        if(diagonalMovement)
        {
            if((dir<left?int(x)&7:int(y)&7)&&adjust==true)
            {
                walkable=false;
                shiftdir=dir<left?(int(x)&8?left:right):(int(y)&8?down:up);
            }
            else
            {
                s-=z3step;
                walkable=true;
            }
            
            move(dir);
            shiftdir=-1;
        }
        else
        {
            if(dir<left)
            {
                s-=lsteps[int(y)&7];
            }
            else
            {
                s-=lsteps[int(x)&7];
            }
            
            move(dir);
        }
        
        if(s<0)
        {
            // Not quite sure how this is actually supposed to work.
            // There have to be two cases for each direction or Link
            // either walks too far onto the screen or may get stuck
            // going through walk-through walls.
            switch(dir)
            {
            case up:
                if(y<8) // Leaving the screen
                    y+=s;
                else // Entering the screen
                    y-=s;
                    
                break;
                
            case down:
                if(y>152)
                    y-=s;
                else
                    y+=s;
                    
                break;
                
            case left:
                if(x<8)
                    x+=s;
                else
                    x-=s;
                    
                break;
                
            case right:
                if(x>=232)
                    x-=s;
                else
                    x+=s;
                    
                break;
            }
        }
        
        draw_screen(tmpscr);
        advanceframe(true);
        
        if(Quit)
            return;
    }
    
    setEntryPoints(x,y);
    draw_screen(tmpscr);
    eat_buttons();
    shiftdir=sh;
}

void LinkClass::walkdown(bool opening) //entering cave
{
    if(opening)
    {
        close_black_opening(x+8, y+8+playing_field_offset, false);
    }
    
    hclk=0;
    stop_item_sfx(itype_brang);
    sfx(WAV_STAIRS,pan(int(x)));
    clk=0;
    //  int cmby=(int(y)&0xF0)+16;
    // Fix Link's position to the grid
    y=int(y)&0xF0;
    action=climbcoverbottom;
    attack=wNone;
    attackid=-1;
    reset_swordcharge();
    climb_cover_x=int(x)&0xF0;
    climb_cover_y=(int(y)&0xF0)+16;
    
    guys.clear();
    chainlinks.clear();
    Lwpns.clear();
    Ewpns.clear();
    items.clear();
    
    for(int i=0; i<64; i++)
    {
        linkstep();
        
        if(zinit.linkanimationstyle==las_zelda3 || zinit.linkanimationstyle==las_zelda3slow)
            link_count=(link_count+1)%16;
            
        if((i&3)==3)
            ++y;
            
        draw_screen(tmpscr);
        advanceframe(true);
        
        if(Quit)
            break;
    }
    
    action=none;
}

void LinkClass::walkdown2(bool opening) //exiting cave 2
{
    int type = combobuf[MAPCOMBO(x,y)].type;
    
    if((type==cCAVE2)||(type>=cCAVE2B && type<=cCAVE2D))
        y-=16;
        
    dir=down;
    // Fix Link's position to the grid
    y=int(y)&0xF0;
    z=fall=0;
    fakez=fakefall=0;
    
    if(opening)
    {
        open_black_opening(x+8, y+8+playing_field_offset+16, false);
    }
    
    hclk=0;
    stop_item_sfx(itype_brang);
    sfx(WAV_STAIRS,pan(int(x)));
    clk=0;
    //  int cmby=int(y)&0xF0;
    action=climbcovertop;
    attack=wNone;
    attackid=-1;
    reset_swordcharge();
    climb_cover_x=int(x)&0xF0;
    climb_cover_y=int(y)&0xF0;
    
    guys.clear();
    chainlinks.clear();
    Lwpns.clear();
    Ewpns.clear();
    items.clear();
    
    for(int i=0; i<64; i++)
    {
        linkstep();
        
        if(zinit.linkanimationstyle==las_zelda3 || zinit.linkanimationstyle==las_zelda3slow)
            link_count=(link_count+1)%16;
            
        if((i&3)==3)
            ++y;
            
        draw_screen(tmpscr);
        advanceframe(true);
        
        if(Quit)
            break;
    }
    
    action=none;
}

void LinkClass::walkup(bool opening) //exiting cave
{
    int type = combobuf[MAPCOMBO(x,y)].type;
    
    if((type==cCAVE)||(type>=cCAVEB && type<=cCAVED))
        y+=16;
        
    // Fix Link's position to the grid
    y=int(y)&0xF0;
    z=fall=0;
    fakez=fakefall=0;
    
    if(opening)
    {
        open_black_opening(x+8, y+8+playing_field_offset-16, false);
    }
    
    hclk=0;
    stop_item_sfx(itype_brang);
    sfx(WAV_STAIRS,pan(int(x)));
    dir=down;
    clk=0;
    //  int cmby=int(y)&0xF0;
    action=climbcoverbottom;
    attack=wNone;
    attackid=-1;
    reset_swordcharge();
    climb_cover_x=int(x)&0xF0;
    climb_cover_y=int(y)&0xF0;
    
    guys.clear();
    chainlinks.clear();
    Lwpns.clear();
    Ewpns.clear();
    items.clear();
    
    for(int i=0; i<64; i++)
    {
        linkstep();
        
        if(zinit.linkanimationstyle==las_zelda3 || zinit.linkanimationstyle==las_zelda3slow)
            link_count=(link_count+1)%16;
            
        if((i&3)==0)
            --y;
            
        draw_screen(tmpscr);
        advanceframe(true);
        
        if(Quit)
            break;
    }
    
    map_bkgsfx(true);
    loadside=dir^1;
    action=none;
}

void LinkClass::walkup2(bool opening) //entering cave2
{
    if(opening)
    {
        close_black_opening(x+8, y+8+playing_field_offset, false);
    }
    
    hclk=0;
    stop_item_sfx(itype_brang);
    sfx(WAV_STAIRS,pan(int(x)));
    dir=up;
    clk=0;
    //  int cmby=int(y)&0xF0;
    action=climbcovertop;
    attack=wNone;
    attackid=-1;
    reset_swordcharge();
    climb_cover_x=int(x)&0xF0;
    climb_cover_y=(int(y)&0xF0)-16;
    
    guys.clear();
    chainlinks.clear();
    Lwpns.clear();
    Ewpns.clear();
    items.clear();
    
    for(int i=0; i<64; i++)
    {
        linkstep();
        
        if(zinit.linkanimationstyle==las_zelda3 || zinit.linkanimationstyle==las_zelda3slow)
            link_count=(link_count+1)%16;
            
        if((i&3)==0)
            --y;
            
        draw_screen(tmpscr);
        advanceframe(true);
        
        if(Quit)
            break;
    }
    
    map_bkgsfx(true);
    loadside=dir^1;
    action=none;
}

void LinkClass::stepout() // Step out of item cellars and passageways
{
    int sc = specialcave; // This gets erased by ALLOFF()
    ALLOFF();
    stop_sfx(WAV_ER);
    map_bkgsfx(false);
    kill_enemy_sfx();
    draw_screen(tmpscr,false);
    fade(sc>=GUYCAVE?10:11,true,false);
    blackscr(30,true);
    ringcolor(false);
    
    if(sc==PASSAGEWAY && abs(x-warpx)>16) // How did Link leave the passageway?
    {
        currdmap=stepoutdmap;
        currmap=DMaps[currdmap].map;
        dlevel=DMaps[currdmap].level;
        
        //we might have just left a passage, so be sure to update the CSet record -DD
        currcset=DMaps[currdmap].color;
        
        init_dmap();
        homescr=stepoutscr;
    }
    
    currscr=homescr;
    loadscr(0,currdmap,currscr,255,false);                                   // bogus direction
    draw_screen(tmpscr,false);
    
    if((tmpscr->flags&fDARK) == 0 || q30_new_darkroom())   // (2.55/3.0: lit with qr_NEW_DARKROOM)
    {
        darkroom = naturaldark = false;
        fade(DMaps[currdmap].color,true,true);
    }
    else
    {
        darkroom = naturaldark = true;
        
        if(get_bit(quest_rules,qr_FADE))
        {
            interpolatedfade();
        }
        else
        {
            loadfadepal((DMaps[currdmap].color)*pdLEVEL+poFADE3);
        }
    }
    
    x = tmpscr->warpreturnx[stepoutwr];
    y = tmpscr->warpreturny[stepoutwr];
    
    if(didpit)
    {
        didpit=false;
        x=pitx;
        y=pity;
    }
    
    if(x+y == 0)
        x = y = 80;
        
    dir=down;
    
    setEntryPoints(x,y);
    
    // Let's use the 'exit cave' animation if we entered this cellar via a cave combo.
    int type = combobuf[MAPCOMBO(tmpscr->warpreturnx[stepoutwr],tmpscr->warpreturny[stepoutwr])].type;
    
    if((type==cCAVE)||(type>=cCAVEB && type<=cCAVED))
    {
        walkup(false);
    }
    else if((type==cCAVE2)||(type>=cCAVE2B && type<=cCAVE2D))
    {
        walkdown2(false);
    }
    
    newscr_clk=frame;
    activated_timed_warp=false;
    didstuff=0;
    eat_buttons();
    markBmap(-1);
    map_bkgsfx(true);
    
    if(get_bit(quest_rules, qr_CAVEEXITNOSTOPMUSIC) == 0)
    {
        music_stop();
        playLevelMusic();
    }
    else if(q30_quest_rule(240))    // the cave had its own music
        playLevelMusic();
    
    loadside=dir^1;
}

bool LinkClass::nextcombo_wf(int d2)
{
    if(toogam || action!=swimming || hopclk==0)
        return false;
        
    // assumes Link is about to scroll screens
    
    int ns = nextscr(d2);
    
    if(ns==0xFFFF)
        return false;
        
    // want actual screen index, not game->maps[] index
    ns = (ns&127) + (ns>>7)*MAPSCRS;
    
    int cx = x;
    int cy = y;
    
    switch(d2)
    {
    case up:
        cy=160;
        break;
        
    case down:
        cy=0;
        break;
        
    case left:
        cx=240;
        break;
        
    case right:
        cx=0;
        break;
    }
    
    // check lower half of combo
    cy += 8;
    
    next_screen_xy(cx, cy, d2);

    // from MAPCOMBO()
    int cmb = (cy&0xF0)+(cx>>4);
    
    if(cmb>175 || (cmb<0 && q30_active()))
        return true;
        
    newcombo c = combobuf[TheMaps[ns].data[cmb]];
    bool dried = iswater_type(c.type) && DRIEDLAKE;
    bool swim = iswater_type(c.type) && (current_item(itype_flippers)) && !dried;
    int b=1;
    
    if(cx&8) b<<=2;
    
    if(cy&8) b<<=1;
    
    if((c.walk&b) && !dried && !swim)
        return true;
        
    // next block (i.e. cnt==2)
    if(!(cx&8))
    {
        b<<=2;
    }
    else
    {
        // there is no combo after the last one (2.55.18 / 3.0 ad25219)
        if(cmb == 175 && q30_active())
            return false;

        c = combobuf[TheMaps[ns].data[++cmb]];
        dried = iswater_type(c.type) && DRIEDLAKE;
        swim = iswater_type(c.type) && (current_item(itype_flippers)) && !dried;
        b=1;
        
        if(cy&8)
        {
            b<<=1;
        }
    }
    
    return (c.walk&b) ? !dried && !swim : false;
}

bool LinkClass::nextcombo_solid(int d2)
{
    if(toogam || currscr>=128)
        return false;
        
    // assumes Link is about to scroll screens
    
    int ns = nextscr(d2);
    
    if(ns==0xFFFF)
        return false;
        
    // want actual screen index, not game->maps[] index
    ns = (ns&127) + (ns>>7)*MAPSCRS;
    
    int cx = x;
    int cy = y;
    
    switch(d2)
    {
    case up:
        cy=160;
        break;
        
    case down:
        cy=0;
        break;
        
    case left:
        cx=240;
        break;
        
    case right:
        cx=0;
        break;
    }
    
    if(d2==up) cy += 8;
    
    if(d2==left||d2==right) cy+=bigHitbox?0:8;
    
    // qr_SMARTER_SMART_SCROLL: look at Link's whole width and at layers 1 and 2, so he
    // can't be scrolled onto something solid.
    if(q30_quest_rule(Q30_QR_SMARTER_SMART_SCROLL))
    {
        int initcx = cx, initcy = cy;
        int imax = (bigHitbox && !(d2==up || d2==down)) ? ((initcy&7) ? 2 : 1) : ((initcy&7) ? 1 : 0);
        int kmax = (initcx&7) ? 2 : 1;

        for(int i=0; i<=imax; cy+=(cy%2)?7:8, i++)
        {
            cx = initcx;

            for(int k=0; k<=kmax && cx<256; cx+=(cx%2)?7:8, k++)
            {
                int cmb = (cy&0xF0)+(cx>>4);

                if(cmb>175)
                    return true;

                newcombo const &c = combobuf[TheMaps[ns].data[cmb]];
                int b=1;

                if(cx&8) b<<=2;

                if(cy&8) b<<=1;

                int walk = c.walk&0xF;

                for(int m=0; m<2; m++)
                {
                    int lm = TheMaps[ns].layermap[m];

                    if(lm<=0)
                        continue;

                    mapscr const &ls = TheMaps[(lm-1)*MAPSCRS + TheMaps[ns].layerscreen[m]];

                    if(ls.data.empty())
                        continue;

                    int lc = ls.data[cmb];
                    const Q30Combo *qc = q30_combo(lc);

                    if(qc && qc->type==Q30C_BRIDGE)
                    {
                        int eff = (qc->walk&0xF0)>>4, solid = qc->walk&0xF;
                        walk = ((solid|walk)&~eff)|(solid&eff);
                    }
                    else
                        walk |= combobuf[lc].walk&0xF;
                }

                bool dried = iswater_type(c.type) && DRIEDLAKE;
                bool swim = iswater_type(c.type) && (current_item(itype_flippers) || action==rafting) && !dried;

                if((walk&b) && !dried && !swim)
                    return true;
            }
        }

        return false;
    }

    // from MAPCOMBO()
    
    for(int i=0; i<=((bigHitbox&&!(d2==up||d2==down))?((cy&7)?2:1):((cy&7)?1:0)); cy+=8,i++)
    {
        int cmb = (cy&0xF0)+(cx>>4);
        
        if(cmb>175)
        {
            return true;
        }
        
        newcombo c = combobuf[TheMaps[ns].data[cmb]];
        bool dried = iswater_type(c.type) && DRIEDLAKE;
        bool swim = iswater_type(c.type) && (current_item(itype_flippers) || action==rafting) && !dried;
        int b=1;
        
        if(cx&8) b<<=2;
        
        if(cy&8) b<<=1;
        
        if((c.walk&b) && !dried && !swim)
        {
            return true;
        }
        
#if 0
        
        // next block (i.e. cnt==2)
        if(!(cx&8))
        {
            b<<=2;
        }
        else
        {
            c = combobuf[TheMaps[ns].data[++cmb]];
            dried = iswater_type(c.type) && DRIEDLAKE;
            swim = iswater_type(c.type) && (current_item(itype_flippers));
            b=1;
            
            if(cy&8)
            {
                b<<=1;
            }
        }
        
        if((c.walk&b) && !dried && !swim)
        {
            return true;
        }
        
        cx+=8;
        
        if(cx&7)
        {
            if(!(cx&8))
            {
                b<<=2;
            }
            else
            {
                c = combobuf[TheMaps[ns].data[++cmb]];
                dried = iswater_type(c.type) && DRIEDLAKE;
                swim = iswater_type(c.type) && (current_item(itype_flippers) || action==rafting);
                b=1;
                
                if(cy&8)
                {
                    b<<=1;
                }
            }
            
            if((c.walk&b) && !dried && !swim)
                return true;
        }
        
#endif
    }
    
    return false;
}

// 2.55/3.0 quests (upstream's check_prescroll, 7f5820d59 and e778e4e4b): past the edge of the
// screen (or of its scrolling region) over water he would drown in or a pit he would fall into,
// Link drowns or falls at the edge instead of scrolling; he stays put at the edge. Quests before
// the fix keep the scroll (qr_BROKEN_SCROLL_INSTEAD_OF_DROWN_FALL: 3.0 quests before compat rule
// 81, 2.55 quests before 2.55.10, as upstream's readrules).
bool LinkClass::q30_check_prescroll()
{
    if(!q30_active() || action == inwind || toogam)
        return true;

    extern dword q255_compat_rule_version;
    const int *v = q255_header_version;
    const bool before_255_10 = v[0] < 2 || (v[0] == 2 && (v[1] < 55 || (v[1] == 55 && v[2] < 10)));

    if(q30_quest_rule(452) || (v[0] >= 3 ? q255_compat_rule_version < 81 : before_255_10))
        return true;

    int l, t, r, b;
    q30_region_bounds(&l, &t, &r, &b);

    if(x <= fix(r - 16) && x >= fix(l) && y <= fix(b - 16) && y >= fix(t))
        return true;

    const fix tx = x, ty = y, tz = z;

    if(x < fix(l)) x = fix(l);
    else if(x > fix(r - 16)) x = fix(r - 16);

    if(y < fix(t)) y = fix(t);
    else if(y > fix(b - 16)) y = fix(b - 16);

    // (the gate Link's drowning has: water can't drown him without these)
    const bool can_drown = get_bit(quest_rules, qr_DROWN) || q30_can_side_swim();

    if((can_drown && q30_drown_water(true)) || drownclk)
        return false;

    if(q30_pit_slide() || q30_pit_falling())
        return false;

    x = tx;
    y = ty;
    z = tz;
    return true;
}

// ---- 2.55/3.0: mazes with options (upstream's maze_state) ------------------------------------
// A maze screen that is loopy (flags10 0x02: his way out of it but by the exit is in again at the
// other side, with no scroll), can get him lost (0x01: once he has gone some other way, the exit
// only finds the way back), has a transition wipe, or is in a scrolling region. The maze goes on
// from when its screen loads, or he steps onto it in a region, until he is out; other mazes stay
// with scrollscr.
struct Q30Maze
{
    bool active, lost, can_get_lost, loopy;
    int wipe;               // 1 and up: openscreen's shape + 1
    int last_x, last_y;     // where he last tried an edge: the next try is 16 pixels off, or after he was inside
    int enter_dir;          // the side he came in from, inside a region; -1 none
};

static Q30Maze q30_maze = { false, false, false, false, 0, 0, 0, -1 };
static int q30_maze_solved = 0;     // the screen of this region whose path he has walked
int q30_maze_from = -1;      // the screen he was on before this one, inside a region

int q30_screen_maze_wipe(int index);        // q30_scripts_data.h

static bool q30_advanced_maze(const mapscr *scr)
{
    return q30_active() && ((scr->flags10 & 3) || q30_region_on() || q30_screen_maze_wipe(currmap*MAPSCRS+currscr));
}

static int q30_screen_towards(int scr, int dir)
{
    return dir==up ? scr-16 : dir==down ? scr+16 : dir==left ? scr-1 : dir==right ? scr+1 : scr;
}

// (ALLOFF ends a maze, as upstream's)
void q30_maze_stop()
{
    q30_maze.active = false;
}

bool q30_maze_active()
{
    return q30_maze.active;
}

// Whether a region shows the loopy maze again in place of its screen (sdx, sdy) screens from it:
// all around it but past the exit, and past the side he came in from, until he is lost
bool q30_maze_repeats(int sdx, int sdy)
{
    if(!q30_maze.active || !q30_maze.loopy)
        return false;

    if(q30_maze.lost)
        return true;

    const int h = sdx==1 ? right : sdx==-1 ? left : -1, v = sdy==1 ? down : sdy==-1 ? up : -1;
    const int exitdir = tmpscr->exitdir, from = q30_maze.enter_dir;
    return h!=exitdir && v!=exitdir && (from<0 || (h!=from && v!=from));
}

void LinkClass::q30_maze_begin()
{
    if(!q30_active() || q30_maze.active || !(tmpscr->flags&fMAZE) || currscr==q30_maze_solved || !q30_advanced_maze(tmpscr))
        return;

    q30_maze.active = true;
    q30_maze.lost = false;
    q30_maze.can_get_lost = (tmpscr->flags10&1)!=0;
    q30_maze.loopy = (tmpscr->flags10&2)!=0;
    q30_maze.wipe = q30_screen_maze_wipe(currmap*MAPSCRS+currscr);
    q30_maze.last_x = q30_ss_int(double(x));
    q30_maze.last_y = q30_ss_int(double(y));
    q30_maze.enter_dir = -1;

    if(q30_maze.loopy && q30_region_on() && q30_maze_from>=0)
        for(int d=0; d<4; d++)
            if(q30_screen_towards(currscr, d)==q30_maze_from)
                q30_maze.enter_dir = d;
}

// A screen has loaded (not a step inside a region)
void LinkClass::q30_maze_screen_loaded()
{
    q30_maze_solved = 0;
    q30_maze_from = -1;
    q30_maze_begin();
}

void LinkClass::q30_maze_inside()
{
    if(x<0) x = 0;
    else if(x>240) x = 240;

    if(y<0) y = 0;
    else if(y>160) y = 160;
}

// What the maze does with Link at its edges (upstream's checkscroll); true: that is all for now
bool LinkClass::q30_maze_check()
{
    if(action==inwind && whirlwind==0)      // the whistle's wind takes him out of here (checkscroll's warp)
        return false;

    q30_maze_begin();

    if(!q30_maze.active)
        return false;

    if(action==inwind)
    {
        q30_maze.active = false;
        return true;
    }

    Q30Maze &m = q30_maze;
    const int x0 = q30_ss_int(double(x)), y0 = q30_ss_int(double(y)), exitdir = tmpscr->exitdir;

    if(!m.lost)
    {
        // (inside a region: his next frame goes on to that screen)
        const int on = q30_region_screen_at(x0, y0);

        if(on==q30_screen_towards(currscr, exitdir) || (m.enter_dir>=0 && on==q30_maze_from))
        {
            m.active = false;
            return true;
        }
    }

    const int advance = y0<0 ? up : y0>160 ? down : x0<0 ? left : x0>240 ? right : -1;

    if(advance<0)
        m.last_x = m.last_y = -10000;
    else
    {
        const bool again = abs(m.last_x-x0)>=16 || abs(m.last_y-y0)>=16;
        const fix tx = x, ty = y;

        if(again)
        {
            m.last_x = x0;
            m.last_y = y0;
            q30_maze_inside();      // (a warp, like a scroll, starts from inside the screen here)

            if(maze_enabled_sizewarp(advance))
            {
                m.active = false;
                return true;
            }

            x = tx;
            y = ty;
        }

        if(!m.lost && (lastdir[3]==exitdir || lastdir[3]==m.enter_dir))
        {
            // the way out: the edge below, as on any screen
        }
        else if(again && q30_maze_path_done())
        {
            const int here = currscr, dest = q30_screen_towards(here, advance);
            m.last_x = x0;
            m.last_y = y0;
            m.enter_dir = -1;

            sfx(tmpscr->secretsfx);

            if(q30_region_has_neighbour(advance))
                q30_maze_solved = here;
            else if(advance==up ? here>=16 : advance==down ? here<112 : advance==left ? (here&15)>0 : (here&15)<15)
            {
                q30_maze_inside();
                scrollscr(advance, dest);
            }

            m.active = false;
        }
        else if(again && m.loopy)
        {
            if(m.wipe)
                closescreen(m.wipe-1);

            // in again at the other side, inside the screen or the region
            const int ox = q30_region_offset_x(), oy = q30_region_offset_y();

            if(advance==left || advance==right)
            {
                x += advance==left ? 256 : -256;

                if(x<-ox) x = -ox;
                else if(x>q30_region_width()-ox-16) x = q30_region_width()-ox-16;
            }
            else
            {
                y += advance==up ? 176 : -176;

                if(y<-oy) y = -oy;
                else if(y>q30_region_height()-oy-16) y = q30_region_height()-oy-16;
            }

            m.last_x = q30_ss_int(double(x));
            m.last_y = q30_ss_int(double(y));
            m.enter_dir = -1;

            if(m.can_get_lost)
                m.lost = advance!=exitdir;

            if(m.wipe)
                openscreen(m.wipe-1);
        }
        else if(!m.loopy)
        {
            if(m.wipe)
                closescreen(m.wipe-1);

            // the screen starts over, and he is in at the other side
            q30_trig_screen_unload();
            loadscr(0,currdmap,currscr,-1,false);
            const Q30Maze keep = m;
            ALLOFF();
            m = keep;
            putscr(scrollbuf,0,0,tmpscr);
            putscrdoors(scrollbuf,0,0,tmpscr);

            if(advance==left) x = 240;
            else if(advance==right) x = 0;
            else if(advance==up) y = 160;
            else y = 0;

            if(m.can_get_lost)
                m.lost = advance!=exitdir;

            if(m.wipe)
                openscreen(m.wipe-1);
        }
    }

    return m.active && (m.lost || advance!=exitdir);
}

// The secret path alone, whatever the exit (upstream's checkmaze_ignore_exit)
bool LinkClass::q30_maze_path_done()
{
    for(int i=0; i<4; i++)
        if(lastdir[i]!=tmpscr->path[i])
            return false;

    return true;
}

void LinkClass::checkscroll()
{
    //DO NOT scroll if Link is vibrating due to Farore's Wind effect -DD
    if(action == casting)
        return;
        
    if(!q30_check_prescroll())  // (2.55/3.0: he drowns or falls at the edge instead)
        return;

    // 2.55/3.0: the whistle's wind takes him away at the edge of the view, also inside a scrolling region
    if(q30_active() && action==inwind && whirlwind==0)
    {
        int vl, vt, vr, vb, out = -1;
        q30_region_view_bounds(&vl, &vt, &vr, &vb);

        if(x>vr-16)
        {
            x=vr-16;
            out=right;
        }
        else if(x<vl)
        {
            x=vl;
            out=left;
        }
        else if(y>vb-16)
        {
            y=vb-16;
            out=down;
        }
        else if(y<vt)
        {
            y=vt;
            out=up;
        }

        if(out<0)
            return;

        if(currscr>=128)
        {
            if(specialcave >= GUYCAVE)
                exitcave();
            else stepout();
        }
        else if(DMaps[currdmap].flags&dmfWHIRLWINDRET)
        {
            action=none;
            restart_level();
        }
        else dowarp(2,out);

        return;
    }

    if(q30_active() && q30_maze_check())    // (2.55/3.0: a maze with options)
        return;
    // 3.0 scrolling region: once Link's centre is past a border inside it, he goes on to that
    // screen with no scroll at the start of the next frame (animate; q30_regions.h); its other
    // borders scroll as usual
    if(q30_region_on())
    {
        int ndx, ndy;

        if(q30_region_crossed(int(x), int(y), &ndx, &ndy) >= 0)
            return;
    }
    
    if(toogam)
    {
        if(x<0 && (currscr&15)==0) x=0;
        
        if(y<0 && currscr<16) y=0;
        
        if(x>240 && (currscr&15)==15) x=240;
        
        if(y>160 && currscr>=112) y=160;
    }
    
    if(y<0 && !q30_region_has_neighbour(up))
    {
        bool doit=!(q30_quest_rule(Q30_QR_NO_SCROLL_WHILE_IN_AIR) && (q30_hz()>0 || stomping)) && !q30_lift_no_scroll();
        y=0;
        
        if(nextcombo_wf(up))
            doit=false;
            
        if(get_bit(quest_rules, qr_SMARTSCREENSCROLL)&&(!(tmpscr->flags&fMAZE))&&action!=inwind &&action!=scrolling && !(tmpscr->flags2&wfUP))
        {
            if(nextcombo_solid(up))
                doit=false;
        }
        
        if(doit || action==inwind)
        {
            q30_finish_autowalk();      // (3.0: a scroll ends his walk)

            if(currscr>=128)
            {
                if(specialcave >= GUYCAVE)
                    exitcave();
                else stepout();
            }
            else if(action==inwind)
            {
                if(DMaps[currdmap].flags&dmfWHIRLWINDRET)
                {
                    action=none;
                    restart_level();
                }
                else
                {
                    dowarp(2,up);
                }
            }
            else if(tmpscr->flags2&wfUP && (!(tmpscr->flags8&fMAZEvSIDEWARP) || checkmaze(tmpscr,false)))
            {
                sdir=up;
                dowarp(1,(tmpscr->sidewarpindex)&3);
            }
            else if(!edge_of_dmap(up))
            {
                scrollscr(up);
                
                if(tmpscr->flags4&fAUTOSAVE)
                {
                    save_game(true,0);
                }
                
                if(tmpscr->flags6&fCONTINUEHERE)
                {
                    lastentrance_dmap = currdmap;
                    lastentrance = homescr;
                }
            }
        }
    }
    
    if(y>160 && !q30_region_has_neighbour(down))
    {
        bool doit=!(q30_quest_rule(Q30_QR_NO_SCROLL_WHILE_IN_AIR) && (q30_hz()>0 || stomping)) && !q30_lift_no_scroll();
        y=160;
        
        if(nextcombo_wf(down))
            doit=false;
            
        if(get_bit(quest_rules, qr_SMARTSCREENSCROLL)&&(!(tmpscr->flags&fMAZE))&&action!=inwind &&action!=scrolling &&!(tmpscr->flags2&wfDOWN))
        {
            if(nextcombo_solid(down))
                doit=false;
        }
        
        if(doit || action==inwind)
        {
            q30_finish_autowalk();      // (3.0: a scroll ends his walk)

            if(currscr>=128)
            {
                if(specialcave >= GUYCAVE)
                    exitcave();
                else stepout();
            }
            else if(action==inwind)
            {
                if(DMaps[currdmap].flags&dmfWHIRLWINDRET)
                {
                    action=none;
                    restart_level();
                }
                else
                {
                    dowarp(2,down);
                }
            }
            else if(tmpscr->flags2&wfDOWN && (!(tmpscr->flags8&fMAZEvSIDEWARP) || checkmaze(tmpscr,false)))
            {
                sdir=down;
                dowarp(1,(tmpscr->sidewarpindex>>2)&3);
            }
            else if(!edge_of_dmap(down))
            {
                scrollscr(down);
                
                if(tmpscr->flags4&fAUTOSAVE)
                {
                    save_game(true,0);
                }
                
                if(tmpscr->flags6&fCONTINUEHERE)
                {
                    lastentrance_dmap = currdmap;
                    lastentrance = homescr;
                }
            }
        }
    }
    
    if(x<0 && !q30_region_has_neighbour(left))
    {
        bool doit=!(q30_quest_rule(Q30_QR_NO_SCROLL_WHILE_IN_AIR) && (q30_hz()>0 || stomping)) && !q30_lift_no_scroll();
        x=0;
        
        if(nextcombo_wf(left))
            doit=false;
            
        if(get_bit(quest_rules, qr_SMARTSCREENSCROLL)&&(!(tmpscr->flags&fMAZE))&&action!=inwind &&action!=scrolling &&!(tmpscr->flags2&wfLEFT))
        {
            if(nextcombo_solid(left))
                doit=false;
        }
        
        if(doit || action==inwind)
        {
            q30_finish_autowalk();      // (3.0: a scroll ends his walk)

            // (2.53 and 2.55 go on to scroll the screen Link stepped out to; upstream 3.0's
            // do_scroll_direction stops after the cave's exit, for every quest)
            const bool q30_cave_exit = q30_active() && currscr>=128;
            
            if(currscr>=128)
            {
                if(specialcave >= GUYCAVE)
                    exitcave();
                else stepout();
            }
            
            if(q30_cave_exit)
            {
            }
            else if(action==inwind)
            {
                if(DMaps[currdmap].flags&dmfWHIRLWINDRET)
                {
                    action=none;
                    restart_level();
                }
                else
                {
                    dowarp(2,left);
                }
            }
            else if(tmpscr->flags2&wfLEFT && (!(tmpscr->flags8&fMAZEvSIDEWARP) || checkmaze(tmpscr,false)))
            {
                sdir=left;
                dowarp(1,(tmpscr->sidewarpindex>>4)&3);
            }
            else if(!edge_of_dmap(left))
            {
                scrollscr(left);
                
                if(tmpscr->flags4&fAUTOSAVE)
                {
                    save_game(true,0);
                }
                
                if(tmpscr->flags6&fCONTINUEHERE)
                {
                    lastentrance_dmap = currdmap;
                    lastentrance = homescr;
                }
            }
        }
    }
    
    if(x>240 && !q30_region_has_neighbour(right))
    {
        bool doit=!(q30_quest_rule(Q30_QR_NO_SCROLL_WHILE_IN_AIR) && (q30_hz()>0 || stomping)) && !q30_lift_no_scroll();
        x=240;
        
        if(nextcombo_wf(right))
            doit=false;
            
        if(get_bit(quest_rules, qr_SMARTSCREENSCROLL)&&(!(tmpscr->flags&fMAZE))&&action!=inwind &&action!=scrolling &&!(tmpscr->flags2&wfRIGHT))
        {
            if(nextcombo_solid(right))
                doit=false;
        }
        
        if(doit || action==inwind)
        {
            q30_finish_autowalk();      // (3.0: a scroll ends his walk)

            // (2.53 and 2.55 go on to scroll the screen Link stepped out to; upstream 3.0's
            // do_scroll_direction stops after the cave's exit, for every quest)
            const bool q30_cave_exit = q30_active() && currscr>=128;
            
            if(currscr>=128)
            {
                if(specialcave >= GUYCAVE)
                    exitcave();
                else stepout();
            }
            
            if(q30_cave_exit)
            {
            }
            else if(action==inwind)
            {
                if(DMaps[currdmap].flags&dmfWHIRLWINDRET)
                {
                    action=none;
                    restart_level();
                }
                else
                {
                    dowarp(2,right);
                }
            }
            else if(tmpscr->flags2&wfRIGHT && (!(tmpscr->flags8&fMAZEvSIDEWARP) || checkmaze(tmpscr,false)))
            {
                sdir=right;
                dowarp(1,(tmpscr->sidewarpindex>>6)&3);
            }
            else if(!edge_of_dmap(right))
            {
                scrollscr(right);
                
                if(tmpscr->flags4&fAUTOSAVE)
                {
                    save_game(true,0);
                }
                
                if(tmpscr->flags6&fCONTINUEHERE)
                {
                    lastentrance_dmap = currdmap;
                    lastentrance = homescr;
                }
            }
        }
    }
}

// assumes current direction is in lastdir[3]
// compares directions with scr->path and scr->exitdir
bool LinkClass::checkmaze(mapscr *scr, bool sound)
{
    if(!(scr->flags&fMAZE))
        return true;
        
    if(lastdir[3]==scr->exitdir)
        return true;
        
    for(int i=0; i<4; i++)
        if(lastdir[i]!=scr->path[i])
            return false;
            
    if(sound)
        sfx(scr->secretsfx);
        
    return true;
}

bool LinkClass::edge_of_dmap(int side)
{
    if(!q30_advanced_maze(tmpscr) && checkmaze(tmpscr,false)==false)
        return false;
        
    // needs fixin'
    // should check dmap style
    switch(side)
    {
    case up:
        return currscr<16;
        
    case down:
        return currscr>=112;
        
    case left:
        if((currscr&15)==0)
            return true;
            
        if((DMaps[currdmap].type&dmfTYPE)!=dmOVERW)
            //    if(dlevel)
            return (((currscr&15)-DMaps[currdmap].xoff)<=0);
            
        break;
        
    case right:
        if((currscr&15)==15)
            return true;
            
        if((DMaps[currdmap].type&dmfTYPE)!=dmOVERW)
            //    if(dlevel)
            return (((currscr&15)-DMaps[currdmap].xoff)>=7);
            
        break;
    }
    
    return false;
}

bool LinkClass::lookaheadraftflag(int d2)
{
    // Helper for scrollscr that gets next combo on next screen.
    // Can use destscr for scrolling warps,
    // but assumes currmap is correct.
    
    int cx = x;
    int cy = y + 8;
	
	bound(cx, 0, 240); //Fix crash during screen scroll when Link is moving too quickly through a corner - DarkDragon
	bound(cy, 0, 168); //Fix crash during screen scroll when Link is moving too quickly through a corner - DarkDragon
	//y+8 could be 168  //Attempt to fix a frash where scrolling through the lower-left corner could crassh ZC as reported by Lut. -Z
	//Applying this here, too. -Z
    
    switch(d2)
    {
    case up:
        cy=160;
        break;
        
    case down:
        cy=0;
        break;
        
    case left:
        cx=240;
        break;
        
    case right:
        cx=0;
        break;
    }
    
    int combo = (cy&0xF0)+(cx>>4);
    
    if(combo>175)
        return 0;
    return ( isRaftFlag(combobuf[tmpscr[0].data[combo]].flag) || isRaftFlag(tmpscr[0].sflag[combo]));
    
}

int LinkClass::lookahead(int d2)                       // Helper for scrollscr that gets next combo on next screen.
{
    // Can use destscr for scrolling warps,
    // but assumes currmap is correct.
    
	int cx = x;
    int cy = y + 8;
	bound(cx, 0, 240); //Fix crash during screen scroll when Link is moving too quickly through a corner - DarkDragon
	bound(cy, 0, 168); //Fix crash during screen scroll when Link is moving too quickly through a corner - DarkDragon
	//y+8 could be 168 //Attempt to fix a frash where scrolling through the lower-left corner could crassh ZC as reported by Lut. -Z
    switch(d2)
    {
    case up:
        cy=160;
        break;
        
    case down:
        cy=0;
        break;
        
    case left:
        cx=240;
        break;
        
    case right:
        cx=0;
        break;
    }
    
    int combo = (cy&0xF0)+(cx>>4);
    
    if(combo>175)
        return 0;
        
    return tmpscr[0].data[combo];            // entire combo code
}

int LinkClass::lookaheadflag(int d2)
{
    // Helper for scrollscr that gets next combo on next screen.
    // Can use destscr for scrolling warps,
    // but assumes currmap is correct.
    
    int cx = x;
    int cy = y + 8;
	
	bound(cx, 0, 240); //Fix crash during screen scroll when Link is moving too quickly through a corner - DarkDragon
	bound(cy, 0, 168); //Fix crash during screen scroll when Link is moving too quickly through a corner - DarkDragon
	//y+8 could be 168  //Attempt to fix a frash where scrolling through the lower-left corner could crassh ZC as reported by Lut. -Z
	//Applying this here, too. -Z
    
    switch(d2)
    {
    case up:
        cy=160;
        break;
        
    case down:
        cy=0;
        break;
        
    case left:
        cx=240;
        break;
        
    case right:
        cx=0;
        break;
    }
    
    int combo = (cy&0xF0)+(cx>>4);
    
    if(combo>175)
        return 0;
        
    if(!tmpscr[0].sflag[combo])
    {
        return combobuf[tmpscr[0].data[combo]].flag;           // flag
    }
    
    return tmpscr[0].sflag[combo];           // flag
}

// 2.55/3.0: the scroll loop's Waitdraw pass, also without a global script waiting (upstream runs
// the other scripts' Waitdraw halves each frame of it)
static bool q30_scroll_waitdraw_pass = false;

// 2.55/3.0: a stage of the generic scripts around a scroll's frames. They see Link scrolling and,
// once the scroll moves, his place counted from the view's top-left (upstream's USE_COMPAT_HERO_POS);
// what they do to it then doesn't last.
void LinkClass::q30_scroll_stage(int timing, bool waiting)
{
    const fix storex = x, storey = y;
    const actiontype last = action;
    action = scrolling;

    if(!waiting)
    {
        int ox, oy;
        q30_scroll_offset(&ox, &oy);
        x -= ox + q30_region_origin_x();    // (Link->X adds the current screen's place in its region)
        y -= oy + q30_region_origin_y();
    }

    q30_scroll_generic(timing);
    action = last;

    if(!waiting)
    {
        x = storex;
        y = storey;
    }
}

// 2.55/3.0: upstream's run_scrolling_script. The generic stage before the scripts sees Link where
// q30_scroll_stage has him, the scripts see him where he will come in on the new region, in its pixels:
// just outside its edge, and (without "Broken Hero Position Exposed To Scripts When Scrolling") no
// further out than the view shows.
void LinkClass::q30_run_scrolling_script(int scrolldir, int cx, int sx, int sy, bool end_frames, bool waitdraw, bool waiting)
{
    enum { QR_BROKEN_SCRIPTS_SCROLLING_HERO_POSITION = 481 };
    const fix storex = x, storey = y;
    const actiontype last = action;

    q30_scroll_stage(waitdraw ? Z30T_WAITDRAW : Z30T_POST_POLL_INPUT, waiting);

    const bool broken = q30_quest_rule(QR_BROKEN_SCRIPTS_SCROLLING_HERO_POSITION);
    int w, h, nx, ny, vh, ox = 0, oy = 0;
    q30_scroll_target(&w, &h, &nx, &ny, &vh);

    if(!waiting)
    {
        q30_scroll_offset(&ox, &oy);

        int vx, vy;     // (upstream's sx and sy count from the old region's top-left)
        q30_scroll_view_start(&vx, &vy);
        sx += vx;
        sy += vy;
    }

    // where upstream has him now: from the view's top-left, or in the region's pixels before the
    // scroll moves
    const fix px = waiting ? x + q30_region_origin_x() : x - ox, py = waiting ? y + q30_region_origin_y() : y - oy;
    fix tx = nx + x, ty = ny + y;

    switch(scrolldir)
    {
    case up:
        if(broken ? py < h - 16 : py <= h - 16) ty = h;
        else if(broken && cx > 0 && !end_frames) ty = sy + h - 20;
        else ty = h - 16;
        
        break;
        
    case down:
        if(broken ? py > 0 : py >= 0) ty = -16;
        else if(broken && cx > 0 && !end_frames) ty = sy - 172;
        else ty = 0;
        
        break;
        
    case left:
        if(broken ? px < w - 16 : px <= w - 16) tx = w;
        else if(broken && cx > 0) tx = sx + w - 20;
        else tx = w - 16;
        
        break;
        
    case right:
        if(broken ? px > 0 : px >= 0) tx = -16;
        else if(broken && cx > 0) tx = sx - 252;
        else tx = 0;
        
        break;
    }

    q30_scroll_script_view(true);

    if(!broken)
    {
        int vx, vy;
        q30_region_viewport(&vx, &vy);

        if(scrolldir == left || scrolldir == right)
        {
            if(tx > vx + 256 - 16) tx = vx + 256 - 16;

            if(tx < vx) tx = vx;
        }
        else
        {
            if(ty > vy + vh - 16) ty = vy + vh - 16;

            if(ty < vy) ty = vy;
        }
    }

    x = tx - q30_region_origin_x();
    y = ty - q30_region_origin_y();
    action = scrolling;
    q30_scroll_script_frame(waitdraw);
    q30_scroll_script_view(false);
    x = storex;
    y = storey;
    action = last;
}

//Bit of a messy kludge to give the correct Link->X/Link->Y in the script
void LinkClass::run_scrolling_script(int scrolldir, int cx, int sx, int sy, bool end_frames)
{
    if(q30_active())
    {
        q30_run_scrolling_script(scrolldir, cx, sx, sy, end_frames, q30_scroll_waitdraw_pass, false);
        return;
    }

    fix storex = x, storey = y;
    
    switch(scrolldir)
    {
    case up:
        if(y < 160) y = 176;
        else if(cx > 0 && !end_frames) y = sy + 156;
        else y = 160;
        
        break;
        
    case down:
        if(y > 0) y = -16;
        else if(cx > 0 && !end_frames) y = sy - 172;
        else y = 0;
        
        break;
        
    case left:
        if(x < 240) x = 256;
        else if(cx > 0) x = sx + 236;
        else x = 240;
        
        break;
        
    case right:
        if(x > 0) x = -16;
        else if(cx > 0)	x = sx - 252;
        else x = 0;
        
        break;
    }
    
    if(g_doscript)
        ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_GAME);

    x = storex, y = storey;
}

//Has solving the maze enabled a side warp?
//Only used just before scrolling screens
// Note: since scrollscr() calls this, and dowarp() calls scrollscr(),
// return true to abort the topmost scrollscr() call. -L
bool LinkClass::maze_enabled_sizewarp(int scrolldir)
{
    for(int i = 0; i < 3; i++) lastdir[i] = lastdir[i+1];
    
    lastdir[3] = tmpscr->flags&fMAZE ? scrolldir : 0xFF;
    
    if(tmpscr->flags8&fMAZEvSIDEWARP && tmpscr->flags&fMAZE && scrolldir != tmpscr->exitdir)
    {
        switch(scrolldir)
        {
        case up:
            if(tmpscr->flags2&wfUP && checkmaze(tmpscr,true))
            {
                lastdir[3] = 0xFF;
                sdir=up;
                dowarp(1,(tmpscr->sidewarpindex)&3);
                return true;
            }
            
            break;
            
        case down:
            if(tmpscr->flags2&wfDOWN && checkmaze(tmpscr,true))
            {
                lastdir[3] = 0xFF;
                sdir=down;
                dowarp(1,(tmpscr->sidewarpindex>>2)&3);
                return true;
            }
            
            break;
            
        case left:
            if(tmpscr->flags2&wfLEFT && checkmaze(tmpscr,true))
            {
                lastdir[3] = 0xFF;
                sdir=left;
                dowarp(1,(tmpscr->sidewarpindex>>4)&3);
                return true;
            }
            
            break;
            
        case right:
            if(tmpscr->flags2&wfRIGHT && checkmaze(tmpscr,true))
            {
                lastdir[3] = 0xFF;
                sdir=right;
                dowarp(1,(tmpscr->sidewarpindex)&3);
                return true;
            }
            
            break;
        }
    }
    
    return false;
}

int LinkClass::get_scroll_step(int scrolldir)
{
	// For side-scrollers, where the relative speed of 'fast' scrolling is a bit slow.
	if(get_bit(quest_rules, qr_VERYFASTSCROLLING))
		return 16;

    if(get_bit(quest_rules, qr_SMOOTHVERTICALSCROLLING) != 0)
    {
        return (isdungeon() && !get_bit(quest_rules,qr_FASTDNGN)) ? 2 : 4;
    }
    else
    {
        if(scrolldir == up || scrolldir == down)
        {
            return 8;
        }
        else
        {
            return (isdungeon() && !get_bit(quest_rules,qr_FASTDNGN)) ? 2 : 4;
        }
    }
}

int LinkClass::get_scroll_delay(int scrolldir)
{
    if(get_bit(quest_rules, qr_NOSCROLL))
        return 0;
        
	if( (get_bit(quest_rules, qr_VERYFASTSCROLLING) != 0) ||
		(get_bit(quest_rules, qr_SMOOTHVERTICALSCROLLING) != 0) )
    {
        return 1;
    }
    else
    {
        if(scrolldir == up || scrolldir == down)
        {
            return (isdungeon() && !get_bit(quest_rules,qr_FASTDNGN)) ? 4 : 2;
        }
        else
        {
            return 1;
        }
    }
}

bool q30_layer_is_bg(const mapscr *scr, int layer);    // maps.cpp: layer 2 or 3 is a background layer
bool q30_bg_xor(bool flag, int layer);                 // maps.cpp: that flag, flipped by the DMap's

void LinkClass::scrollscr(int scrolldir, int destscr, int destdmap)
{
    enum { QR_FIXSCRIPTSDURINGSCROLLING = 164 };

    if(action==freeze)
    {
        return;
    }
    
    bool overlay = false;
    
    if(scrolldir >= 0 && scrolldir <= 3)
    {
        overlay = get_bit(&tmpscr[(currscr < 128) ? 0 : 1].sidewarpoverlayflags, scrolldir) ? true : false;
    }
    
    if(destdmap == -1)
    {
        if(ZCMaps[currmap].tileWidth  != ZCMaps[DMaps[currdmap].map].tileWidth
                || ZCMaps[currmap].tileHeight != ZCMaps[DMaps[currdmap].map].tileHeight)
            return;
    }
    else
    {
        if(ZCMaps[currmap].tileWidth  != ZCMaps[DMaps[destdmap].map].tileWidth
                || ZCMaps[currmap].tileHeight != ZCMaps[DMaps[destdmap].map].tileHeight)
            return;
    }
    
    // (2.55/3.0: a maze with options has done this in checkscroll)
    if(!q30_advanced_maze(tmpscr) && maze_enabled_sizewarp(scrolldir))  // dowarp() was called
        return;
        
    kill_enemy_sfx();
    stop_sfx(WAV_ER);
    screenscrolling = true;
    
    tmpscr[1] = tmpscr[0];
    
    const int _mapsSize = ZCMaps[currmap].tileWidth * ZCMaps[currmap].tileHeight;
    tmpscr[1].data.resize(_mapsSize, 0);
    tmpscr[1].sflag.resize(_mapsSize, 0);
    tmpscr[1].cset.resize(_mapsSize, 0);
    
    for(int i = 0; i < 6; i++)
    {
        tmpscr3[i] = tmpscr2[i];
        tmpscr3[1].data.resize(_mapsSize, 0);
        tmpscr3[1].sflag.resize(_mapsSize, 0);
        tmpscr3[1].cset.resize(_mapsSize, 0);
    }
    
    conveyclk = 2;
    
    mapscr *newscr = &tmpscr[0];
    mapscr *oldscr = &tmpscr[1];
    
    //scroll x, scroll y, old screen x, old screen y, new screen x, new screen y
    int sx = 0, sy = 0, tx = 0, ty = 0, tx2 = 0, ty2 = 0;
    int cx = 0;
    int step = get_scroll_step(scrolldir);
    int delay = get_scroll_delay(scrolldir);
    
    int scx = get_bit(quest_rules,qr_FASTDNGN) ? 30 : 0;
    if(get_bit(quest_rules, qr_VERYFASTSCROLLING)) //just a minor adjustment.

	  scx = 32; //for sideview very fast screolling. 
  
    actiontype lastaction = action;
    ALLOFF(false, false);
    // for now, restore Link's previous action
    action = lastaction;
    
    lstep = (lstep + 6) % 12;
    cx = scx;

    // 2.50.0 and 2.50.1 (build < 29) left a pending post-Waitdraw part of the global
    // script to the scroll loop below, which runs it on the new screen and keeps
    // global_wait set until the frame after the scroll. 2.50.2 ran it here, on the old screen.
    const bool waitdraw_old250 = quest_header_zelda_version == 0x250 && quest_header_zelda_build < 29;

    if(q30_active())
    {
        q30_scroll_wind_out(action == inwind && whirlwind == 0);
        action = scrolling;
        q30_scroll_generic(Z30T_WAITDRAW);  // (2.55/3.0: the generic scripts' stage before it, as upstream)
        action = lastaction;
    }

    if(global_wait && !waitdraw_old250 && !q30_game_suspended(Z30SUS_GLOBALGAME))
    {
        ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_GAME);
        global_wait=false;
    }

    q30_scroll_start_waitdraw();    // 2.55/3.0: the other scripts' Waitdraw halves still pending

    // 2.55/3.0: the generic scripts keep running through these frames, and every other script a scroll
    // runs does with "Fix Scripts Running During Scrolling" (upstream's scrollscr)
    // (upstream switches that rule off for 2.55 quests older than build 44, as it reads them)
    const bool q30_scroll_run = q30_active();
    const bool q30_scroll_fix = q30_quest_rule(QR_FIXSCRIPTSDURINGSCROLLING)
                                && !(quest_header_zelda_version == 0x255 && quest_header_zelda_build < 44);

    do
    {
        if(q30_scroll_run && cx != scx)
        {
            if(q30_scroll_fix)
            {
                q30_scroll_clear_draws();
                q30_scroll_wait_draws();
            }

            q30_scroll_stage(Z30T_START_FRAME, true);

            if(q30_scroll_fix)
            {
                q30_run_scrolling_script(scrolldir, cx, 0, 0, false, false, true);
                q30_run_scrolling_script(scrolldir, cx, 0, 0, false, true, true);
            }
        }

        // (these two stages are the drawing's own: he isn't scrolling to them, as upstream)
        if(q30_scroll_run)
            q30_scroll_generic(Z30T_PRE_DRAW);

        draw_screen(tmpscr);
        
        if(q30_scroll_run)
            q30_scroll_generic(Z30T_POST_DRAW);

        if(cx == scx)
            rehydratelake(false);
            
        if(q30_scroll_run)
            q30_scroll_stage(Z30T_END_FRAME, true);

        advanceframe(true);
        
        if(Quit)
        {
            if(q30_scroll_run)
                q30_scroll_reset();

            screenscrolling = false;
            return;
        }
        
        // (Game->Scrolling says where it goes from here on)
        if(q30_scroll_run && cx == scx)
        {
            int scr = currscr;

            if(destscr != -1)
                scr = destscr;
            else if(checkmaze(oldscr, false) && !edge_of_dmap(scrolldir))
                scr += scrolldir == up ? -16 : scrolldir == down ? 16 : scrolldir == left ? -1 : 1;

            q30_scroll_wait_begin(scrolldir, destdmap >= 0 ? destdmap : currdmap, scr);
        }

        ++cx;
    }
    while(cx < 32);

    if(q30_scroll_run)
    {
        q30_scroll_clear_draws();
        q30_scroll_stage(Z30T_START_FRAME, true);
    }
    else if(!waitdraw_old250)
        script_drawing_commands.Clear();

    // 2.55/3.0: Game->Scrolling and the region camera follow this scroll (nothing for 2.53)
    q30_scroll_begin(scrolldir);

    if(q30_active())
    {
        // 2.55/3.0: upstream's scrollscr charts the side left by on dungeons (without classic
        // charting) and overworlds too (zc_subscr.cpp)
        switch(DMaps[currdmap].type&dmfTYPE)
        {
        case dmDNGN:
            if(!q30_classic_dungeon_charting())
                markBmap(scrolldir);
            break;

        case dmOVERW:
        case dmBSOVERW:
            if(q30_no_overworld_charting())
                break;
            markBmap(scrolldir);
            break;

        case dmCAVE:
            markBmap(scrolldir);
            break;
        }
    }
    else if((DMaps[currdmap].type&dmfTYPE)==dmCAVE)
        markBmap(scrolldir);
        
        
    if(fixed_door)
    {
        unsetmapflag(mSECRET);
        fixed_door = false;
    }
    
    const int q30_from = currmap * MAPSCRS + currscr;

    switch(scrolldir)
    {
    case up:
    {
        if(destscr != -1)
            currscr = destscr;
        else if(checkmaze(oldscr,true) && !edge_of_dmap(scrolldir))
            currscr -= 16;
            
        loadscr(0,destdmap,currscr,scrolldir,overlay);
        blit(scrollbuf,scrollbuf,0,0,0,176,256,176);
        putscr(scrollbuf,0,0,newscr);
        putscrdoors(scrollbuf,0,0,newscr);
        sy=176;
        
        if(get_bit(quest_rules, qr_SMOOTHVERTICALSCROLLING) == 0)
            sy+=3;
            
        cx=176/step;
    }
    break;
    
    case down:
    {
        if(destscr != -1)
            currscr = destscr;
        else if(checkmaze(oldscr,true) && !edge_of_dmap(scrolldir))
            currscr += 16;
            
        loadscr(0,destdmap,currscr,scrolldir,overlay);
        putscr(scrollbuf,0,176,newscr);
        putscrdoors(scrollbuf,0,176,newscr);
        sy = 0;
        
        if(get_bit(quest_rules, qr_SMOOTHVERTICALSCROLLING) == 0)
            sy+=3;
            
        cx = 176 / step;
    }
    break;
    
    case left:
    {
        if(destscr!=-1)
            currscr = destscr;
        else if(checkmaze(oldscr,true) && !edge_of_dmap(scrolldir))
            --currscr;
            
        loadscr(0,destdmap,currscr,scrolldir,overlay);
        blit(scrollbuf,scrollbuf,0,0,256,0,256,176);
        putscr(scrollbuf,0,0,newscr);
        putscrdoors(scrollbuf,0,0,newscr);
        sx = 256;
        cx = 256 / step;
    }
    break;
    
    case right:
    {
        if(destscr != -1)
            currscr = destscr;
        else if(checkmaze(oldscr,true) && !edge_of_dmap(scrolldir))
            ++currscr;
            
        loadscr(0,destdmap,currscr,scrolldir,overlay);
        putscr(scrollbuf,256,0,newscr);
        putscrdoors(scrollbuf,256,0,tmpscr);
        sx = 0;
        cx = 256 / step;
    }
    break;
    }

    struct Q30ScrollScreens { ~Q30ScrollScreens() { q30_scroll_screens(-1, -1); } } q30_scroll_screens_end;     // (however it ends)
    q30_scroll_screens(q30_from, (destdmap >= 0 && destdmap < MAXDMAPS ? DMaps[destdmap].map : currmap) * MAPSCRS + currscr);
    q30_scroll_loaded(delay != 0);  // the new screen is in: Game->Scrolling says where it scrolls
    cx += q30_scroll_extra_steps(step);     // (2.55/3.0 up/down into or out of a tall view: further)

    // change Link's state if entering water
    int ahead = lookahead(scrolldir);
    int aheadflag = lookaheadflag(scrolldir);

    bool nowinwater = false;

    if(lastaction != inwind)
    {
        if(lastaction == rafting )
		//&& isRaftFlag(aheadflag))
        {
		if ( lookaheadraftflag(scrolldir) )
			action = rafting, q30_raft_clk = 0;
        }
        else if(iswater(ahead) && (current_item(itype_flippers)))
        {
            if(lastaction==swimming || (q30_ss && (lastaction==swimhit || lastaction==attacking || lastaction==casting || lastaction==waterhold1 || lastaction==waterhold2)))
            {
                q30_set_swim();
                hopclk = 0xFF;
                nowinwater = true;
            }
            else
            {
                action = hopping;
                hopclk = 2;
                nowinwater = true;
            }
        }
        else
        {
            action = none;
        }
    }
    
    // The naturaldark state can be read/set by an FFC script before
    // fade() or lighting() is called.
    naturaldark = ((TheMaps[currmap*MAPSCRS+currscr].flags & fDARK) != 0);
    
    if(newscr->oceansfx != oldscr->oceansfx)	adjust_sfx(oldscr->oceansfx, 128, false);
    
    if(newscr->bosssfx != oldscr->bosssfx)	adjust_sfx(oldscr->bosssfx, 128, false);
    
    //Preloaded ffc scripts
    if(destdmap >= 0)
    {
        long dmap = currdmap; // Kludge
        currdmap = destdmap;
        ffscript_engine(true);
        currdmap = dmap;
    }
    else
        ffscript_engine(true);
        
    // There are two occasions when scrolling must be darkened:
    // 1) When scrolling into a dark room.
    // 2) When scrolling between DMaps of different colours.
    if(destdmap != -1 && DMaps[destdmap].color != currcset)
    {
fade((specialcave > 0) ? (specialcave >= GUYCAVE) ? 10 : 11 : currcset, true, false);
        darkroom = true;
    }
    else if(!darkroom)
        lighting(false, false); // NES behaviour: fade to dark before scrolling
        
    if(action != rafting)  // Is this supposed to be here?!
    
        cx++; //This was the easiest way to re-arrange the loop so drawing is in the middle
        
    cx *= delay; //so we can have drawing re-done every frame,
    //previously it was for(0 to delay) advanceframes at end of loop
    int no_move = 0;
    bool end_frames = false;
    
    // 2.55/3.0: upstream's scroll loop runs on the destination DMap (cur_dmap = new_dmap), so the
    // HUD shows the new DMap's title and map from the scroll's first frame; the old DMap comes
    // back after the loop until the scroll's end switches for good
    const int q30_scroll_old_dmap = currdmap;
    const bool q30_scroll_new_dmap = q30_active() && destdmap >= 0;
    
    if(q30_scroll_new_dmap)
        currdmap = destdmap;
    
    // (a 3.0 scroll may go on after the scroll to line the camera up: q30_scroll_align_pending)
    for(word i = 0; (cx >= 0 && delay != 0) || q30_scroll_align_pending(); i++, cx--) //Go!
    {
        if(Quit)
        {
            q30_scroll_end();
            screenscrolling = false;
            return;
        }
        
        if(!q30_scroll_run)     // (2.55/3.0: after the frame before was shown, below)
            script_drawing_commands.Clear();
        
        // For rafting (and possibly other esoteric things)
        // Link's action should remain unchanged while scrolling,
        // but for the sake of scripts, here's an eye-watering kludge.
        lastaction = action;
        action = scrolling;
        ZScriptVersion::RunScrollingScript(scrolldir, cx, sx, sy, end_frames);
        action = lastaction;
        
        if(no_move > 0)
            no_move--;
            
        //Don't want to move things on the first or last iteration, or between delays
        //(nor while a 3.0 scroll lines the camera up first)
        if(i == 0 || cx == 0 || cx % delay != 0 || q30_scroll_align_first())
            no_move++;
            
        if(scrolldir == up || scrolldir == down)
        {
            if(!get_bit(quest_rules, qr_SMOOTHVERTICALSCROLLING))
            {
                //Add a few extra frames if on the second loop and cool scrolling is not set
                if(i == 1)
                {
                    cx += (scrolldir == down) ? 3 : 2;
                    no_move += (scrolldir == down) ? 3 : 2;
                }
            }
            else
            {
                //4 frames after we've finished scrolling of being still
                //(not while a 2.55/3.0 playing field offset change waits: upstream's pfo_counter)
                if(cx == 0 && !end_frames && !q30_scroll_pfo_pending())
                {
                    cx += 4;
                    no_move += 4;
                    end_frames = true;
                }
            }
        }
        
        // 3.0 scrolling regions: the view lines up with the new region's camera on the other
        // axis, 4 pixels a frame, before the scroll (which waits) or after it (upstream's
        // secondary_axis_alignment_amount). Nothing for 2.53 quests.
        // (and the playing field offset changes with the view's height: upstream's pfo_counter)
        {
            const int q30step = q30_scroll_align_step(cx >= 0 && delay != 0);

            if(q30step & 1)
                cx++;

            if(q30step & 2)
                no_move = 1;
        }

        //Move Link and the scroll position
        if(!no_move)
        {
            switch(scrolldir)
            {
            case up:
                sy -= step;
                y += step;
                break;
                
            case down:
                sy += step;
                y -= step;
                break;
                
            case left:
                sx -= step;
                x += step;
                break;
                
            case right:
                sx += step;
                x -= step;
                break;
            }
            
            //bound Link when me move him off the screen in the last couple of frames of scrolling
            //(2.55/3.0 up/down with a tall view: to the view, upstream's clamp)
            int q30lo, q30hi;

            if(q30_scroll_run && (scrolldir == left || scrolldir == right))
            {
                // (2.55/3.0: only along the scroll, and to the view)
                q30_scroll_offset(&q30lo, &q30hi);

                if(x > q30lo + 240) x = q30lo + 240;

                if(x < q30lo) x = q30lo;
            }
            else if(q30_scroll_link_bounds(&q30lo, &q30hi))
            {
                if(y > q30hi) y = q30hi;

                if(y < q30lo) y = q30lo;
            }
            else
            {
                if(y > 160) y = 160;

                if(y < 0)   y = 0;
            }
            
            if(!q30_scroll_run)
            {
                if(x > 240) x = 240;

                if(x < 0)   x = 0;
            }
            
            if(ladderx > 0 || laddery > 0)
            {
                // If the ladder moves on both axes, the player can
                // gradually shift it by going back and forth
                if(scrolldir==up || scrolldir==down)
                    laddery = int(y);
                else
                    ladderx = int(x);
            }
        }
        
        // 2.55/3.0: Game->Scrolling's view-relative entries and Viewport->X/Y for this frame
        q30_scroll_view(sx, sy);

        if(global_wait || q30_active())
        {
            // And now to injure your other eye
            lastaction = action;
            action = scrolling;
            q30_scroll_waitdraw_pass = true;
            ZScriptVersion::RunScrollingScript(scrolldir, cx, sx, sy, end_frames);
            q30_scroll_waitdraw_pass = false;
            action = lastaction;

            if(!waitdraw_old250 && !q30_game_suspended(Z30SUS_GLOBALGAME))
                global_wait=false;
        }

        if(q30_scroll_run)
            q30_scroll_stage(Z30T_PRE_DRAW, false);

        //Drawing
        tx = sx;
        ty = sy;
        tx2 = sx;
        ty2 = sy;
        
        switch(scrolldir)
        {
        case right:
            tx -= 256;
            break;
            
        case down:
            ty -= 176;
            break;
            
        case left:
            tx2 -= 256;
            break;
            
        case up:
            ty2 -= 176;
            break;
        }
        
        // 3.0 scrolling regions: the view's offset on the other axis (0 otherwise)
        int q30ox, q30oy;
        q30_scroll_offset(&q30ox, &q30oy);
        tx += q30ox;
        ty += q30oy;
        tx2 += q30ox;
        ty2 += q30oy;

        // (the whistle's wind in a region: the new screen where the camera will be)
        int q30mx, q30my;
        q30_scroll_new_moved(&q30mx, &q30my);
        tx -= q30mx;
        ty -= q30my;

        clear_bitmap(scrollbuf);
        clear_bitmap(framebuf);
        
        switch(scrolldir)
        {
        case up:
            if(q30_layer_is_bg(newscr, 2)) do_layer(scrollbuf,1, newscr, 0, playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 2)) do_layer(scrollbuf,1, oldscr, 0, -176+playing_field_offset, 3);
            
            if(q30_layer_is_bg(newscr, 3)) do_layer(scrollbuf,2, newscr, 0, playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 3)) do_layer(scrollbuf,2, oldscr, 0, -176+playing_field_offset, 3);
            
            // Draw both screens' background layer primitives together, after both layers' combos.
            // Not ideal, but probably good enough for all realistic purposes.
            if(q30_bg_xor((newscr->flags7&fLAYER2BG) || (oldscr->flags7&fLAYER2BG), 2)) do_primitives(scrollbuf, 2, newscr, sx+q30ox, sy+q30oy);
            
            if(q30_bg_xor((newscr->flags7&fLAYER3BG) || (oldscr->flags7&fLAYER3BG), 3)) do_primitives(scrollbuf, 3, newscr, sx+q30ox, sy+q30oy);
            
            putscr(scrollbuf, 0, 0, newscr);
            putscr(scrollbuf, 0, 176, oldscr);
            break;
            
        case down:
            if(q30_layer_is_bg(newscr, 2)) do_layer(scrollbuf,1, newscr, 0, -176+playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 2)) do_layer(scrollbuf,1, oldscr, 0, playing_field_offset, 3);
            
            if(q30_layer_is_bg(newscr, 3)) do_layer(scrollbuf,2, newscr, 0, -176+playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 3)) do_layer(scrollbuf,2, oldscr, 0, playing_field_offset, 3);
            
            if(q30_bg_xor((newscr->flags7&fLAYER2BG) || (oldscr->flags7&fLAYER2BG), 2)) do_primitives(scrollbuf, 2, newscr, sx+q30ox, sy+q30oy);
            
            if(q30_bg_xor((newscr->flags7&fLAYER3BG) || (oldscr->flags7&fLAYER3BG), 3)) do_primitives(scrollbuf, 3, newscr, sx+q30ox, sy+q30oy);
            
            putscr(scrollbuf, 0, 0, oldscr);
            putscr(scrollbuf, 0, 176, newscr);
            break;
            
        case left:
            if(q30_layer_is_bg(newscr, 2)) do_layer(scrollbuf,1, newscr, 0, playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 2)) do_layer(scrollbuf,1, oldscr, -256, playing_field_offset, 3);
            
            if(q30_layer_is_bg(newscr, 3)) do_layer(scrollbuf,2, newscr, 0, playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 3)) do_layer(scrollbuf,2, oldscr, -256, playing_field_offset, 3);
            
            if(q30_bg_xor((newscr->flags7&fLAYER2BG) || (oldscr->flags7&fLAYER2BG), 2)) do_primitives(scrollbuf, 2, newscr, sx+q30ox, sy+q30oy);
            
            if(q30_bg_xor((newscr->flags7&fLAYER3BG) || (oldscr->flags7&fLAYER3BG), 3)) do_primitives(scrollbuf, 3, newscr, sx+q30ox, sy+q30oy);
            
            putscr(scrollbuf, 0, 0, newscr);
            putscr(scrollbuf, 256, 0, oldscr);
            break;
            
        case right:
            if(q30_layer_is_bg(newscr, 2)) do_layer(scrollbuf,1, newscr, -256, playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 2)) do_layer(scrollbuf,1, oldscr, 0, playing_field_offset, 3);
            
            if(q30_layer_is_bg(newscr, 3)) do_layer(scrollbuf,2, newscr, -256, playing_field_offset, 2);
            
            if(q30_layer_is_bg(oldscr, 3)) do_layer(scrollbuf,2, oldscr, 0, playing_field_offset, 3);
            
            if(q30_bg_xor((newscr->flags7&fLAYER2BG) || (oldscr->flags7&fLAYER2BG), 2)) do_primitives(scrollbuf, 2, newscr, sx+q30ox, sy+q30oy);
            
            if(q30_bg_xor((newscr->flags7&fLAYER3BG) || (oldscr->flags7&fLAYER3BG), 3)) do_primitives(scrollbuf, 3, newscr, sx+q30ox, sy+q30oy);
            
            putscr(scrollbuf, 0, 0, oldscr);
            putscr(scrollbuf, 256, 0, newscr);
            break;
        }
        
        // (3.0 scrolling regions: with the screens beside them, through the view's offset)
        if(!q30_scroll_blit_lower(scrollbuf, framebuf, sx, sy))
            blit(scrollbuf, framebuf, sx, sy, 0, playing_field_offset, 256, zc_field_h());
        do_primitives(framebuf, 0, newscr, 0, playing_field_offset);
        
        // Each layer of the old and the new screen, and of the region screens beside them
        // that a 3.0 scroll's view shows (q30_scroll_layer, nothing otherwise).
        if(q30_active())
        {
            // (2.55/3.0: a layer of every screen, then that layer's script drawing, as upstream)
            q30_scroll_clip(framebuf, 1, sx, sy);
            do_layer(framebuf, 0, oldscr, tx2, ty2, 3);
            q30_scroll_layer(framebuf, 0, false, tx2, ty2, false);
            q30_scroll_clip(framebuf, 2, sx, sy);
            do_layer(framebuf, 0, newscr, tx, ty, 2);
            q30_scroll_layer(framebuf, 0, true, tx, ty, false);
            q30_scroll_clip(framebuf, 0, sx, sy);
            q30_layer_draws(framebuf, 0, newscr);
            
            q30_scroll_clip(framebuf, 1, sx, sy);
            if(!q30_layer_is_bg(oldscr, 2)) do_layer(framebuf,1, oldscr, tx2, ty2, 3);
            q30_scroll_layer(framebuf, 1, false, tx2, ty2, false);
            q30_scroll_clip(framebuf, 2, sx, sy);
            if(!q30_layer_is_bg(newscr, 2)) do_layer(framebuf,1, newscr, tx, ty, 2);
            q30_scroll_layer(framebuf, 1, true, tx, ty, false);
            q30_scroll_clip(framebuf, 0, sx, sy);
            if(!q30_layer_is_bg(newscr, 2) && !(oldscr->flags7&fLAYER2BG)) q30_layer_draws(framebuf, 1, newscr);
        }
        else
        {
        do_layer(framebuf, 0, oldscr, tx2, ty2, 3);
        q30_scroll_layer(framebuf, 0, false, tx2, ty2, false);
        
        if(!q30_layer_is_bg(oldscr, 2)) do_layer(framebuf,1, oldscr, tx2, ty2, 3);
        q30_scroll_layer(framebuf, 1, false, tx2, ty2, false);
        
        do_layer(framebuf, 0, newscr, tx, ty, 2, false, true);
        q30_scroll_layer(framebuf, 0, true, tx, ty, false);
        
        if(!q30_layer_is_bg(newscr, 2)) do_layer(framebuf,1, newscr, tx, ty, 2, false, !(oldscr->flags7&fLAYER2BG));
        q30_scroll_layer(framebuf, 1, true, tx, ty, false);
        }
        
        q30_scroll_clip(framebuf, 1, sx, sy);
        do_layer(framebuf, -2, oldscr, tx2, ty2, 3); //push blocks
        q30_scroll_clip(framebuf, 2, sx, sy);
        do_layer(framebuf, -2, newscr, tx, ty, 2);
        q30_scroll_clip(framebuf, 0, sx, sy);
        
        do_walkflags(framebuf, oldscr, tx2, ty2,3); //show walkflags if the cheat is on
        do_walkflags(framebuf, newscr, tx, ty,2);
        
        if(get_bit(quest_rules, qr_FFCSCROLL))
        {
            do_layer(framebuf, -3, oldscr, tx2, ty2, 3, true); //ffcs
            do_layer(framebuf, -3, newscr, tx, ty, 2, true);
            q30_scroll_layer(framebuf, -3, false, tx2, ty2, true);
            q30_scroll_layer(framebuf, -3, true, tx, ty, true);
        }
        
        q30_scroll_clip(framebuf, 1, sx, sy);
        putscrdoors(framebuf, 0-tx2, 0-ty2+playing_field_offset, oldscr);
        q30_scroll_clip(framebuf, 2, sx, sy);
        putscrdoors(framebuf, 0-tx,  0-ty+playing_field_offset, newscr);
        q30_scroll_clip(framebuf, 0, sx, sy);
        // (3.0: no step on the frame the scroll ends while the view still lines up, as upstream's
        // "if(!align_counter || scroll_counter) herostep()")
        if(!q30_scroll_aligning() || cx != 0)
            linkstep();
        
        // (Link, through a 3.0 scroll's offset on the other axis)
        q30_draw_cam_x = q30ox;
        q30_draw_cam_y = q30oy - q30_scroll_pfo_shift();   // (sprites keep the old offset)

        if(q30_hz() > 0 && (!get_bit(quest_rules,qr_SHADOWSFLICKER) || frame&1))
        {
            drawshadow(framebuf, get_bit(quest_rules, qr_TRANSSHADOWS) != 0);
        }
        
        if(!isdungeon() || get_bit(quest_rules,qr_FREEFORM))
        {
            draw_under(framebuf); //draw the ladder or raft
            decorations.draw2(framebuf, true);
            draw(framebuf); //Link
            decorations.draw(framebuf,  true);
        }
        
        q30_draw_cam_x = q30_draw_cam_y = 0;

        if(q30_active())
        {
            // (2.55/3.0: as below, each layer of both screens before its script drawing)
            q30_scroll_clip(framebuf, 1, sx, sy);
            if(!q30_layer_is_bg(oldscr, 3)) do_layer(framebuf,2, oldscr, tx2, ty2, 3);
            q30_scroll_layer(framebuf, 2, false, tx2, ty2, false);
            q30_scroll_clip(framebuf, 2, sx, sy);
            if(!q30_layer_is_bg(newscr, 3)) do_layer(framebuf,2, newscr, tx, ty, 2);
            q30_scroll_layer(framebuf, 2, true, tx, ty, false);
            q30_scroll_clip(framebuf, 0, sx, sy);
            if(!q30_layer_is_bg(newscr, 3)) q30_layer_draws(framebuf, 2, newscr);    // (unlike layer 2, whatever the old screen's flag)
            
            const int q30_upper[5] = { 3, -1, 4, -4, 5 };
            
            for(int k = 0; k < 5; ++k)
            {
                const int t = q30_upper[k];
                q30_scroll_clip(framebuf, 1, sx, sy);
                do_layer(framebuf, t, oldscr, tx2, ty2, 3, t == -4);
                q30_scroll_layer(framebuf, t, false, tx2, ty2, t == -4);
                q30_scroll_clip(framebuf, 2, sx, sy);
                do_layer(framebuf, t, newscr, tx, ty, 2, t == -4);
                q30_scroll_layer(framebuf, t, true, tx, ty, t == -4);
                q30_scroll_clip(framebuf, 0, sx, sy);
                
                if(t >= 0)
                    q30_layer_draws(framebuf, t, newscr);
            }
        }
        else
        {
        if(!q30_layer_is_bg(oldscr, 3)) do_layer(framebuf,2, oldscr, tx2, ty2, 3);
        q30_scroll_layer(framebuf, 2, false, tx2, ty2, false);
        
        do_layer(framebuf, 3, oldscr, tx2, ty2, 3); //layer 3
        do_layer(framebuf,-1, oldscr, tx2, ty2, 3); //overhead combos
        do_layer(framebuf, 4, oldscr, tx2, ty2, 3); //layer 4
        do_layer(framebuf,-4, oldscr, tx2, ty2, 3, true); //overhead FFCs
        do_layer(framebuf, 5, oldscr, tx2, ty2, 3); //layer 5
        q30_scroll_layer(framebuf, 3, false, tx2, ty2, false);
        q30_scroll_layer(framebuf, -1, false, tx2, ty2, false);
        q30_scroll_layer(framebuf, 4, false, tx2, ty2, false);
        q30_scroll_layer(framebuf, -4, false, tx2, ty2, true);
        q30_scroll_layer(framebuf, 5, false, tx2, ty2, false);
        
        if(!q30_layer_is_bg(newscr, 3)) do_layer(framebuf,2, newscr, tx, ty, 2, false, !q30_layer_is_bg(oldscr, 3));
        q30_scroll_layer(framebuf, 2, true, tx, ty, false);
        
        do_layer(framebuf, 3, newscr, tx, ty, 2, false, true); //layer 3
        do_layer(framebuf,-1, newscr, tx, ty, 2); //overhead combos
        do_layer(framebuf, 4, newscr, tx, ty, 2, false, true); //layer 4
        do_layer(framebuf,-4, newscr, tx, ty, 2, true); //overhead FFCs
        do_layer(framebuf, 5, newscr, tx, ty, 2, false, true); //layer 5
        q30_scroll_layer(framebuf, 3, true, tx, ty, false);
        q30_scroll_layer(framebuf, -1, true, tx, ty, false);
        q30_scroll_layer(framebuf, 4, true, tx, ty, false);
        q30_scroll_layer(framebuf, -4, true, tx, ty, true);
        q30_scroll_layer(framebuf, 5, true, tx, ty, false);
        }

        // 2.55/3.0 new dark rooms over both screens (nothing for 2.53 quests): here with
        // qr_NEWDARK_L6, else after the subscreen and layer 7's drawing, as upstream
        q30_draw_scroll_darkness(framebuf, sx, sy, false);

        if(msgdisplaybuf->clip == 0)
            masked_blit(msgdisplaybuf, framebuf, tx2, ty2, 0, playing_field_offset, 256, zc_field_h());
            
        put_passive_subscr(framebuf, &QMisc, 0, passive_subscreen_offset, false, sspUP);
        
        if(get_bit(quest_rules,qr_SUBSCREENOVERSPRITES))
            do_primitives(framebuf, 7, newscr, 0, playing_field_offset);
            
        q30_draw_scroll_darkness(framebuf, sx, sy, true);
        
        //end drawing
        if(q30_scroll_run)
            q30_scroll_stage(Z30T_END_FRAME, false);    // 2.55/3.0: the rest of the frame's generic stages

        advanceframe(true);

        // 2.55/3.0: the next frame starts here (upstream). The last frame's drawing stays for the
        // steps into a dungeon room, unless "Fix Scripts Running During Scrolling" is on.
        if(q30_scroll_run && !Quit)
        {
            if(cx > 0 || q30_scroll_fix)
                q30_scroll_clear_draws();

            q30_scroll_stage(Z30T_START_FRAME, false);
        }
    }//end main scrolling loop (2 spaces tab width makes me sad =( )
    
    if(q30_scroll_new_dmap)
        currdmap = q30_scroll_old_dmap;
    
    // (2.55/3.0 up/down: Link on the new screen's edge, upstream's new_hero_y; the scroll may end a
    // step short after the field offset changed first)
    if(q30_scroll_link_edge(scrolldir))
        y = scrolldir == down ? 0 : 160;
    else if(q30_scroll_wind())
        x = scrolldir == right ? 0 : 240;

    q30_scroll_end();   // 2.55/3.0: Game->Scrolling[DIR] is -1 again

    clear_bitmap(msgdisplaybuf);
    set_clip_state(msgdisplaybuf, 1);

    if(q30_msg_engine())
        q30_msg_clear_display();    // 2.55/3.0: the string's own display buffers (upstream clear_display_bmps)
    
    //Move link to the other side of the screen if scrolling's not turned on
    if(get_bit(quest_rules, qr_NOSCROLL))
    {
        switch(scrolldir)
        {
        case up:
            y = 160;
            break;
            
        case down:
            y = 0;
            break;
            
        case left:
            x = 240;
            break;
            
        case right:
            x = 0;
            break;
        }
    }
    
    if((z > 0 || fakez > 0) && isSideview())
    {
        y -= z;
        y -= q30_fz();
        z = 0;
        fakez = 0;
    }
    
    // 2.55/3.0 with the newer respawn points: upstream's set_respawn_point(false) keeps the
    // point only on safe ground; otherwise it stays where it was, on the screen he came from
    if(q30_new_respawn_points())
        q30_keep_respawn_point();
    else
    {
        entry_x = x;
        entry_y = y;
    }
    q30_try_sv_ladder();        // (2.55/3.0: onto a sideview ladder he scrolled in on)
    warpx   = -1;
    warpy   = -1;
    
    screenscrolling = false;
    
    if(destdmap != -1)
        currdmap = destdmap;
        
    //if Link is going from non-water to water, and we set his animation to "hopping" above, we must now
    //change it to swimming - since we have manually moved Link onto the first tile, the hopping code
    //will get confused and try to hop Link onto the next (possibly nonexistant) water tile in his current
    //direction. -DD
    
    if(nowinwater)
    {
        q30_set_swim();
        hopclk = 0xFF;
    }
    
    // NES behaviour: Fade to light after scrolling
    lighting(false, false); // No, we don't need to set naturaldark...
    
    homescr=currscr;
    q30_scroll_screens(-1, -1);
    init_dmap();
    putscr(scrollbuf,0,0,newscr);
    putscrdoors(scrollbuf,0,0,newscr);
    
    // Check for raft flags
    if((q30_version_rule(413) || lastaction==rafting)   // (2.55/3.0: only when he came rafting, qr_BROKEN_RAFT_SCROLL off)
       && action!=rafting && hopclk==0 && !toogam)
    {
        if(MAPFLAG(x,y)==mfRAFT||MAPCOMBOFLAG(x,y)==mfRAFT)
        {
            sfx(tmpscr->secretsfx);
            action=rafting, q30_raft_clk=0;
        }
        
        // Half a tile off?
        else if((dir==left || dir==right) && (MAPFLAG(x,y+8)==mfRAFT||MAPCOMBOFLAG(x,y+8)==mfRAFT))
        {
            sfx(tmpscr->secretsfx);
            action=rafting, q30_raft_clk=0;
        }
    }
    
    opendoors=0;
    markBmap(-1);
    
    // 2.55/3.0: a side the quest left with no dungeon door at all (dNONE, read here as a wall):
    // upstream's scrollscr only turns Link the scroll's way there, he takes no steps in
    std::map<long, byte>::const_iterator q30_dn = g_q30_door_none.find(long(currmap) * MAPSCRS + currscr);
    const bool q30_no_door = q30_active() && currscr < 128 && tmpscr->door[scrolldir^1] == dWALL
                             && q30_dn != g_q30_door_none.end() && ((q30_dn->second >> (scrolldir^1)) & 1);
    
    if(isdungeon() && q30_no_door)
        dir = scrolldir;
    else if(isdungeon())
    {
        switch(tmpscr->door[scrolldir^1])
        {
        case dOPEN:
        case dUNLOCKED:
        case dOPENBOSS:
            dir = scrolldir;
            
            if(action!=rafting)
                stepforward(diagonalMovement?11:12, false);
                
            break;
            
        case dSHUTTER:
        case d1WAYSHUTTER:
            dir = scrolldir;
            
            if(action!=rafting)
                stepforward(diagonalMovement?21:24, false);
                
            putdoor(scrollbuf,0,scrolldir^1,tmpscr->door[scrolldir^1]);
            opendoors=-4;
            sfx(WAV_DOOR);
            break;
            
        default:
            dir = scrolldir;
            
            if(action!=rafting)
                stepforward(diagonalMovement?21:24, false);
        }
    }
    
    if(action == scrolling)
        action = none;
        
    if(action != attacking)
    {
        charging = 0;
        tapping = false;
    }
    
    map_bkgsfx(true);
    
    if(newscr->flags2&fSECRET)
    {
        sfx(newscr->secretsfx);
    }
    
    playLevelMusic();
    
    newscr_clk = frame;
    activated_timed_warp=false;
    loadside = scrolldir^1;
    eventlog_mapflags();
    decorations.animate(); //continue to animate tall grass during scrolling

    // 2.55/3.0: the scripts run once more after the scroll with "Fix Scripts Running During
    // Scrolling", unless it changed the DMap (upstream)
    if(q30_scroll_fix && (destdmap < 0 || destdmap == q30_scroll_old_dmap))
        q30_run_scrolling_script(scrolldir, cx, sx, sy, end_frames, false, true);

    // 2.55/3.0: upstream's scrollscr ends with GAMEFLAG_RESET_GAME_LOOP unless
    // qr_SCROLLWARP_NO_RESET_FRAME (on before compat rules 44): the game loop starts the next frame
    // at once (game_loop), so Link takes his next step a frame sooner than 2.53's leftover frame
    if(q30_active() && !q30_compat_rule(412))
        q30_reset_game_frame = true;
}
