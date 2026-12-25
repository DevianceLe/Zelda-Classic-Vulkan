//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  guys_text.cpp
//
//  A room's guy: prices, setting up the room, and the messages on the screen.
//  (part of guys.cpp until X.18)
//
//--------------------------------------------------------

#include "guys_local.h"

void moneysign()
{
    additem(48,108,iRupy,ipDUMMY);
    //  textout(scrollbuf,zfont,"X",64,112,CSET(0)+1);
    set_clip_state(pricesdisplaybuf, 0);
    textout_ex(pricesdisplaybuf,zfont,"X",64,112,CSET(0)+1,-1);
}

void putprices(bool sign)
{
    // refresh what's under the prices
    // for(int i=5; i<12; i++)
    //   putcombo(scrollbuf,i<<4,112,tmpscr->data[112+i],tmpscr->cpage);
    
    rectfill(pricesdisplaybuf, 72, 112, pricesdisplaybuf->w-1, pricesdisplaybuf->h-1, 0);
    int step=32;
    int x=80;
    
    if(prices[2]==0)
    {
        step<<=1;
        
        if(prices[1]==0)
        {
            x=112;
        }
    }
    
    for(int i=0; i<3; i++)
    {
        // Kind of stupid, but it works: 100000 is used to indicate that an item
        // has a price of zero rather than there being no item.
        // 100000 isn't a valid price, so this doesn't cause problems.
        if(prices[i]!=0 && prices[i]<100000)
        {
            char buf[8];
            sprintf(buf,sign?"%+3d":"%3d",prices[i]);
            
            int l=(int)strlen(buf);
            set_clip_state(pricesdisplaybuf, 0);
            textout_ex(pricesdisplaybuf,zfont,buf,x-(l>3?(l-3)<<3:0),112,CSET(0)+1,-1);
        }
        
        x+=step;
    }
}

// 2.55+ bottle shop (upstream's rBOTTLESHOP): up to three fills, each shown as its combo's
// tile on a dummy item; buying one fills an empty bottle (LinkClass::checkitems).
static void q30_setup_bottle_shop(int shop)
{
    const Q30BottleShop *bs = q30_bottle_shop(shop);

    if(!bs)
        return;

    int count = 0;
    int base  = 88;
    int step  = 5;

    moneysign();

    for(int i=0; i<3; ++i)
    {
        if(bs->fill[count] != 0)
            ++count;
        else
            break;
    }

    if(count==1)
        base = 88+32;

    if(count==2)
        step = 6;

    for(int i=0; i<count; i++)
    {
        additem((i<<step)+base, 89, 0, ipHOLDUP+ipFADE+ipCHECK);   // item 0 as the dummy, as upstream
        item *it = (item*)items.spr(items.Count()-1);
        const newcombo &cmb = combobuf[bs->comb[i]];
        it->PriceIndex = i;
        it->o_tile = it->tile = cmb.tile;
        it->o_cset = bs->cset[i];
        it->cs = it->o_cset & 15;
        it->o_speed = cmb.speed;
        it->o_delay = 0;
        it->frames = cmb.frames;
        it->flip = cmb.flip;
        it->anim = true;
        it->flash = false;
        it->twohand = false;
        it->txsz = it->tysz = 1;

        prices[i] = bs->price[i];
        if(prices[i]==0)
            prices[i]=100000; // So putprices() knows there's an item here and positions the price correctly
        int itemid = current_item_id(itype_wealthmedal);

        if(itemid>=0 && prices[i]!=100000)
        {
            if(itemsbuf[itemid].flags & ITEM_FLAG1)
                prices[i]=((prices[i]*itemsbuf[itemid].misc1)/100);
            else
                prices[i]+=itemsbuf[itemid].misc1;
            prices[i]=vbound(prices[i], 0, 99999);
            if(prices[i]==0)
                prices[i]=100000;
        }

        if(bs->price[i]>1 && prices[i]<1)
            prices[i]=1;
    }
}

void q30_msg_from_return_screen();     // q30_msg.cpp

// Setting up special rooms
// Also called when the Letter is used successfully.
void setupscreen()
{
    boughtsomething=false;
    int t=currscr<128?0:1;
    word str=tmpscr[t].str;
    int q30_shop = -1;

    if(q30_bottle_shop_here(&q30_shop))
        q30_setup_bottle_shop(q30_shop);

    // Prices are already set to 0 in dowarp()
    switch(tmpscr[t].room)
    {
    case rSP_ITEM:                                          // special item
        additem(120,89,tmpscr[t].catchall,ipONETIME2+ipHOLDUP+ipCHECK);
        break;
        
    case rINFO:                                             // pay for info
    {
        int count = 0;
        int base  = 88;
        int step  = 5;
        
        moneysign();
        
        for(int i=0; i<3; i++)
        {
            if(q30_room_info(tmpscr[t].catchall).str[i])
            {
                ++count;
            }
            else
                break;
        }
        
        if(count)
        {
            if(count==1)
            {
                base = 88+32;
            }
            
            if(count==2)
            {
                step = 6;
            }
            
            for(int i=0; i < count; i++)
            {
                additem((i << step)+base, 89, iRupy, ipMONEY + ipDUMMY);
                ((item*)items.spr(items.Count()-1))->PriceIndex = i;
                prices[i] = -(q30_room_info(tmpscr[t].catchall).price[i]);
                if(prices[i]==0)
                    prices[i]=100000; // So putprices() knows there's an item here and positions the price correctly
                int itemid = current_item_id(itype_wealthmedal);
                
                if(itemid>=0 && prices[i]!=100000)
                {
                    if(itemsbuf[itemid].flags & ITEM_FLAG1)
                        prices[i]=((prices[i]*itemsbuf[itemid].misc1)/100);
                    else
                        prices[i]-=itemsbuf[itemid].misc1;
                    prices[i]=vbound(prices[i], -99999, 0);
                    if(prices[i]==0)
                        prices[i]=100000;
                }
                
                if((q30_room_info(tmpscr[t].catchall).price[i])>1 && prices[i]>-1 && prices[i]!=100000)
                    prices[i]=-1;
            }
        }
        
        break;
    }
    
    case rMONEY:                                            // secret money
        additem(120,89,iRupy,ipONETIME+ipDUMMY+ipMONEY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 0;
        break;
        
    case rGAMBLE:                                           // gambling
        prices[0]=prices[1]=prices[2]=-10;
        moneysign();
        additem(88,89,iRupy,ipMONEY+ipDUMMY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 0;
        additem(120,89,iRupy,ipMONEY+ipDUMMY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 1;
        additem(152,89,iRupy,ipMONEY+ipDUMMY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 2;
        break;
        
    case rREPAIR:                                           // door repair
        setmapflag();
        //  }
        repaircharge=tmpscr[t].catchall;
        break;
        
    case rMUPGRADE:                                         // upgrade magic
        adjustmagic=true;
        break;
        
    case rLEARNSLASH:                                       // learn slash attack
        learnslash=true;
        break;
        
    case rRP_HC:                                            // heart container or red potion
        additem(88,89,iRPotion,ipONETIME2+ipHOLDUP+ipFADE);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 0;
        additem(152,89,iHeartC,ipONETIME2+ipHOLDUP+ipFADE);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 1;
        break;
        
    case rP_SHOP:                                           // potion shop
        if(current_item(itype_letter)<i_letter_used)
        {
            str=0;
            break;
        }
        
        // fall through
        
    case rTAKEONE:                                          // take one
    case rSHOP:                                             // shop
    {
        int count = 0;
        int base  = 88;
        int step  = 5;
        
        if(tmpscr[t].room != rTAKEONE)
            moneysign();
            
        //count and align the stuff
        for(int i=0; i<3; ++i)
        {
            if(q30_room_shop(tmpscr[t].catchall).hasitem[count] != 0)
            {
                ++count;
            }
            else
            {
                break;
            }
        }
        
        if(count==1)
        {
            base = 88+32;
        }
        
        if(count==2)
        {
            step = 6;
        }
        
        for(int i=0; i<count; i++)
        {
            // (q30_shop_item: QMisc's byte, or a 2.55/3.0 quest's item of 256 and up)
            additem((i<<step)+base, 89, q30_shop_item(tmpscr[t].catchall, i), ipHOLDUP+ipFADE+(tmpscr[t].room == rTAKEONE ? ipONETIME2 : ipCHECK));
            ((item*)items.spr(items.Count()-1))->PriceIndex = i;
            
            if(tmpscr[t].room != rTAKEONE)
            {
                prices[i] = q30_room_shop(tmpscr[t].catchall).price[i];
                if(prices[i]==0)
                    prices[i]=100000; // So putprices() knows there's an item here and positions the price correctly
                int itemid = current_item_id(itype_wealthmedal);
                
                if(itemid>=0 && prices[i]!=100000)
                {
                    if(itemsbuf[itemid].flags & ITEM_FLAG1)
                        prices[i]=((prices[i]*itemsbuf[itemid].misc1)/100);
                    else
                        prices[i]+=itemsbuf[itemid].misc1;
                    prices[i]=vbound(prices[i], 0, 99999);
                    if(prices[i]==0)
                        prices[i]=100000;
                }
                
                if((q30_room_shop(tmpscr[t].catchall).price[i])>1 && prices[i]<1)
                    prices[i]=1;
            }
        }
        
        break;
    }
    
    case rBOMBS:                                            // more bombs
        additem(120,89,iRupy,ipDUMMY+ipMONEY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 0;
        prices[0]=-tmpscr[t].catchall;
        break;
        
    case rARROWS:                                            // more arrows
        additem(120,89,iRupy,ipDUMMY+ipMONEY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 0;
        prices[0]=-tmpscr[t].catchall;
        break;
        
    case rSWINDLE:                                          // leave heart container or money
        additem(88,89,iHeartC,ipDUMMY+ipMONEY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 0;
        prices[0]=-1;
        additem(152,89,iRupy,ipDUMMY+ipMONEY);
        ((item*)items.spr(items.Count()-1))->PriceIndex = 1;
        prices[1]=-tmpscr[t].catchall;
        break;
        
    }
    
    if(tmpscr[t].room == rBOMBS || tmpscr[t].room == rARROWS)
    {
        int i = (tmpscr[t].room == rSWINDLE ? 1 : 0);
        int itemid = current_item_id(itype_wealthmedal);
        
        if(itemid >= 0)
        {
            if(itemsbuf[itemid].flags & ITEM_FLAG1)
                prices[i]*=(itemsbuf[itemid].misc1/100.0);
            else
                prices[i]+=itemsbuf[itemid].misc1;
        }
        
        if(tmpscr[t].catchall>1 && prices[i]>-1)
            prices[i]=-1;
    }
    
    putprices(false);
    
    if(str)
    {
        donewmsg(str);
        q30_msg_from_return_screen();   // (2.55/3.0: the guy's string is the screen's outside, in a cave)
    }
    else
    {
        Link.unfreeze();
    }
}

// The text of string str as the message code reads it. A 3.0 string longer than 2.53's
// MSGSIZE keeps its whole text beside MsgStrings (q30_msg_long_text) and reads up to
// Q30_MSG_TEXT_MAX; every other string is MsgStrings[str].s, as before.
static inline char *msgtext(int str)
{
    char *t = q30_msg_long_text(str);
    return t ? t : MsgStrings[str].s;
}

static inline int msgsize(int str)
{
    return q30_msg_long_text(str) ? Q30_MSG_TEXT_MAX : MSGSIZE;
}

// Whether a space that would run past the right edge (while the cursor is still inside it)
// starts a new line. 2.53 asks of s3, the word printed last; upstream (msg_layout::
// char_wrap_needed) asks of the space itself, so it stays on the line and the next one wraps.
static inline bool msg_space_wraps(const char *s3)
{
    return q30_active() ? false : strcmp(s3," ")!=0;
}

// Increments msgptr and returns the control code argument pointed at.
word grab_next_argument()
{
    byte val=msgtext(msgstr)[++msgptr]-1;
    word ret=val;
    
    // If an argument is succeeded by 255, then it's a three-byte argument -
    // between 254 and 65535 (or whatever the maximum actually is)
    if((unsigned char)(msgtext(msgstr)[msgptr+1]) == 255)
    {
        val=msgtext(msgstr)[msgptr+2];
        word next=val;
        ret += 254*next;
        msgptr+=2;
    }
    
    return ret;
}

bool parsemsgcode()
{
    if(msgptr>=msgsize(msgstr)-2) return false;
    
    switch(msgtext(msgstr)[msgptr]-1)
    {
    case MSGC_NEWLINE:
        cursor_y += text_height(msgfont) + MsgStrings[msgstr].vspace;
        cursor_x=0;
        return true;
        
    case MSGC_COLOUR:
    {
        int cset = (grab_next_argument());
        msgcolour = CSET(cset)+(grab_next_argument());
        return true;
    }
    
    case MSGC_SPEED:
        msgspeed=grab_next_argument();
        return true;
        
    case MSGC_CTRUP:
    {
        int a1 = grab_next_argument();
        int a2 = grab_next_argument();
        game->change_counter(a2, a1);
        return true;
    }
    
    case MSGC_CTRDN:
    {
        int a1 = grab_next_argument();
        int a2 = grab_next_argument();
        game->change_counter(-a2, a1);
        return true;
    }
    
    case MSGC_CTRSET:
    {
        int a1 = grab_next_argument();
        int a2 = grab_next_argument();
        game->set_counter(vbound(a2, 0, game->get_maxcounter(a1)), a1);
        return true;
    }
    
    case MSGC_CTRUPPC:
    case MSGC_CTRDNPC:
    case MSGC_CTRSETPC:
    {
        int code = msgtext(msgstr)[msgptr]-1;
        int counter = grab_next_argument();
        int amount = grab_next_argument();
        amount = (int)(vbound(amount*0.01, 0, 1)*game->get_maxcounter(counter));
        
        if(code==MSGC_CTRDNPC)
            amount*=-1;
            
        if(code==MSGC_CTRSETPC)
            game->set_counter(amount, counter);
        else
            game->change_counter(amount, counter);
            
        return true;
    }
    
    case MSGC_GIVEITEM:
        getitem(grab_next_argument(), true);
        return true;
        
    case MSGC_TAKEITEM:
        takeitem(grab_next_argument());
        return true;
        
    case MSGC_SFX:
        sfx((int)grab_next_argument(),128);
        return true;
        
    case MSGC_MIDI:
    {
        int music = (int)(grab_next_argument());
        
        if(music==0)
            music_stop();
        else
            jukebox(music+(ZC_MIDI_COUNT-1));
            
        return true;
    }
    
    /*
        case MSGC_NAME:
          if (!((cBbtn()&&get_bit(quest_rules,qr_ALLOWMSGBYPASS)) || msgspeed==0))
            sfx(MsgStrings[msgstr].sfx);
          textprintf_ex(msgdisplaybuf,msgfont,((msgpos%24)<<3)+32,((msgpos/24)<<3)+zc_min(MsgStrings[msgstr].y,136)+8,msgcolour,-1,
                        "%s",game->get_name());
          return true;
    */
    case MSGC_GOTOIFRAND:
    {
        int odds = (int)(grab_next_argument());
        
        if(!((zc_game_rand()%(2*odds))/odds))
            goto switched;
            
        (void)grab_next_argument();
        return true;
    }
    
    case MSGC_GOTOIFGLOBAL:
    {
        int arg = (int)grab_next_argument();
        int d = zc_min(7,arg);
        int s = ((get_currdmap())<<7) + get_currscr()-(DMaps[get_currdmap()].type==dmOVERW ? 0 : DMaps[get_currdmap()].xoff);
        arg = (int)grab_next_argument();
        
        if(game->screen_d[s][d] >= arg)
            goto switched;
            
        (void)grab_next_argument();
        return true;
    }
    
    case MSGC_GOTOIF:
    {
        int it = (int)grab_next_argument();
        
        if(it<q30_items_end() && game->get_item(it))     // (a 2.55/3.0 quest's items past 255 too)
            goto switched;
            
        (void)grab_next_argument();
        return true;
    }
    
    case MSGC_GOTOIFCTR:
        if(game->get_counter(grab_next_argument())>=grab_next_argument())
            goto switched;
            
        (void)grab_next_argument();
        return true;
        
    case MSGC_GOTOIFCTRPC:
    {
        int counter = grab_next_argument();
        int amount = (int)(((grab_next_argument())/100)*game->get_maxcounter(counter));
        
        if(game->get_counter(counter)>=amount)
            goto switched;
            
        (void)grab_next_argument();
        return true;
    }
    
    case MSGC_GOTOIFTRICOUNT:
        if(TriforceCount() >= (int)(grab_next_argument()))
            goto switched;
            
        (void)grab_next_argument();
        return true;
        
    case MSGC_GOTOIFTRI:
    {
        int lev = (int)(grab_next_argument());
        
        if(lev<MAXLEVELS && game->lvlitems[lev]&liTRIFORCE)
            goto switched;
            
        (void)grab_next_argument();
        return true;
    }
    
#if 0
    
    case MSGC_GOTOIFYN:
    {
        bool done=false;
        int pos = 0;
        set_clip_state(msgdisplaybuf, 0);
        
        do // Copied from title.cpp...
        {
            int f=-1;
            bool done2=false;
            // TODO: Lower Y value limit
            textout_ex(msgdisplaybuf, msgfont,"YES",112,MsgStrings[msgstr].y+36,msgcolour,-1);
            textout_ex(msgdisplaybuf, msgfont,"NO",112,MsgStrings[msgstr].y+48,msgcolour,-1);
            
            do
            {
                load_control_state();
                
                if(f==-1)
                {
                    if(rUp())
                    {
                        sfx(WAV_CHINK);
                        pos=0;
                    }
                    
                    if(rDown())
                    {
                        sfx(WAV_CHINK);
                        pos=1;
                    }
                    
                    if(rSbtn()) ++f;
                }
                
                if(f>=0)
                {
                    if(++f == 65)
                        done2=true;
                        
                    if(!(f&3))
                    {
                        int c = (f&4) ? msgcolour : QMisc.colors.caption;
                        
                        switch(pos)
                        {
                        case 0:
                            textout_ex(msgdisplaybuf, msgfont,"YES",112,MsgStrings[msgstr].y+36,c,-1);
                            break;
                            
                        case 1:
                            textout_ex(msgdisplaybuf, msgfont,"NO",112,MsgStrings[msgstr].y+48,c,-1);
                            break;
                        }
                    }
                }
                
                rectfill(msgdisplaybuf,96,MsgStrings[msgstr].y+36,136,MsgStrings[msgstr].y+60,0);
                overtile8(msgdisplaybuf,2,96,(pos*16)+MsgStrings[msgstr].y+36,1,0);
                advanceframe(true);
            }
            while(!Quit && !done2);
            
            clear_bitmap(msgdisplaybuf);
            done=true;
        }
        while(!Quit && !done);
        
        if(pos==0)
            goto switched;
            
        ++msgptr;
        return true;
    }
    
#endif
switched:
    int lev = (int)(grab_next_argument());
    donewmsg(lev);
    msgptr--; // To counteract it being incremented after this routine is called.
    putprices(false);
    return true;
    }
    
    return false;
}

// Wraps the message string... probably.
void wrapmsgstr(char *s3)
{
    int j=0;

    if(MsgStrings[msgstr].stringflags & STRINGFLAG_WRAP)
    {
        if(msgspace)
        {
            // 2.55/3.0 (upstream's fix): another space after a space is not a word, so the
            // word after a run of spaces is still measured whole. 2.53 takes the space as an
            // empty word, and after an even run of spaces measures the next word a letter at a
            // time; 2.53 quests keep that, as their strings and replays were made with it.
            if(msgtext(msgstr)[msgptr] >= 32 && msgtext(msgstr)[msgptr] <= 126 &&
               !(msgtext(msgstr)[msgptr] == ' ' && q30_active()))
            {
                for(int k=0; msgtext(msgstr)[msgptr+k] && msgtext(msgstr)[msgptr+k] != ' '; k++)
                {
                    // (j < 144: s3 holds 145; only a 3.0 string's longer text can reach it)
                    if(msgtext(msgstr)[msgptr+k] >= 32 && msgtext(msgstr)[msgptr+k] <= 126 && j < 144) s3[j++] = msgtext(msgstr)[msgptr+k];
                }
                
                s3[j] = 0;
                msgspace = false;
            }
            else
            {
                s3[0] = msgtext(msgstr)[msgptr];
                s3[1] = 0;
            }
        }
        else
        {
            s3[0] = msgtext(msgstr)[msgptr];
            s3[1] = 0;
            
            if(s3[0] == ' ') msgspace=true;
        }
    }
    else
    {
        s3[0] = msgtext(msgstr)[msgptr];
        s3[1] = 0;
    }
}

// Returns true if the pointer is at a string's
// null terminator or a trailing space
bool atend(char *str)
{
    int i=0;
    
    while(str[i]==' ')
        i++;
        
    return str[i]=='\0';
}

// 2.55/3.0 (upstream's enqueued_str): a string to show after the current one ends, as an
// item's pickup string after a shop's. Only 2.55+ quests ever set it.
int q30_enqueued_str = 0;

void putmsg()
{
    if(!msgorig) msgorig=msgstr;

    if(linkedmsgclk>0)
    {
        if(linkedmsgclk==1)
        {
            if(cAbtn()||cBbtn())
            {
                msgstr=MsgStrings[msgstr].nextstring;

                if(!msgstr && q30_enqueued_str)
                {
                    msgstr = q30_enqueued_str;
                    q30_enqueued_str = 0;
                }

                if(!msgstr)
                {
                    msgfont=zfont;
                    
                    if(tmpscr->room!=rGRUMBLE)
                        blockpath=false;
                        
                    dismissmsg();
                    goto disappear;
                }
                
                donewmsg(msgstr);
                putprices(false);
            }
        }
        else
        {
            --linkedmsgclk;
        }
    }
    
    if(!msgstr || msgpos>=10000 || msgptr>=msgsize(msgstr) || cursor_y >= msg_h+q30_msg_height_extra(msgstr))
    {
        if(!msgstr)
            msgorig=0;
            
        msg_active = false;
        return;
    }
    
    msg_onscreen = true; // Now the message is onscreen (see donewmsg()).
    
    char s3[145];
    int tlength;
    
    // Bypass the string with the B button!
    if(((cBbtn())&&(get_bit(quest_rules,qr_ALLOWMSGBYPASS))) || msgspeed==0)
    {
        //finish writing out the string
        while(msgptr<msgsize(msgstr) && !atend(msgtext(msgstr)+msgptr))
        {
            if(msgspeed && !(cBbtn() && get_bit(quest_rules,qr_ALLOWMSGBYPASS)))
                goto breakout; // break out if message speed was changed to non-zero
            else if(!parsemsgcode())
            {
                if(cursor_y >= msg_h+q30_msg_height_extra(msgstr))
                    break;
                    
                wrapmsgstr(s3);
                
                if(msgtext(msgstr)[msgptr]==' ')
                {
                    tlength = msgfont->vtable->char_length(msgfont, msgtext(msgstr)[msgptr]) + MsgStrings[msgstr].hspace;
                    
                    if(cursor_x+tlength > msg_w+q30_msg_wrap_extra(msgstr) && ((cursor_x > msg_w+q30_msg_wrap_extra(msgstr) || !(MsgStrings[msgstr].stringflags & STRINGFLAG_WRAP)) ? true : strcmp(s3," ")!=0))
                    {
                        cursor_y += text_height(msgfont) + MsgStrings[msgstr].vspace;
                        cursor_x=0;
                    }
                    
                    textprintf_ex(msgbmpbuf,msgfont,cursor_x+q30_msg_text_x(msgstr),cursor_y+q30_msg_text_y(msgstr),msgcolour,-1,
                                  "%c",msgtext(msgstr)[msgptr]);
                    cursor_x+=tlength;
                }
                else
                {
                    tlength = text_length(msgfont, s3) + ((int)strlen(s3)*MsgStrings[msgstr].hspace);
                    
                    if(cursor_x+tlength > msg_w+q30_msg_wrap_extra(msgstr) && ((cursor_x > msg_w+q30_msg_wrap_extra(msgstr) || !(MsgStrings[msgstr].stringflags & STRINGFLAG_WRAP)) ? true : strcmp(s3," ")!=0))
                    {
                        cursor_y += text_height(msgfont) + MsgStrings[msgstr].vspace;
                        cursor_x=0;
                    }
                    
                    sfx(MsgStrings[msgstr].sfx);
                    textprintf_ex(msgbmpbuf,msgfont,cursor_x+q30_msg_text_x(msgstr),cursor_y+q30_msg_text_y(msgstr),msgcolour,-1,
                                  "%c",msgtext(msgstr)[msgptr]);
                    cursor_x += msgfont->vtable->char_length(msgfont, msgtext(msgstr)[msgptr]);
                    cursor_x += MsgStrings[msgstr].hspace;
                }
                
                msgpos++;
            }
            
            ++msgptr;
            
            if(atend(msgtext(msgstr)+msgptr))
            {
                if(MsgStrings[msgstr].nextstring)
                {
                    if(MsgStrings[MsgStrings[msgstr].nextstring].stringflags & STRINGFLAG_CONT)
                    {
                        msgstr=MsgStrings[msgstr].nextstring;
                        msgpos=msgptr=0;
                        msgfont=setmsgfont();
                    }
                }
            }
        }
        
        msgclk=72;
        msgpos=10000;
    }
    else
    {
breakout:

        if(((msgclk++)%(msgspeed+1)<msgspeed)&&((!cAbtn())||(!get_bit(quest_rules,qr_ALLOWFASTMSG))))
            return;
    }
    
    // Start writing the string
    if(msgptr == 0)
    {
        while(msgtext(msgstr)[msgptr]==' ')
        {
            tlength = msgfont->vtable->char_length(msgfont, msgtext(msgstr)[msgptr]) + MsgStrings[msgstr].hspace;
            
            if(cursor_x+tlength > msg_w+q30_msg_wrap_extra(msgstr) && ((cursor_x > msg_w+q30_msg_wrap_extra(msgstr) || !(MsgStrings[msgstr].stringflags & STRINGFLAG_WRAP)) ? 1 : msg_space_wraps(s3)))
            {
                cursor_y += text_height(msgfont) + MsgStrings[msgstr].vspace;
                cursor_x=0;
            }
            
            cursor_x+=tlength;
            ++msgptr;
            ++msgpos;
            
            // The "Continue From Previous" feature
            if(atend(msgtext(msgstr)+msgptr))
            {
                if(MsgStrings[msgstr].nextstring)
                {
                    if(MsgStrings[MsgStrings[msgstr].nextstring].stringflags & STRINGFLAG_CONT)
                    {
                        msgstr=MsgStrings[msgstr].nextstring;
                        msgpos=msgptr=0;
                        msgfont=setmsgfont();
                    }
                }
            }
        }
    }
    
    // Continue printing the string!
    if(!atend(msgtext(msgstr)+msgptr) && cursor_y < msg_h+q30_msg_height_extra(msgstr))
    {
        if(!parsemsgcode())
        {
            wrapmsgstr(s3);

            tlength = text_length(msgfont, s3) + ((int)strlen(s3)*MsgStrings[msgstr].hspace);


            if(cursor_x+tlength > msg_w+q30_msg_wrap_extra(msgstr) && ((cursor_x > msg_w+q30_msg_wrap_extra(msgstr) || !(MsgStrings[msgstr].stringflags & STRINGFLAG_WRAP)) ? true : strcmp(s3," ")!=0))
            {
                cursor_y += text_height(msgfont) + MsgStrings[msgstr].vspace;
                cursor_x=0;
                //if(space) s3[0]=0;
            }
            
            sfx(MsgStrings[msgstr].sfx);
            textprintf_ex(msgbmpbuf,msgfont,cursor_x+q30_msg_text_x(msgstr),cursor_y+q30_msg_text_y(msgstr),msgcolour,-1,
                          "%c",msgtext(msgstr)[msgptr]);
            cursor_x += msgfont->vtable->char_length(msgfont, msgtext(msgstr)[msgptr]);
            cursor_x += MsgStrings[msgstr].hspace;
            msgpos++;
        }
        
        msgptr++;
        
        if(atend(msgtext(msgstr)+msgptr))
        {
            if(MsgStrings[msgstr].nextstring)
            {
                if(MsgStrings[MsgStrings[msgstr].nextstring].stringflags & STRINGFLAG_CONT)
                {
                    msgstr=MsgStrings[msgstr].nextstring;
                    msgpos=msgptr=0;
                    msgfont=setmsgfont();
                }
            }
        }
        
        if((msgtext(msgstr)[msgptr]==' ') && (msgtext(msgstr)[msgptr+1]==' '))
            while(msgtext(msgstr)[msgptr]==' ')
            {
                // 2.55/3.0 (upstream): the word after a run of spaces is measured whole, so it
                // goes to the next line together rather than a letter at a time
                if(q30_active())
                    msgspace = true;

                tlength = msgfont->vtable->char_length(msgfont, msgtext(msgstr)[msgptr]) + MsgStrings[msgstr].hspace;
                
                if(cursor_x+tlength > msg_w+q30_msg_wrap_extra(msgstr) && ((cursor_x > msg_w+q30_msg_wrap_extra(msgstr) || !(MsgStrings[msgstr].stringflags & STRINGFLAG_WRAP)) ? true : msg_space_wraps(s3)))
                {
                    cursor_y += text_height(msgfont) + MsgStrings[msgstr].vspace;
                    cursor_x=0;
                }
                
                cursor_x+=tlength;
                ++msgpos;
                ++msgptr;
                
                if(atend(msgtext(msgstr)+msgptr))
                {
                    if(MsgStrings[msgstr].nextstring)
                    {
                        if(MsgStrings[MsgStrings[msgstr].nextstring].stringflags & STRINGFLAG_CONT)
                        {
                            msgstr=MsgStrings[msgstr].nextstring;
                            msgpos=msgptr=0;
                            msgfont=setmsgfont();
                        }
                    }
                }
            }
    }
    
    // Done printing the string
    if((msgpos>=10000 || msgptr>=msgsize(msgstr) || cursor_y >= msg_h+q30_msg_height_extra(msgstr) || atend(msgtext(msgstr)+msgptr)) && !linkedmsgclk)
    {
        while(parsemsgcode()) // Finish remaining control codes
            ;
            
        // Go to next string, or make it disappear by going to string 0.
        if(MsgStrings[msgstr].nextstring!=0 || get_bit(quest_rules,qr_MSGDISAPPEAR) || q30_enqueued_str)
        {
            linkedmsgclk=51;
        }
        
        if(MsgStrings[msgstr].nextstring==0)
        {
            if(!get_bit(quest_rules,qr_MSGDISAPPEAR))
            {
disappear:
                msg_active = false;
                Link.finishedmsg();
            }
            
            if(repaircharge)
            {
                //       if (get_bit(quest_rules,qr_REPAIRFIX)) {
                //         fixed_door=true;
                //       }
                game->change_drupy(-tmpscr[currscr<128?0:1].catchall);
                repaircharge = 0;
            }
            
            if(adjustmagic)
            {
                if(game->get_magicdrainrate())
                    game->set_magicdrainrate(1);
                    
                adjustmagic = false;
                sfx(WAV_SCALE);
                setmapflag();
            }
            
            if(learnslash)
            {
                game->set_canslash(1);
                learnslash = false;
                sfx(WAV_SCALE);
                setmapflag();
            }
        }
    }
}

int message_more_y()
{
    //Is the flag ticked, do we really want a message more y larger than 160?
    int msgy=zc_min((zinit.msg_more_is_offset==0)?zinit.msg_more_y:zinit.msg_more_y+MsgStrings[msgstr].y ,160);
    msgy+=playing_field_offset;
    return msgy;
}
