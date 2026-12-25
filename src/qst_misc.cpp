//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  qst_misc.cpp
//
//  Loading a quest's strings, misc data, colors, game icons and Link's sprites.
//  (part of qst.cpp until X.18)
//
//--------------------------------------------------------

#include "qst_local.h"

void init_msgstr(MsgStr *str)
{
    memset(str->s, 0, MSGSIZE+1);
    str->nextstring=0;
    str->tile=0;
    str->cset=0;
    str->trans=false;
    str->font=font_zfont;
    str->y=32;
    str->sfx=18;
    str->listpos=0;
    str->x=24;
    str->w=24*8;
    str->h=3*8;
    str->hspace=0;
    str->vspace=0;
    str->stringflags=0;
}

void init_msgstrings(int start, int end)
{
    if(end <= start || end-start > msg_strings_size)
        return;
        
    for(int i=start; i<end; i++)
    {
        init_msgstr(&MsgStrings[i]);
        MsgStrings[i].listpos=i;
    }
    
    if(start==0)
    {
        strcpy(MsgStrings[0].s,"(None)");
        MsgStrings[0].listpos = 0;
    }
}

int readstrings(PACKFILE *f, zquestheader *Header, bool keepdata)
{

    MsgStr tempMsgString;
    init_msgstr(&tempMsgString);
    
    word temp_msg_count=0;
    word temp_expansion[16];
    memset(temp_expansion, 0, 16*sizeof(word));
    
    if(Header->zelda_version < 0x193)
    {
        byte tempbyte;
        int strings_to_read=0;
        
        if((Header->zelda_version < 0x192)||
                ((Header->zelda_version == 0x192)&&(Header->build<31)))
        {
            strings_to_read=128;
            temp_msg_count=Header->old_str_count;
            
            // Some sort of string count corruption seems to be common in old quests
            if(temp_msg_count>128)
            {
                temp_msg_count=128;
            }
        }
        else if((Header->zelda_version == 0x192)&&(Header->build<140))
        {
            strings_to_read=255;
            temp_msg_count=Header->old_str_count;
        }
        else
        {
            if(!p_igetw(&temp_msg_count,f,true))
            {
                return qe_invalid;
            }
            
            strings_to_read=temp_msg_count;
            
            if(temp_msg_count >= msg_strings_size)
            {
                Z_message("Reallocating string buffer...\n");
                
                if((MsgStrings=(MsgStr*)_al_sane_realloc(MsgStrings,sizeof(MsgStr)*MAXMSGS))==NULL)
                    return qe_nomem;
                    
                memset(MsgStrings, 0, sizeof(MsgStr)*MAXMSGS);
                msg_strings_size = MAXMSGS;
            }
        }
        
        //reset the message strings
        if(keepdata)
        {
            init_msgstrings(0,msg_strings_size);
        }
        
        for(int x=0; x<strings_to_read; x++)
        {
            memset(&tempMsgString.s, 0, MSGSIZE+1);
            tempMsgString.nextstring=0;
            tempMsgString.tile=0;
            tempMsgString.cset=0;
            tempMsgString.trans=false;
            tempMsgString.font=font_zfont;
            tempMsgString.y=32;
            tempMsgString.sfx=WAV_MSG;
            tempMsgString.listpos=x;
            tempMsgString.x=24;
            tempMsgString.w=24*8;
            tempMsgString.h=3*8;
            tempMsgString.hspace=0;
            tempMsgString.vspace=0;
            tempMsgString.stringflags=0;
            
            if(!pfread(&tempMsgString.s,73,f,true))
            {
                return qe_invalid;
            }
            
            for(int i=72; i<=MSGSIZE; i++)
                tempMsgString.s[i]='\0';
                
            if(!p_getc(&tempbyte,f,true))
            {
                return qe_invalid;
            }
            
            if((Header->zelda_version < 0x192)||
                    ((Header->zelda_version == 0x192)&&(Header->build<148)))
            {
                tempMsgString.nextstring=tempbyte?x+1:0;
                
                if(!p_getc(&tempbyte,f,true))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&tempbyte,f,true))
                {
                    return qe_invalid;
                }
            }
            else
            {
                if(!p_igetw(&tempMsgString.nextstring,f,true))
                {
                    return qe_invalid;
                }
                
                if(!pfread(temp_expansion,32,f,true))
                {
                    return qe_invalid;
                }
            }
            
            if(keepdata==true)
            {
                memcpy(&MsgStrings[x], &tempMsgString, sizeof(tempMsgString));
            }
        }
    }
    else
    {
        int dummy_int;
        word s_version;
        word s_cversion;
        
        //section version info
        if(!p_igetw(&s_version,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetw(&s_cversion,f,true))
        {
            return qe_invalid;
        }
        
        //al_trace("Strings version %d\n", s_version);
        //section size
        if(!p_igetl(&dummy_int,f,true))
        {
            return qe_invalid;
        }
        
        //finally...  section data
        if(!p_igetw(&temp_msg_count,f,true))
        {
            return qe_invalid;
        }
        
        if(temp_msg_count >= msg_strings_size)
        {
            Z_message("Reallocating string buffer...\n");
            
            if((MsgStrings=(MsgStr*)_al_sane_realloc(MsgStrings,sizeof(MsgStr)*MAXMSGS))==NULL)
                return qe_nomem;
                
            memset(MsgStrings, 0, sizeof(MsgStr)*MAXMSGS);
            msg_strings_size = MAXMSGS;
        }
        
        //reset the message strings
        if(keepdata)
        {
            init_msgstrings(0,msg_strings_size);
        }
        
        int string_length=(s_version<2)?73:145;
        
        for(int i=0; i<temp_msg_count; i++)
        {
            tempMsgString.nextstring=0;
            tempMsgString.tile=0;
            tempMsgString.cset=0;
            tempMsgString.trans=false;
            tempMsgString.font=font_zfont;
            tempMsgString.y=32;
            tempMsgString.sfx=WAV_MSG;
            tempMsgString.listpos=i;
            tempMsgString.x=24;
            tempMsgString.w=24*8;
            tempMsgString.h=3*8;
            tempMsgString.hspace=0;
            tempMsgString.vspace=0;
            tempMsgString.stringflags=0;
            
            if(!pfread(&tempMsgString.s,string_length,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&tempMsgString.nextstring,f,true))
            {
                return qe_invalid;
            }
            
            if(s_version<2)
            {
                for(int j=72; j<MSGSIZE; j++)
                {
                    tempMsgString.s[j]='\0';
                }
            }
            else
            {
                // June 2008: A bug corrupted the last 4 chars of a string.
                // Discard these.
                if(s_version<3)
                {
                    for(int j=MSGSIZE-4; j<MSGSIZE; j++)
                    {
                        tempMsgString.s[j]='\0';
                    }
                }
                
                tempMsgString.s[MSGSIZE]='\0';
                
                if(!p_igetw_tile(&tempMsgString.tile,f,true))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&tempMsgString.cset,f,true))
                {
                    return qe_invalid;
                }
                
                byte dummy_char;
                
                if(!p_getc(&dummy_char,f,true)) // trans is stored as a char...
                {
                    return qe_invalid;
                }
                
                tempMsgString.trans=dummy_char!=0;
                
                if(!p_getc(&tempMsgString.font,f,true))
                {
                    return qe_invalid;
                }
                
                if(s_version < 5)
                {
                    if(!p_getc(&tempMsgString.y,f,true))
                    {
                        return qe_invalid;
                    }
                }
                else
                {
                    if(!p_igetw(&tempMsgString.x,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetw(&tempMsgString.y,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetw(&tempMsgString.w,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetw(&tempMsgString.h,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_getc(&tempMsgString.hspace,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_getc(&tempMsgString.vspace,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_getc(&tempMsgString.stringflags,f,true))
                    {
                        return qe_invalid;
                    }
                }
                
                if(!p_getc(&tempMsgString.sfx,f,true))
                {
                    return qe_invalid;
                }
                
                if(s_version>3)
                {
                    if(!p_igetw(&tempMsgString.listpos,f,true))
                    {
                        return qe_invalid;
                    }
                }
            }
            
            if(keepdata==true)
            {
                memcpy(&MsgStrings[i], &tempMsgString, sizeof(tempMsgString));
            }
        }
    }
    
    if(keepdata==true)
    {
        msg_count=temp_msg_count;
    }
    
    return 0;
}

int readmisccolors(PACKFILE *f, zquestheader *Header, miscQdata *Misc, bool keepdata)
{
    //these are here to bypass compiler warnings about unused arguments
    Header=Header;
    
    miscQdata temp_misc;
    word s_version=0, s_cversion=0;
    int tempsize=0;
    
    memcpy(&temp_misc,Misc,sizeof(temp_misc));
    
    //section version info
    if(!p_igetw(&s_version,f,true))
    {
        return qe_invalid;
    }
    
    //al_trace("Misc. colors version %d\n", s_version);
    if(!p_igetw(&s_cversion,f,true))
    {
        return qe_invalid;
    }
    
    
    //section size
    if(!p_igetl(&tempsize,f,true))
    {
        return qe_invalid;
    }
    
    //finally...  section data
    readsize=0;
    
    if(!p_getc(&temp_misc.colors.text,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.caption,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.overw_bg,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.dngn_bg,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.dngn_fg,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.cave_fg,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.bs_dk,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.bs_goal,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.compass_lt,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.compass_dk,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.subscr_bg,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.triframe_color,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.link_dot,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.bmap_bg,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.bmap_fg,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.triforce_cset,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.triframe_cset,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.overworld_map_cset,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.dungeon_map_cset,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.blueframe_cset,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_igetw_tile(&temp_misc.colors.triforce_tile,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_igetw_tile(&temp_misc.colors.triframe_tile,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_igetw_tile(&temp_misc.colors.overworld_map_tile,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_igetw_tile(&temp_misc.colors.dungeon_map_tile,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_igetw_tile(&temp_misc.colors.blueframe_tile,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_igetw_tile(&temp_misc.colors.HCpieces_tile,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.HCpieces_cset,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&temp_misc.colors.subscr_shadow,f,true))
    {
        return qe_invalid;
    }
    
    if(s_version < 2)
    {
        temp_misc.colors.msgtext = 0x01;
    }
    else
    {
        if(!p_getc(&temp_misc.colors.msgtext, f, true))
        {
            return qe_invalid;
        }
    }
    
    if(keepdata==true)
    {
        memcpy(Misc, &temp_misc, sizeof(temp_misc));
    }
    
    return 0;
}

int readgameicons(PACKFILE *f, zquestheader *, miscQdata *Misc, bool keepdata)
{
    miscQdata temp_misc;
    word s_version=0, s_cversion=0;
    byte icons;
    int tempsize=0;
    
    memcpy(&temp_misc,Misc,sizeof(temp_misc));
    
    //section version info
    if(!p_igetw(&s_version,f,true))
    {
        return qe_invalid;
    }
    
    //al_trace("Game icons version %d\n", s_version);
    if(!p_igetw(&s_cversion,f,true))
    {
        return qe_invalid;
    }
    
    
    //section size
    if(!p_igetl(&tempsize,f,true))
    {
        return qe_invalid;
    }
    
    //finally...  section data
    readsize=0;
    
    icons=4;
    
    for(int i=0; i<icons; i++)
    {
        if(!p_igetw_tile(&temp_misc.icons[i],f,true))
        {
            return qe_invalid;
        }
    }
    
    if(keepdata==true)
    {
        memcpy(Misc, &temp_misc, sizeof(temp_misc));
    }
    
    return 0;
}

int readmisc(PACKFILE *f, zquestheader *Header, miscQdata *Misc, bool keepdata)
{
    word maxinfos=256;
    word maxshops=256;
    word shops=16, infos=16, warprings=8, palcycles=256, windwarps=9, triforces=8, icons=4;
    word ponds=16, pondsize=72, expansionsize=98*2;
    byte tempbyte, padding;
    miscQdata temp_misc;
    word s_version=0, s_cversion=0;
    word swaptmp;
    int tempsize=0;
    
    memcpy(&temp_misc,Misc,sizeof(temp_misc));
    
    for(int i=0; i<maxshops; ++i)
    {
        memset(&temp_misc.shop, 0, sizeof(shoptype)*256);
    }
    
    for(int i=0; i<maxinfos; ++i)
    {
        memset(&temp_misc.info, 0, sizeof(infotype)*256);
    }
    
    if(Header->zelda_version > 0x192)
    {
        //section version info
        if(!p_igetw(&s_version,f,true))
        {
            return qe_invalid;
        }
        
        //al_trace("Misc. data version %d\n", s_version);
        if(!p_igetw(&s_cversion,f,true))
        {
            return qe_invalid;
        }
        
        
        //section size
        if(!p_igetl(&tempsize,f,true))
        {
            return qe_invalid;
        }
    }
    
    //finally...  section data
    readsize=0;
    
    //shops
    if(Header->zelda_version > 0x192)
    {
        if(!p_igetw(&shops,f,true))
        {
            return qe_invalid;
        }
        
    }
    
    for(int i=0; i<shops; i++)
    {
        if(s_version > 6)
        {
            if(!pfread(temp_misc.shop[i].name,sizeof(temp_misc.shop[i].name),f,true))
            {
                return qe_invalid;
            }
        }
        
        for(int j=0; j<3; j++)
        {
            if(!p_getc(&temp_misc.shop[i].item[j],f,true))
            {
                return qe_invalid;
            }
            
            if(s_version < 4)
            {
                temp_misc.shop[i].hasitem[j] = (temp_misc.shop[i].item[j] == 0) ? 0 : 1;
            }
        }
        
        if(Header->zelda_version < 0x193)
        {
            if(!p_getc(&tempbyte,f,true))
            {
                return qe_invalid;
            }
        }
        
        for(int j=0; j<3; j++)
        {
            if(!p_igetw(&temp_misc.shop[i].price[j],f,true))
            {
                return qe_invalid;
            }
        }
        
        if(s_version > 3)
        {
            for(int j=0; j<3; j++)
            {
                if(!p_getc(&temp_misc.shop[i].hasitem[j],f,true))
                    return qe_invalid;
            }
        }
    }
    
    //filter all the 0 items to the end (yeah, bubble sort; sue me)
    for(int i=0; i<maxshops; ++i)
    {
        for(int j=0; j<3-1; j++)
        {
            for(int k=0; k<2-j; k++)
            {
                if(temp_misc.shop[i].hasitem[k]==0)
                {
                    swaptmp = temp_misc.shop[i].item[k];
                    temp_misc.shop[i].item[k] = temp_misc.shop[i].item[k+1];
                    temp_misc.shop[i].item[k+1] = swaptmp;
                    swaptmp = temp_misc.shop[i].price[k];
                    temp_misc.shop[i].price[k] = temp_misc.shop[i].price[k+1];
                    temp_misc.shop[i].price[k+1] = swaptmp;
                    swaptmp = temp_misc.shop[i].hasitem[k];
                    temp_misc.shop[i].hasitem[k] = temp_misc.shop[i].hasitem[k+1];
                    temp_misc.shop[i].hasitem[k+1] = swaptmp;
                }
            }
        }
    }
    
    //infos
    if(Header->zelda_version > 0x192)
    {
        if(!p_igetw(&infos,f,true))
        {
            return qe_invalid;
        }
    }
    
    for(int i=0; i<infos; i++)
    {
        if(s_version > 6)
        {
            if(!pfread(temp_misc.info[i].name,sizeof(temp_misc.info[i].name),f,true))
            {
                return qe_invalid;
            }
        }
        
        for(int j=0; j<3; j++)
        {
            if((Header->zelda_version < 0x192)||
                    ((Header->zelda_version == 0x192)&&(Header->build<146)))
            {
                if(!p_getc(&tempbyte,f,true))
                {
                    return qe_invalid;
                }
                
                temp_misc.info[i].str[j]=tempbyte;
            }
            else
            {
                if(!p_igetw(&temp_misc.info[i].str[j],f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        if(Header->zelda_version < 0x193)
        {
            if(!p_getc(&tempbyte,f,true))
            {
                return qe_invalid;
            }
        }
        
        if((Header->zelda_version == 0x192)&&(Header->build>145))
        {
            if(!p_getc(&padding,f,true))
            {
                return qe_invalid;
            }
        }
        
        for(int j=0; j<3; j++)
        {
            if(!p_igetw(&temp_misc.info[i].price[j],f,true))
            {
                return qe_invalid;
            }
        }
    }
    
    //filter all the 0 strings to the end (yeah, bubble sort; sue me)
    for(int i=0; i<maxinfos; ++i)
    {
        for(int j=0; j<3-1; j++)
        {
            for(int k=0; k<2-j; k++)
            {
                if(temp_misc.info[i].str[k]==0)
                {
                    swaptmp = temp_misc.info[i].str[k];
                    temp_misc.info[i].str[k] = temp_misc.info[i].str[k+1];
                    temp_misc.info[i].str[k+1] = swaptmp;
                    swaptmp = temp_misc.info[i].price[k];
                    temp_misc.info[i].price[k] = temp_misc.info[i].price[k+1];
                    temp_misc.info[i].price[k+1] = swaptmp;
                }
            }
        }
    }
    
    
    //warp rings
    if(s_version > 5)
        warprings++;
        
    if(Header->zelda_version > 0x192)
    {
        if(!p_igetw(&warprings,f,true))
        {
            return qe_invalid;
        }
    }
    
    for(int i=0; i<warprings; i++)
    {
        for(int j=0; j<8+((s_version > 5)?1:0); j++)
        {
            if(s_version <= 3)
            {
                if(!p_getc(&tempbyte,f,true))
                {
                    return qe_invalid;
                }
                
                temp_misc.warp[i].dmap[j]=(word)tempbyte;
            }
            else
            {
                if(!p_igetw(&temp_misc.warp[i].dmap[j],f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        for(int j=0; j<8+((s_version > 5)?1:0); j++)
        {
            if(!p_getc(&temp_misc.warp[i].scr[j],f,true))
            {
                return qe_invalid;
            }
        }
        
        if(!p_getc(&temp_misc.warp[i].size,f,true))
        {
            return qe_invalid;
        }
        
        if(Header->zelda_version < 0x193)
        {
            if(!p_getc(&tempbyte,f,true))
            {
                return qe_invalid;
            }
        }
    }
    
    //palette cycles
    if(Header->zelda_version < 0x193)                         //in 1.93+, palette cycling is saved with the palettes
    {
        for(int i=0; i<256; i++)
        {
            for(int j=0; j<3; j++)
            {
                temp_misc.cycles[i][j].first=0;
                temp_misc.cycles[i][j].count=0;
                temp_misc.cycles[i][j].speed=0;
            }
        }
        
        if((Header->zelda_version < 0x192)||
                ((Header->zelda_version == 0x192)&&(Header->build<73)))
        {
            palcycles=16;
        }
        
        for(int i=0; i<palcycles; i++)
        {
            for(int j=0; j<3; j++)
            {
                if(!p_getc(&temp_misc.cycles[i][j].first,f,true))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&temp_misc.cycles[i][j].count,f,true))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&temp_misc.cycles[i][j].speed,f,true))
                {
                    return qe_invalid;
                }
            }
        }
    }
    
    
    
    //Wind warps are now just another warp ring.
    if(s_version <= 5)
    {
        if(Header->zelda_version > 0x192)
        {
            if(!p_igetw(&windwarps,f,true))
            {
                return qe_invalid;
            }
        }
        
        for(int i=0; i<windwarps; i++)
        {
            if(s_version <= 3)
            {
                if(!p_getc(&tempbyte,f,true))
                {
                    return qe_invalid;
                }
                
                temp_misc.warp[8].dmap[i]=tempbyte;
            }
            else
            {
                if(!p_igetw(&temp_misc.warp[8].dmap[i],f,true))
                {
                    return qe_invalid;
                }
            }
            
            if(!p_getc(&temp_misc.warp[8].scr[i],f,true))
            {
                return qe_invalid;
            }
            
            temp_misc.warp[8].size = 9;
            
            if(s_version == 5)
            {
                if(!p_getc(&tempbyte,f,true))
                {
                    return qe_invalid;
                }
            }
        }
    }
    
    
    //triforce pieces
    for(int i=0; i<triforces; i++)
    {
        if(!p_getc(&temp_misc.triforce[i],f,true))
        {
            return qe_invalid;
        }
    }
    
    //misc color data
    if(s_version<3)
    {
        if(!p_getc(&temp_misc.colors.text,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.caption,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.overw_bg,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.dngn_bg,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.dngn_fg,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.cave_fg,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.bs_dk,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.bs_goal,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.compass_lt,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.compass_dk,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.subscr_bg,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.triframe_color,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.link_dot,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.bmap_bg,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.bmap_fg,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.triforce_cset,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.triframe_cset,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.overworld_map_cset,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.dungeon_map_cset,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.blueframe_cset,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetw_tile(&temp_misc.colors.triforce_tile,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetw_tile(&temp_misc.colors.triframe_tile,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetw_tile(&temp_misc.colors.overworld_map_tile,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetw_tile(&temp_misc.colors.dungeon_map_tile,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetw_tile(&temp_misc.colors.blueframe_tile,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetw_tile(&temp_misc.colors.HCpieces_tile,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_misc.colors.HCpieces_cset,f,true))
        {
            return qe_invalid;
        }
        
        temp_misc.colors.msgtext = 0x01;
        
        if(Header->zelda_version < 0x193)
        {
            for(int i=0; i<7; i++)
            {
                if(!p_getc(&tempbyte,f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        if((Header->zelda_version == 0x192)&&(Header->build>145))
        {
            for(int i=0; i<256; i++)
            {
                if(!p_getc(&tempbyte,f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        if(s_version>1)
        {
            if(!p_getc(&temp_misc.colors.subscr_shadow,f,true))
            {
                return qe_invalid;
            }
        }
        
        //save game icons
        if((Header->zelda_version < 0x192)||
                ((Header->zelda_version == 0x192)&&(Header->build<73)))
        {
            icons=3;
        }
        
        for(int i=0; i<icons; i++)
        {
            if(!p_igetw_tile(&temp_misc.icons[i],f,true))
            {
                return qe_invalid;
            }
        }
    }
    
    if((Header->zelda_version < 0x192)||
            ((Header->zelda_version == 0x192)&&(Header->build<30)))
    {
        if(keepdata==true)
        {
            memcpy(Misc, &temp_misc, sizeof(temp_misc));
        }
        
        return 0;
    }
    
    //pond information
    if(Header->zelda_version < 0x193)
    {
        if((Header->zelda_version == 0x192)&&(Header->build<146))
        {
            pondsize=25;
        }
        
        for(int i=0; i<ponds; i++)
        {
            for(int j=0; j<pondsize; j++)
            {
                if(!p_getc(&tempbyte,f,true))
                {
                    return qe_invalid;
                    
                }
            }
        }
    }
    
    //end string
    if((Header->zelda_version < 0x192)||
            ((Header->zelda_version == 0x192)&&(Header->build<146)))
    {
        if(!p_getc(&tempbyte,f,true))
        {
            return qe_invalid;
        }
        
        temp_misc.endstring=tempbyte;
        
        if(!p_getc(&tempbyte,f,true))
        {
            return qe_invalid;
        }
    }
    else
    {
        if(!p_igetw(&temp_misc.endstring,f,true))
        {
            return qe_invalid;
        }
    }
    
    //expansion
    if(Header->zelda_version < 0x193)
    {
        if((Header->zelda_version == 0x192)&&(Header->build<73))
        {
            expansionsize=99*2;
        }
        
        for(int i=0; i<expansionsize; i++)
        {
            if(!p_getc(&tempbyte,f,true))
            {
                return qe_invalid;
            }
        }
    }
    
    
    if(keepdata==true)
    {
        memcpy(Misc, &temp_misc, sizeof(temp_misc));
    }
    
    return 0;
}

int readlinksprites2(PACKFILE *f, int v_linksprites, int cv_linksprites, bool keepdata)
{
    //these are here to bypass compiler warnings about unused arguments
    cv_linksprites=cv_linksprites;
    
    if(keepdata)
    {
        zinit.link_swim_speed=67; //default
        setuplinktiles(zinit.linkanimationstyle);
    }
    
    if(v_linksprites>=0)
    {
        word tile, tile2;
        byte flip, extend, dummy_byte;
        
        for(int i=0; i<4; i++)
        {
            if(!p_igetw(&tile,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&flip,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&extend,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(keepdata)
            {
                walkspr[i][spr_tile]=(int)tile;
                walkspr[i][spr_flip]=(int)flip;
                walkspr[i][spr_extend]=(int)extend;
            }
        }
        
        for(int i=0; i<4; i++)
        {
            if(!p_igetw(&tile,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&flip,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&extend,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(keepdata)
            {
                stabspr[i][spr_tile]=(int)tile;
                stabspr[i][spr_flip]=(int)flip;
                stabspr[i][spr_extend]=(int)extend;
            }
        }
        
        for(int i=0; i<4; i++)
        {
            if(!p_igetw(&tile,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&flip,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&extend,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(keepdata)
            {
                slashspr[i][spr_tile]=(int)tile;
                slashspr[i][spr_flip]=(int)flip;
                slashspr[i][spr_extend]=(int)extend;
            }
        }
        
        for(int i=0; i<4; i++)
        {
            if(!p_igetw(&tile,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&flip,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&extend,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(keepdata)
            {
                floatspr[i][spr_tile]=(int)tile;
                floatspr[i][spr_flip]=(int)flip;
                floatspr[i][spr_extend]=(int)extend;
            }
        }
        
        if(v_linksprites>1)
        {
            for(int i=0; i<4; i++)
            {
                if(!p_igetw(&tile,f,keepdata))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&flip,f,keepdata))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&extend,f,keepdata))
                {
                    return qe_invalid;
                }
                
                if(keepdata)
                {
                    swimspr[i][spr_tile]=(int)tile;
                    swimspr[i][spr_flip]=(int)flip;
                    swimspr[i][spr_extend]=(int)extend;
                }
            }
        }
        
        for(int i=0; i<4; i++)
        {
            if(!p_igetw(&tile,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&flip,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&extend,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(keepdata)
            {
                divespr[i][spr_tile]=(int)tile;
                divespr[i][spr_flip]=(int)flip;
                divespr[i][spr_extend]=(int)extend;
            }
        }
        
        for(int i=0; i<4; i++)
        {
            if(!p_igetw(&tile,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&flip,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&extend,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(keepdata)
            {
                poundspr[i][spr_tile]=(int)tile;
                poundspr[i][spr_flip]=(int)flip;
                poundspr[i][spr_extend]=(int)extend;
            }
        }
        
        if(!p_igetw(&tile,f,keepdata))
        {
            return qe_invalid;
        }
        
        flip=0;
        
        if(v_linksprites>0)
        {
            if(!p_getc(&flip,f,keepdata))
            {
                return qe_invalid;
            }
        }
        
        if(!p_getc(&extend,f,keepdata))
        {
            return qe_invalid;
        }
        
        if(keepdata)
        {
            castingspr[spr_tile]=(int)tile;
            castingspr[spr_flip]=(int)flip;
            castingspr[spr_extend]=(int)extend;
        }
        
        if(v_linksprites>0)
        {
            for(int i=0; i<2; i++)
            {
                for(int j=0; j<2; j++)
                {
                    if(!p_igetw(&tile,f,keepdata))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_getc(&flip,f,keepdata))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_getc(&extend,f,keepdata))
                    {
                        return qe_invalid;
                    }
                    
                    if(keepdata)
                    {
                        holdspr[i][j][spr_tile]=(int)tile;
                        holdspr[i][j][spr_flip]=(int)flip;
                        holdspr[i][j][spr_extend]=(int)extend;
                    }
                }
            }
        }
        else
        {
            for(int i=0; i<2; i++)
            {
                if(!p_igetw(&tile,f,keepdata))
                {
                    return qe_invalid;
                }
                
                if(!p_igetw(&tile2,f,keepdata))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&extend,f,keepdata))
                {
                    return qe_invalid;
                }
                
                if(keepdata)
                {
                    holdspr[i][spr_hold1][spr_tile]=(int)tile;
                    holdspr[i][spr_hold1][spr_flip]=(int)flip;
                    holdspr[i][spr_hold1][spr_extend]=(int)extend;
                    holdspr[i][spr_hold2][spr_tile]=(int)tile2;
                    holdspr[i][spr_hold1][spr_flip]=(int)flip;
                    holdspr[i][spr_hold2][spr_extend]=(int)extend;
                }
            }
        }
        
        if(v_linksprites>2)
        {
            for(int i=0; i<4; i++)
            {
                if(!p_igetw(&tile,f,keepdata))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&flip,f,keepdata))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&extend,f,keepdata))
                {
                    return qe_invalid;
                }
                
                if(keepdata)
                {
                    jumpspr[i][spr_tile]=(int)tile;
                    jumpspr[i][spr_flip]=(int)flip;
                    jumpspr[i][spr_extend]=(int)extend;
                }
            }
        }
        
        if(v_linksprites>3)
        {
            for(int i=0; i<4; i++)
            {
                if(!p_igetw(&tile,f,keepdata))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&flip,f,keepdata))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&extend,f,keepdata))
                {
                    return qe_invalid;
                }
                
                if(keepdata)
                {
                    chargespr[i][spr_tile]=(int)tile;
                    chargespr[i][spr_flip]=(int)flip;
                    chargespr[i][spr_extend]=(int)extend;
                }
            }
        }
        
        if(v_linksprites>4)
        {
            if(!p_getc(&dummy_byte,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(keepdata)
            {
                zinit.link_swim_speed=(byte)dummy_byte;
            }
        }
    }
    
    return 0;
}

int readlinksprites(PACKFILE *f, zquestheader *Header, bool keepdata)
{
    //these are here to bypass compiler warnings about unused arguments
    Header=Header;
    
    dword dummy;
    word s_version=0, s_cversion=0;
    
    //section version info
    if(!p_igetw(&s_version,f,true))
    {
        return qe_invalid;
    }
    
    //al_trace("Link sprites version %d\n", s_version);
    if(!p_igetw(&s_cversion,f,true))
    {
        return qe_invalid;
    }
    
    //section size
    if(!p_igetl(&dummy,f,true))
    {
        return qe_invalid;
    }
    
    return readlinksprites2(f, s_version, dummy, keepdata);
}
