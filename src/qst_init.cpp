//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  qst_init.cpp
//
//  Loading a quest's cheat codes and init data.
//  (part of qst.cpp until X.18)
//
//--------------------------------------------------------

#include "qst_local.h"

int readcheatcodes(PACKFILE *f, zquestheader *Header, bool keepdata)
{
    int dummy;
    ZCHEATS tempzcheats;
    char temp_use_cheats=1;
    memset(&tempzcheats, 0, sizeof(tempzcheats));
    
    if(Header->zelda_version > 0x192)
    {
        //section version info
        if(!p_igetw(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        //al_trace("Cheats version %d\n", dummy);
        if(!p_igetw(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        //section size
        if(!p_igetl(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        //finally...  section data
        if(!p_getc(&temp_use_cheats,f,true))
        {
            return qe_invalid;
        }
    }
    
    if(Header->data_flags[ZQ_CHEATS2])
    {
        if(!p_igetl(&tempzcheats.flags,f,true))
        {
            return qe_invalid;
        }
        
        if(!pfread(&tempzcheats.codes, sizeof(tempzcheats.codes), f,true))
        {
            return qe_invalid;
        }
    }
    
    if(keepdata==true)
    {
        memcpy(&zcheats, &tempzcheats, sizeof(tempzcheats));
        Header->data_flags[ZQ_CHEATS2]=temp_use_cheats;
    }
    
    return 0;
}

int readinitdata(PACKFILE *f, zquestheader *Header, bool keepdata)
{
    int dummy;
    word s_version=0, s_cversion=0;
    byte padding;
    
    zinitdata temp_zinit;
    memset(&temp_zinit, 0, sizeof(zinitdata));
    
    
    // Legacy item properties (now integrated into itemdata)
    byte sword_hearts[4];
    byte beam_hearts[4];
    byte beam_percent=0;
    word beam_power[4];
    byte hookshot_length=99;
    byte hookshot_links=100;
    byte longshot_length=99;
    byte longshot_links=100;
    byte moving_fairy_hearts=3;
    byte moving_fairy_heart_percent=0;
    byte stationary_fairy_hearts=3;
    byte stationary_fairy_heart_percent=0;
    byte moving_fairy_magic=0;
    byte moving_fairy_magic_percent=0;
    byte stationary_fairy_magic=0;
    byte stationary_fairy_magic_percent=0;
    byte blue_potion_hearts=100;
    byte blue_potion_heart_percent=1;
    byte red_potion_hearts=100;
    byte red_potion_heart_percent=1;
    byte blue_potion_magic=100;
    byte blue_potion_magic_percent=1;
    byte red_potion_magic=100;
    byte red_potion_magic_percent=1;
    
    temp_zinit.subscreen_style=get_bit(quest_rules,qr_COOLSCROLL)?1:0;
    temp_zinit.max_rupees=255;
    temp_zinit.max_keys=255;
    temp_zinit.hcp_per_hc=4;
    temp_zinit.bomb_ratio=4;
    
    for(int i=0; i<MAXITEMS; i++)
    {
        temp_zinit.items[i]=false;
    }
    
    if(Header->zelda_version > 0x192)
    {
        //section version info
        if(!p_igetw(&s_version,f,true))
        {
            return qe_invalid;
        }
        
        //al_trace("Init data version %d\n", s_version);
        if(!p_igetw(&s_cversion,f,true))
        {
            return qe_invalid;
        }
        
        //section size
        if(!p_igetl(&dummy,f,true))
        {
            return qe_invalid;
        }
    }
    
    /* HIGHLY UNORTHODOX UPDATING THING, by L
     * This fixes quests made before revision 277 (such as the 'Lost Isle Build'),
     * where the speed of Pols Voice changed. It also coincided with V_INITDATA
     * changing from 13 to 14.
     */
    if(keepdata && s_version < 14)
        fixpolsvoice=true;
        
    /* End highly unorthodox updating thing */
    
    temp_zinit.ss_grid_x=8;
    temp_zinit.ss_grid_y=8;
    temp_zinit.ss_grid_xofs=0;
    temp_zinit.ss_grid_yofs=0;
    temp_zinit.ss_grid_color=8;
    temp_zinit.ss_bbox_1_color=15;
    temp_zinit.ss_bbox_2_color=7;
    temp_zinit.ss_flags=0;
    temp_zinit.gravity=16;
    temp_zinit.terminalv=320;
    temp_zinit.msg_speed=5;
    temp_zinit.transition_type=0;
    temp_zinit.jump_link_layer_threshold=255;
    
    if(s_version >= 15 && get_bit(deprecated_rules, 27)) // The short-lived rule, qr_JUMPLINKLAYER3
        temp_zinit.jump_link_layer_threshold=0;
        
    if(s_version >= 10)
    {
        char temp;
        
        //new-style items
        for(int j=0; j<256; j++)
        {
            if(!p_getc(&temp,f,true))
                return qe_invalid;
                
            temp_zinit.items[j] = (temp != 0);
        }
    }
    
    if((Header->zelda_version > 0x192)||((Header->zelda_version == 0x192)&&(Header->build>26)))
    {
        char temp;
        
        //finally...  section data
        if((Header->zelda_version > 0x192)||
                //new only
                ((Header->zelda_version == 0x192)&&(Header->build>173)))
        {
            //OLD-style items... sigh
            if(s_version < 10)
            {
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                temp_zinit.items[iRaft]=(temp != 0);
                
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                temp_zinit.items[iLadder]=(temp != 0);
                
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                temp_zinit.items[iBook]=(temp != 0);
                
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                temp_zinit.items[iMKey]=(temp!=0);
                
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                temp_zinit.items[iFlippers]=(temp != 0);
                
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                temp_zinit.items[iBoots]=(temp!=0);
            }
        }
        
        if(s_version < 10)
        {
            char tempring, tempsword, tempshield, tempwallet, tempbracelet, tempamulet, tempbow;
            
            if(!p_getc(&tempring,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempsword,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempshield,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempwallet,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempbracelet,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempamulet,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempbow,f,true))
            {
                return qe_invalid;
            }
            
            //old only
            if((Header->zelda_version == 0x192)&&(Header->build<174))
            {
                tempring=(tempring)?(1<<(tempring-1)):0;
                tempsword=(tempsword)?(1<<(tempsword-1)):0;
                tempshield=(tempshield)?(1<<(tempshield-1)):0;
                tempwallet=(tempwallet)?(1<<(tempwallet-1)):0;
                tempbracelet=(tempbracelet)?(1<<(tempbracelet-1)):0;
                tempamulet=(tempamulet)?(1<<(tempamulet-1)):0;
                tempbow=(tempbow)?(1<<(tempbow-1)):0;
            }
            
            //rings start at level 2... wtf
            //account for this -DD
            tempring <<= 1;
            addOldStyleFamily(&temp_zinit, itemsbuf, itype_ring, tempring);
            addOldStyleFamily(&temp_zinit, itemsbuf, itype_sword, tempsword);
            addOldStyleFamily(&temp_zinit, itemsbuf, itype_shield, tempshield);
            addOldStyleFamily(&temp_zinit, itemsbuf, itype_wallet, tempwallet);
            //bracelet ALSO starts at level 2 :-( -DD
            tempbracelet<<=1;
            addOldStyleFamily(&temp_zinit, itemsbuf, itype_bracelet, tempbracelet);
            addOldStyleFamily(&temp_zinit, itemsbuf, itype_amulet, tempamulet);
            addOldStyleFamily(&temp_zinit, itemsbuf, itype_bow, tempbow);
            
            //new only
            if((Header->zelda_version == 0x192)&&(Header->build>173))
            {
                for(int q=0; q<32; q++)
                {
                    if(!p_getc(&padding,f,true))
                    {
                        return qe_invalid;
                    }
                }
            }
            
            char tempcandle, tempboomerang, temparrow, tempwhistle;
            
            if(!p_getc(&tempcandle,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempboomerang,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&temparrow,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&temp,f,true))
            {
                return qe_invalid;
            }
            
            addOldStyleFamily(&temp_zinit, itemsbuf, itype_potion, temp);
            
            if(!p_getc(&tempwhistle,f,true))
            {
                return qe_invalid;
            }
            
            //old only
            if((Header->zelda_version == 0x192)&&(Header->build<174))
            {
                tempcandle=(tempcandle)?(1<<(tempcandle-1)):0;
                tempboomerang=(tempboomerang)?(1<<(tempboomerang-1)):0;
                temparrow=(temparrow)?(1<<(temparrow-1)):0;
                tempwhistle=(tempwhistle)?(1<<(tempwhistle-1)):0;
            }
            
            addOldStyleFamily(&temp_zinit, itemsbuf, itype_candle, tempcandle);
            addOldStyleFamily(&temp_zinit, itemsbuf, itype_brang, tempboomerang);
            addOldStyleFamily(&temp_zinit, itemsbuf, itype_arrow, temparrow);
            addOldStyleFamily(&temp_zinit, itemsbuf, itype_whistle, tempwhistle);
            //What about the potion...?
            
        }
        
        //Oh sure, stick these IN THE MIDDLE OF THE ITEMS, just to make me want
        //to jab out my eye...
        if(!p_getc(&temp_zinit.bombs,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_zinit.super_bombs,f,true))
        {
            return qe_invalid;
        }
        
        //Back to more OLD item code
        if(s_version < 10)
        {
            if((Header->zelda_version > 0x192)||
                    //new only
                    ((Header->zelda_version == 0x192)&&(Header->build>173)))
            {
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                addOldStyleFamily(&temp_zinit, itemsbuf, itype_wand, temp);
                
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                addOldStyleFamily(&temp_zinit, itemsbuf, itype_letter, temp);
                
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                addOldStyleFamily(&temp_zinit, itemsbuf, itype_lens, temp);
                
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                addOldStyleFamily(&temp_zinit, itemsbuf, itype_hookshot, temp);
                
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                addOldStyleFamily(&temp_zinit, itemsbuf, itype_bait, temp);
                
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                addOldStyleFamily(&temp_zinit, itemsbuf, itype_hammer, temp);
                
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                addOldStyleFamily(&temp_zinit, itemsbuf, itype_dinsfire, temp);
                
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                addOldStyleFamily(&temp_zinit, itemsbuf, itype_faroreswind, temp);
                
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                addOldStyleFamily(&temp_zinit, itemsbuf, itype_nayruslove, temp);
                
                if(!p_getc(&temp,f,true))
                {
                    return qe_invalid;
                }
                
                if(Header->zelda_version == 0x192)
                {
                    for(int q=0; q<32; q++)
                    {
                        if(!p_getc(&padding,f,true))
                        {
                            return qe_invalid;
                        }
                    }
                }
            }
        }
        
        //old only
        if((Header->zelda_version == 0x192)&&(Header->build<174))
        {
            byte equipment, items;                                //bit flags
            
            if(!p_getc(&equipment,f,true))
            {
                return qe_invalid;
            }
            
            temp_zinit.items[iRaft]=(get_bit(&equipment, idE_RAFT)!=0);
            temp_zinit.items[iLadder]=(get_bit(&equipment, idE_LADDER)!=0);
            temp_zinit.items[iBook]=(get_bit(&equipment, idE_BOOK)!=0);
            temp_zinit.items[iMKey]=(get_bit(&equipment, idE_KEY)!=0);
            temp_zinit.items[iFlippers]=(get_bit(&equipment, idE_FLIPPERS)!=0);
            temp_zinit.items[iBoots]=(get_bit(&equipment, idE_BOOTS)!=0);
            
            
            if(!p_getc(&items,f,true))
            {
                return qe_invalid;
            }
            
            temp_zinit.items[iWand]=(get_bit(&items, idI_WAND)!=0);
            temp_zinit.items[iLetter]=(get_bit(&items, idI_LETTER)!=0);
            temp_zinit.items[iLens]=(get_bit(&items, idI_LENS)!=0);
            temp_zinit.items[iHookshot]=(get_bit(&items, idI_HOOKSHOT)!=0);
            temp_zinit.items[iBait]=(get_bit(&items, idI_BAIT)!=0);
            temp_zinit.items[iHammer]=(get_bit(&items, idI_HAMMER)!=0);
        }
        
        if(!p_getc(&temp_zinit.hc,f,true))
        {
            return qe_invalid;
        }
        
        if(s_version < 14)
        {
            byte temphp;
            
            if(!p_getc(&temphp,f,true))
            {
                return qe_invalid;
            }
            
            temp_zinit.start_heart=temphp;
            
            if(!p_getc(&temphp,f,true))
            {
                return qe_invalid;
            }
            
            temp_zinit.cont_heart=temphp;
        }
        else
        {
            if(!p_igetw(&temp_zinit.start_heart,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&temp_zinit.cont_heart,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(!p_getc(&temp_zinit.hcp,f,true))
        {
            return qe_invalid;
        }
        
        if(s_version >= 14)
        {
            if(!p_getc(&temp_zinit.hcp_per_hc,f,true))
            {
                return qe_invalid;
            }
            
            if(s_version<16)  // July 2007
            {
                if(get_bit(quest_rules,qr_BRANGPICKUP+1))
                    temp_zinit.hcp_per_hc = 0xFF;
                    
                //Dispose of legacy rule
                set_bit(quest_rules,qr_BRANGPICKUP+1, 0);
            }
        }
        
        if(!p_getc(&temp_zinit.max_bombs,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_zinit.keys,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetw(&temp_zinit.rupies,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_zinit.triforce,f,true))
        {
            return qe_invalid;
        }
        
        if(s_version>12 || (Header->zelda_version == 0x211 && Header->build == 18))
        {
            for(int i=0; i<64; i++)
            {
                if(!p_getc(&temp_zinit.map[i],f,true))
                {
                    return qe_invalid;
                }
            }
            
            for(int i=0; i<64; i++)
            {
                if(!p_getc(&temp_zinit.compass[i],f,true))
                {
                    return qe_invalid;
                }
            }
        }
        else
        {
            for(int i=0; i<32; i++)
            {
                if(!p_getc(&temp_zinit.map[i],f,true))
                {
                    return qe_invalid;
                }
            }
            
            for(int i=0; i<32; i++)
            {
                if(!p_getc(&temp_zinit.compass[i],f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        if((Header->zelda_version > 0x192)||
                //new only
                ((Header->zelda_version == 0x192)&&(Header->build>173)))
        {
            if(s_version>12 || (Header->zelda_version == 0x211 && Header->build == 18))
            {
                for(int i=0; i<64; i++)
                {
                    if(!p_getc(&temp_zinit.boss_key[i],f,true))
                    {
                        return qe_invalid;
                    }
                }
            }
            else
            {
                for(int i=0; i<32; i++)
                {
                    if(!p_getc(&temp_zinit.boss_key[i],f,true))
                    {
                        return qe_invalid;
                    }
                }
            }
        }
        
        for(int i=0; i<16; i++)
        {
            if(!p_getc(&temp_zinit.misc[i],f,true))
            {
                return qe_invalid;
            }
        }
        
        if(s_version < 15) for(int i=0; i<4; i++)
            {
                if(!p_getc(&sword_hearts[i],f,true))
                {
                    return qe_invalid;
                }
            }
            
        if(!p_getc(&temp_zinit.last_map,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_zinit.last_screen,f,true))
        {
            return qe_invalid;
        }
        
        if(s_version < 14)
        {
            byte tempmp;
            
            if(!p_getc(&tempmp,f,true))
            {
                return qe_invalid;
            }
            
            temp_zinit.max_magic=tempmp;
            
            if(!p_getc(&tempmp,f,true))
            {
                return qe_invalid;
            }
            
            temp_zinit.magic=tempmp;
        }
        else
        {
            if(!p_igetw(&temp_zinit.max_magic,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&temp_zinit.magic,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(s_version < 15)
        {
            if(s_version < 12)
            {
                temp_zinit.max_magic*=MAGICPERBLOCK;
                temp_zinit.magic*=MAGICPERBLOCK;
            }
            
            for(int i=0; i<4; i++)
            {
                if(!p_getc(&beam_hearts[i],f,true))
                {
                    return qe_invalid;
                }
            }
            
            if(!p_getc(&beam_percent,f,true))
            {
                return qe_invalid;
            }
        }
        else
        {
            if(!p_getc(&temp_zinit.bomb_ratio,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(s_version < 15)
        {
            byte tempbp;
            
            for(int i=0; i<4; i++)
            {
                if(!(s_version < 14 ? p_getc(&tempbp,f,true) : p_igetw(&tempbp,f,true)))
                {
                    return qe_invalid;
                }
                
                beam_power[i]=tempbp;
            }
            
            if(!p_getc(&hookshot_links,f,true))
            {
                return qe_invalid;
            }
            
            if(s_version>6)
            {
                if(!p_getc(&hookshot_length,f,true))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&longshot_links,f,true))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&longshot_length,f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        if(!p_getc(&temp_zinit.msg_more_x,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_zinit.msg_more_y,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_zinit.subscreen,f,true))
        {
            return qe_invalid;
        }
        
        //old only
        if((Header->zelda_version == 0x192)&&(Header->build<174))
        {
            for(int i=0; i<32; i++)
            {
                if(!p_getc(&temp_zinit.boss_key[i],f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        if((Header->zelda_version > 0x192)||((Header->zelda_version == 0x192)&&(Header->build>173)))  //new only
        {
            if(s_version <= 10)
            {
                byte tempbyte;
                
                if(!p_getc(&tempbyte,f,true))
                {
                    return qe_invalid;
                }
                
                temp_zinit.start_dmap = (word)tempbyte;
            }
            else
            {
                if(!p_igetw(&temp_zinit.start_dmap,f,true))
                {
                    return qe_invalid;
                }
            }
            
            if(!p_getc(&temp_zinit.linkanimationstyle,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(s_version>1)
        {
            if(!p_getc(&temp_zinit.arrows,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&temp_zinit.max_arrows,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(s_version>2)
        {
            if(s_version <= 10)
            {
                for(int i=0; i<OLDMAXLEVELS; i++)
                {
                    if(!p_getc(&(temp_zinit.level_keys[i]),f,true))
                    {
                        return qe_invalid;
                    }
                }
            }
            else
            {
                for(int i=0; i<MAXLEVELS; i++)
                {
                    if(!p_getc(&(temp_zinit.level_keys[i]),f,true))
                    {
                        return qe_invalid;
                    }
                }
            }
        }
        
        if(s_version>3)
        {
            if(!p_igetw(&temp_zinit.ss_grid_x,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&temp_zinit.ss_grid_y,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&temp_zinit.ss_grid_xofs,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&temp_zinit.ss_grid_yofs,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&temp_zinit.ss_grid_color,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&temp_zinit.ss_bbox_1_color,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&temp_zinit.ss_bbox_2_color,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&temp_zinit.ss_flags,f,true))
            {
                return qe_invalid;
            }
            
            temp_zinit.ss_grid_x=zc_max(temp_zinit.ss_grid_x,1);
            temp_zinit.ss_grid_y=zc_max(temp_zinit.ss_grid_y,1);
        }
        
        if(s_version>4 && s_version<15)
        {
            if(!p_getc(&moving_fairy_hearts,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&moving_fairy_heart_percent,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(s_version>5 && s_version < 10)
        {
            if(!p_getc(&temp,f,true))
            {
                return qe_invalid;
            }
            
            addOldStyleFamily(&temp_zinit, itemsbuf, itype_quiver, temp);
        }
        
        if(s_version>6 && s_version<15)
        {
            if(!p_getc(&stationary_fairy_hearts,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&stationary_fairy_heart_percent,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&moving_fairy_magic,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&moving_fairy_magic_percent,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&stationary_fairy_magic,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&stationary_fairy_magic_percent,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&blue_potion_hearts,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&blue_potion_heart_percent,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&red_potion_hearts,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&red_potion_heart_percent,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&blue_potion_magic,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&blue_potion_magic_percent,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&red_potion_magic,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&red_potion_magic_percent,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(s_version>6)
        {
            if(!p_getc(&temp_zinit.subscreen_style,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(s_version>7)
        {
            if(!p_getc(&temp_zinit.usecustomsfx,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(s_version>8)
        {
            if(!p_igetw(&temp_zinit.max_rupees,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&temp_zinit.max_keys,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(s_version>16)
        {
            if(!p_getc(&temp_zinit.gravity,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&temp_zinit.terminalv,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&temp_zinit.msg_speed,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&temp_zinit.transition_type,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&temp_zinit.jump_link_layer_threshold,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(s_version>17)
        {
            if(!p_getc(&temp_zinit.msg_more_is_offset,f,true))
            {
                return qe_invalid;
            }
        }
        
        //old only
        if((Header->zelda_version == 0x192)&&(Header->build<174))
        {
            byte items2;
            
            if(!p_getc(&items2,f,true))
            {
                return qe_invalid;
            }
            
            temp_zinit.items[iDinsFire]=(get_bit(&items2, idI_DFIRE)!=0);
            temp_zinit.items[iFaroresWind]=(get_bit(&items2, idI_FWIND)!=0);
            temp_zinit.items[iNayrusLove]=(get_bit(&items2, idI_NLOVE)!=0);
        }
        
        if(Header->zelda_version < 0x193)
        {
            for(int q=0; q<96; q++)
            {
                if(!p_getc(&padding,f,true))
                {
                    return qe_invalid;
                }
            }
            
            //new only
            if((Header->zelda_version == 0x192)&&(Header->build>173))
            {
                if(!p_getc(&padding,f,true))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&padding,f,true))
                {
                    return qe_invalid;
                }
            }
        }
    }
    
    if((Header->zelda_version < 0x211)||((Header->zelda_version == 0x211)&&(Header->build<15)))
    {
        //temp_zinit.shield=i_smallshield;
        int sshieldid = getItemID(itemsbuf, itype_shield, i_smallshield);
        
        if(sshieldid != -1)
            temp_zinit.items[sshieldid] = true;
    }
    
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<27)))
    {
        temp_zinit.hc=3;
        temp_zinit.start_heart=3;
        temp_zinit.cont_heart=3;
        temp_zinit.max_bombs=8;
    }
    
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<50)))
    {
        sword_hearts[0]=0;
        sword_hearts[1]=5;
        sword_hearts[2]=12;
        sword_hearts[3]=21;
    }
    
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<51)))
    {
        temp_zinit.last_map=0;
        temp_zinit.last_screen=0;
    }
    
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<68)))
    {
        temp_zinit.max_magic=0;
        temp_zinit.magic=0;
        set_bit(temp_zinit.misc,idM_DOUBLEMAGIC,0);
    }
    
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<129)))
    {
    
        for(int x=0; x<4; x++)
        {
            beam_hearts[x]=100;
        }
        
        for(int i=0; i<idBP_MAX; i++)
        {
            set_bit(&beam_percent,i,!get_bit(quest_rules,qr_LENSHINTS+i));
            set_bit(quest_rules,qr_LENSHINTS+i,0);
        }
        
        for(int x=0; x<4; x++)
        {
            beam_power[x]=get_bit(quest_rules,qr_HIDECARRIEDITEMS)?50:100;
        }
        
        set_bit(quest_rules,qr_HIDECARRIEDITEMS,0);
        hookshot_links=100;
        temp_zinit.msg_more_x=224;
        temp_zinit.msg_more_y=64;
    }
    
    // Okay,  let's put these legacy values into itemsbuf.
    if(s_version < 15) for(int i=0; i<MAXITEMS; i++)
        {
            switch(i)
            {
            case iFairyStill:
                itemsbuf[i].misc1 = stationary_fairy_hearts;
                itemsbuf[i].misc2 = stationary_fairy_magic;
                itemsbuf[i].misc3 = 0;
                itemsbuf[i].flags |= stationary_fairy_heart_percent ? ITEM_FLAG1 : 0;
                itemsbuf[i].flags |= stationary_fairy_magic_percent ? ITEM_FLAG2 : 0;
                break;
                
            case iFairyMoving:
                itemsbuf[i].misc1 = moving_fairy_hearts;
                itemsbuf[i].misc2 = moving_fairy_magic;
                itemsbuf[i].misc3 = 50;
                itemsbuf[i].flags |= moving_fairy_heart_percent ? ITEM_FLAG1 : 0;
                itemsbuf[i].flags |= moving_fairy_magic_percent ? ITEM_FLAG2 : 0;
                break;
                
            case iRPotion:
                itemsbuf[i].misc1 = red_potion_hearts;
                itemsbuf[i].misc2 = red_potion_magic;
                itemsbuf[i].flags |= red_potion_heart_percent ? ITEM_FLAG1 : 0;
                itemsbuf[i].flags |= red_potion_magic_percent ? ITEM_FLAG2 : 0;
                break;
                
            case iBPotion:
                itemsbuf[i].misc1 = blue_potion_hearts;
                itemsbuf[i].misc2 = blue_potion_magic;
                itemsbuf[i].flags |= blue_potion_heart_percent ? ITEM_FLAG1 : 0;
                itemsbuf[i].flags |= blue_potion_magic_percent ? ITEM_FLAG2 : 0;
                break;
                
            case iSword:
                itemsbuf[i].pickup_hearts = sword_hearts[0];
                itemsbuf[i].misc1 = beam_hearts[0];
                itemsbuf[i].misc2 = beam_power[0];
                // It seems that ITEM_FLAG1 was already added by reset_itembuf()...
                itemsbuf[i].flags &= (!get_bit(&beam_percent,0)) ? ~ITEM_FLAG1 : ~0;
                break;
                
            case iWSword:
                itemsbuf[i].pickup_hearts = sword_hearts[1];
                itemsbuf[i].misc1 = beam_hearts[1];
                itemsbuf[i].misc2 = beam_power[1];
                itemsbuf[i].flags &= (!get_bit(&beam_percent,1)) ? ~ITEM_FLAG1 : ~0;
                break;
                
            case iMSword:
                itemsbuf[i].pickup_hearts = sword_hearts[2];
                itemsbuf[i].misc1 = beam_hearts[2];
                itemsbuf[i].misc2 = beam_power[2];
                itemsbuf[i].flags &= (!get_bit(&beam_percent,2)) ? ~ITEM_FLAG1 : ~0;
                break;
                
            case iXSword:
                itemsbuf[i].pickup_hearts = sword_hearts[3];
                itemsbuf[i].misc1 = beam_hearts[3];
                itemsbuf[i].misc2 = beam_power[3];
                itemsbuf[i].flags &= (!get_bit(&beam_percent,3)) ? ~ITEM_FLAG1 : ~0;
                break;
                
            case iHookshot:
                itemsbuf[i].misc1 = hookshot_length;
                itemsbuf[i].misc2 = hookshot_links;
                break;
                
            case iLongshot:
                itemsbuf[i].misc1 = longshot_length;
                itemsbuf[i].misc2 = longshot_links;
                break;
            }
        }
        
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<168)))
    {
        //was new subscreen rule
        temp_zinit.subscreen=get_bit(quest_rules,qr_FREEFORM)?1:0;
        set_bit(quest_rules,qr_FREEFORM,0);
    }
    
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<185)))
    {
        temp_zinit.start_dmap=0;
    }
    
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<186)))
    {
        temp_zinit.linkanimationstyle=get_bit(quest_rules,qr_BSZELDA)?1:0;
    }
    
    // The old "999 Rupies" rule (1.9x, 2.10) only raised the wallet to 999; the
    // starting rupees stay as the quest set them.
    if(s_version < 16 && get_bit(deprecated_rules, qr_COOLSCROLL+1))
    {
        //addOldStyleFamily(&temp_zinit, itemsbuf, itype_wallet, 4);   //is this needed?
        temp_zinit.max_rupees=999;
    }
    
    if(Header->zelda_version < 0x190) //1.84 bugfix. -Z
    {
	temp_zinit.items[iBombBag] = true;
	temp_zinit.max_bombs = 8; //for loading into ZQuest
    }
    if(keepdata==true)
    {
        memcpy(&zinit, &temp_zinit, sizeof(zinitdata));
        
        if(zinit.linkanimationstyle==las_zelda3slow)
        {
            link_animation_speed=2;
        }
        else
        {
            link_animation_speed=1;
        }
    }
    
    return 0;
}
