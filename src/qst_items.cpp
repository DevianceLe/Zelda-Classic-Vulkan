//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  qst_items.cpp
//
//  Loading a quest's items, weapon sprites and item drop sets.
//  (part of qst.cpp until X.18)
//
//--------------------------------------------------------

#include "qst_local.h"

int readitems(PACKFILE *f, word version, word build, bool keepdata, bool zgpmode)
{
    byte padding;
    int  dummy;
    word items_to_read=MAXITEMS;
    itemdata tempitem;
    word s_version=0, s_cversion=0;
    word dummy_word;
    
    if(version < 0x186)
    {
        items_to_read=64;
    }
    
    if(version > 0x192)
    {
        items_to_read=0;
        
        //section version info
        if(!p_igetw(&s_version,f,true))
        {
            return qe_invalid;
        }
        
        //al_trace("Items version %d\n", s_version);
        if(!p_igetw(&s_cversion,f,true))
        {
            return qe_invalid;
        }
        
        //section size
        if(!p_igetl(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        //finally...  section data
        if(!p_igetw(&items_to_read,f,true))
        {
            return qe_invalid;
        }
    }
    
    if(s_version>1)
    {
        for(int i=0; i<items_to_read; i++)
        {
            char tempname[64];
            
            if(!pfread(tempname, 64, f, keepdata))
            {
                return qe_invalid;
            }
            
            if(keepdata)
            {
                strcpy(item_string[i], tempname);
            }
        }
    }
    else
    {
        if(keepdata)
        {
            for(int i=0; i<ITEMCNT; i++)
            {
                reset_itemname(i);
            }
        }
    }
    
    if(keepdata)
    {
        for(int i=0; i<MAXITEMS; i++)
        {
            memset(&itemsbuf[i], 0, sizeof(itemdata));
            itemsbuf[i].power=itemsbuf[i].flags=itemsbuf[i].wpn=itemsbuf[i].wpn2=itemsbuf[i].wpn3=
                                                    itemsbuf[i].wpn4=itemsbuf[i].pickup_hearts=itemsbuf[i].misc1=
                                                            itemsbuf[i].misc2=itemsbuf[i].magic=tempitem.usesound=0;
            itemsbuf[i].count=-1;
            itemsbuf[i].playsound=WAV_SCALE;
            reset_itembuf(&itemsbuf[i],i);
        }
    }
    
    for(int i=0; i<items_to_read; i++)
    {
        memset(&tempitem, 0, sizeof(itemdata));
        reset_itembuf(&tempitem,i);
        
        if(!p_igetw_tile(&tempitem.tile,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempitem.misc,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempitem.csets,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempitem.frames,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempitem.speed,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempitem.delay,f,true))
        {
            return qe_invalid;
        }
        
        if(version < 0x193)
        {
            if(!p_getc(&padding,f,true))
            {
                return qe_invalid;
            }
            
            if((version < 0x192)||((version == 0x192)&&(build<186)))
            {
                switch(i)
                {
                case iShield:
                    tempitem.ltm=get_bit(quest_rules,qr_BSZELDA)?-12:10;
                    break;
                    
                case iMShield:
                    tempitem.ltm=get_bit(quest_rules,qr_BSZELDA)?-6:-10;
                    break;
                    
                default:
                    tempitem.ltm=0;
                    break;
                }
                
                tempitem.count=-1;
                tempitem.flags=tempitem.wpn=tempitem.wpn2=tempitem.wpn3=tempitem.wpn3=tempitem.pickup_hearts=
                                                tempitem.misc1=tempitem.misc2=tempitem.usesound=0;
                tempitem.family=0xFF;
                tempitem.playsound=WAV_SCALE;
                reset_itembuf(&tempitem,i);
                
                if(keepdata==true)
                {
                    memcpy(&itemsbuf[i], &tempitem, sizeof(itemdata));
                }
                
                continue;
            }
        }
        
        if(!p_igetl(&tempitem.ltm,f,true))
        {
            return qe_invalid;
        }
        
        if(version < 0x193)
        {
            for(int q=0; q<12; q++)
            {
                if(!p_getc(&padding,f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        if(s_version>1)
        {
            if(!p_getc(&tempitem.family,f,true))
            {
                return qe_invalid;
            }
            
            if(s_version < 16)
                if(tempitem.family == 0xFF)
                    tempitem.family = itype_misc;
                    
            if(!p_getc(&tempitem.fam_type,f,true))
            {
                return qe_invalid;
            }
            
            if(s_version>5)
            {
                if(!p_getc(&tempitem.power,f,true))
                {
                    return qe_invalid;
                }
                
                if(!p_igetw(&tempitem.flags,f,true))
                {
                    return qe_invalid;
                }
            }
            else
            {
                //tempitem.power = tempitem.fam_type;
                char tempchar;
                
                if(!p_getc(&tempchar,f,true))
                {
                    return qe_invalid;
                }
                
                tempitem.flags |= (tempchar ? ITEM_GAMEDATA : 0);
            }
            
            if(!p_igetw(&tempitem.script,f,true))
            {
                return qe_invalid;
            }
            
            if(s_version<=3)
            {
                if(tempitem.script > NUMSCRIPTITEM)
                {
                    tempitem.script = 0;
                }
            }
            
            if(!p_getc(&tempitem.count,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&tempitem.amount,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&tempitem.collect_script,f,true))
            {
                return qe_invalid;
            }
            
            if(s_version<=3)
            {
                if(tempitem.collect_script > NUMSCRIPTITEM)
                {
                    tempitem.collect_script = 0;
                }
            }
            
            if(!p_igetw(&tempitem.setmax,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&tempitem.max,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempitem.playsound,f,true))
            {
                return qe_invalid;
            }
            
            for(int j=0; j<8; j++)
            {
                if(!p_igetl(&tempitem.initiald[j],f,true))
                {
                    return qe_invalid;
                }
            }
            
            for(int j=0; j<2; j++)
            {
                if(!p_getc(&tempitem.initiala[j],f,true))
                {
                    return qe_invalid;
                }
            }
            
            if(s_version>4)
            {
                if(s_version>5)
                {
                    if(!p_getc(&tempitem.wpn,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_getc(&tempitem.wpn2,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_getc(&tempitem.wpn3,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_getc(&tempitem.wpn4,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(s_version>=15)
                    {
                        if(!p_getc(&tempitem.wpn5,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        if(!p_getc(&tempitem.wpn6,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        if(!p_getc(&tempitem.wpn7,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        if(!p_getc(&tempitem.wpn8,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        if(!p_getc(&tempitem.wpn9,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        if(!p_getc(&tempitem.wpn10,f,true))
                        {
                            return qe_invalid;
                        }
                    }
                    
                    if(!p_getc(&tempitem.pickup_hearts,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(s_version<15)
                    {
                        if(!p_igetw(&dummy_word,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        tempitem.misc1=dummy_word;
                        
                        if(!p_igetw(&dummy_word,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        tempitem.misc2=dummy_word;
                    }
                    else
                    {
                        if(!p_igetl(&tempitem.misc1,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        if(!p_igetl(&tempitem.misc2,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        // Version 24: shICE -> shSCRIPT; previously, all shields could block script weapons
                        if(s_version<24)
                        {
                            if(tempitem.family==itype_shield)
                            {
                                tempitem.misc1|=shSCRIPT;
                            }
                        }
                    }
                    
                    if(!p_getc(&tempitem.magic,f,true))
                    {
                        return qe_invalid;
                    }
                }
                else
                {
                    char tempchar;
                    
                    if(!p_getc(&tempchar,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    tempitem.flags |= (tempchar ? ITEM_EDIBLE : 0);
                }
                
                // June 2007: more misc. attributes
                if(s_version>=12)
                {
                    if(s_version<15)
                    {
                        if(!p_igetw(&dummy_word,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        tempitem.misc3=dummy_word;
                        
                        if(!p_igetw(&dummy_word,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        tempitem.misc4=dummy_word;
                    }
                    else
                    {
                        if(!p_igetl(&tempitem.misc3,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        if(!p_igetl(&tempitem.misc4,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        if(!p_igetl(&tempitem.misc5,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        if(!p_igetl(&tempitem.misc6,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        if(!p_igetl(&tempitem.misc7,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        if(!p_igetl(&tempitem.misc8,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        if(!p_igetl(&tempitem.misc9,f,true))
                        {
                            return qe_invalid;
                        }
                        
                        if(!p_igetl(&tempitem.misc10,f,true))
                        {
                            return qe_invalid;
                        }
                    }
                    
                    if(!p_getc(&tempitem.usesound,f,true))
                    {
                        return qe_invalid;
                    }
                }
            }
        }
        else
        {
            tempitem.count=-1;
            tempitem.family=itype_misc;
            tempitem.flags=tempitem.wpn=tempitem.wpn2=tempitem.wpn3=tempitem.wpn3=tempitem.pickup_hearts=tempitem.misc1=tempitem.misc2=tempitem.usesound=0;
            tempitem.playsound=WAV_SCALE;
            reset_itembuf(&tempitem,i);
        }
        
        if(keepdata==true)
        {
            memcpy(&itemsbuf[i], &tempitem, sizeof(itemdata));
        }
        else if(zgpmode)
        {
            itemsbuf[i].tile=tempitem.tile;
            itemsbuf[i].misc=tempitem.misc;
            itemsbuf[i].csets=tempitem.csets;
            itemsbuf[i].frames=tempitem.frames;
            itemsbuf[i].speed=tempitem.speed;
            itemsbuf[i].delay=tempitem.delay;
            itemsbuf[i].ltm=tempitem.ltm;
        }
    }
    
    //////////////////////////////////////////////////////
    // Now do any updates because of new item additions
    // (These can't be done above because items_to_read
    // might be too low.)
    //////////////////////////////////////////////////////
    if(keepdata==true)
    {
        for(int i=0; i<MAXITEMS; i++)
        {
            memcpy(&tempitem, &itemsbuf[i], sizeof(itemdata));
            
            //Account for older quests that didn't have an actual item for the used letter
            if(s_version < 2 && i==iLetterUsed)
            {
                reset_itembuf(&tempitem, iLetterUsed);
                strcpy(item_string[i],old_item_string[i]);
                tempitem.tile = itemsbuf[iLetter].tile;
                tempitem.csets = itemsbuf[iLetter].csets;
                tempitem.misc = itemsbuf[iLetter].misc;
                tempitem.frames = itemsbuf[iLetter].frames;
                tempitem.speed = itemsbuf[iLetter].speed;
                tempitem.ltm = itemsbuf[iLetter].ltm;
            }

            // 1.9x stopped heart containers at 16 hearts unless the 24-heart rule (old bit 12) was on.
            if(version < 0x193 && i==iHeartC && !get_bit(deprecated_rules, 12))
                tempitem.max = 16*HP_PER_HEART;

            if(s_version < 3)
            {
                switch(i)
                {
                case iRocsFeather:
                case iHoverBoots:
                case iSpinScroll:
                case iL2SpinScroll:
                case iCrossScroll:
                case iQuakeScroll:
                case iL2QuakeScroll:
                case iWhispRing:
                case iL2WhispRing:
                case iChargeRing:
                case iL2ChargeRing:
                case iPerilScroll:
                case iWalletL3:
                case iQuiverL4:
                case iBombBagL4:
                case iBracelet:
                case iL2Bracelet:
                case iOldGlove:
                case iL2Ladder:
                case iWealthMedal:
                case iL2WealthMedal:
                case iL3WealthMedal:
                    reset_itembuf(&tempitem, i);
                    strcpy(item_string[i],old_item_string[i]);
                    break;
                    
                case iSShield:
                    reset_itembuf(&tempitem, i);
                    strcpy(item_string[i],old_item_string[i]);
                    strcpy(item_string[iShield],old_item_string[iShield]);
                    strcpy(item_string[iMShield],old_item_string[iMShield]);
                    break;
                }
            }
            
            if(s_version < 5)
            {
                switch(i)
                {
                case iHeartRing:
                case iL2HeartRing:
                case iL3HeartRing:
                case iMagicRing:
                case iL2MagicRing:
                case iL3MagicRing:
                case iL4MagicRing:
                    reset_itembuf(&tempitem, i);
                    strcpy(item_string[i],old_item_string[i]);
                    break;
                }
            }
            
            if(s_version < 6)  // April 2007: Advanced item editing capabilities.
            {
                if(i!=iBPotion && i!=iRPotion)
                    tempitem.flags |= get_bit(deprecated_rules,32) ? ITEM_KEEPOLD : 0;
                    
                switch(i)
                {
                case iTriforce:
                    tempitem.fam_type=1;
                    break;
                    
                case iBigTri:
                    tempitem.fam_type=0;
                    break;
                    
                case iBombs:
                    tempitem.fam_type=i_bomb;
                    tempitem.power=4;
                    tempitem.wpn=wBOMB;
                    tempitem.wpn2=wBOOM;
                    tempitem.misc1 = 50;
                    
                    if(get_bit(deprecated_rules,116)) tempitem.misc1 = 200;  //qr_SLOWBOMBFUSES
                    
                    break;
                    
                case iSBomb:
                    tempitem.fam_type=i_sbomb;
                    tempitem.power=16;
                    tempitem.wpn=wSBOMB;
                    tempitem.wpn2=wSBOOM;
                    tempitem.misc1 = 50;
                    
                    if(get_bit(deprecated_rules,116)) tempitem.misc1 = 400;  //qr_SLOWBOMBFUSES
                    
                    break;
                    
                case iBook:
                    if(get_bit(deprecated_rules, 113))
                        tempitem.wpn = wFIREMAGIC; //qr_FIREMAGICSPRITE
                        
                    break;
                    
                case iSArrow:
                    tempitem.wpn2 = get_bit(deprecated_rules,27) ? wSSPARKLE : 0; //qr_SASPARKLES
                    tempitem.power=4;
                    tempitem.flags|=ITEM_GAMEDATA;
                    tempitem.wpn=wSARROW;
                    break;
                    
                case iGArrow:
                    tempitem.wpn2 = get_bit(deprecated_rules,28) ? wGSPARKLE : 0; //qr_GASPARKLES
                    tempitem.power=8;
                    tempitem.flags|=(ITEM_GAMEDATA|ITEM_FLAG1);
                    tempitem.wpn=wGARROW;
                    break;
                    
                case iBrang:
                    tempitem.power=0;
                    tempitem.wpn=wBRANG;
                    tempitem.misc1=36;
                    break;
                    
                case iMBrang:
                    tempitem.wpn2 = get_bit(deprecated_rules,29) ? wMSPARKLE : 0; //qr_MBSPARKLES
                    tempitem.power=0;
                    tempitem.wpn=wMBRANG;
                    break;
                    
                case iFBrang:
                    tempitem.wpn3 = get_bit(deprecated_rules,30) ? wFSPARKLE : 0; //qr_FBSPARKLES
                    tempitem.power=2;
                    tempitem.wpn=wFBRANG;
                    break;
                    
                case iBoots:
                    tempitem.magic = get_bit(deprecated_rules,51) ? 1 : 0;
                    tempitem.power=7;
                    break;
                    
                case iWand:
                    tempitem.magic = get_bit(deprecated_rules,49) ? 8 : 0;
                    tempitem.power=2;
                    tempitem.wpn=wWAND;
                    tempitem.wpn3=wMAGIC;
                    break;
                    
                case iBCandle:
                    tempitem.magic = get_bit(deprecated_rules,50) ? 4 : 0;
                    tempitem.power=1;
                    tempitem.flags|=(ITEM_GAMEDATA|ITEM_FLAG1);
                    tempitem.wpn3=wFIRE;
                    break;
                    
                case iRCandle:
                    tempitem.magic = get_bit(deprecated_rules,50) ? 4 : 0;
                    tempitem.power=1;
                    tempitem.wpn3=wFIRE;
                    break;
                    
                case iSword:
                    tempitem.power=1;
                    tempitem.flags|= ITEM_FLAG4 |ITEM_FLAG2;
                    tempitem.wpn=tempitem.wpn3=wSWORD;
                    tempitem.wpn2=wSWORDSLASH;
                    break;
                    
                case iWSword:
                    tempitem.power=2;
                    tempitem.flags|= ITEM_FLAG4 |ITEM_FLAG2;
                    tempitem.wpn=tempitem.wpn3=wWSWORD;
                    tempitem.wpn2=wWSWORDSLASH;
                    break;
                    
                case iMSword:
                    tempitem.power=4;
                    tempitem.flags|= ITEM_FLAG4 |ITEM_FLAG2;
                    tempitem.wpn=tempitem.wpn3=wMSWORD;
                    tempitem.wpn2=wMSWORDSLASH;
                    break;
                    
                case iXSword:
                    tempitem.power=8;
                    tempitem.flags|= ITEM_FLAG4 |ITEM_FLAG2;
                    tempitem.wpn=tempitem.wpn3=wXSWORD;
                    tempitem.wpn2=wXSWORDSLASH;
                    break;
                    
                case iNayrusLove:
                    tempitem.flags |= get_bit(deprecated_rules,76) ? ITEM_FLAG1 : 0;
                    tempitem.flags |= get_bit(deprecated_rules,75) ? ITEM_FLAG2 : 0;
                    tempitem.wpn=wNAYRUSLOVE1A;
                    tempitem.wpn2=wNAYRUSLOVE1B;
                    tempitem.wpn3=wNAYRUSLOVES1A;
                    tempitem.wpn4=wNAYRUSLOVES1B;
                    tempitem.wpn6=wNAYRUSLOVE2A;
                    tempitem.wpn7=wNAYRUSLOVE2B;
                    tempitem.wpn8=wNAYRUSLOVES2A;
                    tempitem.wpn9=wNAYRUSLOVES2B;
                    tempitem.wpn5 = iwNayrusLoveShieldFront;
                    tempitem.wpn10 = iwNayrusLoveShieldBack;
                    tempitem.misc1=512;
                    tempitem.magic=64;
                    break;
                    
                case iLens:
                    tempitem.misc1=60;
                    tempitem.flags |= get_bit(quest_rules,qr_ENABLEMAGIC) ? 0 : ITEM_RUPEE_MAGIC;
                    tempitem.magic = get_bit(quest_rules,qr_ENABLEMAGIC) ? 2 : 1;
                    break;
                    
                case iArrow:
                    tempitem.power=2;
                    tempitem.wpn=wARROW;
                    break;
                    
                case iHoverBoots:
                    tempitem.misc1=45;
                    tempitem.wpn=iwHover;
                    break;
                    
                case iDinsFire:
                    tempitem.power=8;
                    tempitem.wpn=wDINSFIRE1A;
                    tempitem.wpn2=wDINSFIRE1B;
                    tempitem.wpn3=wDINSFIRES1A;
                    tempitem.wpn4=wDINSFIRES1B;
                    tempitem.misc1 = 32;
                    tempitem.misc2 = 200;
                    tempitem.magic=32;
                    break;
                    
                case iFaroresWind:
                    tempitem.magic=32;
                    break;
                    
                case iHookshot:
                    tempitem.power=0;
                    tempitem.flags&=~ITEM_FLAG1;
                    tempitem.wpn=wHSHEAD;
                    tempitem.wpn2=wHSCHAIN_H;
                    tempitem.wpn4=wHSHANDLE;
                    tempitem.wpn3=wHSCHAIN_V;
                    tempitem.misc1=50;
                    tempitem.misc2=100;
                    break;
                    
                case iLongshot:
                    tempitem.power=0;
                    tempitem.flags&=~ITEM_FLAG1;
                    tempitem.wpn=wLSHEAD;
                    tempitem.wpn2=wLSCHAIN_H;
                    tempitem.wpn4=wLSHANDLE;
                    tempitem.wpn3=wLSCHAIN_V;
                    tempitem.misc1=99;
                    tempitem.misc2=100;
                    break;
                    
                case iHammer:
                    tempitem.power=4;
                    tempitem.wpn=wHAMMER;
                    tempitem.wpn2=iwHammerSmack;
                    break;
                    
                case iCByrna:
                    tempitem.power=1;
                    tempitem.wpn=wCBYRNA;
                    tempitem.wpn2=wCBYRNASLASH;
                    tempitem.wpn3=wCBYRNAORB;
                    tempitem.misc1=4;
                    tempitem.misc2=16;
                    tempitem.misc3=1;
                    tempitem.magic=1;
                    break;
                    
                case iWhistle:
                    tempitem.wpn=wWIND;
                    tempitem.misc1=3;
                    tempitem.flags|=ITEM_FLAG1;
                    break;
                    
                case iBRing:
                    tempitem.power=2;
                    tempitem.misc1=spBLUE;
                    break;
                    
                case iRRing:
                    tempitem.power=4;
                    tempitem.misc1=spRED;
                    break;
                    
                case iGRing:
                    tempitem.power=8;
                    tempitem.misc1=spGOLD;
                    break;
                    
                case iSpinScroll:
                    tempitem.power = 2;
                    tempitem.misc1 = 1;
                    break;
                    
                case iL2SpinScroll:
                    tempitem.family=itype_spinscroll2;
                    tempitem.fam_type=1;
                    tempitem.magic=8;
                    tempitem.power=2;
                    tempitem.misc1 = 20;
                    break;
                    
                case iQuakeScroll:
                    tempitem.misc1=0x10;
                    tempitem.misc2=64;
                    break;
                    
                case iL2QuakeScroll:
                    tempitem.family=itype_quakescroll2;
                    tempitem.fam_type=1;
                    tempitem.power = 2;
                    tempitem.misc1=0x20;
                    tempitem.misc2=192;
                    tempitem.magic=8;
                    break;
                    
                case iChargeRing:
                    tempitem.misc1=64;
                    tempitem.misc2=128;
                    break;
                    
                case iL2ChargeRing:
                    tempitem.misc1=32;
                    tempitem.misc2=64;
                    break;
                    
                case iOldGlove:
                    tempitem.flags |= ITEM_FLAG1;
                    
                    //fallthrough
                case iBombBagL4:
                case iWalletL3:
                case iQuiverL4:
                case iBracelet:
                    tempitem.power = 1;
                    break;
                    
                case iL2Bracelet:
                    tempitem.power = 2;
                    break;
                    
                case iMKey:
                    tempitem.power=0xFF;
                    tempitem.flags |= ITEM_FLAG1;
                    break;
                }
            }
            
            if(s_version < 7)
            {
                switch(i)
                {
                case iStoneAgony:
                case iStompBoots:
                case iPerilRing:
                case iWhimsicalRing:
                {
                    reset_itembuf(&tempitem, i);
                    strcpy(item_string[i],old_item_string[i]);
                    break;
                }
                }
            }
            
            if(s_version < 8) // May 2007: Some corrections.
            {
                switch(i)
                {
                case iMShield:
                    tempitem.misc1|=shFLAME;
                    tempitem.misc2|=shFIREBALL|shMAGIC;
                    
                    if(get_bit(quest_rules, qr_SWORDMIRROR))
                    {
                        tempitem.misc2 |= shSWORD;
                    }
                    
                    // fallthrough
                case iShield:
                    tempitem.misc1|=shFIREBALL|shSWORD|shMAGIC;
                    
                    // fallthrough
                case iSShield:
                    tempitem.misc1|=shROCK|shARROW|shBRANG|shSCRIPT;
                    
                    if(get_bit(deprecated_rules,102))  //qr_REFLECTROCKS
                    {
                        tempitem.misc2 |= shROCK;
                    }
                    
                    break;
                    
                case iWhispRing:
                    tempitem.power=1;
                    tempitem.flags|=ITEM_GAMEDATA|ITEM_FLAG1;
                    tempitem.misc1 = 3;
                    break;
                    
                case iL2WhispRing:
                    tempitem.power=0;
                    tempitem.flags|=ITEM_GAMEDATA|ITEM_FLAG1;
                    tempitem.misc1 = 3;
                    break;
                    
                case iL2Ladder:
                case iBow:
                case iCByrna:
                    tempitem.power = 1;
                    break;
                    break;
                }
            }
            
            if(s_version < 9 && i==iClock)
            {
                tempitem.misc1 = get_bit(deprecated_rules, qr_TEMPCLOCKS_DEP) ? 256 : 0;
            }
            
            //add the misc flag for bomb
            if(s_version < 10 && tempitem.family == itype_bomb)
            {
                tempitem.flags = (tempitem.flags & ~ITEM_FLAG1) | (get_bit(quest_rules, qr_LONGBOMBBOOM_DEP) ? ITEM_FLAG1 : 0);
            }
            
            if(s_version < 11 && tempitem.family == itype_triforcepiece)
            {
                tempitem.flags = (tempitem.fam_type ? ITEM_GAMEDATA : 0);
                tempitem.playsound = (tempitem.fam_type ? WAV_SCALE : WAV_CLEARED);
            }
            
            if(s_version < 12) // June 2007: More Misc. attributes.
            {
                switch(i)
                {
                case iFBrang:
                    tempitem.misc4 |= shFIREBALL|shSWORD|shMAGIC;
                    
                    //fallthrough
                case iMBrang:
                    tempitem.misc3 |= shSWORD|shMAGIC;
                    
                    //fallthrough
                case iHookshot:
                case iLongshot:
                    //fallthrough
                    tempitem.misc3 |= shFIREBALL;
                    
                case iBrang:
                    tempitem.misc3 |= shBRANG|shROCK|shARROW;
                    break;
                }
                
                switch(tempitem.family)
                {
                case itype_hoverboots:
                    tempitem.usesound = WAV_ZN1HOVER;
                    break;
                    
                case itype_wand:
                case itype_book:
                    tempitem.usesound = WAV_WAND;
                    break;
                    
                case itype_arrow:
                    tempitem.usesound = WAV_ARROW;
                    break;
                    
                case itype_hookshot:
                    tempitem.usesound = WAV_HOOKSHOT;
                    break;
                    
                case itype_brang:
                    tempitem.usesound = WAV_BRANG;
                    break;
                    
                case itype_shield:
                    tempitem.usesound = WAV_CHINK;
                    break;
                    
                case itype_sword:
                    tempitem.usesound = WAV_SWORD;
                    break;
                    
                case itype_whistle:
                    tempitem.usesound = WAV_WHISTLE;
                    break;
                    
                case itype_hammer:
                    tempitem.usesound = WAV_HAMMER;
                    break;
                    
                case itype_dinsfire:
                    tempitem.usesound = WAV_ZN1DINSFIRE;
                    break;
                    
                case itype_faroreswind:
                    tempitem.usesound = WAV_ZN1FARORESWIND;
                    break;
                    
                case itype_nayruslove:
                    tempitem.usesound = WAV_ZN1NAYRUSLOVE1;
                    break;
                    
                case itype_bomb:
                case itype_sbomb:
                case itype_quakescroll:
                case itype_quakescroll2:
                    tempitem.usesound = WAV_BOMB;
                    break;
                    
                case itype_spinscroll:
                case itype_spinscroll2:
                    tempitem.usesound = WAV_ZN1SPINATTACK;
                    break;
                }
            }
            
            if(s_version < 13) // July 2007
            {
                if(tempitem.family == itype_whistle)
                {
                    tempitem.misc1 = (tempitem.power==2 ? 4 : 3);
                    tempitem.power = 1;
                    tempitem.flags|=ITEM_FLAG1;
                }
                else if(tempitem.family == itype_wand)
                    tempitem.flags|=ITEM_FLAG1;
                else if(tempitem.family == itype_book)
                {
                    tempitem.flags|=ITEM_FLAG1;
                    tempitem.power = 2;
                }
            }
            
            if(s_version < 14) // August 2007
            {
                if(tempitem.family == itype_fairy)
                {
                    tempitem.usesound = WAV_SCALE;
                    
                    if(tempitem.fam_type)
                        tempitem.misc3=50;
                }
                else if(tempitem.family == itype_potion)
                {
                    tempitem.flags |= ITEM_GAINOLD;
                }
            }
            
            if(s_version < 17) // November 2007
            {
                if(tempitem.family == itype_candle && !tempitem.wpn3)
                {
                    tempitem.wpn3 = wFIRE;
                }
                else if(tempitem.family == itype_arrow && tempitem.power>4)
                {
                    tempitem.flags|=ITEM_FLAG1;
                }
            }
            
            if(s_version < 18) // New Year's Eve 2007
            {
                if(tempitem.family == itype_whistle)
                    tempitem.misc2 = 8; // Use the Whistle warp ring
                else if(tempitem.family == itype_bait)
                    tempitem.misc1 = 768; // Frames until it goes
                else if(tempitem.family == itype_triforcepiece)
                {
                    if(tempitem.flags & ITEM_GAMEDATA)
                    {
                        tempitem.misc2 = 1; // Cutscene 1
                        tempitem.flags |= ITEM_FLAG1; // Side Warp Out
                    }
                }
            }
            
            if(s_version < 19)  // January 2008
            {
                if(tempitem.family == itype_nayruslove)
                {
                    tempitem.flags |= get_bit(deprecated_rules,qr_NOBOMBPALFLASH+1)?ITEM_FLAG3:0;
                    tempitem.flags |= get_bit(deprecated_rules,qr_NOBOMBPALFLASH+2)?ITEM_FLAG4:0;
                }
            }
            
            if(s_version < 20)  // October 2008
            {
                if(tempitem.family == itype_nayruslove)
                {
                    tempitem.wpn6=wNAYRUSLOVE2A;
                    tempitem.wpn7=wNAYRUSLOVE2B;
                    tempitem.wpn8=wNAYRUSLOVES2A;
                    tempitem.wpn9=wNAYRUSLOVES2B;
                    tempitem.wpn5 = iwNayrusLoveShieldFront;
                    tempitem.wpn10 = iwNayrusLoveShieldBack;
                }
            }
            
            if(s_version < 21)  // November 2008
            {
                if(tempitem.flags & 0x0100)  // ITEM_SLASH
                {
                    tempitem.flags &= ~0x0100;
                    
                    if(tempitem.family == itype_sword ||
                            tempitem.family == itype_wand ||
                            tempitem.family == itype_candle ||
                            tempitem.family == itype_cbyrna)
                    {
                        tempitem.flags |= ITEM_FLAG4;
                    }
                }
            }
            
            if(s_version < 22)  // September 2009
            {
                if(tempitem.family == itype_sbomb || tempitem.family == itype_bomb)
                {
                    tempitem.misc3 = tempitem.power/2;
                }
            }
            
            if(s_version < 23)    // March 2011
            {
                if(tempitem.family == itype_dinsfire)
                    tempitem.wpn5 = wFIRE;
                else if(tempitem.family == itype_book)
                    tempitem.wpn2 = wFIRE;
            }
            
            // Version 25: Bomb bags were acting as though "super bombs also" was checked
            // whether it was or not, and a lot of existing quests depended on the
            // incorrect behavior.
            if(s_version < 25)    // January 2012
            {
                if(tempitem.family == itype_bombbag)
                    tempitem.flags |= 16;
                    
                if(tempitem.family == itype_dinsfire)
                    tempitem.flags |= ITEM_FLAG3; // Sideview gravity flag
            }
            
            if(tempitem.fam_type==0)  // Always do this
                tempitem.fam_type=1;
	    
	    //al_trace("Current `version`: %x\n", version);
	    //al_trace("Current `build`: %d\n", build);
	    
	    //if ( version < 0x250 || ( version == 0x250 && build < 32 ) )
	    //{
		//    if ( tempitem.family == itype_book ) tempitem.usesound = WAV_FIRE;
	    //}
                
            memcpy(&itemsbuf[i], &tempitem, sizeof(itemdata));
            
        }
    }
    
    return 0;
}

void reset_itembuf(itemdata *item, int id)
{
    if(id<iLast)
    {
        // Copy everything *EXCEPT* the tile, misc, cset, frames, speed, delay and ltm.
        tile_id tile = item->tile;
        byte miscs = item->misc, cset = item->csets, frames = item->frames, speed = item->speed, delay = item->delay;
        long ltm = item->ltm;
        
        memcpy(item,&default_items[id],sizeof(itemdata));
        item->tile = tile;
        item->misc = miscs;
        item->csets = cset;
        item->frames = frames;
        item->speed = speed;
        item->delay = delay;
        item->ltm = ltm;
    }
}

void reset_itemname(int id)
{
    sprintf(item_string[id],"zz%03d",id);
    
    if(id < iLast)
        strcpy(item_string[id],old_item_string[id]);
}

int readweapons(PACKFILE *f, zquestheader *Header, bool keepdata)
{
    word weapons_to_read=MAXWPNS;
    int dummy;
    byte padding;
    wpndata tempweapon;
    word s_version=0, s_cversion=0;
    
    
    if(Header->zelda_version < 0x186)
    {
        weapons_to_read=64;
    }
    
    if(Header->zelda_version < 0x185)
    {
        weapons_to_read=32;
    }
    
    if(Header->zelda_version > 0x192)
    {
        weapons_to_read=0;
        
        //section version info
        if(!p_igetw(&s_version,f,true))
        {
            return qe_invalid;
        }
        
        //al_trace("Weapons version %d\n", s_version);
        if(!p_igetw(&s_cversion,f,true))
        {
            return qe_invalid;
        }
        
        //section size
        if(!p_igetl(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        //finally...  section data
        if(!p_igetw(&weapons_to_read,f,true))
        {
            return qe_invalid;
        }
    }
    
    if(s_version>2)
    {
        for(int i=0; i<weapons_to_read; i++)
        {
            char tempname[64];
            
            if(!pfread(tempname, 64, f, keepdata))
            {
                return qe_invalid;
            }
            
            if(keepdata)
            {
                strcpy(weapon_string[i], tempname);
            }
        }
        
        if(s_version<4)
        {
            if(keepdata)
            {
                strcpy(weapon_string[iwHover],old_weapon_string[iwHover]);
                strcpy(weapon_string[wFIREMAGIC],old_weapon_string[wFIREMAGIC]);
            }
        }
        
        if(s_version<5)
        {
            if(keepdata)
            {
                strcpy(weapon_string[iwQuarterHearts],old_weapon_string[iwQuarterHearts]);
            }
        }
        
        /*
            if (s_version<6)
            {
              strcpy(weapon_string[iwSideRaft],old_weapon_string[iwSideRaft]);
              strcpy(weapon_string[iwSideLadder],old_weapon_string[iwSideLadder]);
            }
        */
    }
    else
    {
        if(keepdata)
            for(int i=0; i<WPNCNT; i++)
                reset_weaponname(i);
    }
    
    for(int i=0; i<weapons_to_read; i++)
    {
        if(!p_igetw_tile(&tempweapon.tile,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempweapon.misc,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempweapon.csets,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempweapon.frames,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempweapon.speed,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempweapon.type,f,true))
        {
            return qe_invalid;
        }
        
        if(Header->zelda_version < 0x193)
        {
            if(!p_getc(&padding,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(s_version < 6)
        {
            if(i==ewFIRETRAIL)
            {
                tempweapon.misc |= WF_BEHIND;
            }
            else
                tempweapon.misc &= ~WF_BEHIND;
        }
        
        if(keepdata==true)
        {
            memcpy(&wpnsbuf[i], &tempweapon, sizeof(tempweapon));
        }
    }
    
    if(keepdata==true)
    {
        if(s_version<2)
        {
            wpnsbuf[wSBOOM]=wpnsbuf[wBOOM];
        }
        
        if(s_version<5)
        {
            wpnsbuf[iwQuarterHearts].tile=1;
            wpnsbuf[iwQuarterHearts].csets=1;
        }
        
        if(Header->zelda_version < 0x176)
        {
            wpnsbuf[iwSpawn] = *((wpndata*)(itemsbuf + iMisc1));
            wpnsbuf[iwDeath] = *((wpndata*)(itemsbuf + iMisc2));
            memset(&itemsbuf[iMisc1],0,sizeof(itemdata));
            memset(&itemsbuf[iMisc2],0,sizeof(itemdata));
        }
        
        if((Header->zelda_version < 0x192)||
                ((Header->zelda_version == 0x192)&&(Header->build<129)))
        {
            wpnsbuf[wHSCHAIN_V] = wpnsbuf[wHSCHAIN_H];
        }
        
        if((Header->zelda_version < 0x210))
        {
            wpnsbuf[wLSHEAD] = wpnsbuf[wHSHEAD];
            wpnsbuf[wLSCHAIN_H] = wpnsbuf[wHSCHAIN_H];
            wpnsbuf[wLSHANDLE] = wpnsbuf[wHSHANDLE];
            wpnsbuf[wLSCHAIN_V] = wpnsbuf[wHSCHAIN_V];
        }
    }
    
    return 0;
}

void init_item_drop_sets()
{
    for(int i=0; i<MAXITEMDROPSETS; i++)
    {
//    item_drop_sets[i] = default_item_drop_sets[0];
        memset(&item_drop_sets[i], 0, sizeof(item_drop_object));
    }
    
    for(int i=0; i<isMAX; i++)
    {
        item_drop_sets[i] = default_item_drop_sets[i];
        
        // Deprecated: qr_NOCLOCKS and qr_ALLOW10RUPEEDROPS
        for(int j=0; j<10; ++j)
        {
            int it = item_drop_sets[i].item[j];
            
            if((itemsbuf[it].family == itype_rupee && ((itemsbuf[it].amount)&0xFFF) == 10)
                    && !get_bit(deprecated_rules, qr_ALLOW10RUPEEDROPS_DEP))
            {
                item_drop_sets[i].chance[j+1]=0;
            }
            else if(itemsbuf[it].family == itype_clock && get_bit(deprecated_rules, qr_NOCLOCKS_DEP))
            {
                item_drop_sets[i].chance[j+1]=0;
            }
            
            // From Sept 2007 to Dec 2008, non-gameplay items were prohibited.
            if(itemsbuf[it].family == itype_misc)
            {
                // If a non-gameplay item was selected, then item drop was aborted.
                // Reflect this by increasing the 'Nothing' chance accordingly.
                item_drop_sets[i].chance[0]+=item_drop_sets[i].chance[j+1];
                item_drop_sets[i].chance[j+1]=0;
            }
        }
    }
}

/*
void setupitemdropsets()
{
  for(int i=0; i<isMAX; i++)
  {
    memcpy(&item_drop_sets[i], &default_item_drop_sets[i], sizeof(item_drop_object));
  }
}
*/

int readitemdropsets(PACKFILE *f, int version, word build, bool keepdata)
{
    build=build; // here to prevent compiler warnings
    dword dummy_dword;
    word item_drop_sets_to_read=0;
    item_drop_object tempitemdrop;
    word s_version=0, s_cversion=0;
    
    if(keepdata)
    {
        for(int i=0; i<MAXITEMDROPSETS; i++)
        {
            memset(&item_drop_sets[i], 0, sizeof(item_drop_object));
        }
    }
    
    if(version > 0x192)
    {
        item_drop_sets_to_read=0;
        
        //section version info
        if(!p_igetw(&s_version,f,true))
        {
            return qe_invalid;
        }
        
        //al_trace("Item drop sets version %d\n", s_version);
        if(!p_igetw(&s_cversion,f,true))
        {
            return qe_invalid;
        }
        
        //section size
        if(!p_igetl(&dummy_dword,f,true))
        {
            return qe_invalid;
        }
        
        //finally...  section data
        if(!p_igetw(&item_drop_sets_to_read,f,true))
        {
            return qe_invalid;
        }
    }
    else
    {
        if(keepdata==true)
        {
            init_item_drop_sets();
        }
    }
    
    if(s_version>=1)
    {
        for(int i=0; i<item_drop_sets_to_read; i++)
        {
            if(!pfread(tempitemdrop.name,sizeof(tempitemdrop.name),f,true))
            {
                return qe_invalid;
            }
            
            for(int j=0; j<10; ++j)
            {
                if(!p_igetw(&tempitemdrop.item[j],f,true))
                {
                    return qe_invalid;
                }
            }
            
            for(int j=0; j<11; ++j)
            {
                if(!p_igetw(&tempitemdrop.chance[j],f,true))
                {
                    return qe_invalid;
                }
            }
            
            // Dec 2008: Addition of the 'Tall Grass' set, #12,
            // overrides the quest's set #12.
            if(s_version<2 && i==12)
                continue;
                
            // Deprecated: qr_NOCLOCKS and qr_ALLOW10RUPEEDROPS
            if(s_version<2) for(int j=0; j<10; ++j)
                {
                    int it = tempitemdrop.item[j];
                    
                    if((itemsbuf[it].family == itype_rupee
                            && ((itemsbuf[it].amount)&0xFFF) == 10)
                            && !get_bit(deprecated_rules, qr_ALLOW10RUPEEDROPS_DEP))
                    {
                        tempitemdrop.chance[j+1]=0;
                    }
                    else if(itemsbuf[it].family == itype_clock && get_bit(deprecated_rules, qr_NOCLOCKS_DEP))
                    {
                        tempitemdrop.chance[j+1]=0;
                    }
                    
                    // From Sept 2007 to Dec 2008, non-gameplay items were prohibited.
                    if(itemsbuf[it].family == itype_misc)
                    {
                        // If a non-gameplay item was selected, then item drop was aborted.
                        // Reflect this by increasing the 'Nothing' chance accordingly.
                        tempitemdrop.chance[0]+=tempitemdrop.chance[j+1];
                        tempitemdrop.chance[j+1]=0;
                    }
                }
                
            if(keepdata)
            {
                memcpy(&item_drop_sets[i], &tempitemdrop, sizeof(item_drop_object));
            }
        }
    }
    
    return 0;
}
