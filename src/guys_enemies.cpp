//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  guys_enemies.cpp
//
//  The enemies, each with its own behavior: from fires and Tektites to Wizzrobes.
//  (part of guys.cpp until X.18)
//
//--------------------------------------------------------

#include "guys_local.h"

int wpnsfx(int wpn)
{
    switch(wpn)
    {
    case ewFireTrail:
    case ewFlame:
    case ewFlame2Trail:
    case ewFlame2:
        return WAV_FIRE;
        
    case ewWind:
    case ewMagic:
        return WAV_WAND;
        
    case ewIce:
        return WAV_ZN1ICE;
        
    case ewRock:
        if(get_bit(quest_rules,qr_MORESOUNDS)) return WAV_ZN1ROCK;
        
    case ewFireball2:
    case ewFireball:
        if(get_bit(quest_rules,qr_MORESOUNDS)) return WAV_ZN1FIREBALL;
    }
    
    return -1;
}

/********************************/
/*********  Guy Class  **********/
/********************************/

// good guys, fires, fairy, and other non-enemies
// based on enemy class b/c guys in dungeons act sort of like enemies
// also easier to manage all the guys this way
guy::guy(fix X,fix Y,int Id,int Clk,bool mg) : enemy(X,Y,Id,Clk)
{
    mainguy=mg;
    canfreeze=false;
    dir=down;
    yofs=playing_field_offset;
    hxofs=2;
    hzsz=8;
    hxsz=12;
    hysz=17;
    
    if(!superman && (!isdungeon() || id==gFAIRY || id==gFIRE || id==gZELDA))
    {
        superman = 1;
        hxofs=1000;
    }
}

bool guy::animate(int index)
{
    if(mainguy && clk==0 && misc==0)
    {
        if(!q30_region_setupscreen())   // (a 3.0 scrolling region: its top-left screen's room, as upstream)
            setupscreen();

        misc = 1;
    }
    
    if(mainguy && fadeclk==0)
        return true;
        
    hp=256;                                                   // good guys never die...
    
    if(hclk && !clk2)
    {
        // but if they get hit...
        ++clk2;                                                 // only do this once
        
        if(!get_bit(quest_rules,qr_NOGUYFIRES))
        {
            addenemy(BSZ?64:72,68,eSHOOTFBALL,0);
            addenemy(BSZ?176:168,68,eSHOOTFBALL,0);
        }
    }
    
    return enemy::animate(index);
}

void guy::draw(BITMAP *dest)
{
    update_enemy_frame();
    
    if(!mainguy || fadeclk<0 || fadeclk&1)
        enemy::draw(dest);
}

/*******************************/
/*********   Enemies   *********/
/*******************************/

eFire::eFire(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    clk4=0;
    shield= (flags&(inv_left | inv_right | inv_back |inv_front)) != 0;
    
    // Spawn type
    if(flags & guy_fadeflicker)
    {
        clk=0;
        superman = 1;
        fading=fade_flicker;

        if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
            count_enemy=false;

        dir=down;
        
        if(!canmove(down,(fix)8,spw_none))
            clk3=int(13.0/step);
    }
    else if(flags & guy_fadeinstant)
    {
        clk=0;
    }
}

bool eFire::animate(int index)
{
    if(fading)
    {
        if(++clk4 > 60)
        {
            clk4=0;
            superman=0;
            fading=0;
            
            if(flags2&cmbflag_armos && q30_hz()==0)
                removearmos(x,y);
                
            clk2=0;
            
            if(!canmove(down,(fix)8,spw_none))
            {
                dir=0;
                y.v&=0xF00000;
            }
            
            return Dead(index);
        }
        else if(flags2&cmbflag_armos && q30_hz()==0 && clk==0)
            removearmos(x,y);
    }
    
    return enemy::animate(index);
}

void eFire::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

int eFire::takehit(weapon *w)
{
    int wpnId = w->id;
    int wpnDir = w->dir;
    
    if(wpnId==wHammer && shield && (flags & guy_bkshield)
            && ((flags&inv_front && wpnDir==(dir^down)) || (flags&inv_back && wpnDir==(dir^up))
                || (flags&inv_left && wpnDir==(dir^left)) || (flags&inv_right && wpnDir==(dir^right))))
    {
        shield = false;
        flags &= ~(inv_left|inv_right|inv_back|inv_front);
        
        if(get_bit(quest_rules,qr_BRKNSHLDTILES))
            o_tile=s_tile;
    }
    
    int ret = enemy::takehit(w);
    return ret;
}

void eFire::break_shield()
{
    if(!shield)
        return;
        
    flags&=~(inv_front | inv_back | inv_left | inv_right);
    shield=false;
    
    if(get_bit(quest_rules,qr_BRKNSHLDTILES))
        o_tile=s_tile;
}

eOther::eOther(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    clk4=0;
    shield= (flags&(inv_left | inv_right | inv_back |inv_front)) != 0;
    
    // Spawn type
    if(flags & guy_fadeflicker)
    {
        clk=0;
        superman = 1;
        fading=fade_flicker;

        if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
            count_enemy=false;

        dir=down;
        
        if(!canmove(down,(fix)8,spw_none))
            clk3=int(13.0/step);
    }
    else if(flags & guy_fadeinstant)
    {
        clk=0;
    }
}

bool eOther::animate(int index)
{
    if(fading)
    {
        if(++clk4 > 60)
        {
            clk4=0;
            superman=0;
            fading=0;
            
            if(flags2&cmbflag_armos && q30_hz()==0)
                removearmos(x,y);
                
            clk2=0;
            
            if(!canmove(down,(fix)8,spw_none))
            {
                dir=0;
                y.v&=0xF00000;
            }
            
            return Dead(index);
        }
        else if(flags2&cmbflag_armos && q30_hz()==0 && clk==0)
            removearmos(x,y);
    }
    
    return enemy::animate(index);
}

void eOther::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

int eOther::takehit(weapon *w)
{
    int wpnId = w->id;
    int wpnDir = w->dir;
    
    if(wpnId==wHammer && shield && (flags & guy_bkshield)
            && ((flags&inv_front && wpnDir==(dir^down)) || (flags&inv_back && wpnDir==(dir^up))
                || (flags&inv_left && wpnDir==(dir^left)) || (flags&inv_right && wpnDir==(dir^right))))
    {
        shield = false;
        flags &= ~(inv_left|inv_right|inv_back|inv_front);
        
        if(get_bit(quest_rules,qr_BRKNSHLDTILES))
            o_tile=s_tile;
    }
    
    int ret = enemy::takehit(w);
    return ret;
}

void eOther::break_shield()
{
    if(!shield)
        return;
        
    flags&=~(inv_front | inv_back | inv_left | inv_right);
    shield=false;
    
    if(get_bit(quest_rules,qr_BRKNSHLDTILES))
        o_tile=s_tile;
}

void enemy::removearmos(int ax,int ay)
{
    if(did_armos)
    {
        return;
    }
    
    did_armos=true;

    if(q30_active() && q30_remove_armos(getUID()))
        return;

    ax&=0xF0;
    ay&=0xF0;
    int cd = (ax>>4)+ay;
    int f = MAPFLAG(ax,ay);
    int f2 = MAPCOMBOFLAG(ax,ay);
    
    if(combobuf[tmpscr->data[cd]].type!=cARMOS)
    {
        return;
    }
    
    tmpscr->data[cd] = tmpscr->undercombo;
    tmpscr->cset[cd] = tmpscr->undercset;
    tmpscr->sflag[cd] = 0;
    
    if(f == mfARMOS_SECRET || f2 == mfARMOS_SECRET)
    {
        tmpscr->data[cd] = tmpscr->secretcombo[sSTAIRS];
        tmpscr->cset[cd] = tmpscr->secretcset[sSTAIRS];
        tmpscr->sflag[cd]=tmpscr->secretflag[sSTAIRS];
        sfx(tmpscr->secretsfx);
    }
    
    if(f == mfARMOS_ITEM || f2 == mfARMOS_ITEM)
    {
        if(!getmapflag() || q30_below_returns())
        {
            additem(ax,ay,tmpscr->catchall, (ipONETIME2 + ipBIGRANGE) | ((tmpscr->flags3&fHOLDITEM) ? ipHOLDUP : 0) | q30_item_secret_flag());
            sfx(tmpscr->secretsfx);
        }
    }
    
    putcombo(scrollbuf,ax,ay,tmpscr->data[cd],tmpscr->cset[cd]);
}

eGhini::eGhini(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    fading=fade_flicker;

    if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
        count_enemy=false;

    dir=12;
    movestatus=1;
    step=0;
    clk=0;
    clk4=0;
}

bool eGhini::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(dmisc1)
    {
        if(misc)
        {
            if(clk4>160)
                misc=2;
                
            floater_walk((misc==1)?0:rate,hrate,dstep/100.0,dstep/1000.0,10,q30_active()?int(q30_dmisc[0]):120,q30_active()?int(q30_dmisc[1]):10);  // (2.55/3.0: attributes 16, 17)
            removearmos(x,y);
        }
        else if(clk4>=60)
        {
            misc=1;
            clk3=32;
            fading=0;

            if(!q30_active() || !q30_free_grave(getUID()))
                guygrid[(int(y)&0xF0)+(int(x)>>4)]=0;

            removearmos(x,y);
        }
    }
    
    clk4++;
    
    return enemy::animate(index);
}

void eGhini::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

void eGhini::kickbucket()
{
    hp=-1000;                                                 // don't call death_sfx()
}

eTektite::eTektite(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    old_y=y;
    dir=down;
    misc=1;
    clk=-15;
    
    if(!BSZ)
        clk*=zc_game_rand()%3+1;
        
    // avoid divide by 0 errors
    if(dmisc1 == 0)
        dmisc1 = 24;
        
    if(dmisc2 == 0)
        dmisc2 = 3;
        
    //nets+760;
}

bool eTektite::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(get_bit(quest_rules,qr_ENEMIESZAXIS))
    {
        y=floor_y;
    }
    
    if(clk>=0 && !stunclk && !q30_frozenclock && (!watch || misc==0))
    {
        switch(misc)
        {
        case 0:                                               // normal
            if(!(zc_game_rand()%dmisc1))
            {
                misc=1;
                clk2=32;
            }
            
            break;
            
        case 1:                                               // waiting to pounce
            if(--clk2<=0)
            {
                int r=zc_game_rand();
                misc=2;
                step=0-((dstep)/100.0);                           // initial speed
                clk3=(r&1)+2;                                       // left or right
                clk2start=clk2=(r&31)+10;                           // flight time
                
                if(y<32)  clk2+=2;                                  // make them come down from top of screen
                
                if(y>112) clk2-=2;                                  // make them go back up
                
                cstart=c = 9-((r&31)>>3);                           // time before gravity kicks in
            }
            
            break;
            
        case 2:                                                 // in flight
            move(step);
            
            if(step>0)                                            //going down
            {
                if(COMBOTYPE(x+8,y+16)==cNOJUMPZONE)
                {
                    step=0-step;
                }
                else if(COMBOTYPE(x+8,y+16)==cNOENEMY)
                {
                    step=0-step;
                }
                else if(MAPFLAG(x+8,y+16)==mfNOENEMY)
                {
                    step=0-step;
                }
                else if(MAPCOMBOFLAG(x+8,y+16)==mfNOENEMY)
                {
                    step=0-step;
                }
            }
            else if(step<0)
            {
                if(COMBOTYPE(x+8,y)==cNOJUMPZONE)
                {
                    step=0-step;
                }
                else if(COMBOTYPE(x+8,y)==cNOENEMY)
                {
                    step=0-step;
                }
                else if(MAPFLAG(x+8,y)==mfNOENEMY)
                {
                    step=0-step;
                }
                else if(MAPCOMBOFLAG(x+8,y)==mfNOENEMY)
                {
                    step=0-step;
                }
            }
            
            if(clk3==left)
            {
                if(COMBOTYPE(x,y+8)==cNOJUMPZONE)
                {
                    clk3^=1;
                }
                else if(COMBOTYPE(x,y+8)==cNOENEMY)
                {
                    clk3^=1;
                }
                else if(MAPFLAG(x,y+8)==mfNOENEMY)
                {
                    clk3^=1;
                }
                else if(MAPCOMBOFLAG(x,y+8)==mfNOENEMY)
                {
                    clk3^=1;
                }
            }
            else
            {
                if(COMBOTYPE(x+16,y+8)==cNOJUMPZONE)
                {
                    clk3^=1;
                }
                else if(COMBOTYPE(x+16,y+8)==cNOENEMY)
                {
                    clk3^=1;
                }
                else if(MAPFLAG(x+16,y+8)==mfNOENEMY)
                {
                    clk3^=1;
                }
                else if(MAPCOMBOFLAG(x+16,y+8)==mfNOENEMY)
                {
                    clk3^=1;
                }
            }
            
            --c;
            
            if(c<0 && step<(dstep/100.0))
            {
                step+=(dmisc3/100.0);
            }
            
            int nb=get_bit(quest_rules,qr_NOBORDER) ? 16 : 0;
            
            if(x<=16-nb)  clk3=right;
            
            if(x>=224+nb) clk3=left;
            
            x += (clk3==left) ? -1 : 1;
            
            if((--clk2<=0 && y>=16-nb) || y>=144+nb)
            {
                if(y>=144+nb && get_bit(quest_rules,qr_ENEMIESZAXIS))
                {
                    step=0-step;
                    y--;
                }
                else if(zc_game_rand()%dmisc2)                                 //land and wait
                {
                    clk=misc=0;
                }                                                   //land and jump again
                else
                {
                    misc=1;
                    clk2=0;
                }
            }
            
            break;
        }                                                         // switch
    }
    
    if(get_bit(quest_rules,qr_ENEMIESZAXIS) && misc==2)
    {
        int tempy = floor_y;
        const int up=zc_max(0,zc_min(clk2start-clk2,clk2));

        if(q30_uses_fakez(this))
            fakez=long(up)*10000;
        else
            z=up;

        floor_y = y;
        y=tempy-up;
        old_y = y;
    }
    
    if(stunclk && (clk&31)==1)
        clk=0;
        
    return enemy::animate(index);
}

void eTektite::drawshadow(BITMAP *dest,bool translucent)
{
    if(q30_hz()<1 && get_bit(quest_rules,qr_ENEMIESZAXIS))
        return;
        
    int tempy=yofs;
    int fdiv = frate/4;
    int efrate = fdiv == 0 ? 0 : clk/fdiv;
    int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
           efrate:((clk>=(frate>>1))?1:0);
    flip = 0;
    shadowtile = q30_shadow_tile(iwShadow);
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        if(misc==0)
        {
            shadowtile+=f2;
        }
        else if(misc!=1)
            shadowtile+=2;
    }
    else
    {
        if(misc==0)
        {
            shadowtile += f2 ? 1 : 0;
        }
        else if(misc!=1)
        {
            ++shadowtile;
        }
    }
    
    yofs+=8;
    
    if(!get_bit(quest_rules,qr_ENEMIESZAXIS) && misc==2)
    {
        yofs+=zc_max(0,zc_min(clk2start-clk2,clk2));
    }
    
    enemy::drawshadow(dest,translucent);
    yofs=tempy;
}

void eTektite::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

eItemFairy::eItemFairy(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    step=(fix)(guysbuf[id&0xFFF].step)/100;
    superman=1;
    dir=8;
    hxofs=1000;
    mainguy=false;
    count_enemy=false;
}

bool eItemFairy::animate(int index)
{
    if(dying)
        return Dead(index);
        
    //if(clk>32)
    misc=1;
    bool w=watch;
    watch=false;
    variable_walk_8(misc?3:0,0,8,spw_floater);
    watch=w;
    
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    return enemy::animate(index);
}

void eItemFairy::draw(BITMAP *dest)
{
    //these are here to bypass compiler warnings about unused arguments
    dest=dest;
}

ePeahat::ePeahat(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    //floater_walk(int rate,int newclk,fix ms,fix ss,int s,int p, int g)
    floater_walk(misc?rate:0,      hrate, dstep/100.0,dstep/1000.0, 10,  q30_active()?int(q30_dmisc[0]):80, q30_active()?int(q30_dmisc[1]):16);  // (2.55/3.0: attributes 16, 17)
    dir=8;
    movestatus=1;
    clk=0;
    step=0;
    //nets+720;
}

bool ePeahat::animate(int index)
{
    if(slide())
    {
        return false;
    }
    
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(stunclk==0 && clk>96)
        misc=1;
    
    if(!watch)
        floater_walk(misc?rate:0,      hrate, dstep/100.0,dstep/1000.0, 10,  q30_active()?int(q30_dmisc[0]):80, q30_active()?int(q30_dmisc[1]):16);  // (2.55/3.0: attributes 16, 17)
    
    if(get_bit(quest_rules,qr_ENEMIESZAXIS) && !(q30_sideview_gravity(tmpscr)))
    {
        const int up=int(step*1.1/(fix)((dstep/1000.0)*1.1));

        if(q30_uses_fakez(this))
            fakez=long(up)*10000;
        else
            z=up;
    }
    
    if(watch && get_bit(quest_rules,qr_PEAHATCLOCKVULN))
        superman=0;
    else
	superman=(movestatus && !get_bit(quest_rules,qr_ENEMIESZAXIS)) ? 1 : 0;
	//stunclk=0; //Not sure what was going on here, or what was intended. Why was this set to 0? -Z
    if ( quest_header_zelda_version >= 0x250 )
    {
	if ( stunclk ) --stunclk;
    }
    else stunclk = 0; //Was probably this way in 2.10 quests. if not, then we never need to clear it. -Z
    //Pretty sure this was always an error. -Z ( 14FEB2019 )
    
    
    if(x<16) dir=right; //this is ugly, but so is moving or creating these guys with scripts.
    
    return enemy::animate(index);
}

void ePeahat::drawshadow(BITMAP *dest, bool translucent)
{
    int tempy=yofs;
    flip = 0;
    shadowtile = q30_shadow_tile(iwShadow)+posframe;
    
    if(!get_bit(quest_rules,qr_ENEMIESZAXIS))
    {
        yofs+=8;
        yofs+=int(step/(dstep/1000.0));
    }
    
    enemy::drawshadow(dest,translucent);
    yofs=tempy;
}

void ePeahat::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

int ePeahat::takehit(weapon *w)
{
    int wpnId = w->id;
    int enemyHitWeapon = w->parentitem;
    
    if(dying || clk<0 || hclk>0)
        return 0;
        
    if(superman && !(wpnId==wSBomb)            // vulnerable to super bombs
            // fire boomerang, for nailing peahats
            && !(wpnId==wBrang && (enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].power : current_item_power(itype_brang))>0))
        return 0;
        
    // Time for a kludge...
    int s = superman;
    superman = 0;
    int ret = enemy::takehit(w);
    superman = s;
    
    // Anyway...
    if(stunclk == 160)
    {
        clk2=0;
        movestatus=0;
        misc=0;
        clk=0;
        step=0;
    }
    
    return ret;
}

// auomatically kill off enemy (for rooms with ringleaders)
void ePeahat::kickbucket()
{
    hp=-1000;                                               // don't call death_sfx()
}

eLeever::eLeever(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
//  if(d->misc1==0) { misc=-1; clk-=16; } //Line of Sight leevers
    if(dmisc1==0)
    {
        misc=-1;    //Line of Sight leevers
        clk-=16;
    }
    
    //nets+1460;
    temprule=(get_bit(quest_rules,qr_NEWENEMYTILES)) != 0;
}

bool eLeever::animate(int index)
{
    if(dying)
        return Dead(index);

    // 2.55/3.0: stunned or clocked leevers come up (upstream's, without qr_LEEVERS_DONT_OBEY_STUN)
    const bool q30 = q30_active();
    const bool stun = q30 && !q30_compat_rule(323) && (watch || stunclk);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(clk>=0 && !slide())
    {
//    switch(d->misc1)
        switch(dmisc1)
        {
        case 0:      //line of sight
        case 2:
            switch(misc) //is this leever active
            {
            case -1:  //submerged
            {
                if(stun) misc = 0;

                if((dmisc1==2)&&(zc_game_rand()&255))
                {
                    break;
                }
                
                int active=0;
                
                for(int i=0; i<guys.Count(); i++)
                {
                    if(guys.spr(i)->id==id && (((enemy*)guys.spr(i))->misc>=0))
                    {
                        ++active;
                    }
                }
                
                if(active<((dmisc1==2)?1:2))
                {
                    misc=0; //activate this one
                    clk3=1; // (2.55/3.0: come up of its own will, not stunned)
                }
            }
            break;
            
            case 0:
            {
                if(stun)
                {
                    misc=1;
                    clk2=0;
                }
                else if(q30 && clk3<=0)    // (2.55/3.0: back under until it comes up of its own will)
                {
                    misc=-1;
                    break;
                }

                int s=0;
                
                for(int i=0; i<guys.Count(); i++)
                {
                    if(guys.spr(i)->id==id && ((enemy*)guys.spr(i))->misc==1)
                    {
                        ++s;
                    }
                }
                
                if(s>0)
                {
                    break;
                }
                
                int d2=zc_game_rand()&1;
                
                if(LinkDir()>=left)
                {
                    d2+=2;
                }
                
                if(canplace(d2) || canplace(d2^1))
                {
                    misc=1;
                    clk2=0;
                    clk=0;
                }
            }
            break;
            
            case 1:
                if(++clk2>16 || (stun && clk2>8)) misc=2;
                
                break;
                
            case 2:
                if(++clk2>24 || (stun && clk2>12)) misc=3;
                
                break;
                
//        case 3: if(stunclk) break; if(scored) dir^=1; if(!canmove(dir)) misc=4; else move((fix)(d->step/100.0)); break;
            case 3:
                if(stunclk || q30_frozenclock || (q30 && watch)) break;
                
                if(scored) dir^=1;
                
                if(!canmove(dir)) misc=4;
                else move((fix)(dstep/100.0));
                
                break;
                
            case 4:
                if(stun) misc=2;

                if(q30 ? --clk2<=16 : --clk2==16)
                {
                    misc=5;
                    clk=8;
                }
                
                break;
                
            case 5:
                if(stun) misc=1;

                if(q30 ? --clk2<=0 : --clk2==0)  misc=((dmisc1==2)?-1:0);
                
                break;
            }                                                       // switch(misc)
            
            break;
            
        default:  //random
//      step=d->misc3/100.0;
            step=dmisc3/100.0;

            if(!stun)
                ++clk2;
            else
            {
                if(clk2 < 48) clk2+=2;
                if(clk2 >= 300) clk2-=2;
            }
            
            if(clk2<32)    misc=1;
            else if(clk2<48)    misc=2;
            else if(clk2<300)
            {
                /*if(misc==2 && (int)(dmisc3*0.48)%8)
                {
                  fix_coords();
                }*/
                misc=3;
                step = dstep/100.0;
            }
            else if(clk2<316)   misc=2;
            else if(clk2<412)   misc=1;
            else if(clk2<540)
            {
                misc=0;
                step=0;
            }
            else clk2=0;
            
            if(clk2==48) clk=0;
            
//      variable_walk(d->rate, d->homing, 0);
            variable_walk(rate, homing, 0);
        }                                                         // switch(dmisc1)
    }
    
    hxofs=(misc>=2)?0:1000;
    return enemy::animate(index);
}

bool eLeever::canplace(int d2)
{
    int nx=LinkX();
    int ny=LinkY();
    
    if(d2<left) ny=q30_tile16(ny);
    else       nx=q30_tile16(nx);
    
    switch(d2)
    {
//    case up:    ny-=((d->misc1==0)?32:48); break;
//    case down:  ny+=((d->misc1==0)?32:48); if(ny-LinkY()<32) ny+=((d->misc1==0)?16:0); break;
//    case left:  nx-=((d->misc1==0)?32:48); break;
//    case right: nx+=((d->misc1==0)?32:48); if(nx-LinkX()<32) nx+=((d->misc1==0)?16:0); break;
    case up:
        ny-=((dmisc1==0||dmisc1==2)?32:48);
        break;
        
    case down:
        ny+=((dmisc1==0||dmisc1==2)?32:48);
        
        if(ny-LinkY()<32) ny+=((dmisc1==0||dmisc1==2)?16:0);
        
        break;
        
    case left:
        nx-=((dmisc1==0||dmisc1==2)?32:48);
        break;
        
    case right:
        nx+=((dmisc1==0||dmisc1==2)?32:48);
        
        if(nx-LinkX()<32) nx+=((dmisc1==0||dmisc1==2)?16:0);
        
        break;
    }
    
    if(m_walkflag(nx,ny,spw_halfstep)||m_walkflag(nx,ny-8,spw_halfstep))                         /*none*/
        return false;
        
    if(d2>=left)
        if(m_walkflag(LinkX(),LinkY(),spw_halfstep)||m_walkflag(LinkX(),LinkY()-8,spw_halfstep))                         /*none*/
            return false;
            
    x=nx;
    y=ny;
    dir=d2^1;
    return true;
}

void eLeever::draw(BITMAP *dest)
{
//  cs=d->cset;
    cs=dcset;
    update_enemy_frame();
    
    switch(misc)
    {
    case -1:
    case 0:
        return;
    }
    
    enemy::draw(dest);
}

eWallM::eWallM(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    haslink=false;
    //nets+1000;
}

bool eWallM::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    hxofs=1000;
    
    if(misc==0) //inside wall, ready to spawn?
    {
        if(frame-wallm_load_clk>80 && clk>=0)
        {
            int wall=link_on_wall();
            int wallm_cnt=0;
            
            for(int i=0; i<guys.Count(); i++)
                if(((enemy*)guys.spr(i))->family==eeWALLM)
                {
                    register int m=((enemy*)guys.spr(i))->misc;
                    
                    if(m && ((enemy*)guys.spr(i))->clk3==(wall^1))
                    {
                        ++wallm_cnt;
                    }
                }
                
            if(wall>0)
            {
                --wall;
                misc=1; //emerging from the wall?
                clk2=0;
                clk3=wall^1;
                wallm_load_clk=frame;
                
                if(wall<=down)
                {
                    if(LinkDir()==left)
                        dir=right;
                    else
                        dir=left;
                }
                else
                {
                    if(LinkDir()==up)
                        dir=down;
                    else
                        dir=up;
                }
                
                // (the walls of the playing field: a 3.0 scrolling region's outer ones)
                int rl, rt, rr, rb;
                q30_region_bounds(&rl, &rt, &rr, &rb);
                
                switch(wall)
                {
                case up:
                    y=rt;
                    break;
                    
                case down:
                    y=rb-16;
                    break;
                    
                case left:
                    x=rl;
                    break;
                    
                case right:
                    x=rr-16;
                    break;
                }
                
                switch(dir)
                {
                case up:
                    y=LinkY()+48-(wallm_cnt&1)*12;
                    flip=wall&1;
                    break;
                    
                case down:
                    y=LinkY()-48+(wallm_cnt&1)*12;
                    flip=((wall&1)^1)+2;
                    break;
                    
                case left:
                    x=LinkX()+48-(wallm_cnt&1)*12;
                    flip=(wall==up?2:0)+1;
                    break;
                    
                case right:
                    x=LinkX()-48+(wallm_cnt&1)*12;
                    flip=(wall==up?2:0);
                    break;
                }
            }
        }
    }
    else
        wallm_crawl();
        
    return enemy::animate(index);
}

void eWallM::wallm_crawl()
{
    bool w=watch;
    hxofs=0;
    
    if(slide())
    {
        return;
    }
    
    //  if(dying || watch || (!haslink && stunclk))
    if(dying || (!haslink && (stunclk || q30_frozenclock)))
    {
        return;
    }
    
    watch=false;
    ++clk2;
    // Misc1: slightly different movement
    misc=(clk2/(dmisc1==1?40:int((40.0/dstep)*40)))+1;
    
    if(w&&misc>=3&&misc<=5)
    {
        --clk2;
    }
    
    switch(misc)
    {
    case 1:
    case 2:
        zc_swap(dir,clk3);
        move(step);
        zc_swap(dir,clk3);
        break;
        
    case 3:
    case 4:
    case 5:
        if(w)
        {
            watch=w;
            return;
        }
        
        move(step);
        break;
        
    case 6:
    case 7:
        zc_swap(dir,clk3);
        dir^=1;
        move(step);
        dir^=1;
        zc_swap(dir,clk3);
        break;
        
    default:
        misc=0;
        break;
    }
    
    watch=w;
}

void eWallM::grablink()
{
    haslink=true;
    superman=1;
}

void eWallM::draw(BITMAP *dest)
{
    dummy_bool[1]=haslink;
    update_enemy_frame();
    
    if(misc>0)
    {
        masked_draw(dest,16,playing_field_offset+16,224,144);
    }
    
    //    enemy::draw(dest);
    //    tile = clk&8 ? 128:129;
}

eTrap::eTrap(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    ox=x;                                                     //original x
    oy=y;                                                     //original y
    
    if(get_bit(quest_rules,qr_TRAPPOSFIX))
    {
        yofs = playing_field_offset;
    }
    
    mainguy=false;

    if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
        count_enemy=false;

    //nets+420;
    dummy_int[1]=0;
}

bool eTrap::animate(int index)
{
    if(clk<0)
        return enemy::animate(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(misc==0)                                               // waiting
    {
        ox = x;
        oy = y;
        double ddir=zc_atan2(double(y-(Link.y)),double(Link.x-x));
        
        if((ddir<=(((-1)*PI)/4))&&(ddir>(((-3)*PI)/4)))
        {
            dir=down;
        }
        else if((ddir<=(((1)*PI)/4))&&(ddir>(((-1)*PI)/4)))
        {
            dir=right;
        }
        else if((ddir<=(((3)*PI)/4))&&(ddir>(((1)*PI)/4)))
        {
            dir=up;
        }
        else
        {
            dir=left;
        }
        
        int d2=lined_up(15,true);
        
        if(((d2<left || d2 > right) && (dmisc1==1)) ||
                ((d2>down) && (dmisc1==2)) ||
                ((d2>right) && (!dmisc1)) ||
                ((d2<l_up) && (dmisc1==4)) ||
                ((d2!=r_up) && (d2!=l_down) && (dmisc1==6)) ||
                ((d2!=l_up) && (d2!=r_down) && (dmisc1==8)))
        {
            d2=-1;
        }
        
        if(d2!=-1 && trapmove(d2))
        {
            dir=d2;
            misc=1;
            clk2=(dir==down)?3:0;
        }
    }
    
    if(misc==1)                                               // charging
    {
        clk2=(clk2+1)&3;
        step=(clk2==3)?1:2;
        
        if(!trapmove(dir) || clip())
        {
            misc=2;
            
            if(dir<l_up)
            {
                dir=dir^1;
            }
            else
            {
                dir=dir^3;
            }
        }
        else
        {
            sprite::move(step);
        }
    }
    
    if(misc==2)                                               // retreating
    {
        step=(++clk2&1)?1:0;
        
        switch(dir)
        {
        case up:
            if(int(y)<=oy) goto trap_rest;
            else sprite::move(step);
            
            break;
            
        case left:
            if(int(x)<=ox) goto trap_rest;
            else sprite::move(step);
            
            break;
            
        case down:
            if(int(y)>=oy) goto trap_rest;
            else sprite::move(step);
            
            break;
            
        case right:
            if(int(x)>=ox) goto trap_rest;
            else sprite::move(step);
            
            break;
            
        case l_up:
            if(int(x)<=ox && int(y)<=oy) goto trap_rest;
            else sprite::move(step);
            
            break;
            
        case r_up:
            if(int(x)>=ox && int(y)<=oy) goto trap_rest;
            else sprite::move(step);
            
            break;
            
        case l_down:
            if(int(x)<=ox && int(y)>=oy) goto trap_rest;
            else sprite::move(step);
            
            break;
            
        case r_down:
            if(int(x)>=ox && int(y)>=oy) goto trap_rest;
            else sprite::move(step);
            
            break;
trap_rest:
            {
                x=ox;
                y=oy;
                misc=0;
            }
        }
    }
    
    return enemy::animate(index);
}

bool eTrap::trapmove(int ndir)
{
    // A 3.0 scrolling region: the screen the trap came from, its flags and its centre (upstream's
    // screen_spawned); the current screen and 0, 0 anywhere else.
    int hox, hoy;
    const mapscr *tmpscr = q30_region_sprite_home(getUID(), &hox, &hoy);
    const int ox = this->ox - hox, oy = this->oy - hoy;

    if(get_bit(quest_rules,qr_MEANTRAPS))
    {
        if(tmpscr->flags2&fFLOATTRAPS)
            return canmove(ndir,(fix)1,spw_floater, 0, 0, 15, 15);

        return canmove(ndir,(fix)1,spw_water, 0, 0, 15, 15);
    }

    if(oy==80 && !(ndir==left || ndir == right))
        return false;
        
    if(ox==128 && !(ndir==up || ndir==down))
        return false;
        
    if(oy<80 && ndir==up)
        return false;
        
    if(oy>80 && ndir==down)
        return false;
        
    if(ox<128 && ndir==left)
        return false;
        
    if(ox>128 && ndir==right)
        return false;
        
    if(ox<128 && oy<80 && ndir==l_up)
        return false;
        
    if(ox<128 && oy>80 && ndir==l_down)
        return false;
        
    if(ox>128 && oy<80 && ndir==r_up)
        return false;
        
    if(ox>128 && oy>80 && ndir==r_down)
        return false;
        
    return true;
}

bool eTrap::clip()
{
    // (a 3.0 scrolling region: the region's edges, and the centre of the screen the trap came from;
    // the screen's anywhere else)
    int rl, rt, rr, rb, hox, hoy;
    q30_region_bounds(&rl, &rt, &rr, &rb);
    q30_region_sprite_home(getUID(), &hox, &hoy);

    if(get_bit(quest_rules,qr_MEANPLACEDTRAPS))
    {
        const fix x = this->x - rl, y = this->y - rt;
        const int b = rb - rt - 16, r = rr - rl - 16;

        switch(dir)
        {
        case up:
            if(y<=0)           return true;

            break;

        case down:
            if(y>=b)           return true;

            break;

        case left:
            if(x<=0)           return true;

            break;

        case right:
            if(x>=r)           return true;

            break;

        case l_up:
            if(y<=0||x<=0)     return true;

            break;

        case l_down:
            if(y>=b||x<=0)     return true;

            break;

        case r_up:
            if(y<=0||x>=r)     return true;

            break;

        case r_down:
            if(y>=b||x>=r)     return true;

            break;
        }

        return false;
    }
    else
    {
        const fix x = this->x - hox, y = this->y - hoy;
        const int ox = this->ox - hox, oy = this->oy - hoy;

        switch(dir)
        {
        case up:
            if(oy>80 && y<=86) return true;
            
            break;
            
        case down:
            if(oy<80 && y>=80) return true;
            
            break;
            
        case left:
            if(ox>128 && x<=124) return true;
            
            break;
            
        case right:
            if(ox<120 && x>=116) return true;
            
            break;
            
        case l_up:
            if(oy>80 && y<=86 && ox>128 && x<=124) return true;
            
            break;
            
        case l_down:
            if(oy<80 && y>=80 && ox>128 && x<=124) return true;
            
            break;
            
        case r_up:
            if(oy>80 && y<=86 && ox<120 && x>=116) return true;
            
            break;
            
        case r_down:
            if(oy<80 && y>=80 && ox<120 && x>=116) return true;
            
            break;
        }
        
        return false;
    }
}

void eTrap::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

int eTrap::takehit(weapon*)
{
    return 0;
}

eTrap2::eTrap2(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    lasthit=-1;
    lasthitclk=0;
    mainguy=false;

    if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
        count_enemy=false;

    step=2;
    
    if(dmisc1==1 || (dmisc1==0 && zc_game_rand()&2))
    {
        dir=(x<=112)?right:left;
    }
    else
    {
        dir=(y<=72)?down:up;
    }
    
    if(get_bit(quest_rules,qr_TRAPPOSFIX))
    {
        yofs = playing_field_offset;
    }
    
    //nets+((id==eTRAP_LR)?540:520);
    dummy_int[1]=0;
}

bool eTrap2::animate(int index)
{
    if(clk<0)
        return enemy::animate(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(!get_bit(quest_rules,qr_PHANTOMPLACEDTRAPS))
    {
        if(lasthitclk>0)
        {
            --lasthitclk;
        }
        else
        {
            lasthit=-1;
        }
        
        bool hitenemy=false;
        
        for(int j=0; j<guys.Count(); j++)
        {
            if((j!=index) && (lasthit!=j))
            {
                if(hit(guys.spr(j)))
                {
                    lasthit=j;
                    lasthitclk=10;
                    hitenemy=true;
                    guys.spr(j)->lasthit=index;
                    guys.spr(j)->lasthitclk=10;
//          guys.spr(j)->dir=guys.spr(j)->dir^1;
                }
            }
        }
        
        if(!trapmove(dir) || clip() || hitenemy)
        {
            if(!trapmove(dir) || clip())
            {
                lasthit=-1;
                lasthitclk=0;
            }
            
            if(get_bit(quest_rules,qr_MORESOUNDS))
                sfx(WAV_ZN1TAP,pan(int(x)));
                
            dir=dir^1;
        }
        
        sprite::move(step);
    }
    else
    {
        if(!trapmove(dir) || clip())
        {
            if(get_bit(quest_rules,qr_MORESOUNDS))
                sfx(WAV_ZN1TAP,pan(int(x)));
                
            dir=dir^1;
        }
        
        sprite::move(step);
    }
    
    return enemy::animate(index);
}

bool eTrap2::trapmove(int ndir)
{
    int hox, hoy;   // (a 3.0 scrolling region: the flags of the screen it came from)
    const mapscr *tmpscr = q30_region_sprite_home(getUID(), &hox, &hoy);

    if(tmpscr->flags2&fFLOATTRAPS)
        return canmove(ndir,(fix)1,spw_floater, 0, 0, 15, 15);
        
    return canmove(ndir,(fix)1,spw_water, 0, 0, 15, 15);
}

bool eTrap2::clip()
{
    int rl, rt, rr, rb;     // (a 3.0 scrolling region: its edges; the screen's anywhere else)
    q30_region_bounds(&rl, &rt, &rr, &rb);
    const fix x = this->x - rl, y = this->y - rt;

    switch(dir)
    {
    case up:
        if(y<=0) return true;

        break;

    case down:
        if(y>=rb-rt-16) return true;

        break;

    case left:
        if(x<=0) return true;

        break;

    case right:
        if(x>=rr-rl-16) return true;
        
        break;
    }
    
    return false;
}

void eTrap2::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

int eTrap2::takehit(weapon*)
{
    return 0;
}

eRock::eRock(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    //do not show "enemy appering" anim -DD
    clk=0;
    mainguy=false;
    clk2=-14;
    hxofs=hyofs=-2;
    hxsz=hysz=20;
    //nets+1640;
}

bool eRock::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(++clk2==0)                                             // start it
    {
        x=(zc_game_rand()&0xF0)+q30_rock_x();    // (a 3.0 scrolling region: its own screen's column, from the top of the view)
        y=q30_rock_top();
        clk3=0;
        clk2=zc_game_rand()&15;
    }
    
    if(clk2>16)                                               // move it
    {
        if(clk3<=0)                                             // start bounce
        {
            dir=zc_game_rand()&1;
            
            if(x<q30_rock_x()+32)  dir=1;
            
            if(x>q30_rock_x()+208) dir=0;
        }
        
        if(clk3<13+16)
        {
            x += dir ? 1 : -1;                                    //right, left
            dummy_int[1]=dir;
            
            if(clk3<2)
            {
                y-=2;    //up
                dummy_int[2]=(dummy_int[1]==1)?r_up:l_up;
            }
            else if(clk3<5)
            {
                y--;    //up
                dummy_int[2]=(dummy_int[1]==1)?r_up:l_up;
            }
            else if(clk3<8)
            {
                dummy_int[2]=(dummy_int[1]==1)?right:left;
            }
            else if(clk3<11)
            {
                y++;   //down
                dummy_int[2]=(dummy_int[1]==1)?r_down:l_down;
            }
            else
            {
                y+=2; //down
                dummy_int[2]=(dummy_int[1]==1)?r_down:l_down;
            }
            
            ++clk3;
        }
        else if(y<q30_rock_bottom())
            clk3=0;                                               // next bounce
        else
            clk2 = -(zc_game_rand()&63);                                  // back to top
    }
    
    return enemy::animate(index);
}

// A rock's or boulder's shadow. 2.55+ quests: upstream draws these with sprite::drawshadow, past
// the rule that keeps other enemies' shadows off the ground.
void enemy::q30_rock_shadow(BITMAP *dest, bool translucent)
{
    if(q30_active())
        sprite::drawshadow(dest, translucent);
    else
        enemy::drawshadow(dest, translucent);
}

void eRock::drawshadow(BITMAP *dest, bool translucent)
{
    if(clk2>=0 && !q30_shadow_overpit())
    {
        int tempy=yofs;
        flip = 0;
        int fdiv = frate/4;
        int efrate = fdiv == 0 ? 0 : clk/fdiv;
        int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
               efrate:((clk>=(frate>>1))?1:0);
        shadowtile = q30_shadow_tile(iwShadow)+f2;
        
        yofs+=8;
        yofs+=zc_max(0,zc_min(29-clk3,clk3));
        q30_rock_shadow(dest, translucent);
        yofs=tempy;
    }
}

void eRock::draw(BITMAP *dest)
{
    if(clk2>=0)
    {
        int tempdir=dir;
        dir=dummy_int[2];
        update_enemy_frame();
        enemy::draw(dest);
        dir=tempdir;
    }
}

int eRock::takehit(weapon*)
{
    return 0;
}

eBoulder::eBoulder(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    clk=0;
    mainguy=false;
    clk2=-14;
    hxofs=hyofs=-10;
    hxsz=hysz=36;
    hzsz=16; //can't be jumped
    //nets+1680;
}

bool eBoulder::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    fix *vert;
    vert = get_bit(quest_rules,qr_ENEMIESZAXIS) ? &z : &y;
    
    if(++clk2==0)                                             // start it
    {
        x=(zc_game_rand()&0xF0)+q30_rock_x();
        y=q30_rock_top()-32;
        clk3=0;
        clk2=zc_game_rand()&15;
    }
    
    if(clk2>16)                                               // move it
    {
        if(clk3<=0)                                             // start bounce
        {
            dir=zc_game_rand()&1;
            
            if(x<q30_rock_x()+32)  dir=1;
            
            if(x>q30_rock_x()+208) dir=0;
        }
        
        if(clk3<13+16)
        {
            x += dir ? 1 : -1;                                    //right, left
            dummy_int[1]=dir;
            
            if(clk3<2)
            {
                y-=2;    //up
                dummy_int[2]=(dummy_int[1]==1)?r_up:l_up;
            }
            else if(clk3<5)
            {
                y--;    //up
                dummy_int[2]=(dummy_int[1]==1)?r_up:l_up;
            }
            else if(clk3<8)
            {
                dummy_int[2]=(dummy_int[1]==1)?right:left;
            }
            else if(clk3<11)
            {
                y++;     //down
                dummy_int[2]=(dummy_int[1]==1)?r_down:l_down;
            }
            else
            {
                y+=2; //down
                dummy_int[2]=(dummy_int[1]==1)?r_down:l_down;
            }
            
            ++clk3;
        }
        else if(y<q30_rock_bottom())
            clk3=0;                                               // next bounce
        else
            clk2 = -(zc_game_rand()&63);                                  // back to top
    }
    
    return enemy::animate(index);
}

void eBoulder::drawshadow(BITMAP *dest, bool translucent)
{
    if(clk2>=0 && !q30_shadow_overpit())
    {
        int tempy=yofs;
        flip = 0;
        int f2=((clk<<2)/frate)<<1;
        shadowtile = q30_shadow_tile(iwLargeShadow)+f2;
        yofs+=zc_max(0,zc_min(29-clk3,clk3));
        
        yofs+=8;
        xofs-=8;
        q30_rock_shadow(dest, translucent);
        xofs+=16;
        ++shadowtile;
        q30_rock_shadow(dest, translucent);
        yofs+=16;
        shadowtile+=20;
        q30_rock_shadow(dest, translucent);
        xofs-=16;
        --shadowtile;
        q30_rock_shadow(dest, translucent);
        xofs+=8;
        yofs=tempy;
    }
}

void eBoulder::draw(BITMAP *dest)
{
    if(clk2>=0)
    {
        int tempdir=dir;
        dir=dummy_int[2];
        update_enemy_frame();
        dir=tempdir;
        xofs-=8;
        yofs-=8;
        drawblock(dest,15);
        xofs+=8;
        yofs+=8;
        //    enemy::draw(dest);
    }
}

int eBoulder::takehit(weapon*)
{
    return 0;
}

eProjectile::eProjectile(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk),
    minRange(get_bit(quest_rules, qr_BROKENSTATUES) ? 0 : Clk)
{
    /* fixing
      hp=1;
      */
    mainguy=false;

    if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
        count_enemy=false;

    hclk=clk;                                                 // the "no fire" range
    clk=0;
    clk3=96;
    timer=0;
    
    if(o_tile==0)
    {
        superman=1;
        hxofs=1000;
    }
}

bool eProjectile::animate(int index)
{
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    double ddir=zc_atan2(double(y-(Link.y)),double(Link.x-x));
    
    if((ddir<=(((-1)*PI)/4))&&(ddir>(((-3)*PI)/4)))
    {
        dir=down;
    }
    else if((ddir<=(((1)*PI)/4))&&(ddir>(((-1)*PI)/4)))
    {
        dir=right;
    }
    else if((ddir<=(((3)*PI)/4))&&(ddir>(((1)*PI)/4)))
    {
        dir=up;
    }
    else
    {
        dir=left;
    }
    
    if(!(q30_active() && stunclk) && ++clk3>80)     // (2.55/3.0: not while stunned)
    {
        if(dmisc1==9) // Breath type
        {
            if(timer==0)
            {
                unsigned r=zc_game_rand();
                
                if(!(r&63))
                {
                    timer=zc_game_rand()%50+50;
                }
            }
            
            if(timer>0)
            {
                if(timer%4==0)
                {
                    FireBreath(false);
                }
                
                if(--timer==0)
                {
                    clk3=0;
                }
            }
        }
        
        else // Not breath type
        {
            unsigned r=zc_game_rand();
            
            if(!(r&63) && !LinkInRange(minRange))
            {
                FireWeapon();
                
                if(get_bit(quest_rules, qr_BROKENSTATUES)==0 &&
                  ((wpn==ewFireball || wpn==ewFireball2) || dmisc1==e1tNORMAL))
                {
                    if(!((r>>7)&15))
                    {
                        x-=4;
                        FireWeapon();
                        x+=4;
                    }
                }
                
                clk3=0;
            }
        }
    }
    
    return enemy::animate(index);
}

void eProjectile::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

eTrigger::eTrigger(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    hxofs=1000;
}

void eTrigger::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

void eTrigger::death_sfx()
{
    //silent death
}

eNPC::eNPC(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    o_tile+=wpnsbuf[iwNPCs].tile;

    if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
        count_enemy=false;
}

bool eNPC::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    switch(dmisc2)
    {
    case 0:
    {
        double ddir=zc_atan2(double(y-(Link.y)),double(Link.x-x));
        
        if((ddir<=(((-1)*PI)/4))&&(ddir>(((-3)*PI)/4)))
        {
            dir=down;
        }
        
        else if((ddir<=(((1)*PI)/4))&&(ddir>(((-1)*PI)/4)))
        {
            dir=right;
        }
        else if((ddir<=(((3)*PI)/4))&&(ddir>(((1)*PI)/8)))
        {
            dir=up;
        }
        else
        {
            dir=left;
        }
    }
    break;
    
    case 1:
        halting_walk(rate, homing, 0, hrate, 48);
        
        if(clk2==1 && (misc < dmisc1) && !(zc_game_rand()&15))
        {
            newdir(rate, homing, 0);
            clk2=48;
            ++misc;
        }
        
        if(clk2==0)
            misc=0;
            
        break;
    }
    
    return enemy::animate(index);
}

void eNPC::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

int eNPC::takehit(weapon*)
{
    return 0;
}

eSpinTile::eSpinTile(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    if(clk>0)  // clk>0 when created by a Spinning Tile combo
    {
        o_tile=clk;
        cs=id>>12;
    }
    
    id=id&0xFFF;
    clk=0;
    step=0;
    mainguy=false;
}

void eSpinTile::facelink()
{
    if(Link.x-x==0)
    {
		if (Link.y + 8 < y)
			dir = up;
		else
			dir = down;
    }
    else
    {
        double ddir=zc_atan2(double(y-(Link.y)),double(Link.x-x));
        
        if((ddir <= -5.0*PI/8.0) && (ddir > -7.0*PI/8.0))
        {
            dir=l_down;
        }
        else if ((ddir <= -3.0*PI / 8.0) && (ddir > -5.0*PI / 8.0))
        {
            dir=down;
        }
        else if ((ddir <= -1.0*PI / 8.0) && (ddir > -3.0*PI / 8.0))
        {
            dir=r_down;
        }
        else if ((ddir <= 1.0*PI / 8.0) && (ddir > -1.0*PI / 8.0))
        {
            dir=right;
        }
        else if ((ddir <= 3.0*PI / 8.0) && (ddir > 1.0*PI / 8.0))
        {
            dir=r_up;
        }
        else if ((ddir <= 5.0*PI / 8.0) && (ddir > 3.0*PI / 8.0))
        {
            dir=up;
        }
        else if ((ddir <= 7.0*PI / 8.0) && (ddir > 5.0*PI / 8.0))
        {
            dir=l_up;
        }
        else
        {
            dir=left;
        }
    }
}


bool eSpinTile::animate(int index)
{
    if(dying)
    {
        return Dead(index);
    }
    
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    ++misc;
    
    if(misc==96)
    {
        facelink();
        double ddir=zc_atan2(double((Link.y)-y),double(Link.x-x));
        angular=true;
        angle=ddir;
        step=(dstep/100.0);
    }
    
    if(y>186 || y<=-16 || x>272 || x<=-16)
        kickbucket();
        
    sprite::move(step);
    return enemy::animate(index);
}

void eSpinTile::draw(BITMAP *dest)
{
    update_enemy_frame();
    y-=(misc>>4);
    yofs+=2;
    enemy::draw(dest);
    yofs-=2;
    y+=(misc>>4);
}

void eSpinTile::drawshadow(BITMAP *dest, bool translucent)
{
    flip = 0;
    shadowtile = q30_shadow_tile(iwShadow)+(clk%4);
    yofs+=4;
    enemy::drawshadow(dest, translucent);
    yofs-=4;
}

eZora::eZora(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,0)
{
    //these are here to bypass compiler warnings about unused arguments
    Clk=Clk;
    
    mainguy=false;

    if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
        count_enemy=false;

    /*if((x>-17 && x<0) && iswater(tmpscr->data[(((int)y&0xF0)+((int)x>>4))]))
    {
      clk=1;
    }*/
    //nets+880;
}

void eZora::facelink()
{
    if(Link.x-x==0)
    {
        dir=(Link.y+8<y)?up:down;
    }
    else
    {
        double ddir=zc_atan2(double(y-(Link.y)),double(Link.x-x));
        
        if((ddir<=(((-5)*PI)/8))&&(ddir>(((-7)*PI)/8)))
        {
            dir=l_down;
        }
        else if((ddir<=(((-3)*PI)/8))&&(ddir>(((-5)*PI)/8)))
        {
            dir=down;
        }
        else if((ddir<=(((-1)*PI)/8))&&(ddir>(((-3)*PI)/8)))
        {
            dir=r_down;
        }
        else if((ddir<=(((1)*PI)/8))&&(ddir>(((-1)*PI)/8)))
        {
            dir=right;
        }
        else if((ddir<=(((3)*PI)/8))&&(ddir>(((1)*PI)/8)))
        {
            dir=r_up;
        }
        else if((ddir<=(((5)*PI)/8))&&(ddir>(((3)*PI)/8)))
        {
            dir=up;
        }
        else if((ddir<=(((7)*PI)/8))&&(ddir>(((5)*PI)/8)))
        {
            dir=l_up;
        }
        else
        {
            dir=left;
        }
    }
}

bool eZora::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(watch)
    {
        ++clock_zoras[id];
        return true;
    }
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        facelink();
    }
    
    switch(clk)
    {
    case 0:                                                 // reposition him
    {
        int t=0;
        int pos2=zc_game_rand()%160 + 16;
        bool placed=false;
        // (a 3.0 scrolling region: the screen it came from, upstream's screen_spawned)
        int hox, hoy;
        const mapscr *home = q30_region_sprite_home(getUID(), &hox, &hoy);

        while(!placed && t<160)
        {
            bool water;

            if(q30_active())
            {
                // 2.55/3.0: a whole square of water, shallow water too with flag 7; lava with flag 5, water
                // without it, or either with flag 6
                const int cid = q30_zora_water(((pos2&15)<<4)+hox, (pos2&0xF0)+hoy, q30_eflag(7) != 0);
                const Q30Combo *c = cid ? q30_combo(cid) : NULL;
                const bool lava = c && (c->usrflags & 0x1);
                water = cid && (q30_eflag(6) || lava == (q30_eflag(5) != 0));
            }
            else
                water = iswater(home->data[pos2]);

            if(water && (pos2&15)>0 && (pos2&15)<15)
            {
                x=((pos2&15)<<4)+hox;
                y=(pos2&0xF0)+hoy;

                if(!q30_eflag(8))                                    // (2.55/3.0's flag: it keeps its damage)
                    hp=guysbuf[id&0xFFF].hp;                         // refill life each time

                hxofs=1000;                                       // avoid hit detection
                stunclk=0;
                placed=true;
            }
            
            pos2+=19;
            
            if(pos2>=176)
                pos2-=160;
                
            ++t;
        }
        
        if(!placed || whistleclk>=88)                         // can't place him, he's gone
            return true;
            
    }
    break;
    
    case 35:
        if(!get_bit(quest_rules,qr_NEWENEMYTILES))
        {
            dir=(Link.y+8<y)?up:down;
        }
        
        hxofs=0;
        break;
        
//    case 35+19: addEwpn(x,y,z,ewFireball,0,d->wdp,0); break;
    case 35+19:
        addEwpn(x,y,z,wpn,2,wdp,dir,getUID(),q30_fz_px());
        sfx(fire_sfx(this,wpn),pan(int(x)));
        break;
        
    case 35+66:
        hxofs=1000;
        break;
        
    case 198:
        clk=-1;
        break;
    }
    
    return enemy::animate(index);
}

void eZora::draw(BITMAP *dest)
{
    if(clk<3)
        return;
        
    update_enemy_frame();
    enemy::draw(dest);
}

eStalfos::eStalfos(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    multishot= timer = fired = dashing = 0;
    haslink = false;
    dummy_bool[0]=false;
    shield= (flags&(inv_left | inv_right | inv_back |inv_front)) != 0;
    
    if(dmisc9==e9tARMOS && zc_game_rand()&1)
    {
        step=(dmisc10)/100.0;
        
        if(anim==aARMOS4)
        {
            // 2.55/3.0: a large one's second set of tiles comes after its whole first one (upstream's
            // qr_BROKEN_LARGE_ARMOS_ANIM off)
            if(q30_active() && (txsz>1 || tysz>1) && !q30_version_rule(599))
            {
                const int start_row = o_tile/TILES_PER_ROW, w = zc_max(1, txsz), h = zc_max(1, tysz);
                int tmp = o_tile + 16*w;
                tmp += (h-1)*TILES_PER_ROW*(tmp/TILES_PER_ROW - start_row);
                o_tile += TILES_PER_ROW*(tmp/TILES_PER_ROW - start_row + h);
            }
            else
                o_tile+=20;
        }
    }
    
    if(flags & guy_fadeflicker)
    {
        clk=0;
        superman = 1;
        fading=fade_flicker;

        if(!q30_eflag(3))     // (2.55/3.0's flag: it counts for the screen's enemies)
            count_enemy=false;

        dir=down;
        
        if(!canmove(down,(fix)8,spw_none))
            clk3=int(13.0/step);
    }
    else if(flags & guy_fadeinstant)
    {
        clk=0;
    }
    
    shadowdistance = 0;
    clk4 = clk5 = 0;
    //nets+2380;
}

bool eStalfos::animate(int index)
{
    if(dying)
    {
        if(haslink)
        {
            Link.setEaten(0);
            haslink=false;
        }
        
        if(dmisc9==e9tROPE && dmisc2==e2tBOMBCHU && !fired && q30_out_of_hp(this) && hp>-1000 && wpn>wEnemyWeapons)
        {
            hp=-1000;
//        weapon *ew=new weapon(x,y,z, ewBomb, 0, d->wdp, dir);
            // 2.50.0/2.50.1: the death blast does the enemy's weapon damage.
            weapon *ew=new weapon(x,y,z, wpn, 0, quest_250_before_build29() ? wdp : dmisc4, dir,-1,getUID(),false);
            Ewpns.add(ew);
            q30_shot_fakez(this);

            if(wpn==ewSBomb || wpn==ewBomb)
            {
                ew->step=0;
                ew->id=wpn;
                ew->misc=50;
                ew->clk=48;
            }

            fired=true;
        }
        else if(wpn && wpn!=ewBrang && dmisc2==e2tFIREOCTO)  // Fire Octo
        {
            if(!dummy_bool[0])
            {
                int wpn2 = wpn+dmisc3;

                if(wpn2 <= wEnemyWeapons || wpn2 >= wMax)
                {
                    wpn2=wpn;
                }

                // 2.50.0/2.50.1 fired the burst as type 2, so fireballs home in on Link.
                const int t = quest_250_before_build29() ? 2 : 0;
                const int q30_first = Ewpns.Count();
                dummy_bool[0]=true;
                addEwpn(x,y,z,wpn2,t,dmisc4,up, getUID(),q30_fz_px());
                addEwpn(x,y,z,wpn2,t,dmisc4,down, getUID(),q30_fz_px());
                addEwpn(x,y,z,wpn2,t,dmisc4,left, getUID(),q30_fz_px());
                addEwpn(x,y,z,wpn2,t,dmisc4,right, getUID(),q30_fz_px());
                addEwpn(x,y,z,wpn2,t,dmisc4,l_up, getUID(),q30_fz_px());
                addEwpn(x,y,z,wpn2,t,dmisc4,r_up, getUID(),q30_fz_px());
                addEwpn(x,y,z,wpn2,t,dmisc4,l_down, getUID(),q30_fz_px());
                addEwpn(x,y,z,wpn2,t,dmisc4,r_down, getUID(),q30_fz_px());

                for(int i = q30_first; q30_active() && i < Ewpns.Count(); ++i)
                    q30_weapon_no_pitfall((weapon*)Ewpns.spr(i));     // (2.55/3.0: upstream's never fall in pits)

                sfx(fire_sfx(this,wpn2,true),pan(int(x)));
            }
        }
        
        KillWeapon();
        return Dead(index);
    }
    //vire split
    else if((q30_out_of_hp(this) && dmisc2==e2tSPLIT) || (dmisc2==e2tSPLITHIT && hp>0 && hp<guysbuf[id&0xFFF].hp && !slide() && (sclk&255)<=1))  //Split into enemies
    {
        stop_bgsfx(index);
        int kids = guys.Count();
        int id2=dmisc3;
        
        for(int i=0; i < dmisc4; i++)
        {
//	    if (addenemy(x,y,id2+(guysbuf[id2].family==eeKEESE ? 0 : ((i+1)<<12)),-21-(i%4)))
            // (2.55/3.0's flag 5: they stay in place)
            if(addenemy(x,y,id2+((guysbuf[id2].family==eeKEESE || q30_eflag(5)) ? 0 : (i<<12)),-21-(i%4)))
                ((enemy*)guys.spr(kids+i))->count_enemy = false;
        }
        
        if(itemguy) // Hand down the carried item
        {
            guycarryingitem = guys.Count()-1;
            ((enemy*)guys.spr(guycarryingitem))->itemguy = true;
            itemguy = false;
        }
        
        if(haslink)
        {
            Link.setEaten(0);
            haslink=false;
        }
        
        if(deadsfx > 0 && dmisc2==e2tSPLIT)
            sfx(deadsfx,pan(int(x)));
            
        return true;
    }
    
    if(fading)
    {
        if(++clk4 > 60)
        {
            clk4=0;
            superman=0;
            fading=0;
            
            if(flags2&cmbflag_armos && q30_hz()==0)
                removearmos(x,y);
                
            clk2=0;
            
            newdir();
        }
        else return enemy::animate(index);
    }
    else if(flags2&cmbflag_armos && q30_hz()==0 && clk==0)
        removearmos(x,y);
        
    if(haslink)
    {
        Link.setX(x);
        Link.setY(y);
        ++clk2;
        
        if(clk2==(dmisc8==0 ? 95 : dmisc8))
        {
            switch(dmisc7)
            {
            case e7tEATITEMS:
            {
                for(int i=0; i<q30_items_end(); i++)
                {
                    if(itemsbuf[i].flags&ITEM_EDIBLE)
                        game->set_item(i, false);
                }
                
                break;
            }
            
            case e7tEATMAGIC:
                game->change_dmagic(-1*game->get_magicdrainrate());
                break;
                
            case e7tEATRUPEES:
                game->change_drupy(-1);
                break;
            }
            
            clk2=0;
        }
        
        if((clk&0x18)==8)                                       // stop its animation on the middle frame
            --clk;
    }
    else if(!(wpn==ewBrang && WeaponOut()))  //WeaponOut uses misc
    {
        // Movement engine
        if(clk>=0) switch(id>>12)
            {
            case 0: // Normal movement
            
                /*
                if((dmisc9==e9tLEEVER || dmisc9==e9tZ3LEEVER) && !slide()) //Leever
                {
                  // Overloading clk4 (Tribble clock) here...
                  step=17/100.0;
                  if(clk4<32)    misc=1;
                  else if(clk4<48)    misc=2;
                  else if(clk4<300) { misc=3; step = dstep/100.0; }
                  else if(clk4<316)   misc=2;
                  else if(clk4<412)   misc=1;
                  else if(clk4<540) { misc=0; step=0; }
                  else clk4=0;
                  if(clk4==48) clk=0;
                  hxofs=(misc>=2)?0:1000;
                  if (dmisc9==e9tLEEVER)
                	variable_walk(rate, homing, 0);
                  else
                	variable_walk_8(rate, homing, 4, 0);
                  break;
                }
                */
                if(dmisc9==e9tVIRE || dmisc9==e9tPOLSVOICE) //Vire
                {
                    vire_hop();
                    break;
                }
                else if(dmisc9==e9tROPE) //Rope charge
                {
                    if(!fired && dashing && !stunclk && !watch && !q30_frozenclock)
                    {
                        if(dmisc2==e2tBOMBCHU && LinkInRange(16) && wpn+dmisc3 > wEnemyWeapons) //Bombchu
                        {
				
			    if (  emulation_patches[emu210BOMBCHU] || get_bit(quest_rules,qr_BOMBCHUSUPERBOMB) ) 
			    {
				    hp=-1000;
                            
				    if(wpn+dmisc3 > wEnemyWeapons && wpn+dmisc3 < wMax)
				    {
					weapon *ew=new weapon(x,y,z, wpn+dmisc3, 0, dmisc4, dir,-1,getUID());
					Ewpns.add(ew);
					q30_shot_fakez(this);
					
					if(wpn==ewSBomb || wpn==ewBomb)
					{
					    ew->step=0;
					    ew->id=wpn+dmisc3;
					    ew->misc=50;
					    ew->clk=48;
					}
					
					fired=true;
				    }
				    else
				    {
					weapon *ew=new weapon(x,y,z, wpn, 0, dmisc4, dir,-1,getUID());
					Ewpns.add(ew);
					q30_shot_fakez(this);
					
					if(wpn==ewSBomb || wpn==ewBomb)
					{
					    ew->step=0;
					    ew->id=wpn;
					    ew->misc=50;
					    ew->clk=48;
					}
					
					fired=true;
				    }
			    }
			    
			    else
			    {
				    hp=-1000;
				    
				    int wpn2;
				    if(wpn+dmisc3 > wEnemyWeapons && wpn+dmisc3 < wMax)
					wpn2=wpn;
				    else
					wpn2=wpn;
				    
				    weapon *ew=new weapon(x,y,z, wpn2, 0, dmisc4, dir,-1,getUID());
				    Ewpns.add(ew);
				    q30_shot_fakez(this);
				    
				    if(wpn2==ewSBomb || wpn2==ewBomb)
				    {
					ew->step=0;
					ew->id=wpn2;
					ew->misc=50;
					ew->clk=48;
				    }
				    
				    fired=true;
			    }
                        }
                    }
                    
                    charge_attack();
                    break;
                }
                /*
                 * Boomerang-throwers have a halt count of 1
                 * Zols have a halt count of (zc_game_rand()&7)<<4
                 * Gels have a halt count of ((zc_game_rand()&7)<<3)+2
                 * Everything else has 48
                 */
                else
                {
                    if(wpn==ewBrang) // Goriya
                    {
                        halting_walk(rate,homing,0,hrate, 1);
                    }
                    else if(dmisc9==e9tNORMAL && wpn==0)
                    {
                        if(dmisc2==e2tSPLITHIT) // Zol
                        {
                            halting_walk(rate,homing,0,hrate,(zc_game_rand()&7)<<4);
                        }
                        else if(frate<=8 && starting_hp==1) // Gel
                        {
                            halting_walk(rate,homing,0,hrate,((zc_game_rand()&7)<<3)+2);
                        }
                        else // Other
                        {
                            halting_walk(rate,homing,0,hrate, 48);
                        }
                    }
                    else // Other
                    {
                        halting_walk(rate,homing,0,hrate, 48);
                    }
                }
                
                //if not in midair, and Link's swinging sword is nearby, jump.
                /*if (dmisc9==e9tZ3STALFOS && z==0 && (!(q30_sideview_gravity(tmpscr)) || !_walkflag(x,y+16,0))
                  && Link.getAttackClk()==5 && Link.getAttack()==wSword && distance(x,y,Link.getX(),Link.getY())<32)
                    {
                      facelink(false);
                      sclk=16+((dir^1)<<8);
                	fall=-FEATHERJUMP;
                      sfx(WAV_ZN1JUMP,pan(int(x)));
                    }*/
                break;
                
                // Following cases are for just after creation-by-splitting.
            case 1:
                if(misc==1)
                {
                    dir=up;
                    step=8;
                }
                
                if(misc<=2)
                {
                    move(step);
                    
                    if(!canmove(dir,(fix)0,0))
                        dir=down;
                }
                
                if(misc==3)
                {
                    if(canmove(right,(fix)16,0))
                        x+=16;
                }
                
                ++misc;
                break;
                
            case 2:
                if(misc==1)
                {
                    dir=down;
                    step=8;
                }
                
                if(misc<=2)
                {
                    move(step);
                    /*
                              if(!canmove(dir,(fix)0,0))
                                dir=up;
                    */
                }
                
                if(misc==3)
                {
                    if(canmove(left,(fix)16,0))
                        x-=16;
                }
                
                ++misc;
                break;
                
            default:
                if(misc==1)
                {
                    dir=(zc_game_rand()%4);
                    step=8;
                }
                
                if(misc<=2)
                {
                    move(step);
                    
                    if(!canmove(dir,(fix)0,0))
                        dir=dir^1;
                }
                
                if(misc==3)
                {
                    if(dir >= left && canmove(dir,(fix)16,0))
                        x+=(dir==left ? -16 : 16);
                }
                
                ++misc;
                break;
            }
            
        if(id>>12 && misc>=4) //recently spawned by a split enemy
        {
            id&=0xFFF;
            step = dstep/100.0;
            
            if(x<32) x=32;
            
            if(x>208) x=208;
            
            if(y<32) y=32;
            
            if(y>128) y=128;
            
            misc=3;
        }
    }
    else
    {
        //sfx(wpnsfx(wpn),pan(int(x)));
        if(clk2>2) clk2--;
    }
    
    // Fire Zol
    if(wpn && dmisc1==e1tEACHTILE && clk2==1 && !hclk)
    {
        addEwpn(x,y,z,wpn,0,wdp,dir, getUID(),q30_fz_px());
        sfx(fire_sfx(this,wpn),pan(int(x)));
        
        int i=Ewpns.Count()-1;
        weapon *ew = (weapon*)(Ewpns.spr(i));
        
        if(wpn==ewFIRETRAIL && wpnsbuf[ewFIRETRAIL].frames>1)
        {
            ew->aframe=zc_game_rand()%wpnsbuf[ewFIRETRAIL].frames;
            ew->tile+=ew->aframe;
        }
    }
    // Goriya
    else if(wpn==ewBrang && clk2==1 && sclk==0 && !stunclk && !q30_frozenclock && !watch && wpn && !WeaponOut())
    {
        misc=index+100;
        Ewpns.add(new weapon(x,y-q30_fz(),z,wpn,misc,wdp,dir, -1,getUID(),false));
        ((weapon*)Ewpns.spr(Ewpns.Count()-1))->dummy_bool[0]=false;
        
        if(dmisc1==2)
        {
            int ndir=dir;
            
            if(Link.x-x==0)
            {
                ndir=(Link.y+8<y)?up:down;
            }
            else //turn to face Link
            {
                double ddir=zc_atan2(double(y-(Link.y)),double(Link.x-x));
                
                if((ddir<=(((-2)*PI)/8))&&(ddir>(((-6)*PI)/8)))
                {
                    ndir=down;
                }
                else if((ddir<=(((2)*PI)/8))&&(ddir>(((-2)*PI)/8)))
                {
                    ndir=right;
                }
                else if((ddir<=(((6)*PI)/8))&&(ddir>(((2)*PI)/8)))
                {
                    ndir=up;
                }
                else
                {
                    ndir=left;
                }
            }
            
            ((weapon*)Ewpns.spr(Ewpns.Count()-1))->dummy_bool[0]=true;
            
            if(canmove(ndir))
            {
                dir=ndir;
            }
        }
    }
    else if((clk2==16 || dmisc1==e1tCONSTANT) &&  dmisc1!=e1tEACHTILE && wpn && wpn!=ewBrang && sclk==0 && !stunclk && !q30_frozenclock && !watch)
        switch(dmisc1)
        {
        case e1tCONSTANT: //Deathnut
        {
            // Overloading clk5 (Like Like clock) to avoid making another clock just for this attack...
            if(clk5>64)
            {
                clk5=0;
                fired=false;
            }
            
            clk5+=(zc_game_rand()&3);
            
            if((clk5>24)&&(clk5<52))
            {
                tile+=20;                                         //firing
                
                if(!fired&&(clk5>=38))
                {
                    Ewpns.add(new weapon(x,y,z, wpn, 0, wdp, dir, -1,getUID(),false));
                    q30_shot_fakez(this);
                    sfx(fire_sfx(this,wpn),pan(int(x)));
                    fired=true;
                }
            }
            
            break;
        }
        
        case e1tFIREOCTO: //Fire Octo
            timer=zc_game_rand()%50+50;
            break;
            
        default:
            FireWeapon();
            break;
        }
        
    /* Fire again if:
     * - clk2 about to run out
     * - not already double-firing (dmisc1 is 1)
     * - not carrying Link
     * - one in 0xF chance
     */
    if(clk2==1 && (multishot < dmisc6) && dmisc1 != e1tEACHTILE && !haslink && !(zc_game_rand()&15))
    {
#if 1
        newdir(rate, homing, grumble);
#else
        dir^=2;
#endif
        clk2=28;
        ++multishot;
    }
    
    if(clk2==0)
    {
        multishot = 0;
    }
    
    if(timer)  //Fire Octo
    {
        clk2=15; //this keeps the octo in place until he's done firing
        
        if(!(timer%4))
        {
            FireBreath(false);
        }
        
        --timer;
    }
    
    if(dmisc2==e2tTRIBBLE)
        ++clk4;
        
    if(clk4==(dmisc5 ? dmisc5 : 256) && (dmisc2==e2tTRIBBLE) && dmisc3 && dmisc4)
    {
        int kids = guys.Count();
        int id2=dmisc3; 
	
        
        for(int i=0; i<dmisc4; i++)
        {
            if(addenemy(x,y,id2,-24))
            {
                if(itemguy) // Hand down the carried item
                {
                    guycarryingitem = guys.Count()-1;
                    ((enemy*)guys.spr(guycarryingitem))->itemguy = true;
                    itemguy = false;
                }
                
                ((enemy*)guys.spr(kids+i))->count_enemy = false;
            }
        }
        
        if(haslink)
        {
            Link.setEaten(0);
            haslink=false;
        }
        
        stop_bgsfx(index);
        return true;
    }
    
    return enemy::animate(index);
}

void eStalfos::draw(BITMAP *dest)
{
    /*if ((dmisc9==e9tLEEVER || dmisc9==e9tZ3LEEVER) && misc<=0) //Submerged
    {
      clk4--; //Kludge
      return;
    }*/
    
    /*if ((dmisc9==e9tLEEVER || dmisc9==e9tZ3LEEVER) && misc>1)
    {
      cs = dcset;
    }*/
    update_enemy_frame();
    
    if((dmisc2==e2tBOMBCHU)&&dashing)
    {
        tile+=20;
    }
    
    enemy::draw(dest);
}

void eStalfos::drawshadow(BITMAP *dest, bool translucent)
{
    int tempy=yofs;
    
    /*
      if (clk6 && dir>=left && !get_bit(quest_rules,qr_ENEMIESZAXIS)) {
        flip = 0;
        int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
          (clk/(frate/4)):((clk>=(frate>>1))?1:0);
        shadowtile = q30_shadow_tile(iwShadow)+f2;
        yofs+=q30_tile16((int)y+17)-y;
        yofs+=8;
      }
    */
    if((dmisc9 == e9tPOLSVOICE || dmisc9==e9tVIRE) && !get_bit(quest_rules,qr_ENEMIESZAXIS))
    {
        flip = 0;
        int fdiv = frate/4;
        int efrate = fdiv == 0 ? 0 : clk/fdiv;
        
        int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
               efrate:((clk>=(frate>>1))?1:0);
        shadowtile = q30_shadow_tile(iwShadow);
        
        if(get_bit(quest_rules,qr_NEWENEMYTILES))
        {
            shadowtile+=f2;
        }
        else
        {
            shadowtile+=f2?1:0;
        }
        
        yofs+=shadowdistance;
        yofs+=8;
    }

    // 2.55/3.0: a jumping Pols Voice or Vire has a shadow with the Z axis too (qr_POLVIRE_NO_SHADOW off)
    if((dmisc9 == e9tPOLSVOICE || dmisc9==e9tVIRE) && !q30_version_rule(338))
    {
        flip = 0;
        const int fdiv = frate/4;
        const int efrate = fdiv == 0 ? 0 : clk/fdiv;
        shadowtile = q30_shadow_tile(iwShadow) + (get_bit(quest_rules,qr_NEWENEMYTILES) ? efrate : clk>=(frate>>1) ? 1 : 0);
    }
    
    enemy::drawshadow(dest, translucent);
    yofs=tempy;
}

int eStalfos::takehit(weapon *w)
{
    int wpnId = w->id;
    int wpnDir = w->dir;
    
    if(wpnId==wHammer && shield && (flags & guy_bkshield)
            && ((flags&inv_front && wpnDir==(dir^down)) || (flags&inv_back && wpnDir==(dir^up))
                || (flags&inv_left && wpnDir==(dir^left)) || (flags&inv_right && wpnDir==(dir^right))))
    {
        shield = false;
        flags &= ~(inv_left|inv_right|inv_back|inv_front);
        
        if(get_bit(quest_rules,qr_BRKNSHLDTILES))
            o_tile=s_tile;
    }
    
    int ret = enemy::takehit(w);
    
    if(sclk && dmisc2==e2tSPLITHIT)
        sclk+=128;
        
    return ret;
}

// 2.55/3.0: whether a dashing Rope goes 1 pixel a frame faster than it walks (upstream's
// qr_ROPE_ENEMIES_SPEED_NOT_CONFIGURABLE, 486, on for quests from before its attribute 10 set the
// dash's speed: compat rules before 81 in a 3.0 quest, 2.55 before 2.55.6)
static bool q30_rope_speed_fixed()
{
    extern int q255_header_version[3];
    const int *v = q255_header_version;

    if(q30_quest_rule(486))
        return true;

    if(v[0] >= 3)
        return q255_compat_rule_version < 81;

    return v[0] < 2 || v[1] < 55 || (v[1] == 55 && v[2] < 6);
}

void eStalfos::charge_attack()
{
    if(slide())
        return;
        
    if(clk<0 || dir<0 || stunclk || watch || ceiling || q30_frozenclock)
        return;
        
    if(clk3<=0)
    {
        fix_coords(true);
        
        if(!dashing)
        {
            int ldir = lined_up(7,false);
            
            if(ldir!=-1 && canmove(ldir))
            {
                dir=ldir;
                dashing=true;
                step=(dstep/100.0)+1;

                if(q30_active() && dmisc10 > 0 && !q30_rope_speed_fixed())
                    step=dmisc10/100.0;
            }
            else newdir(4,0,0);
        }
        
        if(!canmove(dir))
        {
            step=dstep/100.0;
            newdir();
            dashing=false;
        }
        
        fix div = step;
        
        if(div == 0)
            div = 1;
            
        clk3=(int)(16.0/div);
        return;
    }
    
    move(step);
    --clk3;
}

void eStalfos::vire_hop()
{
    if(dmisc9!=e9tPOLSVOICE)
    {
        if(sclk!=0) //Vires with split on hit, only! -Z
	{
            if (dmisc2==e2tSPLITHIT) return;
	}
    }
    else sclk=0;
    
    if(clk<0 || dying || stunclk || watch || ceiling || q30_frozenclock)
        return;
        
    int jump_width;
    int jump_height;
    
    if(dmisc9==e9tPOLSVOICE)
    {
        jump_width=2;
        jump_height=27;
    }
    else
    {
        jump_width=1;
        jump_height=16;
    }

    if(q30_active() && dmisc10>0)       // (2.55/3.0: attribute 10, how high it jumps)
        jump_height=dmisc10;
    
    y=floor_y;
    
    if(clk3<=0)
    {
        fix_coords();
        
        //z=0;
        //if we're not in the middle of a jump or if we can't complete the current jump in the current direction
        if(clk2<=0 || !canmove(dir,(fix)1,spw_floater) || (q30_sideview_gravity(tmpscr) && ON_SIDEPLATFORM))
            newdir(rate,homing,dmisc9==e9tPOLSVOICE ? spw_floater : spw_none);
            
        if(clk2<=0)
        {
            //z=0;
            if(!canmove(dir,(fix)2,spw_none) || m_walkflag(x,y,spw_none) || (zc_game_rand()&15)>=hrate)
                clk2=(wpn==ewBrang ? 1 : 16*jump_width/step);
        }
        
        if(dmisc9!=e9tPOLSVOICE && dir>=left) //if we're moving left or right
        {
            clk2=16*jump_width/step;
        }
        
        clk3=int(16.0/step);
    }
    
    --clk3;
    
    if(dmisc9==e9tPOLSVOICE || clk2>0)
        move(step);
        
    floor_y=y;
    clk2--;
    
    //if we're in the middle of a jump
    if(clk2>0 && (dir>=left || dmisc9==e9tPOLSVOICE))
    {
        int h = fixtoi(fixsin(itofix(clk2*128*step/(16*jump_width)))*jump_height);
        
        if(get_bit(quest_rules,qr_ENEMIESZAXIS) && !(q30_sideview_gravity(tmpscr)))
        {
            if(q30_uses_fakez(this))
                fakez=long(h)*10000;
            else
                z=h;
        }
        else
        {
            //y+=fixtoi(fixsin(itofix((clk2+1)*128*step/(16*jump_width)))*jump_height);
            //y-=h;
            y=floor_y-h;
            shadowdistance=h;
        }
    }
    else
        shadowdistance = 0;
}

void eStalfos::eatlink()
{
    if(!haslink && Link.getEaten()==0 && Link.getAction() != hopping && Link.getAction() != swimming)
    {
        haslink=true;
        y=floor_y;
        z=0;
        
        if(Link.isSwimming())
        {
            Link.setX(x);
            Link.setY(y);
        }
        else
        {
            x=Link.getX();
            y=Link.getY();
        }
        
        clk2=0;
    }
}

bool eStalfos::WeaponOut()
{
    for(int i=0; i<Ewpns.Count(); i++)
    {
        if(((weapon*)Ewpns.spr(i))->parentid==getUID() && Ewpns.spr(i)->id==ewBrang)
        {
            return true;
        }
        
        /*if (bgsfx > 0 && guys.idCount(id) < 2) // count self
          stop_sfx(bgsfx);
        */
    }
    
    return false;
}

void eStalfos::KillWeapon()
{
    for(int i=0; i<Ewpns.Count(); i++)
    {
        if(((weapon*)Ewpns.spr(i))->type==misc && Ewpns.spr(i)->id==ewBrang)
        {
            //only kill this Goriya's boomerang -DD
            if(((weapon *)Ewpns.spr(i))->parentid == getUID())
            {
                Ewpns.del(i);
            }
        }
    }
    
    if(wpn==ewBrang && !Ewpns.idCount(ewBrang))
    {
        stop_sfx(WAV_BRANG);
    }
}

void eStalfos::break_shield()
{
    if(!shield)
        return;
        
    flags&=~(inv_front | inv_back | inv_left | inv_right);
    shield=false;
    
    if(get_bit(quest_rules,qr_BRKNSHLDTILES))
        o_tile=s_tile;
}

eKeese::eKeese(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    dir=(zc_game_rand()&7)+8;
    step=0;
    movestatus=1;

    if(q30_active())    // 2.55/3.0 (upstream): a keese's starting step (attribute 19), and style 2 starts flying
    {
        if(dmisc1 != 1 && q30_dmisc[3] > 0)
            step = q30_dmisc[3]/100.0;

        if(dmisc1 == 2)
            movestatus=2;
    }
    c=0;
    hxofs=2;
    hxsz=12;
    hyofs=4;
    hysz=8;
    clk4=0;
    //nets;
    dummy_int[1]=0;
}

bool eKeese::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(q30_active())    // 2.55/3.0 (upstream): attribute 1 is 1 for a bat; the pause, speed-up rate and step from attributes 16-18
    {
        if(dmisc1 == 1)
            floater_walk(rate,hrate,dstep/100,(fix)0,10,q30_dmisc[0],q30_dmisc[1]);
        else if(q30_dmisc[2])
            floater_walk(rate,hrate,dstep/100,fix(q30_dmisc[2]/100.0),-1,q30_dmisc[0],q30_dmisc[1]);
        else
            floater_walk(rate,hrate,dstep/100,dstep/1000,10,q30_dmisc[0],q30_dmisc[1]);
    }
    else if(dmisc1)
    {
        floater_walk(rate,hrate,dstep/100,(fix)0,10,0,0);
    }
    else
    {
        floater_walk(rate,hrate,dstep/100,dstep/1000,10,120,16);
    }
    
    if(dmisc2 == e2tKEESETRIB)
    {
        if(++clk4==((q30_active() && q30_dmisc[4]>0) ? q30_dmisc[4] : 256))     // (2.55/3.0: attribute 20)
        {
            if(!m_walkflag(x,y,0))
            {
                int kids = guys.Count();
                bool success = false;
                int id2=dmisc3;
	
		
                success = 0 != addenemy((fix)x,(fix)y,id2,-24);
                
                if(success)
                {
                    if(itemguy) // Hand down the carried item
                    {
                        guycarryingitem = guys.Count()-1;
                        ((enemy*)guys.spr(guycarryingitem))->itemguy = true;
                        itemguy = false;
                    }
                    
                    ((enemy*)guys.spr(kids))->count_enemy = count_enemy;
                }
                
                stop_bgsfx(index);
                return true;
            }
            else
            {
                clk4=0;
            }
        }
    }
    // Keese Tribbles stay on the ground, so there's no problem when they transform.
    else if(get_bit(quest_rules,qr_ENEMIESZAXIS) && !(q30_sideview_gravity(tmpscr)))
    {
        const fix q30_oz=z;
        z=int(step/(dstep/100.0));
        // Some variance in keese flight heights when away from Link
        if(q30_version_rule(337))   // qr_OLD_KEESE_Z_AXIS
            z+=int(step*zc_max(0,(distance(x,y,LinkX(),LinkY())-128)/10));
        else
            z+=int(step*zc_max(0,(distance(x,y,LinkX(),LinkY())-40)/4));

        if(q30_uses_fakez(this))    // (the same height, as FakeZ)
        {
            fakez=long(int(z))*10000;
            z=q30_oz;
        }
    }
    
    return enemy::animate(index);
}

void eKeese::drawshadow(BITMAP *dest, bool translucent)
{
    int tempy=yofs;
    flip = 0;
    shadowtile = q30_shadow_tile(iwShadow)+posframe;
    yofs+=8;
    
    if(!get_bit(quest_rules,qr_ENEMIESZAXIS))
        yofs+=int(step/(dstep/1000.0));
        
    enemy::drawshadow(dest, translucent);
    yofs=tempy;
}

void eKeese::draw(BITMAP *dest)
{
    update_enemy_frame();
    enemy::draw(dest);
}

eWizzrobe::eWizzrobe(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
//  switch(d->misc1)
    switch(dmisc1)
    {
    case 0:
        hxofs=1000;
        fading=fade_invisible;
        // Set clk to just before the 'reappear' threshold
        clk=zc_min(clk+(146+zc_max(0,dmisc5))+14,(146+zc_max(0,dmisc5))-1);
        break;
        
    default:
        dir=(loadside==right)?right:left;
        misc=-3;
        break;
    }
    
    //netst+2880;
    charging=false;
    firing=false;
    fclk=0;
    
    if(!dmisc1) frate=1200+146; //1200 = 20 seconds
}

// 1.92 and 2.10 quests: every teleporting Wizzrobe but the red one appears at a random
// spot facing Link. Their spot test also let through any spot at least 32 px above or
// below Link, walkable or not; later versions require a walkable spot either way.
static bool wizzrobe_spot_ok(fix wx, fix wy)
{
    const bool open  = !m_walkflag(wx,wy,spw_door);
    const bool far_x = abs(wx-Link.getX())>=32;
    const bool far_y = abs(wy-Link.getY())>=32;
    return quest_192_210() ? ((open && far_x) || far_y) : (open && (far_x || far_y));
}

bool eWizzrobe::animate(int index)
{
    if(dying)
    {
        return Dead(index);
    }
    
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(dmisc1) // Floating
    {
        wizzrobe_attack();
    }
    else // Teleporting
    {
        if(watch || (stunclk && !q30_version_rule(326)))   // (2.55/3.0: stunning one stops it, qr_WIZZROBES_DONT_OBEY_STUN off)
        {
            fading=0;
            hxofs=0;
        }
        else switch(clk)
            {
            case 0:
                if(!dmisc2)
                {
		    // Wizzrobe Misc4 controls whether wizzrobes can teleport on top of solid combos,
		    // but should not appear on dungeon walls.	
		    if ( quest_header_zelda_version <= 0x190 ) place_on_axis(true, false); //1.84, and probably 1.90 wizzrobes should NEVER appear in dungeon walls.-Z (1.84 confirmed, 15th January, 2019 by Chris Miller).
                    else if ( (quest_192_210() && (id&0xFFF) != eWIZ1) || q30_eflag(5) ) // 1.92/2.10: all but the red one; 2.55/3.0: flag 5
		    {
			    //2.10 Windrobe
			    //randomise location and face Link
			int t=0;
			bool placed=false;
                    
			while(!placed && t<160)
			{
				if(isdungeon())
				{
					x=((zc_game_rand()%12)+2)*16;
					y=((zc_game_rand()%7)+2)*16;
				}
				else
				{
					x=((zc_game_rand()%14)+1)*16;
					y=((zc_game_rand()%9)+1)*16;
				}
                        
				if(q30_home_place(this) && wizzrobe_spot_ok(x,y))
				{
					placed=true;
				}
                        
				++t;
			}
                    
			if(abs(x-Link.getX())<abs(y-Link.getY()))
			{
				if(y<Link.getY())
				{
					dir=down;
				}
				else
				{
					dir=up;
				}
			}
			else
			{
				if(x<Link.getX())
				{
					dir=right;
				}
				else
				{
					dir=left;
				}
			}
                    
			if(!placed)                                       // can't place him, he's gone
				return true;
                
			    
			//wizzrobe_attack(); //COmplaint about 2.10 Windrobes not behaving as they did in 2.10. Let's try it this way. -Z
			//wizzrobe_attack_for_real(); //doing this makes them fire twice. The rest is correct.
		    }
		    else place_on_axis(true, dmisc4!=0);
                }
                else
                {
                    int t=0;
                    bool placed=false;
                    
                    while(!placed && t<160)
                    {
                        if(isdungeon())
                        {
                            x=((zc_game_rand()%12)+2)*16;
                            y=((zc_game_rand()%7)+2)*16;
                        }
                        else
                        {
                            x=((zc_game_rand()%14)+1)*16;
                            y=((zc_game_rand()%9)+1)*16;
                        }
                        
                        if(q30_home_place(this) && wizzrobe_spot_ok(x,y))
                        {
                            placed=true;
                        }
                        
                        ++t;
                    }
                    
                    if(abs(x-Link.getX())<abs(y-Link.getY()))
                    {
                        if(y<Link.getY())
                        {
                            dir=down;
                        }
                        else
                        {
                            dir=up;
                        }
                    }
                    else
                    {
                        if(x<Link.getX())
                        {
                            dir=right;
                        }
                        else
                        {
                            dir=left;
                        }
                    }
                    
                    if(!placed)                                       // can't place him, he's gone
                        return true;
                }
                
                fading=fade_flicker;
                hxofs=0;
                break;
                
            case 64:
                fading=0;
                charging=true;
                break;
                
            case 73:
                charging=false;
                firing=40;
                break;
                
            case 83:
                wizzrobe_attack_for_real();
                break;
                
            case 119:
                firing=false;
                charging=true;
                break;
                
            case 128:
                fading=fade_flicker;
                charging=false;
                break;
                
            case 146:
                fading=fade_invisible;
                hxofs=1000;
                
                //Fall through
            default:
                if(clk>=(146+zc_max(0,dmisc5)))
                    clk=-1;
                    
                break;
            }
    }
    
    return enemy::animate(index);
}


void eWizzrobe::wizzrobe_attack_for_real()
{
    if(wpn==0)  // Edited enemies
        return;
        
    if(dmisc2 == 0)  //normal weapon
    {
        addEwpn(x,y,z,wpn,0,wdp,dir,getUID(),q30_fz_px());
        sfx(fire_sfx_or(this,WAV_WAND),pan(int(x)));
    }
    else if(dmisc2 == 1) // ring of fire
    {
        const int q30_first = Ewpns.Count();
        addEwpn(x,y,z,wpn,0,wdp,up,getUID(),q30_fz_px());
        addEwpn(x,y,z,wpn,0,wdp,down,getUID(),q30_fz_px());
        addEwpn(x,y,z,wpn,0,wdp,left,getUID(),q30_fz_px());
        addEwpn(x,y,z,wpn,0,wdp,right,getUID(),q30_fz_px());
        addEwpn(x,y,z,wpn,0,wdp,l_up,getUID(),q30_fz_px());
        addEwpn(x,y,z,wpn,0,wdp,r_up,getUID(),q30_fz_px());
        addEwpn(x,y,z,wpn,0,wdp,l_down,getUID(),q30_fz_px());
        addEwpn(x,y,z,wpn,0,wdp,r_down,getUID(),q30_fz_px());

        for(int i = q30_first; q30_active() && i < Ewpns.Count(); ++i)
            q30_weapon_no_pitfall((weapon*)Ewpns.spr(i));     // (2.55/3.0: upstream's never fall in pits)

	// 2.55/3.0 (upstream): the enemy's fire sound, or for data older than v51 the fire sound before
	// the weapon's own (with qr_8WAY_SHOT_SFX_DEP, the fire sound again; arrows have none of their own)
	if(q30_active() && q255_guys_version < 51) sfx(WAV_FIRE,pan(int(x)));

	if(q30_active() && q255_guys_version >= 51) sfx(fire_sfx(this,wpn),pan(int(x)));
	else if(q30_active() && (q30_quest_rule(277) || wpn == ewArrow)) sfx(WAV_FIRE,pan(int(x)));
	else if (  emulation_patches[emu8WAYSHOTSFX] ) sfx(WAV_FIRE,pan(int(x))); 
	else
	{
		switch(wpn)
		{
			case ewFireball: sfx(40,pan(int(x))); break;
				
			case ewArrow: sfx(1,pan(int(x))); break; //Ghost.zh has 0?
			case ewBrang: sfx(4,pan(int(x))); break; //Ghost.zh has 0?
			case ewSword: sfx(20,pan(int(x))); break; //Ghost.zh has 0?
			case ewRock: sfx(51,pan(int(x))); break;
			case ewMagic: sfx(32,pan(int(x))); break;
			case ewBomb: sfx(3,pan(int(x))); break; //Ghost.zh has 0?
			case ewSBomb: sfx(3,pan(int(x))); break; //Ghost.zh has 0?
			case ewLitBomb: sfx(21,pan(int(x))); break; //Ghost.zh has 0?
			case ewLitSBomb:  sfx(21,pan(int(x))); break; //Ghost.zh has 0?
			case ewFireTrail:  sfx(13,pan(int(x))); break;
			case ewFlame: sfx(13,pan(int(x))); break;
			case ewWind: sfx(32,pan(int(x))); break;
			case ewFlame2: sfx(13,pan(int(x))); break;
			case ewFlame2Trail: sfx(13,pan(int(x))); break;
			case ewIce: sfx(44,pan(int(x))); break;
			case ewFireball2: sfx(40,pan(int(x))); break; //fireball (rising)
			default: sfx(WAV_FIRE,pan(int(x)));  break;
			
		}
	}
    }
    else if(dmisc2==2 && q30_active())  // (2.55/3.0: up to attribute 6 at once, or 3, and attribute 7 in all)
    {
        if(q30_summon_enemy(this,dmisc3,dmisc6 ? dmisc6 : 3,dmisc7 ? dmisc7 : 41,true))
            sfx(fire_sfx_or(this,WAV_FIRE),pan(int(x)));
    }
    else if(dmisc2==3 && q30_active())
    {
        if(q30_summon_layered_enemies(this,dmisc6 ? dmisc6 : 3,dmisc7 ? dmisc7 : 201,true))
            sfx(fire_sfx_or(this,get_bit(quest_rules,qr_MORESOUNDS) ? WAV_ZN1SUMMON : WAV_FIRE),pan(int(x)));
    }
    else if(dmisc2==2)  // summons specific enemy
    {
        int bc=0;
        
        for(int gc=0; gc<guys.Count(); gc++)
        {
            if((((enemy*)guys.spr(gc))->id) == dmisc3)
            {
                ++bc;
            }
        }
        
        if(bc<=40)
        {
            int kids = guys.Count();
            int bats=(zc_game_rand()%3)+1;
            
            for(int i=0; i<bats; i++)
            {
                // Summon bats (or anything)
                if(addenemy(x,y,dmisc3,-10))
                {
                    ((enemy*)guys.spr(kids+i))->count_enemy = false;
                }
            }
            
            sfx(fire_sfx_or(this,WAV_FIRE),pan(int(x)));
        }
    }
    else if(dmisc2==3)  //summon from layer
    {
        if(count_layer_enemies()==0)
        {
            return;
        }
        
        int kids = guys.Count();
        
        if(kids<200)
        {
            int newguys=(zc_game_rand()%3)+1;
            bool summoned=false;
            
            for(int i=0; i<newguys; i++)
            {
                int id2=vbound(random_layer_enemy(),eSTART,eMAXGUYS-1);
                int x2=0;
                int y2=0;
                
                for(int k=0; k<20; ++k)
                {
                    // (a 3.0 scrolling region: upstream places them on its top-left screen)
                    x2=16*((zc_game_rand()%12)+2)-q30_region_offset_x();
                    y2=16*((zc_game_rand()%7)+2)-q30_region_offset_y();
                    
                    if(!m_walkflag(x2,y2,0) && (abs(x2-Link.getX())>=32 || abs(y2-Link.getY())>=32))
                    {
                        if(addenemy(x2,y2,get_bit(quest_rules,qr_ENEMIESZAXIS) ? 64 : 0,id2,-10))
                            ((enemy*)guys.spr(kids+i))->count_enemy = false;
                            
                        summoned=true;
                        break;
                    }
                }
            }
            
            if(summoned)
            {
                sfx(fire_sfx_or(this,get_bit(quest_rules,qr_MORESOUNDS) ? WAV_ZN1SUMMON : WAV_FIRE),pan(int(x)));
            }
        }
    }
}


void eWizzrobe::wizzrobe_attack()
{
    if(clk<0 || dying || stunclk || watch || ceiling || q30_frozenclock)
        return;
        
    if(clk3<=0 || ((clk3&31)==0 && !canmove(dir,(fix)1,spw_door) && !misc))
    {
        fix_coords();
        
        switch(misc)
        {
        case 1:                                               //walking
            if(!m_walkflag(x,y,spw_door))
                misc=0;
            else
            {
                clk3=16;
                
                if(!canmove(dir,(fix)1,spw_wizzrobe))
                {
                    wizzrobe_newdir(0);
                }
            }
            
            break;
            
        case 2:                                               //phasing
        {
            int jx=x;
            int jy=y;
            int jdir=-1;
            
            switch(zc_game_rand()&7)
            {
            case 0:
                jx-=32;
                jy-=32;
                jdir=15;
                break;
                
            case 1:
                jx+=32;
                jy-=32;
                jdir=9;
                break;
                
            case 2:
                jx+=32;
                jy+=32;
                jdir=11;
                break;
                
            case 3:
                jx-=32;
                jy+=32;
                jdir=13;
                break;
            }
            
            if(jdir>0 && jx>=32 && jx<=208 && jy>=32 && jy<=128)
            {
                misc=3;
                clk3=32;
                dir=jdir;
                break;
            }
        }
        
        case 3:
            dir&=3;
            misc=0;
            
        case 0:
            wizzrobe_newdir(64);
            
        default:
            if(!canmove(dir,(fix)1,spw_door))
            {
                if(canmove(dir,(fix)15,spw_wizzrobe))
                {
                    misc=1;
                    clk3=16;
                }
                else
                {
                    wizzrobe_newdir(64);
                    misc=0;
                    clk3=32;
                }
            }
            else
            {
                clk3=32;
            }
            
            break;
        }
        
        if(misc<0)
            ++misc;
    }
    
    --clk3;
    
    switch(misc)
    {
    case 1:
    case 3:
        step=1.0;
        break;
        
    case 2:
        step=0;
        break;
        
    default:
        step=0.5;
        break;
        
    }
    
    move(step);
    
//  if(d->misc1 && misc<=0 && clk3==28)
    if(dmisc1 && misc<=0 && clk3==28)
    {
        if(dmisc2 != 1)
        {
            if(lined_up(8,false) == dir)
            {
//        addEwpn(x,y,z,wpn,0,wdp,dir,getUID());
//        sfx(WAV_WAND,pan(int(x)));
                wizzrobe_attack_for_real();
                fclk=30;
            }
        }
        else
        {
            if((zc_game_rand()%500)>=400)
            {
                wizzrobe_attack_for_real();
                fclk=30;
            }
        }
    }
    
    if(misc==0 && (zc_game_rand()&127)==0)
        misc=2;
        
    if(misc==2 && clk3==4)
        fix_coords();
        
    if(!(charging||firing))                               //should never be charging or firing for these wizzrobes
    {
        if(fclk>0)
        {
            --fclk;
        }
    }
    
}

void eWizzrobe::wizzrobe_newdir(int homing)
{
    // Wizzrobes shouldn't move to the edge of the screen;
    // if they're already there, they should move toward the center
    if(x<32)
        dir=right;
    else if(x>=224)
        dir=left;
    else if(y<32)
        dir=down;
    else if(y>=144)
        dir=up;
    else
        newdir(4,homing,spw_wizzrobe);
}

void eWizzrobe::draw(BITMAP *dest)
{
//  if(d->misc1 && (misc==1 || misc==3) && (clk3&1) && hp>0 && !watch && !stunclk)                          // phasing
    if(dmisc1 && (misc==1 || misc==3) && (clk3&1) && hp>0 && !watch && !stunclk)                          // phasing
        return;
        
    int tempint=dummy_int[1];
    bool tempbool1=dummy_bool[1];
    bool tempbool2=dummy_bool[2];
    dummy_int[1]=fclk;
    dummy_bool[1]=charging;
    dummy_bool[2]=firing;
    update_enemy_frame();
    dummy_int[1]=tempint;
    dummy_bool[1]=tempbool1;
    dummy_bool[2]=tempbool2;
    enemy::draw(dest);
}
