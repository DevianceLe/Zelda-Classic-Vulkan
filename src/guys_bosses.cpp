//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  guys_bosses.cpp
//
//  The bosses: Dodongo, Aquamentus, Gohma, Digdogger, Ganon, Moldorm, Lanmola, Manhandla, Gleeok and Patra.
//  (part of guys.cpp until X.18)
//
//--------------------------------------------------------

#include "guys_local.h"

/*********************************/
/**********   Bosses   ***********/
/*********************************/

eDodongo::eDodongo(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    fading=fade_flash_die;
    //nets+5120;
    
    if(dir==down&&y>=128)
    {
        dir=up;
    }
    
    if(dir==right&&x>=208)
    {
        dir=left;
    }
}

bool eDodongo::animate(int index)
{
    if(dying)
    {
        return Dead(index);
    }
    
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(clk2)                                                  // ate a bomb
    {
        if(--clk2==0)
            hp-=misc;                                             // store bomb's power in misc
    }
    else
        constant_walk(rate,homing,spw_clipright);
        
    hxsz = (dir<=down) ? 16 : 32;
    //    hysz = (dir>=left) ? 16 : 32;
    
    return enemy::animate(index);
}

void eDodongo::draw(BITMAP *dest)
{
    tile=o_tile;
    
    if(clk<0)
    {
        enemy::draw(dest);
        return;
    }
    
    update_enemy_frame();
    enemy::draw(dest);
    
    if(dummy_int[1]!=0)  //additional tiles
    {
        tile+=dummy_int[1]; //second tile is previous tile
        xofs-=16;           //new xofs change
        enemy::draw(dest);
        xofs+=16;
    }
    
}

int eDodongo::takehit(weapon *w)
{
    int wpnId = w->id;
    int power = w->power;
    int wpnx = w->x;
    int wpny = w->y;
    
    if(dying || clk<0 || clk2>0 || (superman && !(superman>1 && wpnId==wSBomb)))
        return 0;
        
    switch(wpnId)
    {
    case wPhantom:
        return 0;
        
    case wFire:
    case wBait:
    case wWhistle:
    case wWind:
    case wSSparkle:
    case wFSparkle:
        return 0;
        
    case wLitBomb:
    case wLitSBomb:
        if(abs(wpnx-((dir==right)?x+16:x)) > 7 || abs(wpny-y) > 7)
            return 0;
            
        clk2=96;
        misc=power;
        
        if(wpnId==wLitSBomb)
            item_set=isSBOMB100;
            
        return 1;
        
    case wBomb:
    case wSBomb:
        if(abs(wpnx-((dir==right)?x+16:x)) > 8 || abs(wpny-y) > 8)
            return 0;
            
        stunclk=160;
        misc=wpnId;                                           // store wpnId
        return 1;
        
    case wSword:
        if(stunclk)
        {
            sfx(WAV_EHIT,pan(int(x)));
            hp=0;
            item_set = (misc==wSBomb) ? isSBOMB100 : isBOMB100;
            fading=0;                                           // don't flash
            return 1;
        }
        
    default:
        sfx(WAV_CHINK,pan(int(x)));
    }
    
    return 1;
}

eDodongo2::eDodongo2(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    fading=fade_flash_die;
    //nets+5180;
    previous_dir=-1;
    
    if(dir==down&&y>=128)
    {
        dir=up;
    }
    
    if(dir==right&&x>=208)
    {
        dir=left;
    }
}

bool eDodongo2::animate(int index)
{
    if(dying)
    {
        return Dead(index);
    }
    
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(clk2)                                                  // ate a bomb
    {
        if(--clk2==0)
            hp-=misc;                                             // store bomb's power in misc
    }
    else
        constant_walk(rate,homing,spw_clipbottomright);
        
    hxsz = (dir<=down) ? 16 : 32;
    hysz = (dir>=left) ? 16 : 32;
    hxofs=(dir>=left)?-8:0;
    hyofs=(dir<left)?-8:0;
    
    return enemy::animate(index);
}

void eDodongo2::draw(BITMAP *dest)
{
    if(clk<0)
    {
        enemy::draw(dest);
        return;
    }
    
    int tempx=xofs;
    int tempy=yofs;
    update_enemy_frame();
    enemy::draw(dest);
    tile+=dummy_int[1]; //second tile change
    xofs+=dummy_int[2]; //new xofs change
    yofs+=dummy_int[3]; //new yofs change
    enemy::draw(dest);
    xofs=tempx;
    yofs=tempy;
}

int eDodongo2::takehit(weapon *w)
{
    int wpnId = w->id;
    int power = w->power;
    int wpnx = w->x;
    int wpny = w->y;
    
    if(dying || clk<0 || clk2>0 || superman)
        return 0;
        
    switch(wpnId)
    {
    case wPhantom:
        return 0;
        
    case wFire:
    case wBait:
    case wWhistle:
    case wWind:
    case wSSparkle:
    case wFSparkle:
        return 0;
        
    case wLitBomb:
    case wLitSBomb:
        switch(dir)
        {
        case up:
            if(abs(wpnx-x) > 7 || abs(wpny-(y-8)) > 7)
                return 0;
                
            break;
            
        case down:
            if(abs(wpnx-x) > 7 || abs(wpny-(y+8)) > 7)
                return 0;
                
            break;
            
        case left:
            if(abs(wpnx-(x-8)) > 7 || abs(wpny-y) > 7)
                return 0;
                
            break;
            
        case right:
            if(abs(wpnx-(x+8)) > 7 || abs(wpny-y) > 7)
                return 0;
                
            break;
        }
        
        //          if(abs(wpnx-((dir==right)?x+8:(dir==left)?x-8:0)) > 7 || abs(wpny-((dir==down)?y+8:(dir==up)?y-8:0)) > 7)
        //            return 0;
        clk2=96;
        misc=power;
        
        if(wpnId==wLitSBomb)
            item_set=isSBOMB100;
            
        return 1;
        
    case wBomb:
    case wSBomb:
        switch(dir)
        {
        case up:
            if(abs(wpnx-x) > 7 || abs(wpny-(y-8)) > 7)
                return 0;
                
            break;
            
        case down:
            if(abs(wpnx-x) > 7 || abs(wpny-(y+8)) > 7)
                return 0;
                
            break;
            
        case left:
            if(abs(wpnx-(x-8)) > 7 || abs(wpny-y) > 7)
                return 0;
                
            break;
            
        case right:
            if(abs(wpnx-(x+8)) > 7 || abs(wpny-y) > 7)
                return 0;
                
            break;
        }
        
        stunclk=160;
        misc=wpnId;                                           // store wpnId
        return 1;
        
    case wSword:
        if(stunclk)
        {
            sfx(WAV_EHIT,pan(int(x)));
            hp=0;
            item_set = (misc==wSBomb) ? isSBOMB100 : isBOMB100;
            fading=0;                                           // don't flash
            return 1;
        }
        
    default:
        sfx(WAV_CHINK,pan(int(x)));
    }
    
    return 1;
}

eAquamentus::eAquamentus(fix X,fix Y,int Id,int Clk) : enemy((fix)176,(fix)64,Id,Clk)
{
    //these are here to bypass compiler warnings about unused arguments
    X=X;
    Y=Y;
    
    if(dmisc1)
    {
        x=64;
    }
    
    if(q30_eflag5(Id))      // (2.55/3.0: where the screen places it)
    {
        x=X;
        y=Y;
    }

    //nets+5940;
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
    }
    else
    {
        if(dmisc1)
        {
            flip=1;
        }
    }
    
    yofs=playing_field_offset+1;
    clk3=32;
    clk2=0;
    clk4=clk;
    dir=left;
}

bool eAquamentus::animate(int index)
{
    if(dying)
        return Dead(index);
        
    //  fbx=x+((id==eRAQUAM)?4:-4);
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    fbx=x;
    
    /*
      if (get_bit(quest_rules,qr_NEWENEMYTILES)&&id==eLAQUAM)
      {
      fbx+=16;
      }
      */
    if(--clk3==0)
    {
//    addEwpn(fbx,y,z,ewFireball,0,d->wdp,up+1);
//    addEwpn(fbx,y,z,ewFireball,0,d->wdp,0);
//    addEwpn(fbx,y,z,ewFireball,0,d->wdp,down+1);
        addEwpn(fbx,y,z,wpn,2,wdp,up,getUID(),q30_fz_px());
        addEwpn(fbx,y,z,wpn,2,wdp,8,getUID(),q30_fz_px());
        addEwpn(fbx,y,z,wpn,2,wdp,down,getUID(),q30_fz_px());
        sfx(fire_sfx(this,wpn),pan(int(x)));
    }
    
    if(clk3<-80 && !(zc_game_rand()&63))
    {
        clk3=32;
    }
    
    if(!((clk4+1)&63))
    {
        int d2=(zc_game_rand()%3)+1;
        
        if(d2>=left)
        {
            dir=d2;
        }
        
        if(dmisc1)
        {
            if(x<=40)
            {
                dir=right;
            }
            
            if(x>=104)
            {
                dir=left;
            }
        }
        else
        {
            if(x<=136)
            {
                dir=right;
            }
            
            if(x>=200)
            {
                dir=left;
            }
        }
    }
    
    if(clk4>=-1 && !((clk4+1)&7))
    {
        if(dir==left)
        {
            x-=1;
        }
        else
        {
            x+=1;
        }
    }
    
    clk4=(clk4+1)%256;
    
    return enemy::animate(index);
}

void eAquamentus::draw(BITMAP *dest)
{
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        xofs=(dmisc1?-16:0);
        tile=o_tile+((clk&24)>>2)+(clk3>-32?(clk3>0?40:80):0);
        
        if(dying)
        {
            xofs=0;
            enemy::draw(dest);
        }
        else
        {
            drawblock(dest,15);
        }
    }
    else
    {
        int xblockofs=((dmisc1)?-16:16);
        xofs=0;
        
        if(clk<0 || dying)
        {
            enemy::draw(dest);
            return;
        }
        
        // face (0=firing, 2=resting)
        tile=o_tile+((clk3>0)?0:2);
        enemy::draw(dest);
        // tail (
        tile=o_tile+((clk&16)?1:3);
        xofs=xblockofs;
        enemy::draw(dest);
        // body
        yofs+=16;
        xofs=0;
        tile=o_tile+((clk&16)?20:22);
        enemy::draw(dest);
        xofs=xblockofs;
        tile=o_tile+((clk&16)?21:23);
        enemy::draw(dest);
        yofs-=16;
    }
}

bool eAquamentus::hit(weapon *w)
{
    if(!(w->scriptcoldet&1)) return false;
    
    switch(w->id)
    {
    case wBeam:
    case wRefBeam:
    case wMagic:
        hysz=32;
    }
    
    bool ret = (dying || hclk>0) ? false : sprite::hit(w);
    hysz=16;
    return ret;
    
}

eGohma::eGohma(fix X,fix Y,int Id,int Clk) : enemy((fix)128,(fix)48,Id,0)
{
    //these are here to bypass compiler warnings about unused arguments
    X=X;
    Y=Y;
    Clk=Clk;
    
    if(q30_eflag5(Id))      // (2.55/3.0: where the screen places it)
    {
        x=X;
        y=Y;
    }

    // 2.55/3.0: the screen's spawn clock and the enemy's spawn type, as upstream (2.53 starts at 0)
    if(q30_active())
    {
        clk=Clk;

        if(flags & guy_fadeflicker)
        {
            clk=0;
            superman=1;
            fading=fade_flicker;

            if(!q30_eflag(3))     // (ENEMY_FLAG3: it still counts)
                count_enemy=false;
        }
        else if(flags & guy_fadeinstant)
            clk=0;
    }

    hxofs=-16;
    hxsz=48;
    clk4=0;
    yofs=playing_field_offset+1;
    dir=zc_game_rand()%3+1;
    
    //nets+5340;
}

bool eGohma::animate(int index)
{
    if(dying)
        return Dead(index);

    // 2.55/3.0: it flickers in, then waits out its spawn poof, as upstream
    if(q30_active() && fading)
    {
        if(++clk4 > 60)
        {
            clk4=0;
            superman=0;
            fading=0;
            clk=0;
        }
        else return enemy::animate(index);
    }
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(q30_active() && clk<0)
        return enemy::animate(index);

    // Movement clk must be separate from animation clk because of the Clock item
    if(!watch)
        clk4++;
        
    if((clk4&63)==0)
    {
        if(clk4&64)
            dir^=1;
        else
            dir=zc_game_rand()%3+1;
    }
    
    if((clk&63)==3)
    {
        switch(dmisc1)
        {
        case 1:
            addEwpn(x,y+2,z,wpn,3,wdp,left,getUID(),q30_fz_px());
            addEwpn(x,y+2,z,wpn,3,wdp,8,getUID(),q30_fz_px());
            addEwpn(x,y+2,z,wpn,3,wdp,right,getUID(),q30_fz_px());
            sfx(fire_sfx(this,wpn),pan(int(x)));
            break;
            
        default:
            if(dmisc1 != 1 && dmisc1 != 2)
            {
                addEwpn(x,y+2,z,wpn,3,wdp,8,getUID(),q30_fz_px());
                sfx(fire_sfx(this,wpn),pan(int(x)));
                sfx(fire_sfx(this,wpn),pan(int(x)));
            }
            
            break;
        }
    }
    
    if((dmisc1 == 2)&& clk3>=16 && clk3<116)
    {
        if(!(clk3%8))
        {
            FireBreath(true);
        }
    }
    
    if(clk4&1)
        move((fix)1);
        
    if(++clk3>=400)
        clk3=0;
        
    return enemy::animate(index);
}

void eGohma::draw(BITMAP *dest)
{
    tile=o_tile;
    
    if(clk<0 || dying)
    {
        enemy::draw(dest);
        return;
    }
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        // left side
        xofs=-16;
        flip=0;
        //      if(clk&16) tile=180;
        //      else { tile=182; flip=1; }
        tile+=(3*((clk&48)>>4));
        enemy::draw(dest);
        
        // right side
        xofs=16;
        //      tile=(180+182)-tile;
        tile=o_tile;
        tile+=(3*((clk&48)>>4))+2;
        enemy::draw(dest);
        
        // body
        xofs=0;
        tile=o_tile;
        
        //      tile+=(3*((clk&24)>>3))+2;
        if(clk3<16)
            tile+=7;
        else if(clk3<116)
            tile+=10;
        else if(clk3<132)
            tile+=7;
        else
            tile+=((clk3-132)&24)?4:1;
            
        enemy::draw(dest);
        
    }
    else
    {
        // left side
        xofs=-16;
        flip=0;
        
        if(!(clk&16))
        {
            tile+=2;
            flip=1;
        }
        
        enemy::draw(dest);
        
        // right side
        tile=o_tile;
        xofs=16;
        
        if((clk&16)) tile+=2;
        
        //      tile=(180+182)-tile;
        enemy::draw(dest);
        
        // body
        tile=o_tile;
        xofs=0;
        
        if(clk3<16)
            tile+=4;
        else if(clk3<116)
            tile+=5;
        else if(clk3<132)
            tile+=4;
        else tile+=((clk3-132)&8)?3:1;
        
        enemy::draw(dest);
        
    }
}

int eGohma::takehit(weapon *w)
{
    int wpnId = w->id;
    int power = w->power;
    int wpnx = w->x;
    int wpnDir = w->dir;
    int def;

    if(q30_active())    // (the type it acts as, and its defences, as enemy::takehit)
    {
        const int imitated = q30_weapon_imitates(w);
        def = q30_defend_events(imitated ? imitated : wpnId, &power, q30_weapon_edef(w), w);
    }
    else
        def = defenditemclass(wpnId, &power);
    
    if(def < 0)
    {
        if(!((wpnDir==up || wpnDir==l_up || wpnDir==r_up) && abs(int(x)-wpnx)<=8 && clk3>=16 && clk3<116))
        {
            sfx(WAV_CHINK,pan(int(x)));
            return 1;
        }
    }
    
    return enemy::takehit(w);
}

eLilDig::eLilDig(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    count_enemy=(id==(id&0xFFF));
    //nets+4360+(((id&0xFF)-eDIGPUP2)*40);
}

bool eLilDig::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(misc<=128)
    {
        if(!(++misc&31))
            step+=0.25;
    }
    
    variable_walk_8(rate,homing,hrate,spw_floater);
    return enemy::animate(index);
}

void eLilDig::draw(BITMAP *dest)
{
    tile = o_tile;
    //    tile = 160;
    int fdiv = frate/4;
    int efrate = fdiv == 0 ? 0 : clk/fdiv;
    int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
           efrate:((clk>=(frate>>1))?1:0);
           
           
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        switch(dir-8)                                           //directions get screwed up after 8.  *shrug*
        {
        case up:                                              //u
            flip=0;
            break;
            
        case l_up:                                            //d
            flip=0;
            tile+=4;
            break;
            
        case l_down:                                          //l
            flip=0;
            tile+=8;
            break;
            
        case left:                                            //r
            flip=0;
            tile+=12;
            break;
            
        case r_down:                                          //ul
            flip=0;
            tile+=20;
            break;
            
        case down:                                            //ur
            flip=0;
            tile+=24;
            break;
            
        case r_up:                                            //dl
            flip=0;
            tile+=28;
            break;
            
        case right:                                           //dr
            flip=0;
            tile+=32;
            break;
        }
        
        tile+=f2;
    }
    else
    {
        tile+=(clk>=6)?1:0;
    }
    
    enemy::draw(dest);
}

eBigDig::eBigDig(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    superman=1;
    hxofs=hyofs=-8;
    hxsz=hysz=32;
    hzsz=16; // hard to jump.
}

bool eBigDig::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    switch(misc)
    {
    case 0:
        variable_walk_8(rate,homing,hrate,spw_floater,-8,-16,23,23);
        break;
        
    case 1:
        ++misc;
        break;
        
    case 2:
        if(q30_active() && !q30_version_rule(566) && !q30_enemy_death_event(getUID()))   // (2.55/3.0: a script saved it)
        {
            misc = 0;
            break;
        }

        for(int i=0; i<dmisc5; i++)
        {
            addenemy(x,y,dmisc1+0x1000,-15);
        }
        
        for(int i=0; i<dmisc6; i++)
        {
            addenemy(x,y,dmisc2+0x1000,-15);
        }
        
        for(int i=0; i<dmisc7; i++)
        {
            addenemy(x,y,dmisc3+0x1000,-15);
        }
        
        for(int i=0; i<dmisc8; i++)
        {
            addenemy(x,y,dmisc4+0x1000,-15);
        }
        
        if(itemguy) // Hand down the carried item
        {
            guycarryingitem = guys.Count()-1;
            ((enemy*)guys.spr(guycarryingitem))->itemguy = true;
            itemguy = false;
        }
        
        stop_bgsfx(index);
        
        if(deadsfx > 0) sfx(deadsfx,pan(int(x)));
        
        return true;
    }
    
    return enemy::animate(index);
}

void eBigDig::draw(BITMAP *dest)
{
    if(anim!=aDIG)
    {
        update_enemy_frame();
        xofs-=8;
        yofs-=8;
        drawblock(dest,15);
        xofs+=8;
        yofs+=8;
        return;
    }
    
    tile = o_tile;
    int fdiv = frate/4;
    int efrate = fdiv == 0 ? 0 : clk/fdiv;
    
    int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
           efrate:((clk>=(frate>>1))?1:0);
           
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        switch(dir-8)                                           //directions get screwed up after 8.  *shrug*
        {
        case up:                                              //u
            flip=0;
            break;
            
        case l_up:                                            //d
            flip=0;
            tile+=8;
            break;
            
        case l_down:                                          //l
            flip=0;
            tile+=40;
            break;
            
        case left:                                            //r
            flip=0;
            tile+=48;
            break;
            
        case r_down:                                          //ul
            flip=0;
            tile+=80;
            break;
            
        case down:                                            //ur
            flip=0;
            tile+=88;
            
            break;
            
        case r_up:                                            //dl
            flip=0;
            tile+=120;
            break;
            
        case right:                                           //dr
            flip=0;
            tile+=128;
            break;
        }
        
        tile+=(f2*2);
    }
    else
    {
        tile+=(f2)?0:2;
        flip=(clk&1)?1:0;
    }
    
    xofs-=8;
    yofs-=8;
    drawblock(dest,15);
    xofs+=8;
    yofs+=8;
}

int eBigDig::takehit(weapon *w)
{
    int wpnId = w->id;
    
    if(wpnId==wWhistle && misc==0)
        misc=1;
        
    return 0;
}

eGanon::eGanon(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    hxofs=hyofs=8;

    if(q30_eflag(3))    // (2.55/3.0's flag: a bigger hit box)
    {
        hxofs=hyofs=4;
        hxsz=hysz=24;
        q30_sizeflags |= 0x004 | 0x008;     // OVERRIDE_HIT_WIDTH, _HEIGHT
    }

    hzsz=16; //can't be jumped.
    clk2=70;
    misc=-1;
    mainguy=!getmapflag() || q30_below_returns();
}

bool eGanon::animate(int index)
{
    if(dying)
    {
	//hxofs = -32768; //Don't hurt Link when he is dying. -Z ( 24th January, 2019 )
	    //disabling this, for now, because it changes NES behaviour. 
	    //We'll fix this all with a rule or flags in 2.55, for all enemies. 
        return Dead(index);
    }
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    switch(misc)
    {
    case -1:
        misc=0;
        
    case 0:
        if(++clk2>72 && !(zc_game_rand()&3))
        {
            addEwpn(x,y,z,wpn,3,wdp,dir,getUID(),q30_fz_px());
            sfx(fire_sfx(this,wpn),pan(int(x)));
            clk2=0;
        }
        
        Stunclk=0;
        constant_walk(rate,homing,spw_none);
        break;
        
    case 1:
    case 2:
        if(--Stunclk<=0)
        {
            int r=zc_game_rand();
            
            if(r&1)
            {
                y=96;
                
                if(r&2)
                    x=160;
                else
                    x=48;
                    
                if(tooclose(x,y,48))
                    x=208-x;
            }
            
            loadpalset(csBOSS,pSprite(d->bosspal));
            misc=0;
        }
        
        break;
        
    case 3:
    {
        if(hclk>0)
            break;
            
        misc=4;
        clk=0;
        hxofs=1000;
        loadpalset(9,pSprite(spPILE));
        music_stop();
        stop_sfx(WAV_ROAR);
        
        if(deadsfx>0) sfx(deadsfx,pan(int(x)));
        
        sfx(WAV_GANON);
	//Ganon's dustpile; fall in sideview. -Z
            //item *dustpile = new item(x+8,y+8,(fix)0,iPile,ipDUMMY,0);
	    //dustpile->miscellaneous[15] = eeGANON;
        items.add(new item(x+8,y+8,(fix)0,iPile,ipDUMMY,0));
	item *dustpile = NULL;
	//dustpile = (item *)items.spr(items.Count() - 1)->getUID();
	dustpile = (item *)items.spr(items.Count() - 1);
	dustpile->miscellaneous[15] = eeGANON;
        break;
    }
    case 4:
        if(clk>=80)
        {
            misc=5;
            
            if(getmapflag())
            {
                game->lvlitems[dlevel]|=liBOSS;
                //play_DmapMusic();
                playLevelMusic();
                return true;
            }
            
            sfx(WAV_CLEARED);
            items.add(new item(x+8,y+8,(fix)0,iBigTri,ipBIGTRI,0));
            setmapflag();
        }
        
        break;
    }
    
    return enemy::animate(index);
}


int eGanon::takehit(weapon *w)
{
    //these are here to bypass compiler warnings about unused arguments
    int wpnId = w->id;
    int power = w->power;
    int enemyHitWeapon = w->parentitem;
    
    switch(misc)
    {
    case 0:
        if(wpnId!=wSword)
            return 0;
            
        hp-=power;
        
        if(hp>0)
        {
            misc=1;
            Stunclk=64;
        }
        else
        {
            loadpalset(csBOSS,pSprite(spBROWN));
            misc=2;
            Stunclk=284;
            hp=guysbuf[id&0xFFF].hp;                              //16*zc_hero_dmgmult();
        }
        
        sfx(WAV_EHIT,pan(int(x)));
        
        if(hitsfx>0) sfx(hitsfx,pan(int(x)));
        
        return 1;
        
    case 2:
        if(wpnId!=wArrow || (enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].power : current_item_power(itype_arrow))<4)
            return 0;
            
        misc=3;
        hclk=81;
        loadpalset(9,pSprite(spBROWN));
        return 1;
    }
    
    return 0;
}

void eGanon::draw(BITMAP *dest)
{
    switch(misc)
    {
    case 0:
        if((clk&3)==3)
            tile=(zc_game_rand()%5)*2+o_tile;

        // 2.55/3.0: he can be seen with flag 1 and a level 2 amulet, or with flag 2 and the item of
        // attribute 13; cloaked with flag 16
        if((q30_eflag(1) && current_item_power(itype_amulet) >= 2)
                || (q30_eflag(2) && dmisc13 >= 0 && dmisc13 < q30_items_end() && game->get_item(dmisc13)))
        {
            const int odraw = drawstyle;

            if(q30_eflag(16))
                drawstyle = 2;

            drawblock(dest,15);
            drawstyle = odraw;
            break;
        }
            
        if(db!=999)
            break;
            
    case 2:
        if(Stunclk<64 && (Stunclk&1))
            break;
            
    case -1:
        tile=o_tile;
        
        //fall through
    case 1:
    case 3:
        drawblock(dest,15);
        break;
        
    case 4:
        draw_guts(dest);
        draw_flash(dest);
        break;
    }
}

void eGanon::draw_guts(BITMAP *dest)
{
    int c = zc_min(clk>>3,8);
    tile = clk<24 ? 74 : 75;
    // (through a 3.0 scrolling region's camera, as sprite::draw; 0 otherwise)
    const int x = int(this->x) - q30_draw_cam_x, pfo = playing_field_offset - q30_draw_cam_y;
    overtile16(dest,tile,x+8,y+c+pfo,9,0);
    overtile16(dest,tile,x+8,y+16-c+pfo,9,0);
    overtile16(dest,tile,x+c,y+8+pfo,9,0);
    overtile16(dest,tile,x+16-c,y+8+pfo,9,0);
    overtile16(dest,tile,x+c,y+c+pfo,9,0);
    overtile16(dest,tile,x+16-c,y+c+pfo,9,0);
    overtile16(dest,tile,x+c,y+16-c+pfo,9,0);
    overtile16(dest,tile,x+16-c,y+16-c+pfo,9,0);
}

void eGanon::draw_flash(BITMAP *dest)
{

    int c = clk-(clk>>2);
    cs = (q30_flash_frame()&3)+6;
    // (through a 3.0 scrolling region's camera, as sprite::draw; 0 otherwise)
    const int x = int(this->x) - q30_draw_cam_x, pfo = playing_field_offset - q30_draw_cam_y;
    overtile16(dest,194,x+8,y+8-clk+pfo,cs,0);
    overtile16(dest,194,x+8,y+8+clk+pfo,cs,2);
    overtile16(dest,195,x+8-clk,y+8+pfo,cs,0);
    overtile16(dest,195,x+8+clk,y+8+pfo,cs,1);
    overtile16(dest,196,x+8-c,y+8-c+pfo,cs,0);
    overtile16(dest,196,x+8+c,y+8-c+pfo,cs,1);
    overtile16(dest,196,x+8-c,y+8+c+pfo,cs,2);
    overtile16(dest,196,x+8+c,y+8+c+pfo,cs,3);
}

void getBigTri(int id2)
{
    /*
      *************************
      * BIG TRIFORCE SEQUENCE *
      *************************
      0 BIGTRI out, WHITE flash in
      4 WHITE flash out, PILE cset white
      8 WHITE in
      ...
      188 WHITE out
      191 PILE cset red
      200 top SHUTTER opens
      209 bottom SHUTTER opens
      */
    sfx(itemsbuf[id2].playsound);
    guys.clear();
    
    if(itemsbuf[id2].flags & ITEM_GAMEDATA)
    {
        game->lvlitems[dlevel]|=liTRIFORCE;
    }
    
    if(q30_active())        // (it doesn't come back)
        setmapflag((currscr < 128 && get_bit(quest_rules, qr_ITEMPICKUPSETSBELOW)) ? mITEM : mBELOW);

    draw_screen(tmpscr);
    
    for(int f=0; f<24*8 && !Quit; f++)
    {
        if(f==4)
        {
            for(int i=1; i<16; i++)
            {
                RAMpal[CSET(9)+i]=_RGB(63,63,63);
            }
        }
        
        if((f&7)==0)
        {
            for(int cs=2; cs<5; cs++)
            {
                for(int i=1; i<16; i++)
                {
                    RAMpal[CSET(cs)+i]=_RGB(63,63,63);
                }
            }
            
            refreshpal=true;
        }
        
        if((f&7)==4)
        {
            if(currscr<128) loadlvlpal(DMaps[currdmap].color);
            else loadlvlpal(0xB);
        }
        
        if(f==191)
        {
            loadpalset(9,pSprite(spPILE));
        }
        
        advanceframe(true);
    }
    
    //play_DmapMusic();
    playLevelMusic();
    
    if(itemsbuf[id2].flags & ITEM_FLAG1 && currscr < 128)
    {
        Link.dowarp(1,0); //side warp
    }
}

/**********************************/
/***  Multiple-Segment Enemies  ***/
/**********************************/

eMoldorm::eMoldorm(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    if(!q30_eflag5(Id))     // (2.55/3.0 flag 5: where the screen places it)
    {
        x=128;
        y=48;
    }
    dir=(zc_game_rand()&7)+8;
    superman=1;
    fading=fade_invisible;
    hxofs=1000;
    segcnt=clk;
    segid=Id|0x1000;
    clk=0;
    id=guys.Count();
    yofs=playing_field_offset;
    tile=o_tile;
    q30_stickclk=0;
    /*
      if (get_bit(quest_rules,qr_NEWENEMYTILES))
      {
        tile=nets+1220;
      }
      else
      {
        tile=57;
      }
    */
}

bool eMoldorm::animate(int index)
{
    // 2.55/3.0 (upstream): a Moldorm kept low on the screen (the region's bottom) for 45 frames
    // turns, so it doesn't pace the bottom row or leave by the bottom edge
    if(q30_active())
    {
        int rl, rt, rr, rb;
        q30_region_bounds(&rl, &rt, &rr, &rb);

        if(y > rb - (isdungeon() ? 76 : 48))
            ++q30_stickclk;

        if(q30_stickclk > 45)
        {
            q30_stickclk = 0;
            g_q30_turn_old = true;
            newdir_8(rate,homing,spw_floater);
        }
    }

    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(clk2)
    {
        if(--clk2 == 0)
        {
            if(flags&guy_neverret)
                never_return(index);
                
            // 1.92/2.10: every segment drops and the Moldorm drops once more at the end.
            if(!dmisc2 || q30_eflag(6) || quest_192_210() || ( quest_header_zelda_version >= 0x210 && emulation_patches[emuITEMPERSEG]) )
                leave_item();
                
            stop_bgsfx(index);

            if(q30_active() && !q30_version_rule(566))
                q30_enemy_death_event(getUID());    // (nothing can stop it here, upstream)

            return true;
        }
    }
    else
    {
        if(stunclk>0)
            stunclk=0;
        constant_walk_8(rate,homing,spw_floater);
        misc=dir;
        
        // If any higher-numbered segments were killed, segcnt can be too high,
        // leading to a crash
        if(index+segcnt>=guys.Count())
            segcnt=guys.Count()-index-1;
        
        for(int i=index+1; i<index+segcnt+1; i++)
        {
            enemy* segment=((enemy*)guys.spr(i));
            
            // More validation - if segcnt was wrong, this may not
            // actually be a Moldorm segment
            if(segment->id!=segid)
            {
                segcnt=i-index-1;
                break;
            }
            
            if(i==index+1)
            {
                x=segment->x;
                y=segment->y;
            }
            
            segment->o_tile=tile;
            
            if((i==index+segcnt)&&(i!=index+1))                   //tail
            {
                segment->dummy_int[1]=2;
            }
            else
            {
                segment->dummy_int[1]=1;
            }
            
            if(i==index+1)                                        //head
            {
                segment->dummy_int[1]=0;
            }
            
            if(segment->hp <= 0)
            {
                int offset=1;
                
                for(int j=i; j<index+segcnt; j++)
                {
                    // Triple-check
                    if(((enemy*)guys.spr(j+1))->id!=segid)
                    {
                        segcnt=j-index+1; // Add 1 because of --segcnt below
                        break;
                    }
                    zc_swap(((enemy*)guys.spr(j))->hp,((enemy*)guys.spr(j+1))->hp);
                    zc_swap(((enemy*)guys.spr(j))->hclk,((enemy*)guys.spr(j+1))->hclk);
                }
                
                segment->hclk=33;
                --segcnt;
                --i; // Recheck the same index in case multiple segments died at once
            }
        }
        
        if(segcnt==0)
        {
            clk2=19;
            
            x=guys.spr(index+1)->x;
            y=guys.spr(index+1)->y;
        }
    }
    
    return false;
}

esMoldorm::esMoldorm(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    if(!q30_eflag5(Id))     // (2.55/3.0 flag 5: where the screen places it)
    {
        x=128;
        y=48;
    }
    yofs=playing_field_offset;
    hyofs=4;
    hxsz=hysz=8;
    hxofs=1000;
    mainguy=count_enemy=false;
    parentclk = 0;
    bgsfx=-1;
    flags&=~guy_neverret;
    //deadsfx = WAV_EDEAD;
}

bool esMoldorm::animate(int index)
{
    // Shouldn't be possible, but better to be sure
    if(index==0)
        dying=true;
    
    if(dying)
    {
        if(!dmisc2 && !quest_192_210())
            item_set=0;

        return Dead(index);
    }
    
    if(clk>=0)
    {
        hxofs=4;
        step=((enemy*)guys.spr(index-1))->step;
        
        if(parentclk == 0)
        {
            misc=dir;
            dir=((enemy*)guys.spr(index-1))->misc;
            //do alignment, as in parent's animation :-/ -DD
            x.v&=0xFFFF0000;
            y.v&=0xFFFF0000;
        }
        
        parentclk=(parentclk+1)%((int)(8.0/step));
        
        if(!watch)
        {
            sprite::move(step);
        }
    }
    
    return enemy::animate(index);
}

int esMoldorm::takehit(weapon *w)
{
    if(enemy::takehit(w))
        return (w->id==wSBomb) ? 1 : 2;                         // force it to wait a frame before checking sword attacks again
        
    return 0;
}

void esMoldorm::draw(BITMAP *dest)
{
    tile=o_tile;
    int fdiv = frate/4;
    int efrate = fdiv == 0 ? 0 : clk/fdiv;
    
    int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
           efrate:((clk>=(frate>>1))?1:0);
           
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        tile+=dummy_int[1]*40;
        
        if(dir<8)
        {
            flip=0;
            tile+=4*zc_max(dir, 0); // dir is -1 if trapped
            
            if(dir>3) // Skip to the next row for diagonals
                tile+=4;
        }
        else
        {
            switch(dir-8)                                           //directions get screwed up after 8.  *shrug*
            {
            case up:                                              //u
                flip=0;
                break;
                
            case l_up:                                            //d
                flip=0;
                tile+=4;
                break;
                
            case l_down:                                          //l
                flip=0;
                tile+=8;
                break;
                
            case left:                                            //r
                flip=0;
                tile+=12;
                break;
                
            case r_down:                                          //ul
                flip=0;
                tile+=20;
                break;
                
            case down:                                            //ur
                flip=0;
                tile+=24;
                break;
                
            case r_up:                                            //dl
                flip=0;
                tile+=28;
                break;
                
            case right:                                           //dr
                flip=0;
                tile+=32;
                break;
            }
        }
        
        tile+=f2;
    }
    
    if(clk>=0)
        enemy::draw(dest);
}

// upstream's enemy::m_walkflag_simple: no place for a Lanmola to come out
static bool q30_walkflag_simple(enemy *e, int dx, int dy)
{
    const int nb = get_bit(quest_rules, qr_NOBORDER) ? 16 : 0;
    int l, t, r, b;
    q30_region_bounds(&l, &t, &r, &b);

    if(dx < l+16-nb || dy < zc_max(t+16-nb, t) || dx >= r-16+nb || dy >= b-16+nb)
        return true;

    if(isdungeon() && (dy < t+32 || dy >= b-32 || dx < l+32 || dx >= r-32))
        return true;

    if(!(q30_npc_moveflags(e) & 0x06) && q30_pit4(dx, dy))     // (neither walks over pits nor falls in)
        return true;

    if(_walkflag(dx,dy+8,1) || _walkflag(dx+8,dy+8,1) || groundblocked(dx,dy+8) || groundblocked(dx+8,dy+8))
        return true;

    return !q30_version_rule(177) && (_walkflag(dx,dy,1) || _walkflag(dx+8,dy,1) || groundblocked(dx,dy) || groundblocked(dx+8,dy));
}

eLanmola::eLanmola(fix X,fix Y,int Id,int Clk) : eBaseLanmola(X,Y,Id,Clk)
{
    if(!q30_eflag5(Id))     // (2.55/3.0 flag 5: where the screen places it)
    {
        x=64;
        y=80;
    }

    // 2.55/3.0: not in a wall or over a pit; the nearest free spot, 16 pixels further each time
    if(q30_active() && q30_walkflag_simple(this, x, y))
    {
        static const signed char spot[8][2] = { {-1,0}, {1,0}, {-1,-1}, {1,-1}, {0,-1}, {0,1}, {-1,1}, {1,1} };
        bool found = false;

        for(int incr = 16; incr < 240 && !found; incr += 16)
            for(int q = 0; q < 8 && !found; ++q)
            {
                const int nx = int(x) + spot[q][0] * incr, ny = int(y) + spot[q][1] * incr;

                if(!q30_walkflag_simple(this, nx, ny))
                {
                    x = nx;
                    y = ny;
                    found = true;
                }
            }
    }

    dir=up;
    superman=1;
    fading=fade_invisible;
    hxofs=1000;
    segcnt=clk;
    clk=0;
    
    //set up move history
    for(int i=0; i <= (1<<dmisc2); i++)
        prevState.push_back(std::pair<std::pair<fix, fix>, int>(std::pair<fix,fix>(x,y), dir));
}

bool eLanmola::animate(int index)
{
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(clk2)
    {
        if(--clk2 == 0)
        {
	    //al_trace("Thinking about leaving a lanmola drop: %s\n"," ");
            //if( ( !dmisc3 && quest_header_zelda_version > 0x210 ) || ( quest_header_zelda_version <= 0x210 && emulation_patches[emuITEMPERSEG] == 1 ) )
	    //{
		//al_trace("Leaving a lanmola drop\n");
             //   leave_item();
	    //}
	    if(!dmisc3 || quest_192_210()) //1.92/2.10: the core drops as well as every segment
                leave_item(); //oh, is this for the CORE? Flidd. I think this is to leave a drop for the CORE.
		//I'm unsure if the core left a drop in all older versions, but I suspect that it did. 
		//The decision to drop per segment is in esLanmola::animate(), and the way this works, is that
		//the engine sets the dropset to 0 if we are not leaving a segment-drop. 
                
            stop_bgsfx(index);

            if(q30_active() && !q30_version_rule(566))
                q30_enemy_death_event(getUID());

            return true;
        }
        
        return false;
    }
    
    
    //this animation style plays ALL KINDS of havoc on the Lanmola segments, since it causes
    //the direction AND x,y position of the lanmola to vary in uncertain ways.
    //I've added a complete movement history to this enemy to compensate -DD
    constant_walk(rate,homing,spw_none);
    prevState.pop_front();
    prevState.push_front(std::pair<std::pair<fix, fix>, int>(std::pair<fix, fix>(x,y), dir));
    
    // This could cause a crash with Moldorms. I didn't see the same problem
    // with Lanmolas, but it looks like it ought to be possible, so here's
    // the same solution. - Saf
    if(index+segcnt>=guys.Count())
        segcnt=guys.Count()-index-1;
    
    for(int i=index+1; i<index+segcnt+1; i++)
    {
        enemy* segment=((enemy*)guys.spr(i));
        
        // More validation in case segcnt is wrong
        if((segment->id&0xFFF)!=(id&0xFFF))
        {
            segcnt=i-index-1;
            break;
        }
        
        segment->o_tile=o_tile;
        
        if((i==index+segcnt)&&(i!=index+1))
        {
            segment->dummy_int[1]=1;                //tail
        }
        else
        {
            segment->dummy_int[1]=0;
        }
        
        if(segment->hp <= 0)
        {
            for(int j=i; j<index+segcnt; j++)
            {
                // Triple-check
                if((((enemy*)guys.spr(j+1))->id&0xFFF)!=(id&0xFFF))
                {
                    segcnt=j-index+1; // Add 1 because of --segcnt below
                    break;
                }
                zc_swap(((enemy*)guys.spr(j))->hp,((enemy*)guys.spr(j+1))->hp);
                zc_swap(((enemy*)guys.spr(j))->hclk,((enemy*)guys.spr(j+1))->hclk);
            }
            
            ((enemy*)guys.spr(i))->hclk=33;
            --segcnt;
            --i; // Recheck the same index in case multiple segments died at once
        }
    }
    
    if(segcnt==0)
    {
        clk2=19;
        x=guys.spr(index+1)->x;
        y=guys.spr(index+1)->y;
        setmapflag(mTMPNORET);
    }
    
    //this enemy is invincible.. BUT scripts don't know that, and can "kill" it by setting the hp negative.
    //which is... disastrous.
    hp = 1;
    return enemy::animate(index);
}

esLanmola::esLanmola(fix X,fix Y,int Id,int Clk) : eBaseLanmola(X,Y,Id,Clk)
{
    if(!q30_eflag5(Id))     // (2.55/3.0 flag 5: where the screen places it)
    {
        x=64;
        y=80;
    }
    hxofs=1000;
    hxsz=8;
    mainguy=false;
    count_enemy=(id<0x2000)?true:false;
    
    //set up move history
    for(int i=0; i <= (1<<dmisc2); i++)
        prevState.push_back(std::pair<std::pair<fix, fix>, int>(std::pair<fix,fix>(x,y), dir));
        
    bgsfx = -1;
    flags&=~guy_neverret;
}

bool esLanmola::animate(int index)
{
    // Shouldn't be possible, but who knows
    if(index==0)
        dying=true;
    
    if(dying)
    {
        xofs=0;
        //al_trace("Thinking about leaving a esLanmola drop: %s\n"," ");
        if( !quest_192_210() && ( ( !dmisc3 ) || ( quest_header_zelda_version <= 0x210 && emulation_patches[emuITEMPERSEG] == 0 ) ) )
	{
	    //al_trace("Setting a esLanmola dropset %d to 0.\n",item_set);
            item_set=0;
	}
            
        return Dead(index);
    }
    
    if(clk>=0)
    {
        hxofs=4;
        
        if(!watch)
        {
            std::pair<std::pair<fix, fix>, int> newstate = ((eBaseLanmola*)guys.spr(index-1))->prevState.front();
            prevState.pop_front();
            prevState.push_back(newstate);
            x = newstate.first.first;
            y = newstate.first.second;
            dir = newstate.second;
        }
    }
    
    return enemy::animate(index);
}

int esLanmola::takehit(weapon *w)
{
    if(enemy::takehit(w))
        return (w->id==wSBomb) ? 1 : 2;                         // force it to wait a frame before checking sword attacks again
        
    return 0;
}

void esLanmola::draw(BITMAP *dest)
{
    tile=o_tile;
    int fdiv = frate/4;
    int efrate = fdiv == 0 ? 0 : clk/fdiv;
    
    int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
           efrate:((clk>=(frate>>1))?1:0);
           
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        if(id>=0x2000)
        {
            tile+=20;
            
            if(dummy_int[1]==1)
            {
                tile+=20;
            }
        }
        
        switch(dir)
        {
        case up:
            flip=0;
            break;
            
        case down:
            flip=0;
            tile+=4;
            break;
            
        case left:
            flip=0;
            tile+=8;
            break;
            
        case right:
            flip=0;
            tile+=12;
            break;
        }
        
        tile+=f2;
    }
    else
    {
        if(id>=0x2000)
        {
            tile+=1;
        }
    }
    
    if(clk>=0)
        enemy::draw(dest);
}

eManhandla::eManhandla(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,0)
{
    //these are here to bypass compiler warnings about unused arguments
    Clk=Clk;
    
    superman=1;
    dir=(zc_game_rand()&7)+8;
    armcnt=dmisc2?8:4;//((id==eMANHAN)?4:8);
    
    for(int i=0; i<armcnt; i++)
        arm[i]=i;
        
    fading=fade_blue_poof;
    //nets+4680;
    adjusted=false;
}

bool eManhandla::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    
    // check arm status, move dead ones to end of group
    for(int i=0; i<armcnt; i++)
    {
        if(!adjusted)
        {
            if(!dmisc2)
            {
                ((enemy*)guys.spr(index+i+1))->o_tile=o_tile+40;
            }
            else
            {
                ((enemy*)guys.spr(index+i+1))->o_tile=o_tile+160;
            }
        }
        
        if(((enemy*)guys.spr(index+i+1))->dying)
        {
            for(int j=i; j<armcnt-1; j++)
            {
                zc_swap(arm[j],arm[j+1]);
                guys.swap(index+j+1,index+j+2);
                
            }
	    //al_trace("Manhandla arm died in quest version: %d\n", quest_header_zelda_version);
	    //al_trace("emulation_patches[emuITEMPERSEG] is: %d\n",emulation_patches[emuITEMPERSEG]);
	    // 1.92/2.10 quests: each arm drops its own item where it dies (esManhandla keeps its item set).
	    if( ( quest_header_zelda_version <= 0x210 && emulation_patches[emuITEMPERSEG] && !quest_192_210() ) || q30_eflag(6) ) //They only did this in 2.10; 2.55/3.0: flag 6
	    {
                leave_item();
	    }
            
            --armcnt;

            if(q30_active())    // (upstream: the arm moved into its place is looked at too)
                --i;
        }
    }
    
    adjusted=true;
    
    // move or die
    if(armcnt==0)
        hp=0;
    else
    {
        // Speed starts at 0.5, and increases by 0.5 for each head lost. Max speed is 4.5.
        step=zc_min(4.5,(((!dmisc2)?4:8)-armcnt)*0.5+(dstep/100.0));
        int dx1=0, dy1=-8, dx2=15, dy2=15;
        
        if(!dmisc2)
        {
            for(int i=0; i<armcnt; i++)
            {
                switch(arm[i])
                {
                case 0:
                    dy1=-24;
                    break;
                    
                case 1:
                    dy2=31;
                    break;
                    
                case 2:
                    dx1=-16;
                    break;
                    
                case 3:
                    dx2=31;
                    break;
                }
            }
        }
        else
        {
            dx1=-8, dy1=-16, dx2=23, dy2=23;
            
            for(int i=0; i<armcnt; i++)
            {
                switch(arm[i]&3)
                {
                case 0:
                    dy1=-32;
                    break;
                    
                case 1:
                    dy2=39;
                    break;
                    
                case 2:
                    dx1=-24;
                    break;
                    
                case 3:
                    dx2=39;
                    break;
                }
            }
        }
        
        variable_walk_8(rate,homing,hrate,spw_floater,dx1,dy1,dx2,dy2);
        
        for(int i=0; i<armcnt; i++)
        {
            fix dx=(fix)0,dy=(fix)0;
            
            if(!dmisc2)
            {
                switch(arm[i])
                {
                case 0:
                    dy=-16;
                    break;
                    
                case 1:
                    dy=16;
                    break;
                    
                case 2:
                    dx=-16;
                    break;
                    
                case 3:
                    dx=16;
                    break;
                }
            }
            else
            {
                switch(arm[i])
                {
                case 0:
                    dy=-24;
                    dx=-8;
                    break;
                    
                case 1:
                    dy=24;
                    dx=8;
                    break;
                    
                case 2:
                    dx=-24;
                    dy=8;
                    break;
                    
                case 3:
                    dx=24;
                    dy=-8;
                    break;
                    
                case 4:
                    dy=-24;
                    dx=8;
                    break;
                    
                case 5:
                    dy=24;
                    dx=-8;
                    break;
                    
                case 6:
                    dx=-24;
                    dy=-8;
                    break;
                    
                case 7:
                    dx=24;
                    dy=8;
                    break;
                }
            }
            
            guys.spr(index+i+1)->x = x+dx;
            guys.spr(index+i+1)->y = y+dy;
        }
    }
    
    return enemy::animate(index);
}


int eManhandla::takehit(weapon *w)
{
    int wpnId = w->id;
    
    if(dying)
        return 0;

    // 2.55/3.0: its body ignores melee weapons and explosions, and makes the hit sound only with the
    // old rule (qr_MANHANDLA_BLOCK_SFX)
    if(q30_active() && (wpnId==wBomb || wpnId==wSBomb || wpnId==wSword || wpnId==wHammer || wpnId==wWand))
    {
        if(q30_version_rule(328))
            sfx(WAV_EHIT,pan(int(x)));

        return 0;
    }
        
    switch(wpnId)
    {
    case wLitBomb:
    case wLitSBomb:
    case wBait:
    case wWhistle:
    case wFire:
    case wWind:
    case wSSparkle:
    case wFSparkle:
    case wPhantom:
        return 0;
        
    case wHookshot:
    case wBrang:
        sfx(WAV_CHINK,pan(int(x)));
        break;
        
    default:
        sfx(q30_version_rule(328) ? WAV_EHIT : WAV_CHINK,pan(int(x)));
        
    }
    
    return 1;
}

void eManhandla::draw(BITMAP *dest)
{
    // 2.55/3.0 (upstream 35452893f): sprite::real_x nudges a sprite facing up-right or down-left
    // one pixel to the right, and the arms never face those ways, so the body is drawn as if
    // facing up to stay centred between them. 2.53 quests keep the nudge.
    const int real_dir = dir;

    if(q30_active())
        dir = up;

    tile=o_tile;
    int fdiv = frate/4;
    int efrate = fdiv == 0 ? 0 : clk/fdiv;
    
    int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
           efrate:((clk>=(frate>>1))?1:0);
           
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        if(!dmisc2)
        {
            switch(real_dir-8)                                    //directions get screwed up after 8.  *shrug*
            {
            case up:                                            //u
                flip=0;
                break;
                
            case l_up:                                          //d
                flip=0;
                tile+=4;
                break;
                
            case l_down:                                        //l
                flip=0;
                tile+=8;
                break;
                
            case left:                                          //r
                flip=0;
                tile+=12;
                break;
                
            case r_down:                                        //ul
                flip=0;
                tile+=20;
                break;
                
            case down:                                          //ur
                flip=0;
                tile+=24;
                break;
                
            case r_up:                                          //dl
                flip=0;
                tile+=28;
                break;
                
            case right:                                         //dr
                flip=0;
                tile+=32;
                break;
            }
            
            tile+=f2;
            enemy::draw(dest);
        }                                                       //manhandla 2, big body
        else
        {
        
            switch(real_dir-8)                                    //directions get screwed up after 8.  *shrug*
            {
            case up:                                            //u
                flip=0;
                break;
                
            case l_up:                                          //d
                flip=0;
                tile+=8;
                break;
                
            case l_down:                                        //l
                flip=0;
                tile+=40;
                break;
                
            case left:                                          //r
                flip=0;
                tile+=48;
                break;
                
            case r_down:                                        //ul
                flip=0;
                tile+=80;
                break;
                
            case down:                                          //ur
                flip=0;
                tile+=88;
                break;
                
            case r_up:                                          //dl
                flip=0;
                tile+=120;
                break;
                
            case right:                                         //dr
                flip=0;
                tile+=128;
                break;
            }
            
            tile+=(f2*2);
            xofs-=8;
            yofs-=8;
            drawblock(dest,15);
            xofs+=8;
            yofs+=8;
        }
    }
    else
    {
        if(!dmisc2)
        {
            enemy::draw(dest);
        }
        else
        {
            xofs-=8;
            yofs-=8;
            enemy::draw(dest);
            xofs+=16;
            enemy::draw(dest);
            yofs+=16;
            enemy::draw(dest);
            xofs-=16;
            enemy::draw(dest);
            xofs+=8;
            yofs-=8;
        }
    }

    dir = real_dir;
}

esManhandla::esManhandla(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    id=misc=clk;
    
    dir = clk & 3;
    clk=0;
    mainguy=count_enemy=false;
    dummy_bool[0]=false;

    if(!quest_192_210()) // 1.92/2.10: arms use the Manhandla's item set
        item_set=0;

    bgsfx=-1;
    deadsfx = WAV_EDEAD;
    flags &= (~guy_neverret);
}

bool esManhandla::animate(int index)

{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    if(--clk2<=0)
    {
        clk2=unsigned(zc_game_rand())%5+5;
        clk3^=1;
    }
    
    if(!(zc_game_rand()&127))
    {
        addEwpn(x,y,z,wpn,3,wdp,dir,getUID(),q30_fz_px());
        sfx(fire_sfx(this,wpn),pan(int(x)));
    }
    
    return enemy::animate(index);
}

void esManhandla::draw(BITMAP *dest)
{
    tile=o_tile;
    int fdiv = frate/4;
    int efrate = fdiv == 0 ? 0 : clk/fdiv;
    int f2=get_bit(quest_rules,qr_NEWENEMYTILES)?
           efrate:((clk>=(frate>>1))?1:0);
           
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        switch(misc&3)
        {
        case up:
            break;
            
        case down:
            tile+=4;
            break;
            
        case left:
            tile+=8;
            break;
            
        case right:
            tile+=12;
            break;
        }
        
        tile+=f2;
    }
    else
    {
        switch(misc&3)
        {
        case down:
            flip=2;
            
        case up:
            tile=(clk3)?188:189;
            break;
            
        case right:
            flip=1;
            
        case left:
            tile=(clk3)?186:187;
            break;
        }
    }
    
    enemy::draw(dest);
}

eGleeok::eGleeok(fix X,fix Y,int Id,int Clk) : enemy((fix)120,(fix)48,Id,Clk)
{
    if(q30_eflag5(Id))      // (2.55/3.0: where the screen places it; flag 6 half a tile right)
    {
        const Q30GuyData *g = q30_guy_data(Id & 0xFFF);
        x = (g->editorflags & 0x20) ? X+8 : X;
        y = Y;
    }
    hzsz = 32; // can't be jumped.
    flameclk=0;
    misc=clk;                                                 // total head count
    clk3=clk;                                                 // live head count
    clk=0;
    clk2=60;                                                  // fire ball clock
    //    hp=(guysbuf[eGLEEOK2+(misc-2)].misc2)*(misc-1)*zc_hero_dmgmult()+guysbuf[eGLEEOK2+(misc-2)].hp;
    hp=(guysbuf[id&0xFFF].misc2)*(misc-1)*zc_hero_dmgmult()+guysbuf[id&0xFFF].hp;
    dir = down;
    hxofs=4;
    hxsz=8;
    //    frate=17*4;
    fading=fade_blue_poof;
    
    //nets+5420;
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        /*
            necktile=o_tile+8;
            if (dmisc3)
            {
              necktile+=8;
            }
        */
        necktile=o_tile+dmisc6;
    }
    else
    {
        necktile=s_tile;
    }
}

bool eGleeok::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    // Check if a head was killed somehow...
    if(index+1+clk3>=guys.Count())
        clk3=guys.Count()-index-1;
    if(index+1+misc>=guys.Count())
        misc=guys.Count()-index-1;
    
    //fix for the "kill all enemies" item
    if(hp==-1000)
    {
        for(int i=0; i<clk3; ++i)
        {
            // I haven't seen this fail, but it seems like it ought to be
            // possible, so I'm checking for it. - Saf
            if((((enemy*)guys.spr(index+i+1))->id&0xFFF)!=(id&0xFFF))
                break;
            ((enemy*)guys.spr(index+i+1))->hp=1;                   // re-animate each head,
            ((enemy*)guys.spr(index+i+1))->misc = -1;              // disconnect it,
            ((enemy*)guys.spr(index+i+1))->animate(index+i+1);     // let it animate one frame,
            ((enemy*)guys.spr(index+i+1))->hp=-1000;               // and kill it for good
        }
        
        clk3=0;
        
        for(int i=0; i<misc; i++)
        {
            if((((enemy*)guys.spr(index+i+1))->id&0xFFF)!=(id&0xFFF))
                break;
            ((enemy*)guys.spr(index+i+1))->misc = -2;             // give the signal to disappear
        }
    }
    
    for(int i=0; i<clk3; i++)
    {
        enemy *head = ((enemy*)guys.spr(index+i+1));
        head->dummy_int[1]=necktile;
        
        if(get_bit(quest_rules,qr_NEWENEMYTILES))
        {
            head->dummy_int[2]=o_tile+dmisc8; //connected head tile
            head->dummy_int[3]=o_tile+dmisc9; //flying head tile
        }
        else
        {
            head->dummy_int[2]=necktile+1; //connected head tile
            head->dummy_int[3]=necktile+2; //flying head tile
        }
        
        head->dmisc5=dmisc5; //neck segments
        
        /*
            if (dmisc3)
            {
              head->dummy_bool[0]=true;
            }
        */
        if(head->hclk)
        {
            if(hclk==0)
            {
                hp -= 1000 - head->hp;
                hclk = 33;
                
                if(hitsfx>0) sfx(hitsfx,pan(int(head->x)));
                
                sfx(WAV_EHIT,pan(int(head->x)));
            }
            
            head->hclk = 0;
        }
        
        // Must be set in case of naughty ZScripts
        head->hp = 1000;
    }
    
    if(hp<=(guysbuf[id&0xFFF].misc2)*(clk3-1)*zc_hero_dmgmult())
    {
        ((enemy*)guys.spr(index+clk3))->misc = -1;              // give signal to fly off
        hp=(guysbuf[id&0xFFF].misc2)*(--clk3)*zc_hero_dmgmult();
    }
    
    if(!dmisc3)
    {
        if(++clk2>72 && !(zc_game_rand()&3))
        {
            int i=zc_game_rand()%misc;
            enemy *head = ((enemy*)guys.spr(index+i+1));
            addEwpn(head->x,head->y,head->z,wpn,3,wdp,dir,getUID(),head->q30_fz_px());
            sfx(fire_sfx(this,wpn),pan(int(x)));
            clk2=0;
        }
    }
    else
    {
        if(++clk2>100 && !(zc_game_rand()&3))
        {
            enemy *head = ((enemy*)guys.spr(zc_game_rand()%misc+index+1));
            head->timer=zc_game_rand()%50+50;
            clk2=0;
        }
    }
    
    if(q30_out_of_hp(this))
    {
        for(int i=0; i<misc; i++)
            ((enemy*)guys.spr(index+i+1))->misc = -2;             // give the signal to disappear
            
        if(flags&guy_neverret) never_return(index);
    }
    
    return enemy::animate(index);
}

int eGleeok::takehit(weapon*)
{
    return 0;
}

void eGleeok::draw(BITMAP *dest)
{
    tile=o_tile;
    
    if(dying)
    {
        enemy::draw(dest);
        return;
    }
    
    int f=clk/17;
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        // body
        xofs=-8;
        yofs=32;
        
        switch(f)
        
        {
        case 0:
            tile+=0;
            break;
            
        case 1:
            tile+=2;
            break;
            
        case 2:
            tile+=4;
            break;
            
        default:
            tile+=6;
            break;
        }
    }
    else
    {
        // body
        xofs=-8;
        yofs=32;
        
        switch(f)
        {
        case 0:
            tile+=0;
            break;
            
        case 2:
            tile+=4;
            break;
            
        default:
            tile+=2;
            break;
        }
    }
    
    enemy::drawblock(dest,15);
}

void eGleeok::draw2(BITMAP *dest)
{
    // the neck stub
    tile=necktile;
    xofs=0;
    yofs=playing_field_offset;
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        tile+=((clk&24)>>3);
    }
    
    /*
      else
      {
        tile=145;
      }
    */
    /*
      if(hp>0 && !dont_draw())
      sprite::draw(dest);
      */
    if(hp > 0 && !dont_draw())
    {
        if((tmpscr->flags3&fINVISROOM)&& !(current_item(itype_amulet)))
            sprite::drawcloaked(dest);
        else
            sprite::draw(dest);
    }
}

esGleeok::esGleeok(fix X,fix Y,int Id,int Clk, sprite * prnt) : enemy(X,Y,Id,Clk), parent(prnt)
{
    xoffset=0;
    yoffset=(fix)((dmisc5*4+2));
//  dummy_bool[0]=false;
    timer=0;
    /*  fixing */
    hp=1000;
    step=1;
    item_set=0;
    //x=120; y=70;
    x = xoffset+parent->x;
    y = yoffset+parent->y;
    hxofs=4;
    hxsz=8;
    yofs=playing_field_offset;
    clk2=clk;                                                 // how long to wait before moving first time
    clk=0;
    mainguy=count_enemy=false;
    dir=zc_game_rand();
    clk3=((dir&2)>>1)+2;                                      // left or right
    dir&=1;                                                   // up or down
    dmisc5=vbound(dmisc5,1,255);
    
    for(int i=0; i<dmisc5; i++)
    {
        nxoffset[i] = 0;
        nyoffset[i] = 0;
        nx[i] = ((((i*(int)x) + (dmisc5-i)*((int)parent->x))) /dmisc5);
        ny[i] = ((((i*(int)y) + (dmisc5-i)*((int)parent->y))) /dmisc5);
    }
    
    necktile=0;
    //TODO compatibility? -DD
    /*
    for(int i=0; i<4; i++)
    {
      nx[i]=124;
      ny[i]=i*6+48;
    }*/
    bgsfx=-1;
    //no need for deadsfx
}

bool esGleeok::animate(int index)
{
    // don't call removearmos() - it's a segment.
    
    dmisc5=vbound(dmisc5,1,255);
    
    if(misc == 0)
    {
        x = (xoffset+parent->x);
        y = (yoffset+parent->y);
        
        for(int i=0; i<dmisc5; i++)
        {
            nx[i] = ((((i*(int)x) + (dmisc5-i)*((int)parent->x))) /dmisc5) + 3 + nxoffset[i];
            ny[i] = ((((i*(int)y) + (dmisc5-i)*((int)parent->y))) /dmisc5) + nyoffset[i];
        }
    }
    
    //  set up the head tiles
//  headtile=nets+5588;                                       //5580, actually.  must adjust for direction later on
    /*
      if (dummy_bool[0])                                        //if this is a flame gleeok
      {
        headtile+=180;
      }
    */
    headtile=dummy_int[2];                                       //5580, actually.  must adjust for direction later on
    flyingheadtile=dummy_int[3];
    
    //  set up the neck tiles
    necktile=dummy_int[1];
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        necktile+=((clk&24)>>3);
    }
    
    /*
      else
      {
        necktile=145;
      }
    */
    //    ?((dummy_bool[0])?(nets+4052+(16+((clk&24)>>3))):(nets+4040+(8+((clk&24)>>3)))):145)
    
    switch(misc)
    {
    case 0:                                                 // live head
        //  set up the attached head tiles
        tile=headtile;
        
        if(get_bit(quest_rules,qr_NEWENEMYTILES))
        {
            tile+=((clk&24)>>3);
            /*
              if (dummy_bool[0]) {
              tile+=1561;
              }
              */
        }
        
        /*
            else
            {
              tile=146;
            }
        */
        if(++clk2>=0 && !(clk2&3))
        {
            if(y<= (int)parent->y + 8) dir=down;
            
            if(y>= (int)parent->y + dmisc5*8) dir = up;
            
            if(y<= (int)parent->y + 10 && !(zc_game_rand()&31))
            {
                dir^=1;
            }
            
            fix tempx = x;
            fix tempy = y;
            
            sprite::move(step);
            xoffset += (x-tempx);
            yoffset += (y-tempy);
            
            if(clk2>=4)
            {
                clk3^=1;
                clk2=-4;
            }
            else
            {
                if(x <= (int)parent->x-(dmisc5*6))
                {
                    clk3=right;
                }
                
                if(x >= (int)parent->x+(dmisc5*6))
                {
                    clk3=left;
                }
                
                if(y <= (int)parent->y+(dmisc5*6) && !(zc_game_rand()&15))
                {
                    clk3^=1;                                        // x jig
                }
                else
                {
                    if(y<=(int)parent->y+(dmisc5*4) && !(zc_game_rand()&31))
                    {
                        clk3^=1;                                      // x switch back
                    }
                    
                    clk2=-4;
                }
            }
            
            zc_swap(dir,clk3);
            tempx = x;
            tempy = y;
            sprite::move(step);
            xoffset += (x-tempx);
            yoffset += (y-tempy);
            zc_swap(dir,clk3);
            
            for(int i=1; i<dmisc5; i++)
            {
                nxoffset[i] = (zc_game_rand()%3);
                nyoffset[i] = (zc_game_rand()%3);
            }
        }
        
        break;
        
    case 1:                                                 // flying head
        if(clk>=0)
        
        {
            variable_walk_8(rate,homing,hrate,spw_floater);
        }
        
        break;
        
        // the following are messages sent from the main guy...
    case -1:                                                // got chopped off
    {
        misc=1;
        superman=1;
        hxofs=xofs=0;
        hxsz=16;
        cs=8;
        clk=-24;
        clk2=40;
        dir=(zc_game_rand()&7)+8;
        step=8.0/9.0;
    }
    break;
    
    case -2:                                                // the big guy is dead
        return true;
    }
    
    if(timer)
    {
        if(!(timer%8))
        {
            FireBreath(true);
        }
        
        --timer;
    }
    
    return enemy::animate(index);
}

int esGleeok::takehit(weapon *w)
{
    if(misc == 1 && q30_eflag(7))   // (2.55/3.0's flag: weapons do nothing to a flying head)
    {
        if(dying)
            return 0;

        switch(w->id)
        {
        case wLitBomb: case wLitSBomb: case wBait: case wWhistle: case wFire: case wWind:
        case wSSparkle: case wFSparkle: case wPhantom:
            return 0;

        case wHookshot: case wBrang: case wBeam: case wArrow: case wMagic: case wBomb: case wSBomb:
            sfx(WAV_CHINK,pan(int(x)));
        }

        return 1;
    }

    int ret = enemy::takehit(w);
    
    if(ret==-1)
        return q30_active() ? -2 : 2; // force it to wait a frame before checking sword attacks again
        
    return ret;
}

void esGleeok::draw(BITMAP *dest)
{
    dmisc5=vbound(dmisc5,1,255);
    
    switch(misc)
    {
    case 0:                                                 //neck
        if(!dont_draw())
        {
            // (through a 3.0 scrolling region's camera, as sprite::draw; 0 otherwise)
            const int camx = q30_draw_cam_x, pfo = playing_field_offset - q30_draw_cam_y;

            for(int i=1; i<dmisc5; i++)                              //draw the neck
            {
                if(get_bit(quest_rules,qr_NEWENEMYTILES))
                {
                    if((tmpscr->flags3&fINVISROOM)&& !(current_item(itype_amulet)))
                        overtilecloaked16(dest,necktile+(i*dmisc7),nx[i]-4-camx,ny[i]+pfo,0);
                    else
                        overtile16(dest,necktile+(i*dmisc7),nx[i]-4-camx,ny[i]+pfo,cs,0);
                }
                else
                {
                    if((tmpscr->flags3&fINVISROOM)&& !(current_item(itype_amulet)))
                        overtilecloaked16(dest,necktile,nx[i]-4-camx,ny[i]+pfo,0);
                    else
                        overtile16(dest,necktile,nx[i]-4-camx,ny[i]+pfo,cs,0);
                }
            }
        }
        
        break;
        
    case 1:                                                 //flying head
        tile=flyingheadtile;
        
        if(get_bit(quest_rules,qr_NEWENEMYTILES))
        {
            tile+=((clk&24)>>3);
            break;
        }
        
        /*
            else
            {
              tile=(clk&1)?147:148;
              break;
            }
        */
    }
}

void esGleeok::draw2(BITMAP *dest)
{
    enemy::draw(dest);
}

ePatra::ePatra(fix ,fix ,int Id,int Clk) : enemy((fix)128,(fix)48,Id,Clk)
{
    adjusted=false;
    dir=(zc_game_rand()&7)+8;
    //step=0.25;
    flycnt=dmisc1;
    flycnt2=dmisc2;
    loopcnt=0;

    if(dmisc6<short(1))dmisc6=1; // ratio cannot be 0!

    // 2.55/3.0 (upstream ePatra::init_size_flags over the enemy's own): the size tab's draw Y
    // offset takes the playing field's offset once more
    if(q30_sizeflags & 0x100)
        yofs += q30_quest_rule(319) ? playing_field_offset : original_playing_field_offset;
}

// A Patra ring's angle, diff*PI/half, the way x64 computes it: /fp:fast makes the division a
// multiply by 1/half and folds PI*(1/half) into one constant (for 42 that is an ulp under
// PI/42), where GCC and Clang would multiply by PI and then divide. The volatile temps hold
// every compiler and CPU to the x64 steps. (The ring's cos/sin products need none: no build
// fuses them, see ZC_SAME_RESULTS_OPTIONS.)
static double patra_ring_angle(double diff, double half)
{
    volatile double d = diff;
    volatile double inv = 1.0/half;
    volatile double scale = PI*inv;
    return d*scale;
}

bool ePatra::animate(int index)
{
    if(dying)
    {
        for(int i=index+1; i<index+flycnt+flycnt2+1; i++)
        {
            ((enemy*)guys.spr(i))->hp = -1000;
        }
        
        return Dead(index);
    }
    
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    variable_walk_8(rate,homing,hrate,spw_floater);
    
    if(++clk2>84)
    {
        clk2=0;
        
        if(loopcnt)
            --loopcnt;
        else
        {
            if((misc%dmisc6)==0)
                loopcnt=dmisc7;
        }
        
        ++misc;
    }
    
    double size=1;
    
    for(int i=index+1; i<index+flycnt+1; i++)
    {
        //outside ring
        if(!adjusted)
        {
            if(get_bit(quest_rules,qr_NEWENEMYTILES))
            {
                ((enemy*)guys.spr(i))->o_tile=o_tile+dmisc8;
            }
            else
            {
                ((enemy*)guys.spr(i))->o_tile=o_tile+1;
            }
            
            ((enemy*)guys.spr(i))->cs=dmisc9;
            ((enemy*)guys.spr(i))->hp=dmisc3;
        }
        
        if(((enemy*)guys.spr(i))->hp <= 0)
        {
            for(int j=i; j<index+flycnt+flycnt2; j++)
            {
                guys.swap(j,j+1);
            }
            
            --flycnt;
        }
        else
        {
            int pos2 = ((enemy*)guys.spr(i))->misc;
            double a2 = patra_ring_angle(clk2-pos2*84.0/(dmisc1 == 0 ? 1 : dmisc1), 42);
            
            if(!dmisc4)
            {
                //maybe playing_field_offset here?
                if(loopcnt>0)
                {
                    guys.spr(i)->x =  zc_cos(a2+PI/2)*56*size - zc_sin(pos2*PI*2/(dmisc1 == 0 ? 1 : dmisc1))*28*size;
                    guys.spr(i)->y = -zc_sin(a2+PI/2)*56*size + zc_cos(pos2*PI*2/(dmisc1 == 0 ? 1 : dmisc1))*28*size;
                }
                else
                {
                    guys.spr(i)->x =  zc_cos(a2+PI/2)*28*size;
                    guys.spr(i)->y = -zc_sin(a2+PI/2)*28*size;
                }
                
                temp_x=guys.spr(i)->x;
                temp_y=guys.spr(i)->y;
            }
            else
            {
                circle_x =  zc_cos(a2+PI/2)*42;
                circle_y = -zc_sin(a2+PI/2)*42;
                
                if(loopcnt>0)
                {
                    guys.spr(i)->x =  zc_cos(a2+PI/2)*42;
                    guys.spr(i)->y = (-zc_sin(a2+PI/2)-zc_cos(pos2*PI*2/(dmisc1 == 0 ? 1 : dmisc1)))*21;
                }
                else
                {
                    guys.spr(i)->x = circle_x;
                    guys.spr(i)->y = circle_y;
                }
                
                temp_x=circle_x;
                temp_y=circle_y;
            }
            
            double ddir=zc_atan2(double(temp_y),double(temp_x));
            
            if((ddir<=(((-5)*PI)/8))&&(ddir>(((-7)*PI)/8)))
            {
                guys.spr(i)->dir=l_down;
            }
            else if((ddir<=(((-3)*PI)/8))&&(ddir>(((-5)*PI)/8)))
            {
                guys.spr(i)->dir=left;
            }
            else if((ddir<=(((-1)*PI)/8))&&(ddir>(((-3)*PI)/8)))
            {
                guys.spr(i)->dir=l_up;
            }
            else if((ddir<=(((1)*PI)/8))&&(ddir>(((-1)*PI)/8)))
            {
                guys.spr(i)->dir=up;
            }
            else if((ddir<=(((3)*PI)/8))&&(ddir>(((1)*PI)/8)))
            {
                guys.spr(i)->dir=r_up;
            }
            else if((ddir<=(((5)*PI)/8))&&(ddir>(((3)*PI)/8)))
            {
                guys.spr(i)->dir=right;
            }
            else if((ddir<=(((7)*PI)/8))&&(ddir>(((5)*PI)/8)))
            {
                guys.spr(i)->dir=r_down;
            }
            else
            {
                guys.spr(i)->dir=down;
            }
            
            guys.spr(i)->x += x;
            guys.spr(i)->y += y;
        }
    }
    
    if(dmisc5==1)
    {
        if(!(zc_game_rand()&127))
        {
            addEwpn(x,y,z,wpn,3,wdp,dir,getUID(),q30_fz_px());
            sfx(fire_sfx(this,wpn),pan(int(x)));
        }
    }
    
    size=.5;
    
    if(flycnt2)
    {
        for(int i=index+flycnt+1; i<index+flycnt+flycnt2+1; i++)//inner ring
        {
            if(!adjusted)
            {
                ((enemy*)guys.spr(i))->hp=12*zc_hero_dmgmult();
                
                if(get_bit(quest_rules,qr_NEWENEMYTILES))
                {
                    switch(dmisc5)
                    {
                        // Center eye shoots projectiles; make room for its firing tiles
                    case 1:
                        ((enemy*)guys.spr(i))->o_tile=o_tile+120;
                        break;
                        
                        // Center eyes does not shoot; use tiles two rows below for inner eyes.
                    default:
                    case 2:
                        ((enemy*)guys.spr(i))->o_tile=o_tile+40;
                        break;
                    }
                }
                else
                {
                    ((enemy*)guys.spr(i))->o_tile=o_tile+1;
                }
                
                ((enemy*)guys.spr(i))->cs=dmisc9;
            }
            
            if(flycnt>0)
            {
                ((enemy*)guys.spr(i))->superman=true;
            }
            else
            {
                ((enemy*)guys.spr(i))->superman=false;
            }
            
            if(((enemy*)guys.spr(i))->hp <= 0)
            {
                for(int j=i; j<index+flycnt+flycnt2; j++)
                {
                    guys.swap(j,j+1);
                }
                
                --flycnt2;
            }
            else
            {
                if(dmisc5==2)
                {
                    if(!(zc_game_rand()&127))
                    {
                        addEwpn(guys.spr(i)->x,guys.spr(i)->y,guys.spr(i)->z,wpn,3,wdp,dir,getUID(),guys.spr(i)->q30_fz_px());
                        sfx(fire_sfx(this,wpn),pan(int(x)));
                    }
                }
                
                int pos2 = ((enemy*)guys.spr(i))->misc;
                double a2 = patra_ring_angle(clk2-pos2*84/(dmisc2==0 ? 1 : dmisc2), 42);
                
                if(dmisc4==0)
                {
                    if(loopcnt>0)
                    {
                        guys.spr(i)->x =  zc_cos(a2+PI/2)*56*size - zc_sin(pos2*PI*2/(dmisc2==0? 1 : dmisc2))*28*size;
                        guys.spr(i)->y = -zc_sin(a2+PI/2)*56*size + zc_cos(pos2*PI*2/(dmisc2==0?1:dmisc2))*28*size;
                    }
                    else
                    {
                        guys.spr(i)->x =  zc_cos(a2+PI/2)*28*size;
                        guys.spr(i)->y = -zc_sin(a2+PI/2)*28*size;
                    }
                    
                    temp_x=guys.spr(i)->x;
                    temp_y=guys.spr(i)->y;
                }
                else
                {
                    circle_x =  zc_cos(a2+PI/2)*42*size;
                    circle_y = -zc_sin(a2+PI/2)*42*size;
                    
                    if(loopcnt>0)
                    {
                        guys.spr(i)->x =  zc_cos(a2+PI/2)*42*size;
                        guys.spr(i)->y = (-zc_sin(a2+PI/2)-zc_cos(pos2*PI*2/(dmisc2 == 0 ? 1 : dmisc2)))*21*size;
                    }
                    else
                    {
                        guys.spr(i)->x = circle_x;
                        guys.spr(i)->y = circle_y;
                    }
                    
                    temp_x=circle_x;
                    temp_y=circle_y;
                }
                
                double ddir=zc_atan2(double(temp_y),double(temp_x));
                
                if((ddir<=(((-5)*PI)/8))&&(ddir>(((-7)*PI)/8)))
                {
                    guys.spr(i)->dir=l_down;
                }
                else if((ddir<=(((-3)*PI)/8))&&(ddir>(((-5)*PI)/8)))
                {
                    guys.spr(i)->dir=left;
                }
                else if((ddir<=(((-1)*PI)/8))&&(ddir>(((-3)*PI)/8)))
                {
                    guys.spr(i)->dir=l_up;
                }
                else if((ddir<=(((1)*PI)/8))&&(ddir>(((-1)*PI)/8)))
                {
                    guys.spr(i)->dir=up;
                }
                else if((ddir<=(((3)*PI)/8))&&(ddir>(((1)*PI)/8)))
                {
                    guys.spr(i)->dir=r_up;
                }
                else if((ddir<=(((5)*PI)/8))&&(ddir>(((3)*PI)/8)))
                {
                    guys.spr(i)->dir=right;
                }
                else if((ddir<=(((7)*PI)/8))&&(ddir>(((5)*PI)/8)))
                {
                    guys.spr(i)->dir=r_down;
                }
                else
                {
                    guys.spr(i)->dir=down;
                }
                
                guys.spr(i)->x += x;
                guys.spr(i)->y = y-guys.spr(i)->y;
                
            }
        }
    }
    
    adjusted=true;
    return enemy::animate(index);
}

void ePatra::draw(BITMAP *dest)
{
    tile=o_tile;
    update_enemy_frame();
    enemy::draw(dest);
}

int ePatra::defend(int wpnId, int *power, int edef, int unblockable)
{
    int ret = enemy::defend(wpnId, power, edef, unblockable);
    
    if(ret < 0 && (flycnt||flycnt2))
        return 0;
        
    return ret;
}

esPatra::esPatra(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    //cs=8;
    item_set=0;
    misc=clk;
    clk = -((misc*21)>>1)-1;
    yofs=playing_field_offset;
    hyofs=2;
    hxsz=hysz=12;
    hxofs=2;

    if(q30_active())    // (upstream: one tile, whatever the size tab says; the draw offset as the quest's rule)
    {
        extend = 0;
        txsz = tysz = 1;
        yofs = q30_quest_rule(319) ? playing_field_offset : original_playing_field_offset;
    }
mainguy=count_enemy=false;
    bgsfx=-1;
    //o_tile=0;
    flags &= (~guy_neverret);
    deadsfx = WAV_EDEAD;
    hitsfx = WAV_EHIT;
}

bool esPatra::animate(int index)
{
    if(dying)
        return Dead(index);
        
    return enemy::animate(index);
}

void esPatra::draw(BITMAP *dest)
{
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        tile = o_tile+(clk&3);
        
        switch(dir)                                             //directions get screwed up after 8.  *shrug*
        {
        case up:                                              //u
            flip=0;
            break;
            
        case down:                                            //d
            flip=0;
            tile+=4;
            break;
            
        case left:                                            //l
            flip=0;
            tile+=8;
            break;
            
        case right:                                           //r
            flip=0;
            tile+=12;
            break;
            
        case l_up:                                            //ul
            flip=0;
            tile+=20;
            break;
            
        case r_up:                                            //ur
            flip=0;
            tile+=24;
            break;
            
        case l_down:                                          //dl
            flip=0;
            tile+=28;
            break;
            
        case r_down:                                          //dr
            flip=0;
            tile+=32;
            break;
        }
    }
    else
    {
        tile = o_tile+((clk&2)>>1);
    }
    
    if(clk>=0)
        enemy::draw(dest);
}

#include "port/game/q30_patra.h"     // 2.55/3.0: upstream's reworked Patra

ePatraBS::ePatraBS(fix ,fix ,int Id,int Clk) : enemy((fix)128,(fix)48,Id,Clk)
{
    adjusted=false;
    dir=(zc_game_rand()&7)+8;
    step=0.25;
    //flycnt=6; flycnt2=0;
    flycnt=dmisc1;
    flycnt2=0; // PatraBS doesn't have inner rings!
    loopcnt=0;
    hxsz = 32;
    hxofs=-8;

    if(q30_sizeflags)   // (2.55/3.0, upstream ePatraBS::init_size_flags: the size tab's hit width and X offset, else these)
    {
        q30_init_size_flags();

        if(!(q30_sizeflags & 0x004)) hxsz = 32;
        if(!(q30_sizeflags & 0x020)) hxofs = -8;
    }

    if(dmisc6<short(1))dmisc6=1; // ratio cannot be 0!

    //nets+4480;
}

bool ePatraBS::animate(int index)
{
    if(dying)
        return Dead(index);
        
    if(clk==0)
    {
        removearmos(x,y);
    }
    
    variable_walk_8(rate,homing,hrate,spw_floater);
    
    if(++clk2>90)
    {
        clk2=0;
        
        if(loopcnt)
            --loopcnt;
        else
        {
            if((misc%dmisc6)==0)
                loopcnt=dmisc7;
        }
        
        ++misc;
    }
    
    //    double size=1;;
    for(int i=index+1; i<index+flycnt+1; i++)
    {
        if(!adjusted)
        {
            ((enemy*)guys.spr(i))->hp=dmisc3;
            
            if(get_bit(quest_rules,qr_NEWENEMYTILES))
            {
                ((enemy*)guys.spr(i))->o_tile=o_tile+dmisc8;
            }
            else
            {
                ((enemy*)guys.spr(i))->o_tile=o_tile+1;
            }
            
            ((enemy*)guys.spr(i))->cs = dmisc9;
        }
        
        if(((enemy*)guys.spr(i))->hp <= 0)
        {
            for(int j=i; j<index+flycnt+flycnt2; j++)
            {
                guys.swap(j,j+1);
            }
            
            --flycnt;
        }
        else
        {
            int pos2 = ((enemy*)guys.spr(i))->misc;
            double a2 = patra_ring_angle(clk2-pos2*90/(dmisc1==0?1:dmisc1), 45);
            temp_x =  zc_cos(a2+PI/2)*45;
            temp_y = -zc_sin(a2+PI/2)*45;
            
            if(loopcnt>0)
            {
                guys.spr(i)->x =  zc_cos(a2+PI/2)*45;
                guys.spr(i)->y = (-zc_sin(a2+PI/2)-zc_cos(pos2*PI*2/(dmisc1==0?1:dmisc1)))*22.5;
            }
            else
            {
                guys.spr(i)->x = temp_x;
                guys.spr(i)->y = temp_y;
            }
            
            double ddir=zc_atan2(double(temp_y),double(temp_x));
            
            if((ddir<=(((-5)*PI)/8))&&(ddir>(((-7)*PI)/8)))
            {
                guys.spr(i)->dir=l_down;
            }
            else if((ddir<=(((-3)*PI)/8))&&(ddir>(((-5)*PI)/8)))
            {
                guys.spr(i)->dir=left;
            }
            else if((ddir<=(((-1)*PI)/8))&&(ddir>(((-3)*PI)/8)))
            {
                guys.spr(i)->dir=l_up;
            }
            else if((ddir<=(((1)*PI)/8))&&(ddir>(((-1)*PI)/8)))
            {
                guys.spr(i)->dir=up;
            }
            else if((ddir<=(((3)*PI)/8))&&(ddir>(((1)*PI)/8)))
            {
                guys.spr(i)->dir=r_up;
            }
            else if((ddir<=(((5)*PI)/8))&&(ddir>(((3)*PI)/8)))
            {
                guys.spr(i)->dir=right;
            }
            else if((ddir<=(((7)*PI)/8))&&(ddir>(((5)*PI)/8)))
            {
                guys.spr(i)->dir=r_down;
            }
            else
            {
                guys.spr(i)->dir=down;
            }
            
            guys.spr(i)->x += x;
            guys.spr(i)->y += y;
        }
    }
    
    adjusted=true;
    return enemy::animate(index);
}

void ePatraBS::draw(BITMAP *dest)
{
    tile=o_tile;
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        double ddir=zc_atan2(double(y-(Link.y)),double(Link.x-x));
        
        if((ddir<=(((-5)*PI)/8))&&(ddir>(((-7)*PI)/8)))
        {
            lookat=l_down;
        }
        else if((ddir<=(((-3)*PI)/8))&&(ddir>(((-5)*PI)/8)))
        {
            lookat=down;
        }
        else if((ddir<=(((-1)*PI)/8))&&(ddir>(((-3)*PI)/8)))
        {
            lookat=r_down;
        }
        else if((ddir<=(((1)*PI)/8))&&(ddir>(((-1)*PI)/8)))
        {
            lookat=right;
        }
        else if((ddir<=(((3)*PI)/8))&&(ddir>(((1)*PI)/8)))
        {
            lookat=r_up;
        }
        else if((ddir<=(((5)*PI)/8))&&(ddir>(((3)*PI)/8)))
        {
            lookat=up;
        }
        else if((ddir<=(((7)*PI)/8))&&(ddir>(((5)*PI)/8)))
        {
            lookat=l_up;
        }
        else
        {
            lookat=left;
        }
        
        switch(lookat)                                          //directions get screwed up after 8.  *shrug*
        {
        case up:                                              //u
            flip=0;
            break;
            
        case down:                                            //d
            flip=0;
            tile+=8;
            break;
            
        case left:                                            //l
            flip=0;
            tile+=40;
            break;
            
        case right:                                           //r
            flip=0;
            tile+=48;
            break;
            
        case l_up:                                            //ul
            flip=0;
            tile+=80;
            break;
            
        case r_up:                                            //ur
            flip=0;
            tile+=88;
            break;
            
        case l_down:                                          //dl
            flip=0;
            tile+=120;
            break;
            
        case r_down:                                          //dr
            flip=0;
            tile+=128;
            break;
        }
        
        tile+=(2*(clk&3));
        xofs-=8;
        yofs-=8;
        drawblock(dest,15);
        xofs+=8;
        yofs+=8;
    }
    else
    {
        flip=(clk&1);
        xofs-=8;
        yofs-=8;
        enemy::draw(dest);
        xofs+=16;
        enemy::draw(dest);
        yofs+=16;
        enemy::draw(dest);
        xofs-=16;
        enemy::draw(dest);
        xofs+=8;
        yofs-=8;
    }
}

int ePatraBS::defend(int wpnId, int *power, int edef, int unblockable)
{
    int ret = enemy::defend(wpnId, power, edef, unblockable);
    
    if(ret < 0 && (flycnt||flycnt2))
        return 0;
        
    return ret;
}

// 2.55/3.0: the big Patra whose orbiters are being made (upstream passes it to esPatraBS)
enemy *q30_patra_parent = NULL;

esPatraBS::esPatraBS(fix X,fix Y,int Id,int Clk) : enemy(X,Y,Id,Clk)
{
    //cs=csBOSS;
    item_set=0;
    misc=clk;
    clk = -((misc*21)>>1)-1;
    yofs=playing_field_offset;
    hyofs=2;
    hxsz=hysz=16;

    // 2.55/3.0 (upstream's esPatraBS): what the Patra's size tab overrides, the orbiter takes
    // from the Patra (its hit size 16x16, Y offset 2 and the playing field's draw offset else)
    if(const enemy *p = q30_active() ? q30_patra_parent : NULL)
    {
        const long pf = p->q30_sizeflags;
        if((pf & 0x001) && txsz > 0) { txsz = p->txsz; if(txsz > 1) extend = 3; }
        if((pf & 0x002) && tysz > 0) { tysz = p->tysz; if(tysz > 1) extend = 3; }
        if(pf & 0x004) hxsz = p->hxsz;
        if(pf & 0x008) hysz = p->hysz;
        if((pf & 0x010) && hzsz >= 0) hzsz = p->hzsz;
        if(pf & 0x020) hxofs = p->hxofs;
        if(pf & 0x040) hyofs = p->hyofs;
        if(pf & 0x080) xofs = p->xofs;
        yofs = (pf & 0x100) ? p->yofs : (q30_quest_rule(319) ? playing_field_offset : original_playing_field_offset);
    }
bgsfx=-1;
    mainguy=count_enemy=false;
    deadsfx = WAV_EDEAD;
    hitsfx = WAV_EHIT;
    flags &= ~guy_neverret;
}

bool esPatraBS::animate(int index)
{
    if(dying)
        return Dead(index);
    
    return enemy::animate(index);
}

void esPatraBS::draw(BITMAP *dest)
{
    tile=o_tile;
    
    if(get_bit(quest_rules,qr_NEWENEMYTILES))
    {
        switch(dir)                                             //directions get screwed up after 8.  *shrug*
        {
        case up:                                              //u
            flip=0;
            break;
            
        case down:                                            //d
            flip=0;
            tile+=4;
            break;
            
        case left:                                            //l
            flip=0;
            tile+=8;
            break;
            
        case right:                                           //r
            flip=0;
            tile+=12;
            break;
            
        case l_up:                                            //ul
            flip=0;
            tile+=20;
            break;
            
        case r_up:                                            //ur
            flip=0;
            tile+=24;
            break;
            
        case l_down:                                          //dl
            flip=0;
            tile+=28;
            break;
            
        case r_down:                                          //dr
            flip=0;
            tile+=32;
            break;
        }
        
        tile += ((clk&6)>>1);
    }
    else
    {
        tile += (clk&4)?1:0;
    }
    
    if(clk>=0)
        enemy::draw(dest);
}
