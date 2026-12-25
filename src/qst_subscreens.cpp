//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  qst_subscreens.cpp
//
//  Loading a quest's subscreens.
//  (part of qst.cpp until X.18)
//
//--------------------------------------------------------

#include "qst_local.h"

int readsubscreens(PACKFILE *f, zquestheader *Header, bool keepdata)
{
    int dummy;
    word s_version=0, s_cversion=0;
    
    //section version info
    if(!p_igetw(&s_version,f,true))
    {
        return qe_invalid;
    }
    
    //al_trace("Subscreens version %d\n", s_version);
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
    for(int i=0; i<MAXCUSTOMSUBSCREENS; i++)
    {
        int ret = read_one_subscreen(f, Header, keepdata, i, s_version, s_cversion);
        
        if(ret!=0) return ret;
    }
    
    return 0;
}

int read_one_subscreen(PACKFILE *f, zquestheader *, bool keepdata, int i, word s_version, word)
{
    GarbageCollector gc;
    
    int numsub=0;
    byte temp_ss=0;
    subscreen_object *temp_sub = gc(new subscreen_object);
    
    char tempname[64];
    
    if(!pfread(tempname,64,f,true))
    {
        return qe_invalid;
    }
    
    if(s_version > 1)
    {
        if(!p_getc(&temp_ss,f,keepdata))
        {
            return qe_invalid;
        }
    }
    
    if(s_version < 4)
    {
        unsigned char tmp=0;
        
        if(!p_getc(&tmp,f,true))
        {
            return qe_invalid;
        }
        
        numsub = (int)tmp;
    }
    else
    {
        word tmp;
        
        if(!p_igetw(&tmp, f, true))
        {
            return qe_invalid;
        }
        
        numsub = (int)tmp;
    }
    
    int j;
    
    for(j=0; (j<MAXSUBSCREENITEMS_253&&j<numsub); j++)
    {
        if(keepdata)
        {
            memset(temp_sub,0,sizeof(subscreen_object));
            
            switch(custom_subscreen[i].objects[j].type)
            {
            case ssoTEXT:
            case ssoTEXTBOX:
            case ssoCURRENTITEMTEXT:
            case ssoCURRENTITEMCLASSTEXT:
                if(custom_subscreen[i].objects[j].dp1 != NULL) delete [](char *)custom_subscreen[i].objects[j].dp1;
                
                //fall through
            default:
                memset(&custom_subscreen[i].objects[j],0,sizeof(subscreen_object));
                break;
            }
        }
        
        if(!p_getc(&(temp_sub->type),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&(temp_sub->pos),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(s_version < 5)
        {
            switch(temp_sub->pos)
            {
            case 0:
                temp_sub->pos = sspUP | sspDOWN | sspSCROLLING;
                break;
                
            case 1:
                temp_sub->pos = sspUP;
                break;
                
            case 2:
                temp_sub->pos = sspDOWN;
                break;
                
            default:
                temp_sub->pos = 0;
            }
        }
        
        if(!p_igetw(&(temp_sub->x),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetw(&(temp_sub->y),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetw(&(temp_sub->w),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetw(&(temp_sub->h),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&(temp_sub->colortype1),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetw(&(temp_sub->color1),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&(temp_sub->colortype2),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetw(&(temp_sub->color2),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&(temp_sub->colortype3),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetw(&(temp_sub->color3),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetd(&(temp_sub->d1),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetd(&(temp_sub->d2),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetd(&(temp_sub->d3),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetd(&(temp_sub->d4),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetd(&(temp_sub->d5),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetd(&(temp_sub->d6),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetd(&(temp_sub->d7),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetd(&(temp_sub->d8),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetd(&(temp_sub->d9),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetd(&(temp_sub->d10),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(s_version < 2)
        {
            if(!p_igetl(&(temp_sub->speed),f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_igetl(&(temp_sub->delay),f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_igetl(&(temp_sub->frame),f,keepdata))
            {
                return qe_invalid;
            }
        }
        else
        {
            if(!p_getc(&(temp_sub->speed),f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&(temp_sub->delay),f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&(temp_sub->frame),f,keepdata))
            {
                return qe_invalid;
            }
        }
        
        int temp_size=0;
        
        // bool deletets = false;
        switch(temp_sub->type)
        {
        case ssoTEXT:
        case ssoTEXTBOX:
        case ssoCURRENTITEMTEXT:
        case ssoCURRENTITEMCLASSTEXT:
            word temptempsize;
            /*unsigned char temp1;
            unsigned char temp2;
            temp2 = 0;
            if(!p_getc(&temp1,f,true))
                {
                  return qe_invalid;
                }
            if(temp1)
            {
            
            if(!p_getc(&temp2,f,true))
                {
                  return qe_invalid;
                }
            }*/
            
            if(!p_igetw(&temptempsize,f,true))
            {
                return qe_invalid;
            }
            
            //temptempsize = temp1 + (temp2 << 8);
            temp_size = (int)temptempsize;
            
            //if(temp_sub->dp1!=NULL) delete[] temp_sub->dp1;
            if(keepdata)
            {
                unsigned int char_length = temp_size+1;
                temp_sub->dp1 = new char[char_length]; //memory not freed
                // An empty text has no bytes in the file, so the buffer kept whatever memory it
                // was given, and the strcpy below copied that as a string into a 1-byte buffer:
                // heap corruption, now and then (an AddressSanitizer build showed it on every
                // load of pack quest q475).
                ((char*)temp_sub->dp1)[0] = 0;

                //deletets = true; //obsolete
            }

            if(temp_size)
            {
                if(!pfread(temp_sub->dp1,temp_size+1,f,keepdata))
                {
                    return qe_invalid;
                }

                // the stored terminator, made sure of: the copy below relies on it
                if(keepdata)
                    ((char*)temp_sub->dp1)[temp_size] = 0;
            }

            break;
            
        case ssoLIFEMETER:
            if(get_bit(deprecated_rules, 12) != 0) // qr_24HC
                temp_sub->d3 = 1;
                
            if(!p_getc(&(temp_sub->dp1),f,keepdata))
            {
                return qe_invalid;
            }
            
            break;
            
            
        case ssoCURRENTITEM:
        
            if(s_version < 6)
            {
                switch(temp_sub->d1)
                {
                case ssiBOMB:
                    temp_sub->d1 = itype_bomb;
                    break;
                    
                case ssiSWORD:
                    temp_sub->d1 = itype_sword;
                    break;
                    
                case ssiSHIELD:
                    temp_sub->d1 = itype_shield;
                    break;
                    
                case ssiCANDLE:
                    temp_sub->d1 = itype_candle;
                    break;
                    
                case ssiLETTER:
                    temp_sub->d1 = itype_letter;
                    break;
                    
                case ssiPOTION:
                    temp_sub->d1 = itype_potion;
                    break;
                    
                case ssiLETTERPOTION:
                    temp_sub->d1 = itype_letterpotion;
                    break;
                    
                case ssiBOW:
                    temp_sub->d1 = itype_bow;
                    break;
                    
                case ssiARROW:
                    temp_sub->d1 = itype_arrow;
                    break;
                    
                case ssiBOWANDARROW:
                    temp_sub->d1 = itype_bowandarrow;
                    break;
                    
                case ssiBAIT:
                    temp_sub->d1 = itype_bait;
                    break;
                    
                case ssiRING:
                    temp_sub->d1 = itype_ring;
                    break;
                    
                case ssiBRACELET:
                    temp_sub->d1 = itype_bracelet;
                    break;
                    
                case ssiMAP:
                    temp_sub->d1 = itype_map;
                    break;
                    
                case ssiCOMPASS:
                    temp_sub->d1 = itype_compass;
                    break;
                    
                case ssiBOSSKEY:
                    temp_sub->d1 = itype_bosskey;
                    break;
                    
                case ssiMAGICKEY:
                    temp_sub->d1 = itype_magickey;
                    break;
                    
                case ssiBRANG:
                    temp_sub->d1 = itype_brang;
                    break;
                    
                case ssiWAND:
                    temp_sub->d1 = itype_wand;
                    break;
                    
                case ssiRAFT:
                    temp_sub->d1 = itype_raft;
                    break;
                    
                case ssiLADDER:
                    temp_sub->d1 = itype_ladder;
                    break;
                    
                case ssiWHISTLE:
                    temp_sub->d1 = itype_whistle;
                    break;
                    
                case ssiBOOK:
                    temp_sub->d1 = itype_book;
                    break;
                    
                case ssiWALLET:
                    temp_sub->d1 = itype_wallet;
                    break;
                    
                case ssiSBOMB:
                    temp_sub->d1 = itype_sbomb;
                    break;
                    
                case ssiHCPIECE:
                    temp_sub->d1 = itype_heartpiece;
                    break;
                    
                case ssiAMULET:
                    temp_sub->d1 = itype_amulet;
                    break;
                    
                case ssiFLIPPERS:
                    temp_sub->d1 = itype_flippers;
                    break;
                    
                case ssiHOOKSHOT:
                    temp_sub->d1 = itype_hookshot;
                    break;
                    
                case ssiLENS:
                    temp_sub->d1 = itype_lens;
                    break;
                    
                case ssiHAMMER:
                    temp_sub->d1 = itype_hammer;
                    break;
                    
                case ssiBOOTS:
                    temp_sub->d1 = itype_boots;
                    break;
                    
                case ssiDINSFIRE:
                    temp_sub->d1 = itype_dinsfire;
                    break;
                    
                case ssiFARORESWIND:
                    temp_sub->d1 = itype_faroreswind;
                    break;
                    
                case ssiNAYRUSLOVE:
                    temp_sub->d1 = itype_nayruslove;
                    break;
                    
                case ssiQUIVER:
                    temp_sub->d1 = itype_quiver;
                    break;
                    
                case ssiBOMBBAG:
                    temp_sub->d1 = itype_bombbag;
                    break;
                    
                case ssiCBYRNA:
                    temp_sub->d1 = itype_cbyrna;
                    break;
                    
                case ssiROCS:
                    temp_sub->d1 = itype_rocs;
                    break;
                    
                case ssiHOVERBOOTS:
                    temp_sub->d1 = itype_hoverboots;
                    break;
                    
                case ssiSPINSCROLL:
                    temp_sub->d1 = itype_spinscroll;
                    break;
                    
                case ssiCROSSSCROLL:
                    temp_sub->d1 = itype_crossscroll;
                    break;
                    
                case ssiQUAKESCROLL:
                    temp_sub->d1 = itype_quakescroll;
                    break;
                    
                case ssiWHISPRING:
                    temp_sub->d1 = itype_whispring;
                    break;
                    
                case ssiCHARGERING:
                    temp_sub->d1 = itype_chargering;
                    break;
                    
                case ssiPERILSCROLL:
                    temp_sub->d1 = itype_perilscroll;
                    break;
                    
                case ssiWEALTHMEDAL:
                    temp_sub->d1 = itype_wealthmedal;
                    break;
                    
                case ssiHEARTRING:
                    temp_sub->d1 = itype_heartring;
                    break;
                    
                case ssiMAGICRING:
                    temp_sub->d1 = itype_magicring;
                    break;
                    
                case ssiSPINSCROLL2:
                    temp_sub->d1 = itype_spinscroll2;
                    break;
                    
                case ssiQUAKESCROLL2:
                    temp_sub->d1 = itype_quakescroll2;
                    break;
                    
                case ssiAGONY:
                    temp_sub->d1 = itype_agony;
                    break;
                    
                case ssiSTOMPBOOTS:
                    temp_sub->d1 = itype_stompboots;
                    break;
                    
                case ssiWHIMSICALRING:
                    temp_sub->d1 = itype_whimsicalring;
                    break;
                    
                case ssiPERILRING:
                    temp_sub->d1 = itype_perilring;
                    break;
                    
                default:
                    temp_sub->d1 += itype_custom1 - ssiMAX;
                }
            }
            
            //fall-through
        default:
            if(!p_getc(&(temp_sub->dp1),f,keepdata))
            {
                return qe_invalid;
            }
            
            break;
        }
        
        if(keepdata)
        {
            switch(temp_sub->type)
            {
            case ssoTEXT:
            case ssoTEXTBOX:
            case ssoCURRENTITEMTEXT:
            case ssoCURRENTITEMCLASSTEXT:
                if(custom_subscreen[i].objects[j].dp1 != NULL) delete[](char *)custom_subscreen[i].objects[j].dp1;
                
                memcpy(&custom_subscreen[i].objects[j],temp_sub,sizeof(subscreen_object));
                custom_subscreen[i].objects[j].dp1 = NULL;
                custom_subscreen[i].objects[j].dp1 = new char[temp_size+1];
                strcpy((char*)custom_subscreen[i].objects[j].dp1,(char*)temp_sub->dp1);
                break;
                
            case ssoCOUNTER:
                if(s_version<3)
                {
                    temp_sub->d6=(temp_sub->d6?1:0)+(temp_sub->d8?2:0);
                    temp_sub->d8=0;
                }
                
            default:
                memcpy(&custom_subscreen[i].objects[j],temp_sub,sizeof(subscreen_object));
                break;
            }
            
            strcpy(custom_subscreen[i].name, tempname);
            custom_subscreen[i].ss_type = temp_ss;
        }
    }
    
    for(j=numsub; j<MAXSUBSCREENITEMS; j++)
    {
        if(keepdata)
        {
            //clear all unused object in this subscreen -DD
            switch(custom_subscreen[i].objects[j].type)
            {
            case ssoTEXT:
            case ssoTEXTBOX:
            case ssoCURRENTITEMTEXT:
            case ssoCURRENTITEMCLASSTEXT:
                if(custom_subscreen[i].objects[j].dp1 != NULL) delete [](char *)custom_subscreen[i].objects[j].dp1;
                
                //fall through
            default:
                memset(&custom_subscreen[i].objects[j],0,sizeof(subscreen_object));
                break;
            }
        }
    }
    
    //delete temp_sub; //wtf
    return 0;
}

void reset_subscreen(subscreen_group *tempss)
{
    for(int i=0; i<MAXSUBSCREENITEMS; ++i)
    {
        switch(tempss->objects[i].type)
        {
        case ssoTEXT:
        case ssoTEXTBOX:
        case ssoCURRENTITEMTEXT:
        case ssoCURRENTITEMCLASSTEXT:
            if(tempss->objects[i].dp1 != NULL) delete [](char *)tempss->objects[i].dp1;
            
            //fall through
        default:
            memset(&tempss->objects[i],0,sizeof(subscreen_object));
            break;
        }
    }
}

void reset_subscreens()
{
    for(int i=0; i<MAXCUSTOMSUBSCREENS; ++i)
    {
        reset_subscreen(&custom_subscreen[i]);
    }
}

int setupsubscreens()
{
    reset_subscreens();
    int tempsubscreen=zinit.subscreen;
    subscreen_object *tempsub;
    
    if(tempsubscreen>=ssdtMAX)
    {
        tempsubscreen=0;
    }
    
    switch(tempsubscreen)
    {
    case ssdtOLD:
    case ssdtNEWSUBSCR:
    case ssdtREV2:
    case ssdtBSZELDA:
    case ssdtBSZELDAMODIFIED:
    case ssdtBSZELDAENHANCED:
    case ssdtBSZELDACOMPLETE:
    {
        tempsub = default_subscreen_active[tempsubscreen][0];
        int i;
        
        for(i=0; (i<MAXSUBSCREENITEMS&&tempsub[i].type!=ssoNULL); i++)
        {
            switch(tempsub[i].type)
            {
            case ssoTEXT:
            case ssoTEXTBOX:
            case ssoCURRENTITEMTEXT:
            case ssoCURRENTITEMCLASSTEXT:
                if(custom_subscreen[0].objects[i].dp1 != NULL) delete [](char *)custom_subscreen[0].objects[i].dp1;
                
                memcpy(&custom_subscreen[0].objects[i],&tempsub[i],sizeof(subscreen_object));
                custom_subscreen[0].objects[i].dp1 = NULL;
                custom_subscreen[0].objects[i].dp1 = new char[strlen((char*)tempsub[i].dp1)+1];
                strcpy((char*)custom_subscreen[0].objects[i].dp1,(char*)tempsub[i].dp1);
                break;
                
            case ssoLIFEMETER:
            {
                memcpy(&custom_subscreen[0].objects[i],&tempsub[i],sizeof(subscreen_object));
                
                if(get_bit(deprecated_rules, 12) != 0)
                    custom_subscreen[0].objects[i].d3=1;
                else
                    custom_subscreen[0].objects[i].d3=0;
                    
                break;
            }
            
            default:
                memcpy(&custom_subscreen[0].objects[i],&tempsub[i],sizeof(subscreen_object));
                break;
            }
        }
        
        custom_subscreen[0].ss_type=sstACTIVE;
        sprintf(custom_subscreen[0].name, "Active Subscreen (Triforce)");
        tempsub = default_subscreen_active[tempsubscreen][1];
        
        for(i=0; (i<MAXSUBSCREENITEMS&&tempsub[i].type!=ssoNULL); i++)
        {
            switch(tempsub[i].type)
            {
            case ssoTEXT:
            case ssoTEXTBOX:
            case ssoCURRENTITEMTEXT:
            case ssoCURRENTITEMCLASSTEXT:
                if(custom_subscreen[1].objects[i].dp1 != NULL) delete [](char *)custom_subscreen[1].objects[i].dp1;
                
                memcpy(&custom_subscreen[1].objects[i],&tempsub[i],sizeof(subscreen_object));
                custom_subscreen[1].objects[i].dp1 = NULL;
                custom_subscreen[1].objects[i].dp1 = new char[strlen((char*)tempsub[i].dp1)+1];
                strcpy((char*)custom_subscreen[1].objects[i].dp1,(char*)tempsub[i].dp1);
                break;
                
            case ssoLIFEMETER:
            {
                memcpy(&custom_subscreen[1].objects[i],&tempsub[i],sizeof(subscreen_object));
                
                if(get_bit(deprecated_rules, 12) != 0)
                    custom_subscreen[1].objects[i].d3=1;
                else
                    custom_subscreen[1].objects[i].d3=0;
                    
                break;
            }
            
            default:
                memcpy(&custom_subscreen[1].objects[i],&tempsub[i],sizeof(subscreen_object));
                break;
            }
        }
        
        custom_subscreen[1].ss_type=sstACTIVE;
        sprintf(custom_subscreen[1].name, "Active Subscreen (Dungeon Map)");
//      memset(&custom_subscreen[1].objects[i],0,sizeof(subscreen_object));
        tempsub = default_subscreen_passive[tempsubscreen][0];
        
        for(i=0; (i<MAXSUBSCREENITEMS&&tempsub[i].type!=ssoNULL); i++)
        {
            switch(tempsub[i].type)
            {
            case ssoTEXT:
            case ssoTEXTBOX:
            case ssoCURRENTITEMTEXT:
            case ssoCURRENTITEMCLASSTEXT:
                if(custom_subscreen[2].objects[i].dp1 != NULL) delete [](char *)custom_subscreen[2].objects[i].dp1;
                
                memcpy(&custom_subscreen[2].objects[i],&tempsub[i],sizeof(subscreen_object));
                custom_subscreen[2].objects[i].dp1 = NULL;
                custom_subscreen[2].objects[i].dp1 = new char[strlen((char*)tempsub[i].dp1)+1];
                strcpy((char*)custom_subscreen[2].objects[i].dp1,(char*)tempsub[i].dp1);
                break;
                
            case ssoLIFEMETER:
            {
                memcpy(&custom_subscreen[2].objects[i],&tempsub[i],sizeof(subscreen_object));
                
                if(get_bit(deprecated_rules, 12) != 0)
                    custom_subscreen[2].objects[i].d3=1;
                else
                    custom_subscreen[2].objects[i].d3=0;
                    
                break;
            }
            
            default:
                memcpy(&custom_subscreen[2].objects[i],&tempsub[i],sizeof(subscreen_object));
                break;
            }
        }
        
        custom_subscreen[2].ss_type=sstPASSIVE;
        sprintf(custom_subscreen[2].name, "Passive Subscreen (Magic)");
//      memset(&custom_subscreen[2].objects[i],0,sizeof(subscreen_object));
        tempsub = default_subscreen_passive[tempsubscreen][1];
        
        for(i=0; (i<MAXSUBSCREENITEMS&&tempsub[i].type!=ssoNULL); i++)
        {
            switch(tempsub[i].type)
            {
            case ssoTEXT:
            case ssoTEXTBOX:
            case ssoCURRENTITEMTEXT:
            case ssoCURRENTITEMCLASSTEXT:
                if(custom_subscreen[3].objects[i].dp1 != NULL) delete [](char *)custom_subscreen[3].objects[i].dp1;
                
                memcpy(&custom_subscreen[3].objects[i],&tempsub[i],sizeof(subscreen_object));
                custom_subscreen[3].objects[i].dp1 = NULL;
                custom_subscreen[3].objects[i].dp1 = new char[strlen((char*)tempsub[i].dp1)+1];
                strcpy((char*)custom_subscreen[3].objects[i].dp1,(char*)tempsub[i].dp1);
                break;
                
            case ssoLIFEMETER:
            {
                memcpy(&custom_subscreen[3].objects[i],&tempsub[i],sizeof(subscreen_object));
                
                if(get_bit(deprecated_rules, 12) != 0)
                    custom_subscreen[3].objects[i].d3=1;
                else
                    custom_subscreen[3].objects[i].d3=0;
                    
                break;
            }
            
            default:
                memcpy(&custom_subscreen[3].objects[i],&tempsub[i],sizeof(subscreen_object));
                break;
            }
        }
        
        custom_subscreen[3].ss_type=sstPASSIVE;
        sprintf(custom_subscreen[3].name, "Passive Subscreen (No Magic)");
//      memset(&custom_subscreen[3].objects[i],0,sizeof(subscreen_object));
        break;
    }
    
    case ssdtZ3:
    {
        tempsub = z3_active_a;
        int i;
        
        for(i=0; (i<MAXSUBSCREENITEMS&&tempsub[i].type!=ssoNULL); i++)
        {
            switch(tempsub[i].type)
            {
            case ssoTEXT:
            case ssoTEXTBOX:
            case ssoCURRENTITEMTEXT:
            case ssoCURRENTITEMCLASSTEXT:
                if(custom_subscreen[0].objects[i].dp1 != NULL) delete [](char *)custom_subscreen[0].objects[i].dp1;
                
                memcpy(&custom_subscreen[0].objects[i],&tempsub[i],sizeof(subscreen_object));
                custom_subscreen[0].objects[i].dp1 = NULL;
                custom_subscreen[0].objects[i].dp1 = new char[strlen((char*)tempsub[i].dp1)+1];
                strcpy((char*)custom_subscreen[0].objects[i].dp1,(char*)tempsub[i].dp1);
                break;
                
            case ssoLIFEMETER:
            {
                memcpy(&custom_subscreen[0].objects[i],&tempsub[i],sizeof(subscreen_object));
                
                if(get_bit(deprecated_rules, 12) != 0)
                    custom_subscreen[0].objects[i].d3=1;
                else
                    custom_subscreen[0].objects[i].d3=0;
                    
                break;
            }
            
            default:
                memcpy(&custom_subscreen[0].objects[i],&tempsub[i],sizeof(subscreen_object));
                break;
            }
        }
        
        custom_subscreen[0].ss_type=sstACTIVE;
//      memset(&custom_subscreen[0].objects[i],0,sizeof(subscreen_object));
        tempsub = z3_active_ab;
        
        for(i=0; (i<MAXSUBSCREENITEMS&&tempsub[i].type!=ssoNULL); i++)
        {
            switch(tempsub[i].type)
            {
            case ssoTEXT:
            case ssoTEXTBOX:
            case ssoCURRENTITEMTEXT:
            case ssoCURRENTITEMCLASSTEXT:
                if(custom_subscreen[1].objects[i].dp1 != NULL) delete [](char *)custom_subscreen[1].objects[i].dp1;
                
                memcpy(&custom_subscreen[1].objects[i],&tempsub[i],sizeof(subscreen_object));
                custom_subscreen[1].objects[i].dp1 = NULL;
                custom_subscreen[1].objects[i].dp1 = new char[strlen((char*)tempsub[i].dp1)+1];
                strcpy((char*)custom_subscreen[1].objects[i].dp1,(char*)tempsub[i].dp1);
                break;
                
            case ssoLIFEMETER:
            {
                memcpy(&custom_subscreen[1].objects[i],&tempsub[i],sizeof(subscreen_object));
                
                if(get_bit(deprecated_rules, 12) != 0)
                    custom_subscreen[1].objects[i].d3=1;
                else
                    custom_subscreen[1].objects[i].d3=0;
                    
                break;
            }
            
            default:
                memcpy(&custom_subscreen[1].objects[i],&tempsub[i],sizeof(subscreen_object));
                break;
            }
        }
        
        custom_subscreen[1].ss_type=sstACTIVE;
//      memset(&custom_subscreen[1].objects[i],0,sizeof(subscreen_object));
        tempsub = z3_passive_a;
        
        for(i=0; (i<MAXSUBSCREENITEMS&&tempsub[i].type!=ssoNULL); i++)
        {
            switch(tempsub[i].type)
            {
            case ssoTEXT:
            case ssoTEXTBOX:
            case ssoCURRENTITEMTEXT:
            case ssoCURRENTITEMCLASSTEXT:
                if(custom_subscreen[2].objects[i].dp1 != NULL) delete [](char *)custom_subscreen[2].objects[i].dp1;
                
                memcpy(&custom_subscreen[2].objects[i],&tempsub[i],sizeof(subscreen_object));
                custom_subscreen[2].objects[i].dp1 = NULL;
                custom_subscreen[2].objects[i].dp1 = new char[strlen((char*)tempsub[i].dp1)+1];
                strcpy((char*)custom_subscreen[2].objects[i].dp1,(char*)tempsub[i].dp1);
                break;
                
            case ssoLIFEMETER:
            {
                memcpy(&custom_subscreen[2].objects[i],&tempsub[i],sizeof(subscreen_object));
                
                if(get_bit(deprecated_rules, 12) != 0)
                    custom_subscreen[2].objects[i].d3=1;
                else
                    custom_subscreen[2].objects[i].d3=0;
                    
                break;
            }
            
            default:
                memcpy(&custom_subscreen[2].objects[i],&tempsub[i],sizeof(subscreen_object));
                break;
            }
        }
        
        custom_subscreen[2].ss_type=sstPASSIVE;
//      memset(&custom_subscreen[2].objects[i],0,sizeof(subscreen_object));
        tempsub = z3_passive_ab;
        
        for(i=0; (i<MAXSUBSCREENITEMS&&tempsub[i].type!=ssoNULL); i++)
        {
            switch(tempsub[i].type)
            {
            case ssoTEXT:
            case ssoTEXTBOX:
            case ssoCURRENTITEMTEXT:
            case ssoCURRENTITEMCLASSTEXT:
                if(custom_subscreen[3].objects[i].dp1 != NULL) delete [](char *)custom_subscreen[3].objects[i].dp1;
                
                memcpy(&custom_subscreen[3].objects[i],&tempsub[i],sizeof(subscreen_object));
                custom_subscreen[3].objects[i].dp1 = NULL;
                custom_subscreen[3].objects[i].dp1 = new char[strlen((char*)tempsub[i].dp1)+1];
                strcpy((char*)custom_subscreen[3].objects[i].dp1,(char*)tempsub[i].dp1);
                break;
                
            case ssoLIFEMETER:
            {
                memcpy(&custom_subscreen[3].objects[i],&tempsub[i],sizeof(subscreen_object));
                
                if(get_bit(deprecated_rules, 12) != 0)
                    custom_subscreen[3].objects[i].d3=1;
                else
                    custom_subscreen[3].objects[i].d3=0;
                    
                break;
            }
            
            default:
                memcpy(&custom_subscreen[3].objects[i],&tempsub[i],sizeof(subscreen_object));
                break;
            }
        }
        
        custom_subscreen[3].ss_type=sstPASSIVE;
//      memset(&custom_subscreen[3].objects[i],0,sizeof(subscreen_object));
        break;
    }
    }
    
    for(int i=0; i<4; ++i)
    {
        purge_blank_subscreen_objects(&custom_subscreen[i]);
    }
    
    return 0;
}
